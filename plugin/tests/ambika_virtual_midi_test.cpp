#include "AmbikaHardwareMidiDialog.h"

#include <juce_audio_devices/juce_audio_devices.h>

#include <array>
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <vector>

namespace
{
    void require (bool condition, const char* message)
    {
        if (! condition)
        {
            std::cerr << "FAIL: " << message << '\n';
            std::exit (1);
        }
    }

    using Patch = std::array<uint8_t, 112>;
    constexpr std::array<uint8_t, 6> header { 0xf0, 0, 0x21, 2, 0, 4 };

    class VirtualAmbika final : private juce::MidiInputCallback
    {
    public:
        VirtualAmbika (int offset, bool card) : testedOffset (offset), expectsCardRecall (card)
        {
            for (size_t part = 0; part < parts.size(); ++part)
                for (size_t offset = 0; offset < parts[part].size(); ++offset)
                    parts[part][offset] = static_cast<uint8_t> (part + offset);
            parts[2][static_cast<size_t> (testedOffset)] = 5;
            receive = juce::MidiInput::createNewDevice ("Shambika QA to Ambika", this);
            transmit = juce::MidiOutput::createNewDevice ("Shambika QA from Ambika");
            require (receive != nullptr && transmit != nullptr, "open virtual MIDI endpoints");
            receive->start();
        }

        ~VirtualAmbika() override { receive->stop(); }

        void service()
        {
            std::vector<juce::MidiMessage> messages;
            {
                const std::scoped_lock lock (mutex);
                messages.swap (pending);
            }
            for (const auto& message : messages)
            {
                ++messagesReceived;
                if (expectsCardRecall && message.isController())
                {
                    require (message.getChannel() == 3 && message.getControllerNumber() == 0
                             && message.getControllerValue() == 25, "recall sends bank Z on the exclusive channel");
                    receivedCardBank = true;
                    continue;
                }
                if (expectsCardRecall && message.isProgramChange())
                {
                    require (receivedCardBank && message.getChannel() == 3 && message.getProgramChangeNumber() == 127,
                             "recall sends slot 127 after Bank Select");
                    ++cardRecalls;
                    continue;
                }
                const auto* data = message.getRawData();
                const auto size = message.getRawDataSize();
                require (size >= 11 && std::equal (header.begin(), header.end(), data), "stock SysEx frame");
                require (data[size - 1] == 0xf7, "complete stock frame");
                if (data[6] == 0x14)
                {
                    require (data[7] == 0 && size == 11 && data[8] == 0 && data[9] == 0, "global multi request");
                    std::array<uint8_t, 56> multi {};
                    multi[24] = 120;
                    for (int i = 0; i < 6; ++i)
                        multi[static_cast<size_t> (4 * i)] = static_cast<uint8_t> (i + 1);
                    reply (multi, 4, 0);
                    for (int i = 0; i < 6; ++i)
                    {
                        reply (parts[(size_t) i], 1, i + 1);
                        reply (partData, 5, i + 1);
                    }
                    ++multiReads;
                    continue;
                }
                require (data[7] == 3, "address part 3 explicitly");
                if (data[6] == 0x15)
                {
                    require (size == 11 && data[8] == 0 && data[9] == 0, "part data request");
                    reply (partData, 5, 0);
                    ++partReads;
                    continue;
                }
                if (data[6] == 0x11)
                {
                    require (size == 11 && data[8] == 0 && data[9] == 0, "empty request checksum");
                    reply (parts[2]);
                    ++reads;
                    continue;
                }

                require (data[6] == 1 && size == 235, "stock 112-byte patch write");
                unsigned sum = 0;
                Patch updated {};
                for (size_t i = 0; i < updated.size(); ++i)
                {
                    require (data[8 + 2 * i] < 16 && data[9 + 2 * i] < 16, "valid write nibbles");
                    updated[i] = static_cast<uint8_t> (16 * data[8 + 2 * i] + data[9 + 2 * i]);
                    sum += updated[i];
                    require (i == static_cast<size_t> (testedOffset) || updated[i] == parts[2][i], "preserve every unrelated patch byte");
                }
                require (data[232] == ((sum >> 4) & 15) && data[233] == (sum & 15), "write checksum");
                require (updated[static_cast<size_t> (testedOffset)] == (writes == 0 ? 233 : 5), "signed tune byte and original restore");
                parts[2] = updated;
                ++writes;
            }
        }

        void knob (int value)
        {
            parts[2][static_cast<size_t> (testedOffset)] = static_cast<uint8_t> (value);
            const std::array<std::pair<int, int>, 4> entry {{ { 99, 0 }, { 98, testedOffset }, { 6, 1 }, { 38, value & 127 } }};
            for (const auto& [control, data] : entry)
                transmit->sendMessageNow (juce::MidiMessage::controllerEvent (3, control, data));
        }

        std::array<Patch, 6> parts {};
        int reads = 0, writes = 0, messagesReceived = 0, partReads = 0, multiReads = 0, cardRecalls = 0;

    private:
        void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
        {
            const std::scoped_lock lock (mutex);
            pending.push_back (m);
        }

        template <size_t Size>
        void reply (const std::array<uint8_t, Size>& payload, uint8_t type = 1, uint8_t alias = 0)
        {
            std::vector<uint8_t> frame (header.begin(), header.end());
            frame.insert (frame.end(), { type, alias });
            unsigned sum = 0;
            for (auto byte : payload)
            {
                frame.push_back (byte >> 4);
                frame.push_back (byte & 15);
                sum += byte;
            }
            frame.push_back ((sum >> 4) & 15);
            frame.push_back (sum & 15);
            frame.push_back (0xf7);
            transmit->sendMessageNow (juce::MidiMessage (frame.data(), static_cast<int> (frame.size())));
        }

        const int testedOffset;
        const bool expectsCardRecall;
        bool receivedCardBank = false;
        std::array<uint8_t, 84> partData { 97 };
        std::mutex mutex;
        std::vector<juce::MidiMessage> pending;
        std::unique_ptr<juce::MidiInput> receive;
        std::unique_ptr<juce::MidiOutput> transmit;
    };

    template <class T, class Match>
    T& find (juce::Component& parent, Match&& matches)
    {
        for (auto* child : parent.getChildren())
            if (auto* typed = dynamic_cast<T*> (child); typed != nullptr && matches (*typed))
                return *typed;
        require (false, "find the real hardware dialog control");
        std::abort();
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    auto* dispatcher = juce::MessageManager::getInstance();
    const juce::String mode = argc == 2 ? juce::String (argv[1]) : juce::String();
    if (mode == "--peer" || mode == "--peer-yam" || mode == "--peer-card")
    {
        const bool card = mode == "--peer-card";
        VirtualAmbika device (mode == "--peer-yam" ? 105 : 3, card);
        const auto original = device.parts;
        int cyclesAfterEdit = 0;
        for (int cycle = 0; cycle < 1800; ++cycle)
        {
            dispatcher->runDispatchLoopUntil (10);
            device.service();
            if (device.reads == 3 && device.writes == 1 && ++cyclesAfterEdit == 30)
                device.knob (-31);
            if (device.reads == 6 && device.partReads == 1 && device.multiReads == (card ? 2 : 1)
                && device.cardRecalls == (card ? 1 : 0))
            {
                require (device.writes == 2 && device.parts == original, "every patch restored");
                require (device.messagesReceived == (card ? 13 : 10), "monitor must not echo MIDI");
                dispatcher->runDispatchLoopUntil (200);
                std::cout << "PASS: peer observed six patch reads, two exact writes, one part read, one multi dump and no MIDI echo\n";
                return 0;
            }
        }
        require (false, "complete the peer exchange before timeout");
    }

    using ambika_plugin::stock_ambika::Firmware;
    const bool yam = mode == "--yam";
    const bool card = mode == "--card";
    const int testedOffset = yam ? 105 : 3;
    const juce::String testedName = yam ? "Filter cutoff tracking" : "Oscillator 1 tune";
    const auto expectedFirmware = yam ? Firmware::yam : Firmware::stock;
    juce::ChildProcess peer;
    const auto executable = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    require (peer.start (juce::StringArray { executable.getFullPathName(), yam ? "--peer-yam" : card ? "--peer-card" : "--peer" }), "start virtual MIDI peer");
    int panelTune = 0, panelVolume = 0;
    auto dialog = ambika_plugin::createAmbikaHardwareMidiDialog (2, {}, {}, {
        [&] (int part, int offset, Firmware firmware) -> std::optional<int>
        {
            require (firmware == expectedFirmware && part == 2 && offset == testedOffset, "panel send targets Part 3 oscillator tune");
            return panelTune;
        },
        [&] (int part, int offset, int value, Firmware firmware)
        {
            require (firmware == expectedFirmware && part == 2 && (offset == testedOffset || offset == 112), "copy targets the matching synth part and control");
            (offset == testedOffset ? panelTune : panelVolume) = value;
            return true;
        },
        [&] (int part, ambika_plugin::stock_ambika::Object object, const ambika_plugin::stock_ambika::Patch& hardware, Firmware firmware)
            -> std::optional<ambika_plugin::stock_ambika::Patch>
        {
            require (firmware == expectedFirmware && part == 2 && object == ambika_plugin::stock_ambika::Object::patch, "grouped send targets part 3 patch controls");
            auto updated = hardware;
            updated[static_cast<size_t> (testedOffset)] = static_cast<uint8_t> (panelTune);
            return updated;
        },
        [&] (int part, ambika_plugin::stock_ambika::Object object, const ambika_plugin::stock_ambika::Patch& hardware, Firmware firmware)
        {
            require (firmware == expectedFirmware && part == 2 && object == ambika_plugin::stock_ambika::Object::patch, "grouped copy targets part 3 patch controls");
            panelTune = static_cast<int8_t> (hardware[static_cast<size_t> (testedOffset)]);
            return true;
        }
    });
    auto& panel = *dialog->getContentComponent();
    const auto runUntil = [&] (const auto& predicate)
    {
        for (int cycle = 0; cycle < 300; ++cycle)
        {
            dispatcher->runDispatchLoopUntil (10);
            if (predicate())
                return true;
        }
        return false;
    };
    const auto combo = [&] (const char* title) -> juce::ComboBox&
    {
        return find<juce::ComboBox> (panel, [title] (auto& c) { return c.getTitle() == title; });
    };
    const auto selectPort = [] (juce::ComboBox& box, const char* name)
    {
        for (int i = 0; i < box.getNumItems(); ++i)
            if (box.getItemText (i) == name)
            {
                box.setSelectedItemIndex (i, juce::dontSendNotification);
                return;
            }
        require (false, "enumerate the matching virtual port");
    };
    const auto click = [&] (const char* label)
    {
        auto& button = find<juce::TextButton> (panel, [label] (auto& b) { return b.getButtonText() == label; });
        require (runUntil ([&] { return button.isEnabled(); }), label);
        button.onClick();
    };
    const auto labelContains = [&] (const juce::String& text)
    {
        for (auto* child : panel.getChildren())
            if (const auto* label = dynamic_cast<juce::Label*> (child); label && label->getText().contains (text))
                return true;
        return false;
    };

    const auto deviceExists = [] (const auto& list, const char* name)
    {
        return std::any_of (list.begin(), list.end(), [name] (const auto& port) { return port.name == name; });
    };
    require (runUntil ([&]
    {
        return deviceExists (juce::MidiInput::getAvailableDevices(), "Shambika QA from Ambika")
            && deviceExists (juce::MidiOutput::getAvailableDevices(), "Shambika QA to Ambika");
    }), "discover the peer's CoreMIDI endpoints");
    auto& firmwareBox = combo ("Ambika firmware");
    require (firmwareBox.isEnabled(), "firmware choice is available while disconnected");
    auto& parameterMenu = combo ("Ambika parameter");
    if (yam)
    {
        firmwareBox.setSelectedId (2, juce::sendNotificationSync);
        parameterMenu.setSelectedId (106, juce::sendNotificationSync);
        require (parameterMenu.getText() == "Filter cutoff tracking", "YAM tracking control is selectable");
        firmwareBox.setSelectedId (1, juce::sendNotificationSync);
        require (parameterMenu.getSelectedId() == 18, "switching back to stock clears the YAM-only selection");
        firmwareBox.setSelectedId (2, juce::sendNotificationSync);
    }
    click ("Refresh ports");
    selectPort (combo ("Ambika MIDI input"), "Shambika QA from Ambika");
    selectPort (combo ("Ambika MIDI output"), "Shambika QA to Ambika");
    click ("Connect");
    require (! firmwareBox.isEnabled(), "firmware cannot change while a hardware port is open");
    combo ("Ambika controller monitor channel").setSelectedId (3);
    combo ("Ambika parameter").setSelectedId (testedOffset + 1, juce::sendNotificationSync);
    click ("Read patch");
    require (runUntil ([&] { return labelContains ("Readback " + testedName + " 5"); }), "initial read reaches the real dialog");
    click ("Copy patch controls to Shambika");
    require (panelTune == 5, "hardware readback copies into the synth control");
    panelTune = -23;
    click ("Send Shambika patch controls");
    require (runUntil ([&] { return labelContains ("Verified."); }), "verified edit");
    require (runUntil ([&] { return labelContains ("Hardware " + testedName + " -31"); }), "incoming NRPN appears in the monitor");
    click ("Read patch");
    require (runUntil ([&] { return labelContains ("Readback " + testedName + " -31"); }), "fresh read after simulated knob edit");
    click ("Restore original");
    require (runUntil ([&] { return labelContains ("Verified."); }), "verified restore");
    combo ("Ambika parameter").setSelectedId (113, juce::sendNotificationSync);
    click ("Read part");
    require (runUntil ([&] { return labelContains ("Readback Part volume 97"); }), "part data reaches the real dialog");
    click ("Copy readback to Shambika");
    require (panelVolume == 97, "copy preserves the stock part-data mapping");
    combo ("Ambika backup type").setSelectedId (4, juce::sendNotificationSync);
    click ("Capture backup");
    require (runUntil ([&] { return labelContains ("Backup complete."); }), "multi capture completes after all thirteen frames");
    if (card)
    {
        combo ("Ambika backup type").setSelectedId (3, juce::sendNotificationSync);
        const auto findAlert = []
        {
            for (int i = 0; i < juce::TopLevelWindow::getNumTopLevelWindows(); ++i)
                if (auto* alert = dynamic_cast<juce::AlertWindow*> (juce::TopLevelWindow::getTopLevelWindow (i)))
                    return alert;
            return static_cast<juce::AlertWindow*> (nullptr);
        };
        click ("Recall SD slot");
        require (runUntil ([&] { return findAlert() != nullptr; }), "the card recall confirmation is visible");
        click ("Disconnect");
        require (runUntil ([&] { return findAlert() == nullptr; }), "disconnect dismisses the prompt without a recall");
        click ("Connect");
        click ("Recall SD slot");
        require (runUntil ([&] { return findAlert() != nullptr; }), "recall prompt can reopen after reconnecting");
        auto* alert = findAlert();
        alert->getComboBoxComponent ("bank")->setSelectedItemIndex (25, juce::dontSendNotification);
        alert->getTextEditor ("slot")->setText ("127");
        alert->exitModalState (1);
        require (runUntil ([&] { return labelContains ("Card recall sent."); }),
                 "card slot recall follows a fresh whole-multi routing check");
        require (peer.waitForProcessToFinish (2000), "peer receives the scheduled card recall before disconnect");
        std::cout << "PASS: JUCE SD slot confirmation, fresh routing read, Bank Select and Program Change\n";
    }
    click ("Disconnect");
    require (peer.waitForProcessToFinish (2000), "virtual peer exits after restore");
    std::cout << peer.readAllProcessOutput();
    require (peer.getExitCode() == 0, "virtual peer checks pass");
    std::cout << "PASS: JUCE virtual MIDI dialog read, edit, readback, NRPN, restore and multi capture\n";
}
