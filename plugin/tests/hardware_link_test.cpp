// Modified 2026 by Phaos: new file, part of Shambika.
//
// AMBIKA LINK without hardware: the bytes Shambika sends are checked against
// the controller firmware's formats (controller/storage.cc, part.cc,
// midi_dispatcher.h), and the link's behaviour (thinning, dumps, echo guard,
// reading the Ambika back) against a fake port.
//
// Argument: the folder of the factory programs (controller/data/programs).

#include "AmbikaImport.h"
#include "HardwareLink.h"
#include "HardwareLinkProtocol.h"
#include "parameters.h"

#include <cstdio>
#include <cstdlib>

using namespace ambika_plugin;
using namespace ambika_plugin::hwlink;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

namespace
{
    int paramIndex (ambika::plugin::ParameterTarget target, int address)
    {
        for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
            if (ambika::plugin::GetParameter (i).target == target && ambika::plugin::GetParameter (i).address == address)
                return i;
        return -1;
    }

    // Parameter of a part byte (the note/velocity half for pattern bytes).
    int paramIndexOfPartByte (int b)
    {
        using namespace ambika::plugin;
        constexpr int fields[16] = { PART_VOLUME, PART_OCTAVE, PART_TUNING, PART_SPREAD, PART_RAGA, PART_LEGATO,
                                     PART_PORTAMENTO, PART_ARP_MODE, PART_ARP_DIRECTION, PART_ARP_OCTAVE,
                                     PART_ARP_PATTERN, PART_ARP_DIVIDER, PART_SEQUENCE_LENGTH,
                                     PART_SEQUENCE_LENGTH + 1, PART_SEQUENCE_LENGTH + 2, PART_POLYPHONY_MODE };
        if (b < 16) return paramIndex (TARGET_PART, fields[b]);
        if (b < 48) return paramIndex (TARGET_PART, PART_SEQ1_STEP + b - 16);
        const int step = (b - 48) / 2;
        return paramIndex (TARGET_PART, ((b - 48) % 2 == 0 ? PART_PATTERN_NOTE : PART_PATTERN_VELOCITY) + step);
    }

    struct FakeSource : HardwareLink::Source
    {
        std::array<std::vector<int>, kParts> values;
        std::array<int, kParts> channels { 1, 2, 3, 4, 5, 6 };
        bool yam = false;
        int dumpsApplied = 0, dumpPart = -9;
        size_t dumpObjects = 0;
        std::vector<std::pair<int, Bytes>> lastDump;

        FakeSource()
        {
            for (auto& v : values)
                for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
                    v.push_back (ambika::plugin::GetParameter (i).default_value);
        }
        void readPart (int part, int* out) override { std::copy (values[(size_t) part].begin(), values[(size_t) part].end(), out); }
        void readMulti (MultiBytes& m) override
        {
            for (int p = 0; p < kParts; ++p)
                m[(size_t) (p * 4)] = (uint8_t) channels[(size_t) p];
        }
        int partChannel (int part) override { return channels[(size_t) part]; }
        bool yamHardware() override { return yam; }
        void applyDump (int part, const std::vector<std::pair<int, Bytes>>& objects) override
        {
            ++dumpsApplied;
            dumpPart = part;
            dumpObjects = objects.size();
            lastDump = objects;
            // As the plug-in would: adopt the values.
            for (int p = 0; p < kParts; ++p)
            {
                if (part >= 0 && p != part) continue;
                const int alias = part >= 0 ? 0 : p + 1;
                const Bytes* patch = nullptr; const Bytes* settings = nullptr;
                for (const auto& [key, data] : objects)
                {
                    if ((key & 0xff) == kObjPatch && (key >> 8) == alias) patch = &data;
                    if ((key & 0xff) == kObjPart && (key >> 8) == alias) settings = &data;
                }
                if (patch && settings)
                    values[(size_t) p] = ambika_format::toEngineValues (patch->data(), settings->data(), yam);
            }
        }
    };

    struct Wire
    {
        Bytes bytes;
        void attach (HardwareLink& link) { link.testOutput = [this] (const uint8_t* d, int n) { bytes.insert (bytes.end(), d, d + n); }; }
        void clear() { bytes.clear(); }
    };

    void testSysExFormat()
    {
        // A request, exactly as controller/storage.cc parses it.
        const auto request = encodeRequest (kObjMulti, 0);
        const Bytes expected { 0xf0, 0x00, 0x21, 0x02, 0x00, 0x04, 0x14, 0x00, 0x00, 0x00, 0xf7 };
        CHECK (request == expected, "multi request bytes");
        const auto patchRequest = encodeRequest (kObjPatch, 3);
        CHECK (patchRequest[6] == 0x11 && patchRequest[7] == 3, "patch request for part 3");

        // Object dumps: nibbles, checksum, and decode() inverts them.
        PatchBytes patch;
        for (int i = 0; i < kPatchBytes; ++i)
            patch[(size_t) i] = (uint8_t) (i * 37 + 11);
        const auto dump = encodeObject (kObjPatch, 2, patch.data(), kPatchBytes);
        CHECK (dump.size() == 6 + 2 + 2 * kPatchBytes + 2 + 1, "patch dump size %d", (int) dump.size());
        CHECK (dump[6] == 0x01 && dump[7] == 2, "patch command and part");
        bool sevenBit = true;
        for (size_t i = 1; i + 1 < dump.size(); ++i)
            sevenBit = sevenBit && dump[i] < 0x80;
        CHECK (sevenBit, "dump body is 7-bit");
        Decoded d;
        CHECK (decode (dump, d) && d.command == 1 && d.argument == 2
               && std::equal (d.data.begin(), d.data.end(), patch.begin()), "decode round trip");
        auto broken = dump;
        broken[20] ^= 1;
        CHECK (! decode (broken, d), "bad checksum refused");

        // The splitter reassembles dumps split across MIDI packets.
        SysExSplitter splitter;
        int messages = 0;
        splitter.feed (dump.data(), 50, [&] (const Bytes&) { ++messages; });
        const uint8_t clock = 0xf8;
        splitter.feed (&clock, 1, [&] (const Bytes&) { ++messages; });
        splitter.feed (dump.data() + 50, (int) dump.size() - 50, [&] (const Bytes& m) { ++messages; CHECK (m == dump, "reassembled dump"); });
        CHECK (messages == 1, "one message from split packets");
    }

    void testNrpnFormat()
    {
        // As MidiDispatcher::OnEdit: CC99, CC98, CC6, CC38.
        Bytes b;
        encodeNrpn (2, 200, 0x85, false, b);
        const Bytes expected { 0xb2, 99, 1, 0xb2, 98, 200 - 128, 0xb2, 6, 1, 0xb2, 38, 5 };
        CHECK (b == expected, "NRPN bytes");
        b.clear();
        encodeNrpn (0, 14, 3, true, b);
        CHECK (b.size() == 6 && b[1] == 6 && b[4] == 38, "same address: data CCs only");

        // Every engine parameter that the Ambika has gets an address, and
        // decodeEdit() gives back the parameter for it.
        int mapped = 0;
        for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
        {
            const int a = nrpnAddress (i);
            if (a < 0) continue;
            ++mapped;
            int param, value, flag, flagValue;
            CHECK (decodeEdit (a, 0, false, param, value, flag, flagValue) && (param == i || flag == i),
                   "address %d decodes to parameter %d", a, i);
        }
        CHECK (mapped > 150, "mapped %d parameters", mapped);
        // 30/38/46: the firmware ignores these NRPNs, so they go by dump.
        const int lfoAttack = paramIndex (ambika::plugin::TARGET_PATCH, 30);
        CHECK (lfoAttack < 0 || nrpnAddress (lfoAttack) == -2, "byte 30 goes by dump");
    }

    // Patch and part bytes made from the engine values give back the bytes
    // of every factory program (what toEngineValues read).
    void testRoundTrip (const juce::File& programs)
    {
        int files = 0;
        for (const auto& f : programs.findChildFiles (juce::File::findFiles, false, "*.PRO"))
        {
            ambika_format::Bundle bundle;
            if (! ambika_format::parseFile (f, bundle).wasOk())
                continue;
            const ambika_format::Object* patch = nullptr; const ambika_format::Object* part = nullptr;
            for (const auto& o : bundle.objects)
            {
                if (o.type == ambika_format::kPatch && ! patch) patch = &o;
                if (o.type == ambika_format::kPart && ! part) part = &o;
            }
            if (! patch || ! part) continue;
            ++files;
            const auto values = ambika_format::toEngineValues (patch->data.data(), part->data.data(), false);
            // After GET, the base is what the Ambika sent: every byte survives.
            PatchBytes base {}; PartBytes partBase {};
            std::copy (patch->data.begin(), patch->data.begin() + kPatchBytes, base.begin());
            std::copy (part->data.begin(), part->data.begin() + kPartBytes, partBase.begin());
            PatchBytes outPatch; PartBytes outPart;
            patchBytes (values.data(), false, base, outPatch);
            partBytes (values.data(), partBase, outPart);
            for (int i = 0; i < 104; ++i)
                if (paramIndex (ambika::plugin::TARGET_PATCH, i) >= 0)
                    CHECK (outPatch[(size_t) i] == patch->data[(size_t) i], "%s patch byte %d: %d vs %d",
                           f.getFileName().toRawUTF8(), i, outPatch[(size_t) i], patch->data[(size_t) i]);
            CHECK (outPatch == base, "%s patch bytes unchanged", f.getFileName().toRawUTF8());
            CHECK (outPart == partBase, "%s part bytes unchanged", f.getFileName().toRawUTF8());
            // From a blank base, every byte in range comes out as it was read.
            patchBytes (values.data(), false, PatchBytes {}, outPatch);
            partBytes (values.data(), PartBytes {}, outPart);
            for (int i = 0; i < 80; ++i)
            {
                const int pi = paramIndexOfPartByte (i);
                if (pi < 0 || (i == 15 && part->data[15] == 4)) continue;
                const auto& info = ambika::plugin::GetParameter (pi);
                const int read = info.min_value < 0 ? (int) (int8_t) part->data[(size_t) i] : (int) (part->data[(size_t) i] & (i >= 48 ? 0x7f : 0xff));
                if (read < info.min_value || read > info.max_value) continue;
                CHECK (outPart[(size_t) i] == part->data[(size_t) i], "%s part byte %d: %d vs %d",
                       f.getFileName().toRawUTF8(), i, outPart[(size_t) i], part->data[(size_t) i]);
            }
        }
        CHECK (files >= 30, "factory programs read: %d", files);
    }

    void testYamShapes()
    {
        for (int hw = 0; hw <= 42; ++hw)
        {
            const int plugin = pluginShape ((uint8_t) hw, true);
            if (hw == 0 || plugin != 0)
                CHECK (hardwareShape (plugin, true) == hw, "YAM shape %d -> %d -> %d", hw, plugin, hardwareShape (plugin, true));
        }
        CHECK (hardwareShape (38, false) < 38, "YAM-only shape on stock firmware falls back");
    }

    void testLink()
    {
        FakeSource source;
        HardwareLink link (source);
        Wire wire;
        wire.attach (link);
        link.testOpen();
        link.testTick();
        CHECK (wire.bytes.empty(), "nothing sent on connect (%d bytes)", (int) wire.bytes.size());

        // One knob: one NRPN on part 2's channel.
        const int cutoff = paramIndex (ambika::plugin::TARGET_PATCH, 16);
        source.values[1][(size_t) cutoff] = 99;
        link.testTick();
        const Bytes first { 0xb1, 99, 0, 0xb1, 98, 16, 0xb1, 6, 0, 0xb1, 38, 99 };
        CHECK (wire.bytes == first, "one edit = one NRPN (%d bytes)", (int) wire.bytes.size());
        wire.clear();
        // A sweep: only the latest value, address not repeated.
        source.values[1][(size_t) cutoff] = 100;
        source.values[1][(size_t) cutoff] = 101;
        link.testTick();
        CHECK (wire.bytes.size() == 6 && wire.bytes.back() == 101, "sweep sends the latest value only");
        wire.clear();
        link.testTick();
        CHECK (wire.bytes.empty(), "no change, nothing sent");

        // A preset load (many changes): one patch dump.
        for (int a = 0; a < 24; ++a)
            if (const int i = paramIndex (ambika::plugin::TARGET_PATCH, a); i >= 0)
                source.values[2][(size_t) i] = ambika::plugin::GetParameter (i).max_value;
        link.testTick();
        Decoded d;
        CHECK (decode (wire.bytes, d) && d.command == 1 && d.argument == 3, "preset load = patch dump for part 3");
        wire.clear();

        // A part on omni: NRPN would reach other parts on the Ambika, so a dump.
        source.channels[3] = 0;
        link.testTick();  // the multi changes: dump
        CHECK (decode (wire.bytes, d) && d.command == 4 && d.data[12] == 0, "multi dump after a channel change");
        wire.clear();
        source.values[3][(size_t) cutoff] = 5;
        link.testTick();
        CHECK (decode (wire.bytes, d) && d.command == 1 && d.argument == 4, "omni part edit = patch dump");
        wire.clear();
        source.channels[3] = 4;
        link.testTick();
        wire.clear();

        // An edit made on the Ambika comes in, reaches the plug-in, and is not sent back.
        for (const auto& m : { juce::MidiMessage::controllerEvent (1, 99, 0), juce::MidiMessage::controllerEvent (1, 98, 17),
                               juce::MidiMessage::controllerEvent (1, 6, 0), juce::MidiMessage::controllerEvent (1, 38, 42) })
            link.testInput (m);
        const int resonance = paramIndex (ambika::plugin::TARGET_PATCH, 17);
        int got = 0;
        link.drainEdits ([&] (int part, int param, int value)
        {
            ++got;
            CHECK (part == 0 && param == resonance && value == 42, "hardware edit: part %d param %d value %d", part, param, value);
            source.values[(size_t) part][(size_t) param] = value;  // as the processor applies it
        });
        CHECK (got == 1, "one hardware edit (%d)", got);
        link.testTick();
        CHECK (wire.bytes.empty(), "hardware edit not echoed back (%d bytes)", (int) wire.bytes.size());

        // Our own NRPN echoed by MIDI OUT = full is ignored.
        source.values[0][(size_t) resonance] = 50;
        link.testTick();
        wire.clear();
        for (const auto& m : { juce::MidiMessage::controllerEvent (1, 99, 0), juce::MidiMessage::controllerEvent (1, 98, 17),
                               juce::MidiMessage::controllerEvent (1, 6, 0), juce::MidiMessage::controllerEvent (1, 38, 50) })
            link.testInput (m);
        got = 0;
        link.drainEdits ([&] (int, int, int) { ++got; });
        CHECK (got == 0, "own echo ignored");

        // FOLLOW off: edits from the Ambika are ignored.
        link.setFollow (false);
        for (const auto& m : { juce::MidiMessage::controllerEvent (1, 98, 17), juce::MidiMessage::controllerEvent (1, 38, 7) })
            link.testInput (m);
        got = 0;
        link.drainEdits ([&] (int, int, int) { ++got; });
        CHECK (got == 0, "FOLLOW off");
        link.setFollow (true);

        // GET: the request, then the Ambika's 13 dumps load into the plug-in.
        link.requestDump (-1);
        link.testTick();
        CHECK (wire.bytes == encodeRequest (kObjMulti, 0), "GET sends the multi request");
        wire.clear();
        // Unrequested dumps (echoes) are ignored; this one is requested.
        MultiBytes multi = initMulti();
        link.testInput (juce::MidiMessage::createSysExMessage (encodeObject (kObjMulti, 0, multi.data(), kMultiBytes).data() + 1,
                                                               (int) encodeObject (kObjMulti, 0, multi.data(), kMultiBytes).size() - 2));
        PatchBytes patch {}; PartBytes part {};
        patch[16] = 77;  // cutoff
        part[0] = 100;   // volume
        for (int p = 1; p <= kParts; ++p)
        {
            const auto a = encodeObject (kObjPatch, (uint8_t) p, patch.data(), kPatchBytes);
            const auto b = encodeObject (kObjPart, (uint8_t) p, part.data(), kPartBytes);
            link.testInput (juce::MidiMessage::createSysExMessage (a.data() + 1, (int) a.size() - 2));
            link.testInput (juce::MidiMessage::createSysExMessage (b.data() + 1, (int) b.size() - 2));
        }
        link.deliverDumps();
        CHECK (source.dumpsApplied == 1 && source.dumpPart == -1 && source.dumpObjects == 13,
               "GET loads 13 objects (%d, %d, %d)", source.dumpsApplied, source.dumpPart, (int) source.dumpObjects);
        CHECK (source.values[4][(size_t) cutoff] == 77, "part 5 cutoff from the Ambika");
        link.testTick();
        CHECK (wire.bytes.empty(), "what the Ambika sent is not sent back (%d bytes)", (int) wire.bytes.size());
        wire.clear();

        // SEND: multi + 6 x (patch, part).
        link.sendAll();
        link.testTick();
        int dumps = 0;
        SysExSplitter splitter;
        splitter.feed (wire.bytes.data(), (int) wire.bytes.size(), [&] (const Bytes& m) { if (decode (m, d)) ++dumps; });
        CHECK (dumps == 13, "SEND = 13 dumps (%d)", dumps);
        wire.clear();

        // SOUND = AMBIKA: notes are forwarded, programs are not.
        CHECK (! link.forwardsNotes(), "SOUND = PLUGIN keeps notes in the plug-in");
        link.setSound (HardwareLink::Sound::Ambika);
        link.testTick();  // all notes off on the change
        wire.clear();
        CHECK (link.forwardsNotes() && link.pluginSilent(), "SOUND = AMBIKA");
        link.forward (juce::MidiMessage::noteOn (2, 60, (juce::uint8) 100));
        link.forward (juce::MidiMessage::programChange (2, 5));
        link.forward (juce::MidiMessage::controllerEvent (2, 1, 64));
        link.testTick();
        const Bytes forwarded { 0x91, 60, 100, 0xb1, 1, 64 };
        CHECK (wire.bytes == forwarded, "note and mod wheel forwarded, program change kept back");
        link.close();
        CHECK (! link.isOpen(), "closed");
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    testSysExFormat();
    testNrpnFormat();
    testYamShapes();
    if (argc > 1)
        testRoundTrip (juce::File (juce::String (argv[1])));
    testLink();
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
