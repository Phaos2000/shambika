// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Loads the built VST3 the way a DAW does and exercises it: instantiate,
// play notes, change parameters, save/restore state, open the editor.
//
// Usage: ambika_plugin_host_test <path to .vst3> [--soak <seconds>]

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <atomic>
#include <chrono>
#include <thread>
#if JUCE_WINDOWS
 #include <windows.h>
 #include <psapi.h>
 #pragma comment(lib, "psapi.lib")
#elif JUCE_MAC
 #include <mach/mach.h>
#elif JUCE_LINUX
 #include <unistd.h>
#endif
#include <cmath>
#include <cstdio>

namespace
{
    int failures = 0;

    void check (bool condition, const juce::String& what)
    {
        std::printf ("%s: %s\n", condition ? "PASS" : "FAIL", what.toRawUTF8());
        if (! condition)
            ++failures;
    }

    struct Rendered
    {
        double rms = 0.0;
        double peak = 0.0;
        bool finite = true;
        bool channelsEqual = true;
    };

    Rendered render (juce::AudioPluginInstance& plugin, int blocks, int blockSize, juce::MidiBuffer midi = {})
    {
        Rendered result;
        juce::AudioBuffer<float> buffer (2, blockSize);
        double sum = 0.0;
        long count = 0;
        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            juce::MidiBuffer blockMidi;
            if (b == 0)
                blockMidi = midi;
            plugin.processBlock (buffer, blockMidi);
            for (int i = 0; i < blockSize; ++i)
            {
                const float l = buffer.getSample (0, i);
                const float r = buffer.getSample (1, i);
                if (! std::isfinite (l) || ! std::isfinite (r))
                    result.finite = false;
                if (std::abs (l - r) > 1e-4f * (1.0f + std::abs (l)))
                    result.channelsEqual = false;
                sum += (double) l * l;
                result.peak = juce::jmax (result.peak, (double) std::abs (l));
                ++count;
            }
        }
        result.rms = std::sqrt (sum / (double) juce::jmax (1L, count));
        return result;
    }

    // Hosted VST3 parameters are identified by number, so look up by name.
    juce::AudioProcessorParameter* findParameter (juce::AudioPluginInstance& plugin, const juce::String& name)
    {
        for (auto* parameter : plugin.getParameters())
            if (parameter->getName (64) == name)
                return parameter;
        return nullptr;
    }
}

namespace
{
    double workingSetMB()
    {
       #if JUCE_WINDOWS
        PROCESS_MEMORY_COUNTERS counters {};
        if (GetProcessMemoryInfo (GetCurrentProcess(), &counters, sizeof (counters)))
            return (double) counters.WorkingSetSize / (1024.0 * 1024.0);
       #elif JUCE_MAC
        mach_task_basic_info info {};
        mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
        if (task_info (mach_task_self(), MACH_TASK_BASIC_INFO,
                       reinterpret_cast<task_info_t> (&info), &count) == KERN_SUCCESS)
            return (double) info.resident_size / (1024.0 * 1024.0);
       #elif JUCE_LINUX
        if (auto* file = std::fopen ("/proc/self/statm", "r"))
        {
            unsigned long size = 0, resident = 0;
            const int read = std::fscanf (file, "%lu %lu", &size, &resident);
            std::fclose (file);
            if (read == 2)
                return (double) resident * sysconf (_SC_PAGESIZE) / (1024.0 * 1024.0);
        }
       #endif
        return 0.0;
    }

    // Soak (user report M49, "more sluggish the longer it is played"): play notes in
    // real time with the editor open, paint it 30 times a second, and compare the
    // audio time per block, the paint time per frame and the memory per window.
    // Run the real audio callback and the message-thread editor concurrently,
    // as a DAW does. Keep the plugin state lifecycle on the message thread.
    int concurrentSoak (juce::AudioPluginInstance& plugin, int seconds, double rate, int blockSize)
    {
        using clock = std::chrono::steady_clock;
        const auto period = std::chrono::duration_cast<clock::duration> (
            std::chrono::duration<double> (blockSize / rate));
        const auto interval = std::chrono::duration<double> (blockSize / rate);
        std::atomic<bool> stop { false };
        std::atomic<int> completed { 0 }, overBudget { 0 };
        double peak = 0.0, energy = 0.0, worstMicros = 0.0;
        bool finite = true;
        auto editor = std::unique_ptr<juce::AudioProcessorEditor> (plugin.createEditorIfNeeded());
        check (editor != nullptr, "concurrent soak creates editor");
        const auto start = clock::now();
        const auto end = start + std::chrono::seconds (seconds);
        std::thread audio ([&]
        {
            juce::AudioBuffer<float> buffer (juce::jmax (2, plugin.getTotalNumOutputChannels()), blockSize);
            int note = 0, blocks = 0;
            std::array<int, 6> held {};
            auto next = start;
            const int chordEvery = juce::jmax (1, (int) (rate / blockSize / 3.0));
            while (! stop.load (std::memory_order_relaxed))
            {
                juce::MidiBuffer midi;
                if (blocks % chordEvery == 0)
                {
                    for (auto n : held)
                        if (n > 0)
                            midi.addEvent (juce::MidiMessage::noteOff (1, n), 0);
                    for (size_t i = 0; i < held.size(); ++i)
                    {
                        held[i] = 36 + (note * 7 + (int) i * 5) % 48;
                        midi.addEvent (juce::MidiMessage::noteOn (1, held[i], (juce::uint8) (65 + (note % 55))), blockSize / 2);
                    }
                    midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, note % 128), 0);
                    ++note;
                }
                buffer.clear();
                const auto before = clock::now();
                plugin.processBlock (buffer, midi);
                const auto elapsed = clock::now() - before;
                const double micros = std::chrono::duration<double, std::micro> (elapsed).count();
                worstMicros = juce::jmax (worstMicros, micros);
                if (elapsed > interval)
                    overBudget.fetch_add (1, std::memory_order_relaxed);
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < blockSize; ++i)
                    {
                        const double x = buffer.getSample (ch, i);
                        finite = finite && std::isfinite (x);
                        peak = juce::jmax (peak, std::abs (x));
                        energy += x * x;
                    }
                completed.store (++blocks, std::memory_order_relaxed);
                next += period;
                std::this_thread::sleep_until (next);
            }
        });
        int frames = 0, recreations = 0, windows = 0;
        bool snapshotsValid = true;
        double firstMemory = 0.0, lastMemory = 0.0;
        auto nextFrame = start, nextWindow = start + std::chrono::seconds (30);
        auto nextRecreate = start + std::chrono::seconds (90);
        auto nextAutomation = start;
        auto* cutoff = findParameter (plugin, "P1 Cutoff");
        check (cutoff != nullptr, "concurrent soak exposes cutoff parameter");
        int automation = 0;
        while (clock::now() < end)
        {
            const auto now = clock::now();
            if (now >= nextRecreate)
            {
                if (editor)
                {
                    plugin.editorBeingDeleted (editor.get());
                    editor.reset();
                }
                editor.reset (plugin.createEditorIfNeeded());
                snapshotsValid = snapshotsValid && editor != nullptr;
                ++recreations;
                nextRecreate += std::chrono::seconds (90);
            }
            if (cutoff && now >= nextAutomation)
            {
                cutoff->setValueNotifyingHost (0.25f + 0.65f * (float) (automation++ % 11) / 10.0f);
                nextAutomation = now + std::chrono::milliseconds (250);
            }
            if (editor && now >= nextFrame)
            {
                const auto image = editor->createComponentSnapshot (editor->getLocalBounds());
                snapshotsValid = snapshotsValid && image.isValid();
                ++frames;
                nextFrame = now + std::chrono::milliseconds (33);
            }
           #if JUCE_WINDOWS
            for (MSG msg; PeekMessage (&msg, nullptr, 0, 0, PM_REMOVE);)
            {
                TranslateMessage (&msg);
                DispatchMessage (&msg);
            }
           #else
            juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
           #endif
            if (now >= nextWindow)
            {
                lastMemory = workingSetMB();
                if (++windows == 1) firstMemory = lastMemory;
                std::printf ("      window %d: %d blocks, %d frames, %d over-budget callbacks, %.1f MB RSS\n",
                             windows, completed.load(), frames, overBudget.load(), lastMemory);
                nextWindow += std::chrono::seconds (30);
            }
            juce::Thread::sleep (1);
        }
        stop.store (true, std::memory_order_relaxed);
        audio.join();
        if (editor)
        {
            plugin.editorBeingDeleted (editor.get());
            editor.reset();
        }
        const int expected = (int) (seconds * rate / blockSize);
        std::printf ("      %d blocks (target %d), %d over-budget, worst %.1f us, %d frames, %d editor recreations, peak %.4f\n",
                     completed.load(), expected, overBudget.load(), worstMicros, frames, recreations, peak);
        check (finite && energy > 0.01 && peak < 2.0, "concurrent output remains finite, audible and bounded");
        check (snapshotsValid && frames > 0, "editor paints and recreates during live audio");
        check (recreations >= seconds / 90 - 1, "editor lifecycle stress completed");
        check (completed.load() >= (int) (expected * 0.90), "audio callback throughput reaches at least 90% of wall-clock target");
        check (windows >= 3 && firstMemory > 0.0 && lastMemory > 0.0, "memory telemetry available across multiple windows");
        check (lastMemory <= firstMemory + 20.0, juce::String::formatted ("concurrent soak memory growth <= 20 MB (%.1f -> %.1f)", firstMemory, lastMemory));
        return failures ? 1 : 0;
    }

    int soak (juce::AudioPluginInstance& plugin, int seconds, double rate, int blockSize)
    {
        using clock = std::chrono::steady_clock;
        std::unique_ptr<juce::AudioProcessorEditor> editor (plugin.createEditorIfNeeded());
        juce::AudioBuffer<float> buffer (juce::jmax (2, plugin.getTotalNumOutputChannels()), blockSize);
        const auto start = clock::now();
        const double windowSeconds = juce::jmin (30.0, seconds / 4.0);
        long blocksDone = 0, blocksInWindow = 0, framesInWindow = 0;
        bool finite = true;
        double peak = 0.0;
        double audioMicros = 0.0, paintMillis = 0.0, nextWindow = windowSeconds, nextFrame = 0.0;
        int note = 0, window = 0;
        std::array<int, 4> held {};
        double firstAudio = 0.0, firstPaint = 0.0, firstMemory = 0.0, lastAudio = 0.0, lastPaint = 0.0, lastMemory = 0.0;
        std::printf ("      soak %d s: window, audio us/block, paint ms/frame, memory MB\n", seconds);
        for (;;)
        {
            const double now = std::chrono::duration<double> (clock::now() - start).count();
            if (now >= seconds)
                break;
            // Audio: keep up with real time; a new four-note chord every half second.
            while ((double) blocksDone * blockSize / rate < now)
            {
                juce::MidiBuffer midi;
                if (blocksDone % (long) (rate / 2 / blockSize) == 0)
                {
                    for (auto n : held)
                        if (n > 0)
                            midi.addEvent (juce::MidiMessage::noteOff (1, n), 0);
                    for (size_t i = 0; i < held.size(); ++i)
                    {
                        held[i] = 36 + (note * 7 + (int) i * 5) % 48;
                        midi.addEvent (juce::MidiMessage::noteOn (1, held[i], (juce::uint8) 100), 0);
                    }
                    ++note;
                }
                buffer.clear();
                const auto t0 = clock::now();
                plugin.processBlock (buffer, midi);
                audioMicros += std::chrono::duration<double, std::micro> (clock::now() - t0).count();
                for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                    for (int i = 0; i < blockSize; ++i)
                    {
                        const double s = buffer.getSample (ch, i);
                        finite = finite && std::isfinite (s);
                        peak = juce::jmax (peak, std::abs (s));
                    }
                ++blocksDone;
                ++blocksInWindow;
            }
            // GUI: timers run in the dispatch loop; paint like a host at 30 frames a second.
            if (editor != nullptr && now >= nextFrame)
            {
                const auto t0 = clock::now();
                auto image = editor->createComponentSnapshot (editor->getLocalBounds());
                juce::ignoreUnused (image);
                paintMillis += std::chrono::duration<double, std::milli> (clock::now() - t0).count();
                ++framesInWindow;
                nextFrame = now + 1.0 / 30.0;
            }
           #if JUCE_WINDOWS
            // Run the editor's timer and any queued repaints, as a host's message loop does.
            for (MSG msg; PeekMessage (&msg, nullptr, 0, 0, PM_REMOVE);)
            {
                TranslateMessage (&msg);
                DispatchMessage (&msg);
            }
           #else
            juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
           #endif
            juce::Thread::sleep (1);
            if (now >= nextWindow)
            {
                const double a = audioMicros / juce::jmax (1L, blocksInWindow);
                const double p = paintMillis / juce::jmax (1L, framesInWindow);
                const double m = workingSetMB();
                std::printf ("      %d, %.1f, %.2f, %.1f\n", ++window, a, p, m);
                if (window == 1) { firstAudio = a; firstPaint = p; firstMemory = m; }
                lastAudio = a; lastPaint = p; lastMemory = m;
                audioMicros = paintMillis = 0.0;
                blocksInWindow = framesInWindow = 0;
                nextWindow += windowSeconds;
            }
        }
        if (editor != nullptr)
        {
            plugin.editorBeingDeleted (editor.get());
            editor.reset();
        }
        // Growth: allow 50 % (and 0.3 ms of paint, 20 MB) of noise between the first and last window.
        check (lastAudio <= firstAudio * 1.5 + 5.0, juce::String::formatted ("audio time per block does not grow (%.1f -> %.1f us)", firstAudio, lastAudio));
        check (lastPaint <= firstPaint * 1.5 + 0.3, juce::String::formatted ("paint time per frame does not grow (%.2f -> %.2f ms)", firstPaint, lastPaint));
        check (finite && peak > 1e-4 && peak < 2.0, "soak output stays finite, non-silent and bounded");
        check (window >= 3, "soak completed at least three measurement windows");
        check (firstMemory > 0.0 && lastMemory > 0.0, "resident memory measurement is available");
        check (lastMemory <= firstMemory + 20.0, juce::String::formatted ("memory does not grow (%.1f -> %.1f MB)", firstMemory, lastMemory));
        return failures ? 1 : 0;
    }
}


namespace
{
    // Exercise real host instances, not the statically linked engine. Each
    // sample rate gets a fresh instance, two activation cycles, variable block
    // lengths, offset MIDI events, editor recreation and state transfer.
    int stressMatrix (juce::AudioPluginFormatManager& formats,
                      const juce::PluginDescription& description, int cycles)
    {
        constexpr std::array<int, 9> sizes { 1, 7, 31, 64, 127, 256, 511, 1024, 2048 };
        for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        {
            const auto label = juce::String (rate, 0) + " Hz: ";
            juce::String error;
            auto instance = formats.createPluginInstance (description, rate, 2048, error);
            check (instance != nullptr, label + "fresh instance " + error);
            if (instance == nullptr)
                continue;
            instance->setPlayConfigDetails (0, 2, rate, 2048);
            juce::MemoryBlock original;
            instance->getStateInformation (original);
            check (original.getSize() > 0, label + "initial state");
            for (int cycle = 0; cycle < cycles; ++cycle)
            {
                instance->prepareToPlay (rate, 2048);
                bool finite = true;
                double energy = 0.0, peak = 0.0;
                int total = 0;
                for (int b = 0; total < (int) (rate * 1.5); ++b)
                {
                    const int n = sizes[(size_t) b % sizes.size()];
                    juce::AudioBuffer<float> audio (2, n);
                    audio.clear();
                    juce::MidiBuffer midi;
                    if (b % 11 == 0)
                    {
                        for (int note : { 48, 55, 60, 64, 67, 72 })
                            midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 96), n / 2);
                    }
                    if (b % 11 == 7)
                    {
                        for (int note : { 48, 55, 60, 64, 67, 72 })
                            midi.addEvent (juce::MidiMessage::noteOff (1, note), n - 1);
                    }
                    instance->processBlock (audio, midi);
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < n; ++i)
                        {
                            const double sample = audio.getSample (ch, i);
                            finite = finite && std::isfinite (sample);
                            energy += sample * sample;
                            peak = juce::jmax (peak, std::abs (sample));
                        }
                    total += n;
                }
                check (finite && energy > 0.01 && peak < 2.0,
                       label + "variable blocks, offset MIDI and polyphony (cycle " + juce::String (cycle + 1) + ")");
                juce::MidiBuffer off;
                for (int note : { 48, 55, 60, 64, 67, 72 })
                    off.addEvent (juce::MidiMessage::noteOff (1, note), 0);
                render (*instance, (int) (rate * 3 / 512), 512, off);
                auto tail = render (*instance, 8, 512);
                check (tail.finite && tail.peak < 1e-3, label + "no stuck notes after release");
                if (auto* cutoff = findParameter (*instance, "P1 Cutoff"))
                {
                    cutoff->setValueNotifyingHost (0.25f);
                    juce::MemoryBlock edited;
                    instance->getStateInformation (edited);
                    cutoff->setValueNotifyingHost (0.75f);
                    instance->setStateInformation (edited.getData(), (int) edited.getSize());
                    check (std::abs (cutoff->getValue() - 0.25f) < 0.01f, label + "state restore");
                }
                else
                    check (false, label + "cutoff parameter missing");
                for (int i = 0; i < 3; ++i)
                {
                    std::unique_ptr<juce::AudioProcessorEditor> editor (instance->createEditorIfNeeded());
                    check (editor != nullptr && editor->getWidth() > 0 && editor->getHeight() > 0,
                           label + "editor recreation " + juce::String (i + 1));
                    if (editor)
                    {
                        auto image = editor->createComponentSnapshot (editor->getLocalBounds());
                        check (image.isValid(), label + "editor snapshot");
                        instance->editorBeingDeleted (editor.get());
                    }
                }
                instance->setStateInformation (original.getData(), (int) original.getSize());
                instance->releaseResources();
            }
        }
        return failures ? 1 : 0;
    }
}

int main (int argc, char** argv)
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);  // keep the output when a check crashes
    if (argc < 2)
    {
        std::printf ("usage: %s <plugin.vst3>\n", argv[0]);
        return 2;
    }

    juce::ScopedJuceInitialiser_GUI juceInit;

    juce::AudioPluginFormatManager formats;
    formats.addFormat (std::make_unique<juce::VST3PluginFormat>());

    juce::OwnedArray<juce::PluginDescription> descriptions;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile (descriptions, juce::String (argv[1]));
    check (descriptions.size() == 1, "VST3 bundle contains one plug-in");
    if (descriptions.isEmpty())
        return 1;

    const auto& description = *descriptions[0];
    check (description.isInstrument, "plug-in reports itself as an instrument");
    std::printf ("      name: %s, %d in / %d out\n", description.name.toRawUTF8(),
                 description.numInputChannels, description.numOutputChannels);

    if (argc >= 3 && juce::String (argv[2]) == "--matrix")
        return stressMatrix (formats, description, argc > 3 ? juce::jlimit (2, 20, juce::String (argv[3]).getIntValue()) : 2);

    const bool concurrent = argc >= 6 && juce::String (argv[2]) == "--concurrent-soak";
    const double rate = concurrent ? juce::jlimit (44100.0, 192000.0, juce::String (argv[4]).getDoubleValue()) : 48000.0;
    const int blockSize = concurrent ? juce::jlimit (64, 2048, juce::String (argv[5]).getIntValue()) : 512;
    juce::String error;
    auto plugin = formats.createPluginInstance (description, rate, blockSize, error);
    check (plugin != nullptr, "instantiate (" + error + ")");
    if (plugin == nullptr)
        return 1;

    plugin->setPlayConfigDetails (0, 2, rate, blockSize);
    plugin->prepareToPlay (rate, blockSize);

    if (concurrent)
    {
        const int result = concurrentSoak (*plugin, juce::jmax (120, juce::String (argv[3]).getIntValue()), rate, blockSize);
        plugin->releaseResources();
        plugin.reset();
        return result;
    }

    if (argc >= 4 && juce::String (argv[2]) == "--soak")
    {
        const int result = soak (*plugin, juce::jmax (8, juce::String (argv[3]).getIntValue()), rate, blockSize);
        plugin->releaseResources();
        plugin.reset();
        std::printf ("%s (%d failure%s)\n", failures ? "FAILED" : "OK", failures, failures == 1 ? "" : "s");
        return result;
    }

    std::printf ("      parameters: %d, latency: %d samples\n",
                 plugin->getParameters().size(), plugin->getLatencySamples());
    check (plugin->getParameters().size() > 100, "exposes the patch parameters");

    // Silence, then a chord.
    auto silence = render (*plugin, 20, blockSize);
    check (silence.finite && silence.peak < 1e-4, "silent without notes");

    juce::MidiBuffer chord;
    for (int note : { 48, 55, 60, 64 })
        chord.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
    auto playing = render (*plugin, 40, blockSize, chord);
    check (playing.finite && playing.rms > 0.01 && playing.peak < 1.0,
           juce::String::formatted ("chord produces sound (rms %.3f, peak %.3f)", playing.rms, playing.peak));
    check (playing.channelsEqual, "centred parts are equal on both channels");

    // A parameter change must reach the engine: closing the filter darkens
    // the sound a lot.
    auto* cutoff = findParameter (*plugin, "P1 Cutoff");
    check (cutoff != nullptr, "P1 Cutoff parameter exists");
    if (cutoff != nullptr)
    {
        cutoff->setValueNotifyingHost (0.0f);
        render (*plugin, 10, blockSize);  // Let the CV settle.
        auto closed = render (*plugin, 20, blockSize);
        check (closed.rms < playing.rms * 0.5,
               juce::String::formatted ("closing the filter reduces level (%.4f -> %.4f)", playing.rms, closed.rms));
    }

    juce::MidiBuffer release;
    for (int note : { 48, 55, 60, 64 })
        release.addEvent (juce::MidiMessage::noteOff (1, note), 0);
    render (*plugin, 200, blockSize, release);
    auto after = render (*plugin, 20, blockSize);
    check (after.peak < 1e-3, "silent after note-off");

    // State round trip.
    juce::MemoryBlock saved;
    plugin->getStateInformation (saved);
    check (saved.getSize() > 0, "state saves");
    if (cutoff != nullptr)
    {
        const float savedValue = cutoff->getValue();
        cutoff->setValueNotifyingHost (1.0f);
        plugin->setStateInformation (saved.getData(), (int) saved.getSize());
        check (std::abs (cutoff->getValue() - savedValue) < 1e-6f, "state restores parameter values");
    }

    // Separate outputs: the main mix plus one optional stereo bus per voice.
    check (plugin->getBusCount (false) == 7, juce::String::formatted ("1 + 6 output buses (%d)", plugin->getBusCount (false)));
    if (auto* voiceOutput = findParameter (*plugin, "Voice 1 Output"); voiceOutput != nullptr && plugin->getBusCount (false) == 7)
    {
        // Measures the main pair and voice 1's pair while one note plays
        // (in Poly mode the first note takes voice card 1).
        auto playOnce = [&] (int numChannels)
        {
            juce::AudioBuffer<float> buffer (numChannels, blockSize);
            std::array<double, 2> energy { 0.0, 0.0 };
            for (int b = 0; b < 30; ++b)
            {
                buffer.clear();
                juce::MidiBuffer midi;
                if (b == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
                if (b == 20)
                    midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
                plugin->processBlock (buffer, midi);
                for (int i = 0; i < blockSize; ++i)
                {
                    energy[0] += std::pow (buffer.getSample (0, i), 2.0f);
                    if (numChannels >= 4)
                        energy[1] += std::pow (buffer.getSample (2, i), 2.0f);
                }
            }
            render (*plugin, 200, blockSize);  // Let the release finish.
            return energy;
        };
        if (cutoff != nullptr)
            cutoff->setValueNotifyingHost (1.0f);
        voiceOutput->setValueNotifyingHost (1.0f);  // "own output"

        // Bus off: the voice falls back to the main mix.
        auto fallback = playOnce (2);
        check (fallback[0] > 1.0, "voice on a disabled bus stays in the main mix");

        auto layout = plugin->getBusesLayout();
        layout.getChannelSet (false, 1) = juce::AudioChannelSet::stereo();
        plugin->releaseResources();
        check (plugin->setBusesLayout (layout), "enable the Voice 1 output");
        plugin->prepareToPlay (rate, blockSize);
        plugin->setPlayConfigDetails (0, plugin->getTotalNumOutputChannels(), rate, blockSize);
        const int channels = plugin->getTotalNumOutputChannels();
        check (channels == 4, juce::String::formatted ("main + voice 1 = 4 channels (%d)", channels));
        auto routed = playOnce (juce::jmax (channels, 2));
        check (routed[1] > 1.0 && routed[0] < routed[1] * 1e-6,
               juce::String::formatted ("voice 1 plays on its own output only (main %.3g, voice %.3g)", routed[0], routed[1]));

        voiceOutput->setValueNotifyingHost (0.0f);  // back to "main"
        auto mainAgain = playOnce (juce::jmax (channels, 2));
        check (mainAgain[0] > 1.0 && mainAgain[1] < 1e-9, "voice set to main leaves its bus silent");
    }

    // Editor.
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorIfNeeded());
    check (editor != nullptr, "editor opens");
    if (editor != nullptr)
    {
        std::printf ("      editor size: %d x %d\n", editor->getWidth(), editor->getHeight());
        plugin->editorBeingDeleted (editor.get());
        editor.reset();
    }

    plugin->releaseResources();
    plugin.reset();

    std::printf ("%s (%d failure%s)\n", failures ? "FAILED" : "OK", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
