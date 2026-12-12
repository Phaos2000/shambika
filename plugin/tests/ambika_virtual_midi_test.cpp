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
        VirtualAmbika()
        {
            for (size_t part = 0; part < parts.size(); ++part)
                for (size_t offset = 0; offset < parts[part].size(); ++offset)
                    parts[part][offset] = static_cast<uint8_t> (part + offset);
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
                const auto* data = message.getRawData();
                const auto size = message.getRawDataSize();
                require (size >= 11 && std::equal (header.begin(), header.end(), data), "stock SysEx frame");
                require (data[7] == 3 && data[size - 1] == 0xf7, "address part 3 explicitly");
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
                    require (i == 17 || updated[i] == parts[2][i], "preserve every unrelated patch byte");
                }
                require (data[232] == ((sum >> 4) & 15) && data[233] == (sum & 15), "write checksum");
                require (updated[17] <= 63, "stock resonance range");
                parts[2] = updated;
                ++writes;
            }
        }

        void knob (int value)
        {
            parts[2][17] = static_cast<uint8_t> (value);
            const std::array<std::pair<int, int>, 4> entry {{ { 99, 0 }, { 98, 17 }, { 6, 0 }, { 38, value } }};
            for (const auto& [control, data] : entry)
                transmit->sendMessageNow (juce::MidiMessage::controllerEvent (3, control, data));
        }

        std::array<Patch, 6> parts {};
        int reads = 0, writes = 0, messagesReceived = 0;

    private:
        void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m) override
        {
            const std::scoped_lock lock (mutex);
            pending.push_back (m);
        }

        void reply (const Patch& patch)
        {
            std::vector<uint8_t> frame (header.begin(), header.end());
            frame.insert (frame.end(), { 1, 0 });
            unsigned sum = 0;
            for (auto byte : patch)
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

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    auto* dispatcher = juce::MessageManager::getInstance();
    VirtualAmbika device;
    const auto original = device.parts;
    auto dialog = ambika_plugin::createAmbikaHardwareMidiDialog (2);
    auto& panel = *dialog->getContentComponent();
    const auto runUntil = [&] (const auto& predicate)
    {
        for (int cycle = 0; cycle < 300; ++cycle)
        {
            dispatcher->runDispatchLoopUntil (10);
            device.service();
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
    const auto labelContains = [&] (const char* text)
    {
        for (auto* child : panel.getChildren())
            if (const auto* label = dynamic_cast<juce::Label*> (child); label && label->getText().contains (text))
                return true;
        return false;
    };

    selectPort (combo ("Ambika MIDI input"), "Shambika QA from Ambika");
    selectPort (combo ("Ambika MIDI output"), "Shambika QA to Ambika");
    click ("Connect");
    combo ("Ambika controller monitor channel").setSelectedId (3);
    click ("Read patch");
    require (runUntil ([&] { return labelContains ("Readback resonance 19"); }), "initial read reaches the real dialog");
    auto& resonance = find<juce::Slider> (panel, [] (auto&) { return true; });
    resonance.setValue (23, juce::sendNotificationSync);
    click ("Send resonance");
    require (runUntil ([&] { return labelContains ("Verified.") && device.writes == 1; }), "verified edit");
    const int beforeMonitor = device.messagesReceived;
    device.knob (31);
    require (runUntil ([&] { return labelContains ("Hardware resonance 31"); }), "incoming NRPN appears in the monitor");
    for (int tick = 0; tick < 20; ++tick)
    {
        dispatcher->runDispatchLoopUntil (10);
        device.service();
    }
    require (device.messagesReceived == beforeMonitor, "monitor must not echo MIDI");
    click ("Read patch");
    require (runUntil ([&] { return labelContains ("Readback resonance 31"); }), "fresh read after simulated knob edit");
    click ("Restore original");
    require (runUntil ([&] { return labelContains ("Verified.") && device.writes == 2; }), "verified restore");
    require (device.parts == original && device.reads == 6, "all parts restored with six addressed reads");
    click ("Disconnect");
    std::cout << "PASS: JUCE virtual MIDI dialog read, edit, readback, NRPN and restore\n";
}
