// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Loads the built VST3 the way a DAW does and exercises it: instantiate,
// play notes, change parameters, save/restore state, open the editor.
//
// Usage: ambika_plugin_host_test <path to .vst3> [--soak <seconds>]

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <chrono>
#if JUCE_WINDOWS
 #include <windows.h>
 #include <psapi.h>
 #pragma comment(lib, "psapi.lib")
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
       #endif
        return 0.0;
    }

    // Soak (user report M49, "more sluggish the longer it is played"): play notes in
    // real time with the editor open, paint it 30 times a second, and compare the
    // audio time per block, the paint time per frame and the memory per window.
    int soak (juce::AudioPluginInstance& plugin, int seconds, double rate, int blockSize)
    {
        using clock = std::chrono::steady_clock;
        std::unique_ptr<juce::AudioProcessorEditor> editor (plugin.createEditorIfNeeded());
        juce::AudioBuffer<float> buffer (juce::jmax (2, plugin.getTotalNumOutputChannels()), blockSize);
        const auto start = clock::now();
        const double windowSeconds = juce::jmin (30.0, seconds / 4.0);
        long blocksDone = 0, blocksInWindow = 0, framesInWindow = 0;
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
        check (lastMemory <= firstMemory + 20.0, juce::String::formatted ("memory does not grow (%.1f -> %.1f MB)", firstMemory, lastMemory));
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

    const double rate = 48000.0;
    const int blockSize = 512;
    juce::String error;
    auto plugin = formats.createPluginInstance (description, rate, blockSize, error);
    check (plugin != nullptr, "instantiate (" + error + ")");
    if (plugin == nullptr)
        return 1;

    plugin->setPlayConfigDetails (0, 2, rate, blockSize);
    plugin->prepareToPlay (rate, blockSize);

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
