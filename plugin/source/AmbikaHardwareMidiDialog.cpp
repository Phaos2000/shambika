#include "AmbikaHardwareMidiDialog.h"
#include "AmbikaHardwareMidi.h"
#include "AmbikaImport.h"
#include "parameters.h"

#include <juce_audio_devices/juce_audio_devices.h>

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
            explicit HardwareMidiControls (int editedPart)
            {
                for (auto* component : std::initializer_list<juce::Component*> {
                         &inputBox, &outputBox, &partBox, &channelBox, &connectButton, &refreshButton,
                         &readButton, &writeButton, &restoreButton, &editValue, &parameterBox,
                         &patchLabel, &monitorLabel, &status, &patchValues })
                    addAndMakeVisible (*component);

                inputBox.setTitle ("Ambika MIDI input");
                inputBox.setTextWhenNothingSelected ("MIDI input from Ambika");
                outputBox.setTitle ("Ambika MIDI output");
                outputBox.setTextWhenNothingSelected ("MIDI output to Ambika");
                partBox.setTitle ("Ambika patch part");
                for (int i = 1; i <= stock_ambika::kPartCount; ++i)
                    partBox.addItem ("Part " + juce::String (i), i);
                partBox.setSelectedId (juce::jlimit (1, stock_ambika::kPartCount, editedPart + 1),
                                       juce::dontSendNotification);
                channelBox.setTitle ("Ambika controller monitor channel");
                channelBox.setTextWhenNothingSelected ("Monitor off");
                for (int i = 1; i <= 16; ++i)
                    channelBox.addItem ("Monitor ch. " + juce::String (i), i);
                channelBox.addItem ("Monitor off", 17);
                channelBox.setSelectedId (17, juce::dontSendNotification);
                channelBox.onChange = [this] { monitor = {}; monitorLabel.setText ({}, juce::dontSendNotification); };

                parameterBox.setTitle ("Stock patch parameter");
                for (const auto& parameter : stock_ambika::parameters)
                    parameterBox.addItem (parameter.name, parameter.offset + 1);
                parameterBox.setSelectedId (stock_ambika::kResonanceOffset + 1, juce::dontSendNotification);
                parameterBox.onChange = [this] { syncParameter(); updateStatus(); };
                editValue.setTitle ("Patch value to send");
                editValue.setSliderStyle (juce::Slider::LinearHorizontal);
                editValue.setTextBoxStyle (juce::Slider::TextBoxRight, false, 42, 24);
                editValue.onValueChange = [this] { updateButtons(); };
                syncParameter();
                status.setJustificationType (juce::Justification::centredLeft);
                patchValues.setTitle ("Readback patch parameters");
                patchValues.setMultiLine (true);
                patchValues.setReadOnly (true);
                patchValues.setScrollbarsShown (true);

                partBox.onChange = [this]
                {
                    transfer.reset (nowMs());
                    original.reset();
                    updateStatus();
                };
                refreshButton.onClick = [this] { refreshPorts(); };
                connectButton.onClick = [this] { if (input != nullptr) disconnect(); else connect(); };
                readButton.onClick = [this] { send (transfer.read (partBox.getSelectedId(), nowMs())); updateStatus(); };
                writeButton.onClick = [this]
                {
                    send (transfer.editParameter (parameter().offset, juce::roundToInt (editValue.getValue()), nowMs()));
                    updateStatus();
                };
                restoreButton.onClick = [this]
                {
                    if (original)
                        send (transfer.editParameter (parameter().offset, parameter().decode ((*original)[parameter().offset]), nowMs()));
                    updateStatus();
                };

                refreshPorts();
                updateStatus();
                setSize (475, 465);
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
                auto feedback = row();
                patchLabel.setBounds (feedback.removeFromLeft (200));
                monitorLabel.setBounds (feedback);
                status.setBounds (area.removeFromTop (43));
                patchValues.setBounds (area);
            }

            void disconnect()
            {
                const bool writeSent = transfer.state() == PatchExchange::State::settling
                                    || transfer.state() == PatchExchange::State::verifying;
                stopTimer();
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
                monitor = {};
                monitorLabel.setText ({}, juce::dontSendNotification);
                updateStatus();
                if (writeSent)
                    status.setText ("Disconnected before verification. Read the hardware before retrying.",
                                    juce::dontSendNotification);
            }

        private:
            void refreshPorts()
            {
                inputs = juce::MidiInput::getAvailableDevices();
                outputs = juce::MidiOutput::getAvailableDevices();
                const auto populate = [] (juce::ComboBox& box, const auto& devices)
                {
                    box.clear (juce::dontSendNotification);
                    for (int i = 0; i < devices.size(); ++i)
                        box.addItem (devices[i].name, i + 1);
                };
                populate (inputBox, inputs);
                populate (outputBox, outputs);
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
                for (const auto& message : messages)
                {
                    if (message.isSysEx())
                    {
                        send (transfer.receive ({ message.getRawData(), (size_t) message.getRawDataSize() }, nowMs()));
                    }
                    else if (! transfer.waiting() && message.getChannel() == channelBox.getSelectedId())
                    {
                        if (const auto value = monitor.receive (message.getControllerNumber(), message.getControllerValue()))
                            monitorLabel.setText ("Hardware " + juce::String (stock_ambika::findParameter (value->offset)->name)
                                                    + " " + juce::String (value->value), juce::dontSendNotification);
                    }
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

            const stock_ambika::Parameter& parameter() const
            {
                return *stock_ambika::findParameter (parameterBox.getSelectedId() - 1);
            }

            void syncParameter()
            {
                const auto& field = parameter();
                editValue.setRange (field.minimum, field.maximum, 1);
                if (const auto& patch = transfer.patch())
                    editValue.setValue (field.decode ((*patch)[field.offset]), juce::dontSendNotification);
            }

            void updateButtons()
            {
                const bool connected = input != nullptr;
                const bool waiting = transfer.waiting();
                const auto& patch = transfer.patch();
                const bool canRequest = connected && transfer.canRequest (nowMs());
                const bool editable = canRequest && patch && (transfer.state() == PatchExchange::State::ready
                                                          || transfer.state() == PatchExchange::State::verified);
                connectButton.setButtonText (connected ? "Disconnect" : "Connect");
                refreshButton.setEnabled (! connected);
                inputBox.setEnabled (! connected);
                outputBox.setEnabled (! connected);
                partBox.setEnabled (! waiting);
                readButton.setEnabled (canRequest);
                parameterBox.setEnabled (! waiting);
                editValue.setEnabled (editable);
                const auto& field = parameter();
                writeButton.setEnabled (editable && juce::roundToInt (editValue.getValue()) != field.decode ((*patch)[field.offset]));
                restoreButton.setEnabled (editable && original && (*original)[field.offset] != (*patch)[field.offset]
                                          && field.accepts (field.decode ((*original)[field.offset])));
            }

            void updateStatus()
            {
                using State = PatchExchange::State;
                const char* label = "Choose both MIDI ports and connect.";
                switch (transfer.state())
                {
                    case State::idle: if (input != nullptr) label = "Connected. Read the selected part."; break;
                    case State::reading: label = "Reading the active patch…"; break;
                    case State::ready: label = "Patch read. Select a parameter and a value to send."; break;
                    case State::checking: label = "Checking that the hardware patch still matches…"; break;
                    case State::settling: label = "Edit sent. Waiting for the hardware…"; break;
                    case State::verifying: label = "Verifying the complete patch…"; break;
                    case State::verified: label = "Verified. Every patch byte matches the requested edit."; break;
                    case State::changed: label = "Patch changed on the hardware. Read it again before sending."; break;
                    case State::mismatch: label = "Readback differs from the edit. Read the hardware before retrying."; break;
                    case State::timedOut: label = "No patch reply. Check MIDI routing and Ambika's SysEx filter."; break;
                }
                status.setText (juce::String::fromUTF8 (label), juce::dontSendNotification);
                const auto& patch = transfer.patch();
                const auto& field = parameter();
                patchLabel.setText (patch ? "Readback " + juce::String (field.name) + " " + juce::String (field.decode ((*patch)[field.offset]))
                                          : juce::String(),
                                    juce::dontSendNotification);
                if (patch != displayedPatch)
                {
                    displayedPatch = patch;
                    juce::String text;
                    if (patch)
                    {
                        using namespace ambika::plugin;
                        const auto values = ambika_format::toEngineValues (patch->data(), nullptr);
                        for (int i = 0; i < NumParameters(); ++i)
                        {
                            const auto& info = GetParameter (i);
                            if (info.target == TARGET_PATCH && info.address < 104)
                                text << info.group << " / " << info.name << "   " << values[(size_t) i] << "\n";
                        }
                    }
                    patchValues.setText (text, false);
                }
                updateButtons();
            }

            juce::ComboBox inputBox, outputBox, partBox, channelBox, parameterBox;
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
            explicit HardwareMidiDialog (int part)
                : DialogWindow ("Stock Ambika MIDI", juce::Colour (0xff252527), true)
            {
                setUsingNativeTitleBar (true);
                setContentOwned (new HardwareMidiControls (part), true);
            }

            void closeButtonPressed() override
            {
                static_cast<HardwareMidiControls*> (getContentComponent())->disconnect();
                setVisible (false);
            }
        };
    }

    std::unique_ptr<juce::DialogWindow> createAmbikaHardwareMidiDialog (int part)
    {
        return std::make_unique<HardwareMidiDialog> (part);
    }
}
