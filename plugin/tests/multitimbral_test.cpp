// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Six-part multitimbral use, as a user sets it up on the panel:
//   MULTI: voice N on part N, part N on MIDI channel N (1..6);
//   a part key selects the part; LIBRARY loads a PROGRAM onto it.
// Checks that a load changes only the selected part (its values, its name
// and its sound) and that each MIDI channel plays only its own part.

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <cstdio>

#include "PluginProcessor.h"
#include "HardwarePanelView.h"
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
        if (parameter == nullptr) { check (false, "parameter " + id + " exists"); return; }
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    }

    // The sound of one MIDI channel: a fresh instance from the saved state
    // plays one note on that channel. Fresh instances keep it deterministic.
    juce::AudioBuffer<float> render (const juce::MemoryBlock& stateBlob, int channel)
    {
        AmbikaAudioProcessor p;
        p.setStateInformation (stateBlob.getData(), (int) stateBlob.getSize());
        p.prepareToPlay (48000.0, 256);
        constexpr int blocks = 60;
        juce::AudioBuffer<float> out (2, 256 * blocks);
        juce::AudioBuffer<float> block (2, 256);
        juce::MidiBuffer midi;
        for (int b = 0; b < blocks; ++b)
        {
            midi.clear();
            if (b == 4) midi.addEvent (juce::MidiMessage::noteOn (channel, 60, (juce::uint8) 100), 0);
            block.clear();
            p.processBlock (block, midi);
            for (int c = 0; c < 2; ++c)
                out.copyFrom (c, b * 256, block, c, 0, 256);
        }
        return out;
    }

    bool same (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < a.getNumSamples(); ++i)
                if (a.getSample (c, i) != b.getSample (c, i))
                    return false;
        return true;
    }

    // Every host parameter of one part.
    std::vector<float> partValues (AmbikaAudioProcessor& p, int part)
    {
        std::vector<float> v;
        for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
            if (auto* parameter = p.parameters().getParameter (partParameterId (part, ambika::plugin::GetParameter (i))))
                v.push_back (parameter->getValue());
        return v;
    }

    juce::MemoryBlock save (AmbikaAudioProcessor& p)
    {
        juce::MemoryBlock m;
        p.getStateInformation (m);
        return m;
    }

    using Sounds = std::array<juce::AudioBuffer<float>, kNumParts>;
    Sounds renderAll (const juce::MemoryBlock& blob)
    {
        Sounds s;
        for (int c = 0; c < kNumParts; ++c)
            s[(size_t) c] = render (blob, c + 1);
        return s;
    }
}

int main (int argc, char** argv)
{
    // Optional: a folder for pictures of the MULTI and LIBRARY pages.
    const juce::File shots = argc > 1 ? juce::File (juce::String (argv[1])) : juce::File();
    juce::ScopedJuceInitialiser_GUI juceInit;
    const auto settingsFile = juce::File::createTempFile ("shambika-multitimbral.settings");
    AmbikaAudioProcessor::userSettingsFile() = settingsFile;
    const auto docs = juce::File::createTempFile ("shambika-multitimbral-docs");
    docs.createDirectory();
    PresetManager::documentsFolder() = docs;

    AmbikaAudioProcessor processor;
    auto& presets = processor.presets();
    const auto dir = docs.getChildFile ("presets");
    dir.createDirectory();
    presets.setDirectory (dir);

    // Fresh instance: the hardware's start-up layout.
    for (int part = 0; part < kNumParts; ++part)
        check ((int) processor.parameters().getParameter (partChannelId (part))->convertFrom0to1 (
                   processor.parameters().getParameter (partChannelId (part))->getValue()) == part + 1,
               "a new instance has part " + juce::String (part + 1) + " on MIDI channel " + juce::String (part + 1));

    // MULTI page: voice N on part N (choice 0 is "off"), part N on channel N.
    for (int voice = 0; voice < kNumVoices; ++voice)
        set (processor, voicePartId (voice), (float) (voice + 1));
    for (int part = 0; part < kNumParts; ++part)
        set (processor, partChannelId (part), (float) (part + 1));

    // A distinct program on every part, loaded through the panel: part key,
    // LIBRARY, a row, LOAD (Return).
    HardwarePanelView view (processor);
    view.setSizeQuarters (4, false);
    view.showPage (page_model::kPresets, 0);
    view.renderImage();

    auto loadViaPanel = [&] (int part, int rowsDown)
    {
        view.keyPressed (juce::KeyPress ('1' + part, juce::ModifierKeys(), (juce::juce_wchar) ('1' + part)));
        view.renderImage();
        check (processor.editedPart() == part, "the part key selects part " + juce::String (part + 1));
        view.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));  // no row selected
        for (int i = 0; i <= rowsDown; ++i)
            view.keyPressed (juce::KeyPress (juce::KeyPress::downKey));
        view.renderImage();
        view.keyPressed (juce::KeyPress (juce::KeyPress::returnKey));
        view.renderImage();
    };

    for (int part = 0; part < kNumParts; ++part)
        loadViaPanel (part, 3 + 7 * part);

    juce::StringArray names;
    for (int part = 0; part < kNumParts; ++part)
    {
        names.add (presets.presetName (part));
        std::printf ("part %d: %s\n", part + 1, presets.presetName (part).toRawUTF8());
    }
    {
        bool allDifferent = true;
        for (int a = 0; a < kNumParts; ++a)
            for (int b = a + 1; b < kNumParts; ++b)
                if (names[a] == names[b] || names[a] == "Init") allDifferent = false;
        check (allDifferent, "six LIBRARY loads give six different programs, one per part");
    }

    const auto before = save (processor);
    {
        const auto again = renderAll (before);
        const auto twice = renderAll (before);
        bool deterministic = true;
        for (int c = 0; c < kNumParts; ++c)
            deterministic = deterministic && same (again[(size_t) c], twice[(size_t) c]);
        check (deterministic, "rendering is repeatable (the comparisons below are exact)");
        for (int c = 0; c < kNumParts; ++c)
            check (again[(size_t) c].getMagnitude (0, again[(size_t) c].getNumSamples()) > 0.001f,
                   "a note on channel " + juce::String (c + 1) + " sounds");
        for (int a = 0; a < kNumParts; ++a)
            for (int b = a + 1; b < kNumParts; ++b)
                if (same (again[(size_t) a], again[(size_t) b]))
                    check (false, "channels " + juce::String (a + 1) + " and " + juce::String (b + 1) + " sound different");
    }
    const auto soundsBefore = renderAll (before);

    // Load another program onto part 3 only.
    std::array<std::vector<float>, kNumParts> valuesBefore;
    for (int part = 0; part < kNumParts; ++part)
        valuesBefore[(size_t) part] = partValues (processor, part);
    loadViaPanel (2, 60);
    const auto after = save (processor);
    const auto soundsAfter = renderAll (after);
    for (int part = 0; part < kNumParts; ++part)
    {
        const bool changed = partValues (processor, part) != valuesBefore[(size_t) part];
        const bool nameChanged = presets.presetName (part) != names[part];
        const bool soundChanged = ! same (soundsBefore[(size_t) part], soundsAfter[(size_t) part]);
        if (part == 2)
            check (changed && nameChanged && soundChanged, "loading on part 3 changes part 3 (values, name, channel 3 sound)");
        else
            check (! changed && ! nameChanged && ! soundChanged,
                   "loading on part 3 leaves part " + juce::String (part + 1) + " untouched (values, name, channel "
                       + juce::String (part + 1) + " sound)");
    }
    for (int voice = 0; voice < kNumVoices; ++voice)
        check ((int) processor.parameters().getParameter (voicePartId (voice))->convertFrom0to1 (
                   processor.parameters().getParameter (voicePartId (voice))->getValue()) == voice + 1,
               "the load keeps voice " + juce::String (voice + 1) + " on part " + juce::String (voice + 1));

    if (shots != juce::File())
    {
        shots.createDirectory();
        const auto shoot = [&] (int page, const juce::String& name)
        {
            view.showPage (page, 0);
            juce::FileOutputStream out (shots.getChildFile (name));
            out.setPosition (0); out.truncate();
            juce::PNGImageFormat().writeImageToStream (view.renderImage(), out);
        };
        shoot (page_model::kMulti, "multi.png");
        shoot (page_model::kPresets, "library.png");
    }

    std::printf ("%s (%d failure%s)\n", failures == 0 ? "ALL PASS" : "FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
