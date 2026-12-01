// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Preset management tests: runs the real processor and PresetManager against
// a temporary preset folder.

#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>
#include <algorithm>
#include <array>
#include <cstdio>
#include <functional>

#include "PluginProcessor.h"
#include "PresetSort.h"
#include "PageModel.h"

using namespace ambika_plugin;

namespace
{
    int failures = 0;

    void check (bool condition, const juce::String& what)
    {
        std::printf ("%s: %s\n", condition ? "PASS" : "FAIL", what.toRawUTF8());
        if (! condition)
            ++failures;
    }

    void set (AmbikaAudioProcessor& p, const juce::String& id, float value)
    {
        auto* parameter = p.parameters().getParameter (id);
        if (parameter == nullptr)
        {
            check (false, "parameter " + id + " exists");
            return;
        }
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    }

    float get (AmbikaAudioProcessor& p, const juce::String& id)
    {
        auto* raw = p.parameters().getRawParameterValue (id);
        return raw == nullptr ? NAN : raw->load();
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const auto dir = juce::File::createTempFile ("eureka-preset-test");
    dir.createDirectory();
    // Keep the user's real settings file out of the test.
    const auto settingsFile = juce::File::createTempFile ("eureka-preset-test.settings");
    AmbikaAudioProcessor::userSettingsFile() = settingsFile;
    // ... and the user's real Documents folder: the default preset folder
    // and the migration from Documents/eureka live under this one.
    const auto docs = juce::File::createTempFile ("shambika-docs");
    docs.createDirectory();
    PresetManager::documentsFolder() = docs;

    AmbikaAudioProcessor processor;
    auto& presets = processor.presets();
    presets.setDirectory (dir);
    presets.setUseTrash (false);

    check (presets.presetName (0) == "Init" && ! presets.isModified (0), "fresh parts are \"Init\" and unmodified");

    // Edit part 1 and save it.
    set (processor, "filter_cutoff", 20.0f);
    set (processor, "osc1_waveform", 16.0f);  // fm
    set (processor, "mod3_amount", -40.0f);
    set (processor, "part_polyphony", 0.0f);  // mono
    check (presets.isModified (0), "editing a part marks it modified");

    auto result = presets.save (0, "Deep Bass", { "Bass", "Mono", "dark" }, "tester", "test comment", false);
    check (result.wasOk(), "save: " + result.getErrorMessage());
    const auto file = dir.getChildFile ("Deep Bass.eurekapreset");
    check (file.existsAsFile(), "save writes Deep Bass.eurekapreset");
    check (file.loadFileAsString().contains ("\"format\": \"eureka-preset\"")
               || file.loadFileAsString().contains ("\"format\":\"eureka-preset\""),
           "preset file is tagged as an eureka! preset");
    check (! presets.isModified (0) && presets.presetName (0) == "Deep Bass", "after save: named and unmodified");

    result = presets.save (0, "Deep Bass", {}, {}, {}, false);
    check (result.failed(), "saving over an existing name without overwrite is refused");

    // Init.
    presets.initialise (0);
    check (get (processor, "filter_cutoff") == 96.0f && get (processor, "mod3_amount") == 0.0f,
           "init restores the default patch");
    check (presets.presetName (0) == "Init" && ! presets.isModified (0), "init names the part \"Init\"");

    // Load back.
    result = presets.load (0, file);
    check (result.wasOk(), "load: " + result.getErrorMessage());
    check (get (processor, "filter_cutoff") == 20.0f && get (processor, "osc1_waveform") == 16.0f
               && get (processor, "mod3_amount") == -40.0f && get (processor, "part_polyphony") == 0.0f,
           "load restores patch and part settings (incl. negative values)");
    check (presets.presetTags (0).contains ("dark") && presets.presetAuthor (0) == "tester",
           "load restores tags and author");

    // Load into another part leaves part 1 alone.
    set (processor, "filter_cutoff", 50.0f);
    result = presets.load (2, file);
    check (result.wasOk() && get (processor, "p3_filter_cutoff") == 20.0f && get (processor, "filter_cutoff") == 50.0f,
           "loading into part 3 changes part 3 only");
    check (presets.presetName (2) == "Deep Bass" && presets.isModified (0), "each part tracks its own preset");

    // A second preset; scan, neighbours, tags.
    presets.initialise (1);
    set (processor, "p2_osc1_waveform", 22.0f);
    result = presets.save (1, "Airy Pad", { "Pad" }, {}, {}, false);
    std::vector<PresetInfo> mine;
    const auto all = presets.scan();
    for (const auto& info : all)
        if (! info.factory)
            mine.push_back (info);
    check (mine.size() == 2 && mine[0].name == "Airy Pad" && mine[1].name == "Deep Bass",
           "scan lists the user's presets sorted by name");
    size_t index = 0;
    while (index < all.size() && all[index].file != presets.presetFile (1))
        ++index;
    check (index < all.size() && presets.neighbour (1, 1) == all[(index + 1) % all.size()].file
               && presets.neighbour (1, -1) == all[(index + all.size() - 1) % all.size()].file,
           "next/previous step through the list (user and factory presets)");

    // Rename.
    result = presets.rename (file, "Sub Bass");
    const auto renamed = dir.getChildFile ("Sub Bass.eurekapreset");
    check (result.wasOk() && renamed.existsAsFile() && ! file.existsAsFile(), "rename moves the file");
    check (presets.presetName (0) == "Sub Bass" && presets.presetFile (2) == renamed,
           "rename updates the parts using that preset");
    check (presets.rename (renamed, "Airy Pad").failed(), "rename refuses a name already taken");

    // Older or hand-written files: missing parameters load as defaults.
    const auto partial = dir.getChildFile ("Partial.eurekapreset");
    partial.replaceWithText (R"({"format":"eureka-preset","version":1,"name":"Partial",
                                 "parameters":{"filter_resonance":40,"bogus_parameter":3,"osc2_range":99}})");
    result = presets.load (3, partial);
    check (result.wasOk() && get (processor, "p4_filter_resonance") == 40.0f
               && get (processor, "p4_filter_cutoff") == 96.0f,
           "missing parameters load as defaults, unknown ones are ignored");
    check (get (processor, "p4_osc2_range") == 24.0f, "out-of-range values are clamped");
    check (presets.load (3, dir.getChildFile ("nope.eurekapreset")).failed(), "loading a non-preset fails cleanly");

    // Project state keeps preset names; restored parts are not "modified".
    set (processor, "p2_filter_cutoff", 10.0f);  // Part 2 modified at save time.
    juce::MemoryBlock saved;
    processor.getStateInformation (saved);
    AmbikaAudioProcessor restored;
    restored.presets().setDirectory (dir);
    restored.setStateInformation (saved.getData(), (int) saved.getSize());
    check (restored.presets().presetName (0) == "Sub Bass" && restored.presets().presetName (1) == "Airy Pad"
               && restored.presets().presetName (2) == "Sub Bass",
           "project state restores each part's preset name");
    check (! restored.presets().isModified (1) && get (restored, "p2_filter_cutoff") == 10.0f,
           "restored project keeps edited values");

    // Init everything also resets the voice routing.
    set (processor, ambika_plugin::voicePartId (3), 3.0f);
    set (processor, ambika_plugin::kVoiceModeId, 2.0f);
    set (processor, ambika_plugin::kUnisonId, 3.0f);
    set (processor, ambika_plugin::partKeyLowId (1), 60.0f);
    set (processor, "p5_filter_cutoff", 5.0f);
    auto defaultOf = [&] (const juce::String& id)
    {
        auto* p = processor.getParameters()[0];
        for (auto* q : processor.getParameters())
            if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (q); withId != nullptr && withId->paramID == id)
                p = q;
        return p->getDefaultValue();
    };
    auto normalised = [&] (const juce::String& id)
    {
        for (auto* q : processor.getParameters())
            if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (q); withId != nullptr && withId->paramID == id)
                return q->getValue();
        return -1.0f;
    };
    const juce::StringArray resetIds { ambika_plugin::kOutputGainId, ambika_plugin::voiceOutputId (2) };
    for (const auto& id : resetIds)
        for (auto* q : processor.getParameters())
            if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (q); withId != nullptr && withId->paramID == id)
                q->setValueNotifyingHost (q->getDefaultValue() < 0.5f ? 0.9f : 0.1f);
    set (processor, ambika_plugin::voiceCardId (1), 2.0f);
    presets.initialiseAll();
    bool allReset = true;
    for (const auto& id : resetIds)
        allReset = allReset && std::abs (normalised (id) - defaultOf (id)) < 1e-6f;
    check (allReset, "init everything resets the output gain and each voice's output");
    check (get (processor, ambika_plugin::voiceCardId (1)) == 2.0f, "init everything keeps the installed filter cards");
    check (get (processor, ambika_plugin::voicePartId (3)) == 2.0f && get (processor, ambika_plugin::kVoiceModeId) == 0.0f
               && get (processor, ambika_plugin::kUnisonId) == 1.0f && get (processor, ambika_plugin::partKeyLowId (1)) == 0.0f,
           "init everything resets voice cards (hardware split), voice mode (per part), unison and splits");
    check (get (processor, ambika_plugin::voicePartId (0)) == 1.0f && get (processor, ambika_plugin::partChannelId (0)) == 1.0f
               && get (processor, ambika_plugin::partChannelId (1)) == 2.0f,
           "hardware layout: voice 1 on part 1, part 1 on channel 1, part 2 on channel 2");
    presets.applyLayout (true);
    check (get (processor, ambika_plugin::voicePartId (3)) == 1.0f && get (processor, ambika_plugin::partChannelId (1)) == 0.0f,
           "layout switch: all voices on part 1, all channels");
    presets.applyLayout (false);
    check (get (processor, ambika_plugin::voicePartId (3)) == 2.0f, "layout switch back to the hardware split");
    check (get (processor, "p5_filter_cutoff") == 96.0f && presets.presetName (4) == "Init",
           "init everything resets every part's sound");
    set (processor, ambika_plugin::voicePartId (2), 2.0f);
    presets.initialise (0);
    check (get (processor, ambika_plugin::voicePartId (2)) == 2.0f, "init part leaves the voice routing alone");

    // Delete.
    result = presets.remove (renamed);
    check (result.wasOk() && ! renamed.existsAsFile() && presets.presetFile (0) == juce::File(),
           "delete removes the file and unlinks parts");

    // ---- Ambika factory programs and file import ---------------------------
    using namespace ambika_plugin::ambika_format;
    const auto& factory = PresetManager::factoryPresets();
    check (factory.size() == 128, "128 Ambika factory programs are built in (" + juce::String ((int) factory.size()) + ")");
    check (factory[0].name == "junon" && factory[0].factory && factory[0].tags.contains ("Factory"),
           "factory program 000 is \"junon\", tagged Factory");
    int listed = 0;
    for (const auto& info : presets.scan())
        listed += info.factory ? 1 : 0;
    check (listed == 128, "the browser lists the factory programs");

    // Load a factory program into part 2 and compare with the raw file.
    const juce::File programsDir (AMBIKA_PROGRAMS_DIR);
    Bundle raw;
    check (parseFile (programsDir.getChildFile ("005.PRO"), raw).wasOk(), "parse 005.PRO from the Ambika repository");
    const auto* rawPatch = raw.find (kPatch, 0);
    const auto* rawPart = raw.find (kPart, 0);
    check (rawPatch != nullptr && rawPart != nullptr, ".PRO holds a patch and part settings");
    result = presets.load (1, factory[5].file);
    check (result.wasOk() && presets.presetName (1) == raw.name && ! presets.isModified (1),
           "load factory program into part 2: " + presets.presetName (1));
    bool matches = rawPatch != nullptr;
    for (int i = 0; matches && i < ambika::plugin::NumParameters(); ++i)
    {
        const auto& info = ambika::plugin::GetParameter (i);
        if (info.target != ambika::plugin::TARGET_PATCH || info.address >= 104)
            continue;
        int expected = info.min_value < 0 ? (int) (int8_t) rawPatch->data[info.address] : rawPatch->data[info.address];
        expected = juce::jlimit<int> (info.min_value, info.max_value, expected);
        matches = juce::roundToInt (get (processor, partParameterId (1, info)))
                  == (info.choices ? expected - info.min_value : expected);
        if (! matches)
            std::printf ("      mismatch %s: param %.1f, byte %d -> expected %d\n", info.id,
                         get (processor, partParameterId (1, info)), rawPatch->data[info.address], expected);
    }
    check (matches, "every patch parameter matches the program's bytes");
    check (processor.parameters().getParameter ("p2_filter_model") == nullptr
               && processor.parameters().getParameter ("p2_filter_variant") == nullptr,
           "the retired filter model and variant are no host parameters");

    // A preset from an earlier build with a Surge filter (model 3) loads as
    // the Ambika SVF and keeps its filter mode, cutoff and resonance.
    {
        const auto old = dir.getChildFile ("Old Surge.eurekapreset");
        old.replaceWithText (R"({ "format": "eureka-preset", "version": 1, "name": "Old Surge",
            "parameters": { "filter_model": 3, "filter_variant": 2, "filter_mode": 2,
                            "filter_cutoff": 33, "filter_resonance": 21 } })");
        result = presets.load (3, old);
        check (result.wasOk() && get (processor, "p4_filter_mode") == 2.0f && get (processor, "p4_filter_cutoff") == 33.0f
                   && get (processor, "p4_filter_resonance") == 21.0f,
               "a preset with filter model 3 loads as the Ambika SVF, mode/cutoff/resonance kept");
        old.deleteFile();
    }
    check (presets.rename (factory[5].file, "x").failed() && presets.remove (factory[5].file).failed(),
           "factory presets cannot be renamed or deleted");

    // A .PRO file from disk.
    result = presets.load (2, programsDir.getChildFile ("000.PRO"));
    check (result.wasOk() && presets.presetName (2) == "junon" && presets.presetFile (2) == juce::File(),
           "load a .PRO file into part 3 (not saved over)");

    // The same patch as a SysEx dump.
    auto sysex = [] (int command, int argument, const std::vector<uint8_t>& data)
    {
        juce::MemoryOutputStream out;
        for (uint8_t b : { 0xf0, 0x00, 0x21, 0x02, 0x00, 0x04 }) out.writeByte ((char) b);
        out.writeByte ((char) command);
        out.writeByte ((char) argument);
        uint8_t checksum = 0;
        for (auto b : data)
        {
            checksum = (uint8_t) (checksum + b);
            out.writeByte ((char) (b >> 4));
            out.writeByte ((char) (b & 0x0f));
        }
        out.writeByte ((char) (checksum >> 4));
        out.writeByte ((char) (checksum & 0x0f));
        out.writeByte ((char) 0xf7);
        return out.getMemoryBlock();
    };
    const auto syxFile = dir.getChildFile ("dump.syx");
    syxFile.replaceWithData (sysex (1, 0, rawPatch->data).getData(), rawPatch->data.size() * 2 + 11);
    result = presets.load (3, syxFile);
    check (result.wasOk() && get (processor, "p4_osc1_waveform") == get (processor, "p2_osc1_waveform")
               && get (processor, "p4_filter_cutoff") == get (processor, "p2_filter_cutoff"),
           "load an Ambika SysEx patch dump");
    auto corrupt = sysex (1, 0, rawPatch->data);
    static_cast<uint8_t*> (corrupt.getData())[20] ^= 0x01;
    syxFile.replaceWithData (corrupt.getData(), corrupt.getSize());
    check (presets.load (3, syxFile).failed(), "a SysEx dump with a bad checksum is rejected");
    // A patch on its own replaces the patch only, as on the hardware: the
    // part's settings, arpeggiator and sequences stay (bug 5).
    {
        set (processor, "p4_part_volume", 50.0f);
        set (processor, "p4_arp_mode", 1.0f);
        set (processor, "p4_arp_divider", 3.0f);
        set (processor, "p4_seq1_step3", 7.0f);
        set (processor, "p4_pattern_note2", 41.0f);
        syxFile.replaceWithData (sysex (1, 0, rawPatch->data).getData(), rawPatch->data.size() * 2 + 11);
        check (presets.load (3, syxFile).wasOk() && get (processor, "p4_part_volume") == 50.0f
                   && get (processor, "p4_arp_mode") == 1.0f && get (processor, "p4_arp_divider") == 3.0f
                   && get (processor, "p4_seq1_step3") == 7.0f && get (processor, "p4_pattern_note2") == 41.0f,
               "a patch dump keeps the part's settings, arpeggiator and sequences");
        const auto older = dir.getChildFile ("No Sequences.eurekapreset");
        older.replaceWithText (R"({ "format": "eureka-preset", "version": 1, "name": "No Sequences",
            "parameters": { "filter_cutoff": 44 } })");
        check (presets.load (3, older).wasOk() && get (processor, "p4_filter_cutoff") == 44.0f
                   && get (processor, "p4_arp_mode") == 1.0f && get (processor, "p4_seq1_step3") == 7.0f
                   && get (processor, "p4_pattern_note2") == 41.0f,
               "a preset without sequence settings keeps the part's arpeggiator and sequences");
        older.deleteFile();
    }

    // A multi (.MUL): part 1 = 000.PRO on voices 1,3,5 below C4; part 2 =
    // 005.PRO on voices 2,4,6 from C4.
    Bundle junon;
    parseFile (programsDir.getChildFile ("000.PRO"), junon);
    auto riffObject = [] (juce::MemoryOutputStream& out, int type, int alias, const std::vector<uint8_t>& data)
    {
        out.write ("obj ", 4);
        out.writeInt ((int) data.size() + 4);
        out.writeByte ((char) (type + 1));
        out.writeByte ((char) alias);
        out.writeShort (0);
        out.write (data.data(), data.size());
    };
    juce::MemoryOutputStream body;
    body.write ("MBKS", 4);
    body.write ("name", 4);
    body.writeInt (16);
    body.write ("split test      ", 16);
    std::vector<uint8_t> multi (kMultiSize, 0);
    const uint8_t mapping[] = { 1, 0, 59, 0x15, 1, 60, 127, 0x2a };
    std::copy (std::begin (mapping), std::end (mapping), multi.begin());
    multi[24] = 133;  // clock BPM
    riffObject (body, kMulti, 0, multi);
    riffObject (body, kPatch, 1, junon.find (kPatch, 0)->data);
    riffObject (body, kPart, 1, junon.find (kPart, 0)->data);
    riffObject (body, kPatch, 2, rawPatch->data);
    riffObject (body, kPart, 2, rawPart->data);
    juce::MemoryOutputStream mul;
    mul.write ("RIFF", 4);
    mul.writeInt ((int) body.getDataSize());
    mul.write (body.getData(), body.getDataSize());
    const auto mulFile = dir.getChildFile ("SPLIT.MUL");
    mulFile.replaceWithData (mul.getData(), mul.getDataSize());
    presets.initialiseAll();
    result = presets.load (0, mulFile);
    check (result.wasOk() && get (processor, voicePartId (0)) == 1.0f && get (processor, voicePartId (1)) == 2.0f
               && get (processor, voicePartId (4)) == 1.0f && get (processor, voicePartId (5)) == 2.0f,
           "a .MUL multi sets the voice cards (1,3,5 -> part 1; 2,4,6 -> part 2)");
    check (get (processor, partKeyHighId (0)) == 59.0f && get (processor, partKeyLowId (1)) == 60.0f,
           "a .MUL multi sets the keyboard splits");
    check (get (processor, "multi_bpm") == 133.0f, "a .MUL multi sets the internal BPM");
    check (get (processor, "p2_osc1_waveform") == get (processor, "p4_osc1_waveform") && presets.presetName (0) == "split test 1",
           "a .MUL multi loads each part's patch");
    presets.load (4, programsDir.getChildFile ("005.PRO"));
    set (processor, "p5_filter_cutoff", 5.0f);
    result = presets.load (0, mulFile);
    check (get (processor, "p5_filter_cutoff") == 96.0f && presets.presetName (4) == "Init",
           "a .MUL multi initialises the parts it leaves out");
    check (presets.multiName().startsWith ("split test") && presets.multiFile() == juce::File(),
           "a .MUL multi names the multi and is not saved over: " + presets.multiName());

    // The patches for the hardware test protocol (tests/data/hardware-test-patches,
    // written by make.js): INIT with the protocol's edits, as SysEx dumps that
    // load into the plug-in and encode back to the same bytes.
    {
        const juce::File patchDir (AMBIKA_TEST_PATCHES_DIR);
        const auto* init = reinterpret_cast<const uint8_t*> (&ambika::plugin::DefaultPatch());
        static_assert (sizeof (ambika::plugin::DefaultPatch()) == kPatchSize, "patch size");
        using Edits = std::vector<std::pair<int, int>>;
        // osc 2 none, mix balance 0, ENV 2 to cutoff 0, ENV 3 A0 D0 S127 R0, vibrato 0.
        const Edits common { { 4, 0 }, { 8, 0 }, { 22, 0 }, { 40, 0 }, { 41, 0 }, { 42, 127 }, { 43, 0 }, { 91, 0 } };
        const std::vector<std::pair<const char*, Edits>> tests {
            { "T1", { { 0, 19 }, { 1, 63 }, { 18, 0 }, { 16, 0 }, { 17, 0 } } },
            { "T2", { { 0, 0 }, { 18, 0 }, { 16, 60 }, { 17, 40 } } },
            { "T3", { { 0, 4 }, { 18, 0 }, { 16, 127 }, { 17, 0 }, { 8, 55 } } },
            { "T4", { { 0, 0 }, { 18, 2 }, { 16, 115 }, { 17, 63 } } },
            { "T4b", { { 0, 1 }, { 18, 2 }, { 16, 127 }, { 17, 63 } } },
            { "T5", { { 0, 4 }, { 18, 0 }, { 16, 127 }, { 17, 0 } } },
            { "T5b", { { 0, 19 }, { 1, 63 }, { 18, 2 }, { 16, 0 }, { 17, 0 } } },
            { "T6", { { 0, 1 }, { 18, 0 }, { 16, 127 }, { 17, 0 } } },
            { "T7", { { 0, 19 }, { 1, 63 }, { 18, 0 }, { 16, 60 }, { 17, 0 } } },
        };
        for (const auto& [name, edits] : tests)
        {
            std::vector<uint8_t> expected (init, init + kPatchSize);
            for (const auto& [address, value] : common) expected[(size_t) address] = (uint8_t) value;
            for (const auto& [address, value] : edits) expected[(size_t) address] = (uint8_t) value;
            const auto file = patchDir.getChildFile (juce::String (name) + ".syx");
            juce::MemoryBlock bytes;
            Bundle parsed;
            const bool read = file.loadFileAsData (bytes) && parseFile (file, parsed).wasOk();
            const auto* patch = read ? parsed.find (kPatch, 0) : nullptr;
            check (patch != nullptr && patch->data == expected, juce::String (name) + ".syx is INIT with the protocol's edits");
            if (patch == nullptr)
                continue;
            const auto encoded = sysex (1, 0, patch->data);
            check (encoded == bytes, juce::String (name) + ".syx encodes back to the same bytes");
            check (presets.load (5, file).wasOk(), "load " + juce::String (name) + ".syx");
            bool same = true;
            for (int i = 0; same && i < ambika::plugin::NumParameters(); ++i)
            {
                const auto& info = ambika::plugin::GetParameter (i);
                if (info.target != ambika::plugin::TARGET_PATCH || info.address >= 104)
                    continue;
                int value = info.min_value < 0 ? (int) (int8_t) expected[info.address] : expected[info.address];
                value = juce::jlimit<int> (info.min_value, info.max_value, value);
                same = juce::roundToInt (get (processor, partParameterId (5, info))) == (info.choices ? value - info.min_value : value);
                if (! same)
                    std::printf ("      %s mismatch %s: %.1f\n", name, info.id, get (processor, partParameterId (5, info)));
            }
            check (same, juce::String (name) + ".syx sets every patch parameter");
        }
    }

    // Sequencer settings in Ambika part data and .SEQ objects.
    {
        auto valueOf = [] (const std::vector<int>& values, const char* id)
        {
            for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
                if (juce::String (ambika::plugin::GetParameter (i).id) == id)
                    return values[(size_t) i];
            return -999;
        };
        std::vector<uint8_t> part (kPartSize, 0);
        part[7] = 2; part[8] = 1; part[9] = 3; part[10] = 5; part[11] = 4;
        part[12] = 8; part[13] = 32; part[14] = 0;      // 32 is kept (hardware range 1..32), 0 becomes 1
        part[16 + 3] = 200; part[32 + 0] = 77;
        part[4] = 6;                                    // raga: bhairav
        part[48 + 0] = 64; part[49 + 0] = 10;           // step 1: no gate, no tie
        part[48 + 4] = 60 | 0x80; part[49 + 4] = 100 | 0x80;  // step 3: gate and tie
        const auto v = toEngineValues (nullptr, part.data());
        check (valueOf (v, "arp_mode") == 2 && valueOf (v, "arp_direction") == 1 && valueOf (v, "arp_octave") == 3
                   && valueOf (v, "arp_pattern") == 5 && valueOf (v, "arp_divider") == 4,
               "part data sets the arpeggiator");
        check (valueOf (v, "part_raga") == 6, "part data sets the raga");
        check (valueOf (v, "seq1_length") == 8 && valueOf (v, "seq2_length") == 32 && valueOf (v, "pattern_length") == 1,
               "part data sets the sequence lengths, clamped to 1..32");
        check (valueOf (v, "seq1_step4") == 200 && valueOf (v, "seq2_step1") == 77, "part data sets the Seq 1/2 steps");
        check (valueOf (v, "pattern_note3") == 60 && valueOf (v, "pattern_velocity3") == 100
                   && valueOf (v, "pattern_gate3") == 1 && valueOf (v, "pattern_legato3") == 1
                   && valueOf (v, "pattern_note1") == 64 && valueOf (v, "pattern_velocity1") == 10
                   && valueOf (v, "pattern_gate1") == 0 && valueOf (v, "pattern_legato1") == 0,
               "part data sets the pattern notes, velocities, gates and ties");

        const std::vector<uint8_t> sequence (part.begin() + 8, part.begin() + 8 + kSequenceSize);
        const auto asPart = sequenceAsPart (sequence.data(), nullptr);
        const auto s = toEngineValues (nullptr, asPart.data());
        check (valueOf (s, "arp_mode") == 0 && valueOf (s, "arp_direction") == 1 && valueOf (s, "seq1_step4") == 200
                   && valueOf (s, "pattern_gate3") == 1,
               "a sequence object is part data from byte 8, without the arp mode");

        // A .SEQ file on part 3 sets the steps and keeps the patch. The
        // object is written from the firmware's layout (controller/part.h,
        // storage.cc: 72 bytes from PartData byte 8), not from the importer:
        // 0 arp direction, 1 octave, 2 pattern, 3 divider, 4-6 lengths,
        // 7 polyphony, 8-23 Seq 1, 24-39 Seq 2, 40-71 pattern note/velocity
        // pairs (bit 7: gate / legato).
        std::vector<uint8_t> seqObject (72, 0);
        seqObject[1] = 2;                       // arp octave
        seqObject[4] = 8; seqObject[5] = 32; seqObject[6] = 3;
        seqObject[8 + 3] = 200;                 // Seq 1 step 4
        seqObject[24 + 0] = 77;                 // Seq 2 step 1
        seqObject[40 + 2 * 2] = 60 | 0x80;      // pattern step 3: note 60, gate
        seqObject[41 + 2 * 2] = 100 | 0x80;     //   velocity 100, legato
        auto seqFileWith = [&] (const std::vector<uint8_t>& object, const char* fileName)
        {
            juce::MemoryOutputStream seqBody;
            seqBody.write ("MBKS", 4);
            seqBody.write ("name", 4);
            seqBody.writeInt (16);
            seqBody.write ("seq test        ", 16);
            riffObject (seqBody, kSequence, 0, object);
            juce::MemoryOutputStream seq;
            seq.write ("RIFF", 4);
            seq.writeInt ((int) seqBody.getDataSize());
            seq.write (seqBody.getData(), seqBody.getDataSize());
            const auto file = dir.getChildFile (fileName);
            file.replaceWithData (seq.getData(), seq.getDataSize());
            return file;
        };
        const auto seqFile = seqFileWith (seqObject, "TEST.SEQ");
        const auto cutoffBefore = get (processor, "p3_filter_cutoff");
        const auto nameBefore = presets.presetName (2);
        set (processor, "p3_part_polyphony", 1.0f);  // poly; byte 7 of the object is 0 (mono)
        result = presets.load (2, seqFile);
        check (get (processor, "p3_part_polyphony") == 0.0f,
               "a .SEQ sets the part's polyphony mode, which shares the sequence bytes");
        check (result.wasOk() && get (processor, "p3_arp_octave") == 2.0f
                   && get (processor, "p3_seq1_steps") == 8.0f && get (processor, "p3_seq2_steps") == 32.0f
                   && get (processor, "p3_pattern_steps") == 3.0f
                   && get (processor, "p3_seq1_step4") == 200.0f && get (processor, "p3_seq2_step1") == 77.0f
                   && get (processor, "p3_pattern_note3") == 60.0f && get (processor, "p3_pattern_velocity3") == 100.0f
                   && get (processor, "p3_pattern_gate3") == 1.0f && get (processor, "p3_pattern_legato3") == 1.0f
                   && get (processor, "p3_pattern_gate1") == 0.0f,
               "a .SEQ (firmware layout) sets the part's sequencer: " + result.getErrorMessage());
        check (get (processor, "p3_filter_cutoff") == cutoffBefore && presets.presetName (2) == nameBefore,
               "a .SEQ keeps the part's patch and preset name");
        // A truncated sequence object is refused and changes nothing.
        set (processor, "p3_seq1_step4", 9.0f);
        std::vector<uint8_t> shortObject (seqObject.begin(), seqObject.begin() + 71);
        result = presets.load (2, seqFileWith (shortObject, "SHORT.SEQ"));
        check (result.failed() && get (processor, "p3_seq1_step4") == 9.0f,
               "a .SEQ with a short sequence object is refused");
        juce::StringArray seqErrors;
        check (presets.importToLibrary ({ seqFile }, seqErrors) == 1 && seqErrors.isEmpty(),
               "import preserves SEQUENCE as one object");
        const auto importedSeq = dir.getChildFile ("Imported/seq test.eurekaseq");
        set (processor, "p3_seq1_step4", 9.0f);
        check (presets.load (2, importedSeq).wasOk() && get (processor, "p3_seq1_step4") == 200.0f
                   && get (processor, "p3_filter_cutoff") == cutoffBefore && presets.presetName (2) == nameBefore,
               "imported SEQUENCE restores only sequence scope");

        // Factory programs carry their sequences. Every factory part block
        // holds the engine's default steps (0xff), so the steps are zeroed
        // first: the check then fails unless the load really writes them.
        bool found = false;
        for (int n = 0; n < 128 && ! found; ++n)
        {
            Bundle b;
            if (parseFile (programsDir.getChildFile (juce::String (n).paddedLeft ('0', 3) + ".PRO"), b).failed())
                continue;
            if (const auto* pd = b.find (kPart, 0); pd != nullptr && pd->data[16] != 0)
            {
                for (int i = 1; i <= 16; ++i)
                    set (processor, "p5_seq1_step" + juce::String (i), 0.0f);
                result = presets.load (4, factory[(size_t) n].file);
                found = result.wasOk();
                for (int i = 1; i <= 16; ++i)
                    found = found && get (processor, "p5_seq1_step" + juce::String (i)) == (float) pd->data[(size_t) (15 + i)];
            }
        }
        check (found, "a factory program loads its Seq 1 steps");
    }

    // Library import: a complete hardware multi remains one object.
    for (int p = 3; p <= kNumParts; ++p)
    {
        riffObject (body, kPatch, p, rawPatch->data);
        riffObject (body, kPart, p, rawPart->data);
    }
    juce::MemoryOutputStream complete;
    complete.write ("RIFF", 4);
    complete.writeInt ((int) body.getDataSize());
    complete.write (body.getData(), body.getDataSize());
    const auto completeFile = dir.getChildFile ("COMPLETE.MUL");
    completeFile.replaceWithData (complete.getData(), complete.getDataSize());
    const auto patchFile = dir.getChildFile ("independent.syx");
    const auto patchBytes = sysex (1, 4, rawPatch->data);
    patchFile.replaceWithData (patchBytes.getData(), patchBytes.getSize());
    juce::StringArray errors;
    const int added = presets.importToLibrary ({ programsDir.getChildFile ("001.PRO"), completeFile, patchFile }, errors);
    check (added == 3 && errors.isEmpty(), "import preserves PROGRAM, MULTI and PATCH as three objects");
    check (presets.importToLibrary ({ mulFile }, errors) == 0 && errors.size() == 1,
           "import rejects incomplete MULTI instead of splitting or inventing parts");
    const auto folder = dir.getChildFile ("Imported");
    const auto importedAlt = folder.findChildFiles (juce::File::findFiles, false, "moof*");
    check (! importedAlt.isEmpty() && presets.load (5, importedAlt[0]).wasOk()
               && presets.presetFile (5) == importedAlt[0], "imported PROGRAM loads with library identity");
    const auto importedPatch = folder.getChildFile ("independent.eurekapatch");
    const auto beforeName = presets.presetName (5);
    const auto beforeFile = presets.presetFile (5);
    set (processor, "p6_seq1_step1", 73.0f);
    check (presets.load (5, importedPatch).wasOk() && get (processor, "p6_seq1_step1") == 73.0f
               && presets.presetName (5) == beforeName && presets.presetFile (5) == beforeFile,
           "imported addressed PATCH retains target sequence and PROGRAM identity");
    const auto importedMulti = folder.getChildFile ("split test.eurekamulti");
    set (processor, "multi_bpm", 100.0f);
    check (presets.loadMulti (importedMulti).wasOk() && presets.multiFile() == importedMulti
               && get (processor, "multi_bpm") == 133.0f && get (processor, partKeyHighId (0)) == 59.0f
               && get (processor, voicePartId (5)) == 2.0f,
           "imported MULTI restores routing, clock and library identity");
    check (! presets.isMultiModified(), "imported MULTI starts clean");
    set (processor, "multi_bpm", 134.0f);
    check (presets.isMultiModified(), "imported MULTI detects clock edit");
    set (processor, "multi_bpm", 133.0f);
    check (! presets.isMultiModified(), "imported MULTI returns clean on revert");
    int kinds = 0;
    for (const auto& info : presets.scan())
    {
        if (info.file == importedPatch && info.objectType == StorageObjectType::Patch) kinds |= 1;
        if (info.file == importedMulti && info.objectType == StorageObjectType::Multi) kinds |= 2;
        if (info.file == folder.getChildFile ("seq test.eurekaseq") && info.objectType == StorageObjectType::Sequence) kinds |= 4;
        if (! importedAlt.isEmpty() && info.file == importedAlt[0] && info.objectType == StorageObjectType::Program) kinds |= 8;
    }
    check (kinds == 15, "import library scan reports all four storage types");

    // ---- Multis: the whole instrument in one file --------------------------
    {
        // A setup worth keeping: every part different, a saved preset in
        // part 1 that is then tweaked, a split and voice routing.
        for (int part = 0; part < kNumParts; ++part)
        {
            set (processor, partParameterId (part, juce::String ("filter_cutoff")), (float) (20 + part * 10));
            set (processor, partParameterId (part, juce::String ("arp_mode")), (float) (part % 3));
            set (processor, partParameterId (part, juce::String ("seq1_step1")), (float) (part * 7));
        }
        check (presets.save (0, "Multi Lead", { "Lead" }, "me", {}, true).wasOk(), "save a preset for part 1");
        set (processor, "filter_resonance", 33.0f);  // Part 1 now differs from "Multi Lead".
        set (processor, partParameterId (1, juce::String ("filter_resonance")), 44.0f);
        // Filter cards: voice 2 an SMR4, voice 5 an SMR4 with the 2-pole
        // jumper, voice 3 a 4P in a 4-Pole Mission mode and flavour. Set
        // before "Multi Pad" is saved: they are part of part 2's sound.
        set (processor, voiceCardId (1), 2.0f);
        set (processor, voiceCardId (4), 3.0f);
        set (processor, voiceCardId (2), 1.0f);
        set (processor, voicePoleMixId (2), 7.0f);
        set (processor, voiceFlavourId (2), 2.0f);
        check (presets.save (1, "Multi Pad", { "Pad" }, {}, {}, true).wasOk(), "save a preset for part 2");
        set (processor, voicePartId (0), 2.0f);
        set (processor, voicePartId (5), 6.0f);
        set (processor, voiceOutputId (3), 1.0f);
        set (processor, partKeyHighId (0), 59.0f);
        set (processor, partKeyLowId (1), 60.0f);
        set (processor, kVoiceModeId, 1.0f);
        set (processor, kUnisonId, 3.0f);

        // Everything a multi covers, by host parameter ID.
        juce::StringArray ids { kVoiceModeId, kUnisonId };
        for (int voice = 0; voice < kNumVoices; ++voice)
            ids.addArray ({ voicePartId (voice), voiceOutputId (voice),
                            voiceCardId (voice), voicePoleMixId (voice), voiceFlavourId (voice) });
        for (int part = 0; part < kNumParts; ++part)
        {
            ids.addArray ({ partKeyLowId (part), partKeyHighId (part) });
            for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
                ids.add (partParameterId (part, ambika::plugin::GetParameter (i)));
        }
        std::vector<float> before;
        for (const auto& id : ids)
            before.push_back (get (processor, id));

        check (presets.saveMulti ("My Setup", { "Pad" }, "me", "two parts split", false).wasOk()
                   && presets.multiName() == "My Setup",
               "save a multi");
        const auto multiFile = dir.getChildFile ("Multis").getChildFile ("My Setup.eurekamulti");
        check (multiFile.existsAsFile(), "the multi is stored in presets/Multis");
        check (presets.saveMulti ("My Setup", {}, {}, {}, false).failed(), "a multi is not replaced without asking");
        check (presets.presetFile (0) == dir.getChildFile ("Multi Lead.eurekapreset")
                   && presets.presetName (0) == "Multi Lead" && presets.isModified (0),
               "MULTI save preserves independent modified PROGRAM identity");
        const auto multiJson = juce::JSON::parse (multiFile);
        const auto embedded = multiJson.getProperty ("parts", {});
        check (embedded.isArray() && embedded[0].getProperty ("file", {}).toString().isEmpty(),
               "MULTI embedded modified PROGRAM does not claim original file identity");
        check (! presets.isMultiModified(), "MULTI save establishes independent clean baseline");
        set (processor, partKeyHighId (0), 58.0f);
        check (presets.isMultiModified(), "MULTI detects routing change");
        set (processor, partKeyHighId (0), 59.0f);
        check (! presets.isMultiModified(), "MULTI routing revert restores clean baseline");
        check (presets.presetFile (1).getFileName() == "Multi Pad.eurekapreset",
               "an unchanged part still points at its preset");

        bool listed = false, skipped = true;
        for (const auto& info : presets.scan())
            if (info.file == multiFile)
                listed = info.multi && info.tags.contains ("Multi") && info.tags.contains ("Pad")
                         && info.partNames.size() == kNumParts && info.partNames[1] == "Multi Pad";
        for (int step = 0; step < 200 && skipped; ++step)
        {
            const auto next = presets.neighbour (2, 1);
            skipped = PresetManager::isEurekaPreset (next) || PresetManager::isFactory (next);
            presets.load (2, next);
        }
        check (listed, "the browser lists the multi with a Multi tag and its part names");
        check (skipped, "previous/next steps through sounds only, never onto a multi");

        presets.initialiseAll();
        set (processor, voiceOutputId (3), 0.0f);
        check (get (processor, voicePartId (0)) == 1.0f, "(everything initialised)");
        // Initialising the sounds leaves the hardware as built: the cards stay.
        check (get (processor, voiceCardId (1)) == 2.0f && get (processor, voiceCardId (4)) == 3.0f
                   && get (processor, voiceCardId (2)) == 1.0f,
               "initialising all parts keeps the voices' filter cards");
        check (get (processor, voicePoleMixId (2)) == 0.0f && get (processor, voiceFlavourId (2)) == 0.0f,
               "initialising all parts resets the 4P mode and flavour to the hardware sound (lp4, liquid)");
        for (int voice = 0; voice < kNumVoices; ++voice)
            for (const auto& id : { voiceCardId (voice), voicePoleMixId (voice), voiceFlavourId (voice) })
                set (processor, id, 0.0f);

        check (presets.load (4, multiFile).wasOk(), "load the multi");
        bool same = true;
        for (int i = 0; i < ids.size(); ++i)
            if (std::abs (get (processor, ids[i]) - before[(size_t) i]) > 1e-3f)
            {
                same = false;
                std::printf ("      %s: %g, expected %g\n", ids[i].toRawUTF8(), get (processor, ids[i]), before[(size_t) i]);
            }
        check (same, "every part (sound, arp, sequences) and the voice setup come back as saved");
        check (presets.presetName (0) == "Multi Lead" && presets.presetName (1) == "Multi Pad"
                   && presets.presetFile (1).getFileName() == "Multi Pad.eurekapreset"
                   && presets.presetTags (1).contains ("Pad") && ! presets.isModified (0) && ! presets.isModified (1),
               "each part gets back its preset name and link");
        check (presets.multiName() == "My Setup" && presets.multiFile() == multiFile && presets.multiAuthor() == "me",
               "the loaded multi is remembered");
        check (! presets.isMultiModified(), "loaded MULTI is clean");
        set (processor, "p6_filter_cutoff", 71.0f);
        check (presets.isMultiModified(), "MULTI detects edit in another part");
        juce::MemoryBlock dirtyMultiProject;
        processor.getStateInformation (dirtyMultiProject);
        presets.initialiseAll();
        check (! presets.isMultiModified(), "INIT ALL clears MULTI baseline");
        processor.setStateInformation (dirtyMultiProject.getData(), (int) dirtyMultiProject.getSize());
        check (presets.isMultiModified() && get (processor, "p6_filter_cutoff") == 71.0f,
               "MULTI dirty baseline survives project restore");
        set (processor, "p6_filter_cutoff", 70.0f);
        check (! presets.isMultiModified(), "MULTI restored project revert is clean");

        // The project remembers the multi, so Save multi offers its name.
        juce::MemoryBlock project;
        processor.getStateInformation (project);
        presets.initialiseAll();
        processor.setStateInformation (project.getData(), (int) project.getSize());
        check (presets.multiName() == "My Setup" && presets.multiFile() == multiFile && presets.presetName (1) == "Multi Pad",
               "a project restores the multi's name");
        check (get (processor, voiceCardId (1)) == 2.0f && get (processor, voiceCardId (4)) == 3.0f
                   && get (processor, voiceCardId (2)) == 1.0f && get (processor, voicePoleMixId (2)) == 7.0f
                   && get (processor, voiceFlavourId (2)) == 2.0f && get (processor, voiceCardId (0)) == 0.0f,
               "a project restores each voice's filter card, 4P mode and flavour");

        // A project or multi from before the filter cards: every voice an SVF.
        {
            auto tree = juce::ValueTree::fromXml (*AmbikaAudioProcessor::getXmlFromBinary (project.getData(), (int) project.getSize()));
            int removed = 0;
            const std::function<void (juce::ValueTree)> strip = [&] (juce::ValueTree node)
            {
                for (int i = node.getNumChildren(); --i >= 0;)
                {
                    auto child = node.getChild (i);
                    const auto id = child.getProperty ("id").toString();
                    if (id.startsWith ("multi_voice") && (id.endsWith ("_card") || id.contains ("_4p_")))
                    {
                        node.removeChild (i, nullptr);
                        ++removed;
                    }
                    else
                        strip (child);
                }
            };
            strip (tree);
            juce::MemoryBlock old;
            AmbikaAudioProcessor::copyXmlToBinary (*tree.createXml(), old);
            processor.setStateInformation (old.getData(), (int) old.getSize());
            bool allSvf = true;
            for (int voice = 0; voice < kNumVoices; ++voice)
                allSvf = allSvf && get (processor, voiceCardId (voice)) == 0.0f
                         && get (processor, voicePoleMixId (voice)) == 0.0f && get (processor, voiceFlavourId (voice)) == 0.0f;
            check (removed == 3 * kNumVoices && allSvf && get (processor, kUnisonId) == 3.0f,
                   "a project saved before the filter cards loads with every voice on the SVF card");

            // The multi file is JSON: drop the card entries of its "multi" object.
            juce::String oldMultiError = "the multi file holds no card entries";
            auto root = juce::JSON::parse (multiFile);
            if (auto* multi = root["multi"].getDynamicObject())
            {
                removed = 0;
                for (int voice = 0; voice < kNumVoices; ++voice)
                    for (const auto& id : { voiceCardId (voice), voicePoleMixId (voice), voiceFlavourId (voice) })
                        if (multi->hasProperty (id))
                        {
                            multi->removeProperty (id);
                            ++removed;
                        }
                const auto oldMulti = dir.getChildFile ("Multis").getChildFile ("Old Setup.eurekamulti");
                if (removed == 3 * kNumVoices && oldMulti.replaceWithText (juce::JSON::toString (root)))
                {
                    set (processor, voiceCardId (3), 2.0f);
                    const auto result = presets.load (0, oldMulti);
                    oldMultiError = result.wasOk() ? juce::String() : result.getErrorMessage();
                    if (result.wasOk() && get (processor, voiceCardId (3)) != 0.0f)
                        oldMultiError = "voice 4 kept its card";
                    oldMulti.deleteFile();
                }
            }
            if (oldMultiError.isNotEmpty())
                std::printf ("      %s\n", oldMultiError.toRawUTF8());
            check (oldMultiError.isEmpty(), "a multi saved before the filter cards loads with every voice on the SVF card");
            processor.setStateInformation (project.getData(), (int) project.getSize());
        }

        check (presets.rename (multiFile, "Our Setup").wasOk() && presets.multiName() == "Our Setup"
                   && dir.getChildFile ("Multis").getChildFile ("Our Setup.eurekamulti").existsAsFile(),
               "rename a multi");
        check (presets.load (0, dir.getChildFile ("Multis").getChildFile ("Our Setup.eurekamulti")).wasOk()
                   && get (processor, kUnisonId) == 3.0f,
               "a renamed multi still loads");
    }

    // The EXTRAS switches and the voices option never rewrite a song's
    // routing (bug 3); the switches are saved with the project (bug 4).
    {
        AmbikaAudioProcessor song;
        const auto routing = [&song]
        {
            juce::String s;
            for (int v = 0; v < 6; ++v)
                s << (int) get (song, voicePartId (v));
            for (int p = 0; p < 6; ++p)
                s << "/" << (int) get (song, partChannelId (p));
            return s;
        };
        song.setAllExtras (true);
        song.setAllVoicesOnPart1 (true);
        set (song, voicePartId (2), 4.0f);
        set (song, partChannelId (3), 5.0f);
        const auto custom = routing();
        song.setAllExtras (false);
        check (routing() == custom, "EXTRAS off keeps the song's voice routing");
        song.setAllExtras (true);
        check (routing() == custom, "EXTRAS on keeps the song's voice routing");
        song.setExtra (AdditionId::VoiceRouting, false);
        song.setExtra (AdditionId::VoiceRouting, true);
        check (routing() == custom, "the voice routing switch keeps the song's voice routing");
        song.setAllVoicesOnPart1 (true);
        check (routing() == custom, "clicking the lit voices option keeps the routing");
        song.setAllVoicesOnPart1 (false);
    }

    // The EXTRAS: host parameters, kept in the project, the per-user default
    // for new instances, older projects.
    {
        const auto flags = [] (const AmbikaAudioProcessor& p)
        {
            juce::String s (p.extrasMasterOn() ? "M" : "m");
            for (int i = 0; i < kNumAdditions; ++i)
                s << (p.extraSwitch (additionAt (i)) ? "1" : "0");
            return s;
        };
        const ExtrasDefaults factory;
        AmbikaAudioProcessor a;
        uint32_t factoryMask = 0;
        for (int i = 0; i < kNumAdditions; ++i)
            factoryMask |= factory.flags[(size_t) i] ? additionBit (additionAt (i)) : 0u;
        check (a.extrasMasterOn() && a.extrasMask() == factoryMask && ! a.extraOn (AdditionId::TunedWhistle),
               "a new instance has the factory EXTRAS: all on but the tuned whistle");

        // Host sync, both ways.
        a.setExtra (AdditionId::Pan, false);
        check (get (a, additionHostId (AdditionId::Pan)) == 0.0f && ! a.extraOn (AdditionId::Pan),
               "setExtra moves the host parameter");
        set (a, additionHostId (AdditionId::Yam), 0.0f);
        check (! a.extraSwitch (AdditionId::Yam) && ! a.extraOn (AdditionId::Yam), "the host parameter switches the EXTRA");
        set (a, kExtrasMasterId, 0.0f);
        check (! a.extrasMasterOn() && a.extrasMask() == 0 && a.extraSwitch (AdditionId::Unison),
               "the master off turns every EXTRA off and keeps the switches");
        check (a.parameters().getParameter (kExtrasMasterId)->getCurrentValueAsText() == "Off",
               "the master is an on/off host parameter");
        set (a, kExtrasMasterId, 1.0f);
        check (a.extraOn (AdditionId::Unison) && ! a.extraOn (AdditionId::Pan), "the master on restores the switches");

        // An editor click changes this instance only.
        {
            AmbikaAudioProcessor b;
            check (flags (b) == flags (AmbikaAudioProcessor()) && b.extraSwitch (AdditionId::Pan),
                   "an editor click does not change the per-user default");
        }

        // The project round trip.
        a.setExtra (AdditionId::TunedWhistle, true);
        const auto saved = flags (a);
        juce::MemoryBlock project;
        a.getStateInformation (project);
        {
            AmbikaAudioProcessor b;
            b.setStateInformation (project.getData(), (int) project.getSize());
            check (flags (b) == saved, "a project restores every EXTRA switch and the master");
        }

        // SAVE AS DEFAULT: new instances, and a project without the switches.
        a.saveExtrasAsDefault();
        {
            AmbikaAudioProcessor b;
            check (flags (b) == saved, "a new instance takes the saved default EXTRAS");
        }
        auto tree = juce::ValueTree::fromXml (*AmbikaAudioProcessor::getXmlFromBinary (project.getData(), (int) project.getSize()));
        for (int i = tree.getNumChildren(); --i >= 0;)
            if (extrasHostIds().contains (tree.getChild (i).getProperty ("id").toString())
                && tree.getChild (i).getProperty ("id").toString() != kAllVoicesOnPart1Id)
                tree.removeChild (i, nullptr);
        {
            juce::MemoryBlock old;
            AmbikaAudioProcessor::copyXmlToBinary (*tree.createXml(), old);
            AmbikaAudioProcessor b;
            b.setExtra (AdditionId::Pan, true);
            b.setStateInformation (old.getData(), (int) old.getSize());
            check (flags (b) == saved, "a version 4 project without a switch takes the per-user default for it");
        }
        {
            // Versions 1-3 played every addition: the factory switches, not
            // the user's default (which here has the in-tune whistle on).
            auto v3 = tree.createCopy();
            v3.setProperty ("stateVersion", 3, nullptr);
            juce::MemoryBlock old;
            AmbikaAudioProcessor::copyXmlToBinary (*v3.createXml(), old);
            AmbikaAudioProcessor b;
            b.setStateInformation (old.getData(), (int) old.getSize());
            juce::String expected ("M");
            for (int i = 0; i < kNumAdditions; ++i)
                expected << (factory.flags[(size_t) i] ? "1" : "0");
            check (saved != expected && flags (b) == expected,
                   "a project saved before the EXTRAS (version 3) loads with the factory switches");
        }
        // The old single switch ("additions") becomes the master.
        tree.setProperty ("additions", false, nullptr);
        {
            juce::MemoryBlock old;
            AmbikaAudioProcessor::copyXmlToBinary (*tree.createXml(), old);
            AmbikaAudioProcessor b;
            b.setStateInformation (old.getData(), (int) old.getSize());
            check (! b.extrasMasterOn() && flags (b).substring (1) == saved.substring (1),
                   "the old additions switch off loads as the EXTRAS master off");
        }
        tree.setProperty ("additions", true, nullptr);
        {
            juce::MemoryBlock old;
            AmbikaAudioProcessor::copyXmlToBinary (*tree.createXml(), old);
            AmbikaAudioProcessor b;
            b.setExtrasMaster (false);
            b.setStateInformation (old.getData(), (int) old.getSize());
            check (b.extrasMasterOn(), "the old additions switch on loads as the EXTRAS master on");
        }
        // Back to the factory default for the rest of the test.
        AmbikaAudioProcessor reset;
        reset.setExtrasMaster (factory.master);
        for (int i = 0; i < kNumAdditions; ++i)
            reset.setExtra (additionAt (i), factory.flags[(size_t) i]);
        reset.saveExtrasAsDefault();
    }

    // The EXTRAS in multi files.
    {
        const auto multiFlags = [&processor]
        {
            juce::String s (processor.extrasMasterOn() ? "M" : "m");
            for (int i = 0; i < kNumAdditions; ++i)
                s << (processor.extraSwitch (additionAt (i)) ? "1" : "0");
            return s << (processor.allVoicesOnPart1() ? "A" : "a");
        };
        processor.setAllExtras (true);
        processor.setExtra (AdditionId::Unison, false);
        processor.setExtra (AdditionId::OutputGain, false);
        const auto saved = multiFlags();
        check (presets.saveMulti ("Extras Setup", {}, {}, {}, true).wasOk(), "save a multi with EXTRAS off");
        const auto file = dir.getChildFile ("Multis").getChildFile ("Extras Setup.eurekamulti");
        processor.setAllExtras (true);
        check (presets.loadMulti (file).wasOk() && multiFlags() == saved, "a multi restores its EXTRAS");

        // A multi saved before the EXTRAS takes the per-user default.
        auto root = juce::JSON::parse (file);
        int removed = 0;
        if (auto* multi = root["multi"].getDynamicObject())
            for (const auto& id : extrasHostIds())
                if (id != kAllVoicesOnPart1Id && multi->hasProperty (id))
                {
                    multi->removeProperty (id);
                    ++removed;
                }
        const auto old = dir.getChildFile ("Multis").getChildFile ("Old Extras.eurekamulti");
        old.replaceWithText (juce::JSON::toString (root));
        const auto defaults = presets.userExtrasDefaults();
        check (presets.loadMulti (old).wasOk() && removed == 1 + kNumAdditions
                   && processor.extrasMasterOn() == defaults.master
                   && processor.extraSwitch (AdditionId::Unison) == defaults.flags[(size_t) AdditionId::Unison],
               "a multi saved before the EXTRAS takes the per-user default");
        old.deleteFile();
        file.deleteFile();
        processor.setAllExtras (true);
        processor.setExtra (AdditionId::TunedWhistle, false);
    }

    // Changing the voice modes or unison EXTRA releases the
    // notes (the allocation they were played with no longer holds).
    {
        const auto tail = [] (bool toggle, AdditionId id)
        {
            AmbikaAudioProcessor p;
            p.prepareToPlay (48000.0, 256);
            juce::AudioBuffer<float> buffer (2, 256);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            float last = 0.0f;
            for (int block = 0; block < 600; ++block)
            {
                if (block == 40 && toggle)
                    p.setExtra (id, false);
                buffer.clear();
                p.processBlock (buffer, midi);
                midi.clear();
                last = buffer.getMagnitude (0, 256);
            }
            return last;
        };
        const float held = tail (false, AdditionId::Unison);
        check (held > 0.01f, "a held note still sounds after three seconds");
        for (const auto id : { AdditionId::VoiceModes, AdditionId::Unison })
            check (tail (true, id) < held * 0.01f,
                   "turning " + juce::String (additionInfo (id).label).toLowerCase() + " off releases the notes");
        check (tail (true, AdditionId::Pan) > 0.01f, "turning pan off keeps the notes");
        check (tail (true, AdditionId::VoiceRouting) > 0.01f, "turning voice routing off keeps the notes (it only sets the INIT ALL layout)");
    }

    // The 4P card is hidden (page_model::k4PHidden): no card choice offers it,
    // but a project that uses it still loads and plays through it.
    {
        namespace pm = ambika_plugin::page_model;
        check (! pm::cardOffered (pm::k4PCard) && pm::kOfferedCards == 2 && pm::offeredCard (1) == pm::kSmr4Card
                   && pm::stepStoredCard (0, 1, kNumVoiceCards) == pm::kSmr4Card && pm::stepStoredCard (2, -1, kNumVoiceCards) == 0
                   && ! pm::extraOffered (AdditionId::FourPoleModes),
               "no card choice offers the hidden 4P card, nor its 4P MODES extra");
        AmbikaAudioProcessor a;
        for (int v = 0; v < kNumVoices; ++v)
            set (a, voiceCardId (v), (float) pm::k4PCard);
        juce::MemoryBlock project;
        a.getStateInformation (project);
        AmbikaAudioProcessor b;
        b.setStateInformation (project.getData(), (int) project.getSize());
        bool all4P = true;
        for (int v = 0; v < kNumVoices; ++v)
            all4P = all4P && get (b, voiceCardId (v)) == (float) pm::k4PCard;
        b.prepareToPlay (48000.0, 256);
        juce::AudioBuffer<float> buffer (2, 256);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        float peak = 0.0f;
        for (int block = 0; block < 40; ++block)
        {
            buffer.clear();
            b.processBlock (buffer, midi);
            midi.clear();
            peak = juce::jmax (peak, buffer.getMagnitude (0, 256));
        }
        check (all4P && peak > 0.01f, "a project with every voice on the hidden 4P card still loads and plays");
    }

    // The internal rate of the filter cards: 2x, or 4x as the quality
    // setting. Per user, applied at once, kept by new instances.
    {
        AmbikaAudioProcessor first;
        check (first.oversampling() == 2, "a new instance runs the filter cards at 2x");
        first.prepareToPlay (48000.0, 256);
        const int latency = first.getLatencySamples();
        first.setOversampling (4);
        check (first.oversampling() == 4 && std::abs (first.getLatencySamples() - latency) <= 1,
               "the 4x setting applies while prepared and keeps the latency");
        juce::AudioBuffer<float> buffer (2, 256);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        float peak = 0.0f;
        for (int block = 0; block < 40; ++block)
        {
            buffer.clear();
            first.processBlock (buffer, midi);
            midi.clear();
            peak = juce::jmax (peak, buffer.getMagnitude (0, 256));
        }
        check (std::isfinite (peak) && peak > 0.01f, "a note sounds at 4x");
        {
            AmbikaAudioProcessor second;
            check (second.oversampling() == 4, "a new instance takes the per-user oversampling setting");
            second.setOversampling (2);
        }
        AmbikaAudioProcessor third;
        check (third.oversampling() == 2, "and 2x again once it is set back");
        first.setOversampling (2);

        // Saved with the project (S4): a project made at 4x loads at 4x on a
        // machine whose default is 2x, without changing that default.
        first.setOversampling (4);
        juce::MemoryBlock project4x;
        first.getStateInformation (project4x);
        first.setOversampling (2);
        {
            AmbikaAudioProcessor loaded;
            loaded.setStateInformation (project4x.getData(), (int) project4x.getSize());
            check (loaded.oversampling() == 4, "a project restores its own oversampling setting");
            AmbikaAudioProcessor next;
            check (next.oversampling() == 2, "loading a project does not change the per-user default");
            // A project from before the setting was saved keeps the instance's value.
            auto xml = AmbikaAudioProcessor::getXmlFromBinary (project4x.getData(), (int) project4x.getSize());
            xml->removeAttribute ("oversampling");
            juce::MemoryBlock old;
            AmbikaAudioProcessor::copyXmlToBinary (*xml, old);
            next.setStateInformation (old.getData(), (int) old.getSize());
            check (next.oversampling() == 2, "an older project without the setting keeps the current one");
            loaded.setStateInformation (old.getData(), (int) old.getSize());
            check (loaded.oversampling() == 4, "(and on an instance at 4x it stays 4x)");
        }
    }

    // Bug 7: the waveform and sequence-length ranges grew, so their host
    // parameters have new IDs (old automation lanes are not replayed on other
    // values); a project saved with the old IDs keeps its values.
    {
        AmbikaAudioProcessor fresh;
        const char* const renamed[][2] = { { "osc1_shape", "osc1_waveform" }, { "osc2_shape", "osc2_waveform" },
                                            { "seq1_length", "seq1_steps" }, { "seq2_length", "seq2_steps" },
                                            { "pattern_length", "pattern_steps" } };
        bool idsOk = true;
        for (const auto& r : renamed)
            for (const juce::String prefix : { "", "p2_", "p6_" })
                idsOk = idsOk && fresh.parameters().getParameter (prefix + r[0]) == nullptr
                        && fresh.parameters().getParameter (prefix + r[1]) != nullptr;
        check (idsOk, "waveform and length host parameters use the new IDs on every part");
        check (engineParameterId ("p2_osc1_waveform") == "osc1_shape" && engineParameterId ("pattern_steps") == "pattern_length"
                   && engineParameterId ("p6_filter_cutoff") == "filter_cutoff" && partParameterId (3, "seq1_length") == "p4_seq1_steps",
               "host and engine IDs map both ways");

        // An old project: write the values under the old IDs.
        set (fresh, "osc1_waveform", 43.0f);
        set (fresh, "p2_osc2_waveform", 38.0f);
        set (fresh, "p3_seq2_steps", 9.0f);
        set (fresh, "pattern_steps", 5.0f);
        juce::MemoryBlock project;
        fresh.getStateInformation (project);
        auto tree = juce::ValueTree::fromXml (*AmbikaAudioProcessor::getXmlFromBinary (project.getData(), (int) project.getSize()));
        for (auto child : tree)
            for (const auto& r : renamed)
                for (const juce::String prefix : { "", "p2_", "p3_", "p4_", "p5_", "p6_" })
                    if (child.getProperty ("id").toString() == prefix + r[1])
                        child.setProperty ("id", prefix + r[0], nullptr);
        juce::MemoryBlock old;
        AmbikaAudioProcessor::copyXmlToBinary (*tree.createXml(), old);
        AmbikaAudioProcessor loaded;
        loaded.setStateInformation (old.getData(), (int) old.getSize());
        check (loaded.parameters().getParameter ("osc1_waveform") != nullptr
                   && get (loaded, "osc1_waveform") == 43.0f && get (loaded, "p2_osc2_waveform") == 38.0f
                   && get (loaded, "p3_seq2_steps") == 9.0f && get (loaded, "pattern_steps") == 5.0f,
               "a project with the old IDs loads its waveforms and lengths");
        AmbikaAudioProcessor again;
        again.setStateInformation (project.getData(), (int) project.getSize());
        check (again.parameters().getParameter ("osc1_waveform") != nullptr && get (again, "osc1_waveform") == 43.0f,
               "a project with the new IDs loads unchanged");
    }

    // A new instance plays as the hardware: voicing per part (item 9).
    {
        AmbikaAudioProcessor fresh;
        check (get (fresh, kVoiceModeId) == 0.0f, "a new instance defaults to the per-part voice mode");
    }

    // The output gain is an EXTRA: 0 dB while OUTPUT GAIN or the master is off (item 12).
    {
        AmbikaAudioProcessor gain;
        set (gain, kOutputGainId, -12.0f);
        gain.setAllExtras (true);
        check (std::abs (gain.outputGainDb() + 12.0f) < 0.01f, "OUTPUT GAIN on: the output gain applies");
        gain.setExtra (AdditionId::OutputGain, false);
        check (gain.outputGainDb() == 0.0f, "OUTPUT GAIN off: the output gain is 0 dB");
        gain.setExtra (AdditionId::OutputGain, true);
        gain.setExtrasMaster (false);
        check (gain.outputGainDb() == 0.0f && get (gain, kOutputGainId) == -12.0f, "EXTRAS off: 0 dB, and the stored gain is kept");
        gain.setAllExtras (true);
    }

    // ---- The preset folder: default, migration, the stored choice ----------
    {
        check (PresetManager::defaultDirectory() == docs.getChildFile ("Shambika").getChildFile ("Presets"),
               "the default preset folder is Documents/Shambika/Presets");
        AmbikaAudioProcessor scanned;  // what a host scan does
        check (scanned.presetFolderIsDefault() && scanned.presetFolder() == PresetManager::defaultDirectory(),
               "a new instance uses the default preset folder");
        check (! docs.getChildFile ("Shambika").exists(), "constructing the plug-in creates no folder");

        // Documents/eureka from before Shambika, with a preset, a multi and a skin.
        const auto legacy = docs.getChildFile ("eureka");
        const auto oldPreset = legacy.getChildFile ("presets").getChildFile ("TESTSHIT.eurekapreset");
        oldPreset.getParentDirectory().createDirectory();
        check (presets.save (0, "TESTSHIT", {}, {}, {}, true).wasOk()
                   && dir.getChildFile ("TESTSHIT.eurekapreset").copyFileTo (oldPreset),
               "an old preset in Documents/eureka/presets");
        legacy.getChildFile ("presets").getChildFile ("Multis").getChildFile ("Old.eurekamulti").create();
        legacy.getChildFile ("skin").getChildFile ("panel.png").create();

        const auto found = scanned.presets().scan();
        const bool listed = std::any_of (found.begin(), found.end(), [] (const PresetInfo& i) { return i.name == "TESTSHIT"; });
        const auto shambika = docs.getChildFile ("Shambika");
        check (listed, "first use: the old preset is listed");
        check (shambika.getChildFile ("Presets").getChildFile ("TESTSHIT.eurekapreset").existsAsFile()
                   && shambika.getChildFile ("Presets").getChildFile ("Multis").getChildFile ("Old.eurekamulti").existsAsFile()
                   && shambika.getChildFile ("Skin").getChildFile ("panel.png").existsAsFile(),
               "first use: Documents/eureka copied to Documents/Shambika (presets -> Presets, skin -> Skin)");
        check (oldPreset.existsAsFile() && legacy.getChildFile ("skin").getChildFile ("panel.png").existsAsFile(),
               "the old folder is kept");

        // Once Documents/Shambika exists, nothing is copied again.
        legacy.getChildFile ("presets").getChildFile ("Later.eurekapreset").create();
        scanned.presets().scan();
        check (! shambika.getChildFile ("Presets").getChildFile ("Later.eurekapreset").exists()
                   && ! PresetManager::migrateLegacyFolder(),
               "no second copy once Documents/Shambika exists");

        // A chosen folder: no migration there, and stored per user.
        const auto chosen = docs.getChildFile ("Chosen presets");
        scanned.setPresetFolder (chosen);
        check (scanned.presetFolder() == chosen && ! scanned.presetFolderIsDefault(), "PRESET FOLDER > CHOOSE sets the folder");
        {
            auto stored = juce::PropertiesFile (settingsFile, juce::PropertiesFile::Options());
            check (stored.getValue ("presetFolder") == chosen.getFullPathName(), "the chosen folder is stored in the settings file");
        }
        {
            AmbikaAudioProcessor next;
            check (next.presetFolder() == chosen, "a new instance opens with the chosen folder");
            check (! chosen.exists(), "... and does not create it while loading");
        }
        scanned.presets().scan();
        check (chosen.isDirectory() && ! chosen.getChildFile ("TESTSHIT.eurekapreset").exists(),
               "a chosen folder is created on first use, with nothing copied into it");
        scanned.setPresetFolder ({});
        check (scanned.presetFolderIsDefault(), "PRESET FOLDER > DEFAULT goes back to Documents/Shambika/Presets");
        {
            auto stored = juce::PropertiesFile (settingsFile, juce::PropertiesFile::Options());
            check (! stored.containsKey ("presetFolder"), "DEFAULT removes the stored choice");
            AmbikaAudioProcessor next;
            check (next.presetFolderIsDefault(), "a new instance then uses the default again");
        }

        // A stored value that is not a full path falls back to the default.
        {
            auto stored = juce::PropertiesFile (settingsFile, juce::PropertiesFile::Options());
            stored.setValue ("presetFolder", "relative/folder");
            stored.saveIfNeeded();
        }
        {
            AmbikaAudioProcessor next;
            check (next.presetFolderIsDefault(), "a stored folder that is not a full path is ignored");
        }
        scanned.setPresetFolder ({});

        // The path as the options panels show it.
        const auto longFolder = docs.getChildFile ("a very long folder name").getChildFile ("Presets");
        const auto shortened = PresetManager::shortPath (longFolder, 20);
        check (shortened.length() <= 20 && shortened.startsWith ("...") && shortened.endsWith ("Presets"),
               "shortPath keeps the end of a long path: " + shortened);
        check (PresetManager::shortPath (docs, 1000) == docs.getFullPathName(), "shortPath leaves a short path whole");
    }

    // Search and sort of the preset lists (PresetSort.h), both themes.
    {
        using namespace preset_sort;
        const auto make = [&] (const juce::String& name, const juce::String& tags, const juce::String& author,
                               const juce::String& path, bool factory, bool multi)
        {
            PresetInfo i;
            i.name = name;
            i.tags.addTokens (tags, ",", "");
            i.tags.removeEmptyStrings();
            i.author = author;
            i.file = dir.getChildFile (path);
            i.factory = factory;
            i.multi = multi;
            i.objectType = multi ? StorageObjectType::Multi : StorageObjectType::Program;
            return i;
        };
        const std::vector<PresetInfo> all {
            make ("bass 2", "Bass", "ann", "bass 2.eurekapreset", false, false),
            make ("Bass 10", "Bass", "ann", "Bass 10.eurekapreset", false, false),
            make ("Choir", "", "bob", "Choir.eurekapreset", false, false),
            make ("Arp Song", "Song", "bob", "Arp Song.eurekamulti", false, true),
            make ("ZAP", "Ambika", "", "Imported/ZAP.eurekapreset", false, false),
            make ("Pad", "Factory", "", {}, true, false),
        };
        const auto names = [] (const std::vector<PresetInfo>& v)
        {
            juce::StringArray s;
            for (const auto& i : v)
                s.add (i.name);
            return s.joinIntoString ("|");
        };
        auto v = all;
        sortPresets (v, Order::NameAZ);
        check (names (v) == "Arp Song|bass 2|Bass 10|Choir|Pad|ZAP", "sort NAME A-Z (natural, case ignored): " + names (v));
        sortPresets (v, Order::NameZA);
        check (names (v) == "ZAP|Pad|Choir|Bass 10|bass 2|Arp Song", "sort NAME Z-A: " + names (v));
        sortPresets (v, Order::Tags);
        check (names (v) == "ZAP|bass 2|Bass 10|Pad|Arp Song|Choir", "sort TAGS (first tag, untagged last): " + names (v));
        sortPresets (v, Order::Type);
        check (names (v) == "bass 2|Bass 10|Choir|Pad|ZAP|Arp Song", "sort OBJECT TYPE (origin independent): " + names (v));

        check (typeOf (all[0]) == Type::Program && typeOf (all[3]) == Type::Multi && typeOf (all[4]) == Type::Program
                   && typeOf (all[5]) == Type::Program, "library object types independent of origin");
        auto patch = all[4]; patch.objectType = Type::Patch; patch.imported = true;
        auto seq = all[0]; seq.objectType = Type::Sequence;
        check (typeMatches (patch, 1) && ! typeMatches (patch, 2) && typeMatches (seq, 2)
               && typeMatches (all[5], 3) && typeMatches (all[3], 4) && typeMatches (patch, 0), "library four independent type filters");
        check (originMatches (patch, 3) && ! originMatches (patch, 1) && ! originMatches (patch, 2)
               && originMatches (all[5], 2) && ! originMatches (all[5], 3) && originMatches (all[0], 1), "library origin filters independent of type");
        check (destination (presets, Type::Patch, "Scope") == presets.scopedFileForName (ScopedPresetType::Patch, "Scope")
               && destination (presets, Type::Sequence, "Scope") == presets.scopedFileForName (ScopedPresetType::Sequence, "Scope")
               && destination (presets, Type::Program, "Scope") == presets.fileForName ("Scope")
               && destination (presets, Type::Multi, "Scope") == presets.multiFileForName ("Scope"), "library save dispatch destinations");
        check (orderFromInt (-1) == Order::NameAZ && orderFromInt (6) == Order::NameAZ
                   && orderFromInt (4) == Order::AuthorAZ && orderFromInt (5) == Order::AuthorZA && orderFromInt (3) == Order::Type,
               "orderFromInt clamps to NAME A-Z");
        // Column headings: PRESET toggles A-Z / Z-A (A-Z from any other order), TAGS and FILE pick theirs.
        check (headerClick (Order::NameAZ, Column::Name) == Order::NameZA
                   && headerClick (Order::NameZA, Column::Name) == Order::NameAZ
                   && headerClick (Order::Tags, Column::Name) == Order::NameAZ
                   && headerClick (Order::Type, Column::Name) == Order::NameAZ,
               "PRESET heading toggles NAME A-Z / Z-A");
        check (headerClick (Order::NameZA, Column::Tags) == Order::Tags && headerClick (Order::Tags, Column::Tags) == Order::Tags
                   && headerClick (Order::NameAZ, Column::File) == Order::Type,
               "TAGS and FILE headings pick their orders");
        check (columnOf (Order::NameAZ) == Column::Name && columnOf (Order::NameZA) == Column::Name
                   && columnOf (Order::Tags) == Column::Tags && columnOf (Order::Type) == Column::File,
               "each order lights its heading");

        check (presetMatches (all[2], {}) && presetMatches (all[2], "  "), "an empty search matches all");
        check (presetMatches (all[0], "BASS") && ! presetMatches (all[2], "bass"), "search matches names, case ignored");
        check (presetMatches (all[3], "song") && presetMatches (all[4], "ambika"), "search matches tags");
        check (presetMatches (all[2], "BOB") && ! presetMatches (all[0], "bob"), "search matches authors");
        check (presetMatches (all[1], "ann 10") && ! presetMatches (all[1], "ann 2"), "every word of a search must match");

        // The chosen order is a per-user setting.
        check (processor.presetSortOrder() == 0, "the sort starts at NAME A-Z");
        processor.setPresetSortOrder (2);
        {
            AmbikaAudioProcessor next;
            check (next.presetSortOrder() == 2, "a new instance reads the saved sort order");
            next.setPresetSortOrder (99);
            check (next.presetSortOrder() == 5, "setPresetSortOrder clamps to 0-5");
        }
        processor.setPresetSortOrder (0);
    }

    // A part preset carries the filter hardware of the voices on the part:
    // card (with the SMR4 jumper), 4-pole mode and flavour.
    {
        presets.setDirectory (dir);
        constexpr int part = 5;  // part 6
        auto filterOf = [&] (int v)
        {
            return std::array<float, 3> { get (processor, voiceCardId (v)), get (processor, voicePoleMixId (v)),
                                          get (processor, voiceFlavourId (v)) };
        };
        auto setFilter = [&] (int v, float card, float mode, float flavour)
        {
            set (processor, voiceCardId (v), card);
            set (processor, voicePoleMixId (v), mode);
            set (processor, voiceFlavourId (v), flavour);
        };
        auto same = [] (std::array<float, 3> a, std::array<float, 3> b) { return a == b; };
        for (int v = 0; v < kNumVoices; ++v)
        {
            set (processor, voicePartId (v), 1.0f);  // all on part 1
            setFilter (v, 0.0f, 0.0f, 0.0f);
        }

        // One voice: voice 2, an SMR4 with the 2-pole jumper, 4P mode 5, flavour 2.
        set (processor, voicePartId (1), (float) (part + 1));
        setFilter (1, 3.0f, 5.0f, 2.0f);
        check (presets.save (part, "Filter Solo", {}, {}, {}, true).wasOk(), "save a one-voice part");
        const auto solo = dir.getChildFile ("Filter Solo.eurekapreset");
        const auto soloJson = juce::JSON::parse (solo);
        const auto* soloList = soloJson.getProperty ("filter", {}).getArray();
        check (soloList != nullptr && soloList->size() == 1 && (int) soloList->getReference (0).getProperty ("voice", 0) == 2
                   && (int) soloList->getReference (0).getProperty ("card", 0) == 3,
               "the preset file holds a \"filter\" list with the part's voice");
        check (! presets.isModified (part), "after save the part is unmodified");
        set (processor, voiceCardId (1), 0.0f);
        check (presets.isModified (part), "changing the card of a voice on the part marks it modified");
        set (processor, voiceCardId (0), 1.0f);  // a voice on part 1
        setFilter (1, 0.0f, 0.0f, 0.0f);
        check (presets.load (part, solo).wasOk() && same (filterOf (1), { 3.0f, 5.0f, 2.0f }) && ! presets.isModified (part),
               "loading restores the card, jumper, 4P mode and flavour");
        check (same (filterOf (0), { 1.0f, 0.0f, 0.0f }) && same (filterOf (2), { 0.0f, 0.0f, 0.0f }),
               "voices on other parts keep their filters");

        // Several voices with mixed cards.
        set (processor, voicePartId (1), 1.0f);
        for (int v : { 2, 3, 4 })
            set (processor, voicePartId (v), (float) (part + 1));
        setFilter (2, 0.0f, 1.0f, 0.0f);
        setFilter (3, 1.0f, 2.0f, 1.0f);
        setFilter (4, 2.0f, 3.0f, 2.0f);
        check (presets.save (part, "Filter Mix", {}, {}, {}, true).wasOk(), "save a three-voice part");
        const auto mix = dir.getChildFile ("Filter Mix.eurekapreset");
        for (int v : { 2, 3, 4 })
            setFilter (v, 3.0f, 0.0f, 0.0f);
        check (presets.load (part, mix).wasOk() && same (filterOf (2), { 0.0f, 1.0f, 0.0f })
                   && same (filterOf (3), { 1.0f, 2.0f, 1.0f }) && same (filterOf (4), { 2.0f, 3.0f, 2.0f }),
               "each voice of the part gets its own card back, in voice order");

        // Moving a voice onto the part is not a change to the sound's settings.
        set (processor, voicePartId (5), (float) (part + 1));
        setFilter (5, 3.0f, 4.0f, 1.0f);
        check (! presets.isModified (part), "moving a voice onto the part does not mark it modified");
        // More voices than entries: wraps round.
        check (presets.load (part, mix).wasOk() && same (filterOf (5), { 0.0f, 1.0f, 0.0f }),
               "a fourth voice takes the first entry again");
        check (presets.load (part, solo).wasOk() && same (filterOf (2), { 3.0f, 5.0f, 2.0f })
                   && same (filterOf (5), { 3.0f, 5.0f, 2.0f }),
               "a one-voice preset sets every voice on the part");

        // A preset from before the filter was stored leaves the cards alone.
        auto oldJson = juce::JSON::parse (mix);
        oldJson.getDynamicObject()->removeProperty ("filter");
        const auto old = dir.getChildFile ("Filter Old.eurekapreset");
        old.replaceWithText (juce::JSON::toString (oldJson));
        for (int v : { 2, 3, 4, 5 })
            setFilter (v, 1.0f, 6.0f, 1.0f);
        check (presets.load (part, old).wasOk() && same (filterOf (2), { 1.0f, 6.0f, 1.0f })
                   && same (filterOf (5), { 1.0f, 6.0f, 1.0f }),
               "an old preset without \"filter\" leaves the cards as they are");
        check (presets.load (part, PresetManager::factoryPresets()[3].file).wasOk() && same (filterOf (3), { 1.0f, 6.0f, 1.0f }),
               "a factory program leaves the cards as they are");

        // A part with no voices writes no "filter".
        for (int v = 0; v < kNumVoices; ++v)
            set (processor, voicePartId (v), 1.0f);
        check (presets.save (part, "Filter None", {}, {}, {}, true).wasOk()
                   && ! juce::JSON::parse (dir.getChildFile ("Filter None.eurekapreset")).hasProperty ("filter"),
               "a part without voices saves no filter list");
        check (presets.load (part, dir.getChildFile ("Filter None.eurekapreset")).wasOk()
                   && same (filterOf (3), { 1.0f, 6.0f, 1.0f }),
               "... and loading it changes no card");

        // A multi keeps its own cards: the part presets it names do not override them.
        set (processor, voicePartId (2), (float) (part + 1));
        check (presets.load (part, mix).wasOk(), "(part 6 holds Filter Mix)");
        setFilter (2, 2.0f, 9.0f, 3.0f);
        check (presets.saveMulti ("Filter Multi", {}, {}, {}, true).wasOk(), "save a multi with a changed card");
        setFilter (2, 0.0f, 0.0f, 0.0f);
        check (presets.loadMulti (dir.getChildFile ("Multis").getChildFile ("Filter Multi.eurekamulti")).wasOk()
                   && same (filterOf (2), { 2.0f, 9.0f, 3.0f }) && ! presets.isModified (part),
               "loading a multi gives exactly its saved cards");
    }

    // Native partial storage: all registered fields, both scopes, part isolation.
    for (const auto type : { ScopedPresetType::Patch, ScopedPresetType::Sequence })
    {
        using namespace ambika::plugin;
        const bool patch = type == ScopedPresetType::Patch;
        const auto owns = [patch] (const ParameterInfo& p)
        {
            if (patch) return p.target == TARGET_PATCH;
            return p.target == TARGET_PART
                && (p.address == PART_POLYPHONY_MODE
                    || (p.address >= PART_ARP_DIRECTION && p.address < PART_FIELD_LAST));
        };
        const auto name = patch ? "Scoped Patch" : "Scoped Sequence";
        const auto identity = presets.presetFile (0);
        for (int i = 0; i < NumParameters(); ++i)
        {
            const auto& p = GetParameter (i);
            set (processor, partParameterId (0, p), (float) (p.choices ? 0 : p.min_value));
        }
        check (presets.saveScoped (0, type, name, {}, {}, false).wasOk(), "save scoped object");
        const auto scoped = presets.scopedFileForName (type, name);
        check (presets.saveScoped (0, type, name, {}, {}, false).failed(), "scoped overwrite refused");
        auto json = juce::JSON::parse (scoped);
        const auto params = json.getProperty ("parameters", {});
        bool keysOk = true;
        std::vector<float> other;
        for (int i = 0; i < NumParameters(); ++i)
        {
            const auto& p = GetParameter (i);
            keysOk = keysOk && (params.hasProperty (p.id) == owns (p));
            set (processor, partParameterId (0, p), (float) (p.choices ? p.max_value - p.min_value : p.max_value));
            other.push_back (get (processor, partParameterId (1, p)));
        }
        check (keysOk, "scoped serialization has exactly the intended fields");
        check (presets.load (0, scoped).wasOk(), "load scoped object");
        bool roundTrip = true, isolated = true;
        for (int i = 0; i < NumParameters(); ++i)
        {
            const auto& p = GetParameter (i);
            const float expected = (float) (owns (p) ? (p.choices ? 0 : p.min_value)
                                                    : (p.choices ? p.max_value - p.min_value : p.max_value));
            roundTrip = roundTrip && get (processor, partParameterId (0, p)) == expected;
            isolated = isolated && get (processor, partParameterId (1, p)) == other[(size_t) i];
        }
        check (roundTrip && isolated, "scoped round trip and other-part isolation");
        check (presets.presetFile (0) == identity, "partial save/load preserves program association");
        json.getDynamicObject()->setProperty ("parameters", juce::var (new juce::DynamicObject()));
        const auto bad = scoped.getSiblingFile ("Malformed" + scoped.getFileExtension());
        bad.replaceWithText (juce::JSON::toString (json));
        std::vector<float> beforeBad;
        for (int i = 0; i < NumParameters(); ++i)
            beforeBad.push_back (get (processor, partParameterId (0, GetParameter (i))));
        const bool refused = presets.load (0, bad).failed();
        bool unchanged = true;
        for (int i = 0; i < NumParameters(); ++i)
            unchanged = unchanged && get (processor, partParameterId (0, GetParameter (i))) == beforeBad[(size_t) i];
        check (refused && unchanged, "malformed scoped preset rejected without mutation");
    }

    // Stage 3B: independent identities and exact-path SAVE, not SAVE AS.
    {
        const auto patch = ScopedPresetType::Patch;
        const auto seq = ScopedPresetType::Sequence;
        const auto nested = dir.getChildFile ("Nested Storage");
        nested.createDirectory();
        presets.initialiseAll();
        set (processor, "filter_cutoff", 41.0f);
        set (processor, "seq1_step1", 21.0f);
        check (presets.saveScoped (0, patch, "Identity Patch", {}, "author", false).wasOk()
                   && presets.saveScoped (0, seq, "Identity Sequence", {}, {}, false).wasOk(), "3B save both scoped identities");
        auto pf = presets.scopedFileForName (patch, "Identity Patch");
        auto sf = presets.scopedFileForName (seq, "Identity Sequence");
        const auto pn = nested.getChildFile (pf.getFileName());
        const auto sn = nested.getChildFile (sf.getFileName());
        check (pf.moveFileTo (pn) && sf.moveFileTo (sn), "3B relocate scoped files");
        check (presets.load (0, pn).wasOk() && presets.load (0, sn).wasOk()
                   && presets.scopedInfo (0, patch).file == pn && presets.scopedInfo (0, seq).file == sn
                   && ! presets.isScopedModified (0, patch) && ! presets.isScopedModified (0, seq), "3B independent clean identities");
        set (processor, "filter_cutoff", 42.0f);
        check (presets.isScopedModified (0, patch) && ! presets.isScopedModified (0, seq), "3B patch edit does not dirty sequence");
        set (processor, "seq1_step1", 22.0f);
        juce::MemoryBlock project;
        processor.getStateInformation (project);
        presets.initialiseAll();
        processor.setStateInformation (project.getData(), (int) project.getSize());
        check (presets.scopedInfo (0, patch).file == pn && presets.scopedInfo (0, seq).file == sn
                   && presets.isScopedModified (0, patch) && presets.isScopedModified (0, seq), "3B dirty scoped identities survive project restore");
        check (presets.overwriteScoped (0, patch).wasOk() && ! presets.isScopedModified (0, patch)
                   && presets.isScopedModified (0, seq) && ! pf.existsAsFile(), "3B patch SAVE updates nested file only");
        check (presets.overwriteScoped (0, seq).wasOk() && ! presets.isScopedModified (0, seq) && ! sf.existsAsFile(), "3B sequence SAVE updates nested file only");
        juce::File renamedPatch;
        check (presets.rename (pn, "Identity Patch Renamed", &renamedPatch).wasOk()
                   && presets.scopedInfo (0, patch).file == renamedPatch, "3B rename updates scoped identity");
        check (presets.remove (renamedPatch).wasOk() && presets.scopedInfo (0, patch).file == juce::File()
                   && presets.overwriteScoped (0, patch).failed(), "3B delete detaches scoped identity");
        check (presets.save (0, "Identity Program", {}, {}, {}, false).wasOk(), "3B save program");
        const auto pp = presets.fileForName ("Identity Program");
        const auto np = nested.getChildFile (pp.getFileName());
        check (pp.moveFileTo (np) && presets.load (0, np).wasOk()
                   && presets.scopedInfo (0, seq).name.isEmpty(), "3B program load clears partial associations");
        set (processor, "filter_cutoff", 43.0f);
        check (presets.overwriteProgram (0).wasOk() && ! pp.existsAsFile() && presets.presetFile (0) == np
                   && ! presets.isModified (0), "3B program SAVE uses associated nested file");
        check (presets.load (5, importedPatch).wasOk() && presets.scopedInfo (5, patch).file == importedPatch,
               "3B imported patch has independent library identity");
        const auto raw = importedPatch.loadFileAsString();
        check (presets.overwriteScoped (5, patch).failed() && importedPatch.loadFileAsString() == raw,
               "3B imported original protected from SAVE");
        using namespace preset_sort;
        PresetInfo importedInfo;
        check (PresetManager::readInfo (importedPatch, importedInfo) && importedInfo.imported
               && fromAmbika (importedInfo) && typeMatches (importedInfo, 1), "library real imported PATCH classification");
        check (isCurrent (presets, 5, importedInfo) && ! writableCurrent (presets, 5, Type::Patch)
               && overwriteCurrent (presets, 5, Type::Patch).failed(), "library imported current identity is protected");
        check (saveAs (presets, 5, Type::Patch, "Library Dispatch Patch", {}, {}, {}, false).wasOk()
               && writableCurrent (presets, 5, Type::Patch)
               && overwriteCurrent (presets, 5, Type::Patch).wasOk(), "library native PATCH save and overwrite dispatch");
        check (saveAs (presets, 5, Type::Patch, "Library Dispatch Patch", {}, {}, {}, false).failed(), "library SAVE AS refuses unconfirmed replacement");
        check (presets.saveMulti ("Identity Multi", {}, {}, {}, false).wasOk(), "3B save multi");
        const auto mp = presets.multiFileForName ("Identity Multi");
        const auto nm = nested.getChildFile (mp.getFileName());
        check (mp.moveFileTo (nm) && presets.loadMulti (nm).wasOk()
                   && presets.scopedInfo (5, patch).name.isEmpty(), "3B multi load clears partial associations");
        set (processor, "multi_bpm", 137.0f);
        check (presets.overwriteMulti().wasOk() && ! mp.existsAsFile() && presets.multiFile() == nm
                   && ! presets.isMultiModified(), "3B multi SAVE uses associated nested file");
        PresetInfo multiInfo;
        check (PresetManager::readInfo (nm, multiInfo) && isCurrent (presets, 0, multiInfo)
               && writableCurrent (presets, 0, Type::Multi) && overwriteCurrent (presets, 0, Type::Multi).wasOk(), "library MULTI current identity and exact-path overwrite");
        for (const auto type : { Type::Sequence, Type::Program, Type::Multi })
        {
            const auto name = juce::String ("Library Dispatch ") + fullTypeLabel (type);
            check (saveAs (presets, 0, type, name, {}, "dispatch author", {}, false).wasOk()
                   && writableCurrent (presets, 0, type) && overwriteCurrent (presets, 0, type).wasOk(), "library native save dispatch: " + name);
        }
    }

    PresetManager::documentsFolder() = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    docs.deleteRecursively();
    dir.deleteRecursively();
    settingsFile.deleteFile();
    std::printf ("%s (%d failure%s)\n", failures ? "FAILED" : "OK", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
