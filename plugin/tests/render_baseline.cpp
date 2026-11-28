// Development tool (not a ctest test): renders every factory program through
// the real processor with one fixed MIDI phrase and writes the audio, so later
// changes can be checked for unintended sound changes.
//
//   ambika_render_baseline <out-dir>             write <name>.f32 + manifest.txt
//   ambika_render_baseline <out-dir> <ref-dir>   also compare with a reference;
//                                                exit code 1 if any differ
//
// Each program gets a fresh processor (same start state every time), 48 kHz,
// 512-sample blocks, 2.5 s: a C-E-G chord at 0.0-0.8 s, then C5 at 1.0-1.6 s.

#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>
#include <cstdio>

#include "PluginProcessor.h"

using namespace ambika_plugin;

namespace
{
    constexpr double kRate = 48000.0;
    constexpr int kBlock = 512;
    constexpr int kTotal = (int) (kRate * 2.5);

    struct Event { int sample; bool on; int note; };
    const Event kPhrase[] = {
        { 0, true, 60 }, { 0, true, 64 }, { 0, true, 67 },
        { (int) (kRate * 0.8), false, 60 }, { (int) (kRate * 0.8), false, 64 }, { (int) (kRate * 0.8), false, 67 },
        { (int) (kRate * 1.0), true, 72 }, { (int) (kRate * 1.6), false, 72 },
    };

    std::vector<float> render (const juce::File& program)
    {
        AmbikaAudioProcessor processor;
        processor.presets().setDirectory (juce::File::getSpecialLocation (juce::File::tempDirectory)
                                              .getChildFile ("eureka-render-baseline"));
        processor.setRateAndBufferSizeDetails (kRate, kBlock);
        processor.prepareToPlay (kRate, kBlock);
        // The baselines were taken with every voice on part 1 and all
        // channels; keep that, whatever the default layout is.
        processor.presets().applyLayout (true);
        const auto result = processor.presets().load (0, program);
        if (result.failed())
            std::printf ("load failed %s: %s\n", program.getFileName().toRawUTF8(), result.getErrorMessage().toRawUTF8());

        std::vector<float> out;
        out.reserve ((size_t) kTotal * 2);
        juce::AudioBuffer<float> buffer (2, kBlock);
        for (int start = 0; start < kTotal; start += kBlock)
        {
            const int n = juce::jmin (kBlock, kTotal - start);
            buffer.setSize (2, n, false, false, true);
            buffer.clear();
            juce::MidiBuffer midi;
            for (const auto& e : kPhrase)
                if (e.sample >= start && e.sample < start + n)
                    midi.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.note, (juce::uint8) 100)
                                        : juce::MidiMessage::noteOff (1, e.note),
                                   e.sample - start);
            processor.processBlock (buffer, midi);
            for (int i = 0; i < n; ++i)
            {
                out.push_back (buffer.getSample (0, i));
                out.push_back (buffer.getSample (1, i));
            }
        }
        return out;
    }

    juce::String fnv (const std::vector<float>& data)
    {
        uint64_t h = 1469598103934665603ull;
        const auto* p = reinterpret_cast<const uint8_t*> (data.data());
        for (size_t i = 0; i < data.size() * sizeof (float); ++i)
            h = (h ^ p[i]) * 1099511628211ull;
        return juce::String::toHexString ((juce::int64) h).paddedLeft ('0', 16);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    if (argc < 2)
    {
        std::printf ("usage: ambika_render_baseline <out-dir> [<ref-dir>]\n");
        return 2;
    }
    const juce::File outDir (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    outDir.createDirectory();
    const juce::File refDir = argc > 2 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]) : juce::File();

    juce::String manifest;
    int differing = 0, compared = 0;
    for (const auto& info : PresetManager::factoryPresets())
    {
        const auto audio = render (info.file);
        const auto base = info.file.getFileNameWithoutExtension();
        outDir.getChildFile (base + ".f32").replaceWithData (audio.data(), audio.size() * sizeof (float));
        float peak = 0.0f;
        for (float s : audio)
            peak = juce::jmax (peak, std::abs (s));
        manifest << base << " " << fnv (audio) << " peak " << juce::String (peak, 6) << "\n";

        if (refDir != juce::File())
        {
            juce::MemoryBlock ref;
            if (! refDir.getChildFile (base + ".f32").loadFileAsData (ref))
            {
                std::printf ("MISSING reference %s\n", base.toRawUTF8());
                ++differing;
                continue;
            }
            ++compared;
            const auto* r = static_cast<const float*> (ref.getData());
            const size_t count = ref.getSize() / sizeof (float);
            double maxDiff = count == audio.size() ? 0.0 : 1.0;
            for (size_t i = 0; i < juce::jmin (count, audio.size()); ++i)
                maxDiff = juce::jmax (maxDiff, (double) std::abs (r[i] - audio[i]));
            if (maxDiff != 0.0)
            {
                ++differing;
                std::printf ("DIFF %s max %g\n", base.toRawUTF8(), maxDiff);
            }
        }
    }
    outDir.getChildFile ("manifest.txt").replaceWithText (manifest);
    std::printf ("rendered %d programs", (int) PresetManager::factoryPresets().size());
    if (refDir != juce::File())
        std::printf (", compared %d, differing %d", compared, differing);
    std::printf ("\n");
    return differing == 0 ? 0 : 1;
}
