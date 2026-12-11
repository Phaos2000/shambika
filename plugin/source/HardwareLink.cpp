// Modified 2026 by Phaos: new file, part of Shambika.

#include "HardwareLink.h"

#include "AmbikaImport.h"
#include "parameters.h"

#include <climits>
#include <mutex>
#include <set>

namespace ambika_plugin
{
    using namespace hwlink;

    namespace
    {
        // One Shambika per port: a second instance driving the same Ambika
        // would fight the first.
        std::mutex& registryLock() { static std::mutex m; return m; }
        std::set<juce::String>& registry() { static std::set<juce::String> s; return s; }

        constexpr double kBytesPerSecond = 3125.0 * 0.9;  // DIN MIDI, with headroom
        constexpr double kMaxCredit = 600.0;
        constexpr int kDumpThreshold = 8;  // more edits than this in a part: one dump
        constexpr juce::uint32 kEchoMs = 1000;
        constexpr juce::uint32 kMultiSettleMs = 150;
        constexpr juce::uint32 kAnswerTimeoutMs = 2500;
        constexpr juce::uint32 kProgramLoadMs = 300;

        juce::uint32 now() { return juce::Time::getMillisecondCounter(); }
    }

    HardwareLink::HardwareLink (Source& s) : juce::Thread ("Shambika Ambika link"), source (s) {}

    HardwareLink::~HardwareLink() { close(); }

    void HardwareLink::setStatus (const juce::String& s)
    {
        const juce::ScopedLock l (statusLock);
        statusText = s;
    }

    juce::String HardwareLink::status() const
    {
        const juce::ScopedLock l (statusLock);
        return statusText;
    }

    juce::Result HardwareLink::testOpen()
    {
        close();
        testPort = true;
        numParams = ambika::plugin::NumParameters();
        for (int p = 0; p < kParts; ++p)
        {
            current[(size_t) p].assign ((size_t) numParams, 0);
            source.readPart (p, current[(size_t) p].data());
            lastSeen[(size_t) p] = current[(size_t) p];
            hwKnown[(size_t) p].assign ((size_t) numParams, INT_MIN);
            dirty[(size_t) p].assign ((size_t) numParams, 0);
            sentAt[(size_t) p].assign ((size_t) numParams, 0);
            hwPatch[(size_t) p].fill (0);
            hwPart[(size_t) p].fill (0);
        }
        hwMulti = initMulti();
        lastMultiSent = hwMulti;
        source.readMulti (lastMultiSent);
        multiPending = false;
        lastAddress.fill (-1);
        primed = true;
        linked.store (true, std::memory_order_release);
        setStatus ("LINKED");
        return juce::Result::ok();
    }

    juce::Result HardwareLink::open (const juce::String& inputId, const juce::String& outputId)
    {
        close();
        juce::MidiDeviceInfo out;
        for (const auto& d : juce::MidiOutput::getAvailableDevices())
            if (d.identifier == outputId)
                out = d;
        if (out.identifier.isEmpty())
            return juce::Result::fail ("PORT NOT FOUND");
        {
            std::lock_guard<std::mutex> l (registryLock());
            if (registry().count (out.identifier) != 0)
                return juce::Result::fail ("USED BY ANOTHER SHAMBIKA");
            registry().insert (out.identifier);
        }
        output = juce::MidiOutput::openDevice (out.identifier);
        if (output == nullptr)
        {
            std::lock_guard<std::mutex> l (registryLock());
            registry().erase (out.identifier);
            // On Windows without multi-client MIDI, a port the host has open
            // cannot be opened a second time.
            return juce::Result::fail ("PORT BUSY (DISABLE IT IN THE HOST)");
        }
        outputInfo = out;
        if (inputId.isNotEmpty())
        {
            for (const auto& d : juce::MidiInput::getAvailableDevices())
                if (d.identifier == inputId)
                    inputInfo = d;
            if (inputInfo.identifier.isNotEmpty())
                input = juce::MidiInput::openDevice (inputInfo.identifier, this);
        }
        testOpen();  // primes the state
        testPort = false;
        if (input != nullptr)
            input->start();
        setStatus (inputId.isNotEmpty() && input == nullptr ? "LINKED (IN PORT BUSY)" : "LINKED");
        startThread (juce::Thread::Priority::high);
        return juce::Result::ok();
    }

    void HardwareLink::close()
    {
        if (! linked.load (std::memory_order_acquire) && output == nullptr && input == nullptr)
            return;
        if (input != nullptr)
        {
            input->stop();
            input.reset();
        }
        if (isThreadRunning())
        {
            notesOffPending = true;
            signalThreadShouldExit();
            notify();
            stopThread (2000);
        }
        if (output != nullptr && ! testPort)
            allNotesOff (true);
        output.reset();
        if (outputInfo.identifier.isNotEmpty())
        {
            std::lock_guard<std::mutex> l (registryLock());
            registry().erase (outputInfo.identifier);
        }
        outputInfo = {};
        inputInfo = {};
        testPort = false;
        linked.store (false, std::memory_order_release);
        {
            const juce::ScopedLock l (dumpLock);
            awaitingPart = requestPart = -2;
            received.clear();
        }
        setStatus ({});
    }

    void HardwareLink::setSound (Sound s)
    {
        const auto old = soundMode.exchange ((int) s, std::memory_order_relaxed);
        if (old != (int) s)
            notesOffPending = true;  // notes held on the Ambika would hang
    }

    void HardwareLink::sendAll()
    {
        if (! isOpen())
            return;
        sendMask = 0x7f;
        setStatus ("SENDING...");
        notify();
    }

    void HardwareLink::sendPart (int part)
    {
        if (! isOpen())
            return;
        sendMask.fetch_or (1 << juce::jlimit (0, kParts - 1, part));
        setStatus ("SENDING...");
        notify();
    }

    void HardwareLink::requestDump (int part)
    {
        if (! isOpen())
            return;
        const juce::ScopedLock l (dumpLock);
        requestPart = juce::jlimit (-1, kParts - 1, part);
        setStatus ("ASKING THE AMBIKA...");
        notify();
    }

    // ---- Audio thread ------------------------------------------------------

    void HardwareLink::forward (const juce::MidiMessage& m)
    {
        if (! forwardsNotes())
            return;
        const auto* raw = m.getRawData();
        const int size = m.getRawDataSize();
        if (size < 1 || size > 3 || raw[0] < 0x80 || raw[0] >= 0xf0)
            return;
        const uint8_t hi = raw[0] & 0xf0;
        if (hi == 0xc0)
            return;  // programs: the plug-in loads its own and sends the dump
        if (hi == 0xb0 && size == 3)
        {
            const uint8_t cc = raw[1];
            // Bank select and the NRPN/data CCs are the link's own business.
            if (cc == 0 || cc == 32 || cc == 6 || cc == 38 || (cc >= 96 && cc <= 101))
                return;
        }
        const auto scope = noteFifo.write (1);
        if (scope.blockSize1 + scope.blockSize2 == 0)
            return;  // full: drop rather than block
        const int index = scope.blockSize1 > 0 ? scope.startIndex1 : scope.startIndex2;
        auto& slot = notes[(size_t) index];
        for (int i = 0; i < size; ++i)
            slot[(size_t) i] = raw[i];
        noteSizes[(size_t) index] = (uint8_t) size;
    }

    // ---- MIDI input thread ------------------------------------------------

    void HardwareLink::pushEdit (int part, int param, int value)
    {
        const auto scope = editFifo.write (1);
        if (scope.blockSize1 + scope.blockSize2 == 0)
            return;
        const int index = scope.blockSize1 > 0 ? scope.startIndex1 : scope.startIndex2;
        edits[(size_t) index] = { (int8_t) part, (int16_t) param, (int16_t) value };
    }

    void HardwareLink::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
    {
        if (m.isSysEx())
        {
            const juce::ScopedLock l (dumpLock);
            if (awaitingPart == -2)
                return;  // not asked for: an echo of our own dump (MIDI OUT = full)
            splitter.feed (m.getRawData(), m.getRawDataSize(), [this] (const Bytes& message)
            {
                Decoded d;
                if (decode (message, d))
                    received.emplace_back ((int) (d.command - 1) | ((int) d.argument << 8), std::move (d.data));
            });
            return;
        }
        if (! follows())
            return;
        if (m.isProgramChange())
        {
            // MIDI OUT = full: the Ambika loaded a program. Read it back once
            // it has finished loading.
            const int channel = m.getChannel();
            int mask = 0;
            for (int p = 0; p < kParts; ++p)
                if (const int c = source.partChannel (p); c == 0 || c == channel)
                    mask |= 1 << p;
            programChangeMask.fetch_or (mask);
            programChangeAt = now() + kProgramLoadMs;
            notify();
            return;
        }
        if (! m.isController())
            return;
        int address = 0, data = 0;
        if (! parser.feed ((uint8_t) (m.getChannel() - 1), (uint8_t) m.getControllerNumber(),
                           (uint8_t) m.getControllerValue(), address, data))
            return;
        int param, value, flagParam, flagValue = 0;
        if (! decodeEdit (address, data, source.yamHardware(), param, value, flagParam, flagValue))
            return;
        const auto t = now();
        for (int p = 0; p < kParts; ++p)
        {
            const int c = source.partChannel (p);
            if (c != 0 && c != m.getChannel())
                continue;
            {
                const juce::SpinLock::ScopedLockType l (stateLock);
                if (! primed || (size_t) param >= hwKnown[(size_t) p].size())
                    continue;
                // MIDI OUT = full echoes what we send: drop our own edits.
                if (t - sentAt[(size_t) p][(size_t) param] < kEchoMs
                    && sentAt[(size_t) p][(size_t) param] != 0)
                    continue;
                hwKnown[(size_t) p][(size_t) param] = value;
                if (flagParam >= 0)
                    hwKnown[(size_t) p][(size_t) flagParam] = flagValue;
            }
            pushEdit (p, param, value);
            if (flagParam >= 0)
                pushEdit (p, flagParam, flagValue);
        }
    }

    // ---- Message thread: dumps the Ambika sent ------------------------------

    void HardwareLink::deliverDumps()
    {
        std::vector<std::pair<int, Bytes>> objects;
        int part;
        {
            const juce::ScopedLock l (dumpLock);
            if (awaitingPart == -2)
                return;
            const bool complete = (int) received.size() >= expectedObjects;
            if (! complete && now() - requestTime < kAnswerTimeoutMs)
                return;
            part = awaitingPart;
            awaitingPart = -2;
            objects.swap (received);
            if (! complete)
            {
                setStatus (objects.empty() ? "NO ANSWER (CHECK MIDI IN/OUT AND SYSEX FILTER)"
                                           : "INCOMPLETE ANSWER");
                return;
            }
        }
        // What each part will hold, so the sender does not send it back.
        const bool yam = source.yamHardware();
        const auto find = [&objects] (int type, int alias) -> const Bytes*
        {
            for (const auto& [key, data] : objects)
                if ((key & 0xff) == type && (key >> 8) == alias)
                    return &data;
            return nullptr;
        };
        {
            const juce::SpinLock::ScopedLockType l (stateLock);
            for (int p = 0; p < kParts; ++p)
            {
                if (part >= 0 && p != part)
                    continue;
                const int alias = part >= 0 ? 0 : p + 1;
                const auto* patch = find (kObjPatch, alias);
                const auto* settings = find (kObjPart, alias);
                if (patch == nullptr || settings == nullptr)
                    continue;
                const auto values = ambika_format::toEngineValues (patch->data(), settings->data(), yam);
                for (size_t i = 0; i < values.size() && i < hwKnown[(size_t) p].size(); ++i)
                    hwKnown[(size_t) p][i] = values[i];
                std::copy (patch->begin(), patch->end(), hwPatch[(size_t) p].begin());
                std::copy (settings->begin(), settings->end(), hwPart[(size_t) p].begin());
            }
            if (const auto* multi = find (kObjMulti, 0))
            {
                std::copy (multi->begin(), multi->end(), hwMulti.begin());
                lastMultiSent = hwMulti;
                multiPending = false;
            }
        }
        source.applyDump (part, objects);
        setStatus (part < 0 ? "GOT ALL 6 PARTS" : "GOT PART " + juce::String (part + 1));
    }

    // ---- Link thread --------------------------------------------------------

    void HardwareLink::run()
    {
        while (! threadShouldExit())
        {
            tick (false);
            wait (forwardsNotes() ? 1 : 5);
        }
    }

    void HardwareLink::sendBytes (const uint8_t* data, int size, bool unpaced)
    {
        if (! unpaced)
        {
            const auto t = now();
            credit = std::min (kMaxCredit, credit + (t - creditTime) * kBytesPerSecond / 1000.0);
            creditTime = t;
            if (credit < size)
            {
                // Wait for the wire: the Ambika's input buffer is small.
                const int ms = (int) std::ceil ((size - credit) * 1000.0 / kBytesPerSecond);
                juce::Thread::sleep (ms);
                credit += ms * kBytesPerSecond / 1000.0;
                creditTime = now();
            }
            credit -= size;
        }
        if (testOutput)
        {
            testOutput (data, size);
            return;
        }
        if (output == nullptr)
            return;
        if (data[0] == 0xf0)
            output->sendMessageNow (juce::MidiMessage (data, size));
        else
            for (int i = 0; i < size;)
            {
                const int n = juce::MidiMessage::getMessageLengthFromFirstByte (data[i]);
                output->sendMessageNow (juce::MidiMessage (data + i, n));
                i += n;
            }
    }

    void HardwareLink::allNotesOff (bool unpaced)
    {
        Bytes bytes;
        for (int p = 0; p < kParts; ++p)
        {
            const int c = source.partChannel (p);
            for (int channel = (c == 0 ? 0 : c - 1); channel < (c == 0 ? 16 : c); ++channel)
            {
                const auto cc = (uint8_t) (0xb0 | channel);
                bytes.insert (bytes.end(), { cc, 64, 0, cc, 123, 0 });
            }
        }
        sendBytes (bytes.data(), (int) bytes.size(), unpaced);
    }

    bool HardwareLink::nrpnChannelFor (int part, uint8_t& channel)
    {
        // NRPN reaches every Ambika part on that channel (and omni parts):
        // only use it when exactly this part listens there.
        const int c = source.partChannel (part);
        if (c <= 0 || c > 16)
            return false;
        for (int p = 0; p < kParts; ++p)
            if (p != part)
                if (const int o = source.partChannel (p); o == 0 || o == c)
                    return false;
        channel = (uint8_t) (c - 1);
        return true;
    }

    void HardwareLink::sendDumpsNow (int mask, bool unpaced)
    {
        const bool yam = source.yamHardware();
        hwlink::MultiBytes multi;
        PatchBytes patch;
        PartBytes part;
        Bytes bytes;
        if (mask & 0x40)
        {
            {
                const juce::SpinLock::ScopedLockType l (stateLock);
                multi = hwMulti;
            }
            source.readMulti (multi);
            bytes = encodeObject (kObjMulti, 0, multi.data(), kMultiBytes);
            sendBytes (bytes.data(), (int) bytes.size(), unpaced);
            const juce::SpinLock::ScopedLockType l (stateLock);
            hwMulti = lastMultiSent = multi;
            multiPending = false;
        }
        for (int p = 0; p < kParts; ++p)
        {
            if (! (mask & (1 << p)))
                continue;
            source.readPart (p, current[(size_t) p].data());
            {
                const juce::SpinLock::ScopedLockType l (stateLock);
                patchBytes (current[(size_t) p].data(), yam, hwPatch[(size_t) p], patch);
                partBytes (current[(size_t) p].data(), hwPart[(size_t) p], part);
                hwPatch[(size_t) p] = patch;
                hwPart[(size_t) p] = part;
                for (int i = 0; i < numParams; ++i)
                {
                    lastSeen[(size_t) p][(size_t) i] = hwKnown[(size_t) p][(size_t) i] = current[(size_t) p][(size_t) i];
                    dirty[(size_t) p][(size_t) i] = 0;
                }
            }
            bytes = encodeObject (kObjPatch, (uint8_t) (p + 1), patch.data(), kPatchBytes);
            sendBytes (bytes.data(), (int) bytes.size(), unpaced);
            bytes = encodeObject (kObjPart, (uint8_t) (p + 1), part.data(), kPartBytes);
            sendBytes (bytes.data(), (int) bytes.size(), unpaced);
        }
        setStatus (mask == 0x7f ? juce::String ("SENT ALL 6 PARTS") : "SENT PART " + juce::String (juce::findHighestSetBit ((juce::uint32) mask) + 1));
    }

    void HardwareLink::tick (bool unpaced)
    {
        if (! linked.load (std::memory_order_acquire))
            return;

        // 1. Notes first: they are the timing-critical part.
        {
            Bytes bytes;
            const auto scope = noteFifo.read (noteFifo.getNumReady());
            const auto take = [&] (int start, int count)
            {
                for (int i = 0; i < count; ++i)
                {
                    const auto& n = notes[(size_t) (start + i)];
                    bytes.insert (bytes.end(), n.begin(), n.begin() + noteSizes[(size_t) (start + i)]);
                }
            };
            take (scope.startIndex1, scope.blockSize1);
            take (scope.startIndex2, scope.blockSize2);
            if (! bytes.empty())
                sendBytes (bytes.data(), (int) bytes.size(), true);  // never delay notes
        }
        if (notesOffPending.exchange (false))
            allNotesOff (unpaced);

        // 2. Requests to the Ambika.
        int ask = -2;
        if (const int mask = programChangeMask.load(); mask != 0 && (int) (now() - programChangeAt.load()) >= 0)
        {
            programChangeMask = 0;
            ask = juce::isPowerOfTwo (mask) ? juce::findHighestSetBit ((juce::uint32) mask) : -1;
        }
        {
            const juce::ScopedLock l (dumpLock);
            if (requestPart != -2)
            {
                ask = requestPart;
                requestPart = -2;
            }
            if (ask != -2)
            {
                awaitingPart = ask;
                expectedObjects = ask < 0 ? 1 + 2 * kParts : 2;
                received.clear();
                splitter = {};
                requestTime = now();
            }
        }
        if (ask != -2)
        {
            if (ask < 0)
            {
                const auto bytes = encodeRequest (kObjMulti, 0);
                sendBytes (bytes.data(), (int) bytes.size(), unpaced);
            }
            else
                for (const auto type : { kObjPatch, kObjPart })
                {
                    const auto bytes = encodeRequest (type, (uint8_t) (ask + 1));
                    sendBytes (bytes.data(), (int) bytes.size(), unpaced);
                }
        }

        if (const int mask = sendMask.exchange (0); mask != 0)
        {
            sendDumpsNow (mask, unpaced);
            return;
        }

        // 3. Edits made in the plug-in.
        const bool yam = source.yamHardware();
        const auto t = now();
        for (int p = 0; p < kParts; ++p)
        {
            auto& cur = current[(size_t) p];
            source.readPart (p, cur.data());
            int patchCount = 0, partCount = 0;
            bool patchDump = false, partDump = false;
            {
                const juce::SpinLock::ScopedLockType l (stateLock);
                auto& seen = lastSeen[(size_t) p];
                auto& known = hwKnown[(size_t) p];
                auto& d = dirty[(size_t) p];
                for (int i = 0; i < numParams; ++i)
                {
                    if (cur[(size_t) i] != seen[(size_t) i])
                    {
                        seen[(size_t) i] = cur[(size_t) i];
                        if (nrpnAddress (i) != -1 && cur[(size_t) i] != known[(size_t) i])
                            d[(size_t) i] = 1;
                    }
                    if (! d[(size_t) i])
                        continue;
                    if (cur[(size_t) i] == known[(size_t) i])
                    {
                        d[(size_t) i] = 0;  // changed and changed back
                        continue;
                    }
                    const bool patch = ambika::plugin::GetParameter (i).target == ambika::plugin::TARGET_PATCH;
                    (patch ? patchCount : partCount)++;
                    if (nrpnAddress (i) == -2)
                        (patch ? patchDump : partDump) = true;
                }
            }
            if (patchCount + partCount == 0)
                continue;
            uint8_t channel = 0;
            const bool nrpn = nrpnChannelFor (p, channel);
            patchDump = patchCount > 0 && (patchDump || ! nrpn || patchCount > kDumpThreshold);
            partDump = partCount > 0 && (partDump || ! nrpn || partCount > kDumpThreshold);

            if (patchDump || partDump)
            {
                PatchBytes patch;
                PartBytes part;
                {
                    const juce::SpinLock::ScopedLockType l (stateLock);
                    patchBytes (cur.data(), yam, hwPatch[(size_t) p], patch);
                    partBytes (cur.data(), hwPart[(size_t) p], part);
                    for (int i = 0; i < numParams; ++i)
                    {
                        const bool isPatch = ambika::plugin::GetParameter (i).target == ambika::plugin::TARGET_PATCH;
                        if (dirty[(size_t) p][(size_t) i] && (isPatch ? patchDump : partDump))
                        {
                            hwKnown[(size_t) p][(size_t) i] = cur[(size_t) i];
                            sentAt[(size_t) p][(size_t) i] = t;
                            dirty[(size_t) p][(size_t) i] = 0;
                        }
                    }
                    if (patchDump) hwPatch[(size_t) p] = patch;
                    if (partDump) hwPart[(size_t) p] = part;
                }
                if (patchDump)
                {
                    const auto bytes = encodeObject (kObjPatch, (uint8_t) (p + 1), patch.data(), kPatchBytes);
                    sendBytes (bytes.data(), (int) bytes.size(), unpaced);
                }
                if (partDump)
                {
                    const auto bytes = encodeObject (kObjPart, (uint8_t) (p + 1), part.data(), kPartBytes);
                    sendBytes (bytes.data(), (int) bytes.size(), unpaced);
                }
            }

            // The rest as NRPN, latest value only.
            for (int i = 0; i < numParams; ++i)
            {
                int address, value;
                {
                    const juce::SpinLock::ScopedLockType l (stateLock);
                    if (! dirty[(size_t) p][(size_t) i])
                        continue;
                    address = nrpnAddress (i);
                    value = nrpnValue (address, cur.data(), yam);
                    dirty[(size_t) p][(size_t) i] = 0;
                    hwKnown[(size_t) p][(size_t) i] = cur[(size_t) i];
                    sentAt[(size_t) p][(size_t) i] = t;
                }
                if (address < 0 || value < 0)
                    continue;
                Bytes bytes;
                auto& last = lastAddress[(size_t) channel];
                encodeNrpn (channel, address, value, last == address, bytes);
                last = address;
                sendBytes (bytes.data(), (int) bytes.size(), unpaced);
            }
        }

        // 4. The multi: channels, key ranges, voices, clock. Sent once it settles.
        {
            hwlink::MultiBytes multi;
            {
                const juce::SpinLock::ScopedLockType l (stateLock);
                multi = hwMulti;
            }
            source.readMulti (multi);
            bool send = false;
            {
                const juce::SpinLock::ScopedLockType l (stateLock);
                if (multi != lastMultiSent)
                {
                    lastMultiSent = multi;
                    multiChangedAt = t;
                    multiPending = true;
                }
                if (multiPending && (unpaced || t - multiChangedAt >= kMultiSettleMs))
                {
                    multiPending = false;
                    hwMulti = multi;
                    send = true;
                }
            }
            if (send)
            {
                const auto bytes = encodeObject (kObjMulti, 0, multi.data(), kMultiBytes);
                sendBytes (bytes.data(), (int) bytes.size(), unpaced);
                lastAddress.fill (-1);
            }
        }
    }
}
