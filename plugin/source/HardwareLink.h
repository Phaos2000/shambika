// Modified 2026 by Phaos: new file, part of Shambika.

#pragma once

// AMBIKA LINK: Shambika as an editor for a real Ambika, through a MIDI port
// the plug-in opens itself (so it works the same in every host and format).
//
// - Edits made in the plug-in (knobs, host automation, preset loads) reach the
//   Ambika: single edits as NRPN, many at once as a SysEx dump of the patch or
//   part. The multi (MIDI channels, key ranges, voice assignment, clock) is
//   sent as a SysEx dump.
// - With FOLLOW on, edits made on the Ambika (its MIDI OUT set to "ctrl" or
//   "full") come back into the plug-in; GET reads the Ambika's six parts.
// - SOUND chooses what plays: the plug-in, the Ambika (notes are forwarded and
//   the plug-in stays silent) or both.
//
// Threads: a background thread reads the parameter values (atomics) and
// writes to the port, paced to the 31.25 kbit/s DIN rate. The MIDI input
// callback only parses and queues. The audio thread only pushes and pops
// lock-free FIFOs. The message thread opens/closes ports and applies dumps.

#include <juce_audio_devices/juce_audio_devices.h>

#include "HardwareLinkProtocol.h"

#include <array>
#include <atomic>
#include <functional>
#include <vector>

namespace ambika_plugin
{
    class HardwareLink final : private juce::Thread, private juce::MidiInputCallback
    {
    public:
        enum class Sound : int { Plugin = 0, Ambika = 1, Both = 2 };

        // What the link needs from the plug-in. All but applyDump are called
        // from the link thread and must only read atomics.
        struct Source
        {
            virtual ~Source() = default;
            // Engine values of a part (engine table order).
            virtual void readPart (int part, int* values) = 0;
            // The multi as the Ambika stores it (part mappings and clock);
            // bytes 28..55 (knob assignments) are left as given.
            virtual void readMulti (hwlink::MultiBytes& multi) = 0;
            // The MIDI channel (1..16, 0 = all) each part listens on.
            virtual int partChannel (int part) = 0;
            virtual bool yamHardware() = 0;
            // Message thread: load what the Ambika sent. part = -1 for the
            // whole multi (objects: multi alias 0, patch/part alias 1..6),
            // else one part (patch and part alias 0).
            virtual void applyDump (int part, const std::vector<std::pair<int, hwlink::Bytes>>& objects) = 0;
        };

        explicit HardwareLink (Source& source);
        ~HardwareLink() override;

        // ---- Message thread ----
        // Opens the ports (identifiers from juce::MidiInput/MidiOutput
        // getAvailableDevices; empty input = no FOLLOW). Fails with a short
        // reason (port missing, in use by another Shambika, refused).
        juce::Result open (const juce::String& inputId, const juce::String& outputId);
        void close();
        bool isOpen() const { return linked.load (std::memory_order_acquire); }
        juce::String outputName() const { return outputInfo.name; }
        juce::String inputName() const { return inputInfo.name; }

        // Sends the multi and all six parts (the plug-in wins), or one part.
        void sendAll();
        void sendPart (int part);
        // Reads the Ambika: the multi and all six parts (part = -1), or one part.
        void requestDump (int part);
        // Short status for the page ("SENT", "GOT 6 PARTS", "NO ANSWER"...).
        juce::String status() const;

        void setSound (Sound s);
        Sound sound() const { return (Sound) soundMode.load (std::memory_order_relaxed); }
        void setFollow (bool on) { follow.store (on, std::memory_order_relaxed); }
        bool follows() const { return follow.load (std::memory_order_relaxed); }

        // Drains dumps the Ambika sent (call from a message-thread timer).
        void deliverDumps();

        // ---- Audio thread (lock-free) ----
        bool forwardsNotes() const { return isOpen() && sound() != Sound::Plugin; }
        bool pluginSilent() const { return isOpen() && sound() == Sound::Ambika; }
        // A message the player sent (notes, bend, pressure, controllers):
        // forwarded to the Ambika when SOUND is AMBIKA or BOTH.
        void forward (const juce::MidiMessage& message);
        // Edits made on the Ambika, as (part 0-5, engine parameter, engine value).
        struct Edit { int8_t part; int16_t param; int16_t value; };
        template <typename Fn>
        void drainEdits (Fn&& fn)
        {
            const auto scope = editFifo.read (editFifo.getNumReady());
            for (int i = 0; i < scope.blockSize1; ++i) { const auto& e = edits[(size_t) (scope.startIndex1 + i)]; fn ((int) e.part, (int) e.param, (int) e.value); }
            for (int i = 0; i < scope.blockSize2; ++i) { const auto& e = edits[(size_t) (scope.startIndex2 + i)]; fn ((int) e.part, (int) e.param, (int) e.value); }
        }

        // Test hooks: a fake port. When set, bytes go here instead of a device.
        std::function<void (const uint8_t*, int)> testOutput;
        void testInput (const juce::MidiMessage& m) { handleIncomingMidiMessage (nullptr, m); }
        // Runs one pass of the sender now (tests; the link thread is not started).
        void testTick() { tick (true); }
        juce::Result testOpen();

    private:
        void run() override;
        void tick (bool unpaced);
        void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
        void sendBytes (const uint8_t* data, int size, bool unpaced);
        void sendDumpsNow (int mask, bool unpaced);
        bool nrpnChannelFor (int part, uint8_t& channel);
        void allNotesOff (bool unpaced);

        Source& source;
        std::unique_ptr<juce::MidiOutput> output;
        std::unique_ptr<juce::MidiInput> input;
        juce::MidiDeviceInfo outputInfo, inputInfo;
        bool testPort = false;
        std::atomic<bool> linked { false };

        std::atomic<int> soundMode { 0 };
        std::atomic<bool> follow { true };
        std::atomic<int> sendMask { 0 };  // bits 0-5 parts, bit 6 the multi
        std::atomic<bool> notesOffPending { false };

        // Per part: what the plug-in held at the last pass, what the Ambika
        // is known to hold, which values still need sending.
        juce::SpinLock stateLock;
        int numParams = 0;
        std::array<std::vector<int>, hwlink::kParts> lastSeen, hwKnown, current;
        std::array<std::vector<uint8_t>, hwlink::kParts> dirty;
        std::array<std::vector<juce::uint32>, hwlink::kParts> sentAt;
        std::array<hwlink::PatchBytes, hwlink::kParts> hwPatch {};
        std::array<hwlink::PartBytes, hwlink::kParts> hwPart {};
        hwlink::MultiBytes hwMulti {}, lastMultiSent {};
        juce::uint32 multiChangedAt = 0;
        bool multiPending = false, primed = false;
        std::array<int, 16> lastAddress {};

        // Pacing: bytes allowed on the wire (DIN MIDI: 3125 bytes/s).
        double credit = 0.0;
        juce::uint32 creditTime = 0;

        // Notes to forward (audio thread -> link thread).
        static constexpr int kFifo = 1024;
        juce::AbstractFifo noteFifo { kFifo };
        std::array<std::array<uint8_t, 3>, kFifo> notes {};
        std::array<uint8_t, kFifo> noteSizes {};
        // Edits from the Ambika (MIDI thread -> audio thread).
        juce::AbstractFifo editFifo { kFifo };
        std::array<Edit, kFifo> edits {};
        void pushEdit (int part, int param, int value);
        hwlink::NrpnParser parser;

        // Dumps from the Ambika (MIDI thread -> message thread).
        juce::CriticalSection dumpLock;
        hwlink::SysExSplitter splitter;
        std::vector<std::pair<int, hwlink::Bytes>> received;  // (command-1 | alias << 8, data)
        int requestPart = -2;    // asked by the message thread, sent by the link thread
        int awaitingPart = -2;  // -2 none, -1 whole multi, 0..5 one part
        int expectedObjects = 0;
        juce::uint32 requestTime = 0;
        std::atomic<int> programChangeMask { 0 };
        std::atomic<juce::uint32> programChangeAt { 0 };
        juce::String statusText;
        mutable juce::CriticalSection statusLock;
        void setStatus (const juce::String& s);

        JUCE_DECLARE_NON_COPYABLE (HardwareLink)
    };
}
