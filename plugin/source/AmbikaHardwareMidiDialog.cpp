#include "AmbikaHardwareMidiDialog.h"
#include "AmbikaHardwareMidi.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <chrono>
#include <mutex>
#include <vector>

namespace ambika_plugin
{
    namespace
    {
        using stock_ambika::PatchExchange;

        uint64_t nowMs()
        {
            using namespace std::chrono;
            return static_cast<uint64_t> (duration_cast<milliseconds> (steady_clock::now().time_since_epoch()).count());
        }

        class HardwareMidiControls final : public juce::Component,
                                           private juce::MidiInputCallback,
                                           private juce::Timer
        {
        public:
            HardwareMidiControls (int editedPart, HardwareMidiConfiguration saved,
                                  std::function<void (HardwareMidiConfiguration)> callback, HardwareMidiPanelAccess access)
                : configuration (std::move (saved)), configurationChanged (std::move (callback)), panelAccess (std::move (access))
            {
                for (auto* component : std::initializer_list<juce::Component*> {
                         &inputBox, &outputBox, &partBox, &channelBox, &firmwareBox, &connectButton, &refreshButton,
                         &readButton, &writeButton, &restoreButton, &editValue, &parameterBox,
                         &patchLabel, &monitorLabel, &status, &patchValues, &dumpBox, &captureButton,
                         &saveButton, &loadButton, &sendDumpButton, &recallCardButton, &dumpStatus, &copyToPanel, &sendPanelValue, &copyControlsToPanel, &sendPanelControls })
                    addAndMakeVisible (*component);

                inputBox.setTitle ("Ambika MIDI input");
                inputBox.setTextWhenNothingSelected ("MIDI input from Ambika");
                outputBox.setTitle ("Ambika MIDI output");
                outputBox.setTextWhenNothingSelected ("MIDI output to Ambika");
                partBox.setTitle ("Ambika patch part");
                for (int i = 1; i <= stock_ambika::kPartCount; ++i)
                    partBox.addItem ("Part " + juce::String (i), i);
                partBox.setSelectedId (juce::jlimit (1, stock_ambika::kPartCount, configuration.part > 0 ? configuration.part : editedPart + 1),
                                       juce::dontSendNotification);
                channelBox.setTitle ("Ambika controller monitor channel");
                channelBox.setTextWhenNothingSelected ("Monitor off");
                for (int i = 1; i <= 16; ++i)
                    channelBox.addItem ("Monitor ch. " + juce::String (i), i);
                channelBox.addItem ("Monitor off", 17);
                channelBox.setSelectedId (configuration.monitorChannel, juce::dontSendNotification);
                channelBox.onChange = [this]
                {
                    monitor = {};
                    monitorLabel.setText ({}, juce::dontSendNotification);
                    publishConfiguration();
                };

                firmwareBox.setTitle ("Ambika firmware");
                firmwareBox.addItem ("Stock firmware", 1);
                firmwareBox.addItem ("YAM firmware", 2);
                firmwareBox.setSelectedId (configuration.firmware == stock_ambika::Firmware::yam ? 2 : 1,
                                           juce::dontSendNotification);
                transfer.setFirmware (firmware(), nowMs());
                parameterBox.setTitle ("Ambika parameter");
                populateParameters();
                firmwareBox.onChange = [this]
                {
                    if (input != nullptr)
                    {
                        firmwareBox.setSelectedId (configuration.firmware == stock_ambika::Firmware::yam ? 2 : 1,
                                                   juce::dontSendNotification);
                        return;
                    }
                    transfer.setFirmware (firmware(), nowMs());
                    monitor = {};
                    original.reset();
                    displayedPatch.reset();
                    patchValues.clear();
                    populateParameters();
                    syncParameter();
                    resetBackup();
                    publishConfiguration();
                    updateStatus();
                };
                parameterBox.onChange = [this]
                {
                    if (parameter().object() != transfer.object() && ! transfer.waiting())
                    {
                        transfer.reset (nowMs());
                        original.reset();
                    }
                    syncParameter();
                    updateStatus();
                };
                editValue.setTitle ("Hardware value to send");
                editValue.setSliderStyle (juce::Slider::LinearHorizontal);
                editValue.setTextBoxStyle (juce::Slider::TextBoxRight, false, 42, 24);
                editValue.onValueChange = [this] { updateButtons(); };
                syncParameter();
                status.setJustificationType (juce::Justification::centredLeft);
                patchValues.setTitle ("Hardware parameter readback");
                patchValues.setMultiLine (true);
                patchValues.setReadOnly (true);
                patchValues.setScrollbarsShown (true);

                partBox.onChange = [this]
                {
                    transfer.reset (nowMs());
                    original.reset();
                    resetBackup();
                    publishConfiguration();
                    updateStatus();
                };
                refreshButton.onClick = [this] { refreshPorts(); };
                connectButton.onClick = [this] { if (input != nullptr) disconnect(); else connect(); };
                readButton.onClick = [this] { send (transfer.read (partBox.getSelectedId(), nowMs(), parameter().object())); updateStatus(); };
                writeButton.onClick = [this]
                {
                    send (transfer.editParameter (parameter().offset, juce::roundToInt (editValue.getValue()), nowMs()));
                    updateStatus();
                };
                restoreButton.onClick = [this]
                {
                    if (original)
                        send (transfer.editParameter (parameter().offset, parameter().decode ((*original)[parameter().payloadOffset()]), nowMs()));
                    updateStatus();
                };

                copyToPanel.onClick = [this]
                {
                    if (! copyToPanel.isEnabled() || ! transfer.patch())
                        return;
                    const auto& field = parameter();
                    const int value = field.decode ((*transfer.patch())[field.payloadOffset()]);
                    const bool applied = panelAccess.apply (partBox.getSelectedId() - 1, field.offset, value, firmware());
                    status.setText (applied ? "Copied readback to Shambika Part " + juce::String (partBox.getSelectedId()) + "."
                                            : "This hardware value has no matching Shambika control value.",
                                    juce::dontSendNotification);
                };
                sendPanelValue.onClick = [this]
                {
                    if (! sendPanelValue.isEnabled())
                        return;
                    const auto value = panelAccess.read (partBox.getSelectedId() - 1, parameter().offset, firmware());
                    if (! value || ! parameter().accepts (*value))
                    {
                        status.setText ("This Shambika value is unavailable in the selected firmware.", juce::dontSendNotification);
                        return;
                    }
                    if (auto request = transfer.editParameter (parameter().offset, *value, nowMs()))
                    {
                        send (request);
                        updateStatus();
                    }
                    else
                        status.setText ("The Shambika value matches the hardware readback.", juce::dontSendNotification);
                };
                copyToPanel.setVisible (static_cast<bool> (panelAccess.apply));
                sendPanelValue.setVisible (static_cast<bool> (panelAccess.read));

                copyControlsToPanel.onClick = [this]
                {
                    if (! copyControlsToPanel.isEnabled() || ! transfer.patch())
                        return;
                    const bool copied = panelAccess.applyControls (
                        partBox.getSelectedId() - 1, transfer.object(), *transfer.patch(), firmware());
                    status.setText (copied ? "Copied controls to Shambika Part " + juce::String (partBox.getSelectedId()) + "."
                                           : "A hardware control value has no equivalent in Shambika.",
                                    juce::dontSendNotification);
                };
                sendPanelControls.onClick = [this]
                {
                    if (! sendPanelControls.isEnabled() || ! transfer.patch())
                        return;
                    const auto values = panelAccess.readControls (
                        partBox.getSelectedId() - 1, transfer.object(), *transfer.patch(), firmware());
                    if (! values)
                    {
                        status.setText ("A Shambika control value is unavailable in the selected firmware.", juce::dontSendNotification);
                        return;
                    }
                    if (auto request = transfer.editControls (*values, nowMs()))
                    {
                        send (request);
                        updateStatus();
                    }
                    else
                        status.setText ("The Shambika controls match the hardware readback.", juce::dontSendNotification);
                };
                copyControlsToPanel.setVisible (static_cast<bool> (panelAccess.applyControls));
                sendPanelControls.setVisible (static_cast<bool> (panelAccess.readControls));

                dumpBox.setTitle ("Ambika backup type");
                const std::array<const char*, 5> dumpNames { "Patch", "Sequence", "Program", "Multi", "Part data" };
                for (size_t i = 0; i < dumpNames.size(); ++i)
                    dumpBox.addItem (dumpNames[i], static_cast<int> (i + 1));
                dumpBox.setSelectedId (1, juce::dontSendNotification);
                dumpBox.onChange = [this] { resetBackup(); updateButtons(); };
                captureButton.onClick = [this]
                {
                    loadedBackup.reset();
                    send (dump.read (dumpType(), partBox.getSelectedId(), nowMs()));
                    updateBackupStatus();
                };
                saveButton.onClick = [this] { chooseBackup (true); };
                loadButton.onClick = [this] { chooseBackup (false); };
                recallCardButton.onClick = [this] { chooseCardRecall(); };
                sendDumpButton.onClick = [this]
                {
                    if (loadedBackup.getSize() == 0)
                        return;
                    auto message = dump.restore (dumpType(), partBox.getSelectedId(), backupBytes(), nowMs());
                    if (! message)
                        return;
                    loadedBackup.reset();
                    transfer.reset (nowMs());
                    original.reset();
                    send (message);
                    updateStatus();
                    updateBackupStatus();
                };

                refreshPorts();
                inputBox.onChange = [this] { publishConfiguration(); };
                outputBox.onChange = [this] { publishConfiguration(); };
                updateStatus();
                setSize (560, panelAccess.readControls || panelAccess.applyControls ? 605 : 570);
            }

            ~HardwareMidiControls() override { disconnect(); }

            void resized() override
            {
                auto area = getLocalBounds().reduced (14);
                auto row = [&area] { return area.removeFromTop (35).withHeight (28); };
                inputBox.setBounds (row());
                outputBox.setBounds (row());
                auto ports = row();
                connectButton.setBounds (ports.removeFromLeft (115));
                ports.removeFromLeft (8);
                refreshButton.setBounds (ports.removeFromLeft (110));
                ports.removeFromLeft (8);
                firmwareBox.setBounds (ports.removeFromLeft (150));
                auto target = row();
                partBox.setBounds (target.removeFromLeft (125));
                target.removeFromLeft (8);
                readButton.setBounds (target.removeFromLeft (118));
                target.removeFromLeft (8);
                channelBox.setBounds (target);
                auto value = row();
                parameterBox.setBounds (value.removeFromLeft (185));
                value.removeFromLeft (8);
                editValue.setBounds (value);
                auto actions = row();
                writeButton.setBounds (actions.removeFromLeft (155));
                actions.removeFromLeft (8);
                restoreButton.setBounds (actions.removeFromLeft (145));
                if (panelAccess.read || panelAccess.apply)
                {
                    auto panelActions = row();
                    copyToPanel.setBounds (panelActions.removeFromLeft (215));
                    panelActions.removeFromLeft (8);
                    sendPanelValue.setBounds (panelActions.removeFromLeft (215));
                }
                if (panelAccess.readControls || panelAccess.applyControls)
                {
                    auto controls = row();
                    copyControlsToPanel.setBounds (controls.removeFromLeft (245));
                    controls.removeFromLeft (8);
                    sendPanelControls.setBounds (controls.removeFromLeft (245));
                }
                auto feedback = row();
                patchLabel.setBounds (feedback.removeFromLeft (200));
                monitorLabel.setBounds (feedback);
                status.setBounds (area.removeFromTop (43));
                auto backup = area.removeFromBottom (38);
                dumpStatus.setBounds (backup);
                auto backupActions = area.removeFromBottom (33).withHeight (28);
                loadButton.setBounds (backupActions.removeFromLeft (119));
                backupActions.removeFromLeft (8);
                sendDumpButton.setBounds (backupActions.removeFromLeft (170));
                backupActions.removeFromLeft (8);
                recallCardButton.setBounds (backupActions.removeFromLeft (145));
                auto backupSelection = area.removeFromBottom (33).withHeight (28);
                dumpBox.setBounds (backupSelection.removeFromLeft (115));
                backupSelection.removeFromLeft (8);
                captureButton.setBounds (backupSelection.removeFromLeft (125));
                backupSelection.removeFromLeft (8);
                saveButton.setBounds (backupSelection.removeFromLeft (120));
                patchValues.setBounds (area.reduced (0, 5));
            }

            void disconnect()
            {
                const bool writeSent = dump.state() == stock_ambika::DumpExchange::State::sending
                                    || dump.state() == stock_ambika::DumpExchange::State::verifying
                                    || transfer.state() == PatchExchange::State::settling
                                    || transfer.state() == PatchExchange::State::verifying;
                stopTimer();
                pendingCardRecall.reset();
                recallSettlesAt = 0;
                if (cardPrompt != nullptr)
                {
                    cardPrompt->exitModalState (0);
                    cardPrompt = nullptr;
                }
                if (input != nullptr)
                    input->stop();
                input.reset();
                if (output != nullptr)
                {
                    output->clearAllPendingMessages();
                    output->stopBackgroundThread();
                }
                output.reset();
                {
                    const std::scoped_lock lock (queueMutex);
                    pending.clear();
                    overflow = false;
                }
                transfer.reset (nowMs());
                original.reset();
                resetBackup();
                monitor = {};
                monitorLabel.setText ({}, juce::dontSendNotification);
                updateStatus();
                if (writeSent)
                    status.setText ("Disconnected before verification. Read the hardware before retrying.",
                                    juce::dontSendNotification);
            }

        private:
            bool canRequest() const
            {
                const auto now = nowMs();
                return input != nullptr && chooser == nullptr && cardPrompt == nullptr && now >= recallSettlesAt
                    && transfer.canRequest (now) && dump.canRequest (now);
            }

            void chooseCardRecall()
            {
                if (! recallCardButton.isEnabled())
                    return;
                const auto kind = dumpType();
                const int part = partBox.getSelectedId();
                auto* alert = new juce::AlertWindow ("Recall an Ambika SD slot",
                    kind == stock_ambika::Object::multi ? juce::String ("Recall replaces all six active parts.")
                        : "Recall replaces the active program on Part " + juce::String (part) + ".",
                    juce::MessageBoxIconType::NoIcon, this);
                juce::StringArray banks;
                for (int bank = 0; bank < 26; ++bank)
                    banks.add (juce::String::charToString (static_cast<juce::juce_wchar> ('A' + bank)));
                alert->addComboBox ("bank", banks, "Bank");
                alert->getComboBoxComponent ("bank")->setSelectedItemIndex (0, juce::dontSendNotification);
                alert->addTextEditor ("slot", "0", "Slot (000–127)");
                alert->addButton ("Recall", 1, juce::KeyPress (juce::KeyPress::returnKey));
                alert->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                const juce::Component::SafePointer<HardwareMidiControls> self (this);
                const juce::Component::SafePointer<juce::AlertWindow> prompt (alert);
                cardPrompt = alert;
                updateButtons();
                alert->enterModalState (true, juce::ModalCallbackFunction::create ([self, prompt, kind, part] (int result)
                {
                    if (self == nullptr)
                        return;
                    self->cardPrompt = nullptr;
                    self->updateButtons();
                    if (result != 1 || prompt == nullptr || ! self->canRequest())
                        return;
                    const auto text = prompt->getTextEditorContents ("slot").trim();
                    const stock_ambika::CardRecall request { kind, part,
                        prompt->getComboBoxComponent ("bank")->getSelectedItemIndex(), text.getIntValue() };
                    if (text.isEmpty() || text.length() > 3 || text.containsAnyOf ("+-")
                        || ! text.containsOnly ("0123456789") || ! request.valid())
                    {
                        self->dumpStatus.setText ("Enter a card slot from 000 through 127.", juce::dontSendNotification);
                        return;
                    }
                    self->beginCardRecall (request);
                }), true);
            }

            void beginCardRecall (stock_ambika::CardRecall recall)
            {
                if (auto request = dump.read (stock_ambika::Object::multi, recall.part, nowMs()))
                {
                    pendingCardRecall = recall;
                    send (request);
                    dumpStatus.setText ("Reading hardware routing before recall.", juce::dontSendNotification);
                    updateButtons();
                }
            }

            void finishCardRecall()
            {
                using State = stock_ambika::DumpExchange::State;
                if (dump.state() == State::reading)
                    return;
                if (dump.state() != State::ready)
                {
                    pendingCardRecall.reset();
                    dumpStatus.setText ("No complete multi reply. Card recall was cancelled.", juce::dontSendNotification);
                    updateButtons();
                    return;
                }

                const auto address = stock_ambika::resolveCardRecall (*pendingCardRecall, dump.captured().front());
                pendingCardRecall.reset();
                dump.reset (nowMs());
                if (! address)
                {
                    dumpStatus.setText ("No exclusive MIDI channel for this part. Card recall was cancelled.", juce::dontSendNotification);
                    updateButtons();
                    return;
                }

                juce::MidiBuffer messages;
                messages.addEvent (juce::MidiMessage::controllerEvent (address->channel, 0, address->bank), 0);
                messages.addEvent (juce::MidiMessage::programChange (address->channel, address->program), 4);
                output->sendBlockOfMessages (messages, juce::Time::getMillisecondCounter() + 4.0, 1000.0);
                recallSettlesAt = nowMs() + 1000;
                transfer.reset (nowMs());
                original.reset();
                loadedBackup.reset();
                updateStatus();
                dumpStatus.setText ("Card recall sent. Read the active data to check the hardware.",
                                    juce::dontSendNotification);
            }

            stock_ambika::Object dumpType() const
            {
                return static_cast<stock_ambika::Object> (dumpBox.getSelectedId());
            }

            std::span<const uint8_t> backupBytes() const
            {
                return { static_cast<const uint8_t*> (loadedBackup.getData()), loadedBackup.getSize() };
            }

            void resetBackup()
            {
                dump.reset (nowMs());
                loadedBackup.reset();
                updateBackupStatus();
            }

            void updateBackupStatus()
            {
                using State = stock_ambika::DumpExchange::State;
                const char* label = "";
                switch (dump.state())
                {
                    case State::idle: break;
                    case State::reading: label = "Receiving the active hardware backup."; break;
                    case State::ready: label = "Backup complete. Save it as a SysEx file."; break;
                    case State::sending: label = "Sending to active hardware memory."; break;
                    case State::verifying: label = "Checking hardware readback against the file."; break;
                    case State::verified: label = "Backup restored and verified byte for byte."; break;
                    case State::mismatch: label = "Readback differs. Capture the hardware before retrying."; break;
                    case State::timedOut: label = "Transfer timed out. Capture the hardware before retrying."; break;
                }
                dumpStatus.setText (juce::String::fromUTF8 (label), juce::dontSendNotification);
                updateButtons();
            }

            void chooseBackup (bool save)
            {
                if (chooser != nullptr)
                    return;
                chooser = std::make_unique<juce::FileChooser> (save ? "Save stock Ambika backup" : "Load stock Ambika backup",
                                                             juce::File(), "*.syx");
                const int mode = save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                                      : juce::FileBrowserComponent::openMode;
                juce::Component::SafePointer<HardwareMidiControls> safe (this);
                chooser->launchAsync (mode | juce::FileBrowserComponent::canSelectFiles, [safe, save] (const juce::FileChooser& dialog)
                {
                    if (safe == nullptr)
                        return;
                    const auto file = dialog.getResult();
                    if (file != juce::File())
                        safe->handleBackupFile (save, file);
                    // Release the chooser after its completion callback has returned.
                    juce::MessageManager::callAsync ([safe]
                    {
                        if (safe != nullptr)
                        {
                            safe->chooser.reset();
                            safe->updateButtons();
                        }
                    });
                });
                updateButtons();
            }

            void handleBackupFile (bool save, juce::File file)
            {
                if (save)
                {
                    juce::MemoryBlock bytes;
                    for (const auto& object : dump.captured())
                    {
                        const auto frame = stock_ambika::objectFrame (object.type, object.alias, std::span (object.data).first (object.size()));
                        bytes.append (frame.bytes.data(), frame.size);
                    }
                    const bool saved = bytes.getSize() != 0 && file.replaceWithData (bytes.getData(), bytes.getSize());
                    dumpStatus.setText (saved ? "Backup saved." : "Could not save the backup.", juce::dontSendNotification);
                    return;
                }
                loadedBackup.reset();
                constexpr int maxBackupSize = (1 + 2 * stock_ambika::kPartCount) * (11 + 2 * 112);
                if (file.getSize() > 0 && file.getSize() <= maxBackupSize && file.loadFileAsData (loadedBackup)
                    && stock_ambika::parseDump (dumpType(), backupBytes()))
                {
                    const auto target = dumpType() == stock_ambika::Object::multi
                                      ? juce::String ("all six active parts")
                                      : "active part " + juce::String (partBox.getSelectedId());
                    dumpStatus.setText ("Loaded " + file.getFileName() + ". Send replaces " + target + ".",
                                        juce::dontSendNotification);
                }
                else
                {
                    loadedBackup.reset();
                    dumpStatus.setText ("File does not match this backup type or contains invalid SysEx.", juce::dontSendNotification);
                }
            }

            void refreshPorts()
            {
                inputs = juce::MidiInput::getAvailableDevices();
                outputs = juce::MidiOutput::getAvailableDevices();
                const auto populate = [] (juce::ComboBox& box, const auto& devices, const juce::String& id)
                {
                    box.clear (juce::dontSendNotification);
                    for (int i = 0; i < devices.size(); ++i)
                    {
                        box.addItem (devices[i].name, i + 1);
                        if (devices[i].identifier == id)
                            box.setSelectedId (i + 1, juce::dontSendNotification);
                    }
                };
                populate (inputBox, inputs, configuration.inputId);
                populate (outputBox, outputs, configuration.outputId);
            }

            void publishConfiguration()
            {
                const int in = inputBox.getSelectedId() - 1;
                const int out = outputBox.getSelectedId() - 1;
                configuration = {
                    in >= 0 && in < inputs.size() ? inputs[in].identifier : configuration.inputId,
                    out >= 0 && out < outputs.size() ? outputs[out].identifier : configuration.outputId,
                    partBox.getSelectedId(), channelBox.getSelectedId(), firmware()
                };
                if (configurationChanged)
                    configurationChanged (configuration);
            }

            void connect()
            {
                const int in = inputBox.getSelectedId() - 1;
                const int out = outputBox.getSelectedId() - 1;
                if (in < 0 || in >= inputs.size() || out < 0 || out >= outputs.size())
                {
                    status.setText ("Select both MIDI ports.", juce::dontSendNotification);
                    return;
                }
                output = juce::MidiOutput::openDevice (outputs[out].identifier);
                if (output != nullptr)
                    input = juce::MidiInput::openDevice (inputs[in].identifier, this);
                if (input == nullptr)
                {
                    disconnect();
                    status.setText ("Could not open the selected MIDI ports.", juce::dontSendNotification);
                    return;
                }
                output->startBackgroundThread();
                input->start();
                startTimer (20);
                updateStatus();
            }

            void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& incoming) override
            {
                if (! incoming.isController()
                    && (! incoming.isSysEx() || incoming.getRawDataSize() > (int) stock_ambika::Frame{}.bytes.size()))
                    return;
                const std::scoped_lock lock (queueMutex);
                if (pending.size() >= 96)
                    overflow = true;
                else
                    pending.push_back (incoming);
            }

            void send (const std::optional<stock_ambika::Frame>& frame)
            {
                if (frame && output != nullptr)
                {
                    juce::MidiBuffer messages;
                    messages.addEvent (juce::MidiMessage (frame->bytes.data(), (int) frame->size), 0);
                    output->sendBlockOfMessages (messages, juce::Time::getMillisecondCounter() + 4.0, 1000.0);
                }
            }

            void timerCallback() override
            {
                std::vector<juce::MidiMessage> messages;
                bool lostMessages;
                {
                    const std::scoped_lock lock (queueMutex);
                    messages.swap (pending);
                    lostMessages = overflow;
                }
                if (lostMessages)
                {
                    disconnect();
                    status.setText ("MIDI input overflowed. Reconnect and read the hardware.", juce::dontSendNotification);
                    return;
                }

                const auto before = transfer.state();
                const auto backupBefore = dump.state();
                for (const auto& message : messages)
                {
                    if (message.isSysEx())
                    {
                        const std::span<const uint8_t> bytes { message.getRawData(), (size_t) message.getRawDataSize() };
                        if (dump.waiting())
                            dump.receive (bytes, nowMs());
                        else
                            send (transfer.receive (bytes, nowMs()));
                    }
                    else if (! transfer.waiting() && message.getChannel() == channelBox.getSelectedId())
                    {
                        if (const auto value = monitor.receive (message.getControllerNumber(), message.getControllerValue(), firmware()))
                            monitorLabel.setText ("Hardware " + juce::String (stock_ambika::findParameter (value->offset, firmware())->name)
                                                    + " " + juce::String (value->value), juce::dontSendNotification);
                    }
                }
                send (dump.tick (nowMs()));
                if (dump.state() != backupBefore)
                {
                    if (pendingCardRecall)
                        finishCardRecall();
                    else
                        updateBackupStatus();
                }
                send (transfer.tick (nowMs()));
                if (transfer.state() != before)
                {
                    if (const auto& patch = transfer.patch())
                    {
                        if (! original && transfer.state() == PatchExchange::State::ready)
                            original = *patch;
                        syncParameter();
                    }
                    updateStatus();
                }
                else
                    updateButtons();
            }

            stock_ambika::Firmware firmware() const
            {
                return firmwareBox.getSelectedId() == 2 ? stock_ambika::Firmware::yam : stock_ambika::Firmware::stock;
            }

            void populateParameters()
            {
                const int selected = parameterBox.getSelectedId();
                parameterBox.clear (juce::dontSendNotification);
                for (const auto& field : stock_ambika::parametersFor (firmware()))
                    parameterBox.addItem (field.name, field.offset + 1);
                parameterBox.setSelectedId (stock_ambika::findParameter (selected - 1, firmware()) != nullptr
                    ? selected : stock_ambika::kResonanceOffset + 1, juce::dontSendNotification);
            }

            const stock_ambika::Parameter& parameter() const
            {
                return *stock_ambika::findParameter (parameterBox.getSelectedId() - 1, firmware());
            }

            void syncParameter()
            {
                const auto& field = parameter();
                editValue.setRange (field.minimum, field.maximum, 1);
                if (const auto& patch = transfer.patch())
                    editValue.setValue (field.decode ((*patch)[field.payloadOffset()]), juce::dontSendNotification);
            }

            void updateButtons()
            {
                const bool connected = input != nullptr;
                const bool waiting = transfer.waiting() || dump.waiting() || chooser != nullptr || cardPrompt != nullptr || nowMs() < recallSettlesAt;
                const auto& patch = transfer.patch();
                const bool canSend = canRequest();
                const bool editable = canSend && patch && transfer.object() == parameter().object() && (transfer.state() == PatchExchange::State::ready
                                                          || transfer.state() == PatchExchange::State::verified);
                connectButton.setButtonText (connected ? "Disconnect" : "Connect");
                refreshButton.setEnabled (! connected);
                inputBox.setEnabled (! connected);
                firmwareBox.setEnabled (! connected && ! waiting);
                outputBox.setEnabled (! connected);
                partBox.setEnabled (! waiting);
                dumpBox.setEnabled (! waiting);
                captureButton.setEnabled (canSend);
                saveButton.setEnabled (! waiting && dump.state() == stock_ambika::DumpExchange::State::ready);
                loadButton.setEnabled (! waiting);
                recallCardButton.setEnabled (canSend && (dumpType() == stock_ambika::Object::program || dumpType() == stock_ambika::Object::multi));
                sendDumpButton.setEnabled (canSend && loadedBackup.getSize() > 0);
                readButton.setButtonText (parameter().object() == stock_ambika::Object::part ? "Read part" : "Read patch");
                readButton.setEnabled (canSend);
                parameterBox.setEnabled (! waiting);
                editValue.setEnabled (editable);
                copyToPanel.setEnabled (editable && static_cast<bool> (panelAccess.apply));
                sendPanelValue.setEnabled (editable && static_cast<bool> (panelAccess.read));
                const juce::String objectName = parameter().object() == stock_ambika::Object::patch ? "patch" : "part";
                copyControlsToPanel.setButtonText ("Copy " + objectName + " controls to Shambika");
                sendPanelControls.setButtonText ("Send Shambika " + objectName + " controls");
                copyControlsToPanel.setEnabled (editable && static_cast<bool> (panelAccess.applyControls));
                sendPanelControls.setEnabled (editable && static_cast<bool> (panelAccess.readControls));
                const auto& field = parameter();
                writeButton.setEnabled (editable && juce::roundToInt (editValue.getValue()) != field.decode ((*patch)[field.payloadOffset()]));
                restoreButton.setEnabled (editable && original && (*original)[field.payloadOffset()] != (*patch)[field.payloadOffset()]
                                          && field.accepts (field.decode ((*original)[field.payloadOffset()])));
            }

            void updateStatus()
            {
                using State = PatchExchange::State;
                const char* label = "Choose the firmware and both MIDI ports, then connect.";
                switch (transfer.state())
                {
                    case State::idle: if (input != nullptr) label = "Connected. Read the selected part."; break;
                    case State::reading: label = "Reading the active patch…"; break;
                    case State::ready: label = "Read complete. Select a parameter and a value to send."; break;
                    case State::checking: label = "Checking that the hardware patch still matches…"; break;
                    case State::settling: label = "Edit sent. Waiting for the hardware…"; break;
                    case State::verifying: label = "Verifying the complete patch…"; break;
                    case State::verified: label = "Verified. Every byte matches the requested edit."; break;
                    case State::changed: label = "Data changed on the hardware. Read it again before sending."; break;
                    case State::mismatch: label = "Readback differs from the edit. Read the hardware before retrying."; break;
                    case State::timedOut: label = "No reply. Check MIDI routing and Ambika's SysEx filter."; break;
                }
                status.setText (juce::String::fromUTF8 (label), juce::dontSendNotification);
                const auto& patch = transfer.patch();
                const auto& field = parameter();
                patchLabel.setText (patch ? "Readback " + juce::String (field.name) + " " + juce::String (field.decode ((*patch)[field.payloadOffset()]))
                                          : juce::String(),
                                    juce::dontSendNotification);
                if (patch != displayedPatch)
                {
                    displayedPatch = patch;
                    juce::String text;
                    if (patch)
                    {
                        for (const auto& entry : stock_ambika::parametersFor (firmware()))
                            if (entry.object() == transfer.object())
                                text << entry.name << "   " << entry.decode ((*patch)[entry.payloadOffset()]) << "\n";
                    }
                    patchValues.setText (text, false);
                }
                updateButtons();
            }

            HardwareMidiConfiguration configuration;
            std::function<void (HardwareMidiConfiguration)> configurationChanged;
            HardwareMidiPanelAccess panelAccess;
            juce::TextButton copyToPanel { "Copy readback to Shambika" }, sendPanelValue { "Send Shambika value" };
            juce::TextButton copyControlsToPanel, sendPanelControls;
            juce::ComboBox inputBox, outputBox, partBox, channelBox, parameterBox, dumpBox, firmwareBox;
            juce::TextButton captureButton { "Capture backup" }, saveButton { "Save backup" };
            juce::TextButton loadButton { "Load backup" }, sendDumpButton { "Send to hardware" }, recallCardButton { "Recall SD slot" };
            std::optional<stock_ambika::CardRecall> pendingCardRecall;
            uint64_t recallSettlesAt = 0;
            juce::Component::SafePointer<juce::AlertWindow> cardPrompt;
            juce::Label dumpStatus;
            juce::MemoryBlock loadedBackup;
            std::unique_ptr<juce::FileChooser> chooser;
            stock_ambika::DumpExchange dump;
            juce::TextButton connectButton { "Connect" }, refreshButton { "Refresh ports" }, readButton { "Read patch" };
            juce::TextButton writeButton { "Send value" }, restoreButton { "Restore original" };
            juce::Slider editValue;
            juce::Label patchLabel, monitorLabel, status;
            juce::TextEditor patchValues;
            juce::Array<juce::MidiDeviceInfo> inputs, outputs;
            std::unique_ptr<juce::MidiInput> input;
            std::unique_ptr<juce::MidiOutput> output;
            std::mutex queueMutex;
            std::vector<juce::MidiMessage> pending;
            bool overflow = false;
            PatchExchange transfer;
            stock_ambika::ParameterMonitor monitor;
            std::optional<stock_ambika::Patch> original;
            std::optional<stock_ambika::Patch> displayedPatch;
        };

        class HardwareMidiDialog final : public juce::DialogWindow
        {
        public:
            HardwareMidiDialog (int part, HardwareMidiConfiguration config,
                                std::function<void (HardwareMidiConfiguration)> callback, HardwareMidiPanelAccess access)
                : DialogWindow ("Ambika MIDI", juce::Colour (0xff252527), true)
            {
                setUsingNativeTitleBar (true);
                setContentOwned (new HardwareMidiControls (part, std::move (config), std::move (callback), std::move (access)), true);
            }

            void closeButtonPressed() override
            {
                static_cast<HardwareMidiControls*> (getContentComponent())->disconnect();
                setVisible (false);
            }
        };
    }

    std::unique_ptr<juce::DialogWindow> createAmbikaHardwareMidiDialog (
        int part, HardwareMidiConfiguration config, std::function<void (HardwareMidiConfiguration)> callback, HardwareMidiPanelAccess access)
    {
        return std::make_unique<HardwareMidiDialog> (part, std::move (config), std::move (callback), std::move (access));
    }
}
