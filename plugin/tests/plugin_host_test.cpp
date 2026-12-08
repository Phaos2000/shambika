// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Loads the built VST3 the way a DAW does and exercises it: instantiate,
// play notes, change parameters, save/restore state, open the editor.
//
// Usage: ambika_plugin_host_test <path to .vst3> [--soak <seconds>]

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <pluginterfaces/base/funknownimpl.h>
#include <pluginterfaces/vst/ivstaudioprocessor.h>
#include <pluginterfaces/vst/ivstparameterchanges.h>

#include <array>
#include <algorithm>
#include <chrono>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <vector>
#if JUCE_WINDOWS
 #include <windows.h>
 #include <psapi.h>
 #pragma comment(lib, "psapi.lib")
#endif
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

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
    // A JUCE hosted parameter write only supplies a point at sample zero.
    // Drive the loaded component directly for explicit VST3 sample offsets.
    namespace vst = Steinberg::Vst;
    template<typename Interface>
    using HostInterface = Steinberg::U::ImplementsNonDestroyable<Steinberg::U::Directly<Interface>>;

    struct HostPoint final : HostInterface<vst::IParamValueQueue>
    {
        vst::ParamID id {};
        std::vector<std::pair<Steinberg::int32, vst::ParamValue>> values;
        vst::ParamID PLUGIN_API getParameterId() override { return id; }
        Steinberg::int32 PLUGIN_API getPointCount() override { return (Steinberg::int32) values.size(); }
        Steinberg::tresult PLUGIN_API getPoint (Steinberg::int32 i, Steinberg::int32& at, vst::ParamValue& v) override
        {
            if (i < 0 || i >= getPointCount()) return Steinberg::kResultFalse;
            at = values[(size_t) i].first;
            v = values[(size_t) i].second;
            return Steinberg::kResultTrue;
        }
        Steinberg::tresult PLUGIN_API addPoint (Steinberg::int32 at, vst::ParamValue v, Steinberg::int32& index) override
        {
            index = getPointCount();
            values.emplace_back (at, v);
            return Steinberg::kResultTrue;
        }
    };

    struct HostChanges final : HostInterface<vst::IParameterChanges>
    {
        std::vector<std::unique_ptr<HostPoint>> queues;
        Steinberg::int32 PLUGIN_API getParameterCount() override { return (Steinberg::int32) queues.size(); }
        vst::IParamValueQueue* PLUGIN_API getParameterData (Steinberg::int32 i) override
        {
            return i >= 0 && i < getParameterCount() ? queues[(size_t) i].get() : nullptr;
        }
        vst::IParamValueQueue* PLUGIN_API addParameterData (const vst::ParamID& id, Steinberg::int32& index) override
        {
            for (index = 0; index < getParameterCount(); ++index)
                if (queues[(size_t) index]->id == id)
                    return queues[(size_t) index].get();
            queues.push_back (std::make_unique<HostPoint>());
            queues.back()->id = id;
            return queues.back().get();
        }
    };

    bool renderOrderedCutoff (juce::AudioPluginInstance& instance, int frames, int midiAt, int hostAt,
                              bool captureOutput)
    {
        auto* client = instance.getVST3Client();
        if (! client) return false;
        Steinberg::FUnknownPtr<vst::IAudioProcessor> processor (client->getIComponentPtr());
        if (! processor) return false;
        HostChanges changes, output;
        vst::ParamID cutoffId {};
        const char* names[] = { "MIDI CC 0|38", "P1 Cutoff" };
        for (int i = 0; i < 2; ++i)
        {
            auto* parameter = findParameter (instance, names[i]);
            if (! parameter) return false;
            auto* hosted = instance.getHostedParameter (parameter->getParameterIndex());
            if (! hosted) return false;
            const auto id = (vst::ParamID) hosted->getParameterID().getLargeIntValue();
            if (i == 1) cutoffId = id;
            Steinberg::int32 queueIndex = -1, pointIndex = -1;
            changes.addParameterData (id, queueIndex)->addPoint (i == 0 ? midiAt : hostAt,
                                                                (i == 0 ? 96.0 : 43.0) / 127.0, pointIndex);
        }

        std::vector<vst::AudioBusBuffers> buses ((size_t) instance.getBusCount (false));
        juce::AudioBuffer<float> stereo (2, frames);
        stereo.clear();
        float* channels[] = { stereo.getWritePointer (0), stereo.getWritePointer (1) };
        buses.front().numChannels = 2;
        buses.front().channelBuffers32 = channels;
        vst::ProcessData data;
        data.processMode = vst::kRealtime;
        data.numSamples = frames;
        data.numOutputs = (Steinberg::int32) buses.size();
        data.outputs = buses.data();
        data.inputParameterChanges = &changes;
        data.outputParameterChanges = captureOutput ? &output : nullptr;
        Steinberg::tresult result = Steinberg::kResultFalse;
        std::thread audio ([&] { result = processor->process (data); });
        audio.join();
        if (captureOutput)
        {
            const bool midiWins = midiAt > hostAt;
            const auto found = std::find_if (output.queues.begin(), output.queues.end(),
                [cutoffId] (const auto& q) { return q->id == cutoffId && ! q->values.empty(); });
            const bool emitted = found != output.queues.end();
            const auto last = emitted ? (*found)->values.back() : std::make_pair (-1, 0.0);
            const int expected = midiWins ? 96 : 43;
            const bool correctLast = emitted && last.first == (midiWins ? midiAt : hostAt)
                                     && std::abs (last.second - expected / 127.0) < 1e-6;
            std::printf ("NRPN output queue target %u: present %d offset %d value %.9g\n",
                         (unsigned) cutoffId, (int) emitted, (int) last.first, last.second);
            check (midiWins ? correctLast : (! emitted || correctLast),
                   midiWins ? "processor reports the winning NRPN at its exact offset on the cutoff output queue"
                            : "output queue cannot replace later host automation with an earlier NRPN");
        }
        return result == Steinberg::kResultTrue;
    }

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

    // QA-only direct test of the exact loaded package: controlled held notes,
    // card model changes, voice ownership, own-output routing and state recall.
    // Does not change a release binary, host configuration or user presets.
    if (argc >= 3 && juce::String (argv[2]) == "--held-card-routing")
    {
        std::printf ("QA_HELD_BEGIN rate=48000 block=512 source=ef9f6a074fba51aff074c41d670cf6af96b2eab5\n");
#if JUCE_WINDOWS
        HMODULE moduleHandles[1024] {};
        DWORD needed = 0;
        juce::String mapped;
        if (EnumProcessModules (GetCurrentProcess(), moduleHandles, sizeof (moduleHandles), &needed))
        {
            const size_t count = juce::jmin ((size_t) 1024, (size_t) needed / sizeof (HMODULE));
            for (size_t i = 0; i < count; ++i)
            {
                wchar_t loadedPath[32768] {};
                if (GetModuleFileNameW (moduleHandles[i], loadedPath, 32768) != 0)
                {
                    const juce::File file { juce::String (loadedPath) };
                    if (file.getFileName().equalsIgnoreCase ("Shambika.vst3"))
                    {
                        check (mapped.isEmpty(), "QA HELD: exactly one mapped Shambika PE");
                        mapped = file.getFullPathName();
                    }
                }
            }
        }
        const auto expected = juce::File (argv[1]).getChildFile ("Contents/x86_64-win/Shambika.vst3")
                                               .getFullPathName();
        std::printf ("QA_HELD_OS_MAPPED=%s\nQA_HELD_EXPECTED=%s\n",
                     mapped.toRawUTF8(), expected.toRawUTF8());
        check (mapped.equalsIgnoreCase (expected),
               "QA HELD: exact OS-mapped frozen package binary, not system/global VST3");
#else
        check (false, "QA HELD: this fixture requires an independent Windows runner");
        return 6;
#endif
        auto param = [&] (const juce::String& name)
        {
            auto* p = findParameter (*plugin, name);
            check (p != nullptr, "QA HELD parameter " + name);
            return p;
        };
        auto* extras = param ("Extras");
        auto* ownOuts = param ("Extra own outs");
        auto* output = param ("Voice 1 Output");
        auto* owner = param ("Voice 1 Part");
        auto* cutoff = param ("P1 Cutoff");
        if (extras == nullptr || ownOuts == nullptr || output == nullptr
            || owner == nullptr || cutoff == nullptr)
            return 2;

        // Enable only one stereo voice-output bus BEFORE starting the note.
        auto layout = plugin->getBusesLayout();
        check (plugin->getBusCount (false) == 7, "QA HELD: six opt-in direct voice buses");
        if (plugin->getBusCount (false) != 7) return 3;
        layout.getChannelSet (false, 1) = juce::AudioChannelSet::stereo();
        plugin->releaseResources();
        const bool layoutAccepted = plugin->setBusesLayout (layout);
        check (layoutAccepted, "QA HELD: enable voice 1 direct stereo bus");
        const int beforePrepareOutputs = plugin->getTotalNumOutputChannels();
        const auto beforePrepareLayout = plugin->getBusesLayout();
        std::printf ("QA_HELD_BUS_LAYOUT accepted=%d total_outputs_before_prepare=%d bus1_width=%d\n",
                     (int)layoutAccepted, beforePrepareOutputs,
                     beforePrepareLayout.getChannelSet (false, 1).size());
        plugin->prepareToPlay (rate, blockSize);
        const int channels = plugin->getTotalNumOutputChannels();
        std::printf ("QA_HELD_BUS_LAYOUT total_outputs_after_prepare=%d total_buses=%d\n",
                     channels, plugin->getBusCount (false));
        check (channels >= 4 && channels % 2 == 0, "QA HELD: at least main and voice1 stereo output buses");
        if (channels < 4 || channels % 2 != 0) return 4;

        auto owners = std::array<juce::AudioProcessorParameter*,6> {};
        auto cards = std::array<juce::AudioProcessorParameter*,6> {};
        for (int v = 0; v < 6; ++v)
        {
            owners[(size_t)v] = param ("Voice " + juce::String (v + 1) + " Part");
            cards[(size_t)v] = param ("Voice " + juce::String (v + 1) + " Filter Card");
        }
        if (std::any_of (owners.begin(), owners.end(), [] (auto* p) {return p == nullptr;})
            || std::any_of (cards.begin(), cards.end(), [] (auto* p) {return p == nullptr;}))
            return 5;

        struct Metrics { double mainRms = 0, ownRms = 0, peak = 0; bool finite = true; };
        auto play = [&] (int blocks, juce::MidiBuffer first = {})
        {
            Metrics result;
            juce::AudioBuffer<float> b (channels, blockSize);
            double sumMain = 0, sumOwn = 0;
            for (int n = 0; n < blocks; ++n)
            {
                b.clear();
                juce::MidiBuffer events;
                if (n == 0) events.swapWith (first);
                plugin->processBlock (b, events);
                for (int i = 0; i < blockSize; ++i)
                    for (int c = 0; c < 4; ++c)
                    {
                        const float sample = b.getSample (c, i);
                        if (!std::isfinite (sample)) result.finite = false;
                        result.peak = juce::jmax (result.peak, (double)std::abs (sample));
                        if (c < 2) sumMain += (double)sample * sample;
                        else sumOwn += (double)sample * sample;
                    }
            }
            const double frames = (double)blockSize * blocks * 2.0;
            result.mainRms = std::sqrt (sumMain / frames);
            result.ownRms = std::sqrt (sumOwn / frames);
            return result;
        };
        auto log = [&] (const char* label, const Metrics& x)
        {
            std::printf ("QA_HELD_STAGE=%s main_rms=%.9g own_rms=%.9g peak=%.9g finite=%d\n",
                         label, x.mainRms, x.ownRms, x.peak, (int)x.finite);
        };
        extras->setValueNotifyingHost (1.0f);
        ownOuts->setValueNotifyingHost (1.0f);
        output->setValueNotifyingHost (0.0f);
        cutoff->setValueNotifyingHost (0.72f);
        for (auto* p : owners) p->setValueNotifyingHost (p->getValueForText ("part 1"));
        for (auto* p : cards) p->setValueNotifyingHost (0.0f);
        juce::MidiBuffer chord;
        for (int note : {48, 52, 55, 60, 64, 67})
            chord.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8)100), 0);
        auto initial = play (12, chord);
        log ("six_voice_held_svf", initial);
        check (initial.finite && initial.mainRms > 1e-6,
               "QA HELD: six-voice chord audible and finite before filter changes");
        for (int card : {1, 2, 3, 0})
        {
            for (auto* p : cards) p->setValueNotifyingHost ((float)card / 3.0f);
            const auto audio = play (16);
            std::printf ("QA_HELD_CARD=%d\n", card);
            log ("held_filter_change", audio);
            check (audio.finite && audio.mainRms > 1e-7,
                   "QA HELD: finite, continuing held-note audio after card change " + juce::String(card));
        }
        juce::MidiBuffer chordOff;
        for (int note : {48, 52, 55, 60, 64, 67})
            chordOff.addEvent (juce::MidiMessage::noteOff (1, note), 0);
        play (250, chordOff);
        auto released = play (12);
        log ("six_voice_released_tail", released);
        check (released.finite && (released.mainRms + released.ownRms) < 0.001,
               "QA HELD: chord releases without stuck main/own-output voices");

        // Single Voice 1 with live output redirection, no bus-configuration restart.
        for (int v = 1; v < 6; ++v)
            owners[(size_t)v]->setValueNotifyingHost (owners[(size_t)v]->getValueForText ("off"));
        cards[0]->setValueNotifyingHost (2.0f / 3.0f);
        owner->setValueNotifyingHost (owner->getValueForText ("part 1"));
        output->setValueNotifyingHost (0.0f);
        juce::MidiBuffer noteOn;
        noteOn.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8)104), 0);
        auto mainBefore = play (14, noteOn);
        log ("single_held_on_main", mainBefore);
        check (mainBefore.finite && mainBefore.mainRms > 1e-6,
               "QA HELD: voice 1 sounds on main before live OWN routing");
        output->setValueNotifyingHost (1.0f);
        auto ownAfter = play (20);
        log ("single_held_rerouted_own", ownAfter);
        check (ownAfter.finite && ownAfter.ownRms > 1e-6,
               "QA HELD: active voice rerouted to enabled own output");
        output->setValueNotifyingHost (0.0f);
        auto backMain = play (20);
        log ("single_held_rerouted_main", backMain);
        check (backMain.finite && backMain.mainRms > 1e-6,
               "QA HELD: active voice returns to main output");

        owner->setValueNotifyingHost (owner->getValueForText ("part 2"));
        auto detached = play (12);
        log ("ownership_changed_during_held_note", detached);
        check (detached.finite, "QA HELD: changing voice ownership during note remains finite");
        owner->setValueNotifyingHost (owner->getValueForText ("part 1"));
        juce::MidiBuffer lateOff;
        lateOff.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
        play (250, lateOff);
        auto ownershipTail = play (12);
        log ("ownership_final_release", ownershipTail);
        check (ownershipTail.finite && (ownershipTail.mainRms + ownershipTail.ownRms) < 0.001,
               "QA HELD: ownership changes leave no hanging note or active output");
        juce::MidiBuffer newNote;
        newNote.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8)100), 0);
        auto recovered = play (20, newNote);
        log ("new_note_after_ownership", recovered);
        check (recovered.finite && recovered.mainRms > 1e-6,
               "QA HELD: normal new-note audio recovers after ownership changes");
        juce::MidiBuffer finalOff;
        finalOff.addEvent (juce::MidiMessage::noteOff (1, 64), 0);
        play (250, finalOff);
        auto finalTail = play (12);
        check (finalTail.finite && (finalTail.mainRms + finalTail.ownRms) < 0.001,
               "QA HELD: final MIDI note-off reaches silence");

        juce::MemoryBlock saved;
        plugin->getStateInformation (saved);
        check (saved.getSize() > 0, "QA HELD: state snapshot after card/ownership/output edits");
        // Diagnose the preexisting direct-host cutoff recall mismatch without
        // changing the frozen processor or weakening the immediate-save test.
        auto* sourceCutoff = findParameter (*plugin, "P1 Cutoff");
        const auto cutoffLog = [] (const char* label, juce::AudioProcessorParameter* p)
        {
            if (p == nullptr) { std::printf ("QA_HELD_CUTOFF %s absent\n", label); return; }
            const auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p);
            const auto raw = ranged != nullptr ? ranged->convertFrom0to1 (p->getValue()) : p->getValue();
            std::printf ("QA_HELD_CUTOFF %s normalized=%.9f raw=%.9f text=%s\n",
                         label, (double) p->getValue(), (double) raw,
                         p->getCurrentValueAsText().toRawUTF8());
        };
        cutoffLog ("source_before_save", sourceCutoff);
        const auto persistedCutoff = [] (const juce::MemoryBlock& bytes)
        {
            auto outer = juce::AudioProcessor::getXmlFromBinary (bytes.getData(), (int) bytes.getSize());
            auto* node = outer != nullptr ? outer->getChildByName ("IComponent") : nullptr;
            juce::MemoryBlock component;
            if (node == nullptr || ! component.fromBase64Encoding (node->getAllSubText()))
                return juce::String ("unavailable_no_component");
            auto inner = juce::AudioProcessor::getXmlFromBinary (component.getData(), (int) component.getSize());
            if (inner == nullptr) return juce::String ("unavailable_invalid_component");
            auto stateTree = juce::ValueTree::fromXml (*inner);
            auto p = stateTree.getChildWithProperty ("id", "filter_cutoff");
            return p.isValid() ? p.getProperty ("value").toString() : juce::String ("unavailable_no_filter_cutoff");
        };
        std::printf ("QA_HELD_SERIALIZED_CUTOFF immediate=%s state_bytes=%zu\n",
                     persistedCutoff (saved).toRawUTF8(), saved.getSize());
        auto fresh = formats.createPluginInstance (description, rate, blockSize, error);
        check (fresh != nullptr, "QA HELD: fresh VST3 instance for state restore (" + error + ")");
        if (fresh != nullptr && saved.getSize() > 0)
        {
            fresh->setPlayConfigDetails (0, 2, rate, blockSize);
            fresh->prepareToPlay (rate, blockSize);
            fresh->setStateInformation (saved.getData(), (int)saved.getSize());
            cutoffLog ("fresh_immediate_after_setState", findParameter (*fresh, "P1 Cutoff"));
            for (const auto& name : { "Voice 1 Filter Card", "Voice 1 Part",
                                      "Voice 1 Output", "P1 Cutoff" })
            {
                auto* a = findParameter (*plugin, name);
                auto* b = findParameter (*fresh, name);
                const bool cutoffIsDiscrete = juce::String (name) == "P1 Cutoff";
                const bool equivalent = a != nullptr && b != nullptr
                    && (cutoffIsDiscrete
                        ? (a->getCurrentValueAsText() == b->getCurrentValueAsText()
                           && std::abs (persistedCutoff (saved).getDoubleValue()
                                  - a->getCurrentValueAsText().getDoubleValue()) < 1e-5)
                        : std::abs (a->getValue() - b->getValue()) < 1e-5);
                if (a != nullptr && b != nullptr)
                    std::printf ("QA_HELD_STATE_RECALL %s normalized_source=%.9f normalized_restore=%.9f source_text=%s restored_text=%s equivalent=%d\n",
                                 name, (double)a->getValue(), (double)b->getValue(),
                                 a->getCurrentValueAsText().toRawUTF8(),
                                 b->getCurrentValueAsText().toRawUTF8(), (int)equivalent);
                check (equivalent,
                       "QA HELD: saved parameter restored in fresh instance: " + juce::String(name));
            }
            // A separate diagnostic only: does ordinary DAW message delivery
            // reconcile the old host-side Cutoff mismatch?
            for (int i = 0; i < 14; ++i)
            {
               #if JUCE_WINDOWS
                MSG m;
                while (PeekMessage (&m, nullptr, 0, 0, PM_REMOVE))
                {
                    TranslateMessage (&m);
                    DispatchMessage (&m);
                }
               #endif
                juce::Timer::callPendingTimersSynchronously();
                juce::Thread::sleep (10);
            }
            cutoffLog ("source_after_message_pump", sourceCutoff);
            cutoffLog ("fresh_after_message_pump", findParameter (*fresh, "P1 Cutoff"));
            juce::MemoryBlock afterPublication;
            plugin->getStateInformation (afterPublication);
            std::printf ("QA_HELD_SERIALIZED_CUTOFF after_message_pump=%s state_bytes=%zu\n",
                         persistedCutoff (afterPublication).toRawUTF8(), afterPublication.getSize());
            auto another = formats.createPluginInstance (description, rate, blockSize, error);
            if (another != nullptr)
            {
                another->setPlayConfigDetails (0, 2, rate, blockSize);
                another->prepareToPlay (rate, blockSize);
                another->setStateInformation (afterPublication.getData(), (int) afterPublication.getSize());
                cutoffLog ("fresh2_immediate_republ_state", findParameter (*another, "P1 Cutoff"));
                for (int i = 0; i < 14; ++i)
                {
                   #if JUCE_WINDOWS
                    MSG m;
                    while (PeekMessage (&m, nullptr, 0, 0, PM_REMOVE))
                    {
                        TranslateMessage (&m);
                        DispatchMessage (&m);
                    }
                   #endif
                    juce::Timer::callPendingTimersSynchronously();
                    juce::Thread::sleep (10);
                }
                cutoffLog ("fresh2_after_message_pump", findParameter (*another, "P1 Cutoff"));
            }
            juce::MidiBuffer note;
            note.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8)100), 0);
            const auto freshAudio = render (*fresh, 24, blockSize, note);
            check (freshAudio.finite && freshAudio.rms > 1e-7,
                   "QA HELD: restored fresh-instance card/voice state produces finite audible PCM");
            juce::MidiBuffer off;
            off.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
            render (*fresh, 250, blockSize, off);
            const auto ended = render (*fresh, 12, blockSize);
            check (ended.finite && ended.rms < 0.001,
                   "QA HELD: fresh instance releases restored note without stuck voice");
        }
        std::printf ("QA_HELD_VERDICT=%s failures=%d\n", failures == 0 ? "PASS" : "FAIL", failures);
        return failures == 0 ? 0 : 1;
    }

    if (argc >= 3 && juce::String (argv[2]) == "--nrpn-state")
    {
        auto save = [] (juce::AudioPluginInstance& instance)
        {
            juce::MemoryBlock bytes;
            instance.getStateInformation (bytes);
            return bytes;
        };
        auto parameterByte = [] (const juce::MemoryBlock& bytes, const char* id = "filter_cutoff")
        {
            // Read the VST3 component, independently of the host controller cache.
            auto outer = juce::AudioProcessor::getXmlFromBinary (bytes.getData(), (int) bytes.getSize());
            auto* node = outer ? outer->getChildByName ("IComponent") : nullptr;
            juce::MemoryBlock component;
            if (! node || ! component.fromBase64Encoding (node->getAllSubText())) return -1;
            auto inner = juce::AudioProcessor::getXmlFromBinary (component.getData(), (int) component.getSize());
            if (! inner) return -1;
            auto parameter = juce::ValueTree::fromXml (*inner).getChildWithProperty ("id", id);
            return (int) parameter.getProperty ("value", -1);
        };
        auto recall = [] (juce::AudioPluginInstance& instance, const juce::MemoryBlock& bytes)
        {
            instance.setStateInformation (bytes.getData(), (int) bytes.getSize());
        };
        auto sendCutoff = [&] (juce::AudioPluginInstance& instance, int value)
        {
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 99, 0), 0);
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 98, 16), 0);
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 6, 0), 0);
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 38, value), 0);
            // Join without dispatching on the host message thread.
            std::thread audio ([&] { render (instance, 1, blockSize, midi); });
            audio.join();
        };
        auto publish = []
        {
            for (int i = 0; i < 12; ++i)
            {
               #if JUCE_WINDOWS
                MSG msg;
                while (PeekMessage (&msg, nullptr, 0, 0, PM_REMOVE))
                {
                    TranslateMessage (&msg);
                    DispatchMessage (&msg);
                }
                juce::Thread::sleep (10);
               #else
                juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
               #endif
                juce::Timer::callPendingTimersSynchronously();
            }
        };

        auto* cutoff = findParameter (*plugin, "P1 Cutoff");
        check (cutoff != nullptr, "P1 Cutoff available for immediate project recall");
        if (! cutoff) return 1;
        cutoff->setValueNotifyingHost (0);
        render (*plugin, 1, blockSize);
        const auto closed = save (*plugin);
        check (parameterByte (closed) == 0 && ! plugin->isNonRealtime(), "closed realtime starting state");

        juce::MidiBuffer chord;
        for (int note : { 48, 55, 60, 64 })
            chord.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
        render (*plugin, 40, blockSize, chord);
        const auto liveClosed = render (*plugin, 20, blockSize);
        sendCutoff (*plugin, 127);
        const auto immediate = save (*plugin); // No message dispatch since processBlock.
        check (cutoff->getValue() == 1.0f, "host receives the new cutoff from the first realtime process call");
        render (*plugin, 10, blockSize);
        const auto liveOpen = render (*plugin, 20, blockSize);
        check (liveOpen.finite && liveClosed.finite && liveOpen.rms > 2 * liveClosed.rms,
               "NRPN audibly opens the playing instrument");
        // performEdit() in JUCE's host calls setValueNotifyingHost on the
        // hosted parameter. Pump alone must not inject another automation
        // input for a MIDI edit already delivered by the audio processor.
        struct HostEdits final : juce::AudioProcessorParameter::Listener
        {
            std::atomic<int> count { 0 };
            void parameterValueChanged (int, float) override { ++count; }
            void parameterGestureChanged (int, bool) override {}
        } hostEdits;
        cutoff->addListener (&hostEdits);
        publish();
        cutoff->removeListener (&hostEdits);
        std::printf ("NRPN host cutoff notifications during timer-only dispatch: %d\n", hostEdits.count.load());
        check (hostEdits.count.load() == 0, "timer publication does not echo a cutoff edit back to the host");
        const auto published = save (*plugin);
        std::printf ("NRPN component before %d immediate %d published %d; live RMS %.9g -> %.9g\n",
                     parameterByte (closed), parameterByte (immediate), parameterByte (published),
                     liveClosed.rms, liveOpen.rms);
        check (parameterByte (immediate) == 127, "save immediately after realtime NRPN");
        check (parameterByte (published) == 127, "save after publication timer");

        auto reopenAudio = [&] (const juce::MemoryBlock& bytes, int expected)
        {
            std::vector<float> samples;
            auto fresh = formats.createPluginInstance (description, rate, blockSize, error);
            check (fresh != nullptr, "reopen project in a fresh VST3");
            if (! fresh) return samples;
            recall (*fresh, bytes);
            fresh->setPlayConfigDetails (0, 2, rate, blockSize);
            fresh->prepareToPlay (rate, blockSize);
            check (parameterByte (save (*fresh)) == expected, "fresh instance restores cutoff " + juce::String (expected));
            juce::AudioBuffer<float> audio (2, blockSize);
            for (int block = 0; block < 40; ++block)
            {
                auto midi = block == 0 ? chord : juce::MidiBuffer();
                audio.clear();
                fresh->processBlock (audio, midi);
                for (int ch = 0; ch < 2; ++ch)
                    samples.insert (samples.end(), audio.getReadPointer (ch), audio.getReadPointer (ch) + blockSize);
            }
            fresh->releaseResources();
            return samples;
        };
        const auto pcm = reopenAudio (immediate, 127);
        const auto openPcm = reopenAudio (published, 127);
        const auto closedPcm = reopenAudio (closed, 0);
        check (! pcm.empty() && pcm == openPcm && pcm != closedPcm,
               "immediate reopen matches post-publication stereo samples and differs from closed control");

        sendCutoff (*plugin, 96);
        cutoff->setValueNotifyingHost (43.f / 127);
        render (*plugin, 1, blockSize); // Deliver the host's VST3 parameter change.
        const auto automated = save (*plugin);
        publish();
        const auto automatedAfterTimer = save (*plugin);
        std::printf ("NRPN subsequent automation: immediate %d published %d (expected 43)\n",
                     parameterByte (automated), parameterByte (automatedAfterTimer));
        check (parameterByte (automated) == 43 && parameterByte (automatedAfterTimer) == 43,
               "newer host automation survives save and timer publication");

        // Select the NRPN through ordinary public MIDI first. The two queues
        // below then carry only CC38 (96) and host cutoff automation (43).
        // Keep queue enumeration order identical and reverse only event times.
        for (const bool midiFirst : { true, false })
        {
            cutoff->setValueNotifyingHost (0);
            render (*plugin, 1, blockSize);
            sendCutoff (*plugin, 0);
            const bool delivered = renderOrderedCutoff (*plugin, blockSize, midiFirst ? 16 : 96, midiFirst ? 96 : 16, true);
            const auto beforeTimer = parameterByte (save (*plugin));
            publish();
            const auto afterTimer = parameterByte (save (*plugin));
            const int expected = midiFirst ? 43 : 96;
            std::printf ("NRPN timed VST3 queues: CC38 at %d cutoff at %d saved %d published %d expected %d\n",
                         midiFirst ? 16 : 96, midiFirst ? 96 : 16, beforeTimer, afterTimer, expected);
            check (delivered && beforeTimer == expected && afterTimer == expected,
                   midiFirst ? "later host point wins inside the realtime block"
                             : "later NRPN wins inside the realtime block");
        }

        cutoff->setValueNotifyingHost (0);
        render (*plugin, 1, blockSize);
        sendCutoff (*plugin, 0);
        check (renderOrderedCutoff (*plugin, blockSize, 96, 16, false)
               && parameterByte (save (*plugin)) == 96, "NRPN project save also works when host omits its output queue");

        // Even a point equal to the old parameter tree value is a host edit:
        // the JUCE VST3 host adds it to the process parameter-change queue.
        cutoff->setValueNotifyingHost (0);
        render (*plugin, 1, blockSize);
        sendCutoff (*plugin, 127);
        cutoff->setValueNotifyingHost (0);
        render (*plugin, 1, blockSize);
        const int sameValue = parameterByte (save (*plugin));
        publish();
        const int sameAfterTimer = parameterByte (save (*plugin));
        std::printf ("NRPN host return to zero: immediate %d published %d\n", sameValue, sameAfterTimer);
        check (sameValue == 0 && sameAfterTimer == 0, "host point returning to underlying value supersedes NRPN");

        auto audition = [&]
        {
            juce::MidiBuffer release;
            for (int note : { 48, 55, 60, 64 })
                release.addEvent (juce::MidiMessage::noteOff (1, note), 0);
            render (*plugin, 200, blockSize, release);
            render (*plugin, 40, blockSize, chord);
            return render (*plugin, 20, blockSize);
        };
        recall (*plugin, closed);
        render (*plugin, 1, blockSize);
        sendCutoff (*plugin, 127);  // The host tree still contains the older project's zero.
        const auto beforeRestore = audition();
        recall (*plugin, closed);
        publish();
        const auto afterRestore = audition();
        std::printf ("NRPN same-tree restore: before RMS %.9g after %.9g reference closed %.9g\n",
                     beforeRestore.rms, afterRestore.rms, liveClosed.rms);
        check (beforeRestore.finite && afterRestore.finite && afterRestore.rms > 0
               && beforeRestore.rms > 2 * afterRestore.rms && parameterByte (save (*plugin)) == 0,
               "older project clears pending NRPN in both engine and saved state when host tree already matches");

        // Change the mode of this same VST3 as a host starting a bounce would.
        // A matching release/prepare pair forces setupProcessing(kOffline).
        sendCutoff (*plugin, 127);
        plugin->releaseResources();
        plugin->setNonRealtime (true);
        plugin->setPlayConfigDetails (0, 2, rate, blockSize);
        plugin->prepareToPlay (rate, blockSize);
        const auto offlineAudio = audition();
        const int inherited = parameterByte (save (*plugin));
        sendCutoff (*plugin, 101);
        const int duringBounce = parameterByte (save (*plugin));
        plugin->releaseResources(); // setProcessing(false) commits the prepared image.
        publish();
        const int afterBounce = parameterByte (save (*plugin));
        std::printf ("NRPN prepared offline: inherited %d RMS %.9g edited %d committed %d\n",
                     inherited, offlineAudio.rms, duringBounce, afterBounce);
        check (plugin->isNonRealtime() && inherited == 127 && offlineAudio.finite
               && offlineAudio.rms > 2 * liveClosed.rms, "prepared bounce inherits unpublished realtime cutoff and audio");
        check (duringBounce == 101 && afterBounce == 101,
               "later offline NRPN supersedes live edit both during and after the bounce");

        // An active VST3 with stopped transport still accepts controller-only
        // edits for other controls. After deactivation the previously exported
        // cutoff value is also a legitimate controller edit in its own right.
        plugin->setNonRealtime (false);
        plugin->prepareToPlay (rate, blockSize);
        sendCutoff (*plugin, 127);
        const auto lastMidi = save (*plugin); // flush the host's pending controller sync
        auto* resonance = findParameter (*plugin, "P1 Reso");
        check (resonance != nullptr, "unrelated host resonance parameter available");
        if (! resonance) return 1;
        const int nextResonance = parameterByte (lastMidi, "filter_resonance") == 63 ? 0 : 63;
        resonance->setValueNotifyingHost (nextResonance / 63.f);
        const int activeResonance = parameterByte (save (*plugin), "filter_resonance");
        check (activeResonance == nextResonance, "active unrelated controller-only edit saves before another callback");

        cutoff->setValueNotifyingHost (43.f / 127);
        render (*plugin, 1, blockSize);
        const int activeCutoff = parameterByte (save (*plugin));
        plugin->releaseResources();  // the hosted VST3 receives setProcessing(false)
        cutoff->setValueNotifyingHost (1.0f); // return to the last NRPN's 127
        const int inactiveCutoff = parameterByte (save (*plugin));
        std::printf ("NRPN controller-only save: active resonance %d/%d inactive cutoff %d -> %d\n",
                     activeResonance, nextResonance, activeCutoff, inactiveCutoff);
        check (activeCutoff == 43 && inactiveCutoff == 127,
               "inactive controller-only edit of previously exported cutoff saves before another callback");
        std::printf ("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
        return failures ? 1 : 0;
    }

    if (argc >= 3 && juce::String (argv[2]) == "--state-footer")
    {
        // The hosted JUCE parameter cache can lag the component after a
        // state restore. Read the actual serialized component instead.
        constexpr char magic[] = "JUCEPrivateData";
        constexpr size_t footer = sizeof (juce::uint64) + sizeof (magic) - 1;
        struct State
        {
            juce::MemoryBlock component;
            juce::ValueTree payload, privateData;
            size_t payloadBytes = 0;
        };
        const auto readComponent = [&] (const juce::MemoryBlock& bytes)
        {
            State result;
            auto xml = juce::AudioProcessor::getXmlFromBinary (bytes.getData(), (int) bytes.getSize());
            auto* node = xml ? xml->getChildByName ("IComponent") : nullptr;
            if (! node || ! result.component.fromBase64Encoding (node->getAllSubText()))
                return result;
            const auto size = result.component.getSize();
            const auto* raw = static_cast<const char*> (result.component.getData());
            if (size <= footer + sizeof (juce::uint64)
                || std::memcmp (raw + size - sizeof (magic) + 1, magic, sizeof (magic) - 1) != 0)
                return result;
            const auto length = juce::ByteOrder::littleEndianInt64 (raw + size - footer);
            if (length == 0 || length > size - footer - sizeof (juce::uint64))
                return result;
            result.payloadBytes = size - footer - (size_t) length - sizeof (juce::uint64);
            if (juce::ByteOrder::littleEndianInt64 (raw + result.payloadBytes) != 0)
                return result;
            auto inner = juce::AudioProcessor::getXmlFromBinary (raw, (int) result.payloadBytes);
            if (inner)
                result.payload = juce::ValueTree::fromXml (*inner);
            result.privateData = juce::ValueTree::readFromData (
                raw + result.payloadBytes + sizeof (juce::uint64), (size_t) length);
            return result;
        };
        const auto capture = [&]
        {
            juce::MemoryBlock bytes;
            plugin->getStateInformation (bytes);
            return readComponent (bytes);
        };
        const auto wrapComponent = [] (const juce::MemoryBlock& component)
        {
            juce::XmlElement xml ("VST3PluginState");
            xml.createNewChildElement ("IComponent")->addTextElement (component.toBase64Encoding());
            juce::MemoryBlock bytes;
            juce::AudioProcessor::copyXmlToBinary (xml, bytes);
            return bytes;
        };
        const auto restore = [&] (const juce::MemoryBlock& component)
        {
            auto bytes = wrapComponent (component);
            plugin->setStateInformation (bytes.getData(), (int) bytes.getSize());
        };
        const auto initial = capture();
        const auto valid = [] (const State& state)
        {
            return state.payload.getChildWithProperty ("id", "filter_cutoff").hasProperty ("value")
                && state.privateData.hasType ("JUCEPrivateData")
                && state.privateData.hasProperty ("Bypass");
        };
        check (valid (initial), "state footer: decode actual component parameter and bypass");
        if (! valid (initial)) return 1;
        const auto fixture = [&] (int cutoff, bool bypass)
        {
            auto payload = initial.payload.createCopy();
            payload.getChildWithProperty ("id", "filter_cutoff").setProperty ("value", cutoff, nullptr);
            juce::MemoryBlock pcm;
            juce::AudioProcessor::copyXmlToBinary (*payload.createXml(), pcm);
            auto privateData = initial.privateData.createCopy();
            privateData.setProperty ("Bypass", bypass, nullptr);
            juce::MemoryOutputStream stream;
            stream.write (pcm.getData(), pcm.getSize());
            stream.writeInt64 (0);
            const auto start = stream.getDataSize();
            privateData.writeToStream (stream);
            stream.writeInt64 ((juce::int64) (stream.getDataSize() - start));
            stream.write (magic, sizeof (magic) - 1);
            return stream.getMemoryBlock();
        };
        const auto expect = [&] (int cutoff, bool bypass, const juce::String& message)
        {
            const auto state = capture();
            const bool readable = valid (state);
            const auto value = state.payload.getChildWithProperty ("id", "filter_cutoff").getProperty ("value");
            const int actual = readable ? (int) value : -1;
            const bool actualBypass = readable && (bool) state.privateData.getProperty ("Bypass");
            std::printf ("      component cutoff %d (expected %d), bypass %d (expected %d)\n",
                         actual, cutoff, (int) actualBypass, (int) bypass);
            check (readable && actual == cutoff && actualBypass == bypass, message);
            return readable && actual == cutoff && actualBypass == bypass;
        };
        const auto saved = fixture (17, true);
        const auto live = fixture (97, false);
        // Prove both distinct states are valid through the real VST3 host
        // wrapper before attempting corruption. No parameter cache oracle.
        restore (saved);
        const bool savedOk = expect (17, true, "valid saved component state restores");
        restore (live);
        const bool liveOk = expect (97, false, "valid live component state restores");
        if (! savedOk || ! liveOk) return 1;

        for (bool corruptSeparator : { false, true })
        {
            restore (live);
            auto malformed = saved;
            auto* raw = static_cast<char*> (malformed.getData());
            const auto size = malformed.getSize();
            const auto length = juce::ByteOrder::littleEndianInt64 (raw + size - footer);
            if (corruptSeparator)
                raw[size - footer - (size_t) length - sizeof (juce::uint64)] = 1;
            else
            {
                const auto wrongLength = juce::ByteOrder::swapIfBigEndian ((juce::uint64) size);
                std::memcpy (raw + size - footer, &wrongLength, sizeof (wrongLength));
            }
            restore (malformed);
            expect (97, false, corruptSeparator ? "invalid footer separator leaves component unchanged"
                                               : "invalid footer length leaves component unchanged");
            check (render (*plugin, 2, blockSize).finite, "audio remains finite");
        }
        // Preserve a well-formed outer length and separator, but replace
        // the private bytes with a noncanonical tree. Reject before touching
        // either the bypass field or the otherwise valid processor payload.
        const auto replacePrivate = [&] (const juce::MemoryBlock& bytes)
        {
            const auto* raw = static_cast<const char*> (saved.getData());
            const auto length = juce::ByteOrder::littleEndianInt64 (raw + saved.getSize() - footer);
            juce::MemoryOutputStream stream;
            stream.write (saved.getData(), saved.getSize() - footer - (size_t) length);
            stream.write (bytes.getData(), bytes.getSize());
            stream.writeInt64 ((juce::int64) bytes.getSize());
            stream.write (magic, sizeof (magic) - 1);
            return stream.getMemoryBlock();
        };
        for (int kind = 0; kind < 5; ++kind)
        {
            juce::ValueTree privateData (kind == 0 ? "Unexpected" : "JUCEPrivateData");
            privateData.setProperty ("Bypass", kind == 1 ? juce::var (1) : juce::var (true), nullptr);
            if (kind == 2) privateData.setProperty ("Unexpected", true, nullptr);
            if (kind == 3) privateData.appendChild (juce::ValueTree ("Child"), nullptr);
            juce::MemoryOutputStream encoded;
            privateData.writeToStream (encoded);
            if (kind == 4) encoded.writeByte (0);
            restore (live);
            restore (replacePrivate (encoded.getMemoryBlock()));
            expect (97, false, "noncanonical private state leaves component unchanged " + juce::String (kind));
            check (render (*plugin, 2, blockSize).finite, "audio remains finite after rejected private data");
        }
        restore (saved);
        expect (17, true, "valid component including bypass restores after rejected state");
        plugin->releaseResources();
        return failures ? 1 : 0;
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


    // Production module regression: host parameter changes must not drop the
    // note-off for a key that was admitted before the raga changed.
    if (argc >= 3 && juce::String (argv[2]) == "--raga-check")
    {
        auto* raga = findParameter (*plugin, "P1 Raga");
        auto* cutoff = findParameter (*plugin, "P1 Cutoff");
        check (raga && cutoff, "raga and cutoff host parameters exist");
        if (!raga || !cutoff) return 1;
        if (auto* extras = findParameter (*plugin, "Extras"))
            extras->setValueNotifyingHost (0.0f);
        cutoff->setValueNotifyingHost (1.0f);
        for (int v = 1; v <= 6; ++v)
        {
            auto* owner = findParameter (*plugin, "Voice " + juce::String (v) + " Part");
            check (owner != nullptr, "voice routing parameter exists");
            if (owner) owner->setValueNotifyingHost (owner->getValueForText (v == 1 ? "part 1" : "off"));
        }
        auto event = [&] (const juce::MidiMessage& message, int blocks)
        {
            juce::MidiBuffer midi;
            midi.addEvent (message, 0);
            return render (*plugin, blocks, blockSize, midi);
        };
        for (bool sustain : {false, true})
        {
            raga->setValueNotifyingHost (0.0f);
            render (*plugin, 10, blockSize);
            if (sustain) event (juce::MidiMessage::controllerEvent (1, 64, 127), 1);
            auto start = event (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 100), 40);
            check (start.finite && start.rms > 0.001, "equal temperament admits D");
            const float bhairav = 6.0f / 31.0f;
            raga->setValueNotifyingHost (bhairav);
            auto held = render (*plugin, 20, blockSize);
            std::printf ("RAGA HOST sustain=%d selection=%s held rms=%.8f\n",
                         (int) sustain, raga->getCurrentValueAsText().toRawUTF8(), held.rms);
            check (held.finite && held.rms > 0.001, "raga edit preserves already sounding D");
            event (juce::MidiMessage::noteOff (1, 62), 20);
            if (sustain)
            {
                auto pedalHeld = render (*plugin, 20, blockSize);
                check (pedalHeld.finite && pedalHeld.rms > 0.001, "sustain keeps excluded D sounding until pedal-up");
                event (juce::MidiMessage::controllerEvent (1, 64, 0), 1);
            }
            render (*plugin, 200, blockSize);
            auto tail = render (*plugin, 20, blockSize);
            check (tail.finite && tail.peak < 0.001, juce::String::formatted (
                "raga transition releases D (sustain=%d, tail peak %.8f)", (int) sustain, tail.peak));
            auto rejected = event (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 100), 40);
            check (rejected.finite && rejected.peak < 0.001, "Bhairav rejects a new D");
            event (juce::MidiMessage::noteOff (1, 62), 1);
            auto accepted = event (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 40);
            check (accepted.finite && accepted.rms > 0.001, "Bhairav admits C");
            event (juce::MidiMessage::noteOff (1, 60), 200);
            auto finalTail = render (*plugin, 20, blockSize);
            check (finalTail.finite && finalTail.peak < 0.001, "C releases normally");
        }
        plugin->releaseResources();
        plugin.reset();
        std::printf ("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
        return failures ? 1 : 0;
    }

    // Optional acceptance test for the offline MIDI delivery architecture.
    // Both runs use the same host render mode, saved state and event timeline;
    // only the opportunity to dispatch message-thread work differs.
    if (argc >= 3 && juce::String (argv[2]) == "--offline-program-check")
    {
        auto pump = [] {
            for (int i=0; i<30; ++i)
            {
               #if JUCE_WINDOWS
                MSG msg;
                while (PeekMessage (&msg, nullptr, 0, 0, PM_REMOVE))
                {
                    TranslateMessage (&msg);
                    DispatchMessage (&msg);
                }
                juce::Thread::sleep (10);
               #else
                // Elsewhere the plug-in's message thread is driven through the
                // host's run loop (VST3 IRunLoop): dispatch it like a host does.
                juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
               #endif
                juce::Timer::callPendingTimersSynchronously();
            }
        };
        auto componentState = [] (juce::AudioPluginInstance& p) {
            juce::MemoryBlock outerBytes, innerBytes;
            p.getStateInformation (outerBytes);
            auto outer = juce::AudioProcessor::getXmlFromBinary (outerBytes.getData(), (int)outerBytes.getSize());
            if (outer)
                if (auto* component = outer->getChildByName ("IComponent"))
                    innerBytes.fromBase64Encoding (component->getAllSubText());
            auto inner = juce::AudioProcessor::getXmlFromBinary (innerBytes.getData(), (int)innerBytes.getSize());
            return inner ? juce::ValueTree::fromXml (*inner) : juce::ValueTree();
        };
        juce::MemoryBlock initial;
        auto set = [&](const juce::String& name,float value) {
            auto* p=findParameter(*plugin,name);
            check(p!=nullptr,name+" exists");
            if(p) p->setValueNotifyingHost(value);
        };
        set("Extras",0);
        set("P1 Cutoff",1);
        set("P1 Noise",.5f);
        for(int v=1;v<=6;++v) set("Voice "+juce::String(v)+" Part",1.f/6);
        plugin->getStateInformation(initial);
        struct Run {
            std::vector<float> samples;
            bool loaded=false, finite=true, ready=false;
            double energy=0;
        };
        for(double fs : {44100.,48000.,96000.})
        for(bool root : {false,true})
        {
            auto run = [&](bool dispatch) {
                Run result;
                auto p=formats.createPluginInstance(description,fs,512,error);
                if(!p) return result;
                p->setStateInformation(initial.getData(),(int)initial.getSize());
                p->setNonRealtime(true);
                p->setPlayConfigDetails(0,2,fs,512);
                p->prepareToPlay(fs,512);
                result.ready=p->isNonRealtime();
                constexpr int blocks=48, change=8;
                result.samples.reserve(blocks*512*2);
                for(int i=0;i<blocks;++i)
                {
                    juce::AudioBuffer<float> audio(2,512);
                    audio.clear();
                    juce::MidiBuffer midi;
                    if(i==0) midi.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
                    if(i==change)
                    {
                        midi.addEvent(juce::MidiMessage::noteOff(1,60),0);
                        if(root) p->setCurrentProgram(7);
                        else
                        {
                            midi.addEvent(juce::MidiMessage::controllerEvent(1,0,0),0);
                            midi.addEvent(juce::MidiMessage::programChange(1,7),17);
                        }
                    }
                    if(i==change+1) midi.addEvent(juce::MidiMessage::noteOn(1,64,(juce::uint8)100),0);
                    if(i==40) midi.addEvent(juce::MidiMessage::noteOff(1,64),0);
                    p->processBlock(audio,midi);
                    for(int c=0;c<2;++c)for(int j=0;j<512;++j)
                    {
                        const auto x=audio.getSample(c,j);
                        result.finite &= std::isfinite(x);
                        result.energy+=double(x)*x;
                        result.samples.push_back(x);
                    }
                    if(dispatch && i==change) pump();
                }
                const auto state=componentState(*p);
                const auto cutoff=state.getChildWithProperty("id","filter_cutoff");
                result.loaded=state.isValid() && cutoff.isValid()
                    && (float)cutoff.getProperty("value")==0.f
                    && state.getChildWithName("Presets").getChildWithProperty("index",0)
                            .getProperty("file").toString().endsWithIgnoreCase("007.PRO");
                std::printf("OFFLINE STATE %s %s: file %s cutoff %.9g selector %d\n",
                            root?"root":"MIDI", dispatch?"dispatch":"fast",
                            state.getChildWithName("Presets").getChildWithProperty("index",0)
                                .getProperty("file").toString().toRawUTF8(),
                            cutoff.isValid()?double((float)cutoff.getProperty("value")):-1.,
                            p->getCurrentProgram());
                // Destroy before the other run, so the message pump cannot
                // deliver requests to both test instances simultaneously.
                p->releaseResources();
                p.reset();
                return result;
            };
            const auto dispatched=run(true), accelerated=run(false);
            double maxError=0, prefixError=0;
            const auto count=(std::min)(dispatched.samples.size(),accelerated.samples.size());
            for(size_t i=0;i<count;++i)
            {
                const double delta=std::abs(double(dispatched.samples[i])-accelerated.samples[i]);
                maxError=juce::jmax(maxError,delta);
                if(i<8u*512u*2u) prefixError=juce::jmax(prefixError,delta);
            }
            std::printf("OFFLINE PROGRAM %.0fHz %s: dispatched %d fast %d samples %lld energies %.9g %.9g prefix %.9g max %.9g\n",
                        fs,root?"root":"MIDI",(int)dispatched.loaded,(int)accelerated.loaded,
                        (long long)count,dispatched.energy,accelerated.energy,prefixError,maxError);
            check(dispatched.ready && accelerated.ready && dispatched.finite && accelerated.finite
                && dispatched.energy>1e-5 && accelerated.energy>1e-5
                && count==48u*512u*2u && dispatched.samples.size()==accelerated.samples.size()
                && prefixError==0 && maxError==0 && dispatched.loaded && accelerated.loaded,
                "offline program delivery independent of message-thread dispatch");
        }
        plugin->releaseResources();
        plugin.reset();
        std::printf("%s (%d failures)\n",failures?"FAILED":"OK",failures);
        return failures?1:0;
    }

    if (argc >= 3 && juce::String (argv[2]) == "--offline-check")
    {
        struct Head : juce::AudioPlayHead
        {
            double bpm = 120, ppq = 0;
            juce::int64 sample = 0;
            bool playing = true, looping = true;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo p;
                p.setBpm(bpm);p.setPpqPosition(ppq);p.setTimeInSamples(sample);
                p.setIsPlaying(playing);p.setIsLooping(looping);
                p.setLoopPoints(LoopPoints{0,4});
                return p;
            }
        };
        bool all = true;
        for (double fs : {44100.,48000.,96000.})
        {
            auto online = formats.createPluginInstance(description,fs,512,error);
            auto offline = formats.createPluginInstance(description,fs,512,error);
            if(!online || !offline){check(false,"offline test instantiation");return 1;}
            Head h1,h2;
            online->setPlayHead(&h1);offline->setPlayHead(&h2);
            auto setup = [&](juce::AudioPluginInstance& p, bool nonRealtime) {
                p.setNonRealtime(nonRealtime);
                p.setPlayConfigDetails(0,2,fs,512);
                p.prepareToPlay(fs,512);
            };
            setup(*online,false);
            auto set=[&](const juce::String& name,float value){
                auto* p=findParameter(*online,name);
                check(p!=nullptr,name+" exists");
                if(p)p->setValueNotifyingHost(value);
            };
            set("Extras",0);
            set("P1 Arp/Seq Mode",1);
            set("P1 Arp/Seq Step",10.f/14);
            set("P1 Pattern Length",3.f/31);
            for(int n=1;n<=4;++n){
                set("P1 Pattern Note "+juce::String(n),(48.f+5*n)/127);
                set("P1 Pattern Velocity "+juce::String(n),100.f/127);
                set("P1 Pattern Gate "+juce::String(n),1);
            }
            set("P1 Cutoff",.8f);
            for(int v=1;v<=6;++v)set("Voice "+juce::String(v)+" Part",1.f/6);
            juce::MemoryBlock saved;online->getStateInformation(saved);
            offline->setStateInformation(saved.getData(),(int)saved.getSize());
            setup(*offline,true);
            check(!online->isNonRealtime() && offline->isNonRealtime(),"host render mode set");
            double energy=0,maxError=0,tailPeak=0;
            bool finite=true;
            int loops=0,tempoChanges=0;
            int64_t total=0;
            for(int i=0;i<640;++i){
                const int n=(i%3==0)?64:512;
                if(i==100 || i==220 || i==360){h1.bpm=i==100?87:i==220?163:119; ++tempoChanges;}
                if(i==180 || i==320){h1.ppq=0;h1.sample=0;++loops;}
                if(i==420){h1.playing=false;h1.looping=false;}
                h2=h1;
                juce::MidiBuffer midi;
                if(i==0||i==180||i==320) midi.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
                if(i==419)midi.addEvent(juce::MidiMessage::noteOff(1,60),0);
                auto otherMidi=midi;
                juce::AudioBuffer<float> a(2,n),b(2,n);
                a.clear();b.clear();
                online->processBlock(a,midi);offline->processBlock(b,otherMidi);
                for(int c=0;c<2;++c)for(int j=0;j<n;++j){
                    const float x=a.getSample(c,j),y=b.getSample(c,j);
                    finite &= std::isfinite(x)&&std::isfinite(y);
                    energy+=double(x)*x;maxError=juce::jmax(maxError,double(std::abs(x-y)));
                    if(i>600)tailPeak=juce::jmax(tailPeak,double(std::abs(x)));
                }
                if(h1.playing){h1.sample+=n;h1.ppq+=n*h1.bpm/(60*fs);}
                total+=2*n;
            }
            std::printf("OFFLINE %.0fHz: %lld sample values, %d tempo changes, %d loops, energy %.9g, max error %.9g, tail %.9g\n",
                        fs,(long long)total,tempoChanges,loops,energy,maxError,tailPeak);
            const bool ok=finite&&energy>1e-5&&maxError==0&&tailPeak<1e-3;
            all &= ok;
            check(ok,"offline and realtime render identical with tempo changes/loops");
            online->releaseResources();offline->releaseResources();
            online->setPlayHead(nullptr);offline->setPlayHead(nullptr);
        }
        plugin->releaseResources();plugin.reset();
        std::printf("%s (%d failures)\n",failures?"FAILED":"OK",failures);
        return all && !failures ? 0 : 1;
    }


    // Like pluginval's "Fuzz parameters" test, exercise the hosted VST3
    // parameter value and text callbacks on a worker while the main message
    // thread dispatches the host's pending controller/timer work. Destroy
    // each instance on the main thread immediately afterwards, then pump
    // again to expose stale callbacks. This is a focused lifecycle regression,
    // not a substitute for the full pluginval validation sequence.
    if (argc >= 3 && juce::String (argv[2]) == "--parameter-fuzz-teardown")
    {
        auto pump = [] {
           #if JUCE_WINDOWS
            MSG msg;
            while (PeekMessage (&msg, nullptr, 0, 0, PM_REMOVE))
            {
                TranslateMessage (&msg);
                DispatchMessage (&msg);
            }
            juce::Thread::sleep (1);
           #else
            juce::MessageManager::getInstance()->runDispatchLoopUntil (2);
           #endif
        };
        constexpr int repeats = 6;
        constexpr juce::int64 seed = 0x6492314; // archived Linux pluginval failure
        for (int repeat = 0; repeat < repeats; ++repeat)
        {
            auto p = repeat == 0 ? std::move (plugin)
                                 : formats.createPluginInstance (description, rate, blockSize, error);
            if (p == nullptr)
            {
                check (false, "fuzz teardown instance " + juce::String (repeat + 1) + " (" + error + ")");
                break;
            }
            if (repeat != 0)
            {
                p->setPlayConfigDetails (0, 2, rate, blockSize);
                p->prepareToPlay (rate, blockSize);
            }

            // One silent block establishes normal host/processor state;
            // don't process audio concurrently with the text/parameter fuzz.
            check (render (*p, 1, blockSize).finite, "fuzz teardown initial block is finite");
            std::atomic<bool> done { false };
            int calls = 0, parameters = 0, programCalls = 0;
            bool finite = true;
            auto* const bypass = p->getBypassParameter();
            std::thread fuzz ([&] {
                for (auto* parameter : p->getParameters())
                {
                    if (! parameter->isAutomatable() || parameter == bypass)
                        continue;
                    ++parameters;
                    const bool program = parameter->getName (64) == "Program";
                    // pluginval obtains a copy of its seeded Random for each
                    // parameter. Vary the seed across independent instances.
                    juce::Random random (seed + repeat);
                    for (int i = 0; i < 5; ++i)
                    {
                        const float value = random.nextFloat();
                        parameter->setValue (value);
                        const float actual = parameter->getValue();
                        const auto currentText = parameter->getCurrentValueAsText();
                        const auto text = parameter->getText (value, 1024);
                        const float fromText = parameter->getValueForText (text);
                        juce::ignoreUnused (currentText);
                        // Discrete text quantisation is allowed; no exact
                        // float round-trip equality is assumed.
                        finite &= std::isfinite (actual) && std::isfinite (fromText);
                        ++calls;
                        if (program) ++programCalls;
                    }
                }
                done.store (true, std::memory_order_release);
            });
            while (! done.load (std::memory_order_acquire))
                pump();
            fuzz.join();

            // No more parameter access after joining; release/destroy on
            // the message thread without first draining all pending updates.
            p->releaseResources();
            p.reset();
            const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds (30);
            while (std::chrono::steady_clock::now() < until)
                pump();
            std::printf ("      fuzz teardown %d/%d: %d parameters, %d value/text sequences, %d Program sequences\n",
                         repeat + 1, repeats, parameters, calls, programCalls);
            check (parameters > 100 && calls == 5 * parameters && programCalls == 5 && finite,
                   "VST3 parameter fuzz and immediate unload " + juce::String (repeat + 1));
        }
        std::printf ("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
        return failures ? 1 : 0;
    }

    if (argc >= 3 && juce::String (argv[2]) == "--release-stress")
    {
        // Release stress: every host rate from 44.1 to 192 kHz and every
        // power-of-two buffer from 16 to 2048 (plus odd host splits), all six
        // voices on all six parts at full polyphony across every filter card,
        // extreme automation of every parameter, state save/restore into a
        // fresh instance, and load/unload cycles. Output must stay finite and
        // bounded, and fall silent after all notes off.
        // Optional argv[3]: seconds-ish scale (1 = quick; CI uses 3).
        const int scale = argc >= 4 ? juce::jmax (1, juce::String (argv[3]).getIntValue()) : 1;
        juce::Random random (20261206);
        plugin->releaseResources();
        plugin.reset();
        const double rates[] = { 44100., 48000., 88200., 96000., 176400., 192000. };
        const int sizes[] = { 16, 32, 64, 128, 256, 512, 1024, 2048 };
        auto setByName = [] (juce::AudioPluginInstance& p, const juce::String& name, float v)
        {
            if (auto* q = findParameter (p, name)) q->setValueNotifyingHost (v);
        };
        int cases = 0;
        for (double fs : rates)
            for (int bs : sizes)
            {
                auto p = formats.createPluginInstance (description, fs, bs, error);
                if (p == nullptr) { check (false, "instantiate at " + juce::String (fs) + "/" + juce::String (bs) + " (" + error + ")"); continue; }
                p->setPlayConfigDetails (0, 2, fs, bs);
                p->prepareToPlay (fs, bs);
                // Voices spread over the six parts, cards cycling SVF, 4P, SMR4, SMR4 2-pole.
                for (int v = 1; v <= 6; ++v)
                {
                    setByName (*p, "Voice " + juce::String (v) + " Part", (float) v / 6.f);
                    setByName (*p, "Voice " + juce::String (v) + " Filter Card", (float) ((v + cases) % 4) / 3.f);
                }
                for (int part = 1; part <= 6; ++part)
                {
                    setByName (*p, "P" + juce::String (part) + " Cutoff", 1.f);
                    setByName (*p, "P" + juce::String (part) + " Resonance", 1.f);
                }
                auto& params = p->getParameters();
                juce::AudioBuffer<float> buffer (juce::jmax (2, p->getTotalNumOutputChannels()), bs);
                const int blocks = juce::jmax (8, (int) (fs * 0.5 * scale / bs));
                bool finite = true;
                double peak = 0;
                for (int b = 0; b < blocks; ++b)
                {
                    juce::MidiBuffer midi;
                    if (b % 16 == 0)
                        for (int ch = 1; ch <= 6; ++ch)
                            for (int n = 0; n < 8; ++n)
                                midi.addEvent (juce::MidiMessage::noteOn (ch, 24 + random.nextInt (90), (juce::uint8) (1 + random.nextInt (127))),
                                               random.nextInt (bs));
                    if (b % 16 == 12)
                        for (int ch = 1; ch <= 6; ++ch)
                            midi.addEvent (juce::MidiMessage::pitchWheel (ch, random.nextBool() ? 0 : 16383), random.nextInt (bs));
                    // Extreme automation: a few parameters jump to 0 or 1 every
                    // block (cards, voice routing and the extras master kept
                    // out, so the voices keep sounding and the routing stays).
                    for (int k = 0; k < 6 && params.size() > 0; ++k)
                    {
                        auto* q = params[random.nextInt (params.size())];
                        const auto name = q->getName (64);
                        if (name.contains ("Card") || name.contains ("Part") || name == "Extras" || name.contains ("Volume")
                            || name.contains ("Output") || name.contains ("Bypass") || name.contains ("Channel"))
                            continue;
                        q->setValueNotifyingHost (random.nextBool() ? 0.f : 1.f);
                    }
                    // Hosts split blocks: sometimes a short odd block.
                    const int n = (b % 5 == 4 && bs > 16) ? 1 + random.nextInt (bs - 1) : bs;
                    juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), n);
                    view.clear();
                    p->processBlock (view, midi);
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < n; ++i)
                        {
                            const float x = view.getSample (c, i);
                            finite &= std::isfinite (x);
                            peak = juce::jmax (peak, (double) std::abs (x));
                        }
                }
                // State round trip into a fresh instance, then all notes off and release.
                juce::MemoryBlock state;
                p->getStateInformation (state);
                auto q = formats.createPluginInstance (description, fs, bs, error);
                bool restored = q != nullptr;
                if (q != nullptr)
                {
                    q->setPlayConfigDetails (0, 2, fs, bs);
                    q->prepareToPlay (fs, bs);
                    q->setStateInformation (state.getData(), (int) state.getSize());
                    juce::MemoryBlock again;
                    q->getStateInformation (again);
                    juce::MemoryBlock third;
                    p->getStateInformation (third);
                    // Verify the restored instance, not just a second
                    // serialization of the original. Compare the component's
                    // persisted parameter image rather than host XML formatting.
                    const auto componentParameters = [] (const juce::MemoryBlock& bytes)
                    {
                        juce::MemoryBlock inner;
                        auto outer = juce::AudioProcessor::getXmlFromBinary (bytes.getData(), (int) bytes.getSize());
                        if (outer)
                            if (auto* node = outer->getChildByName ("IComponent"))
                                inner.fromBase64Encoding (node->getAllSubText());
                        auto xml = juce::AudioProcessor::getXmlFromBinary (inner.getData(), (int) inner.getSize());
                        return xml ? juce::ValueTree::fromXml (*xml) : juce::ValueTree();
                    };
                    const auto expected = componentParameters (state);
                    const auto recalled = componentParameters (again);
                    int compared = 0, recalledCount = 0;
                    restored = expected.isValid() && recalled.isValid() && third == state;
                    for (const auto& node : expected)
                        if (node.hasType ("PARAM"))
                        {
                            const auto other = recalled.getChildWithProperty ("id", node.getProperty ("id"));
                            restored &= other.isValid() && other.hasProperty ("value")
                                && std::abs ((float) node.getProperty ("value") - (float) other.getProperty ("value")) <= 1e-5f;
                            ++compared;
                        }
                    for (const auto& node : recalled)
                        if (node.hasType ("PARAM"))
                            ++recalledCount;
                    restored &= compared > 100 && compared == recalledCount;
                    q->releaseResources();
                }
                // Back to the default sound (as loading a project would:
                // the random automation may have left drones, a running
                // sequencer or a minute-long release), then all notes off.
                for (auto* r : params)
                    r->setValueNotifyingHost (r->getDefaultValue());
                double tail = 0;
                for (int b = 0; b < (int) (fs * 6 / bs) + 2; ++b)
                {
                    juce::MidiBuffer midi;
                    if (b == 0)
                        for (int ch = 1; ch <= 16; ++ch)
                        {
                            midi.addEvent (juce::MidiMessage::allNotesOff (ch), 0);
                            midi.addEvent (juce::MidiMessage::controllerEvent (ch, 64, 0), 0);
                        }
                    buffer.clear();
                    p->processBlock (buffer, midi);
                    if (b >= (int) (fs * 5 / bs))
                        for (int c = 0; c < 2; ++c)
                            tail = juce::jmax (tail, (double) buffer.getMagnitude (c, 0, bs));
                }
                p->releaseResources();
                const bool ok = finite && peak < 64.0 && restored && tail < 1e-3;
                if (! ok || bs == 512)
                    std::printf ("      %6.0f Hz / %4d: peak %.3f, tail %.6f, finite %d, state %d\n", fs, bs, peak, tail, (int) finite, (int) restored);
                check (ok, "release stress " + juce::String (fs, 0) + " Hz, " + juce::String (bs) + " samples");
                ++cases;
            }
        // Load/unload cycles: create, prepare, play, destroy.
        bool cycles = true;
        for (int i = 0; i < 40 * scale; ++i)
        {
            const double fs = rates[(size_t) i % 6];
            const int bs = sizes[(size_t) i % 8];
            auto p = formats.createPluginInstance (description, fs, bs, error);
            if (p == nullptr) { cycles = false; break; }
            p->setPlayConfigDetails (0, 2, fs, bs);
            p->prepareToPlay (fs, bs);
            juce::AudioBuffer<float> buffer (2, bs);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            p->processBlock (buffer, midi);
            p->releaseResources();
            p->prepareToPlay (rates[(size_t) (i + 3) % 6], bs);  // re-prepare at another rate, as hosts do
            buffer.clear();
            midi.clear();
            p->processBlock (buffer, midi);
            cycles &= std::isfinite (buffer.getMagnitude (0, 0, bs));
            p->releaseResources();
        }
        check (cycles, "load, prepare, re-prepare and unload cycles");
        std::printf ("%s (%d failure%s)\n", failures ? "FAILED" : "OK", failures, failures == 1 ? "" : "s");
        return failures ? 1 : 0;
    }

    if (argc >= 3 && juce::String (argv[2]) == "--instance-stress")
    {
        // Actual VST3 instances, independent audio workers, and deterministic
        // migration between persistent threads at quiescent block boundaries.
        // Project recall is done only while the workers are idle.
        bool all = true;
        for (double fs : {44100., 48000., 96000.})
        {
            auto reference = formats.createPluginInstance(description, fs, 512, error);
            auto migrating = formats.createPluginInstance(description, fs, 512, error);
            auto distractor = formats.createPluginInstance(description, fs, 512, error);
            if (!reference || !migrating || !distractor)
            {
                check(false, "stress instances created");
                return 1;
            }
            auto configure = [&](juce::AudioPluginInstance& p)
            {
                p.setPlayConfigDetails(0, 2, fs, 512);
                p.prepareToPlay(fs, 512);
                auto set = [&](const juce::String& name, float value)
                {
                    auto* param = findParameter(p, name);
                    check(param != nullptr, name + " exists");
                    if (param) param->setValueNotifyingHost(value);
                };
                set("Extras", 0);
                set("P1 Noise", 1);
                set("P1 Cutoff", .9f);
                for (int v = 1; v <= 6; ++v)
                    set("Voice " + juce::String(v) + " Part", 1.f / 6);
            };
            configure(*reference);
            configure(*migrating);
            configure(*distractor);
            juce::MemoryBlock states[2];
            reference->getStateInformation(states[0]);
            auto* cutoff = findParameter(*reference, "P1 Cutoff");
            if (!cutoff) return 1;
            cutoff->setValueNotifyingHost(.45f);
            reference->getStateInformation(states[1]);
            auto restore = [&](juce::AudioPluginInstance& p, int s)
            {
                p.setStateInformation(states[s].getData(), (int) states[s].getSize());
            };
            restore(*reference, 0);
            restore(*migrating, 0);
            constexpr int epochs = 256, blocksPerEpoch = 16;
            const std::array<int, 4> sizes {64, 127, 256, 512};
            auto chunk = [&](juce::AudioPluginInstance& p, int start, int count,
                             std::vector<float>* output)
            {
                if (output) output->clear();
                for (int i = start; i < start + count; ++i)
                {
                    const int n = sizes[(size_t) i % sizes.size()];
                    juce::AudioBuffer<float> audio(2, n);
                    audio.clear();
                    juce::MidiBuffer midi;
                    if (i % 24 == 0)
                        for (int note : {48, 55, 60})
                            midi.addEvent(juce::MidiMessage::noteOn(1, note, (juce::uint8) 100), 13);
                    if (i % 24 == 16)
                        for (int note : {48, 55, 60})
                            midi.addEvent(juce::MidiMessage::noteOff(1, note), 31);
                    p.processBlock(audio, midi);
                    if (output)
                        for (int c = 0; c < 2; ++c)
                            for (int j = 0; j < n; ++j)
                                output->push_back(audio.getSample(c, j));
                }
            };
            std::mutex mutex;
            std::condition_variable cv;
            int epoch = -1, finished = 0;
            bool stop = false;
            std::vector<float> expected, actual;
            expected.reserve(blocksPerEpoch * 1024);
            actual.reserve(blocksPerEpoch * 1024);
            auto worker = [&](int index)
            {
                int last = -1;
                for (;;)
                {
                    int e;
                    {
                        std::unique_lock<std::mutex> lock(mutex);
                        cv.wait(lock, [&] { return stop || epoch != last; });
                        if (stop) return;
                        e = epoch;
                    }
                    if ((e & 1) == index)
                        chunk(*migrating, e * blocksPerEpoch, blocksPerEpoch, &actual);
                    else
                        chunk(*distractor, e * blocksPerEpoch * 2, blocksPerEpoch * 2, nullptr);
                    {
                        std::lock_guard<std::mutex> lock(mutex);
                        last = e;
                        ++finished;
                    }
                    cv.notify_all();
                }
            };
            std::thread first(worker, 0), second(worker, 1);
            const bool distinct = first.get_id() != second.get_id()
                && first.get_id() != std::this_thread::get_id()
                && second.get_id() != std::this_thread::get_id();
            double energy = 0, maxError = 0;
            bool finite = true, sameSize = true;
            long long compared = 0;
            int recalls = 0;
            for (int e = 0; e < epochs; ++e)
            {
                if (e > 0 && e % 64 == 0)
                {
                    const int s = (e / 64) & 1;
                    restore(*reference, s);
                    restore(*migrating, s);
                    ++recalls;
                }
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    finished = 0;
                    epoch = e;
                }
                cv.notify_all();
                chunk(*reference, e * blocksPerEpoch, blocksPerEpoch, &expected);
                {
                    std::unique_lock<std::mutex> lock(mutex);
                    cv.wait(lock, [&] { return finished == 2; });
                }
                sameSize &= expected.size() == actual.size();
                const auto count = (std::min)(expected.size(), actual.size());
                for (size_t j = 0; j < count; ++j)
                {
                    const float x = expected[j], y = actual[j];
                    finite &= std::isfinite(x) && std::isfinite(y);
                    energy += double(x) * x;
                    maxError = juce::jmax(maxError, double(std::abs(x - y)));
                }
                compared += (long long) count;
            }
            {
                std::lock_guard<std::mutex> lock(mutex);
                stop = true;
            }
            cv.notify_all();
            first.join();
            second.join();
            const long long required = (long long) epochs * blocksPerEpoch / 4
                * 2 * (64 + 127 + 256 + 512);
            std::printf("STRESS %.0fHz: %lld sample values, %d thread migrations, %d recalls, energy %.9g, max error %.9g\n",
                        fs, compared, epochs - 1, recalls, energy, maxError);
            const bool ok = distinct && sameSize && compared == required
                && finite && energy > 1e-5 && maxError == 0;
            check(ok, "concurrent independent VST3s with alternating audio threads and quiescent project recalls");
            all &= ok;
            reference->releaseResources();
            migrating->releaseResources();
            distractor->releaseResources();
        }
        plugin->releaseResources();
        plugin.reset();
        std::printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
        return all && !failures ? 0 : 1;
    }

    if (argc >= 3 && juce::String (argv[2]) == "--instance-check")
    {
        auto second = formats.createPluginInstance(description, rate, blockSize, error);
        auto third = formats.createPluginInstance(description, rate, blockSize, error);
        if (!second || !third) { check(false,"instantiate two additional VST3s"); return 1; }
        auto configure = [&] (juce::AudioPluginInstance& p) {
            auto set = [&] (const juce::String& name, float value) {
                auto* param = findParameter(p,name);
                check(param != nullptr, name + " exists");
                if(param) param->setValueNotifyingHost(value);
            };
            p.setPlayConfigDetails(0,2,rate,blockSize);
            p.prepareToPlay(rate,blockSize);
            set("Extras",0);
            set("P1 Noise",1);
            set("P1 Cutoff",1);
            for(int v=1;v<=6;++v) set("Voice "+juce::String(v)+" Part",1.f/6);
        };
        configure(*plugin); configure(*second); configure(*third);
        // Exercise project recall with a deliberately different parameter.
        juce::MemoryBlock state;
        plugin->getStateInformation(state);
        if(auto* noise=findParameter(*second,"P1 Noise")) noise->setValueNotifyingHost(0);
        second->setStateInformation(state.getData(),(int)state.getSize());
        check(findParameter(*second,"P1 Noise") && findParameter(*second,"P1 Noise")->getValue()>.99f,
              "noise patch restored on independent instance");
        juce::AudioBuffer<float> a(2,blockSize),b(2,blockSize),c(2,blockSize);
        auto process=[&](juce::AudioPluginInstance& p,juce::AudioBuffer<float>& audio,int block) {
            audio.clear();juce::MidiBuffer midi;
            if(block%24==0) for(int n:{48,55,60})midi.addEvent(juce::MidiMessage::noteOn(1,n,(juce::uint8)100),13);
            if(block%24==16)for(int n:{48,55,60})midi.addEvent(juce::MidiMessage::noteOff(1,n),31);
            p.processBlock(audio,midi);
        };
        double energy=0,maxError=0;bool finite=true;
        for(int i=0;i<192;++i) {
            process(*plugin,a,i);
            process(*third,c,2*i);process(*third,c,2*i+1);
            process(*second,b,i);
            for(int ch=0;ch<2;++ch)for(int j=0;j<blockSize;++j) {
                auto x=a.getSample(ch,j),y=b.getSample(ch,j);
                finite &= std::isfinite(x)&&std::isfinite(y);
                energy+=double(x)*x;maxError=juce::jmax(maxError,double(std::abs(x-y)));
            }
        }
        std::printf("INSTANCE: 196608 stereo samples compared, energy %.9g, max error %.9g\n",energy,maxError);
        check(finite && energy>1e-5 && maxError==0,"actual VST3 noisy patch independent of another instance's render schedule");
        third->releaseResources();second->releaseResources();plugin->releaseResources();
        third.reset();second.reset();plugin.reset();
        std::printf("%s (%d failures)\n",failures?"FAILED":"OK",failures);
        return failures?1:0;
    }

    if (argc >= 3 && (juce::String (argv[2]) == "--src-check" || juce::String (argv[2]) == "--src-baseline"))
    {
        const bool baseline = juce::String (argv[2]) == "--src-baseline";
        juce::MemoryBlock original;
        plugin->getStateInformation (original);
        auto readInner = [&] {
            juce::MemoryBlock outerBytes, innerBytes;
            plugin->getStateInformation (outerBytes);
            auto outer = juce::AudioProcessor::getXmlFromBinary (outerBytes.getData(), (int) outerBytes.getSize());
            if (outer)
                if (auto* component = outer->getChildByName ("IComponent"))
                    innerBytes.fromBase64Encoding (component->getAllSubText());
            return juce::AudioProcessor::getXmlFromBinary (innerBytes.getData(), (int) innerBytes.getSize());
        };
        auto restoreAtQuality = [&] (int os) {
            auto outer = juce::AudioProcessor::getXmlFromBinary (original.getData(), (int) original.getSize());
            if (! outer) return false;
            auto* component = outer->getChildByName ("IComponent");
            juce::MemoryBlock bytes, state;
            if (! component || ! bytes.fromBase64Encoding (component->getAllSubText())) return false;
            auto inner = juce::AudioProcessor::getXmlFromBinary (bytes.getData(), (int) bytes.getSize());
            if (! inner) return false;
            inner->setAttribute ("oversampling", os);
            juce::AudioProcessor::copyXmlToBinary (*inner, bytes);
            component->deleteAllChildElements();
            component->addTextElement (bytes.toBase64Encoding());
            juce::AudioProcessor::copyXmlToBinary (*outer, state);
            plugin->setStateInformation (state.getData(), (int) state.getSize());
            return true;
        };
        for (int os : { 2, 4 })
            for (double host : { 44100.0, 48000.0, 96000.0 })
            {
                plugin->releaseResources();
                check (restoreAtQuality (os), "host project quality state applied");
                plugin->setPlayConfigDetails (0, 2, host, blockSize);
                plugin->prepareToPlay (host, blockSize);
                auto inner = readInner();
                check (inner && inner->getIntAttribute ("oversampling") == os, "host quality round-trip");
                const int expected = baseline ? (host == 96000.0 && os == 2 ? 22 : 18)
                    : host == 44100.0 ? 71 : host == 48000.0 ? 40 : os == 2 ? 55 : 44;
                check (plugin->getLatencySamples() == expected,
                       juce::String::formatted ("%dx %.0f Hz latency %d expected %d",
                                                os, host, plugin->getLatencySamples(), expected));
                if (auto* extras = findParameter (*plugin, "Extras")) extras->setValueNotifyingHost (0.0f);
                bool routing = true;
                for (int v = 1; v <= 6; ++v)
                {
                    auto* p = findParameter (*plugin, "Voice " + juce::String (v) + " Part");
                    if (! p) { routing = false; continue; }
                    p->setValueNotifyingHost (1.0f / 6.0f);
                }
                check (routing, "six voice routing parameters present");
                for (int card : { 0, 2, 3 })
                {
                    bool cards = true;
                    for (int v = 1; v <= 6; ++v)
                    {
                        auto* p = findParameter (*plugin, "Voice " + juce::String (v) + " Filter Card");
                        if (! p) { cards = false; continue; }
                        p->setValueNotifyingHost ((float) card / 3.0f);
                    }
                    juce::MidiBuffer midi;
                    midi.addEvent (juce::MidiMessage::allSoundOff (1), 0);
                    for (int note : { 48, 52, 55, 60, 64, 67 })
                        midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 1);
                    render (*plugin, 12, blockSize, midi);
                    // Inspect actual processor state after parameters crossed VST3.
                    auto state = readInner();
                    for (int v = 1; v <= 6; ++v)
                    {
                        const auto voice = "multi_voice" + juce::String (v);
                        const auto owner = state ? state->getChildByAttribute ("id", voice + "_part") : nullptr;
                        const auto type = state ? state->getChildByAttribute ("id", voice + "_card") : nullptr;
                        cards &= owner && type && owner->getDoubleAttribute ("value") == 1.0
                                 && type->getDoubleAttribute ("value") == card;
                    }
                    juce::AudioBuffer<float> buffer (2, blockSize);
                    std::vector<double> micros;
                    bool finite = true; double energy = 0;
                    for (int block = 0; block < 96; ++block)
                    {
                        juce::MidiBuffer empty;
                        buffer.clear();
                        const auto start = std::chrono::steady_clock::now();
                        plugin->processBlock (buffer, empty);
                        micros.push_back (std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - start).count());
                        for (int i = 0; i < blockSize; ++i)
                            for (int ch = 0; ch < 2; ++ch)
                            {
                                const float x = buffer.getSample (ch, i);
                                finite &= std::isfinite (x);
                                energy += double (x) * x;
                            }
                    }
                    std::sort (micros.begin(), micros.end());
                    const double rms = std::sqrt (energy / (2 * 96 * blockSize));
                    check (cards && finite && rms > 1e-6, "six-voice render and processor routing/card state");
                    std::printf ("SRC HOST %dx %.0fHz card%d latency%d median %.2fus p95 %.2fus rms %.6f\n",
                                 os, host, card, plugin->getLatencySamples(), micros[48], micros[91], rms);
                }
            }
        plugin->releaseResources();
        plugin->setStateInformation (original.getData(), (int) original.getSize());
        plugin.reset();
        std::printf ("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
        return failures ? 1 : 0;
    }

    if (argc >= 3 && juce::String (argv[2]) == "--program-check")
    {
        check (plugin->getNumPrograms() == 129, "VST3 exposes 128 numbered slots plus current setup");
        auto* cutoff = findParameter (*plugin, "P1 Cutoff");
        check (cutoff != nullptr, "VST3 cutoff parameter available");
        if (cutoff == nullptr) return 1;
        auto pump = [&] {
            for (int i = 0; i < 30; ++i)
            {
               #if JUCE_WINDOWS
                MSG msg;
                while (PeekMessage (&msg, nullptr, 0, 0, PM_REMOVE))
                {
                    TranslateMessage (&msg);
                    DispatchMessage (&msg);
                }
                juce::Thread::sleep (10);
               #else
                // Elsewhere the plug-in's message thread is driven through the
                // host's run loop (VST3 IRunLoop): dispatch it like a host does.
                juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
               #endif
                juce::Timer::callPendingTimersSynchronously();
                render (*plugin, 1, blockSize);
            }
        };
        juce::MemoryBlock original;
        plugin->getStateInformation (original);
        auto getProcessorState = [&] {
            juce::MemoryBlock actual, component;
            plugin->getStateInformation (actual);
            auto xml = juce::AudioProcessor::getXmlFromBinary (actual.getData(), (int) actual.getSize());
            if (xml != nullptr)
                if (auto* child = xml->getChildByName ("IComponent"))
                    component.fromBase64Encoding (child->getAllSubText());
            auto inner = juce::AudioProcessor::getXmlFromBinary (component.getData(), (int) component.getSize());
            return inner != nullptr ? juce::ValueTree::fromXml (*inner) : juce::ValueTree();
        };
        auto hasProgram = [] (const juce::ValueTree& state, int part, const char* file) {
            return state.isValid() && state.getChildWithName ("Presets").getChildWithProperty ("index", part)
                        .getProperty ("file").toString().endsWithIgnoreCase (file);
        };
        // Make the starting cutoff different from the known firmware value
        // in 007.PRO (zero), and inspect the processor's own serialized state.
        cutoff->setValueNotifyingHost (1.0f);
        render (*plugin, 1, blockSize);
        plugin->setCurrentProgram (7);
        pump();
        auto state = getProcessorState();
        auto stateCutoff = state.getChildWithProperty ("id", "filter_cutoff");
        check (hasProgram (state, 0, "007.PRO") && plugin->getCurrentProgram() == 7
               && stateCutoff.isValid() && (float) stateCutoff.getProperty ("value") == 0.0f
               && cutoff->getValue() < 1e-6f, "VST3 host selector loads exact factory identity and cutoff");
        auto send = [&] (std::initializer_list<juce::MidiMessage> messages) {
            juce::MidiBuffer midi;
            int offset = 0;
            for (const auto& message : messages) midi.addEvent (message, offset++);
            render (*plugin, 1, blockSize, midi);
            pump();
        };
        send ({ juce::MidiMessage::programChange (2, 11) });
        state = getProcessorState();
        check (hasProgram (state, 0, "007.PRO") && hasProgram (state, 1, "011.PRO"),
               "VST3 raw program change preserves channel routing");
        send ({ juce::MidiMessage::controllerEvent (3, 0, 127),
                juce::MidiMessage::programChange (1, 8) });
        state = getProcessorState();
        check (hasProgram (state, 0, "007.PRO"), "VST3 invalid bank leaves current program intact");
        send ({ juce::MidiMessage::controllerEvent (3, 0, 0),
                juce::MidiMessage::programChange (1, 8) });
        state = getProcessorState();
        check (hasProgram (state, 0, "008.PRO") && hasProgram (state, 1, "011.PRO"),
               "VST3 same-block bank and program messages use the new bank");
        // Root selector and bank CC at the same sample: mapped CCs must be
        // reconstructed before the root event even if queues are unordered.
        send ({ juce::MidiMessage::controllerEvent (3, 0, 127) });
        plugin->setCurrentProgram (9);
        juce::MidiBuffer selectBank;
        selectBank.addEvent (juce::MidiMessage::controllerEvent (3, 0, 0), 0);
        render (*plugin, 1, blockSize, selectBank);
        pump();
        check (hasProgram (getProcessorState(), 0, "009.PRO"),
               "VST3 same-block mapped CC0 and root selector use the new bank");
        plugin->setStateInformation (original.getData(), (int) original.getSize());
        pump();
        plugin->releaseResources();
        plugin.reset();
        std::printf ("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
        return failures ? 1 : 0;
    }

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

        // NRPN receive, as on the hardware: address 16 is the cutoff byte.
        // The new value must reach the engine and survive later blocks.
        juce::MidiBuffer nrpn;
        nrpn.addEvent (juce::MidiMessage::controllerEvent (1, 99, 0), 0);
        nrpn.addEvent (juce::MidiMessage::controllerEvent (1, 98, 16), 0);
        nrpn.addEvent (juce::MidiMessage::controllerEvent (1, 6, 0), 0);
        nrpn.addEvent (juce::MidiMessage::controllerEvent (1, 38, 127), 0);
        render (*plugin, 10, blockSize, nrpn);
        auto opened = render (*plugin, 20, blockSize);
        check (opened.finite && opened.rms > closed.rms * 2.0,
               juce::String::formatted ("NRPN opens the filter (%.4f -> %.4f)", closed.rms, opened.rms));
        // An address the hardware rejects (30) changes nothing.
        juce::MidiBuffer rejected;
        rejected.addEvent (juce::MidiMessage::controllerEvent (1, 98, 30), 0);
        rejected.addEvent (juce::MidiMessage::controllerEvent (1, 38, 0), 0);
        render (*plugin, 10, blockSize, rejected);
        auto still = render (*plugin, 20, blockSize);
        check (still.finite && still.rms > closed.rms * 2.0, "rejected NRPN address is ignored");
        // Close the filter again for the tests below (the host value may
        // still read 0 if no message loop published the NRPN edit).
        cutoff->setValueNotifyingHost (1.0f);
        render (*plugin, 1, blockSize);
        cutoff->setValueNotifyingHost (0.0f);
        render (*plugin, 1, blockSize);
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

    // LEVEL MATCH must change actual VST3 output, including while a note is held.
    {
        auto* master = findParameter (*plugin, "Extras");
        auto* match = findParameter (*plugin, "Extra level match");
        auto* resonance = findParameter (*plugin, "P1 Reso");
        check (master && match && resonance && cutoff, "LEVEL MATCH host parameters exist");
        if (master && match && resonance && cutoff)
        {
            for (auto* p : plugin->getParameters())
                if (p->getName (64).startsWith ("Extra "))
                    p->setValueNotifyingHost (0.0f);
            master->setValueNotifyingHost (1.0f);
            cutoff->setValueNotifyingHost (96.0f / 127.0f);
            resonance->setValueNotifyingHost (1.0f);
            for (int v = 1; v <= 6; ++v)
            {
                auto* p = findParameter (*plugin, "Voice " + juce::String (v) + " Filter Card");
                check (p != nullptr, "filter card parameter exists");
                if (p) p->setValueNotifyingHost (2.0f / 3.0f);
            }
            juce::MidiBuffer note;
            note.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            render (*plugin, 30, blockSize, note);
            const auto off = render (*plugin, 16, blockSize);
            match->setValueNotifyingHost (1.0f);
            render (*plugin, 4, blockSize);
            const auto on = render (*plugin, 16, blockSize);
            master->setValueNotifyingHost (0.0f);
            render (*plugin, 4, blockSize);
            const auto bypass = render (*plugin, 16, blockSize);
            check (off.finite && on.finite && bypass.finite && off.rms > 1e-5
                   && on.rms > off.rms * 1.25 && on.rms > bypass.rms * 1.25,
                   juce::String::formatted ("LEVEL MATCH affects held SMR4 note; off %.6f on %.6f bypass %.6f",
                                           off.rms, on.rms, bypass.rms));
            juce::MidiBuffer end;
            end.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
            render (*plugin, 200, blockSize, end);
            // Verify the other half of the common target on a held SVF LP note.
            master->setValueNotifyingHost (1.0f);
            match->setValueNotifyingHost (0.0f);
            for (int v = 1; v <= 6; ++v)
                if (auto* p = findParameter (*plugin, "Voice " + juce::String (v) + " Filter Card"))
                    p->setValueNotifyingHost (0.0f);
            render (*plugin, 50, blockSize, note);
            const auto svfOff = render (*plugin, 24, blockSize);
            match->setValueNotifyingHost (1.0f);
            render (*plugin, 4, blockSize);
            const auto svfOn = render (*plugin, 24, blockSize);
            master->setValueNotifyingHost (0.0f);
            render (*plugin, 4, blockSize);
            const auto svfBypass = render (*plugin, 24, blockSize);
            // SVF LP trim: -9 dB with the production clamp (AMBIKA_PAIR_LAW=0),
            // -2.6 dB with the pair law, which is itself quieter; matched level is the same.
            const char* pairEnv = std::getenv ("AMBIKA_PAIR_LAW");
            const double svfRatio = (pairEnv != nullptr && pairEnv[0] == '0') ? 0.55 : 0.80;
            check (svfOff.finite && svfOn.finite && svfBypass.finite
                   && svfOff.rms > 1e-5 && svfOn.rms < svfOff.rms * svfRatio
                   && svfOn.rms < svfBypass.rms * svfRatio,
                   juce::String::formatted ("LEVEL MATCH attenuates held SVF LP; off %.6f on %.6f bypass %.6f",
                                           svfOff.rms, svfOn.rms, svfBypass.rms));
            render (*plugin, 200, blockSize, end);
            plugin->setStateInformation (saved.getData(), (int) saved.getSize());
        }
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
        // Isolate card 1; repeated notes must not rotate through other cards.
        for (int v = 1; v <= 6; ++v)
        {
            auto* owner = findParameter (*plugin, "Voice " + juce::String (v) + " Part");
            check (owner != nullptr, "voice routing parameter exists");
            if (owner != nullptr)
                owner->setValueNotifyingHost (owner->getValueForText (v == 1 ? "part 1" : "off"));
        }
        // OWN OUTS is now opt-in, independently of a user's saved defaults.
        auto* extras = findParameter (*plugin, "Extras");
        auto* ownOuts = findParameter (*plugin, "Extra own outs");
        check (extras != nullptr && ownOuts != nullptr, "EXTRAS and OWN OUTS parameters exist");
        if (extras != nullptr) extras->setValueNotifyingHost (1.0f);
        if (ownOuts != nullptr) ownOuts->setValueNotifyingHost (1.0f);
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
        if (extras != nullptr) extras->setValueNotifyingHost (0.0f);
        auto bypassed = playOnce (juce::jmax (channels, 2));
        check (bypassed[0] > 1.0 && bypassed[1] < 1e-9,
               "EXTRAS off keeps the voice on the main mix even when its bus is enabled");
        if (extras != nullptr) extras->setValueNotifyingHost (1.0f);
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
