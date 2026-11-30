// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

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
// The per-user settings file is pointed at a temporary file, so the user's own
// defaults (voice layout, additions) do not change the renders.
//
// Every program is also rendered in variants that are not compared with a
// reference: 44.1 kHz with 333-sample blocks, 96 kHz with 1024, additions
// off, a playing host transport with the arpeggiator on, and a YAM shape on
// oscillator 1. A NaN or infinite sample in any render, or a variant that is
// silent where the main render is not, also gives exit code 1.

#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>

#include "PluginProcessor.h"
#include "yam_oscillator.h"

using namespace ambika_plugin;

namespace
{
    constexpr double kSeconds = 2.5;

    struct Event { double time; bool on; int note; };
    const Event kPhrase[] = {
        { 0.0, true, 60 }, { 0.0, true, 64 }, { 0.0, true, 67 },
        { 0.8, false, 60 }, { 0.8, false, 64 }, { 0.8, false, 67 },
        { 1.0, true, 72 }, { 1.6, false, 72 },
    };

    struct Variant
    {
        const char* name = "main";
        double rate = 48000.0;
        int block = 512;
        bool additions = true;
        bool playing = false;
        int arpMode = -1;    // -1: as the program
        int osc1Shape = -1;  // -1: as the program
    };

    // A host transport playing from the song start at 120 BPM.
    struct PlayingHead final : juce::AudioPlayHead
    {
        double rate = 48000.0;
        juce::int64 sample = 0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setBpm (120.0);
            info.setIsPlaying (true);
            info.setTimeInSamples (sample);
            info.setPpqPosition ((double) sample / rate * 2.0);
            return info;
        }
    };

    bool setParameter (AmbikaAudioProcessor& processor, const char* id, int value)
    {
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (processor.parameters().getParameter (id));
        if (p == nullptr)
            return false;
        p->setValueNotifyingHost (p->convertTo0to1 ((float) value));
        return true;
    }

    std::vector<float> render (const juce::File& program, const Variant& variant)
    {
        AmbikaAudioProcessor processor;
        processor.setAllExtras (variant.additions);
        processor.presets().setDirectory (juce::File::getSpecialLocation (juce::File::tempDirectory)
                                              .getChildFile ("eureka-render-baseline"));
        processor.setRateAndBufferSizeDetails (variant.rate, variant.block);
        processor.prepareToPlay (variant.rate, variant.block);
        PlayingHead head;
        head.rate = variant.rate;
        if (variant.playing)
            processor.setPlayHead (&head);
        // The baselines were taken with every voice on part 1 and all
        // channels; keep that, whatever the default layout is.
        processor.presets().applyLayout (true);
        const auto result = processor.presets().load (0, program);
        if (result.failed())
            std::printf ("load failed %s: %s\n", program.getFileName().toRawUTF8(), result.getErrorMessage().toRawUTF8());
        if (variant.arpMode >= 0 && ! setParameter (processor, "arp_mode", variant.arpMode))
            std::printf ("no parameter arp_mode\n");
        if (variant.osc1Shape >= 0 && ! setParameter (processor, "osc1_waveform", variant.osc1Shape))
            std::printf ("no parameter osc1_waveform\n");

        const int total = (int) (variant.rate * kSeconds);
        std::vector<float> out;
        out.reserve ((size_t) total * 2);
        juce::AudioBuffer<float> buffer (2, variant.block);
        for (int start = 0; start < total; start += variant.block)
        {
            const int n = juce::jmin (variant.block, total - start);
            buffer.setSize (2, n, false, false, true);
            buffer.clear();
            juce::MidiBuffer midi;
            for (const auto& e : kPhrase)
            {
                const int sample = (int) (variant.rate * e.time);
                if (sample >= start && sample < start + n)
                    midi.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.note, (juce::uint8) 100)
                                        : juce::MidiMessage::noteOff (1, e.note),
                                   sample - start);
            }
            processor.processBlock (buffer, midi);
            head.sample += n;
            for (int i = 0; i < n; ++i)
            {
                out.push_back (buffer.getSample (0, i));
                out.push_back (buffer.getSample (1, i));
            }
        }
        processor.setPlayHead (nullptr);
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

    // Peak level; -1 if any sample is NaN or infinite.
    float peakOf (const std::vector<float>& audio)
    {
        float peak = 0.0f;
        for (float s : audio)
        {
            if (! std::isfinite (s))
                return -1.0f;
            peak = juce::jmax (peak, std::abs (s));
        }
        return peak;
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    // --play <program> <out.raw> <rate> <cards> <4p mode> <4p flavour> <hold s> <gap s> <note> ...
    // Diagnostic: one processor as a host runs it; the program is loaded on
    // part 1, then voice v gets card <cards>[v] (a digit 0-3 per voice) and
    // the 4P mode and flavour; notes play on channel 1 one after another.
    // Raw mono float32. Settings come from a copy (RB_SETTINGS) if given.
    if (argc > 10 && std::strcmp (argv[1], "--play") == 0)
    {
        const auto settingsCopy = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                      .getChildFile ("eureka-render-play.settings");
        settingsCopy.deleteFile();
        if (const char* rs = std::getenv ("RB_SETTINGS"))
            juce::File (rs).copyFileTo (settingsCopy);
        AmbikaAudioProcessor::userSettingsFile() = settingsCopy;
        const double rate = std::atof (argv[4]);
        const int block = 512;
        AmbikaAudioProcessor processor;
        processor.presets().setDirectory (juce::File::getSpecialLocation (juce::File::tempDirectory)
                                              .getChildFile ("eureka-render-baseline"));
        processor.setRateAndBufferSizeDetails (rate, block);
        processor.prepareToPlay (rate, block);
        const auto result = processor.presets().load (0, juce::File (argv[2]));
        if (result.failed())
            std::printf ("load failed: %s\n", result.getErrorMessage().toRawUTF8());
        const juce::String cards (argv[5]);
        for (int v = 0; v < cards.length(); ++v)
        {
            const juce::String n (v + 1);
            setParameter (processor, ("multi_voice" + n + "_card").toRawUTF8(), cards[v] - '0');
            setParameter (processor, ("multi_voice" + n + "_4p_mode").toRawUTF8(), std::atoi (argv[6]));
            setParameter (processor, ("multi_voice" + n + "_4p_flavour").toRawUTF8(), std::atoi (argv[7]));
        }
        const int hold = (int) (rate * std::atof (argv[8])), gap = (int) (rate * std::atof (argv[9]));
        std::vector<std::pair<int, juce::MidiMessage>> events;
        int t = 0;
        for (int a = 10; a < argc; ++a)
        {
            events.push_back ({ t, juce::MidiMessage::noteOn (1, std::atoi (argv[a]), (juce::uint8) 100) });
            events.push_back ({ t + hold, juce::MidiMessage::noteOff (1, std::atoi (argv[a])) });
            t += hold + gap;
        }
        FILE* f = std::fopen (argv[3], "wb");
        juce::AudioBuffer<float> buffer (2, block);
        std::vector<float> mono (block);
        for (int start = 0; start < t; start += block)
        {
            const int n = juce::jmin (block, t - start);
            buffer.setSize (2, n, false, false, true);
            buffer.clear();
            juce::MidiBuffer midi;
            for (const auto& e : events)
                if (e.first >= start && e.first < start + n)
                    midi.addEvent (e.second, e.first - start);
            processor.processBlock (buffer, midi);
            for (int i = 0; i < n; ++i)
                mono[(size_t) i] = 0.5f * (buffer.getSample (0, i) + buffer.getSample (1, i));
            std::fwrite (mono.data(), sizeof (float), (size_t) n, f);
        }
        std::fclose (f);
        settingsCopy.deleteFile();
        return 0;
    }
    if (argc < 2)
    {
        std::printf ("usage: ambika_render_baseline <out-dir> [<ref-dir>]\n");
        return 2;
    }
    const juce::File outDir (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    outDir.createDirectory();
    const juce::File refDir = argc > 2 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]) : juce::File();

    const auto settingsFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                  .getChildFile ("eureka-render-baseline.settings");
    settingsFile.deleteFile();
    AmbikaAudioProcessor::userSettingsFile() = settingsFile;

    Variant variants[5];
    variants[0].name = "44.1 kHz, 333-sample blocks";
    variants[0].rate = 44100.0;
    variants[0].block = 333;
    variants[1].name = "96 kHz, 1024-sample blocks";
    variants[1].rate = 96000.0;
    variants[1].block = 1024;
    variants[2].name = "additions off";
    variants[2].additions = false;
    variants[3].name = "transport playing, arpeggiator";
    variants[3].playing = true;
    variants[3].arpMode = ambika::plugin::ARP_SEQUENCER_MODE_ARPEGGIATOR;
    variants[4].name = "YAM shape on osc 1";
    variants[4].osc1Shape = ambika::plugin::kFirstYamWaveform;

    juce::String manifest;
    int differing = 0, compared = 0, broken = 0;
    std::vector<float> peaks;
    for (const auto& info : PresetManager::factoryPresets())
    {
        const auto audio = render (info.file, {});
        const auto base = info.file.getFileNameWithoutExtension();
        outDir.getChildFile (base + ".f32").replaceWithData (audio.data(), audio.size() * sizeof (float));
        const float peak = peakOf (audio);
        peaks.push_back (peak);
        manifest << base << " " << fnv (audio) << " peak " << juce::String (peak, 6) << "\n";
        if (peak < 0.0f)
        {
            ++broken;
            std::printf ("NON-FINITE %s\n", base.toRawUTF8());
        }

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
            // Bit-exact: compare the bytes, so a NaN on either side differs.
            bool same = count == audio.size() && std::memcmp (r, audio.data(), ref.getSize()) == 0;
            if (! same)
            {
                double maxDiff = count == audio.size() ? 0.0 : 1.0;
                for (size_t i = 0; i < juce::jmin (count, audio.size()); ++i)
                {
                    const double d = std::abs ((double) r[i] - (double) audio[i]);
                    maxDiff = std::isnan (d) ? INFINITY : juce::jmax (maxDiff, d);
                    if (std::isinf (maxDiff))
                        break;
                }
                ++differing;
                std::printf ("DIFF %s max %g\n", base.toRawUTF8(), maxDiff);
            }
        }
    }
    // The variants run after all the compared renders: the engine's random
    // generator (avrlib Random) is shared by every processor in the process,
    // so any extra render in between would change the later programs.
    size_t index = 0;
    for (const auto& info : PresetManager::factoryPresets())
    {
        const auto base = info.file.getFileNameWithoutExtension();
        const float peak = peaks[index++];
        for (const auto& variant : variants)
        {
            const float variantPeak = peakOf (render (info.file, variant));
            if (variantPeak < 0.0f || (peak > 0.0f && variantPeak == 0.0f))
            {
                ++broken;
                std::printf ("%s %s (%s)\n", variantPeak < 0.0f ? "NON-FINITE" : "SILENT", base.toRawUTF8(), variant.name);
            }
        }
    }
    outDir.getChildFile ("manifest.txt").replaceWithText (manifest);
    std::printf ("rendered %d programs, %d variants each, %d non-finite or silent",
                 (int) PresetManager::factoryPresets().size(), (int) std::size (variants), broken);
    if (refDir != juce::File())
    {
        std::printf (", compared %d, differing %d", compared, differing);
        const auto refManifest = refDir.getChildFile ("manifest.txt");
        if (refManifest.existsAsFile() && refManifest.loadFileAsString().replace ("\r\n", "\n") != manifest)
            std::printf (" (manifest differs from the reference's)");
    }
    std::printf ("\n");
    settingsFile.deleteFile();
    return differing == 0 && broken == 0 ? 0 : 1;
}
