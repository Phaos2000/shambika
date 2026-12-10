// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Preset management tests: runs the real processor and PresetManager against
// a temporary preset folder.

#include <juce_audio_processors/juce_audio_processors.h>

#include <cmath>
#include <algorithm>
#include <array>
#include <cstdio>
#include <functional>
#include <thread>
#include <atomic>
#include <random>
#include <limits>
#include <chrono>
#include <cstdlib>
#include <cstdint>

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "HardwarePanelView.h"
#include "PixelFaceplateView.h"
#include "PresetDeleteConfirmation.h"

#if JUCE_WINDOWS
// Process commit charge for the memory-growth check, without <windows.h>.
struct AuditProcessMemoryCounters
{
    unsigned long cb, pageFaultCount;
    size_t peakWorkingSet, workingSet, quotaPeakPaged, quotaPaged, quotaPeakNonPaged, quotaNonPaged,
           pagefileUsage, peakPagefileUsage;
};
// Windows NT test-only file handle with delete sharing deliberately withheld.
extern "C" __declspec(dllimport) void* __stdcall CreateFileW (const wchar_t*, unsigned long, unsigned long, void*, unsigned long, unsigned long, void*);
extern "C" __declspec(dllimport) int __stdcall CloseHandle (void*);
constexpr unsigned long kAuditRead = 0x80000000ul;
constexpr unsigned long kAuditShareRead = 1ul, kAuditShareWrite = 2ul;
constexpr unsigned long kAuditOpenExisting = 3ul, kAuditNormal = 0x80ul;
extern "C" __declspec(dllimport) void* __stdcall GetCurrentProcess();
extern "C" __declspec(dllimport) int __stdcall K32GetProcessMemoryInfo (void*, AuditProcessMemoryCounters*, unsigned long);
static double auditCommittedMegabytes()
{
    AuditProcessMemoryCounters counters {};
    counters.cb = sizeof (counters);
    return K32GetProcessMemoryInfo (GetCurrentProcess(), &counters, sizeof (counters))
        ? (double) counters.pagefileUsage / (1024.0 * 1024.0) : 0.0;
}
#else
static double auditCommittedMegabytes() { return 0.0; }
#endif
#include "PresetSort.h"
#include "PageModel.h"

#include "host_lfo_timing_cases.h"
#include "lfo_compat_cases.h"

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

    // Report semantic XML/ValueTree differences before the existing strict assertion.
    void describeStateDifference (const juce::ValueTree& a, const juce::ValueTree& b,
                                  const juce::String& path, int& differences)
    {
        if (a.isEquivalentTo (b)) return;
        auto report = [&] (const juce::String& detail)
        {
            if (++differences <= 40)
                std::printf ("ACTIVE STATE DIFF %s: %s\n", path.toRawUTF8(), detail.toRawUTF8());
        };
        if (a.getType() != b.getType())
            report ("node type: " + a.getType().toString() + " != " + b.getType().toString());
        for (int i = 0; i < a.getNumProperties(); ++i)
        {
            const auto key = a.getPropertyName (i);
            if (! b.hasProperty (key))
                report ("unexpected property " + key.toString());
            else if (a.getProperty (key) != b.getProperty (key))
            {
                if (key.toString() == "snapshotV1")
                {
                    const auto av = juce::JSON::parse (a.getProperty (key).toString());
                    const auto bv = juce::JSON::parse (b.getProperty (key).toString());
                    const auto* aa = av.getArray();
                    const auto* bb = bv.getArray();
                    if (aa != nullptr && bb != nullptr)
                    {
                        if (aa->size() != bb->size())
                            report ("snapshot length " + juce::String (aa->size()) + " != " + juce::String (bb->size()));
                        for (int k = 0; k < juce::jmin (aa->size(), bb->size()); ++k)
                            if ((*aa)[k] != (*bb)[k])
                            {
                                report ("snapshotV1[" + juce::String (k) + "]: "
                                        + (*aa)[k].toString() + " != " + (*bb)[k].toString());
                                break;
                            }
                    }
                }
                report (key.toString() + ": " + a.getProperty (key).toString().substring (0, 160)
                        + " != " + b.getProperty (key).toString().substring (0, 160));
            }
        }
        for (int i = 0; i < b.getNumProperties(); ++i)
            if (! a.hasProperty (b.getPropertyName (i)))
                report ("missing property " + b.getPropertyName (i).toString());
        if (a.getNumChildren() != b.getNumChildren())
            report ("child count " + juce::String (a.getNumChildren()) + " != " + juce::String (b.getNumChildren()));
        for (int i = 0; i < juce::jmin (a.getNumChildren(), b.getNumChildren()); ++i)
        {
            const auto ac = a.getChild (i), bc = b.getChild (i);
            describeStateDifference (ac, bc, path + "/" + ac.getType().toString() + "["
                                     + ac.getProperty ("id", ac.getProperty ("index", i)).toString() + "]", differences);
        }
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

#if defined(AMBIKA_TEST_ROOT_MAILBOX)
    // A real processor setter stops at the entry to off-lock preparation. The
    // unusual rates give the 4x request a fresh sinc cache key in each run.
    void checkLiveOversampling (const juce::File& dir, bool hostReprepares)
    {
        const double initialRate = hostReprepares ? 47993.0 : 47991.0;
        constexpr double newRate = 96000.0;
        constexpr int blockSize = 256;
        const juce::String label = hostReprepares ? "LIVE OVERSAMPLING reprepare: " : "LIVE OVERSAMPLING cancel: ";
        AmbikaAudioProcessor candidate, reference;
        auto layout = candidate.getBusesLayout();
        layout.outputBuses.set (1, juce::AudioChannelSet::stereo());
        for (auto* p : { &candidate, &reference })
        {
            if (! p->setBusesLayout (layout) || p->getTotalNumOutputChannels() != 4)
            {
                check (false, label + "stereo main and voice 1 direct buses available");
                return;
            }
            p->presets().setDirectory (dir.getChildFile ("live-oversampling"));
            p->setOversampling (2);
            p->setAllExtras (false);
            p->setExtra (AdditionId::MixOnly, false);
            for (int v = 0; v < kNumVoices; ++v)
                set (*p, voicePartId (v), v < 2 ? float (v + 1) : 0.0f);
            set (*p, partChannelId (0), 1.0f);
            set (*p, partChannelId (1), 2.0f);
            set (*p, voiceOutputId (0), 1.0f);
            p->prepareToPlay (initialRate, blockSize);
        }
        auto savedFactor = [] (AmbikaAudioProcessor& p) {
            juce::MemoryBlock state;
            p.getStateInformation (state);
            const auto xml = AmbikaAudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
            return xml != nullptr ? xml->getIntAttribute ("oversampling", -1) : -1;
        };
        auto compareBlocks = [&] (int blocks, bool startNotes, const juce::String& phase) {
            bool exact = true;
            double mainEnergy = 0, directEnergy = 0;
            for (int n = 0; n < blocks; ++n)
            {
                juce::MidiBuffer events;
                if (startNotes && n == 0)
                {
                    events.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
                    events.addEvent (juce::MidiMessage::noteOn (2, 67, (juce::uint8) 100), 17);
                }
                juce::MidiBuffer referenceEvents (events);
                juce::AudioBuffer<float> actual (4, blockSize), expected (4, blockSize);
                actual.clear();
                expected.clear();
                candidate.processBlock (actual, events);
                reference.processBlock (expected, referenceEvents);
                for (int c = 0; c < 4; ++c)
                    for (int i = 0; i < blockSize; ++i)
                    {
                        const float x = actual.getSample (c, i), y = expected.getSample (c, i);
                        exact = exact && std::isfinite (x) && x == y;
                        (c < 2 ? mainEnergy : directEnergy) += double (y) * y;
                    }
            }
            std::printf ("%s%s: %d PCM values, main %.9g direct %.9g, exact %d\n",
                         label.toRawUTF8(), phase.toRawUTF8(), blocks * blockSize * 4,
                         mainEnergy, directEnergy, (int) exact);
            check (exact && mainEnergy > 1e-6 && directEnergy > 1e-6 && candidate.voiceDirect (0),
                   label + phase + " main/direct audio matches the serial reference");
        };
        compareBlocks (8, true, "initial held notes");

        struct Barrier
        {
            explicit Barrier (double rate) : initialRate (rate) {}
            double initialRate;
            juce::WaitableEvent entered, resume;
            std::atomic<int> initial { 0 }, at96k { 0 }, unexpected { 0 };
            std::atomic<bool> expired { false };
        } barrier { initialRate };
        candidate.setOversamplingPreparationHookForTest ([] (void* context, int factor, double rate) {
            auto& b = *static_cast<Barrier*> (context);
            if (factor == 4 && rate == b.initialRate && b.initial.fetch_add (1) == 0)
            {
                b.entered.signal();
                if (! b.resume.wait (15000)) b.expired = true;
            }
            else if (factor == 4 && rate == newRate)
                ++b.at96k;
            else
                ++b.unexpected;
        }, &barrier);
        std::thread setter ([&] { candidate.setOversampling (4); });
        const bool entered = barrier.entered.wait (5000);
        const auto& callback = candidate.getCallbackLock();
        const bool acquired = entered && callback.tryEnter();
        check (acquired, label + "host acquired the JUCE callback lock while preparation was paused");
        if (acquired)
        {
            const juce::ScopeGuard unlock { [&] { callback.exit(); } };
            compareBlocks (3, false, "during cold preparation");
        }
        if (acquired)
        {
            check (candidate.oversampling() == 2 && savedFactor (candidate) == 2
                   && candidate.getLatencySamples() == reference.getLatencySamples(),
                   label + "active factor, project state and latency still describe 2x");
            if (hostReprepares)
            {
                candidate.prepareToPlay (newRate, blockSize);
                reference.prepareToPlay (newRate, blockSize);
                check (candidate.getLatencySamples() == reference.getLatencySamples(),
                       label + "96 kHz latency matches serial 2x preparation");
                // Host preparation resets the engine. Hold fresh notes at
                // 96 kHz across the eventual 4x installation.
                compareBlocks (8, true, "after host preparation");
            }
            else
                candidate.setOversampling (2);
        }
        barrier.resume.signal();
        setter.join();
        candidate.setOversamplingPreparationHookForTest (nullptr, nullptr);
        check (entered && ! barrier.expired && barrier.initial == 1 && barrier.unexpected == 0
               && barrier.at96k == (hostReprepares ? 1 : 0),
               label + "preparation visits exactly the intended host rates");

        const int finalFactor = hostReprepares ? 4 : 2;
        // Inspect persistence before the serial setter can alter the user default.
        {
            AmbikaAudioProcessor nextInstance;
            check (nextInstance.oversampling() == finalFactor && candidate.oversampling() == finalFactor
                   && savedFactor (candidate) == finalFactor, label + "instance, saved project and new-instance default agree");
        }
        if (hostReprepares) reference.setOversampling (4);
        check (candidate.getLatencySamples() == reference.getLatencySamples(),
               label + "final host latency agrees with the serial processor");
        compareBlocks (8, false, "after setter completion");
        candidate.setOversampling (2);
    }
#endif
}

#include "arp_clock_stress.h"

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
    // Most checks below load presets' own cards (OPTIONS > PRESET CARDS on
    // LOAD); the hardware default (IGNORE) is checked on its own at the end.
    processor.setLoadsPresetCards (true);
    auto& presets = processor.presets();
    presets.setDirectory (dir);
    presets.setUseTrash (false);

    // Reproduce Renoise's actual VST3 loop contract: a 2-quarter-note
    // cycle at 125 BPM, PPQ wrapping inside a 256-sample block, and the
    // same held MIDI key being sent NoteOff/NoteOn at the loop boundary.
    // QA-only: a missing optional host field must not masquerade as an
    // explicit Stop in a known continuous transport. Compare two independent
    // processors on the same musical timeline, with one callback degraded.
    if (const char* stress = std::getenv ("SHAMBIKA_QA_ARP_CLOCK_STRESS"))
    {
        const int rc = arp_stress::Run(stress);
        PresetManager::documentsFolder() = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        docs.deleteRecursively();
        dir.deleteRecursively();
        settingsFile.deleteFile();
        return rc;
    }

    if (std::getenv ("SHAMBIKA_QA_HOST_TRANSPORT_GAPS") != nullptr)
    {
        enum Gap { Complete, NoPosition, NoPpq, InvalidPpq, NoBpm, InvalidBpm, NoLoopPoints, InvalidLoopPoints };
        struct Head final : juce::AudioPlayHead
        {
            double ppq = 0.0;
            juce::int64 sample = 0;
            bool playing = true;
            Gap gap = Complete;
            juce::Optional<PositionInfo> getPosition() const override
            {
                if (gap == NoPosition) return {};
                PositionInfo p;
                p.setIsPlaying (playing);
                p.setIsLooping (true);
                if (gap != NoLoopPoints)
                    p.setLoopPoints (gap == InvalidLoopPoints ? LoopPoints { 2.0, 0.0 } : LoopPoints { 0.0, 2.0 });
                p.setTimeInSamples (sample);
                if (gap != NoPpq)
                    p.setPpqPosition (gap == InvalidPpq ? std::numeric_limits<double>::quiet_NaN() : ppq);
                if (gap != NoBpm)
                    p.setBpm (gap == InvalidBpm ? std::numeric_limits<double>::quiet_NaN() : 125.0);
                return p;
            }
        };
        auto configure = [&] (AmbikaAudioProcessor& p, Head& h)
        {
            p.setPlayHead (&h);
            p.setAllExtras (false);
            for (int v = 0; v < kNumVoices; ++v)
                set (p, voicePartId (v), 1.0f);
            set (p, partChannelId (0), 1.0f);
            set (p, "arp_mode", 1.0f);
            set (p, "arp_direction", 0.0f);
            set (p, "arp_octave", 1.0f);
            set (p, "arp_pattern", 0.0f);
            set (p, "arp_divider", 10.0f);
            set (p, "lfo1_rate", 14.0f);
            set (p, "lfo1_shape", float (ambika::LFO_WAVEFORM_RAMP));
            set (p, "lfo1_sync", float (ambika::LFO_SYNC_MODE_FREE));
            p.setOversampling (1);
            p.prepareToPlay (48000.0, 256);
        };
        auto attacks = [] (const AmbikaAudioProcessor& p)
        {
            int total = 0;
            for (int v = 0; v < kNumVoices; ++v) total += p.voiceTriggers (v);
            return total;
        };
        int cases = 0, failedCases = 0, failedControls = 0;
        for (bool monotonic : { false, true })
            for (int gapLength : { 1, 3 })
            for (int gapBlock : { 4, 45, 179, 180 })
                for (Gap gap : { Complete, NoPosition, NoPpq, InvalidPpq, NoBpm, InvalidBpm, NoLoopPoints, InvalidLoopPoints })
                {
                    Head referenceHead, observedHead;
                    AmbikaAudioProcessor reference, observed;
                    configure (reference, referenceHead);
                    configure (observed, observedHead);
                    int gateErrors = 0, attackErrors = 0, phaseErrors = 0, first = -1;
                    bool gated = false, stopOk = false;
                    for (int block = 0; block <= 220; ++block)
                    {
                        const juce::int64 frame = juce::int64 (block) * 256;
                        const auto project = frame % 46080;
                        referenceHead.sample = observedHead.sample = monotonic ? frame : project;
                        referenceHead.ppq = observedHead.ppq = double (project) / 23040.0;
                        referenceHead.playing = observedHead.playing = block != 220;
                        observedHead.gap = (block >= gapBlock && block < gapBlock + gapLength) ? gap : (block == 220 && gapLength == 3 && gap != Complete ? NoPpq : Complete);
                        juce::MidiBuffer a, b;
                        if (block == 0)
                        {
                            a.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 127), 0);
                            b = a;
                        }
                        juce::AudioBuffer<float> x (2, 256), y (2, 256);
                        x.clear(); y.clear();
                        reference.processBlock (x, a); observed.processBlock (y, b);
                        const int rg = reference.arpGateCountForTimingTest();
                        const int og = observed.arpGateCountForTimingTest();
                        const int ra = attacks (reference), oa = attacks (observed);
                        const int rp = reference.lfoValueForTimingTest (0);
                        const int op = observed.lfoValueForTimingTest (0);
                        const int delta = std::abs (rp - op);
                        const bool phaseError = std::min (delta, 256 - delta) > 1;
                        gateErrors += rg != og; attackErrors += ra != oa; phaseErrors += phaseError;
                        gated |= rg > 0;
                        if (first < 0 && (rg != og || ra != oa || phaseError))
                        {
                            first = block;
                            std::printf ("HOST_GAP_FIRST gap=%d block=%d injected_at=%d duration=%d monotonic=%d gates=%d:%d attacks=%d:%d lfo=%d:%d\n",
                                         int (gap), block, gapBlock, gapLength, int (monotonic), rg, og, ra, oa, rp, op);
                        }
                        if (block == 220) stopOk = rg == 0 && og == 0 && ra > 0;
                    }
                    const bool pass = gated && stopOk && !gateErrors && !attackErrors && !phaseErrors;
                    ++cases; failedCases += !pass; failedControls += gap == Complete && !pass;
                    std::printf ("HOST_GAP_RESULT gap=%d injected_at=%d duration=%d monotonic=%d first=%d gate_errors=%d attack_errors=%d phase_errors=%d reference_gated=%d stop_ok=%d %s\n",
                                 int (gap), gapBlock, gapLength, int (monotonic), first, gateErrors, attackErrors, phaseErrors,
                                 int (gated), int (stopOk), pass ? "PASS" : "FAIL");
                    reference.setPlayHead (nullptr); observed.setPlayHead (nullptr);
                    reference.releaseResources(); observed.releaseResources();
                }
        PresetManager::documentsFolder() = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        docs.deleteRecursively(); dir.deleteRecursively(); settingsFile.deleteFile();
        std::printf ("HOST_GAP_VERDICT cases=%d failed=%d control_failed=%d %s\n",
                     cases, failedCases, failedControls, failedCases ? "FAIL" : "PASS");
        return failedCases ? 1 : 0;
    }
    if (std::getenv ("SHAMBIKA_QA_ARP_LOOP_WRAP") != nullptr)
    {
        struct Head final : juce::AudioPlayHead
        {
            double bpm = 125.0, ppq = 0.0;
            juce::int64 sample = 128;
            bool playing = true, looping = true;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo position;
                position.setBpm (bpm);
                position.setPpqPosition (ppq);
                position.setTimeInSamples (sample);
                position.setIsPlaying (playing);
                position.setIsLooping (looping);
                position.setLoopPoints (LoopPoints { 0.0, 2.0 });
                return position;
            }
        };

        auto totalTriggers = [] (const AmbikaAudioProcessor& p)
        {
            int total = 0;
            for (int v = 0; v < kNumVoices; ++v)
                total += p.voiceTriggers (v);
            return total;
        };

        auto runLoopCase = [&] (bool monotonicSampleCounter)
        {
            Head head;
            AmbikaAudioProcessor p;
            p.setPlayHead (&head);
            p.setAllExtras (false);
            for (int v = 0; v < kNumVoices; ++v)
                set (p, voicePartId (v), 1.0f);
            set (p, partChannelId (0), 1.0f);
            set (p, "arp_mode", 1.0f);
            set (p, "arp_direction", 0.0f);
            set (p, "arp_octave", 1.0f);
            set (p, "arp_pattern", 0.0f);
            set (p, "arp_divider", 10.0f);  // 1/16: 6 ticks; pattern 0 alternates 16ths
            // so note-ons are 1/8 apart.
            p.prepareToPlay (48000.0, 256);

            auto render = [&] (juce::int64 sample, double ppq, juce::MidiBuffer& midi)
            {
                head.sample = sample;
                head.ppq = ppq;
                juce::AudioBuffer<float> audio (2, 256);
                audio.clear();
                p.processBlock (audio, midi);
                return p.arpGateCountForTimingTest();
            };

            // Renoise's block grid is offset by 128 samples from the loop
            // origin. At the final block, the loop boundary falls at offset128.
            for (int block = 0; block < 179; ++block)
            {
                const juce::int64 sample = 128 + block * 256;
                juce::MidiBuffer midi;
                if (block == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 127), 0);
                render (sample, (double) sample / 23040.0, midi);
            }

            juce::MidiBuffer boundary;
            boundary.addEvent (juce::MidiMessage::noteOff (1, 48), 128);
            boundary.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 127), 128);
            const int gatesAtBoundary = render (45952, 45952.0 / 23040.0, boundary);
            const int triggersAtBoundary = totalTriggers (p);

            // The next host callback is 128 samples into the new loop. Test
            // both Renoise's project-sample wrap and a monotonic host counter.
            const juce::int64 loopStartSample = monotonicSampleCounter ? 46208 : 128;
            juce::MidiBuffer none;
            const int gatesAfterWrap = render (loopStartSample, 128.0 / 23040.0, none);
            const int triggersAfterWrap = totalTriggers (p);
            const juce::String mode = monotonicSampleCounter ? "monotonic-sample" : "wrapped-project-sample";

            check (gatesAtBoundary > 0, "ARP loop " + mode + ": note is generated on the boundary tick");
            check (gatesAfterWrap > 0, "ARP loop " + mode + ": loop reposition does not release the active arp note");
            check (triggersAfterWrap == triggersAtBoundary,
                   "ARP loop " + mode + ": re-anchoring does not add a duplicate note trigger");

            // Pattern 0 alternates 16th-note slots. The boundary note must
            // remain gated until the next slot at tick6 (about 117 ms), where
            // the intentional pattern rest releases it. The next note is at
            // tick12 (1/8 spacing), 44 blocks after the wrap callback.
            for (int i = 1; i <= 21; ++i)
            {
                const juce::int64 sample = (monotonicSampleCounter ? 46208 : 128) + i * 256;
                const double ppq = (double) ((128 + i * 256) % 46080) / 23040.0;
                render (sample, ppq, none);
            }
            const int gatesBeforeRest = p.arpGateCountForTimingTest();
            const int triggersBeforeRest = totalTriggers (p);
            const juce::int64 restSample = (monotonicSampleCounter ? 46208 : 128) + 22 * 256;
            const double restPpq = (double) ((128 + 22 * 256) % 46080) / 23040.0;
            const int gatesDuringRest = render (restSample, restPpq, none);
            const int triggersDuringRest = totalTriggers (p);
            check (gatesBeforeRest > 0,
                   "ARP loop " + mode + ": boundary note remains gated until the next pattern slot");
            check (gatesDuringRest == 0 && triggersDuringRest == triggersBeforeRest,
                   "ARP loop " + mode + ": intentional pattern rest releases without retriggering");

            for (int i = 23; i <= 43; ++i)
            {
                const juce::int64 sample = (monotonicSampleCounter ? 46208 : 128) + i * 256;
                const double ppq = (double) ((128 + i * 256) % 46080) / 23040.0;
                render (sample, ppq, none);
            }
            const int gatesBeforeNextStep = p.arpGateCountForTimingTest();
            const int triggersBeforeNextStep = totalTriggers (p);
            const juce::int64 nextSample = (monotonicSampleCounter ? 46208 : 128) + 44 * 256;
            const double nextPpq = (double) ((128 + 44 * 256) % 46080) / 23040.0;
            const int gatesAfterNextStep = render (nextSample, nextPpq, none);
            const int triggersAfterNextStep = totalTriggers (p);
            check (gatesBeforeNextStep == 0 && gatesAfterNextStep > 0,
                   "ARP loop " + mode + ": intentional rest is silent until the next 1/8 note");
            check (triggersAfterNextStep == triggersBeforeNextStep + 1,
                   "ARP loop " + mode + ": next 1/8 note triggers once at its musical boundary");

            // A genuine seek while loop mode is enabled must still restart
            // the arp; only a PPQ wrap matching the declared loop points is
            // classified as a loop.
            render (25344, 1.1, none);
            check (p.arpGateCountForTimingTest() == 0,
                   "ARP loop " + mode + ": a non-boundary seek still releases/restarts the arp");

            p.setPlayHead (nullptr);
            p.releaseResources();
        };

        runLoopCase (false);
        runLoopCase (true);
        PresetManager::documentsFolder() = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        docs.deleteRecursively();
        dir.deleteRecursively();
        settingsFile.deleteFile();
        std::printf ("ARP_LOOP_WRAP: %s (%d failures)\n", failures ? "FAILED" : "PASS", failures);
        return failures ? 1 : 0;
    }

    // Renoise can deliver the first positive Note On while its host position
    // still reports stopped, then report playing in the following callback.
    // The transport start must re-anchor the clock without erasing that ARP.
    if (std::getenv ("SHAMBIKA_QA_ARP_START_RESET") != nullptr)
    {
        struct Head final : juce::AudioPlayHead
        {
            double bpm = 125.0, ppq = 0.0;
            juce::int64 sample = 0;
            bool playing = false;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo position;
                position.setBpm (bpm);
                position.setPpqPosition (ppq);
                position.setTimeInSamples (sample);
                position.setIsPlaying (playing);
                return position;
            }
        };

        Head head;
        AmbikaAudioProcessor p;
        p.setPlayHead (&head);
        p.setAllExtras (false);
        for (int v = 0; v < kNumVoices; ++v)
            set (p, voicePartId (v), 1.0f);
        set (p, partChannelId (0), 1.0f);
        set (p, "arp_mode", 1.0f);
        set (p, "arp_direction", 0.0f);
        set (p, "arp_octave", 1.0f);
        set (p, "arp_pattern", 0.0f);
        set (p, "arp_divider", 10.0f);
        p.prepareToPlay (48000.0, 256);

        auto render = [&] (juce::MidiBuffer& midi)
        {
            juce::AudioBuffer<float> audio (2, 256);
            audio.clear();
            p.processBlock (audio, midi);
        };
        auto totalTriggers = [&]
        {
            int total = 0;
            for (int v = 0; v < kNumVoices; ++v)
                total += p.voiceTriggers (v);
            return total;
        };

        juce::MidiBuffer firstNote;
        firstNote.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100), 0);
        render (firstNote);
        const int gatesBeforeStart = p.arpGateCountForTimingTest();
        const int triggersBeforeStart = totalTriggers();
        check (gatesBeforeStart > 0,
               "ARP start-reset: stopped-host Note On starts a free-running held arpeggio");

        head.playing = true;
        head.sample = 256;
        head.ppq = 256.0 * 125.0 / (60.0 * 48000.0);
        juce::MidiBuffer none;
        render (none);
        const int gatesAfterStart = p.arpGateCountForTimingTest();
        const int triggersAfterStart = totalTriggers();
        check (gatesAfterStart > 0,
               "ARP start-reset: following host start preserves the active arpeggio gate");
        check (triggersAfterStart == triggersBeforeStart,
               "ARP start-reset: following host start does not retrigger the first ARP note");

        // The same one-callback protection applies if the host's frame jumps
        // forward immediately after another held key is delivered.
        head.sample += 256;
        head.ppq += 256.0 * 125.0 / (60.0 * 48000.0);
        juce::MidiBuffer secondKey;
        secondKey.addEvent (juce::MidiMessage::noteOn (1, 52, (juce::uint8) 100), 0);
        render (secondKey);
        const int triggersBeforeJump = totalTriggers();
        head.sample += 2048;
        head.ppq += 2048.0 * 125.0 / (60.0 * 48000.0);
        render (none);
        check (p.arpGateCountForTimingTest() > 0,
               "ARP start-reset: forward host-frame jump preserves the active ARP note");
        check (totalTriggers() == triggersBeforeJump,
               "ARP start-reset: forward host-frame jump does not retrigger the active ARP note");

        p.setPlayHead (nullptr);
        p.releaseResources();
        PresetManager::documentsFolder() = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        docs.deleteRecursively();
        dir.deleteRecursively();
        settingsFile.deleteFile();
        std::printf ("ARP_START_RESET: %s (%d failures)\n", failures ? "FAILED" : "PASS", failures);
        return failures ? 1 : 0;
    }
    // Renoise's note-pattern mode also receives a same-sample Note Off/On
    // pair at the declared loop end. That pair must not clear the final held
    // key or release the sounding pattern note before transport re-anchoring.
    if (std::getenv ("SHAMBIKA_QA_PATTERN_LOOP_WRAP") != nullptr)
    {
        struct Head final : juce::AudioPlayHead
        {
            double bpm = 125.0, ppq = 0.0;
            juce::int64 sample = 128;
            bool playing = true, looping = true;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo position;
                position.setBpm (bpm);
                position.setPpqPosition (ppq);
                position.setTimeInSamples (sample);
                position.setIsPlaying (playing);
                position.setIsLooping (looping);
                position.setLoopPoints (LoopPoints { 0.0, 2.0 });
                return position;
            }
        };

        auto totalTriggers = [] (const AmbikaAudioProcessor& p)
        {
            int total = 0;
            for (int v = 0; v < kNumVoices; ++v)
                total += p.voiceTriggers (v);
            return total;
        };

        auto runPatternLoopCase = [&] (bool monotonicSampleCounter)
        {
            Head head;
            AmbikaAudioProcessor p;
            p.setPlayHead (&head);
            p.setAllExtras (false);
            for (int v = 0; v < kNumVoices; ++v)
                set (p, voicePartId (v), 1.0f);
            for (int part = 0; part < kNumParts; ++part)
                set (p, partChannelId (part), (float) (part + 1));
            set (p, "arp_mode", 2.0f); // Note-pattern mode, not arpeggiator mode.
            set (p, "arp_divider", 10.0f); // 1/16 pattern clock.
            for (int step = 1; step <= 16; ++step)
            {
                const auto suffix = juce::String (step);
                set (p, "pattern_note" + suffix, 60.0f);
                set (p, "pattern_velocity" + suffix, 100.0f);
                set (p, "pattern_gate" + suffix, 1.0f);
                set (p, "pattern_legato" + suffix, 1.0f);
            }
            p.prepareToPlay (48000.0, 256);

            auto render = [&] (juce::int64 sample, double ppq, juce::MidiBuffer& midi)
            {
                head.sample = sample;
                head.ppq = ppq;
                juce::AudioBuffer<float> audio (2, 256);
                audio.clear();
                p.processBlock (audio, midi);
                return p.arpGateCountForTimingTest();
            };

            for (int block = 0; block < 179; ++block)
            {
                const juce::int64 sample = 128 + block * 256;
                juce::MidiBuffer midi;
                if (block == 0)
                    midi.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 127), 0);
                if (block == 50)
                {
                    check (p.arpGateCountForTimingTest() > 0,
                           "Pattern loop: note is active before an ordinary note retrigger");
                    midi.addEvent (juce::MidiMessage::noteOff (1, 48), 0);
                    midi.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 127), 0);
                }
                const int gates = render (sample, (double) sample / 23040.0, midi);
                if (block == 50)
                    check (gates == 0,
                           "Pattern loop: same-sample note off/on away from loop end still releases normally");
            }

            const int gatesBeforeBoundary = p.arpGateCountForTimingTest();
            check (gatesBeforeBoundary > 0,
                   "Pattern loop: a note-pattern note is sounding before the loop boundary");

            // Renoise emits this same-note off/on pair at the exact PPQ loop
            // boundary, 128 samples into this callback.
            juce::MidiBuffer boundary;
            boundary.addEvent (juce::MidiMessage::noteOff (1, 48), 128);
            boundary.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 127), 128);
            const int gatesAtBoundary = render (45952, 45952.0 / 23040.0, boundary);
            const int triggersAtBoundary = totalTriggers (p);

            const juce::int64 loopStartSample = monotonicSampleCounter ? 46208 : 128;
            juce::MidiBuffer none;
            const int gatesAfterWrap = render (loopStartSample, 128.0 / 23040.0, none);
            const int triggersAfterWrap = totalTriggers (p);
            const juce::String mode = monotonicSampleCounter ? "monotonic-sample" : "wrapped-project-sample";

            check (gatesAtBoundary > 0,
                   "Pattern loop " + mode + ": boundary note remains gated");
            check (gatesAfterWrap > 0,
                   "Pattern loop " + mode + ": transport re-anchor preserves the sounding pattern note");
            check (triggersAfterWrap == triggersAtBoundary,
                   "Pattern loop " + mode + ": loop restart does not retrigger the held pattern note");

            // A real seek is not a loop-boundary retrigger and must still
            // release the active pattern note.
            const juce::int64 seekSample = loopStartSample + 256;
            const int gatesAfterSeek = render (seekSample, 1.51, none);
            check (gatesAfterSeek == 0,
                   "Pattern loop " + mode + ": genuine seek releases the active pattern note");

            p.setPlayHead (nullptr);
            p.releaseResources();
        };

        runPatternLoopCase (false);
        runPatternLoopCase (true);
        PresetManager::documentsFolder() = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        docs.deleteRecursively();
        dir.deleteRecursively();
        settingsFile.deleteFile();
        std::printf ("PATTERN_LOOP_WRAP: %s (%d failures)\n", failures ? "FAILED" : "PASS", failures);
        return failures ? 1 : 0;
    }
    // Focused compatibility regression: deliver actual MIDI realtime
    // messages through processBlock rather than calling engine pulse methods.
    if (std::getenv ("SHAMBIKA_QA_LFO_COMPAT") != nullptr)
    {
        {
            AmbikaAudioProcessor p;
            bool prepared=false;
            auto configure=[&](double rate,int mask,int div,bool smooth) {
                if(prepared)p.releaseResources();
                p.setAllExtras(false);p.setExtrasMaster(smooth);p.setExtra(AdditionId::SmoothSyncLfos,smooth);
                for(int i=0;i<3;++i) {
                    auto prefix="lfo"+juce::String(i+1);
                    set(p,prefix+"_rate",float((mask&(1<<i))?div:ambika::kNumSyncedLfoRates+24));
                    set(p,prefix+"_shape",float(ambika::LFO_WAVEFORM_RAMP));
                    set(p,prefix+"_sync",float(ambika::LFO_SYNC_MODE_FREE));
                }
                p.prepareToPlay(rate,64);prepared=true;
            };
            auto render=[&](int n,lfo_compat::Event ev) {
                juce::AudioBuffer<float> audio(2,n);audio.clear();
                juce::MidiBuffer midi;
                if(ev==lfo_compat::start)midi.addEvent(juce::MidiMessage::midiStart(),0);
                if(ev==lfo_compat::tick)midi.addEvent(juce::MidiMessage::midiClock(),0);
                if(ev==lfo_compat::stop)midi.addEvent(juce::MidiMessage::midiStop(),0);
                if(ev==lfo_compat::continue_at_30){
                    midi.addEvent(juce::MidiMessage::songPositionPointer(5),0);
                    midi.addEvent(juce::MidiMessage::midiContinue(),0);
                }
                p.processBlock(audio,midi);
                lfo_compat::Values v{};
                for(int i=0;i<3;++i)v[i]=p.lfoValueForTimingTest(i);
                return v;
            };
            failures+=lfo_compat::External("processor",configure,render);
            if(prepared)p.releaseResources();
        }
        PresetManager::documentsFolder()=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
        docs.deleteRecursively();dir.deleteRecursively();settingsFile.deleteFile();
        return failures?1:0;
    }

    // Focused synthetic DAW playhead qualification: identical timing oracle
    // to the portable engine test, but run through the real processBlock.
    if (std::getenv ("SHAMBIKA_QA_LFO_TIMING") != nullptr)
    {
        struct Head final : juce::AudioPlayHead {
            double bpm = 120.0, ppq = 0.0;
            juce::int64 sample = 0;
            bool playing = true;
            juce::Optional<PositionInfo> getPosition() const override {
                PositionInfo p;
                p.setBpm (bpm); p.setPpqPosition (ppq);
                p.setTimeInSamples (sample); p.setIsPlaying (playing);
                return p;
            }
        } head;
        {
            AmbikaAudioProcessor p;
            p.setPlayHead (&head);
            bool prepared = false;
            auto configure = [&] (double rate,int mask,const lfo_qa::Divisions& divs,bool smooth) {
                if (prepared) p.releaseResources();
                p.setAllExtras (false);
                p.setExtrasMaster (smooth);
                p.setExtra (AdditionId::SmoothSyncLfos, smooth);
                for (int i=0;i<3;++i) {
                    auto prefix = "lfo" + juce::String(i+1);
                    set (p,prefix+"_rate",float((mask & (1<<i)) ? divs[i] : ambika::kNumSyncedLfoRates+24));
                    set (p,prefix+"_shape",float(ambika::LFO_WAVEFORM_RAMP));
                    set (p,prefix+"_sync",float(ambika::LFO_SYNC_MODE_FREE));
                }
                p.prepareToPlay (rate,256);
                prepared = true;
            };
            auto render = [&] (double bpm,double ppq,int64_t sample,bool,int n,bool playing) {
                head.bpm=bpm; head.ppq=ppq; head.sample=sample; head.playing=playing;
                juce::AudioBuffer<float> audio (2,n);
                juce::MidiBuffer midi;
                audio.clear();
                p.processBlock (audio,midi);
                lfo_qa::Values values{};
                for (int i=0;i<3;++i) values[i]=p.lfoValueForTimingTest(i);
                return values;
            };
            failures += lfo_qa::Run("processor",configure,render);
            p.setPlayHead (nullptr);
            if (prepared) p.releaseResources();
        }
        PresetManager::documentsFolder() = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        docs.deleteRecursively();
        dir.deleteRecursively();
        settingsFile.deleteFile();
        return failures == 0 ? 0 : 1;
    }

    // QA-only deterministic Windows negative control: keep an open read handle
    // WITHOUT FILE_SHARE_DELETE, allowing JSON reads and destination writes,
    // but making removal of the ORIGINAL file impossible, even for admin.
    // This opt-in witness exercises the corrected production implementation
    // through the test-only compiled hooks and disposable files.
    if (std::getenv ("SHAMBIKA_QA_RENAME_DELETE") != nullptr)
    {
        // Portable no-replace publication regression on the real native
        // filesystem. The hooks that inject failure exist in this target only.
        const auto portable = dir.getChildFile ("portable-preset-safety");
        check (portable.createDirectory().wasOk(), "portable disposable preset folder");
        presets.setDirectory (portable);
        presets.setUseTrash (false);
        check (presets.save (0, "Original", {}, {}, {}, false).wasOk(), "portable original saved");
        const auto original = presets.presetFile (0);
        const auto originalText = original.loadFileAsString();
        const auto late = portable.getChildFile ("Late.eurekapreset");
        presets.testRenameStage = [] (const juce::File&, const juce::File& target)
        { target.replaceWithText ("external destination"); };
        check (presets.rename (original, "Late").failed()
            && late.loadFileAsString() == "external destination"
            && original.loadFileAsString() == originalText
            && presets.presetFile (0) == original, "portable no-replace late destination");
        presets.testRenameStage = [] (const juce::File& stage, const juce::File&)
        { stage.replaceWithText ("partial staged bytes"); };
        check (presets.rename (original, "Partial").failed()
            && !portable.getChildFile ("Partial.eurekapreset").exists()
            && original.loadFileAsString() == originalText, "portable partial-write rejection");
        presets.testRenameStage = [&] (const juce::File&, const juce::File&)
        { original.replaceWithText ("external replacement source"); };
        check (presets.rename (original, "Changed").failed()
            && !portable.getChildFile ("Changed.eurekapreset").exists()
            && original.loadFileAsString() == "external replacement source"
            && presets.presetFile (0) == original, "portable externally changed original not removed");
        presets.testRenameStage = {};
        check (original.replaceWithText (originalText), "restore disposable source bytes");
        const auto unicodeName = juce::String::fromUTF8 ("Unicode \xc3\xa9");
        const auto renamedPortable = portable.getChildFile (unicodeName + ".eurekapreset");
        juce::File returned;
        check (presets.rename (original, unicodeName, &returned).wasOk()
            && returned == renamedPortable && renamedPortable.existsAsFile()
            && !original.exists(), "portable unicode exclusive rename");
        PresetInfo portableInfo;
        check (PresetManager::readInfo (renamedPortable, portableInfo)
            && portableInfo.name == unicodeName, "portable renamed file readable");

        // Real context-menu entry and ordinary confirmation in BOTH themes;
        // inject only the failed Trash syscall and the separate modal reply.
        // No destructive native user-folder operation or host-window test hook.
        AmbikaAudioProcessorEditor::checkScreen = false;
        testNoCursorWarp = true;
        presets.setUseTrash (true);
        for (const auto& theme : { themes::pixel, themes::hardware })
        {
            const auto folder = dir.getChildFile ("theme-safety-" + juce::String (theme));
            check (folder.createDirectory().wasOk(), "theme scratch folder " + juce::String (theme));
            presets.setDirectory (folder);
            processor.setEditedPart (0);
            presets.testMoveToTrash = [] (const juce::File&) { return false; };
            PermanentDeleteReply reply;
            juce::File prompted;
            int prompts = 0;
            testPermanentDeletePrompt = [&] (const juce::File& file, PermanentDeleteReply done)
            {
                ++prompts;
                prompted = file;
                reply = std::move (done);
            };
            {
                AmbikaAudioProcessorEditor shell (processor);
                shell.switchTheme (theme, false);
                auto* view = shell.view();
                const auto paint = [&]
                {
                    if (auto* pixel = dynamic_cast<PixelFaceplateView*> (view))
                        pixel->renderCanvas();
                    else if (auto* panel = dynamic_cast<HardwarePanelView*> (view))
                        panel->renderImage();
                };
                const auto page = [&]
                {
                    if (auto* pixel = dynamic_cast<PixelFaceplateView*> (view))
                    {
                        pixel->setZoom (2, false);
                        pixel->showPage (page_model::kPresets);
                    }
                    else if (auto* panel = dynamic_cast<HardwarePanelView*> (view))
                    {
                        panel->setSizeQuarters (4, false);
                        panel->showPage (page_model::kPresets, 0);
                    }
                    paint();
                };
                auto key = [&] (int k)
                {
                    view->keyPressed (juce::KeyPress (k));
                    paint();
                };
                auto ordinaryDelete = [&] (bool confirm)
                {
                    view->keyPressed (juce::KeyPress (juce::KeyPress::F10Key,
                                                     juce::ModifierKeys::shiftModifier, 0));
                    paint();
                    key (juce::KeyPress::downKey);
                    key (juce::KeyPress::downKey);
                    key (juce::KeyPress::returnKey);
                    if (confirm)
                        key (juce::KeyPress::downKey);
                    key (juce::KeyPress::returnKey);
                };
                const auto label = juce::String (theme);
                check (presets.save (0, "Delete Witness", {}, {}, {}, false).wasOk(),
                       label + " seed deletion witness");
                const auto file = presets.presetFile (0);
                const auto bytes = file.loadFileAsString();
                page();
                ordinaryDelete (false);
                check (prompts == 0 && file.loadFileAsString() == bytes
                    && presets.presetFile (0) == file, label + " ordinary cancel preserves bytes and identity");
                ordinaryDelete (true);
                check (prompts == 1 && reply && prompted == file
                    && file.loadFileAsString() == bytes && presets.presetFile (0) == file,
                    label + " failed Trash requires separate permanent decision");
                if (reply) { auto done = std::move (reply); reply = {}; done (0); }
                check (file.loadFileAsString() == bytes && presets.presetFile (0) == file,
                       label + " permanent cancel preserves original bytes and identity");

                page();
                ordinaryDelete (true);
                check (prompts == 2 && reply && prompted == file,
                       label + " second irreversible request uses exact file");
                check (file.replaceWithText ("external replacement during modal"),
                       label + " simulate changed file while confirmation pending");
                if (reply) { auto done = std::move (reply); reply = {}; done (1); }
                check (file.loadFileAsString() == "external replacement during modal"
                    && presets.presetFile (0) == file, label + " changed file cannot be permanently deleted");
                check (file.replaceWithText (bytes), label + " restore scratch file");
                page();
                ordinaryDelete (true);
                check (prompts == 3 && reply && prompted == file && file.existsAsFile(),
                       label + " permanent deletion still requires fresh explicit reply");
                if (reply) { auto done = std::move (reply); reply = {}; done (1); }
                check (!file.existsAsFile() && presets.presetFile (0) == juce::File(),
                       label + " explicit permanent confirmation deletes only selected file");
                // Production callback must also be inert if the view is gone.
                check (presets.save (0, "Destroyed View", {}, {}, {}, false).wasOk(),
                       label + " seed view lifetime witness");
                page();
                ordinaryDelete (true);
                check (prompts == 4 && reply, label + " deferred confirmation captured");
            }
            if (reply)
            {
                const auto file = prompted;
                const auto bytes = file.loadFileAsString();
                auto done = std::move (reply);
                reply = {};
                done (1);
                check (file.existsAsFile() && file.loadFileAsString() == bytes,
                       juce::String (theme) + " destroyed view cannot complete deletion");
            }
            testPermanentDeletePrompt = {};
            presets.testMoveToTrash = {};
        }
        testNoCursorWarp = false;
        presets.setUseTrash (false);
        std::printf ("QA_PORTABLE_AND_THEME_VERDICT=%s\n", failures == 0 ? "PASS" : "FAIL");
#if JUCE_WINDOWS
        const auto folder = dir.getChildFile ("rename-delete-failure-witness");
        check (folder.createDirectory(), "QA RENAME: disposable scratch folder created");
        presets.setDirectory (folder);
        set (processor, "filter_cutoff", 45.0f);
        const auto saved = presets.save (0, "Rename Original", {}, {}, {}, false);
        check (saved.wasOk(), "QA RENAME: saved source preset to scratch folder");
        const auto oldFile = presets.presetFile (0);
        const auto newFile = folder.getChildFile ("Rename Target.eurekapreset");
        const auto before = oldFile.loadFileAsString();
        const auto evidenceEnv = std::getenv ("SHAMBIKA_QA_EVIDENCE_DIR");
        const auto evidence = juce::File (evidenceEnv != nullptr ? juce::String::fromUTF8 (evidenceEnv)
                                                                 : folder.getFullPathName());
        evidence.createDirectory();
        oldFile.copyFileTo (evidence.getChildFile ("rename-original-before.eurekapreset"));
        check (before.isNotEmpty() && oldFile.existsAsFile() && !newFile.exists(),
               "QA RENAME: original present, target absent and readable");
        void* lock = CreateFileW (oldFile.getFullPathName().toWideCharPointer(), kAuditRead,
                                   kAuditShareRead | kAuditShareWrite, nullptr, kAuditOpenExisting,
                                   kAuditNormal, nullptr);
        if (lock == reinterpret_cast<void*> (static_cast<std::intptr_t> (-1)))
        {
            check (false, "QA RENAME: cannot obtain non-delete-sharing handle for original");
            return 4;
        }
        juce::File reported;
        const auto renamed = presets.rename (oldFile, "Rename Target", &reported);
        CloseHandle (lock);
        const auto originalAfter = oldFile.loadFileAsString();
        const auto targetAfter = newFile.loadFileAsString();
        const bool oldPreserved = oldFile.existsAsFile() && originalAfter == before;
        const bool bothExist = oldFile.existsAsFile() && newFile.existsAsFile();
        const bool falseSuccess = renamed.wasOk() && bothExist;
        const bool identityAdvanced = presets.presetFile (0) == newFile;
        if (oldFile.existsAsFile())
            oldFile.copyFileTo (evidence.getChildFile ("rename-original-after.eurekapreset"));
        if (newFile.existsAsFile())
            newFile.copyFileTo (evidence.getChildFile ("rename-target-after.eurekapreset"));
        juce::String report;
        report << "original_reference_source=ef9f6a074fba51aff074c41d670cf6af96b2eab5\n";
        report << "original=" << oldFile.getFullPathName() << "\n";
        report << "target=" << newFile.getFullPathName() << "\n";
        report << "rename_was_ok=" << (int)renamed.wasOk() << "\n";
        report << "rename_error=" << renamed.getErrorMessage() << "\n";
        report << "old_original_preserved=" << (int)oldPreserved << "\n";
        report << "both_files_exist=" << (int)bothExist << "\n";
        report << "preset_identity_advanced=" << (int)identityAdvanced << "\n";
        report << "renamed_out_param_target=" << (int)(reported == newFile) << "\n";
        report << "target_json_written=" << (int)targetAfter.isNotEmpty() << "\n";
        report << "false_success_with_duplicate=" << (int)falseSuccess << "\n";
        evidence.getChildFile ("rename-result.txt").replaceWithText (report);
        std::printf ("QA RENAME: %s\n", report.toRawUTF8());
        check (oldPreserved, "QA RENAME: held original preserved byte for byte after failed deletion");
        check (!falseSuccess, "QA RENAME: old-file deletion failure MUST NOT be reported as successful rename");
        check (renamed.failed() && !identityAdvanced,
               "QA RENAME: a failed original-file deletion must not advance active preset identity");

        // Negative deletion: both Recycle Bin and permanent-delete operations
        // are blocked by the same no-delete-sharing handle. This is a real OS
        // failure and MUST report an error without removing the selected data.
        presets.setUseTrash (true);
        const auto protectedFile = folder.getChildFile ("Protected Delete.eurekapreset");
        check (presets.save (0, "Protected Delete", {}, {}, {}, false).wasOk()
                   && protectedFile.existsAsFile(), "QA DELETE: create second disposable target");
        const auto protectedBefore = protectedFile.loadFileAsString();
        protectedFile.copyFileTo (evidence.getChildFile ("delete-target-before.eurekapreset"));
        void* deletionLock = CreateFileW (protectedFile.getFullPathName().toWideCharPointer(), kAuditRead,
                                            kAuditShareRead | kAuditShareWrite, nullptr, kAuditOpenExisting,
                                            kAuditNormal, nullptr);
        if (deletionLock == reinterpret_cast<void*> (static_cast<std::intptr_t> (-1)))
        {
            check (false, "QA DELETE: could not lock disposable target");
            return 5;
        }
        const auto removed = presets.remove (protectedFile);
        CloseHandle (deletionLock);
        const bool deletePreserved = protectedFile.existsAsFile()
                                     && protectedFile.loadFileAsString() == protectedBefore;
        report.clear();
        report << "delete_was_ok=" << (int)removed.wasOk() << "\n";
        report << "delete_error=" << removed.getErrorMessage() << "\n";
        report << "file_preserved_after_failed_trash_and_delete=" << (int)deletePreserved << "\n";
        evidence.getChildFile ("delete-result.txt").replaceWithText (report);
        if (protectedFile.existsAsFile())
            protectedFile.copyFileTo (evidence.getChildFile ("delete-target-after.eurekapreset"));
        std::printf ("QA DELETE: %s\n", report.toRawUTF8());
        check (removed.failed() && deletePreserved,
               "QA DELETE: failed Trash reports error and preserves original");
        void* explicitLock = CreateFileW (protectedFile.getFullPathName().toWideCharPointer(), kAuditRead,
                                            kAuditShareRead | kAuditShareWrite, nullptr, kAuditOpenExisting,
                                            kAuditNormal, nullptr);
        if (explicitLock == reinterpret_cast<void*> (static_cast<std::intptr_t> (-1)))
        {
            check (false, "QA DELETE: failed to re-lock disposable target");
            return 5;
        }
        const auto explicitLocked = presets.remove (protectedFile, true);
        CloseHandle (explicitLock);
        check (explicitLocked.failed() && protectedFile.existsAsFile()
                   && protectedFile.loadFileAsString() == protectedBefore
                   && presets.presetFile (0) == protectedFile,
               "QA DELETE: explicit permanent removal of locked file fails without data loss");

        check (bothExist && targetAfter.isNotEmpty() && ! identityAdvanced && reported == juce::File()
                   && renamed.getErrorMessage().contains (newFile.getFullPathName()),
               "QA PATCH: locked rename keeps complete recovery copy, reports its path, retains original identity");
        PresetInfo recovery;
        check (PresetManager::readInfo (newFile, recovery) && recovery.name == "Rename Target",
               "QA PATCH: recovery copy is valid and has the requested metadata");
        const auto recoveryJson = juce::JSON::parse (newFile);
        const auto originalJson = juce::JSON::parse (oldFile);
        check (juce::JSON::toString (recoveryJson.getProperty ("parameters", {}))
                   == juce::JSON::toString (originalJson.getProperty ("parameters", {})),
               "QA PATCH: recovery copy retains original parameter payload");

        // A deterministic failed Trash operation on an otherwise deletable file:
        // the ordinary action must not invoke permanent removal.
        bool trashFailed = false;
        presets.testMoveToTrash = [] (const juce::File&) { return false; };
        const auto refused = presets.remove (protectedFile, false, &trashFailed);
        check (refused.failed() && trashFailed && protectedFile.existsAsFile()
                   && protectedFile.loadFileAsString() == protectedBefore && presets.presetFile (0) == protectedFile,
               "QA PATCH: failed Trash with unlocked file leaves bytes and identity intact");
        const auto confirmed = presets.remove (protectedFile, true);
        check (confirmed.wasOk() && ! protectedFile.exists() && presets.presetFile (0) == juce::File(),
               "QA PATCH: explicitly authorised permanent operation succeeds");
        presets.testMoveToTrash = {};
        presets.setUseTrash (false);

        check (presets.load (0, oldFile).wasOk(), "QA PATCH: reload original after failure");
        juce::File resultFile;
        const auto targetBefore = newFile.loadFileAsString();
        check (presets.rename (oldFile, "Rename Target", &resultFile).failed()
                   && oldFile.loadFileAsString() == before && newFile.loadFileAsString() == targetBefore
                   && presets.presetFile (0) == oldFile && resultFile == juce::File(),
               "QA PATCH: pre-existing destination conflict never overwrites either file");
        const auto lateTarget = folder.getChildFile ("Late Conflict.eurekapreset");
        presets.testRenameStage = [] (const juce::File&, const juce::File& target)
        {
            target.replaceWithText ("external destination sentinel");
        };
        check (presets.rename (oldFile, "Late Conflict").failed()
                   && lateTarget.loadFileAsString() == "external destination sentinel"
                   && oldFile.loadFileAsString() == before && presets.presetFile (0) == oldFile,
               "QA PATCH: late destination conflict never overwrites either file");
        lateTarget.copyFileTo (evidence.getChildFile ("late-conflict-after.eurekapreset"));
        const auto partialTarget = folder.getChildFile ("Partial Write.eurekapreset");
        presets.testRenameStage = [] (const juce::File& stage, const juce::File&)
        {
            stage.replaceWithText ("{\"truncated\":");
        };
        check (presets.rename (oldFile, "Partial Write").failed()
                   && ! partialTarget.exists() && oldFile.loadFileAsString() == before
                   && presets.presetFile (0) == oldFile,
               "QA PATCH: partial staged write cannot publish or change identity");
        const juce::String changedAuthor ("QA changed author");
        check (presets.rename (oldFile, "Rename Original", nullptr, nullptr, &changedAuthor).failed()
                   && oldFile.loadFileAsString() == before && presets.presetFile (0) == oldFile,
               "QA PATCH: partial same-path metadata write preserves original");
        presets.testRenameStage = {};
        const auto normal = folder.getChildFile ("Normal Rename.eurekapreset");
        check (presets.rename (oldFile, "Normal Rename", &resultFile).wasOk()
                   && resultFile == normal && ! oldFile.exists() && normal.existsAsFile()
                   && presets.presetFile (0) == normal && presets.presetName (0) == "Normal Rename",
               "QA PATCH: normal rename moves complete data and updates identity");
        PresetInfo normalInfo;
        check (PresetManager::readInfo (normal, normalInfo) && normalInfo.name == "Normal Rename",
               "QA PATCH: normal rename remains readable");
        normal.copyFileTo (evidence.getChildFile ("normal-rename-after.eurekapreset"));
        check (presets.rename (normal, "Normal Rename", nullptr, nullptr, &changedAuthor).wasOk()
                   && presets.presetAuthor (0) == changedAuthor
                   && PresetManager::readInfo (normal, normalInfo) && normalInfo.author == changedAuthor,
               "QA PATCH: same-path metadata update commits atomically");
        std::printf ("QA_PATCH_VERDICT=%s\n", failures == 0 ? "PASS" : "FAIL");
        return failures == 0 ? 0 : 1;
#else
        // POSIX unlink semantics differ from Windows share-denial. The
        // portable no-replace, staged-write and both-theme cases ran above.
        std::printf ("QA_WINDOWS_SHARE_DELETE_WITNESS=NOT_APPLICABLE\n");
        std::printf ("QA_PATCH_VERDICT=%s\n", failures == 0 ? "PASS" : "FAIL");
        return failures == 0 ? 0 : 1;
#endif
    }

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
    check (get (processor, ambika_plugin::voiceCardId (1)) == 0.0f, "init everything fits the default card (SVF) to every voice");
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

    // Verify all embedded factory resources against the original SD files,
    // including independently decoded PartData offsets and packed gate/tie
    // bits. Do not use the production importer as the expected-value oracle.
    {
        using namespace ambika::plugin;
        int programs = 0, fields = 0, mismatches = 0;
        for (int n = 0; n < 128; ++n)
        {
            const auto filename = juce::String (n).paddedLeft ('0', 3) + ".PRO";
            Bundle bundle;
            if (parseFile (juce::File (AMBIKA_PROGRAMS_DIR).getChildFile (filename), bundle).failed()
                || bundle.objects.size() != 2 || ! bundle.find (kPatch, 0) || ! bundle.find (kPart, 0))
            {
                ++mismatches;
                continue;
            }
            const auto found = std::find_if (factory.begin(), factory.end(),
                [&] (const PresetInfo& info) { return info.file.getFileName() == filename; });
            if (found == factory.end() || presets.load (5, found->file, true).failed())
            {
                ++mismatches;
                continue;
            }
            const auto& patch = bundle.find (kPatch, 0)->data;
            const auto& part = bundle.find (kPart, 0)->data;
            for (int i = 0; i < NumParameters(); ++i)
            {
                const auto& p = GetParameter (i);
                int expected = p.default_value;
                if (p.target == TARGET_PATCH)
                {
                    if (p.address < 104)
                        expected = p.min_value < 0 ? (int) (int8_t) patch[p.address] : patch[p.address];
                    else if (p.address == kPatchYamVelocity || p.address == kPatchYamTracking)
                        expected = 0;
                }
                else
                {
                    // Map the controller/part.h wire layout by field, not
                    // the engine's unrelated PartField numeric ordering.
                    switch (p.address)
                    {
                        case PART_VOLUME: expected = part[0]; break;
                        case PART_OCTAVE: expected = (int8_t) part[1]; break;
                        case PART_TUNING: expected = (int8_t) part[2]; break;
                        case PART_SPREAD: expected = part[3]; break;
                        case PART_RAGA: expected = part[4]; break;
                        case PART_LEGATO: expected = part[5]; break;
                        case PART_PORTAMENTO: expected = part[6]; break;
                        case PART_POLYPHONY_MODE: expected = part[15] <= 3 ? part[15] : 1; break;
                        case PART_ARP_MODE: expected = part[7]; break;
                        case PART_ARP_DIRECTION: expected = part[8]; break;
                        case PART_ARP_OCTAVE: expected = part[9]; break;
                        case PART_ARP_PATTERN: expected = part[10]; break;
                        case PART_ARP_DIVIDER: expected = part[11]; break;
                        default:
                            if (p.address >= PART_SEQUENCE_LENGTH && p.address < PART_SEQUENCE_LENGTH + 3)
                                expected = part[12 + p.address - PART_SEQUENCE_LENGTH];
                            else if (p.address >= PART_SEQ1_STEP && p.address < PART_PATTERN_NOTE)
                                expected = part[16 + p.address - PART_SEQ1_STEP];
                            else if (p.address >= PART_PATTERN_NOTE && p.address < PART_FIELD_LAST)
                            {
                                const int index = (p.address - PART_PATTERN_NOTE) % kNumSteps;
                                const int column = (p.address - PART_PATTERN_NOTE) / kNumSteps;
                                const uint8_t nbyte = part[48 + index * 2], vbyte = part[49 + index * 2];
                                const int expectedColumn[] = { nbyte & 127, vbyte & 127, nbyte >> 7, vbyte >> 7 };
                                expected = expectedColumn[column];
                            }
                    }
                }
                expected = juce::jlimit<int> (p.min_value, p.max_value, expected);
                const auto actual = get (processor, partParameterId (5, p));
                // APVTS's float normalisation can differ by a few ULPs.
                // Compare the integer wire value without a false exact-float failure.
                if (! std::isfinite (actual)
                    || std::abs (actual - (float) (p.choices ? expected - p.min_value : expected)) > 0.0001f)
                {
                    if (mismatches < 12)
                        std::printf ("factory %s %s actual %.2f expected %d\n", filename.toRawUTF8(), p.id, actual, expected);
                    ++mismatches;
                }
                ++fields;
            }
            if (presets.presetFile (5) != found->file || presets.isModified (5)) ++mismatches;
            ++programs;
        }
        check (programs == 128 && mismatches == 0 && fields == 128 * NumParameters(),
               "all factory programs: " + juce::String (programs) + " resources, " + juce::String (fields) + " independently decoded fields");
        presets.initialise (5);
    }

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
    // The addressed dump must affect only the selected patch scope; a
    // source alias is not a command to initialise every other part.
    {
        set (processor, "filter_cutoff", 23);
        set (processor, "p2_filter_cutoff", 44);
        set (processor, "p4_part_volume", 53);
        const auto name0 = presets.presetName (0);
        const auto name1 = presets.presetName (1);
        const auto multiName = presets.multiName();
        for (int alias = 0; alias <= kNumParts; ++alias)
        {
            auto dump = sysex (1, alias, rawPatch->data);
            syxFile.replaceWithData (dump.getData(), dump.getSize());
            check (presets.load (3, syxFile).wasOk()
                   && get (processor, "filter_cutoff") == 23
                   && get (processor, "p2_filter_cutoff") == 44
                   && get (processor, "p4_part_volume") == 53
                   && get (processor, "p4_filter_cutoff") == rawPatch->data[16]
                   && presets.presetName (0) == name0 && presets.presetName (1) == name1
                   && presets.multiName() == multiName, "addressed SysEx PATCH alias " + juce::String (alias) + " only loads selected part");
        }
        auto program = sysex (1, 5, rawPatch->data);
        auto settings = sysex (5, 5, rawPart->data);
        program.append (settings.getData(), settings.getSize());
        syxFile.replaceWithData (program.getData(), program.getSize());
        check (presets.load (3, syxFile).wasOk() && get (processor, "p4_part_volume") == rawPart->data[0]
               && get (processor, "filter_cutoff") == 23 && get (processor, "p2_filter_cutoff") == 44,
               "addressed SysEx PROGRAM loads patch and settings into selected part only");

        auto reject = [&] (const juce::MemoryBlock& data, const juce::String& label)
        {
            syxFile.replaceWithData (data.getData(), data.getSize());
            juce::MemoryBlock before, after;
            processor.getStateInformation (before);
            const auto loaded = presets.load (3, syxFile);
            processor.getStateInformation (after);
            check (loaded.failed() && before == after, label + " rejected without state changes");
        };
        auto malformed = sysex (1, 0, rawPatch->data);
        static_cast<uint8_t*> (malformed.getData())[8] |= 0x10;
        reject (malformed, "non-nibble SysEx payload with unchanged masked checksum");
        auto partial = sysex (1, 0, rawPatch->data);
        partial.setSize (partial.getSize() - 1);
        reject (partial, "unterminated SysEx");
        auto mixed = sysex (1, 0, rawPatch->data);
        mixed.append (corrupt.getData(), corrupt.getSize());
        reject (mixed, "good patch followed by bad checksum");
        auto duplicate = sysex (1, 0, rawPatch->data);
        auto second = sysex (1, 0, rawPatch->data);
        duplicate.append (second.getData(), second.getSize());
        reject (duplicate, "duplicate PATCH messages");
        reject (sysex (1, 7, rawPatch->data), "out-of-range alias");
        auto mismatch = sysex (1, 3, rawPatch->data);
        auto different = sysex (5, 4, rawPart->data);
        mismatch.append (different.getData(), different.getSize());
        reject (mismatch, "mismatched PROGRAM aliases");
    }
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
    // Preserve the incomplete file as a rejection fixture. A real firmware
    // multi contains all six parts, including parts without voice cards.
    juce::MemoryOutputStream fullBody;
    fullBody.write (body.getData(), body.getDataSize());
    for (int p = 3; p <= kNumParts; ++p)
    {
        riffObject (fullBody, kPatch, p, rawPatch->data);
        riffObject (fullBody, kPart, p, rawPart->data);
    }
    juce::MemoryOutputStream fullMul;
    fullMul.write ("RIFF", 4);
    fullMul.writeInt ((int) fullBody.getDataSize());
    fullMul.write (fullBody.getData(), fullBody.getDataSize());
    const auto fullMulFile = dir.getChildFile ("SPLIT-FULL.MUL");
    check (fullMulFile.replaceWithData (fullMul.getData(), fullMul.getDataSize()), "complete split MULTI fixture");
    presets.initialiseAll();
    result = presets.load (0, fullMulFile);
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
    juce::MemoryBlock beforeIncomplete, afterIncomplete;
    processor.getStateInformation (beforeIncomplete);
    result = presets.load (0, mulFile);
    processor.getStateInformation (afterIncomplete);
    check (result.failed() && beforeIncomplete == afterIncomplete,
           "incomplete direct MULTI rejected without altering any parameter or identity");
    check (presets.multiName().startsWith ("split test") && presets.multiFile() == juce::File(),
           "a .MUL multi names the multi and is not saved over: " + presets.multiName());

    // --- decide-engine: multi groove import ---------------------------------
    // controller/multi.h MultiData: byte 25 clock_groove_template (0-5,
    // swing..monkey), byte 26 clock_groove_amount (0-127), byte 27
    // clock_release / latch (0-8), ranges from controller/parameter.cc 63-65.
    {
        // A separate instance and folder, so the rest of this test keeps its state.
        AmbikaAudioProcessor gp;
        auto& gpresets = gp.presets();
        const auto gdir = dir.getChildFile ("groove-test");
        gdir.createDirectory();
        gpresets.setDirectory (gdir);
        auto grooveMul = [&] (uint8_t groove, uint8_t amount, uint8_t latch, const juce::String& fileName)
        {
            juce::MemoryOutputStream b;
            b.write ("MBKS", 4);
            b.write ("name", 4);
            b.writeInt (16);
            b.write ("groove test     ", 16);
            auto data = multi;
            data[25] = groove;
            data[26] = amount;
            data[27] = latch;
            riffObject (b, kMulti, 0, data);
            for (int p = 1; p <= kNumParts; ++p)
            {
                riffObject (b, kPatch, p, rawPatch->data);
                riffObject (b, kPart, p, rawPart->data);
            }
            juce::MemoryOutputStream riff;
            riff.write ("RIFF", 4);
            riff.writeInt ((int) b.getDataSize());
            riff.write (b.getData(), b.getDataSize());
            const auto f = gdir.getChildFile (fileName);
            f.replaceWithData (riff.getData(), riff.getDataSize());
            return f;
        };
        const auto grooveFile = grooveMul (3, 90, 6, "GROOVE.MUL");
        set (gp, kGrooveTemplateId, 0.0f);
        set (gp, kGrooveAmountId, 0.0f);
        set (gp, kClockReleaseId, 4.0f);
        auto r_ = gpresets.load (0, grooveFile);
        check (r_.wasOk() && get (gp, kGrooveTemplateId) == 3.0f
                   && get (gp, kGrooveAmountId) == 90.0f && get (gp, kClockReleaseId) == 6.0f,
               "a .MUL multi sets groove template (lag), groove amount 90 and clock latch 6");
        const auto clampFile = grooveMul (9, 200, 12, "GROOVE-CLAMP.MUL");
        r_ = gpresets.load (0, clampFile);
        check (r_.wasOk() && get (gp, kGrooveTemplateId) == 5.0f
                   && get (gp, kGrooveAmountId) == 127.0f && get (gp, kClockReleaseId) == 8.0f,
               "a .MUL multi with groove bytes past the firmware ranges is held to monkey, 127 and 8");
        // The same through the library: the imported multi keeps the groove.
        set (gp, kGrooveTemplateId, 0.0f);
        set (gp, kGrooveAmountId, 0.0f);
        juce::StringArray grooveErrors;
        check (gpresets.importToLibrary ({ grooveFile }, grooveErrors) == 1 && grooveErrors.isEmpty(),
               "a .MUL multi with groove imports to the library");
        const auto imported = gdir.getChildFile ("Imported").findChildFiles (juce::File::findFiles, false, "groove test*");
        check (! imported.isEmpty() && gpresets.load (0, imported[0]).wasOk()
                   && get (gp, kGrooveTemplateId) == 3.0f && get (gp, kGrooveAmountId) == 90.0f,
               "an imported library multi sets groove template and amount");
        gdir.deleteRecursively();
    }

    // --- decide-engine: 1 MB preset file cap ----------------------------------
    {
        AmbikaAudioProcessor cp;
        auto& cpresets = cp.presets();
        const auto cdir = dir.getChildFile ("cap-test");
        cdir.createDirectory();
        cpresets.setDirectory (cdir);
        set (cp, "filter_cutoff", 61.0f);
        check (cpresets.save (0, "Cap", {}, {}, {}, false).wasOk(), "cap: save a valid preset");
        const auto validText = cdir.getChildFile ("Cap.eurekapreset").loadFileAsString();
        const auto padded = [&] (juce::int64 totalBytes)
        {
            const auto spaces = (int) (totalBytes - (juce::int64) validText.getNumBytesAsUTF8());
            return validText.replaceFirstOccurrenceOf ("{", "{" + juce::String::repeatedString (" ", spaces));
        };
        const auto under = cdir.getChildFile ("Under.eurekapreset");
        const auto over = cdir.getChildFile ("Over.eurekapreset");
        const auto writeText = [] (const juce::File& f, const juce::String& t) { f.replaceWithData (t.toRawUTF8(), t.getNumBytesAsUTF8()); };
        writeText (under, padded (ambika_format::kMaxFileBytes));
        writeText (over, padded (ambika_format::kMaxFileBytes + 1));
        check (under.getSize() == ambika_format::kMaxFileBytes && over.getSize() == ambika_format::kMaxFileBytes + 1,
               "cap: fixtures are exactly 1 MB and 1 MB + 1 byte");
        set (cp, "p2_filter_cutoff", 12.0f);
        check (cpresets.load (1, under).wasOk() && get (cp, "p2_filter_cutoff") == 61.0f,
               "cap: a preset of exactly 1 MB still loads");
        set (cp, "p2_filter_cutoff", 12.0f);
        const auto refused = cpresets.load (1, over);
        bool listed = false;
        for (const auto& info : cpresets.scan())
            listed |= info.file == over;
        check (refused.failed() && get (cp, "p2_filter_cutoff") == 12.0f && ! listed,
               "cap: a preset 1 byte over 1 MB is refused, changes nothing and is not listed");
        check (cpresets.assignMidiSlot (over, 2, 18).failed() && ! cpresets.midiBankFile (2, 18).exists(),
               "cap: an oversized preset cannot be copied into a MIDI slot");
        const auto overScoped = cdir.getChildFile ("Over.eurekapatch");
        over.copyFileTo (overScoped);
        check (cpresets.load (1, overScoped).failed(),
               "cap: an oversized patch file is refused");
        const auto overSyx = cdir.getChildFile ("Over.syx");
        {
            juce::MemoryBlock big ((size_t) ambika_format::kMaxFileBytes + 1, true);
            overSyx.replaceWithData (big.getData(), big.getSize());
        }
        juce::StringArray capErrors;
        check (cpresets.importToLibrary ({ overSyx }, capErrors) == 0 && capErrors.size() == 1,
               "cap: an oversized hardware file is refused by the library import");
        Bundle capBundle;
        check (parseFile (overSyx, capBundle).failed() && capBundle.objects.empty(),
               "cap: an oversized hardware file is refused by the direct import");
        cdir.deleteRecursively();
    }

    // --- decide-engine: hostile host session state ---------------------------
    // juce::XmlDocument recurses once per nested element; a deeply nested
    // blob must be ignored before JUCE parses it, and the plug-in keeps going.
    {
        AmbikaAudioProcessor sp;
        sp.presets().setDirectory (dir.getChildFile ("state-test"));
        set (sp, "filter_cutoff", 71.0f);
        juce::MemoryBlock good;
        sp.getStateInformation (good);
        std::printf ("Host state size: %d bytes\n", (int) good.getSize());
        const auto blob = [] (const juce::String& xml)
        {
            juce::MemoryOutputStream out;
            out.writeInt (0x21324356);  // JUCE's magicXmlNumber
            out.writeInt ((int) xml.getNumBytesAsUTF8());
            out.write (xml.toRawUTF8(), xml.getNumBytesAsUTF8());
            out.writeByte (0);
            return out.getMemoryBlock();
        };
        const int depth = 200000;
        const auto deepXml = juce::String::repeatedString ("<AmbikaState>", depth)
                             + juce::String::repeatedString ("</AmbikaState>", depth);
        const auto deepAttrXml = juce::String::repeatedString ("<A x=\"/>\">", depth);
        const auto deep = blob (deepXml);
        const auto deepAttr = blob (deepAttrXml);
        juce::MemoryBlock huge ((size_t) 65 * 1024 * 1024 + 16, true);
        {
            const auto head = blob ("<x/>");
            huge.copyFrom (head.getData(), 0, head.getSize());
        }
        set (sp, "filter_cutoff", 33.0f);
        sp.setStateInformation (deep.getData(), (int) deep.getSize());
        sp.setStateInformation (deepAttr.getData(), (int) deepAttr.getSize());
        sp.setStateInformation (huge.getData(), (int) huge.getSize());
        check (get (sp, "filter_cutoff") == 33.0f,
               "state: 200k-deep and over-64 MB session blobs are ignored without a crash or state change");
        sp.setStateInformation (good.getData(), (int) good.getSize());
        juce::MemoryBlock again;
        sp.getStateInformation (again);
        check (get (sp, "filter_cutoff") == 71.0f && again.getSize() > 8,
               "state: the plug-in still restores and saves a real session afterwards");
        // A legal but moderately nested blob (well under the limit) parses as
        // before: the wrong root tag is simply ignored.
        const auto shallow = blob (juce::String::repeatedString ("<B>", 40) + juce::String::repeatedString ("</B>", 40));
        sp.setStateInformation (shallow.getData(), (int) shallow.getSize());
        check (get (sp, "filter_cutoff") == 71.0f, "state: a shallow foreign blob is ignored");
        dir.getChildFile ("state-test").deleteRecursively();
    }

    // --- decide-engine: saveMultiTo folder failure and part info locking ------
    {
        const auto mdir = dir.getChildFile ("multi-save-test");
        mdir.deleteRecursively();
        check (mdir.createDirectory().wasOk(), "multi save: test folder");
        // A plain file where the folder should be: the folder cannot be made.
        const auto blocker = mdir.getChildFile ("blocker");
        check (blocker.replaceWithText ("x"), "multi save: blocker file");
        AmbikaAudioProcessor mp;
        mp.presets().setDirectory (blocker.getChildFile ("cannot exist"));
        const auto r = mp.presets().saveMulti ("Nowhere", {}, {}, {}, false);
        check (r.failed() && r.getErrorMessage().containsIgnoreCase ("preset folder"),
               "multi save: a folder that cannot be made fails cleanly (" + r.getErrorMessage() + ")");
        const auto target = blocker.getChildFile ("cannot exist");
        const auto r2 = mp.presets().saveMulti ("Direct", {}, {}, {}, true);
        check (r2.failed() && ! target.exists() && blocker.existsAsFile() && blocker.loadFileAsString() == "x",
               "multi save: an overwrite save into an impossible folder fails and writes nothing (" + r2.getErrorMessage() + ")");

        // Saving a multi on one thread while parts load on another: every save
        // succeeds and names one of the two programs for part 1.
        AmbikaAudioProcessor lp;
        auto& lib = lp.presets();
        lib.setDirectory (mdir.getChildFile ("ok"));
        set (lp, "filter_cutoff", 20.0f);
        check (lib.save (0, "Left", {}, {}, {}, true).wasOk(), "multi save: first program");
        const auto left = lib.presetFile (0);
        set (lp, "filter_cutoff", 90.0f);
        check (lib.save (0, "Right", {}, {}, {}, true).wasOk(), "multi save: second program");
        const auto right = lib.presetFile (0);
        std::atomic<bool> stop { false };
        std::thread loader ([&] {
            for (int i = 0; ! stop.load (std::memory_order_acquire) && i < 100000; ++i)
                lib.load (0, (i & 1) ? left : right);
        });
        bool allOk = true;
        for (int i = 0; i < 40; ++i)
            allOk &= lib.saveMulti ("Racing", {}, {}, {}, true).wasOk();
        stop.store (true, std::memory_order_release);
        loader.join();
        const auto saved = mdir.getChildFile ("ok").findChildFiles (juce::File::findFiles, true, "Racing*");
        check (allOk && saved.size() == 1, "multi save: 40 saves during concurrent loads all succeed");
        mdir.deleteRecursively();
    }
    // --- end decide-engine ----------------------------------------------------

    // Malformed RIFF data must never be salvaged as a smaller valid object.
    {
        const auto damaged = dir.getChildFile ("damaged.MUL");
        const auto good = fullMul.getMemoryBlock();
        auto reject = [&] (const juce::MemoryBlock& data, const juce::String& label)
        {
            damaged.replaceWithData (data.getData(), data.getSize());
            juce::MemoryBlock before, after;
            processor.getStateInformation (before);
            const auto loaded = presets.load (0, damaged);
            processor.getStateInformation (after);
            juce::StringArray errs;
            check (loaded.failed() && before == after
                   && presets.importToLibrary ({ damaged }, errs) == 0 && errs.size() == 1,
                   label + " rejected consistently by direct and library import");
        };
        auto truncated = good;
        truncated.setSize (truncated.getSize() - 1);
        reject (truncated, "truncated MULTI");
        auto wrongLength = good;
        static_cast<uint8_t*> (wrongLength.getData())[4] ^= 1;
        reject (wrongLength, "wrong RIFF length");
        auto oversized = good;
        // First object follows the 12-byte header and 24-byte name chunk.
        auto* bytes = static_cast<uint8_t*> (oversized.getData());
        for (int i = 40; i < 44; ++i) bytes[i] = 255;
        reject (oversized, "oversized RIFF object chunk");
        auto wrongType = good;
        static_cast<uint8_t*> (wrongType.getData())[44] = 3; // no standalone PROGRAM wire object
        reject (wrongType, "unsupported RIFF object type");
        damaged.deleteFile();
    }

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
    if (! importedAlt.isEmpty())
    {
        const auto slot = presets.midiBankFile (2, 18);
        const auto sourceBytes = importedAlt[0].loadFileAsString();
        check (presets.assignMidiSlot (importedAlt[0], 2, 18).wasOk()
               && slot.loadFileAsString() == sourceBytes && presets.presetFile (5) == importedAlt[0],
               "MIDI: imported PROGRAM payload and identity preserved byte for byte");
        check (presets.assignMidiSlot (importedPatch, 2, 18, true).failed()
               && slot.loadFileAsString() == sourceBytes,
               "MIDI: PATCH cannot replace a complete PROGRAM slot");
        check (slot.deleteFile(), "MIDI: remove temporary imported slot");
    }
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
        // jumper, voice 3 a hardware 4P. Set
        // before "Multi Pad" is saved: they are part of part 2's sound.
        set (processor, voiceCardId (1), 2.0f);
        set (processor, voiceCardId (4), 3.0f);
        set (processor, voiceCardId (2), 1.0f);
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
                            voiceCardId (voice) });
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
        // INIT ALL PARTS fits the default card (OPTIONS > CARDS; SVF here).
        check (get (processor, voiceCardId (1)) == 0.0f && get (processor, voiceCardId (4)) == 0.0f
                   && get (processor, voiceCardId (2)) == 0.0f,
               "initialising all parts fits the default card to every voice");
        check (processor.parameters().getParameter (voicePoleMixId (2)) == nullptr
                   && processor.parameters().getParameter (voiceFlavourId (2)) == nullptr
                   && processor.parameters().getParameter (additionHostId (AdditionId::FourPoleModes)) == nullptr,
               "retired Shruthi controls are not host parameters");
        for (int voice = 0; voice < kNumVoices; ++voice)
            for (const auto& id : { voiceCardId (voice) })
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
                   && get (processor, voiceCardId (2)) == 1.0f && get (processor, voiceCardId (0)) == 0.0f,
               "a project restores each voice's hardware filter card");

        // v4 sessions may contain retired Mission controls, including duplicate nodes.
        {
            auto tree = juce::ValueTree::fromXml (*AmbikaAudioProcessor::getXmlFromBinary (project.getData(), (int) project.getSize()));
            tree.setProperty ("stateVersion", 4, nullptr);
            juce::StringArray retired { additionHostId (AdditionId::FourPoleModes) };
            for (int v = 0; v < kNumVoices; ++v)
                retired.addArray ({ voicePoleMixId (v), voiceFlavourId (v) });
            for (const auto& id : retired)
                for (int duplicate = 0; duplicate < 2; ++duplicate)
                {
                    juce::ValueTree child ("PARAM");
                    child.setProperty ("id", id, nullptr);
                    child.setProperty ("value", 1, nullptr);
                    tree.appendChild (child, nullptr);
                }
            juce::MemoryBlock legacy, rewritten;
            AmbikaAudioProcessor::copyXmlToBinary (*tree.createXml(), legacy);
            processor.setStateInformation (legacy.getData(), (int) legacy.getSize());
            processor.getStateInformation (rewritten);
            auto migrated = juce::ValueTree::fromXml (*AmbikaAudioProcessor::getXmlFromBinary (rewritten.getData(), (int) rewritten.getSize()));
            bool absent = true;
            for (const auto& id : retired)
                absent &= ! migrated.getChildWithProperty ("id", id).isValid()
                       && processor.parameters().getParameter (id) == nullptr;
            check (absent && get (processor, voiceCardId (2)) == 1.0f
                          && get (processor, voiceCardId (4)) == 3.0f,
                   "old Mission fields are removed while hardware cards survive");
        }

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
                        ;
            check (removed == kNumVoices && allSvf && get (processor, kUnisonId) == 3.0f,
                   "a project saved before the filter cards loads with every voice on the SVF card");

            // The multi file is JSON: drop the card entries of its "multi" object.
            juce::String oldMultiError = "the multi file holds no card entries";
            auto root = juce::JSON::parse (multiFile);
            if (auto* multi = root["multi"].getDynamicObject())
            {
                removed = 0;
                for (int voice = 0; voice < kNumVoices; ++voice)
                    for (const auto& id : { voiceCardId (voice) })
                        if (multi->hasProperty (id))
                        {
                            multi->removeProperty (id);
                            ++removed;
                        }
                const auto oldMulti = dir.getChildFile ("Multis").getChildFile ("Old Setup.eurekamulti");
                if (removed == kNumVoices && oldMulti.replaceWithText (juce::JSON::toString (root)))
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
        check (a.extrasMasterOn() && a.extrasMask() == 0u && factoryMask == 0u && flags (a) == juce::String ("M").paddedRight ('0', 1 + kNumAdditions),
               "a new instance starts with every EXTRA off and bypass disengaged");
        bool hostDefaultsOff = true;
        for (const auto& id : extrasHostIds())
            hostDefaultsOff = hostDefaultsOff && a.parameters().getParameter (id)->getDefaultValue() == (id == kExtrasMasterId || id == kMixOnlyHostId ? 1.0f : 0.0f);
        check (hostDefaultsOff, "EXTRAS host defaults off, master on");
        juce::PropertySet emptySettings;
        const auto freshDefaults = readExtrasDefaults (emptySettings);
        check (freshDefaults.master && freshDefaults.flags == factory.flags,
               "empty settings start with all EXTRAS off");
        juce::PropertySet oldSettings;
        oldSettings.setValue ("additions", true);
        const auto oldDefaults = readExtrasDefaults (oldSettings);
        check (oldDefaults.master && oldDefaults.flags == ExtrasDefaults::legacy().flags,
               "old single-switch settings keep the historical enabled flags");
        oldSettings.setValue ("additions", false);
        auto bypassDefaults = oldDefaults.flags;
        bypassDefaults[(size_t) AdditionId::MixOnly] = true;
        check (! readExtrasDefaults (oldSettings).master &&
               readExtrasDefaults (oldSettings).flags == bypassDefaults,
               "old master-off settings preserve effective main-only routing and other historical switches");
        a.setAllExtras (true);
        a.presets().initialiseAll();
        check (flags (a) == juce::String ("M").paddedRight ('0', 1 + kNumAdditions),
               "INIT ALL restores factory EXTRAS off");

        a.setExtra (AdditionId::LevelMatch, true);
        check (a.extrasMask() == additionBit (AdditionId::LevelMatch), "LEVEL MATCH alone activates from factory defaults");
        a.setAllExtras (false);
        check (a.extrasMasterOn() && a.extrasMask() == 0u, "HARDWARE clears all switches without engaging bypass");
        a.setExtra (AdditionId::TunedWhistle, true);
        check (a.extrasMask() == additionBit (AdditionId::TunedWhistle), "RESO TUNE alone activates after HARDWARE");
        a.setAllExtras (false);

        // Host sync, both ways. Opt in before testing on/off interactions.
        a.setAllExtras (true);
        a.setExtra (AdditionId::TunedWhistle, false);
        a.setExtra (AdditionId::Pan, false);
        check (get (a, additionHostId (AdditionId::Pan)) == 0.0f && ! a.extraOn (AdditionId::Pan),
               "setExtra moves the host parameter");
        set (a, additionHostId (AdditionId::Yam), 0.0f);
        check (! a.extraSwitch (AdditionId::Yam) && ! a.extraOn (AdditionId::Yam), "the host parameter switches the EXTRA");
        set (a, kExtrasMasterId, 0.0f);
        check (! a.extrasMasterOn() && a.extrasMask() == additionBit (AdditionId::MixOnly) && a.extraSwitch (AdditionId::Unison),
               "master bypass suspends enhancements, retains explicit MIX ONLY and all switches");
        check (a.parameters().getParameter (kExtrasMasterId)->getCurrentValueAsText() == "Off",
               "the master is an on/off host parameter");
        set (a, kExtrasMasterId, 1.0f);
        check (a.extraOn (AdditionId::Unison) && ! a.extraOn (AdditionId::Pan), "the master on restores the switches");

        // An editor click changes this instance only.
        {
            AmbikaAudioProcessor b;
            check (flags (b) == flags (AmbikaAudioProcessor()) && ! b.extraSwitch (AdditionId::Pan) && b.extrasMasterOn(),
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

        // YAM fallback is derived, not written into the host state.
        {
            const auto shape = partParameterId (0, "osc1_shape");
            set (a, shape, 39.0f); // YAM saw
            a.setExtra (AdditionId::Yam, false);
            juce::MemoryBlock yamProject;
            a.getStateInformation (yamProject);
            AmbikaAudioProcessor b;
            b.setStateInformation (yamProject.getData(), (int) yamProject.getSize());
            check (get (b, shape) == 39.0f && ! b.extraOn (AdditionId::Yam), "YAM disabled project retains selected YAM shape");
            b.setExtra (AdditionId::Yam, true);
            check (get (b, shape) == 39.0f && b.extraOn (AdditionId::Yam), "YAM re-enable restores original selection");
            b.setExtrasMaster (false);
            check (get (b, shape) == 39.0f && ! b.extraOn (AdditionId::Yam), "BYPASS ALL retains YAM selection");
            set (b, shape, 2.0f);
            b.setExtrasMaster (true);
            check (get (b, shape) == 2.0f, "explicit stock choice replaces stored YAM selection");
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
            const auto legacy = ExtrasDefaults::legacy();
            juce::String expected ("M");
            for (int i = 0; i < kNumAdditions; ++i)
                expected << (legacy.flags[(size_t) i] ? "1" : "0");
            check (saved != expected && flags (b) == expected,
                   "a version 3 project loads with the historical extras, not new defaults");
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
        check (presets.loadMulti (old).wasOk() && removed == 1 + kNumOfferedAdditions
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
            p.setAllExtras (true);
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

    // The 4P card is offered again (page_model::k4PHidden false): every card
    // choice offers it, and a project that uses it loads and plays through it.
    {
        namespace pm = ambika_plugin::page_model;
        check (pm::fitValue (pm::smr4PoleName (pm::storedCard (pm::kSmr4Card, false)), 5) == "SMR4P"
                   && pm::fitValue (pm::smr4PoleName (pm::storedCard (pm::kSmr4Card, true)), 5) == "SMR2P",
               "collapsed SMR4 labels distinguish both pole settings");
        const auto cardsFor = [] (int first, int second) {
            return pm::partCards (0, [&] (const juce::String& id) {
                if (id == voicePartId (0) || id == voicePartId (1)) return 1;
                if (id == voiceCardId (0)) return first;
                if (id == voiceCardId (1)) return second;
                return 0;
            });
        };
        check (cardsFor (2, 2).value[pm::kPartCard] == 2
                   && cardsFor (3, 3).value[pm::kPartCard] == 3
                   && cardsFor (2, 3).value[pm::kPartCard] == -1
                   && cardsFor (0, 3).value[pm::kPartCard] == -1,
               "part-card aggregation retains the jumper and reports mixed pole settings");
        check (! pm::k4PHidden && pm::cardOffered (pm::k4PCard) && pm::kOfferedCards == 3 && pm::offeredCard (1) == pm::k4PCard
                   && pm::stepStoredCard (0, 1, kNumVoiceCards) == pm::k4PCard && pm::stepStoredCard (2, -1, kNumVoiceCards) == pm::k4PCard
                   && ! pm::extraOffered (AdditionId::FourPoleModes),
               "the native card choices offer 4P; the retired extra is not offered");
        check (pm::extrasRows().size() == (size_t) (1 + kNumOfferedAdditions)
                   && pm::extrasRowOf (additionHostId (AdditionId::FourPoleModes)) == nullptr,
               "retired extra is absent from the editor model");
        bool nativeRows = true;
        for (const auto& id : extrasHostIds())
            if (id != kAllVoicesOnPart1Id)
                nativeRows &= pm::extrasRowOf (id) != nullptr;
        check (nativeRows, "all surviving native extras are still represented in the editor");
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
        check (all4P && peak > 0.01f, "a project with every voice on the 4P card loads and plays");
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

#if defined(AMBIKA_TEST_ROOT_MAILBOX)
    checkLiveOversampling (dir, false);
    checkLiveOversampling (dir, true);
#endif

#if defined(AMBIKA_TEST_OVERSAMPLING)
    // An oversampling request must not publish a factor before it can
    // rebuild the engine, and project recall must agree with the real rate.
    {
        AmbikaAudioProcessor p;
        p.setOversampling (2);
        p.prepareToPlay (48000.0, 64);
        juce::MemoryBlock project2x;
        p.getStateInformation (project2x);
        juce::WaitableEvent started, finished;
        std::thread setter;
        bool startedOk = false, early = false, oldFactor = false;
        {
            const juce::ScopedLock blockRebuild (p.getCallbackLock());
            setter = std::thread ([&]
            {
                started.signal();
                p.setOversampling (4);
                finished.signal();
            });
            startedOk = started.wait (2000);
            // A blocked rebuild cannot finish. Check the published setting
            // after allowing the setter an opportunity to reach that lock.
            early = finished.wait (100);
            oldFactor = p.oversampling() == 2 && p.engineOversamplingForTest() == 2;
        }
        setter.join();
        check (startedOk && ! early && oldFactor && p.oversampling() == 4
                   && p.engineOversamplingForTest() == 4,
               "OVERSAMPLING: publish only after engine rebuild");
        for (int repeat = 0; repeat < 8; ++repeat)
        {
            p.setStateInformation (project2x.getData(), (int) project2x.getSize());
            juce::WaitableEvent go (true);
            std::thread editor ([&] { go.wait(); p.setOversampling (4); });
            std::thread recall ([&]
            {
                go.wait();
                p.setStateInformation (project2x.getData(), (int) project2x.getSize());
            });
            go.signal();
            editor.join();
            recall.join();
            juce::MemoryBlock current;
            p.getStateInformation (current);
            auto xml = AmbikaAudioProcessor::getXmlFromBinary (current.getData(), (int) current.getSize());
            check (xml && xml->getIntAttribute ("oversampling") == p.oversampling()
                       && p.oversampling() == p.engineOversamplingForTest(),
                   "OVERSAMPLING: concurrent editor change and recall agree with engine and saved state");
        }
        p.setOversampling (2);
        p.releaseResources();
    }
#endif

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

        // A successful rename keeps file identity but changes its sorted row.
        // Both editor themes use the same minimal viewport-follow calculation.
        std::vector<PresetInfo> navigation;
        navigation.push_back (make ("Amber Pad", "Pad", "author", "Amber Pad.eurekapreset", false, false));
        for (int i = 0; i < 30; ++i)
        {
            const auto middle = juce::String ("Middle ") + juce::String (i).paddedLeft ('0', 2);
            navigation.push_back (make (middle, "Pad", "author", middle + ".eurekapreset", false, false));
        }
        navigation.push_back (make ("Zulu Pad", "Pad", "author", "Zulu Pad.eurekapreset", false, false));
        sortPresets (navigation, Order::NameAZ);

        const auto amberFile = dir.getChildFile ("Amber Pad.eurekapreset");
        const auto yellowFile = dir.getChildFile ("Yellow Pad.eurekapreset");
        auto selectedFile = amberFile;
        int firstVisible = 4;
        const auto oldAmberRow = indexOfFile (navigation, amberFile);
        check (followRename (navigation, false, yellowFile, selectedFile, 14, firstVisible) == oldAmberRow
                   && selectedFile == amberFile && firstVisible == 4,
               "cancelled rename preserves selected file identity and Panel/Pixel viewport");
        check (followRename (navigation, false, yellowFile, selectedFile, 14, firstVisible) == oldAmberRow
                   && selectedFile == amberFile && firstVisible == 4,
               "failed rename preserves selected file identity and Panel/Pixel viewport");

        auto renamedRows = navigation;
        const auto amberIndex = indexOfFile (renamedRows, amberFile);
        check (amberIndex >= 0, "A-to-Y rename fixture starts with Amber Pad");
        if (amberIndex >= 0)
        {
            renamedRows[(size_t) amberIndex].name = "Yellow Pad";
            renamedRows[(size_t) amberIndex].file = yellowFile;
        }
        sortPresets (renamedRows, Order::NameAZ);
        selectedFile = amberFile;
        firstVisible = 0;
        const auto yellowRow = followRename (renamedRows, true, yellowFile, selectedFile, 14, firstVisible);
        check (selectedFile == yellowFile && yellowRow == indexOfFile (renamedRows, yellowFile)
                   && yellowRow > 13 && yellowRow >= firstVisible && yellowRow < firstVisible + 14
                   && firstVisible == yellowRow - 13,
               "A-to-Y rename follows the same file to its new sorted row and scrolls it into view");

        auto movedUpRows = navigation;
        const auto zuluFile = dir.getChildFile ("Zulu Pad.eurekapreset");
        const auto betaFile = dir.getChildFile ("Beta Pad.eurekapreset");
        const auto zuluIndex = indexOfFile (movedUpRows, zuluFile);
        check (zuluIndex >= 0, "Z-to-B rename fixture starts with Zulu Pad");
        if (zuluIndex >= 0)
        {
            movedUpRows[(size_t) zuluIndex].name = "Beta Pad";
            movedUpRows[(size_t) zuluIndex].file = betaFile;
        }
        sortPresets (movedUpRows, Order::NameAZ);
        selectedFile = zuluFile;
        firstVisible = 18;
        const auto betaRow = followRename (movedUpRows, true, betaFile, selectedFile, 14, firstVisible);
        check (selectedFile == betaFile && betaRow == 1 && firstVisible == 1
                   && betaRow >= firstVisible && betaRow < firstVisible + 14,
               "Z-to-B rename scrolls upward to the new sorted row");

        auto nearbyRows = navigation;
        const auto nearbyOld = dir.getChildFile ("Middle 10.eurekapreset");
        const auto nearbyNew = dir.getChildFile ("Middle 10a.eurekapreset");
        const auto nearbyIndex = indexOfFile (nearbyRows, nearbyOld);
        if (nearbyIndex >= 0)
        {
            nearbyRows[(size_t) nearbyIndex].name = "Middle 10a";
            nearbyRows[(size_t) nearbyIndex].file = nearbyNew;
        }
        sortPresets (nearbyRows, Order::NameAZ);
        selectedFile = nearbyOld;
        firstVisible = 5;
        const auto nearbyRow = followRename (nearbyRows, true, nearbyNew, selectedFile, 14, firstVisible);
        check (nearbyRow >= firstVisible && nearbyRow < firstVisible + 14 && firstVisible == 5,
               "nearby rename keeps the existing viewport when the new row is already visible");

        std::vector<PresetInfo> filteredRows;
        for (const auto& info : renamedRows)
            if (presetMatches (info, "Pad"))
                filteredRows.push_back (info);
        sortPresets (filteredRows, Order::NameAZ);
        selectedFile = amberFile;
        firstVisible = 0;
        const auto filteredYellowRow = followRename (filteredRows, true, yellowFile, selectedFile, 16, firstVisible);
        check (filteredYellowRow >= 0
                   && presetMatches (filteredRows[(size_t) filteredYellowRow], "Pad")
                   && filteredYellowRow >= firstVisible && filteredYellowRow < firstVisible + 16
                   && selectedFile == yellowFile,
               "rename follows the selected file within the preserved matching search filter");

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
    // card (with the SMR4 jumper).
    {
        presets.setDirectory (dir);
        constexpr int part = 5;  // part 6
        auto filterOf = [&] (int v)
        {
            return get (processor, voiceCardId (v));
        };
        auto setFilter = [&] (int v, float card)
        {
            set (processor, voiceCardId (v), card);
        };
        auto same = [] (float a, float b) { return a == b; };
        for (int v = 0; v < kNumVoices; ++v)
        {
            set (processor, voicePartId (v), 1.0f);  // all on part 1
            setFilter (v, 0.0f);
        }

        // One voice: voice 2, an SMR4 with the 2-pole jumper.
        set (processor, voicePartId (1), (float) (part + 1));
        setFilter (1, 3.0f);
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
        setFilter (1, 0.0f);
        check (presets.load (part, solo).wasOk() && same (filterOf (1), 3.0f) && ! presets.isModified (part),
               "loading restores the hardware card and jumper");
        check (same (filterOf (0), 1.0f) && same (filterOf (2), 0.0f),
               "voices on other parts keep their filters");

        // Several voices with mixed cards.
        set (processor, voicePartId (1), 1.0f);
        for (int v : { 2, 3, 4 })
            set (processor, voicePartId (v), (float) (part + 1));
        setFilter (2, 0.0f);
        setFilter (3, 1.0f);
        setFilter (4, 2.0f);
        check (presets.save (part, "Filter Mix", {}, {}, {}, true).wasOk(), "save a three-voice part");
        const auto mix = dir.getChildFile ("Filter Mix.eurekapreset");
        for (int v : { 2, 3, 4 })
            setFilter (v, 3.0f);
        check (presets.load (part, mix).wasOk() && same (filterOf (2), 0.0f)
                   && same (filterOf (3), 1.0f) && same (filterOf (4), 2.0f),
               "each voice of the part gets its own card back, in voice order");

        // Moving a voice onto the part is not a change to the sound's settings.
        set (processor, voicePartId (5), (float) (part + 1));
        setFilter (5, 3.0f);
        check (! presets.isModified (part), "moving a voice onto the part does not mark it modified");
        // More voices than entries: wraps round.
        check (presets.load (part, mix).wasOk() && same (filterOf (5), 0.0f),
               "a fourth voice takes the first entry again");
        check (presets.load (part, solo).wasOk() && same (filterOf (2), 3.0f)
                   && same (filterOf (5), 3.0f),
               "a one-voice preset sets every voice on the part");

        // A preset from before the filter was stored leaves the cards alone.
        auto oldJson = juce::JSON::parse (mix);
        oldJson.getDynamicObject()->removeProperty ("filter");
        const auto old = dir.getChildFile ("Filter Old.eurekapreset");
        old.replaceWithText (juce::JSON::toString (oldJson));
        for (int v : { 2, 3, 4, 5 })
            setFilter (v, 1.0f);
        check (presets.load (part, old).wasOk() && same (filterOf (2), 1.0f)
                   && same (filterOf (5), 1.0f),
               "an old preset without \"filter\" leaves the cards as they are");
        check (presets.load (part, PresetManager::factoryPresets()[3].file).wasOk() && same (filterOf (3), 1.0f),
               "a factory program leaves the cards as they are");

        // A part with no voices writes no "filter".
        for (int v = 0; v < kNumVoices; ++v)
            set (processor, voicePartId (v), 1.0f);
        check (presets.save (part, "Filter None", {}, {}, {}, true).wasOk()
                   && ! juce::JSON::parse (dir.getChildFile ("Filter None.eurekapreset")).hasProperty ("filter"),
               "a part without voices saves no filter list");
        check (presets.load (part, dir.getChildFile ("Filter None.eurekapreset")).wasOk()
                   && same (filterOf (3), 1.0f),
               "... and loading it changes no card");

        // A multi keeps its own cards: the part presets it names do not override them.
        set (processor, voicePartId (2), (float) (part + 1));
        check (presets.load (part, mix).wasOk(), "(part 6 holds Filter Mix)");
        setFilter (2, 2.0f);
        check (presets.saveMulti ("Filter Multi", {}, {}, {}, true).wasOk(), "save a multi with a changed card");
        setFilter (2, 0.0f);
        check (presets.loadMulti (dir.getChildFile ("Multis").getChildFile ("Filter Multi.eurekamulti")).wasOk()
                   && same (filterOf (2), 2.0f) && ! presets.isModified (part),
               "loading a multi gives exactly its saved cards");

        // OPTIONS > PRESET CARDS on IGNORE (the default, as the hardware):
        // programs and multis play through the cards fitted now.
        processor.setLoadsPresetCards (false);
        setFilter (1, 1.0f);
        setFilter (2, 1.0f);
        check (presets.load (part, solo).wasOk() && same (filterOf (1), 1.0f),
               "PRESET CARDS IGNORE: a program keeps the fitted card");
        check (presets.loadMulti (dir.getChildFile ("Multis").getChildFile ("Filter Multi.eurekamulti")).wasOk()
                   && same (filterOf (2), 1.0f),
               "PRESET CARDS IGNORE: a multi keeps the fitted cards");
        processor.setDefaultCard (2);
        presets.initialiseAll();
        bool allSmr4 = true;
        for (int v = 0; v < kNumVoices; ++v)
            allSmr4 = allSmr4 && get (processor, voiceCardId (v)) == 2.0f;
        check (allSmr4, "INIT ALL PARTS fits the default card (SMR4) to every voice");
        bool allClean = true;
        for (int part = 0; part < kNumParts; ++part)
            allClean = allClean && ! presets.isModified (part);
        check (allClean, "INIT ALL PARTS marks the final default-card layout unmodified");
        {
            AmbikaAudioProcessor fresh;
            bool freshSmr4 = true;
            for (int v = 0; v < kNumVoices; ++v)
                freshSmr4 = freshSmr4 && get (fresh, voiceCardId (v)) == 2.0f;
            check (freshSmr4 && ! fresh.loadsPresetCards(), "a new instance starts with the default card, PRESET CARDS on IGNORE");
        }
        processor.setDefaultCard (0);
        processor.setLoadsPresetCards (true);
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


    // Hold MIDI delivery inside a parameter listener while an audio worker
    // renders the same notes as an untouched reference. A bulk load must not
    // expose a half-written patch to the engine.
    {
        AmbikaAudioProcessor candidate, reference;
        auto& library = candidate.presets();
        library.setDirectory(dir.getChildFile("render-transaction"));
        candidate.setExtrasMaster(false);
        for (int v = 0; v < kNumVoices; ++v)
            set(candidate, voicePartId(v), 1.f);
        set(candidate, partChannelId(0), 1.f);
        set(candidate, "filter_cutoff", 12.f);
        set(candidate, "filter_resonance", 48.f);
        check(library.save(0, "Transaction fixture", {}, {}, {}, false).wasOk()
            && library.assignMidiSlot(library.presetFile(0), 1, 42).wasOk(),
            "RENDER TRANSACTION: create isolated MIDI slot");
        juce::MemoryBlock target, initial;
        candidate.getStateInformation(target);
        set(candidate, "filter_cutoff", 110.f);
        set(candidate, "filter_resonance", 0.f);
        candidate.getStateInformation(initial);
        reference.setStateInformation(initial.getData(), (int)initial.getSize());
        candidate.prepareToPlay(48000.,512);
        reference.prepareToPlay(48000.,512);
        auto process = [](AmbikaAudioProcessor& p, juce::AudioBuffer<float>& audio,
                          bool note, bool program)
        {
            audio.clear();
            juce::MidiBuffer midi;
            if (note) midi.addEvent(juce::MidiMessage::noteOn(1,60,(juce::uint8)100),0);
            if (program)
            {
                midi.addEvent(juce::MidiMessage::controllerEvent(1,0,1),0);
                midi.addEvent(juce::MidiMessage::programChange(1,42),0);
            }
            p.processBlock(audio,midi);
        };
        juce::AudioBuffer<float> a(2,512), b(2,512);
        for (int i=0;i<8;++i)
        {
            process(candidate,a,i==0,i==7);
            process(reference,b,i==0,false);
        }
        struct RenderBarrier final : juce::AudioProcessorParameter::Listener
        {
            juce::WaitableEvent entered, rendered;
            std::atomic<bool> first {true}, completed {false};
            void parameterValueChanged(int,float) override
            {
                if (!first.exchange(false)) return;
                entered.signal();
                completed.store(rendered.wait(4000));
            }
            void parameterGestureChanged(int,bool) override {}
        };
        auto* resonance = candidate.parameters().getParameter("filter_resonance");
        for (int phase=0;phase<2;++phase)
        {
            RenderBarrier barrier;
            resonance->addListener(&barrier);
            double energy=0,maxError=0;
            bool finite=true, partial=false, entered=false;
            std::thread audioWorker([&] {
                entered=barrier.entered.wait(3000);
                if (entered)
                {
                    partial=get(candidate,"filter_cutoff")==12.f;
                    for(int i=0;i<8;++i)
                    {
                        process(candidate,a,false,false);
                        process(reference,b,false,false);
                        for(int c=0;c<2;++c)for(int j=0;j<512;++j)
                        {
                            const float x=a.getSample(c,j), y=b.getSample(c,j);
                            finite &= std::isfinite(x)&&std::isfinite(y);
                            energy+=double(y)*y;
                            maxError=juce::jmax(maxError,double(std::abs(x-y)));
                        }
                    }
                }
                barrier.rendered.signal();
            });
            if (phase==0)
            {
                for(int i=0;i<5;++i)
                {
                    juce::Thread::sleep(20);
                    juce::Timer::callPendingTimersSynchronously();
                }
            }
            else
                candidate.setStateInformation(target.getData(),(int)target.getSize());
            audioWorker.join();
            resonance->removeListener(&barrier);
            std::printf("RENDER TRANSACTION phase %d: entered %d partial %d completed %d energy %.9g max error %.9g\n",
                        phase,(int)entered,(int)partial,(int)barrier.completed.load(),energy,maxError);
            check(entered && partial && barrier.completed.load() && finite && energy>1e-5
                && maxError==0 && get(candidate,"filter_cutoff")==12.f
                && get(candidate,"filter_resonance")==48.f,
                phase==0 ? "RENDER TRANSACTION: MIDI delivery never exposes a partial patch"
                         : "RENDER TRANSACTION: project recall never exposes a partial patch");
            // On the next block both engines must accept the entire new patch,
            // not merely keep the old frame forever.
            reference.setStateInformation(target.getData(),(int)target.getSize());
            double committedError=0, committedEnergy=0;
            for(int i=0;i<8;++i)
            {
                process(candidate,a,false,false);
                process(reference,b,false,false);
                for(int c=0;c<2;++c)for(int j=0;j<512;++j)
                {
                    const float x=a.getSample(c,j), y=b.getSample(c,j);
                    committedError=juce::jmax(committedError,double(std::abs(x-y)));
                    committedEnergy+=double(y)*y;
                }
            }
            std::printf("RENDER TRANSACTION phase %d: committed energy %.9g max error %.9g\n",
                        phase,committedEnergy,committedError);
            check(committedEnergy>1e-5 && committedError==0,
                "RENDER TRANSACTION: completed patch applied with identical continuation");
            // Restore both to the original patch and recreate equivalent engine
            // history so the second phase independently tests state recall.
            candidate.setStateInformation(initial.getData(),(int)initial.getSize());
            reference.setStateInformation(initial.getData(),(int)initial.getSize());
            candidate.prepareToPlay(48000.,512);
            reference.prepareToPlay(48000.,512);
            for(int i=0;i<8;++i)
            {
                process(candidate,a,i==0,false);
                process(reference,b,i==0,false);
            }
        }
    }


    // Metadata is read by editors concurrently with DAW project recall.
    {
        AmbikaAudioProcessor p;
        auto& library = p.presets();
        library.setDirectory (dir.getChildFile ("metadata-concurrency"));
        std::array<juce::ValueTree, 2> states { juce::ValueTree ("Metadata"), juce::ValueTree ("Metadata") };
        std::array<PresetInfo, 2> expected;
        bool fixturesOk = true;
        for (int i = 0; i < 2; ++i)
        {
            const juce::String name = "Snapshot " + juce::String (i);
            fixturesOk &= library.save (0, name, { name }, name, name, false).wasOk();
            library.writeState (states[(size_t) i]);
            expected[(size_t) i] = library.currentInfo (0, StorageObjectType::Program);
            fixturesOk &= expected[(size_t) i].name == name;
        }
        check (fixturesOk, "concurrent metadata snapshot fixtures");
        std::atomic<bool> started { false }, stop { false };
        std::thread writer ([&]
        {
            started.store (true, std::memory_order_release);
            for (unsigned i = 0; ! stop.load (std::memory_order_acquire); ++i)
            {
                library.readState (states[i % 2]);
                std::this_thread::yield();
            }
        });
        while (! started.load (std::memory_order_acquire)) std::this_thread::yield();
        bool coherent = true;
        for (int i = 0; i < 2048; ++i)
        {
            const auto info = preset_sort::currentInfo (library, 0, StorageObjectType::Program);
            const auto matches = [&info] (const PresetInfo& ref)
            {
                return info.name == ref.name && info.file == ref.file && info.tags == ref.tags
                    && info.author == ref.author && info.comment == ref.comment;
            };
            coherent &= matches (expected[0]) || matches (expected[1]);
            coherent &= ! library.isModified (0);
        }
        stop.store (true, std::memory_order_release);
        writer.join();
        check (coherent, "preset metadata and modified baseline remain coherent during recall");
    }

    // Prepared numeric MIDI payloads must match the existing loader, with
    // no dependency on live APVTS values during preparation or application.
    {
        AmbikaAudioProcessor p;
        auto& library = p.presets();
        library.setDirectory(dir.getChildFile("prepared-midi"));
        p.setLoadsPresetCards (true);
        const auto equal = [](const MidiParameterImage& a, const MidiParameterImage& b)
        {
            return a.parts == b.parts && a.globals == b.globals;
        };
        int comparisons=0, failuresBefore=failures;
        long long parameterComparisons=0;
        const auto compare = [&](int bank, int slot, uint8_t mask)
        {
            auto image=library.captureMidiParameterImage();
            const auto original=image;
            PreparedMidiSlot prepared;
            const auto result=library.prepareMidiSlot(bank,slot,prepared);
            bool ok=result.wasOk() && equal(original,library.captureMidiParameterImage());
            std::array<const int*,kNumParts> pointers{};
            for(int i=0;i<kNumParts;++i) pointers[(size_t)i]=image.parts[(size_t)i].data();
            const auto* globals=image.globals.data();
            ok = ok && PresetManager::applyPreparedMidiSlot(prepared,mask,image,p.loadsPresetCards());
            for(int i=0;i<kNumParts;++i) ok &= pointers[(size_t)i]==image.parts[(size_t)i].data();
            ok &= globals==image.globals.data();
            const auto loaded=library.loadMidiProgram(bank,slot,mask);
            const auto actual=library.captureMidiParameterImage();
            if(!ok || loaded.failed() || !equal(image,actual))
            {
                std::printf("PREPARED MIDI discrepancy bank %d slot %d mask %u: prepare %s load %s\n",
                            bank,slot,(unsigned)mask,result.getErrorMessage().toRawUTF8(),loaded.getErrorMessage().toRawUTF8());
                for(size_t k=0;k<image.globals.size() && k<actual.globals.size();++k)
                    if(image.globals[k]!=actual.globals[k])
                        std::printf("  global %lld expected %.9g actual %.9g\n",(long long)k,image.globals[k],actual.globals[k]);
                check(false,"PREPARED MIDI: payload matches normal load");
            }
            ++comparisons;
            for(const auto& part:image.parts) parameterComparisons+=(long long)part.size();
            parameterComparisons+=(long long)image.globals.size();
        };
        for(int v=0;v<kNumVoices;++v)
        {
            set(p,voicePartId(v),(float)(v%3+1));
            set(p,voiceCardId(v),(float)(v%4));
        }
        for(const auto& info:PresetManager::factoryPresets())
        {
            const int slot=info.file.getFileNameWithoutExtension().getIntValue();
            compare(0,slot,(uint8_t)(1u<<(slot%6)));
        }
        check(comparisons==128 && failures==failuresBefore,"PREPARED MIDI: all 128 ROM programs match");
        // Native legacy PROGRAM: absent sequence values and filter fields
        // retain the current values; relative entries wrap over owned cards.
        const auto legacy=library.midiBankFile(1,42);
        legacy.getParentDirectory().createDirectory();
        check(legacy.replaceWithText(R"json({"format":"eureka-preset","version":1,"name":"Legacy","parameters":{"filter_cutoff":17},"filter":[{"card":2},{"mode":1,"flavour":2}]})json"),
            "PREPARED MIDI: create legacy fixture");
        for(int v=0;v<kNumVoices;++v) set(p,voicePartId(v),v%2==0?1.f:3.f);
        set(p,"seq1_step1",73.f);
        set(p,"p3_seq1_step1",91.f);
        compare(1,42,5);
        check(get(p,"seq1_step1")==73.f && get(p,"p3_seq1_step1")==91.f
            && get(p,voiceCardId(0))==2.f && get(p,voiceCardId(1))==2.f,
            "PREPARED MIDI: missing sequence values and relative filters preserved");
        compare(1,42,0);
        check(library.assignMidiSlot(legacy,0,7).wasOk(),"PREPARED MIDI: native override of ROM");
        compare(0,7,1);
        check(get(p,"filter_cutoff")==17.f,"PREPARED MIDI: override wins");
        const auto overrideFile=library.midiBankFile(0,7);
        check(overrideFile.replaceWithText("invalid JSON"),"PREPARED MIDI: malformed override fixture");
        auto unchanged=library.captureMidiParameterImage();
        PreparedMidiSlot invalid;
        check(library.prepareMidiSlot(0,7,invalid).failed()
            && library.loadMidiProgram(0,7,1).failed()
            && equal(unchanged,library.captureMidiParameterImage()),
            "PREPARED MIDI: malformed override is not ROM fallback");
        check(overrideFile.deleteFile(),"PREPARED MIDI: remove override");
        compare(0,7,1);
        check(get(p,"filter_cutoff")==0.f,"PREPARED MIDI: ROM fallback restored");
        check(library.prepareMidiSlot(52,0,invalid).failed()
            && library.prepareMidiSlot(1,128,invalid).failed()
            && library.prepareMidiSlot(1,43,invalid).failed()
            && library.prepareMidiSlot(26,43,invalid).failed(),
            "PREPARED MIDI: invalid addresses and empty slots rejected");

        if(!importedAlt.isEmpty())
        {
            check(library.assignMidiSlot(importedAlt[0],2,18).wasOk(),"PREPARED MIDI: imported PROGRAM slot");
            compare(2,18,0x2a);
        }
        else check(false,"PREPARED MIDI: imported PROGRAM fixture present");
        check(library.assignMidiSlot(importedMulti,26,9).wasOk(),"PREPARED MIDI: imported MULTI slot");
        set(p,kTempoId,112.f);
        compare(26,9,0);
        check(get(p,kTempoId)==133.f && get(p,partKeyHighId(0))==59.f,
            "PREPARED MIDI: hardware MULTI tempo and split");

        set(p,kTempoId,156.f);
        set(p,voicePartId(4),6.f);
        set(p,voiceCardId(4),3.f);
        set(p,partChannelId(4),12.f);
        set(p,"p6_filter_cutoff",36.f);
        check(library.saveMulti("Native prepared multi",{}, {}, {},false).wasOk()
            && library.assignMidiSlot(library.multiFile(),51,127).wasOk(),"PREPARED MIDI: native MULTI slot");
        set(p,kTempoId,90.f);
        set(p,voicePartId(4),1.f);
        set(p,voiceCardId(4),0.f);
        set(p,partChannelId(4),0.f);
        set(p,"p6_filter_cutoff",115.f);
        compare(51,127,0x3f);
        check(get(p,kTempoId)==156.f && get(p,voicePartId(4))==6.f && get(p,"p6_filter_cutoff")==36.f,
            "PREPARED MIDI: native MULTI restores global and part values");

        const auto oldMulti=library.midiBankFile(27,4);
        auto json=juce::JSON::parse(library.midiBankFile(51,127).loadFileAsString());
        auto multi=json.getProperty("multi",{});
        if(auto* obj=multi.getDynamicObject())
        {
            obj->removeProperty(partChannelId(4));
            obj->removeProperty(kTempoId);
            obj->removeProperty(kExtrasMasterId);
        }
        oldMulti.getParentDirectory().createDirectory();
        check(oldMulti.replaceWithText(juce::JSON::toString(json)),"PREPARED MIDI: legacy MULTI fixture");
        compare(27,4,0);
        check(get(p,partChannelId(4))==0.f && get(p,kTempoId)==120.f,
            "PREPARED MIDI: legacy MULTI defaults");


        // PRESET CARDS is evaluated at selection time, not bank preparation.
        for (bool preparationPolicy : { false, true })
        {
            p.setLoadsPresetCards (preparationPolicy);
            auto cached = library.prepareMidiBank();
            p.setLoadsPresetCards (! preparationPolicy);
            for (const auto address : { std::pair{1,42}, std::pair{51,127} })
            {
                for (int v = 0; v < kNumVoices; ++v)
                {
                    set (p, voicePartId (v), 1.f);
                    set (p, voiceCardId (v), 0.f);
                }
                auto image = library.captureMidiParameterImage();
                const auto* slot = cached->lookup (address.first, address.second);
                const bool load = p.loadsPresetCards();
                const bool applied = slot && PresetManager::applyPreparedMidiSlot (*slot, 1, image, load);
                const auto result = library.loadMidiProgram (address.first, address.second, 1);
                const int voice = address.first == 1 ? 0 : 4;
                const float expectedCard = load ? (address.first == 1 ? 2.f : 3.f) : 0.f;
                check (applied && result.wasOk() && equal (image, library.captureMidiParameterImage())
                           && get (p, voiceCardId (voice)) == expectedCard,
                       "prepared program/multi honours changed PRESET CARDS policy");
            }
        }
        p.setLoadsPresetCards (true);

        // Build two immutable bank generations from the observed files.
        // Old readers keep their generation alive while a replacement is
        // prepared on the owner thread, with no refcounting in lookup.
        const auto badSlot=library.midiBankFile(1,43);
        check(badSlot.replaceWithText("bad JSON"),"PREPARED BANK: malformed user slot");
        check(overrideFile.replaceWithText("bad JSON"),"PREPARED BANK: malformed ROM override");
        const auto unrelated=badSlot.getSiblingFile("999.eurekapreset");
        check(unrelated.replaceWithText("ignored"),"PREPARED BANK: invalid filename fixture");
        auto firstBank=library.prepareMidiBank();
        using SlotStatus=PreparedMidiSlotStatus;
        check(firstBank && firstBank->readyCount()==132 && firstBank->invalidCount()==2
            && firstBank->status(0,7)==SlotStatus::Invalid && !firstBank->lookup(0,7)
            && firstBank->status(1,43)==SlotStatus::Invalid && !firstBank->lookup(1,43)
            && firstBank->status(1,44)==SlotStatus::Missing && firstBank->status(52,0)==SlotStatus::Unsupported
            && firstBank->status(1,128)==SlotStatus::Unsupported,
            "PREPARED BANK: exact address inventory and invalid override semantics");
        auto beforeBank=library.captureMidiParameterImage();
        auto referenceBank=beforeBank;
        const auto* cachedLegacy=firstBank->lookup(1,42);
        check(cachedLegacy && PresetManager::applyPreparedMidiSlot(*cachedLegacy,5,referenceBank,p.loadsPresetCards()),
            "PREPARED BANK: apply frozen native payload");
        check(overrideFile.deleteFile() && badSlot.deleteFile()
            && legacy.replaceWithText(R"json({"format":"eureka-preset","version":1,"name":"Updated","parameters":{"filter_cutoff":88}})json"),
            "PREPARED BANK: change on-disk bank generation");
        std::atomic<bool> go{false}, readersOk{true};
        std::array<std::thread,4> readers;
        for(auto& reader:readers)
            reader=std::thread([&]{
                auto image=beforeBank;
                while(!go.load(std::memory_order_acquire)) std::this_thread::yield();
                for(int i=0;i<1024;++i)
                {
                    const auto* slot=firstBank->lookup(1,42);
                    if(slot!=cachedLegacy || !slot || !PresetManager::applyPreparedMidiSlot(*slot,5,image,p.loadsPresetCards())
                        || !equal(image,referenceBank))
                        readersOk.store(false,std::memory_order_relaxed);
                }
            });
        go.store(true,std::memory_order_release);
        const auto secondBank=library.prepareMidiBank();
        for(auto& reader:readers) reader.join();
        auto newImage=beforeBank;
        const auto* updated=secondBank->lookup(1,42);
        check(readersOk.load() && secondBank->readyCount()==133 && secondBank->invalidCount()==0
            && firstBank->status(0,7)==SlotStatus::Invalid
            && secondBank->status(0,7)==SlotStatus::Ready
            && secondBank->status(1,43)==SlotStatus::Missing
            && updated && updated!=cachedLegacy
            && PresetManager::applyPreparedMidiSlot(*updated,5,newImage,p.loadsPresetCards())
            && !equal(newImage,referenceBank)
            && equal(beforeBank,library.captureMidiParameterImage()),
            "PREPARED BANK: 4096 concurrent frozen applications across replacement preparation");
        check(library.loadMidiProgram(1,42,5).wasOk()
            && equal(newImage,library.captureMidiParameterImage()),
            "PREPARED BANK: replacement matches live loader");
        std::printf("PREPARED BANK TOTAL: %lld addresses, %lld first ready, %lld second ready, 4096 concurrent applications\n",
                    (long long)PreparedMidiBank::addressCount,(long long)firstBank->readyCount(),(long long)secondBank->readyCount());

        PreparedMidiSlot frozen;
        auto oldImage=library.captureMidiParameterImage(), expectedImage=oldImage;
        check(library.prepareMidiSlot(1,42,frozen).wasOk()
            && PresetManager::applyPreparedMidiSlot(frozen,1,expectedImage,p.loadsPresetCards())
            && legacy.deleteFile()
            && PresetManager::applyPreparedMidiSlot(frozen,1,oldImage,p.loadsPresetCards())
            && equal(oldImage,expectedImage)
            && library.prepareMidiSlot(1,42,invalid).failed(),
            "PREPARED MIDI: frozen payload remains valid after file removal");
        auto malformed=oldImage;
        malformed.parts[0].clear();
        const auto beforeMalformed=malformed;
        check(!PresetManager::applyPreparedMidiSlot(frozen,1,malformed,p.loadsPresetCards())
            && equal(malformed,beforeMalformed),"PREPARED MIDI: invalid image rejected before mutation");
        std::printf("PREPARED MIDI TOTAL: %d comparisons, %lld numeric values, %d failures\n",
                    comparisons,parameterComparisons,failures-failuresBefore);
        check(failures==failuresBefore,"PREPARED MIDI: complete equivalence suite");
    }


    // A host preparing a bank while the editor selects another folder
    // must get one coherent root, not slots assembled from two libraries.
    {
        AmbikaAudioProcessor p;
        auto& library = p.presets();
        const auto first = dir.getChildFile ("bank-folder-A");
        const auto second = dir.getChildFile ("bank-folder-B");
        for (const auto& root : { first, second })
        {
            library.setDirectory (root);
            for (int bank : { 1, 2 })
            {
                const auto slot = library.midiBankFile (bank, 42);
                slot.getParentDirectory().createDirectory();
                check (slot.replaceWithText (R"json({"format":"eureka-preset","version":1,"name":"Folder snapshot","parameters":{"filter_cutoff":17}})json"),
                       "bank folder snapshot fixture");
            }
        }
        std::atomic<bool> stop { false }, started { false };
        std::thread writer ([&]
        {
            started.store (true, std::memory_order_release);
            while (! stop.load (std::memory_order_acquire))
            {
                library.setDirectory (first);
                library.setDirectory (second);
                std::this_thread::yield();
            }
        });
        while (! started.load (std::memory_order_acquire)) std::this_thread::yield();
        bool coherent = true;
        for (int repeat = 0; repeat < 8; ++repeat)
        {
            auto bank = library.prepareMidiBank();
            const auto* a = bank->identity (PreparedMidiBank::slotsPerBank + 42);
            const auto* b = bank->identity (2 * PreparedMidiBank::slotsPerBank + 42);
            coherent &= a && b && ((a->program.file.isAChildOf (first) && b->program.file.isAChildOf (first))
                                   || (a->program.file.isAChildOf (second) && b->program.file.isAChildOf (second)));
        }
        stop.store (true, std::memory_order_release);
        writer.join();
        check (coherent, "prepared bank uses one folder snapshot during concurrent selection");
    }

    // Prepared render-session path: compare timestamped MIDI
    // to an explicit ordinary preset load at exactly the same boundary.
    // The VST3 wrapper now prewarms and enters this session at lifecycle boundaries.
    {
        for(double fs : {44100.,48000.,96000.})
        {
            AmbikaAudioProcessor candidate, reference;
            const auto folder=dir.getChildFile("prepared-render");
            candidate.presets().setDirectory(folder);
            reference.presets().setDirectory(folder);
            candidate.setExtrasMaster(false);
            for(int v=0;v<kNumVoices;++v) set(candidate,voicePartId(v),1.f);
            set(candidate,partChannelId(0),1.f);
            set(candidate,"filter_cutoff",23.f);
            check(candidate.presets().save(0,"Prepared Render User",{}, {}, {},true).wasOk()
                && candidate.presets().assignMidiSlot(candidate.presets().presetFile(0),1,42,true).wasOk(),
                "PREPARED RENDER: create user program");
            set(candidate,"filter_cutoff",89.f);
            set(candidate,kTempoId,143.f);
            check(candidate.presets().saveMulti("Prepared Render Multi",{}, {}, {},true).wasOk()
                && candidate.presets().assignMidiSlot(candidate.presets().multiFile(),26,4,true).wasOk(),
                "PREPARED RENDER: create user multi");
            set(candidate,"filter_cutoff",127.f);
            set(candidate,kTempoId,120.f);
            juce::MemoryBlock initial;
            candidate.getStateInformation(initial);
            reference.setStateInformation(initial.getData(),(int)initial.getSize());
            candidate.prepareToPlay(fs,512);
            reference.prepareToPlay(fs,512);
            check(candidate.beginPreparedMidiRender(),"PREPARED RENDER: explicit quiescent preparation");
            bool valid=true;
            double energy=0,maxError=0;
            long long compared=0;
            auto render = [](AmbikaAudioProcessor& p,int count,
                             std::initializer_list<std::pair<int,juce::MidiMessage>> events)
            {
                juce::AudioBuffer<float> audio(2,count);
                audio.clear();
                juce::MidiBuffer midi;
                for(const auto& event:events) midi.addEvent(event.second,event.first);
                p.processBlock(audio,midi);
                return audio;
            };
            auto compare = [&](const juce::AudioBuffer<float>& a, int offset,
                               const juce::AudioBuffer<float>& b)
            {
                for(int c=0;c<2;++c)for(int i=0;i<b.getNumSamples();++i)
                {
                    const float x=a.getSample(c,i+offset),y=b.getSample(c,i);
                    valid &= std::isfinite(x)&&std::isfinite(y);
                    energy+=double(y)*y;
                    maxError=juce::jmax(maxError,double(std::abs(x-y)));
                    ++compared;
                }
            };
            const auto note=juce::MidiMessage::noteOn(1,60,(juce::uint8)100);
            auto a=render(candidate,512,{{0,note}});
            compare(a,0,render(reference,512,{{0,note}}));
            for(int i=0;i<5;++i)
            {
                a=render(candidate,512,{});
                compare(a,0,render(reference,512,{}));
            }
            // Two program changes in one block, both with nonzero offsets.
            a=render(candidate,512,{{17,juce::MidiMessage::programChange(1,7)},
                {301,juce::MidiMessage::controllerEvent(1,0,1)},
                {301,juce::MidiMessage::programChange(1,42)}});
            compare(a,0,render(reference,17,{}));
            check(reference.presets().loadMidiProgram(0,7,1).wasOk(),"PREPARED RENDER: reference ROM");
            compare(a,17,render(reference,284,{}));
            check(reference.presets().loadMidiProgram(1,42,1).wasOk(),"PREPARED RENDER: reference user slot");
            compare(a,301,render(reference,211,{}));
            for(int i=0;i<8;++i)
            {
                a=render(candidate,512,{});
                compare(a,0,render(reference,512,{}));
            }
            // Explicit VST3 parameter points retain offsets and repeated-value
            // writes. At sample 256, bank/program must be applied before the
            // automation point, even though APVTS already contains that value.
            auto* cutoffParameter = candidate.parameters().getParameter ("filter_cutoff");
            check (cutoffParameter != nullptr, "PREPARED AUTOMATION: cutoff parameter exists");
            if (cutoffParameter != nullptr)
            {
                candidate.beginVST3ParameterChanges (false);
                candidate.addVST3ParameterPoint (cutoffParameter,
                                                  cutoffParameter->convertTo0to1 (127.f), 256);
                a = render (candidate, 512, {
                    {256, juce::MidiMessage::controllerEvent (1, 0, 0)},
                    {256, juce::MidiMessage::programChange (1, 7)} });
                compare (a, 0, render (reference, 256, {}));
                check (reference.presets().loadMidiProgram (0, 7, 1).wasOk(),
                       "PREPARED AUTOMATION: reference same-offset PROGRAM");
                set (reference, "filter_cutoff", 127.f);
                compare (a, 256, render (reference, 256, {}));
                check (maxError == 0, "PREPARED AUTOMATION: bank/PROGRAM precede repeated-value automation at same offset");

                // A parameter-only flush is carried to the next audio block
                // and is applied at offset zero, irrespective of point offset.
                candidate.beginVST3ParameterChanges (true);
                candidate.addVST3ParameterPoint (cutoffParameter,
                                                  cutoffParameter->convertTo0to1 (77.f), 400);
                candidate.beginVST3ParameterChanges (false);
                a = render (candidate, 512, {});
                set (reference, "filter_cutoff", 77.f);
                compare (a, 0, render (reference, 512, {}));
                check (maxError == 0, "PREPARED AUTOMATION: parameter-only flush applies at next block boundary");
            }
            // A later, changed APVTS value must win without reverting all
            // the other render-local program values.
            set(candidate,"filter_cutoff",42.f);
            set(reference,"filter_cutoff",42.f);
            a=render(candidate,512,{});
            compare(a,0,render(reference,512,{}));
            // Multi load changes all six parts and clock configuration.
            a=render(candidate,512,{{127,juce::MidiMessage::controllerEvent(1,0,26)},
                {127,juce::MidiMessage::programChange(1,4)}});
            compare(a,0,render(reference,127,{}));
            check(reference.presets().loadMidiProgram(26,4,0).wasOk(),"PREPARED RENDER: reference multi");
            compare(a,127,render(reference,385,{}));
            // Root selector has no timestamp; same-offset bank must win.
            candidate.setCurrentProgram(7);
            check(reference.presets().loadMidiProgram(0,7,1).wasOk(),"PREPARED RENDER: reference root");
            a=render(candidate,512,{{0,juce::MidiMessage::controllerEvent(1,0,0)}});
            compare(a,0,render(reference,512,{}));
            // Current setup is non-destructive; invalid slot remains no-op.
            candidate.setCurrentProgram(128);
            a=render(candidate,512,{{0,juce::MidiMessage::controllerEvent(1,0,1)},
                {91,juce::MidiMessage::programChange(1,99)}});
            compare(a,0,render(reference,512,{}));
            // Stop the audio reader and reconcile the final image, including
            // a host edit after the final block. The multi file is deliberately
            // deleted: the frozen metadata/baselines must survive.
            set(candidate,"filter_cutoff",51.f);
            set(reference,"filter_cutoff",51.f);
            check(candidate.presets().midiBankFile(26,4).deleteFile(),
                  "PREPARED COMMIT: remove previously loaded slot");
            juce::MemoryBlock activeState, activeReference;
            candidate.getStateInformation(activeState);
            reference.getStateInformation(activeReference);
            auto ax=juce::AudioProcessor::getXmlFromBinary(activeState.getData(),(int)activeState.getSize());
            auto ar=juce::AudioProcessor::getXmlFromBinary(activeReference.getData(),(int)activeReference.getSize());
            if (ax && ar)
            {
                int differences = 0;
                describeStateDifference (juce::ValueTree::fromXml (*ax), juce::ValueTree::fromXml (*ar), "project", differences);
                std::printf ("ACTIVE STATE DIFF %.0f Hz: %d differences\n", fs, differences);
            }

            check(ax && ar && juce::ValueTree::fromXml(*ax).isEquivalentTo(juce::ValueTree::fromXml(*ar)),
                  "ACTIVE STATE: frozen identities, post-block automation and serialized MULTI baseline");
            check(candidate.commitPreparedMidiRender().wasOk(),"PREPARED COMMIT: quiescent writeback");
            const auto candidateImage=candidate.presets().captureMidiParameterImage();
            const auto referenceImage=reference.presets().captureMidiParameterImage();
            bool identities=candidateImage.parts==referenceImage.parts && candidateImage.globals==referenceImage.globals;
            for(int p=0;p<kNumParts;++p)
                identities &= candidate.presets().presetFile(p)==reference.presets().presetFile(p)
                    && candidate.presets().presetName(p)==reference.presets().presetName(p)
                    && candidate.presets().presetTags(p)==reference.presets().presetTags(p)
                    && candidate.presets().presetAuthor(p)==reference.presets().presetAuthor(p)
                    && candidate.presets().isModified(p)==reference.presets().isModified(p);
            identities &= candidate.presets().multiName()==reference.presets().multiName()
                && candidate.presets().multiFile()==reference.presets().multiFile()
                && candidate.presets().multiTags()==reference.presets().multiTags()
                && candidate.presets().isMultiModified()==reference.presets().isMultiModified();
            check(identities && candidate.presets().isModified(0) && candidate.presets().isMultiModified(),
                  "PREPARED COMMIT: all parameters, identities and modification baselines match");
            juce::MemoryBlock candidateState,referenceState;
            candidate.getStateInformation(candidateState);
            reference.getStateInformation(referenceState);
            auto cx=juce::AudioProcessor::getXmlFromBinary(candidateState.getData(),(int)candidateState.getSize());
            auto rx=juce::AudioProcessor::getXmlFromBinary(referenceState.getData(),(int)referenceState.getSize());
            check(cx && rx && juce::ValueTree::fromXml(*cx).isEquivalentTo(juce::ValueTree::fromXml(*rx)),
                  "PREPARED COMMIT: serialized project state matches ordinary loader");

            // A root announcement before preparation survives the generation
            // boundary; the last root wins and sample-zero bank MIDI still
            // precedes that root at the first prepared block boundary.
            candidate.setCurrentProgram(11);
            candidate.setCurrentProgram(7);
            check(candidate.beginPreparedMidiRender(),"PREPARED COMMIT: begin second session");
            a=render(candidate,512,{{0,juce::MidiMessage::controllerEvent(1,0,0)}});
            check(reference.presets().loadMidiProgram(0,7,1).wasOk(),"PREPARED COMMIT: reference second session");
            compare(a,0,render(reference,512,{}));
            candidate.setStateInformation(initial.getData(),(int)initial.getSize());
            reference.setStateInformation(initial.getData(),(int)initial.getSize());
            a=render(candidate,512,{});
            compare(a,0,render(reference,512,{}));
            for(int i=0;i<8;++i)
            {
                a=render(candidate,512,{});
                compare(a,0,render(reference,512,{}));
            }
            check(candidate.commitPreparedMidiRender().wasOk(),"PREPARED COMMIT: commit after recall");
            candidate.getStateInformation(candidateState);
            reference.getStateInformation(referenceState);
            cx=juce::AudioProcessor::getXmlFromBinary(candidateState.getData(),(int)candidateState.getSize());
            rx=juce::AudioProcessor::getXmlFromBinary(referenceState.getData(),(int)referenceState.getSize());
            check(cx && rx && juce::ValueTree::fromXml(*cx).isEquivalentTo(juce::ValueTree::fromXml(*rx)),
                  "PREPARED COMMIT: recall invalidates old identities");
            std::printf("PREPARED RENDER %.0f Hz: %lld samples energy %.9g max error %.9g\n",
                        fs,compared,energy,maxError);
            check(valid && energy>1e-5 && maxError==0,
                "PREPARED RENDER: exact audio at explicit event boundaries, automation and recall");
        }
    }


#if defined(AMBIKA_TEST_ROOT_MAILBOX)
    // Run the competing control operation immediately after the prepared
    // consumer claims a root and before it applies the sample-zero event.
    {
        AmbikaAudioProcessor p;
        p.presets().setDirectory (dir.getChildFile ("prepared-root-ordering"));
        p.setReceivesPrograms (true);
        set (p, partChannelId (0), 1.f);
        p.prepareToPlay (48000., 64);
        check (p.beginPreparedMidiRender(), "PREPARED ROOT: begin session");

        auto checkBlock = [&] (void (*afterClaim)(AmbikaAudioProcessor&), int selected,
                               const char* preset, const char* message)
        {
            p.setPreparedRootClaimHookForTest (afterClaim);
            juce::AudioBuffer<float> audio (2, 64);
            audio.clear();
            juce::MidiBuffer midi;
            p.processBlock (audio, midi);
            p.setPreparedRootClaimHookForTest (nullptr);

            juce::MemoryBlock state;
            p.getStateInformation (state);
            const auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
            const auto tree = xml ? juce::ValueTree::fromXml (*xml) : juce::ValueTree();
            const auto file = tree.getChildWithName ("Presets").getChildWithProperty ("index", 0)
                                  .getProperty ("file").toString();
            check (p.getCurrentProgram() == selected && file.endsWithIgnoreCase (preset), message);
        };

        p.setCurrentProgram (7);
        checkBlock ([] (AmbikaAudioProcessor& host) { host.setCurrentProgram (128); }, 128, "007.PRO",
                    "PREPARED ROOT: current setup after claim keeps its selection");
        p.setCurrentProgram (11);
        checkBlock ([] (AmbikaAudioProcessor& host) { host.setCurrentProgram (12); }, 12, "011.PRO",
                    "PREPARED ROOT: replacement after claim keeps its selection");
        checkBlock (nullptr, 12, "012.PRO", "PREPARED ROOT: replacement plays on the next block");
        p.setCurrentProgram (7);
        checkBlock ([] (AmbikaAudioProcessor& host) {
            host.setReceivesPrograms (false);
            host.setReceivesPrograms (true);
        }, 7, "012.PRO", "PREPARED ROOT: changing receive generation discards a claimed program");
        p.setCurrentProgram (11);
        checkBlock (nullptr, 11, "011.PRO", "PREPARED ROOT: new generation receives programs");
        p.endPreparedMidiRender();
    }
#endif

    // Exercise the live policy through both prepared event routes, not just
    // the numeric bank helper. The cached program contains SMR4 cards;
    // toggling PRESET CARDS after preparation must decide at application.
    {
        for (bool preparationPolicy : {false, true})
            for (bool rootSelector : {false, true})
            {
                AmbikaAudioProcessor p;
                const auto folder = dir.getChildFile ("prepared-card-policy-live");
                auto& library = p.presets();
                library.setDirectory (folder);
                p.setReceivesPrograms (true);
                p.setExtrasMaster (false);
                set (p, partChannelId (0), 1.f);
                for (int v = 0; v < kNumVoices; ++v)
                {
                    set (p, voicePartId (v), 1.f);
                    set (p, voiceCardId (v), 2.f);
                }
                set (p, "filter_cutoff", 33.f);
                const auto saved = library.save (0, "Live card policy", {}, {}, {}, true);
                const auto assigned = saved.wasOk()
                    && library.assignMidiSlot (library.presetFile (0), 1, 42, true).wasOk();
                check (assigned, "PREPARED CARD POLICY: create stored SMR4 program");
                if (! assigned) continue;
                for (int v = 0; v < kNumVoices; ++v)
                    set (p, voiceCardId (v), 0.f);
                set (p, "filter_cutoff", 91.f);
                const auto previousPolicy = p.loadsPresetCards();
                const juce::ScopeGuard restorePolicy { [&p, previousPolicy] { p.setLoadsPresetCards (previousPolicy); } };
                p.setLoadsPresetCards (preparationPolicy);
                p.prepareToPlay (48000., 64);
                const bool prepared = p.beginPreparedMidiRender();
                check (prepared, "PREPARED CARD POLICY: cache bank before changing policy");
                if (! prepared) { p.releaseResources(); continue; }

                const bool load = ! preparationPolicy;
                p.setLoadsPresetCards (load);
                juce::AudioBuffer<float> audio (2, 64);
                audio.clear();
                juce::MidiBuffer midi;
                if (rootSelector)
                {
                    p.setCurrentProgram (42);
                    midi.addEvent (juce::MidiMessage::controllerEvent (1, 0, 1), 0);
                }
                else
                {
                    midi.addEvent (juce::MidiMessage::controllerEvent (1, 0, 1), 17);
                    midi.addEvent (juce::MidiMessage::programChange (1, 42), 17);
                }
                midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 32);
                p.processBlock (audio, midi);
                bool finite = true;
                for (int c = 0; c < audio.getNumChannels(); ++c)
                    for (int n = 0; n < audio.getNumSamples(); ++n)
                        finite &= std::isfinite (audio.getSample (c, n));
                const auto committed = p.commitPreparedMidiRender();
                bool cards = true;
                for (int v = 0; v < kNumVoices; ++v)
                    cards &= get (p, voiceCardId (v)) == (load ? 2.f : 0.f);
                check (committed.wasOk() && finite && cards
                           && get (p, "filter_cutoff") == 33.f
                           && library.presetName (0) == "Live card policy"
                           && library.presetFile (0) == library.midiBankFile (1, 42),
                       juce::String ("PREPARED CARD POLICY: ") + (rootSelector ? "root " : "MIDI ")
                         + (load ? "LOAD" : "IGNORE") + " after preparation");
                p.releaseResources();
            }
    }

    // VST3 lifecycle bridge: preparation is a control-thread operation,
    // processing uses the prepared session, and stop commits before restart.
    {
        AmbikaAudioProcessor p;
        const auto folder = dir.getChildFile ("prepared-lifecycle");
        p.presets().setDirectory (folder);
        p.setExtrasMaster (false);
        for (int v = 0; v < kNumVoices; ++v)
            set (p, voicePartId (v), 1.f);
        set (p, partChannelId (0), 1.f);
        set (p, "filter_cutoff", 33.f);
        check (p.presets().save (0, "Lifecycle Program", {}, {}, {}, true).wasOk()
               && p.presets().assignMidiSlot (p.presets().presetFile (0), 1, 12, true).wasOk(),
               "OFFLINE LIFECYCLE: create isolated slot");
        p.prepareToPlay (48000., 256);
        check (p.prepareOfflineMidiBank() && p.offlinePreparationAvailable(),
               "OFFLINE LIFECYCLE: prewarm immutable bank outside processing");
        check (p.beginOfflineProcessing(), "OFFLINE LIFECYCLE: begin from prepared bank");
        juce::AudioBuffer<float> audio (2, 256);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 0, 1), 64);
        midi.addEvent (juce::MidiMessage::programChange (1, 12), 64);
        midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 64);
        p.processBlock (audio, midi);
        check (p.finishOfflineProcessing(), "OFFLINE LIFECYCLE: stop reconciles and commits");
        check (p.presets().presetName (0) == "Lifecycle Program" && get (p, "filter_cutoff") == 33.f,
               "OFFLINE LIFECYCLE: committed identity and effective image survive stop");
        check (p.beginOfflineProcessing(), "OFFLINE LIFECYCLE: restart prepares a fresh generation");
        audio.clear();
        midi.clear();
        p.processBlock (audio, midi);
        check (p.finishOfflineProcessing(), "OFFLINE LIFECYCLE: second stop commits");
        check (p.presets().presetName (0) == "Lifecycle Program" && get (p, "filter_cutoff") == 33.f,
               "OFFLINE LIFECYCLE: stop/restart does not revert to stale APVTS state");
        p.releaseResources();
        check (p.prepareOfflineMidiBank(), "OFFLINE LIFECYCLE: deactivate/reactivate can prewarm again");
        p.releaseResources();
    }
    // Normal lifecycle entry refreshes an invalidated prewarmed library.
    // Folder and slot edits during an active session never replace its bank.
    {
        AmbikaAudioProcessor p;
        auto& library = p.presets();
        library.setUseTrash (false);
        p.setExtrasMaster (false);
        for (int v = 0; v < kNumVoices; ++v) set (p, voicePartId (v), 1.f);
        set (p, partChannelId (0), 1.f);
        const auto a = dir.getChildFile ("bank-revision-A");
        const auto b = dir.getChildFile ("bank-revision-B");
        const auto make = [&] (const juce::File& root, const juce::String& name, int cutoff)
        {
            library.setDirectory (root);
            set (p, "filter_cutoff", (float) cutoff);
            return library.save (0, name, {}, {}, {}, true).wasOk()
                && library.assignMidiSlot (library.presetFile (0), 1, 12, true).wasOk();
        };
        const bool fixtures = make (a, "Bank A", 27) && make (b, "Bank B", 73);
        check (fixtures, "BANK REVISION: independent slot fixtures");
        if (fixtures)
        {
            p.prepareToPlay (48000., 64);
            library.setDirectory (a);
            const bool warmed = p.prepareOfflineMidiBank();
            const auto revision = library.midiBankRevision();
            library.setDirectory (a);
            check (warmed && library.midiBankRevision() == revision,
                   "BANK REVISION: selecting the same root does not invalidate");
            library.setDirectory (b);
            check (library.midiBankRevision() != revision,
                   "BANK REVISION: folder switch invalidates prewarmed generation");
            const auto play = [&] (const juce::String& name, int cutoff)
            {
                juce::AudioBuffer<float> audio (2, 64);
                audio.clear();
                juce::MidiBuffer midi;
                midi.addEvent (juce::MidiMessage::controllerEvent (1, 0, 1), 0);
                midi.addEvent (juce::MidiMessage::programChange (1, 12), 0);
                p.processBlock (audio, midi);
                return p.finishOfflineProcessing() && library.presetName (0) == name
                    && get (p, "filter_cutoff") == (float) cutoff;
            };
            const bool began = p.beginOfflineProcessing();
            // A switch after lifecycle entry cannot replace the frozen B bank.
            library.setDirectory (a);
            check (began && play ("Bank B", 73),
                   "BANK REVISION: refresh B at entry, retain it while active");

            const bool warmedA = p.prepareOfflineMidiBank();
            const auto beforeEdit = library.midiBankRevision();
            const bool replaced = make (a, "Bank A updated", 49);
            check (warmedA && replaced && library.midiBankRevision() != beforeEdit,
                   "BANK REVISION: overwriting a slot invalidates prewarm");
            const bool beganUpdated = p.beginOfflineProcessing();
            check (beganUpdated && play ("Bank A updated", 49),
                   "BANK REVISION: next normal lifecycle reads the replacement");
            p.releaseResources();
        }
    }

    // MULTI can change direct routing and the gain enable at a nonzero
    // sample offset. Verify main and enabled direct bus, including the
    // portions where the direct bus was not routed.
    {
        AmbikaAudioProcessor candidate,reference;
        const auto folder=dir.getChildFile("prepared-render-direct");
        candidate.presets().setDirectory(folder);
        reference.presets().setDirectory(folder);
        auto layout=candidate.getBusesLayout();
        layout.outputBuses.set(1,juce::AudioChannelSet::stereo());
        const bool buses=candidate.setBusesLayout(layout) && reference.setBusesLayout(layout);
        check(buses && candidate.getTotalNumOutputChannels()==4,"PREPARED DIRECT: enable one stereo voice bus");
        if(buses)
        {
            candidate.setAllExtras(false);
            for(int v=0;v<kNumVoices;++v) set(candidate,voicePartId(v),v==0?1.f:0.f);
            set(candidate,partChannelId(0),1.f);
            set(candidate,voiceOutputId(0),0.f);
            set(candidate,kOutputGainId,-12.f);
            check(candidate.presets().saveMulti("Main only",{}, {}, {},false).wasOk()
                && candidate.presets().assignMidiSlot(candidate.presets().multiFile(),26,1).wasOk(),
                "PREPARED DIRECT: main-only MULTI");
            candidate.setExtra(AdditionId::MixOnly,false);
            candidate.setExtra(AdditionId::OutputGain,true);
            set(candidate,voiceOutputId(0),1.f);
            check(candidate.presets().saveMulti("Direct",{}, {}, {},false).wasOk()
                && candidate.presets().assignMidiSlot(candidate.presets().multiFile(),26,2).wasOk(),
                "PREPARED DIRECT: direct/gain MULTI");
            check(candidate.presets().loadMidiProgram(26,1,0).wasOk(),"PREPARED DIRECT: initial main");
            juce::MemoryBlock initial;
            candidate.getStateInformation(initial);
            reference.setStateInformation(initial.getData(),(int)initial.getSize());
            candidate.prepareToPlay(48000.,512);
            reference.prepareToPlay(48000.,512);
            check(candidate.beginPreparedMidiRender(),"PREPARED DIRECT: prepare");
            auto render=[](AmbikaAudioProcessor& p,int count,
                std::initializer_list<std::pair<int,juce::MidiMessage>> events)
            {
                juce::AudioBuffer<float> audio(4,count);
                audio.clear();
                juce::MidiBuffer midi;
                for(const auto& event:events) midi.addEvent(event.second,event.first);
                p.processBlock(audio,midi);
                return audio;
            };
            double maxError=0,mainEnergy=0,directEnergy=0;
            bool finite=true;
            long long compared=0;
            auto compare=[&](const juce::AudioBuffer<float>& a,int offset,const juce::AudioBuffer<float>& b)
            {
                for(int c=0;c<4;++c)for(int j=0;j<b.getNumSamples();++j)
                {
                    const float x=a.getSample(c,j+offset),y=b.getSample(c,j);
                    maxError=juce::jmax(maxError,double(std::abs(x-y)));
                    finite &= std::isfinite(x)&&std::isfinite(y);
                    (c<2?mainEnergy:directEnergy)+=double(y)*y;
                    ++compared;
                }
            };
            const auto note=juce::MidiMessage::noteOn(1,60,(juce::uint8)100);
            auto a=render(candidate,512,{{0,note}});
            compare(a,0,render(reference,512,{{0,note}}));
            for(int i=0;i<8;++i)
            {
                a=render(candidate,512,{});
                compare(a,0,render(reference,512,{}));
            }
            a=render(candidate,512,{{101,juce::MidiMessage::controllerEvent(1,0,26)},
                {101,juce::MidiMessage::programChange(1,2)},
                {389,juce::MidiMessage::programChange(1,1)}});
            compare(a,0,render(reference,101,{}));
            check(reference.presets().loadMidiProgram(26,2,0).wasOk(),"PREPARED DIRECT: reference direct");
            compare(a,101,render(reference,288,{}));
            check(reference.presets().loadMidiProgram(26,1,0).wasOk(),"PREPARED DIRECT: reference main");
            compare(a,389,render(reference,123,{}));
            bool outsideSilent=true;
            for(int c=2;c<4;++c)for(int j=0;j<512;++j)
                if(j<101 || j>=389) outsideSilent &= a.getSample(c,j)==0.f;
            for(int i=0;i<8;++i)
            {
                a=render(candidate,512,{});
                compare(a,0,render(reference,512,{}));
            }
            candidate.endPreparedMidiRender();
            std::printf("PREPARED DIRECT: %lld values, main %.9g direct %.9g max error %.9g outside silent %d\n",
                        compared,mainEnergy,directEnergy,maxError,(int)outsideSilent);
            check(finite && mainEnergy>1e-5 && directEnergy>1e-5 && maxError==0 && outsideSilent,
                "PREPARED DIRECT: segment routing/gain exact and no stale bus samples");
        }
    }


    // Active-state publication: concurrent host saves must observe one
    // complete render boundary, never a mixture of two program identities.
    {
        AmbikaAudioProcessor p;
        auto& library=p.presets();
        library.setDirectory(dir.getChildFile("prepared-active-state"));
        p.setExtrasMaster(false);
        for(int v=0;v<kNumVoices;++v) set(p,voicePartId(v),1.f);
        set(p,partChannelId(0),1.f);
        set(p,"filter_cutoff",21.f); set(p,"filter_resonance",31.f);
        check(library.save(0,"A state",{}, {}, {},true).wasOk()
            && library.assignMidiSlot(library.presetFile(0),1,21,true).wasOk(),"ACTIVE STATE: first slot");
        set(p,"filter_cutoff",82.f); set(p,"filter_resonance",57.f);
        check(library.save(0,"B state",{}, {}, {},true).wasOk()
            && library.assignMidiSlot(library.presetFile(0),1,82,true).wasOk(),"ACTIVE STATE: second slot");
        check(library.loadMidiProgram(1,21,1).wasOk(),"ACTIVE STATE: initial slot");
        juce::MemoryBlock original;
        p.getStateInformation(original);
        p.prepareToPlay(48000.,128);
        check(p.beginPreparedMidiRender(),"ACTIVE STATE: prepared session");
        std::atomic<bool> done{false},go{false},sampled{false};
        std::atomic<int> blocks{0};
        // A save serializes the whole state and is far slower than a block,
        // so a fixed 2048 blocks can finish while only one or two saves run.
        // Keep rendering until the saver has seen both programs mid-render
        // (bounded), and stop after an odd block so the last program is A.
        constexpr int kMinBlocks=2048,kMaxBlocks=1<<18;
        std::thread worker([&]{
            while(!go.load(std::memory_order_acquire)) std::this_thread::yield();
            for(int i=0;i<kMaxBlocks;++i)
            {
                if(i>=kMinBlocks && i%2==0 && sampled.load(std::memory_order_acquire)) break;
                juce::AudioBuffer<float> audio(2,128);
                audio.clear();
                juce::MidiBuffer midi;
                midi.addEvent(juce::MidiMessage::controllerEvent(1,0,1),0);
                midi.addEvent(juce::MidiMessage::programChange(1,i%2?21:82),17);
                p.processBlock(audio,midi);
                blocks.fetch_add(1,std::memory_order_release);
            }
            done.store(true,std::memory_order_release);
        });
        go.store(true,std::memory_order_release);
        int saves=0,first=0,second=0,overlap=0;
        bool coherent=true;
        while(!done.load(std::memory_order_acquire) || saves<128)
        {
            const auto before=blocks.load(std::memory_order_acquire);
            juce::MemoryBlock bytes;
            p.getStateInformation(bytes);
            const auto after=blocks.load(std::memory_order_acquire);
            overlap+=after>before?1:0;
            const auto xml=juce::AudioProcessor::getXmlFromBinary(bytes.getData(),(int)bytes.getSize());
            const auto tree=xml?juce::ValueTree::fromXml(*xml):juce::ValueTree();
            const auto a=tree.getChildWithProperty("id","filter_cutoff");
            const auto b=tree.getChildWithProperty("id","filter_resonance");
            const auto file=tree.getChildWithName("Presets").getChildWithProperty("index",0)
                                .getProperty("file").toString();
            const bool isA=file.endsWithIgnoreCase("021.eurekapreset") && (float)a.getProperty("value")==21.f && (float)b.getProperty("value")==31.f;
            const bool isB=file.endsWithIgnoreCase("082.eurekapreset") && (float)a.getProperty("value")==82.f && (float)b.getProperty("value")==57.f;
            coherent &= tree.isValid() && (isA||isB);
            first+=isA?1:0; second+=isB?1:0; ++saves;
            if(first>0 && second>0 && overlap>0) sampled.store(true,std::memory_order_release);
        }
        worker.join();
        check(coherent && first>0 && second>0 && overlap>0
              && blocks.load()>=kMinBlocks && blocks.load()%2==0,
              "ACTIVE STATE: concurrent saves have coherent identity and parameters");
        check(get(p,"filter_cutoff")==21.f && get(p,"filter_resonance")==31.f
            && library.presetFile(0).getFileName()=="021.eurekapreset",
            "ACTIVE STATE: saving never changes live APVTS or preset identity");
        p.setStateInformation(original.getData(),(int)original.getSize());
        juce::MemoryBlock recalled;
        p.getStateInformation(recalled);
        auto ox=juce::AudioProcessor::getXmlFromBinary(original.getData(),(int)original.getSize());
        auto rx=juce::AudioProcessor::getXmlFromBinary(recalled.getData(),(int)recalled.getSize());
        check(ox && rx && juce::ValueTree::fromXml(*ox).isEquivalentTo(juce::ValueTree::fromXml(*rx)),
              "ACTIVE STATE: recall immediately rejects older publication");
        p.endPreparedMidiRender();
        std::printf("ACTIVE STATE: %d saves, %d A, %d B, %d overlapping, %d blocks\n",
                    saves,first,second,overlap,blocks.load());
    }

    // MIDI bank/program selection through the real processor, with delivery
    // on the message thread and exact original factory program numbers.
    {
        AmbikaAudioProcessor midiProcessor;
        auto& library = midiProcessor.presets();
        library.setDirectory (dir.getChildFile ("midi-test"));
        midiProcessor.prepareToPlay (48000.0, 512);
        for (int p = 0; p < kNumParts; ++p)
            set (midiProcessor, partChannelId (p), (float) (p + 1));
        set (midiProcessor, partChannelId (2), 2.0f); // two parts receive ch2
        auto tick = [] {
            // The timer thread may not have posted its first callback yet.
            for (int attempt = 0; attempt < 5; ++attempt)
            {
                juce::Thread::sleep (20);
                juce::Timer::callPendingTimersSynchronously();
            }
        };
        auto send = [&] (std::initializer_list<juce::MidiMessage> messages) {
            juce::AudioBuffer<float> audio (2, 512);
            juce::MidiBuffer midi;
            int at = 0;
            for (const auto& m : messages) midi.addEvent (m, at++);
            midiProcessor.processBlock (audio, midi);
        };
        check (midiProcessor.getNumPrograms() == 129 && midiProcessor.getCurrentProgram() == 128,
               "MIDI: VST3 root program selector has a non-destructive current-setup entry");
        send ({ juce::MidiMessage::programChange (2, 7) });
        check (library.presetName (1) == "Init" && library.presetName (2) == "Init",
               "MIDI: audio callback only queues program load");
        tick();
        std::printf ("MIDI first delivery: P1=%s P2=%s P3=%s\n", library.presetName (0).toRawUTF8(), library.presetFile (1).getFileName().toRawUTF8(), library.presetFile (2).getFileName().toRawUTF8());
        check (library.presetFile (1).getFileName() == "007.PRO"
               && library.presetFile (2).getFileName() == "007.PRO"
               && library.presetName (0) == "Init", "MIDI: factory slot 007 routes to both matching parts only");
        check (! library.isModified (1) && ! library.isModified (2), "MIDI: loaded factory identities are clean");
        set (midiProcessor, "filter_cutoff", 23.0f);
        check (library.save (0, "Bank Test", {}, {}, {}, false).wasOk(), "MIDI: save source program");
        const auto source = library.presetFile (0);
        const auto bankSlot = library.midiBankFile (1, 42);
        const auto sourceBefore = source.loadFileAsString();
        juce::MemoryBlock beforeAssign, afterAssign;
        midiProcessor.getStateInformation (beforeAssign);
        check (library.assignMidiSlot (source, 1, 42).wasOk()
               && bankSlot.loadFileAsString() == sourceBefore
               && library.presetFile (0) == source,
               "MIDI: copy saved PROGRAM to explicit B042 without changing identity");
        midiProcessor.getStateInformation (afterAssign);
        check (beforeAssign == afterAssign && source.loadFileAsString() == sourceBefore,
               "MIDI: assignment leaves project state and original source unchanged");
        check (library.midiSlotLabelForFile (bankSlot) == "PROGRAM B 042"
               && library.midiSlotLabelForFile (source).isEmpty(), "MIDI: stable display addresses");
        check (library.assignMidiSlot (source, -1, 42).failed()
               && library.assignMidiSlot (source, 52, 42).failed()
               && library.assignMidiSlot (source, 1, 128).failed()
               && library.assignMidiSlot (source, 26, 0).failed(),
               "MIDI: invalid addresses and cross-type assignments rejected");
        const auto& rom = PresetManager::factoryPresets();
        const auto factory = std::find_if (rom.begin(), rom.end(), [] (const auto& p) { return p.file.getFileName() == "007.PRO"; });
        check (factory != rom.end(), "MIDI: ROM source available");
        if (factory != rom.end())
        {
            check (library.assignMidiSlot (factory->file, 1, 42).failed()
                   && bankSlot.loadFileAsString() == sourceBefore,
                   "MIDI: occupied user slot is protected without overwrite");
            const auto romSlot = library.midiBankFile (25, 127);
            check (library.assignMidiSlot (factory->file, 25, 127).wasOk(),
                   "MIDI: copy ROM into last PROGRAM bank and slot");
            PresetInfo info;
            check (PresetManager::readInfo (romSlot, info) && info.imported && ! info.factory
                   && info.name == factory->name, "MIDI: ROM copy retains source payload and name");
            check (library.assignMidiSlot (romSlot, 25, 127).wasOk(),
                   "MIDI: assigning a slot to itself is non-destructive");
            check (library.loadMidiProgram (25, 127, 2).wasOk()
                   && get (midiProcessor, partParameterId (1, "filter_cutoff")) == 0,
                   "MIDI: copied ROM loads through the normal MIDI path");
            const auto overrideSlot = library.midiBankFile (0, 7);
            check (library.assignMidiSlot (source, 0, 7).wasOk()
                   && library.loadMidiProgram (0, 7, 1).wasOk()
                   && get (midiProcessor, "filter_cutoff") == 23,
                   "MIDI: user PROGRAM A override takes precedence over ROM");
            library.setUseTrash (false);
            check (library.remove (overrideSlot).wasOk()
                   && library.loadMidiProgram (0, 7, 1).wasOk()
                   && library.presetFile (0) == factory->file,
                   "MIDI: deleting override restores ROM fallback");
            check (library.assignMidiSlot (factory->file, 25, 127, true).wasOk()
                   && library.assignMidiSlot (source, 25, 127, true).wasOk()
                   && romSlot.loadFileAsString() == sourceBefore,
                   "MIDI: explicit replacement copies exact source bytes");
        }
        set (midiProcessor, "filter_cutoff", 91.0f);
        send ({ juce::MidiMessage::controllerEvent (2, 0, 1), juce::MidiMessage::controllerEvent (1, 32, 0),
                juce::MidiMessage::programChange (1, 42) });
        tick();
        check (get (midiProcessor, "filter_cutoff") == 23.0f && library.presetFile (0) == bankSlot,
               "MIDI: global CC0 selects stable user bank, CC32 does not override it");
        juce::File renamedSlot;
        check (library.rename (bankSlot, "Renamed bank sound", &renamedSlot).wasOk()
               && renamedSlot == bankSlot && bankSlot.existsAsFile(),
               "MIDI: editing a bank slot name preserves the numbered address");
        send ({ juce::MidiMessage::programChange (1, 42) });
        tick();
        check (library.presetName (0) == "Renamed bank sound" && library.presetFile (0) == bankSlot,
               "MIDI: renamed program remains selectable by the same slot");
        send ({ juce::MidiMessage::programChange (1, 43) });
        tick();
        check (library.presetFile (0) == bankSlot && get (midiProcessor, "filter_cutoff") == 23.0f,
               "MIDI: empty slot is non-destructive");
        set (midiProcessor, "filter_cutoff", 57.0f);
        check (library.saveMulti ("Bank Multi", {}, {}, {}, false).wasOk(), "MIDI: save source multi");
        const auto multiSlot = library.midiBankFile (26, 9);
        const auto multiSource = library.multiFile();
        check (library.assignMidiSlot (multiSource, 26, 9).wasOk()
               && multiSlot.loadFileAsString() == multiSource.loadFileAsString()
               && library.multiFile() == multiSource
               && library.midiSlotLabelForFile (multiSlot) == "MULTI A 009",
               "MIDI: copy MULTI into stable slot without changing identity");
        check (library.assignMidiSlot (multiSource, 0, 9).failed()
               && library.assignMidiSlot (multiSource, 51, 127).wasOk(),
               "MIDI: MULTI bank type and last address validated");
        set (midiProcessor, "filter_cutoff", 12.0f);
        send ({ juce::MidiMessage::controllerEvent (16, 0, 26), juce::MidiMessage::programChange (16, 9) });
        tick();
        check (get (midiProcessor, "filter_cutoff") == 57.0f && library.multiFile() == multiSlot,
               "MIDI: multi loads on any channel");
        send ({ juce::MidiMessage::controllerEvent (1, 0, 127), juce::MidiMessage::programChange (1, 0) });
        tick();
        check (get (midiProcessor, "filter_cutoff") == 57.0f, "MIDI: unsupported bank is non-destructive");
        send ({ juce::MidiMessage::controllerEvent (1, 0, 0) });
        midiProcessor.setCurrentProgram (11);
        tick();
        check (library.presetFile (0).getFileName() == "011.PRO" && midiProcessor.getCurrentProgram() == 11,
               "MIDI: host root program changes use channel 1");
#if defined(AMBIKA_TEST_ROOT_MAILBOX)
        // Delay root A inside its routing-mask capture while B completes.
        // The old split selector/mailbox let A publish after B and left B's
        // selected slot paired with A's loaded preset. With one atomic CAS,
        // overlapping requests linearize on publication: A wins at the end.
        auto overlapRoot = [&] (int a, int b, const juce::String& beforeB,
                                const juce::String& afterA) {
            struct MaskBarrier
            {
                juce::WaitableEvent entered, resume;
                std::atomic<bool> first { true };
                void waitIfFirst()
                {
                    if (! first.exchange (false)) return;
                    entered.signal();
                    resume.wait (5000);
                }
            } mask;
            midiProcessor.setProgramMaskHookForTest ([] (void* raw) {
                static_cast<MaskBarrier*> (raw)->waitIfFirst();
            }, &mask);
            std::thread delayed ([&] { midiProcessor.setCurrentProgram (a); });
            const bool entered = mask.entered.wait (3000);
            bool during = false;
            if (entered)
            {
                midiProcessor.setCurrentProgram (b);
                tick();
                during = midiProcessor.getCurrentProgram() == b
                    && library.presetFile (0).getFileName() == beforeB;
            }
            mask.resume.signal();
            delayed.join();
            midiProcessor.setProgramMaskHookForTest (nullptr, nullptr);
            tick();
            return entered && during && midiProcessor.getCurrentProgram() == a
                && library.presetFile (0).getFileName() == afterA;
        };
        check (overlapRoot (7, 11, "011.PRO", "007.PRO"),
               "MIDI: concurrent root publications keep selected slot and loaded program coherent");
        check (overlapRoot (11, 128, "007.PRO", "011.PRO"),
               "MIDI: a delayed overlapping root and current-setup cancellation remain coherent");
        midiProcessor.setCurrentProgram (7);
        midiProcessor.setCurrentProgram (128);
        tick();
        check (midiProcessor.getCurrentProgram() == 128 && library.presetFile (0).getFileName() == "011.PRO",
               "MIDI: later non-overlapping current-setup selection cancels an undrained root");
#endif
        // Root and raw MIDI remain distinct event sources: the timer drains
        // the raw FIFO then the captured host root. A later raw selection
        // updates the selector but cannot rewrite the pending root's bank/slot.
        midiProcessor.setCurrentProgram (12);
        send ({ juce::MidiMessage::controllerEvent (1, 0, 1), juce::MidiMessage::programChange (1, 42) });
        tick();
        check (midiProcessor.getCurrentProgram() == 42 && library.presetFile (0).getFileName() == "012.PRO",
               "MIDI: raw FIFO precedes the distinct root with its captured bank");
        send ({ juce::MidiMessage::controllerEvent (1, 0, 0) });
        midiProcessor.setCurrentProgram (11);
        tick();
        juce::MemoryBlock recalled;
        midiProcessor.getStateInformation (recalled);
        send ({ juce::MidiMessage::programChange (1, 12) });
        midiProcessor.setStateInformation (recalled.getData(), (int) recalled.getSize());
        tick();
        check (library.presetFile (0).getFileName() == "011.PRO" && midiProcessor.getCurrentProgram() == 128,
               "MIDI: project recall invalidates old queued requests");
        // Force a recall to overlap delivery, rather than merely queueing
        // before recall. The listener runs inside the timer's preset load.
        // Wait boundedly so the old implementation can finish too.
        struct DeliveryBarrier final : juce::AudioProcessorParameter::Listener
        {
            juce::WaitableEvent entered, recallStarted, recallFinished;
            std::atomic<bool> first { true }, overlapped { false }, earlyFinish { false };
            void parameterValueChanged (int, float) override
            {
                if (! first.exchange (false)) return;
                entered.signal();
                overlapped.store (recallStarted.wait (2000));
                earlyFinish.store (recallFinished.wait (80));
            }
            void parameterGestureChanged (int, bool) override {}
        } barrier;
        // Set a known distinct parameter so the MIDI load must notify.
        set (midiProcessor, "filter_cutoff", 57.0f);
        midiProcessor.getStateInformation (recalled);
        auto* cutoff = midiProcessor.parameters().getParameter ("filter_cutoff");
        cutoff->addListener (&barrier);
        std::thread recallThread ([&] {
            if (! barrier.entered.wait (3000)) return;
            barrier.recallStarted.signal();
            midiProcessor.setStateInformation (recalled.getData(), (int) recalled.getSize());
            barrier.recallFinished.signal();
        });
        send ({ juce::MidiMessage::programChange (1, 7) });
        tick();
        recallThread.join();
        cutoff->removeListener (&barrier);
        tick();
        check (barrier.overlapped.load() && ! barrier.earlyFinish.load()
               && get (midiProcessor, "filter_cutoff") == 57.0f
               && library.presetFile (0).getFileName() == "011.PRO"
               && midiProcessor.getCurrentProgram() == 128,
               "MIDI: concurrent recall wins over a program already delivering");
        // Saturate the bounded FIFO with pre-recall requests and a mailbox
        // request, then prove both are invalidated by a recall.
        for (int i = 0; i < 80; ++i)
            send ({ juce::MidiMessage::programChange (1, i % 16) });
        midiProcessor.setCurrentProgram (12);
        midiProcessor.setStateInformation (recalled.getData(), (int) recalled.getSize());
        for (int i = 0; i < 20; ++i) tick();
        check (library.presetFile (0).getFileName() == "011.PRO"
               && get (midiProcessor, "filter_cutoff") == 57.0f
               && midiProcessor.getCurrentProgram() == 128,
               "MIDI: saturated FIFO and root mailbox cannot overwrite recall");
        midiProcessor.setReceivesPrograms (false);
        send ({ juce::MidiMessage::controllerEvent (1, 0, 0), juce::MidiMessage::programChange (1, 7) });
        midiProcessor.setCurrentProgram (8);
        tick();
        check (library.presetFile (0).getFileName() == "011.PRO", "PROGRAM RX off ignores raw and host program selection");
        juce::MemoryBlock rxOff;
        midiProcessor.getStateInformation (rxOff);
        midiProcessor.setReceivesPrograms (true);
        midiProcessor.setStateInformation (rxOff.getData(), (int) rxOff.getSize());
        check (! midiProcessor.receivesPrograms(), "PROGRAM RX setting restores per project");
        midiProcessor.setReceivesPrograms (true);
        send ({ juce::MidiMessage::programChange (1, 7) });
        midiProcessor.setReceivesPrograms (false);
        tick();
        check (library.presetFile (0).getFileName() == "011.PRO", "PROGRAM RX off invalidates pending changes");
        midiProcessor.setReceivesPrograms (true);
        send ({ juce::MidiMessage::programChange (1, 7) });
        tick();
        check (library.presetFile (0).getFileName() == "007.PRO", "PROGRAM RX re-enables program selection");
        midiProcessor.releaseResources();
    }

    // Hardware YAM uses overlapping oscillator numbers and two bytes that
    // must not be interpreted as the retired native filter-model parameters.
    {
        std::vector<uint8_t> bytes = rawPatch->data;
        bytes[104] = 61;
        bytes[105] = static_cast<uint8_t> (-47);
        bytes[106] = 15;
        bytes[107] = 28;
        const int expected[43] = { 0,39,38,40,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,
                                  22,23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,1,41,42,43,44 };
        bool mapped = true;
        for (int shape = 0; shape < 43; ++shape)
        {
            bytes[0] = bytes[4] = (uint8_t) shape;
            const auto values = ambika_format::toEngineValues (bytes.data(), nullptr, true);
            for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
            {
                const auto& info = ambika::plugin::GetParameter (i);
                if (juce::String (info.id) == "osc1_shape" || juce::String (info.id) == "osc2_shape")
                    mapped &= values[(size_t) i] == expected[shape];
                if (juce::String (info.id) == "yam_filter_velocity") mapped &= values[(size_t) i] == 61;
                if (juce::String (info.id) == "yam_filter_tracking") mapped &= values[(size_t) i] == -47;
            }
        }
        check (mapped, "YAM import: all 43 oscillator numbers and signed cutoff modulations");
        bytes[0] = 1; bytes[4] = 38;
        const auto dump = sysex (1, 0, bytes);
        const auto file = dir.getChildFile ("yam-hardware.syx");
        check (file.replaceWithData (dump.getData(), dump.getSize()), "YAM hardware test dump written");
        check (presets.load (0, file, true).wasOk()
               && get (processor, partParameterId (0, "osc1_shape")) == 39 && get (processor, partParameterId (0, "osc2_shape")) == 1
               && get (processor, "yam_filter_velocity") == 61 && get (processor, "yam_filter_tracking") == -47,
               "YAM direct hardware import translates both oscillators and cutoff modulation");
        check (presets.load (0, file, false).wasOk() && get (processor, partParameterId (0, "osc1_shape")) == 1
               && get (processor, "yam_filter_velocity") == 0 && get (processor, "yam_filter_tracking") == 0,
               "Stock import never consumes YAM bytes or replaces stock saw");
        juce::StringArray yamErrors;
        check (presets.importToLibrary ({file}, yamErrors, true) == 1 && yamErrors.isEmpty(), "YAM import preserves source with firmware flag");
        auto imported = dir.getChildFile ("Imported/yam-hardware.eurekapatch");
        check (presets.load (0, imported).wasOk() && get (processor, partParameterId (0, "osc1_shape")) == 39
               && get (processor, "yam_filter_tracking") == -47,
               "Stored YAM import reloads independently of global import selection");
        processor.setImportsYam (true);
        juce::MemoryBlock saved;
        processor.getStateInformation (saved);
        set (processor, "yam_filter_tracking", 0);
        processor.setImportsYam (false);
        processor.setStateInformation (saved.getData(), (int) saved.getSize());
        check (processor.importsYam() && get (processor, "yam_filter_tracking") == -47,
               "YAM project state restores filter and import setting");
        auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize());
        auto tree = juce::ValueTree::fromXml (*xml);
        for (int p = 0; p < kNumParts; ++p)
            for (const auto* id : { "yam_filter_velocity", "yam_filter_tracking" })
                tree.removeChild (tree.getChildWithProperty ("id", partParameterId (p, id)), nullptr);
        auto older = tree.createXml();
        juce::AudioProcessor::copyXmlToBinary (*older, saved);
        processor.setStateInformation (saved.getData(), (int) saved.getSize());
        check (get (processor, "yam_filter_velocity") == 0 && get (processor, "yam_filter_tracking") == 0,
               "Older projects reset missing YAM fields instead of inheriting a previous patch");
        const auto patchType = ScopedPresetType::Patch;
        check (presets.saveScoped (0, patchType, "Legacy YAM fields", {}, {}, false).wasOk(),
               "YAM compatibility: native PATCH saved");
        const auto native = presets.scopedInfo (0, patchType).file;
        auto json = juce::JSON::parse (native.loadFileAsString());
        if (auto* params = json.getProperty ("parameters", {}).getDynamicObject())
        {
            params->removeProperty ("yam_filter_velocity");
            params->removeProperty ("yam_filter_tracking");
        }
        check (native.replaceWithText (juce::JSON::toString (json)), "YAM compatibility: legacy PATCH fixture");
        set (processor, "yam_filter_velocity", 44);
        set (processor, "yam_filter_tracking", -31);
        check (presets.load (0, native).wasOk()
               && get (processor, "yam_filter_velocity") == 0 && get (processor, "yam_filter_tracking") == 0,
               "Legacy native PATCH loads with neutral YAM modulation");
        set (processor, "filter_cutoff", get (processor, "filter_cutoff") == 0 ? 1 : 0);
        check (presets.isScopedModified (0, patchType), "Legacy migration fixture is dirty");
        processor.getStateInformation (saved);
        xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize());
        tree = juce::ValueTree::fromXml (*xml);
        auto node = tree.getChildWithName ("Presets").getChildWithProperty ("index", 0).getChildWithName ("Patch");
        auto snapshot = juce::JSON::parse (node.getProperty ("snapshotV1").toString());
        if (auto* a = snapshot.getArray()) { a->removeLast (2); }
        node.setProperty ("snapshotV1", juce::JSON::toString (snapshot, true), nullptr);
        older = tree.createXml();
        juce::AudioProcessor::copyXmlToBinary (*older, saved);
        processor.setStateInformation (saved.getData(), (int) saved.getSize());
        check (presets.scopedInfo (0, patchType).file == native && presets.isScopedModified (0, patchType),
               "Older project keeps PATCH identity and dirty baseline after YAM fields added");
    }

    // Native legacy multi migration: remove the two appended YAM fields
    // per part from a dirty baseline, not merely from the current values.
    // A clean recall must keep its identity; restoring the original
    // baseline values after a dirty recall must become clean again.
    {
        using ambika::plugin::NumParameters;
        AmbikaAudioProcessor migration;
        auto& library = migration.presets();
        library.setDirectory (dir.getChildFile ("legacy-multi"));
        for (int p = 0; p < kNumParts; ++p)
            set (migration, partParameterId (p, "filter_cutoff"), 20.0f + p * 10.0f);
        check (library.saveMulti ("Legacy Multi", {}, {}, {}, false).wasOk(), "legacy MULTI migration source saved");
        const auto native = library.multiFile();
        auto root = juce::JSON::parse (native);
        if (auto* parts = root.getProperty ("parts", {}).getArray())
            for (auto& entry : *parts)
                if (auto* params = entry.getProperty ("parameters", {}).getDynamicObject())
                {
                    params->removeProperty ("yam_filter_velocity");
                    params->removeProperty ("yam_filter_tracking");
                }
        check (native.replaceWithText (juce::JSON::toString (root)), "legacy MULTI file without YAM fields written");
        for (int p = 0; p < kNumParts; ++p)
        {
            set (migration, partParameterId (p, "yam_filter_velocity"), 44);
            set (migration, partParameterId (p, "yam_filter_tracking"), -31);
        }
        bool neutral = library.load (0, native).wasOk() && ! library.isMultiModified();
        for (int p = 0; p < kNumParts; ++p)
            neutral &= get (migration, partParameterId (p, "yam_filter_velocity")) == 0
                    && get (migration, partParameterId (p, "yam_filter_tracking")) == 0
                    && get (migration, partParameterId (p, "filter_cutoff")) == 20.0f + p * 10.0f;
        check (neutral, "legacy native MULTI restores all six parts with neutral YAM fields");
        set (migration, partParameterId (4, "filter_cutoff"), 11);
        juce::MemoryBlock saved, legacy;
        migration.getStateInformation (saved);
        auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize());
        auto tree = juce::ValueTree::fromXml (*xml);
        auto multi = tree.getChildWithName ("Presets").getChildWithName ("Multi");
        auto snapshot = juce::JSON::parse (multi.getProperty ("snapshotV1").toString());
        auto* values = snapshot.getArray();
        bool removed = values != nullptr && values->size() >= kNumParts * NumParameters();
        if (removed)
        {
            const int base = kNumParts * NumParameters();
            for (int v = 0; v < kNumVoices; ++v)
            {
                values->insert (base + 6 + 5*v + 3, 7);
                values->insert (base + 6 + 5*v + 4, 2);
            }
            values->insert (base + 6 + 5*kNumVoices + 3*kNumParts + 1 + (int) AdditionId::FourPoleModes, 1);
            tree.setProperty ("stateVersion", 4, nullptr);
            multi.setProperty ("snapshotV1", juce::JSON::toString (snapshot, true), nullptr);
            juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), legacy);
            migration.setStateInformation (legacy.getData(), (int) legacy.getSize());
            check (library.isMultiModified(), "old Mission MULTI preserves a dirty baseline");
            set (migration, partParameterId (4, "filter_cutoff"), 60);
            check (! library.isMultiModified(), "old Mission MULTI baseline aligns after removing retired slots");
            for (int p = kNumParts - 1; p >= 0; --p)
                values->removeRange ((p + 1) * NumParameters() - 2, 2);
        }
        for (int p = 0; p < kNumParts; ++p)
            for (const auto* id : { "yam_filter_velocity", "yam_filter_tracking" })
                tree.removeChild (tree.getChildWithProperty ("id", partParameterId (p, id)), nullptr);
        multi.setProperty ("snapshotV1", juce::JSON::toString (snapshot, true), nullptr);
        juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), legacy);
        migration.setStateInformation (legacy.getData(), (int) legacy.getSize());
        check (removed && library.multiFile() == native && library.isMultiModified()
               && get (migration, partParameterId (4, "filter_cutoff")) == 11,
               "legacy MULTI project preserves dirty baseline and original identity");
        set (migration, partParameterId (4, "filter_cutoff"), 60);
        check (! library.isMultiModified(), "migrated MULTI baseline is correctly aligned for all six parts");

        // A v5 snapshot with one extra slot has the same length as a
        // v4 pre-YAM/Mission snapshot; never reinterpret a damaged v5 baseline
        // as that historical layout. The restored sound becomes the fallback
        // reference, retaining the MULTI identity but not a corrupted baseline.
        {
            auto currentTree = juce::ValueTree::fromXml (*juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize()));
            auto currentMulti = currentTree.getChildWithName ("Presets").getChildWithName ("Multi");
            auto malformed = juce::JSON::parse (currentMulti.getProperty ("snapshotV1").toString());
            auto* slots = malformed.getArray();
            if (slots != nullptr) slots->add (127);
            currentMulti.setProperty ("snapshotV1", juce::JSON::toString (malformed, true), nullptr);
            juce::MemoryBlock corrupt;
            juce::AudioProcessor::copyXmlToBinary (*currentTree.createXml(), corrupt);
            migration.setStateInformation (corrupt.getData(), (int) corrupt.getSize());
            check (slots != nullptr && (int) currentTree.getProperty ("stateVersion", 0) >= 5
                       && library.multiFile() == native && ! library.isMultiModified()
                       && get (migration, partParameterId (4, "filter_cutoff")) == 11,
                   "current MULTI snapshot with an extra slot uses the restored sound as its reference");
            set (migration, partParameterId (4, "filter_cutoff"), 60);
            check (library.isMultiModified(), "malformed MULTI fallback still detects edits");
            set (migration, partParameterId (4, "filter_cutoff"), 11);
            check (! library.isMultiModified(), "malformed MULTI fallback clears on revert");
        }

        // Native file shape validation, including a future-format version,
        // must run before any mutation of the loaded multi or program.
        auto reject = [&] (const juce::File& file, const juce::String& label)
        {
            juce::MemoryBlock before, after;
            migration.getStateInformation (before);
            const auto loaded = library.load (0, file);
            migration.getStateInformation (after);
            const auto listed = library.scan();
            check (loaded.failed() && before == after && std::none_of (listed.begin(), listed.end(),
                [&] (const PresetInfo& i) { return i.file == file; }), label + " rejected without changing state or appearing in library");
        };
        const auto badMulti = native.getSiblingFile ("Broken.eurekamulti");
        auto broken = juce::JSON::parse (native);
        if (auto* parts = broken.getProperty ("parts", {}).getArray()) parts->removeLast (1);
        badMulti.replaceWithText (juce::JSON::toString (broken));
        reject (badMulti, "native MULTI missing one part");
        broken = juce::JSON::parse (native);
        if (auto* parts = broken.getProperty ("parts", {}).getArray())
            if (auto* part = parts->getReference (5).getDynamicObject())
                part->setProperty ("parameters", "not a parameter object");
        badMulti.replaceWithText (juce::JSON::toString (broken));
        reject (badMulti, "native MULTI invalid last part");
        const auto badProgram = native.getSiblingFile ("Broken.eurekapreset");
        badProgram.replaceWithText (R"({"format":"eureka-preset","version":1,"name":"Broken","parameters":{"filter_cutoff":"not a number"}})");
        reject (badProgram, "native PROGRAM non-numeric parameter");
        badProgram.replaceWithText (R"({"format":"eureka-preset","version":2,"name":"Future","parameters":{"filter_cutoff":42}})");
        reject (badProgram, "future native PROGRAM format version");
        badProgram.replaceWithText (R"({"format":"eureka-preset","version":1,"name":"Large","parameters":{"filter_cutoff":4294967297}})");
        check (library.load (0, badProgram).wasOk() && get (migration, "filter_cutoff") == 127,
               "oversized legacy numeric parameter clamps without integer overflow");
    }

    // Real processor: MIDI event order, transport arbitration, and precise
    // host seeks. Exercise clock messages without relying on a VST3 host to
    // expose system realtime messages (VST3 does not guarantee this).
    {
        struct Head final : juce::AudioPlayHead {
            double bpm = 120.0, ppq = 0.0;
            juce::int64 sample = 0;
            bool playing = false;
            juce::Optional<PositionInfo> getPosition() const override {
                PositionInfo p;
                p.setBpm (bpm); p.setPpqPosition (ppq);
                p.setTimeInSamples (sample); p.setIsPlaying (playing);
                return p;
            }
        };
        bool exact = true;
        for (double rate : {44100.,48000.,96000.})
        {
            AmbikaAudioProcessor p;
            Head head;
            p.setPlayHead (&head);
            p.prepareToPlay (rate, 1024);
            set (p, "arp_divider", 10.0f);
            set (p, "seq1_steps", 16.0f);
            int checkpoint = 0;
            auto expect = [&] (int want) {
                const int actual = p.currentStep (0,0);
                ++checkpoint;
                if (actual != want)
                    std::printf ("CLOCK %.0f checkpoint %d expected %d actual %d\n", rate, checkpoint, want, actual);
                exact &= actual == want;
            };
            auto block = [&] (int n, std::initializer_list<std::pair<int, juce::MidiMessage>> events = {}) {
                juce::AudioBuffer<float> audio (2, n);
                juce::MidiBuffer midi;
                for (const auto& [at,m] : events) midi.addEvent (m, at);
                p.processBlock (audio, midi);
            };
            block (1024, {{900,juce::MidiMessage::midiStart()}});
            expect (-1);
            block (1024, {{800,juce::MidiMessage::midiClock()}});
            expect (0);
            // Four pulses are insufficient to advance a six-tick step.
            block (1024, {{20,juce::MidiMessage::midiClock()},{40,juce::MidiMessage::midiClock()},
                          {60,juce::MidiMessage::midiClock()},{80,juce::MidiMessage::midiClock()}});
            for (int n=0;n<100;++n) block (1024);
            expect (0); // long dropout does not fabricate ticks
            block (1024, {{20,juce::MidiMessage::midiClock()},{999,juce::MidiMessage::midiClock()}});
            expect (1);
            block (1024, {{100,juce::MidiMessage::midiStop()},{900,juce::MidiMessage::midiClock()}});
            expect (1);
            block (1024, {{100,juce::MidiMessage::midiContinue()},{900,juce::MidiMessage::midiClock()}});
            expect (0); // stock Continue calls Start()
            block (1024, {{100,juce::MidiMessage::midiStop()},{200,juce::MidiMessage::songPositionPointer (5)},
                          {300,juce::MidiMessage::midiContinue()},{900,juce::MidiMessage::midiClock()}});
            expect (5); // explicit SPP compatibility
            head.playing = true; head.ppq = 1.; head.sample = (juce::int64) (rate*.5);
            block (128, {{10,juce::MidiMessage::midiStop()},{20,juce::MidiMessage::midiStart()},
                         {30,juce::MidiMessage::midiClock()}});
            expect (4); // host wins
            // Seek a fraction of a tick forward, with a sample-position
            // discontinuity. The sequencer must reset, not keep step 4 lit.
            head.sample += (juce::int64) (rate / 480.0);
            head.ppq = 1. + 1. / 240.;
            block (128);
            expect (-1);
            head.sample = (juce::int64) (rate*.5); head.ppq = 1.;
            block (128);
            expect (4);
            head.playing = false;
            block (128);
            head.playing = true; head.ppq = 0; head.sample = 0;
            block (128);
            expect (0);
            p.releaseResources();
            p.prepareToPlay (rate,1024);
            head.playing = false;
            block (128);
            expect (-1); // no stale internal clock after re-init
            p.setPlayHead (nullptr);
        }
        check (exact, "CLOCK: exact MIDI pulses, dropout, Start/Stop/Continue/SPP, host precedence and reset at three sample rates");

        // Identical event stream split at different host block boundaries.
        // At the previous pre-scan implementation, future clock messages
        // influence audio before their event positions.
        auto renderClock = [&] (int chunk) {
            AmbikaAudioProcessor p;
            p.prepareToPlay (48000.,chunk);
            set (p,"arp_divider",14.0f);
            set (p,"arp_mode",(float) ambika::plugin::ARP_SEQUENCER_MODE_NOTE);
            set (p,"pattern_steps",4.0f);
            std::vector<std::pair<int,juce::MidiMessage>> events {
                {0,juce::MidiMessage::midiStart()},
                {17,juce::MidiMessage::noteOn(1,60,(juce::uint8)100)}
            };
            for (int i=0;i<20;++i) events.emplace_back (333+i*911,juce::MidiMessage::midiClock());
            events.emplace_back (19213,juce::MidiMessage::midiStop());
            std::vector<float> result;
            for (int at=0;at<24000;at+=chunk) {
                int n=std::min(chunk,24000-at);
                juce::AudioBuffer<float> audio (2,n);
                juce::MidiBuffer midi;
                for (const auto& [time,m] : events) if(time>=at&&time<at+n) midi.addEvent(m,time-at);
                p.processBlock(audio,midi);
                for(int i=0;i<n;++i)result.push_back(audio.getSample(0,i));
            }
            p.releaseResources();
            return result;
        };
        const auto a=renderClock(64), b=renderClock(1024);
        double energy=0,maxError=0;
        for(size_t i=0;i<a.size();++i) {
            energy+=double(a[i])*a[i];
            maxError=std::max(maxError,double(std::abs(a[i]-b[i])));
        }
        std::printf("CLOCK partition: energy %.9g, max error %.9g\n",energy,maxError);
        check (energy>1e-8 && maxError==0, "CLOCK: identical audio with 64/1024-sample partitions");
    }

    // Regression (audit 2026-12-05), always run: Windows device names and
    // control characters in preset names; deeply nested JSON must not crash.
    {
        AmbikaAudioProcessor rp;
        auto& pm = rp.presets();
        const auto rdir = dir.getChildFile ("audit-regression");
        pm.setDirectory (rdir);
        pm.setUseTrash (false);
        check (pm.fileForName ("CON").getFileName() == "CON_.eurekapreset"
               && pm.fileForName ("aux.txt").getFileName() == "aux_.txt.eurekapreset"
               && pm.fileForName ("nul ").getFileName() == "nul_.eurekapreset"
               && pm.fileForName ("Console").getFileName() == "Console.eurekapreset"
               && pm.fileForName ("line\nbreak").getFileName() == "line break.eurekapreset",
               "PRESET NAMES: device names get a suffix, control characters become spaces");
        set (rp, "filter_cutoff", 21.0f);
        const bool savedDevice = pm.save (0, "COM1", {}, {}, {}, false).wasOk() && pm.presetFile (0).existsAsFile();
        const bool savedTab = pm.save (0, "tab\tname", {}, {}, {}, false).wasOk() && pm.presetFile (0).existsAsFile();
        check (savedDevice && savedTab, "PRESET NAMES: a preset called COM1 or containing a tab saves");
        const auto deep = rdir.getChildFile ("deep.eurekapreset");
        deep.replaceWithText (juce::String::repeatedString ("[", 200000));
        set (rp, "p2_filter_cutoff", 22.0f);
        check (pm.load (1, deep).failed() && get (rp, "p2_filter_cutoff") == 22.0f
               && pm.assignMidiSlot (deep, 1, 1).failed() && ! pm.scan().empty(),
               "PRESET FILES: 200000-deep nested JSON is rejected without a stack overflow");
    }

    std::fflush (stdout); // Earlier output is block-buffered when redirected.
    if (juce::SystemStats::getEnvironmentVariable ("AMBIKA_AUDIT", {}).isNotEmpty()) // opt-in (AMBIKA_AUDIT=1): edge cases and ~1 min of stress rendering
    {
    // ===== Audit 2026-12-05: preset manager edge cases =====
    // Every write goes to a sub-folder of this test's temporary folder.
    {
        const auto label = [] (const juce::String& s)
        {
            juce::String out;
            for (auto c : s)
                out << (c < 32 ? juce::String ("\\x") + juce::String::toHexString ((int) c) : juce::String::charToString (c));
            return out.length() > 40 ? out.substring (0, 40) + "..." : out;
        };
        AmbikaAudioProcessor ep;
        auto& pm = ep.presets();
        const auto edir = dir.getChildFile ("audit-edge").getChildFile ("missing folder");
        pm.setDirectory (edir);
        pm.setUseTrash (false);
        check (! edir.exists() && pm.save (0, "First", {}, {}, {}, false).wasOk() && edir.isDirectory(),
               "AUDIT EDGE: saving creates a missing preset folder");

        const juce::String names[] = {
            "CON", "nul", "Com1", "LPT9", "aux.txt", "prn ",
            "tab\there", "line\nbreak", juce::String ("bell") + juce::String::charToString ((juce::juce_wchar) 7),
            "ends with dot.", "  padded  ", "a/b\\c:d*e?f\"g<h>i|j", ".", "..", "#@,;^",
            juce::String::repeatedString ("x", 300),
            juce::String (juce::CharPointer_UTF8 ("B\xc3\xa4sse \xe9\x9f\xb3 \xf0\x9f\x8e\xb9")) };
        int index = 0;
        for (const auto& name : names)
        {
            const float cutoff = (float) (10 + index++);
            set (ep, "filter_cutoff", cutoff);
            const auto saved = pm.save (0, name, {}, {}, {}, false);
            const auto file = pm.presetFile (0);
            bool ok = saved.wasOk() && file.existsAsFile() && file.getParentDirectory() == edir && file.getSize() > 0;
            if (ok)
            {
                set (ep, "p2_filter_cutoff", 0.0f);
                ok = pm.load (1, file).wasOk() && get (ep, "p2_filter_cutoff") == cutoff && pm.presetName (1) == name.trim();
            }
            bool listed = false;
            for (const auto& info : pm.scan())
                listed |= info.file == file;
            check (ok && listed, "AUDIT EDGE: name \"" + label (name) + "\" saves, reloads and is listed ("
                   + saved.getErrorMessage() + " " + file.getFileName() + ")");
        }

        check (pm.fileForName ("CON").getFileName() == "CON_.eurekapreset"
               && pm.fileForName ("aux.txt").getFileName() == "aux_.txt.eurekapreset"
               && pm.fileForName ("Com7 ").getFileName() == "Com7_.eurekapreset"
               && pm.fileForName ("Console").getFileName() == "Console.eurekapreset"
               && pm.fileForName ("COM10").getFileName() == "COM10.eurekapreset"
               && pm.fileForName ("tab\there").getFileName() == "tab here.eurekapreset",
               "AUDIT EDGE: Windows device names get a suffix and control characters become spaces in file names");

        // Names that map to the same file never overwrite silently.
        set (ep, "filter_cutoff", 77.0f);
        check (pm.save (0, "Same Name", {}, {}, {}, false).wasOk(), "AUDIT EDGE: save Same Name");
        set (ep, "filter_cutoff", 78.0f);
        const auto collide1 = pm.save (0, "same name", {}, {}, {}, false);
        const auto collide2 = pm.save (0, "Same: Name", {}, {}, {}, false); // ':' is removed -> "Same Name"
        pm.load (1, edir.getChildFile ("Same Name.eurekapreset"));
        // On a case-sensitive file system (Linux) "same name" is its own file,
        // so only the character-stripped duplicate collides there.
        const bool caseOnlyCollides = ! juce::File::areFileNamesCaseSensitive();
        check ((collide1.failed() || ! caseOnlyCollides) && collide2.failed() && get (ep, "p2_filter_cutoff") == 77.0f,
               "AUDIT EDGE: case-only and character-stripped duplicates are refused, the original is intact");

        // Corrupt, truncated, empty, wrong-version and oversized files.
        set (ep, "p3_filter_cutoff", 33.0f);
        pm.save (2, "Valid", {}, {}, {}, true);
        const auto validText = edir.getChildFile ("Valid.eurekapreset").loadFileAsString();
        const auto bad = [&] (const juce::String& fileName, const juce::MemoryBlock& bytes)
        {
            const auto f = edir.getChildFile (fileName);
            f.replaceWithData (bytes.getData(), bytes.getSize());
            return f;
        };
        const auto text = [] (const juce::String& s) { return juce::MemoryBlock (s.toRawUTF8(), s.getNumBytesAsUTF8()); };
        juce::MemoryBlock binary;
        for (int i = 0; i < 4096; ++i) { const auto b = (char) (i * 37 + 11); binary.append (&b, 1); }
        const juce::String deep = juce::String::repeatedString ("[", 200000);
        const juce::String bigButValid = validText.replace ("\"format\"", juce::String::repeatedString (" ", 8 * 1024 * 1024) + "\"format\"");
        struct Case { juce::String file; juce::MemoryBlock bytes; };
        std::vector<Case> cases {
            { "zero.eurekapreset", {} },
            { "truncated.eurekapreset", text (validText.substring (0, validText.length() / 2)) },
            { "version2.eurekapreset", text (validText.replace ("\"version\": 1", "\"version\": 2")) },
            { "versiontext.eurekapreset", text (validText.replace ("\"version\": 1", "\"version\": \"1\"")) },
            { "wrongformat.eurekapreset", text (validText.replace ("eureka-preset", "eureka-presetX")) },
            { "badvalue.eurekapreset", text (validText.replace ("\"filter_cutoff\": 33", "\"filter_cutoff\": \"loud\"")) },
            { "binary.eurekapreset", binary },
            { "deepnest.eurekapreset", text (deep) },
            { "zero.eurekamulti", {} },
            { "deepnest.eurekamulti", text ("{\"format\": \"eureka-multi\", \"parts\": " + deep) },
            { "zero.PRO", {} },
            { "one.syx", juce::MemoryBlock ("\xf0", 1) },
            { "zero.syx", {} },
            { "riffonly.PRO", juce::MemoryBlock ("RIFF", 4) } };
        set (ep, "p4_filter_cutoff", 44.0f);
        const auto nameBefore = pm.presetName (3);
        for (const auto& c : cases)
        {
            const auto f = bad (c.file, c.bytes);
            const auto result = pm.load (3, f);
            bool listed = false;
            for (const auto& info : pm.scan())
                listed |= info.file == f;
            check (result.failed() && get (ep, "p4_filter_cutoff") == 44.0f && pm.presetName (3) == nameBefore && ! listed,
                   "AUDIT EDGE: " + c.file + " is rejected without state change and not listed (" + result.getErrorMessage() + ")");
            f.deleteFile();
        }
        {
            const auto f = bad ("big.eurekapreset", text (bigButValid));
            const auto started = juce::Time::getMillisecondCounterHiRes();
            const auto result = pm.load (3, f);
            const auto ms = juce::Time::getMillisecondCounterHiRes() - started;
            std::printf ("AUDIT EDGE: 8 MB preset load %.1f ms: %s\n", ms, result.wasOk() ? "accepted" : result.getErrorMessage().toRawUTF8());
            check (ms < 5000.0, "AUDIT EDGE: an 8 MB preset file does not stall the loader");
            // decide-engine: files over 1 MB are refused before they are read.
            bool listed = false;
            for (const auto& info : pm.scan())
                listed |= info.file == f;
            check (result.failed() && get (ep, "p4_filter_cutoff") == 44.0f && pm.presetName (3) == nameBefore && ! listed,
                   "AUDIT EDGE: an 8 MB preset file is refused cleanly, without state change, and not listed ("
                       + result.getErrorMessage() + ")");
            f.deleteFile();
        }

        // Read-only file and a folder that cannot be created.
        {
            set (ep, "filter_cutoff", 55.0f);
            pm.save (0, "Locked", {}, {}, {}, false);
            const auto locked = pm.presetFile (0);
            const auto before = locked.loadFileAsString();
            locked.setReadOnly (true);
            set (ep, "filter_cutoff", 56.0f);
            const auto over = pm.save (0, "Locked", {}, {}, {}, true);
            // An administrator account (root on Linux) can write read-only
            // files, so the refusal can only be tested where the flag holds.
            if (locked.hasWriteAccess())
                std::printf ("SKIP: AUDIT EDGE: read-only overwrite (this account can write read-only files)\n");
            else
                check (over.failed() && locked.loadFileAsString() == before,
                       "AUDIT EDGE: overwriting a read-only preset fails cleanly and leaves it intact (" + over.getErrorMessage() + ")");
            locked.setReadOnly (false);
            AmbikaAudioProcessor bp;
            bp.presets().setDirectory (locked.getChildFile ("cannot exist"));
            const auto r = bp.presets().save (0, "X", {}, {}, {}, false);
            check (r.failed(), "AUDIT EDGE: a preset folder that cannot be created gives an error (" + r.getErrorMessage() + ")");
        }

        // Files changed on disk while open.
        {
            set (ep, "filter_cutoff", 60.0f);
            pm.save (0, "Changing", {}, {}, {}, false);
            const auto f = pm.presetFile (0);
            f.deleteFile();
            set (ep, "filter_cutoff", 61.0f);
            const auto overwriteGone = pm.overwriteProgram (0);
            const auto renameGone = pm.rename (f, "Changed");
            const auto removeGone = pm.remove (f);
            check (overwriteGone.failed() && renameGone.failed() && ! f.exists() && ! edir.getChildFile ("Changed.eurekapreset").exists(),
                   "AUDIT EDGE: overwrite and rename of a preset deleted on disk fail cleanly (remove: "
                   + juce::String (removeGone.wasOk() ? "ok" : removeGone.getErrorMessage()) + ")");
            pm.neighbour (0, 1); // Must not crash with a vanished current file.
            pm.save (0, "Changing", {}, {}, {}, false);
            f.replaceWithText ("{ not json");
            const auto corruptOverwrite = pm.overwriteProgram (0);
            check (corruptOverwrite.failed() && f.loadFileAsString() == "{ not json",
                   "AUDIT EDGE: overwrite refuses a preset replaced on disk by a foreign file");
            f.replaceWithText (validText);
            pm.load (0, f);
            set (ep, "filter_cutoff", 62.0f);
            check (pm.overwriteProgram (0).wasOk() && pm.load (1, f).wasOk() && get (ep, "p2_filter_cutoff") == 62.0f,
                   "AUDIT EDGE: overwrite after an external edit writes the current sound");
        }

        // MIDI program change mapping: bank and slot bounds.
        {
            const auto src = edir.getChildFile ("Valid.eurekapreset");
            check (pm.midiBankFile (-1, 0) == juce::File() && pm.midiBankFile (52, 0) == juce::File()
                   && pm.midiBankFile (0, 128) == juce::File() && pm.midiBankFile (0, -1) == juce::File(),
                   "AUDIT MIDI: out-of-range banks and programs have no slot file");
            check (pm.midiBankFile (25, 127).getFileName() == "127.eurekapreset"
                   && pm.midiBankFile (25, 127).getParentDirectory().getFileName() == "Z"
                   && pm.midiBankFile (26, 0).getFileName() == "000.eurekamulti"
                   && pm.midiBankFile (51, 127).getParentDirectory().getFileName() == "Z",
                   "AUDIT MIDI: PROGRAM A-Z are banks 0-25, MULTI A-Z 26-51, slots 000-127");
            check (pm.assignMidiSlot (src, 52, 0).failed() && pm.assignMidiSlot (src, 0, 128).failed()
                   && pm.assignMidiSlot (src, 26, 0).failed(),
                   "AUDIT MIDI: invalid addresses and a PROGRAM in a MULTI bank are refused");
            set (ep, "filter_cutoff", 90.0f);
            check (pm.assignMidiSlot (src, 25, 127).wasOk() && pm.loadMidiProgram (25, 127, 1).wasOk()
                   && get (ep, "filter_cutoff") == 33.0f,
                   "AUDIT MIDI: bank Z slot 127 assigns and loads");
            set (ep, "filter_cutoff", 90.0f);
            check (pm.loadMidiProgram (24, 5, 1).failed() && get (ep, "filter_cutoff") == 90.0f,
                   "AUDIT MIDI: an empty user slot fails without changing the sound");
            pm.midiBankFile (24, 6).getParentDirectory().createDirectory();
            pm.midiBankFile (24, 6).replaceWithText ("");
            check (pm.loadMidiProgram (24, 6, 1).failed() && get (ep, "filter_cutoff") == 90.0f,
                   "AUDIT MIDI: a zero-byte slot file fails without changing the sound");
        }
    }

    // ===== Audit 2026-12-05: headless stress =====
    {
        struct AudioStats
        {
            long long samples = 0, nonFinite = 0, denormals = 0;
            double peak = 0;
            void add (const juce::AudioBuffer<float>& b)
            {
                for (int c = 0; c < b.getNumChannels(); ++c)
                    for (int i = 0; i < b.getNumSamples(); ++i)
                    {
                        const float x = b.getSample (c, i);
                        ++samples;
                        if (! std::isfinite (x)) { ++nonFinite; continue; }
                        if (x != 0.0f && std::abs (x) < std::numeric_limits<float>::min()) ++denormals;
                        peak = std::max (peak, (double) std::abs (x));
                    }
            }
            bool clean (double maxPeak = 8.0) const { return nonFinite == 0 && denormals == 0 && peak < maxPeak; }
            juce::String describe() const
            {
                return "peak " + juce::String (peak, 4) + ", non-finite " + juce::String (nonFinite)
                       + ", denormal " + juce::String (denormals) + ", samples " + juce::String (samples);
            }
        };
        const auto randomMidi = [] (std::mt19937& rng, juce::MidiBuffer& midi, int numSamples, bool programs)
        {
            const int extreme[] = { 0, 1, 126, 127 };
            const auto any = [&] { return (int) (rng() % 128); };
            const auto edge = [&] { return rng() % 2 ? extreme[rng() % 4] : any(); };
            const auto channel = [&] { return 1 + (int) (rng() % 16); };
            for (int e = 0; e < 4; ++e)
            {
                const int at = numSamples > 1 ? (int) (rng() % (unsigned) numSamples) : 0;
                switch (rng() % 10)
                {
                    case 0: case 1: case 2:
                        midi.addEvent (juce::MidiMessage::noteOn (channel(), edge(), (juce::uint8) edge()), at); break;
                    case 3: case 4:
                        midi.addEvent (juce::MidiMessage::noteOff (channel(), edge()), at); break;
                    case 5:
                        midi.addEvent (juce::MidiMessage::pitchWheel (channel(), rng() % 2 ? (rng() % 2 ? 0 : 16383) : (int) (rng() % 16384)), at); break;
                    case 6:
                        midi.addEvent (juce::MidiMessage::controllerEvent (channel(), any(), any()), at); break;
                    case 7:
                        midi.addEvent (juce::MidiMessage::channelPressureChange (channel(), edge()), at); break;
                    case 8:
                        midi.addEvent (juce::MidiMessage::aftertouchChange (channel(), edge(), edge()), at); break;
                    default:
                        if (programs)
                        {
                            const int ch = channel();
                            midi.addEvent (juce::MidiMessage::controllerEvent (ch, 0, rng() % 4 == 0 ? any() : (int) (rng() % 2) * 26), at);
                            midi.addEvent (juce::MidiMessage::programChange (ch, any()), at);
                        }
                        break;
                }
            }
        };
        const auto allNotesOff = [] (juce::MidiBuffer& midi)
        {
            for (int ch = 1; ch <= 16; ++ch)
            {
                for (int n = 0; n < 128; ++n)
                    midi.addEvent (juce::MidiMessage::noteOff (ch, n), 0);
                midi.addEvent (juce::MidiMessage::pitchWheel (ch, 8192), 0);
                midi.addEvent (juce::MidiMessage::controllerEvent (ch, 64, 0), 0);
            }
        };
        const auto stressDir = dir.getChildFile ("audit-stress");

        std::fflush (stdout);
        // 1. Every parameter automated every block: in range, out of range, NaN/inf.
        {
            const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
            const std::vector<std::vector<float>> passes {
                { 0.0f, 1.0f, -1.0f }, // -1 here means a uniform random value
                { -1.0f, 2.0f, -1.0e30f, 1.0e30f, -0.001f, 1.001f },
                { nan, inf, -inf } };
            const char* passNames[] = { "in range (0, 1, random)", "out of range (-1, 2, +-1e30)", "NaN and infinity" };
            for (size_t pass = 0; pass < passes.size(); ++pass)
            {
                AmbikaAudioProcessor sp;
                sp.presets().setDirectory (stressDir);
                sp.presets().setUseTrash (false);
                sp.prepareToPlay (48000.0, 512);
                const auto& params = sp.getParameters();
                std::mt19937 rng (20261205u + (unsigned) pass);
                AudioStats stats;
                juce::AudioBuffer<float> audio (2, 512);
                long long automated = 0;
                for (int block = 0; block < 900; ++block) // ~9.6 s
                {
                    for (auto* p : params)
                    {
                        if (rng() % 3 != 0) continue;
                        float v = passes[pass][rng() % passes[pass].size()];
                        if (pass == 0 && v == -1.0f) v = std::uniform_real_distribution<float> (0.0f, 1.0f) (rng);
                        if (pass > 0 && rng() % 2) v = std::uniform_real_distribution<float> (0.0f, 1.0f) (rng);
                        p->setValue (v);
                        ++automated;
                    }
                    juce::MidiBuffer midi;
                    randomMidi (rng, midi, 512, false);
                    sp.processBlock (audio, midi);
                    stats.add (audio);
                }
                int badRaw = 0;
                juce::String badIds;
                for (auto* p : params)
                    if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
                    {
                        const auto* raw = sp.parameters().getRawParameterValue (ranged->getParameterID());
                        const auto& range = ranged->getNormalisableRange();
                        if (raw != nullptr && ! (raw->load() >= range.start && raw->load() <= range.end))
                        {
                            if (++badRaw <= 5) badIds << ranged->getParameterID() << "=" << juce::String (raw->load()) << " ";
                        }
                    }
                std::printf ("AUDIT STRESS automation %s: %lld writes, %s, stored values outside range %d %s\n",
                             passNames[pass], automated, stats.describe().toRawUTF8(), badRaw, badIds.toRawUTF8());
                check (stats.clean(), juce::String ("AUDIT STRESS: every parameter automated every block, ")
                       + passNames[pass] + ": finite output (" + stats.describe() + ")");
                check (badRaw == 0, juce::String ("AUDIT STRESS: ") + passNames[pass]
                       + ": stored parameter values stay in range (" + juce::String (badRaw) + " outside)");
                sp.releaseResources();
            }
        }

        std::fflush (stdout);
        // 2. Sample-rate and buffer-size changes mid-stream, notes held.
        {
            AmbikaAudioProcessor sp;
            sp.presets().setDirectory (stressDir);
            const double rates[] = { 22050, 32000, 44100, 48000, 88200, 96000, 176400, 192000 };
            const int sizes[] = { 1, 2, 3, 7, 31, 64, 127, 333, 512, 1000, 1023, 2049, 4096 };
            std::mt19937 rng (99);
            bool allClean = true, allSounding = true;
            juce::String detail;
            int step = 0;
            for (int round = 0; round < 3; ++round)
                for (const auto rate : rates)
                {
                    const int size = sizes[(size_t) (step++ * 5) % std::size (sizes)];
                    if (rng() % 2) sp.releaseResources(); // Some hosts re-prepare without releasing.
                    sp.prepareToPlay (rate, size);
                    AudioStats stats;
                    juce::AudioBuffer<float> audio (2, size * 2);
                    const int total = (int) (rate * 0.3);
                    for (int done = 0; done < total;)
                    {
                        // Mostly up to the announced size, sometimes larger (hosts do break it).
                        int n = 1 + (int) (rng() % (unsigned) size);
                        if (rng() % 50 == 0) n = size * 2;
                        n = std::min (n, total - done);
                        juce::AudioBuffer<float> view (audio.getArrayOfWritePointers(), 2, n);
                        juce::MidiBuffer midi;
                        if (done == 0)
                            midi.addEvent (juce::MidiMessage::noteOn (1, 48 + round * 12, (juce::uint8) 100), 0);
                        sp.processBlock (view, midi);
                        stats.add (view);
                        done += n;
                    }
                    juce::MidiBuffer off;
                    allNotesOff (off);
                    juce::AudioBuffer<float> tail (2, 1);
                    sp.processBlock (tail, off);
                    allClean &= stats.clean();
                    allSounding &= stats.peak > 1.0e-3;
                    detail << (int) rate << "/" << size << ": " << juce::String (stats.peak, 3)
                           << (stats.clean() ? "" : " BAD") << "; ";
                }
            std::printf ("AUDIT STRESS rate/size: %s\n", detail.toRawUTF8());
            check (allClean, "AUDIT STRESS: 22.05-192 kHz and 1-4096 sample blocks (odd sizes, oversize blocks) render finite audio");
            check (allSounding, "AUDIT STRESS: a note sounds after every sample-rate/block-size change");
        }

        std::fflush (stdout);
        // 3. State save/restore, preset loads and program changes on the
        //    message thread while another thread renders.
        {
            AmbikaAudioProcessor cp;
            cp.presets().setDirectory (stressDir);
            cp.presets().setUseTrash (false);
            cp.prepareToPlay (48000.0, 256);
            std::atomic<bool> stop { false };
            std::atomic<long long> blocks { 0 };
            AudioStats stats;
            std::thread audioThread ([&] {
                std::mt19937 arng (7);
                juce::AudioBuffer<float> audio (2, 256);
                while (! stop.load())
                {
                    juce::MidiBuffer midi;
                    randomMidi (arng, midi, 256, true);
                    {
                        const juce::ScopedLock callback (cp.getCallbackLock());
                        cp.processBlock (audio, midi);
                    }
                    stats.add (audio);
                    ++blocks;
                }
            });
            std::mt19937 rng (11);
            const auto& factory = PresetManager::factoryPresets();
            const auto& params = cp.getParameters();
            std::vector<juce::MemoryBlock> states;
            const auto started = juce::Time::getMillisecondCounterHiRes();
            int roundTrips = 0, loads = 0, loadFailures = 0;
            while (juce::Time::getMillisecondCounterHiRes() - started < 8000.0)
            {
                juce::MemoryBlock state;
                cp.getStateInformation (state);
                states.push_back (state);
                const auto& restore = states[rng() % states.size()];
                cp.setStateInformation (restore.getData(), (int) restore.getSize());
                ++roundTrips;
                for (int i = 0; i < 40; ++i)
                {
                    auto* p = params[(int) (rng() % (unsigned) params.size())];
                    p->setValueNotifyingHost (std::uniform_real_distribution<float> (0.0f, 1.0f) (rng));
                }
                if (rng() % 3 == 0)
                {
                    ++loads;
                    loadFailures += cp.presets().load ((int) (rng() % 6), factory[rng() % factory.size()].file).failed() ? 1 : 0;
                }
                if (rng() % 4 == 0) cp.setCurrentProgram ((int) (rng() % 129));
                juce::Timer::callPendingTimersSynchronously();
                if (states.size() > 32) states.erase (states.begin());
            }
            stop = true;
            audioThread.join();
            for (int i = 0; i < 10; ++i) { juce::Thread::sleep (5); juce::Timer::callPendingTimersSynchronously(); }
            juce::MemoryBlock a, b;
            cp.getStateInformation (a);
            cp.setStateInformation (a.getData(), (int) a.getSize());
            cp.getStateInformation (b);
            const auto xa = AmbikaAudioProcessor::getXmlFromBinary (a.getData(), (int) a.getSize());
            const auto xb = AmbikaAudioProcessor::getXmlFromBinary (b.getData(), (int) b.getSize());
            const bool same = xa != nullptr && xb != nullptr && xa->isEquivalentTo (xb.get(), false);
            std::printf ("AUDIT STRESS concurrent: %d state round trips, %d preset loads (%d failed), %lld audio blocks, %s\n",
                         roundTrips, loads, loadFailures, blocks.load(), stats.describe().toRawUTF8());
            check (stats.clean() && blocks.load() > 100 && loadFailures == 0,
                   "AUDIT STRESS: state save/restore, preset loads, program changes and automation while rendering on another thread");
            check (same, "AUDIT STRESS: after the stress run, state -> restore -> state is unchanged");
            // Garbage, truncated and empty state blobs must be ignored safely.
            juce::MemoryBlock junk;
            for (int i = 0; i < 1000; ++i) { const auto ch = (char) rng(); junk.append (&ch, 1); }
            cp.setStateInformation (junk.getData(), (int) junk.getSize());
            cp.setStateInformation (a.getData(), (int) a.getSize() / 2);
            cp.setStateInformation (nullptr, 0);
            juce::MemoryBlock c;
            cp.getStateInformation (c);
            const auto xc = AmbikaAudioProcessor::getXmlFromBinary (c.getData(), (int) c.getSize());
            check (xc != nullptr && xb != nullptr && xc->isEquivalentTo (xb.get(), false),
                   "AUDIT STRESS: garbage, truncated and empty state blobs are ignored");
            cp.releaseResources();
        }

        std::fflush (stdout);
        // 4. Long run: three minutes of audio with chords on every part,
        //    factory program changes and extreme pitch bends.
        {
            AmbikaAudioProcessor lp;
            lp.presets().setDirectory (stressDir);
            const double rate = 48000.0;
            const int block = 480;
            lp.prepareToPlay (rate, block);
            std::mt19937 rng (5);
            juce::AudioBuffer<float> audio (2, block);
            AudioStats stats;
            double worstDc = 0, sum[2] = { 0, 0 }, memoryAt20 = 0;
            int counted = 0;
            // 40 s by default so ctest stays quick; the audit ran
            // AMBIKA_AUDIT_LONG_SECONDS=180.
            const int seconds = juce::jmax (30, juce::SystemStats::getEnvironmentVariable ("AMBIKA_AUDIT_LONG_SECONDS", "40").getIntValue());
            const auto started = juce::Time::getMillisecondCounterHiRes();
            std::vector<std::pair<int, int>> held;
            for (int b = 0; b < seconds * (int) rate / block; ++b)
            {
                juce::MidiBuffer midi;
                const int t = b * block;
                if (t % (int) (rate / 2) == 0)
                {
                    for (const auto& [ch, n] : held) midi.addEvent (juce::MidiMessage::noteOff (ch, n), 0);
                    held.clear();
                    for (int k = 0; k < 4; ++k)
                    {
                        const int ch = 1 + (int) (rng() % 6), n = (int) (rng() % 128);
                        midi.addEvent (juce::MidiMessage::noteOn (ch, n, (juce::uint8) (1 + rng() % 127)), 1);
                        held.emplace_back (ch, n);
                    }
                    midi.addEvent (juce::MidiMessage::pitchWheel (1 + (int) (rng() % 6), (int) (rng() % 3) * 8191), 2);
                }
                if (t % (int) (rate * 10) == 0)
                {
                    midi.addEvent (juce::MidiMessage::controllerEvent (1, 0, 0), 3);
                    midi.addEvent (juce::MidiMessage::programChange (1, (int) (rng() % 128)), 3);
                }
                lp.processBlock (audio, midi);
                if (b % 20 == 0) juce::Timer::callPendingTimersSynchronously();
                stats.add (audio);
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < block; ++i)
                        sum[c] += audio.getSample (c, i);
                counted += block;
                if (counted >= (int) rate)
                {
                    worstDc = std::max ({ worstDc, std::abs (sum[0] / counted), std::abs (sum[1] / counted) });
                    sum[0] = sum[1] = 0;
                    counted = 0;
                }
                if (t == 20 * (int) rate) memoryAt20 = auditCommittedMegabytes();
            }
            const double memoryAtEnd = auditCommittedMegabytes();
            // Release everything, then the voices must fall silent.
            juce::MidiBuffer off;
            allNotesOff (off);
            lp.processBlock (audio, off);
            AudioStats tail;
            for (int b = 0; b < (int) (rate * 10) / block; ++b)
            {
                juce::MidiBuffer none;
                lp.processBlock (audio, none);
                if (b >= (int) (rate * 8) / block) tail.add (audio);
            }
            const auto ms = juce::Time::getMillisecondCounterHiRes() - started;
            std::printf ("AUDIT STRESS long run: %d s audio in %.1f s, %s, worst 1 s DC %.6f, memory %.1f -> %.1f MB, tail peak %.6f\n",
                         seconds, ms / 1000.0, stats.describe().toRawUTF8(), worstDc, memoryAt20, memoryAtEnd, tail.peak);
            check (stats.clean(), "AUDIT STRESS: " + juce::String (seconds) + " s of audio: no NaN, infinity or denormal output, peak below 8");
            check (worstDc < 0.05, "AUDIT STRESS: no DC runaway (worst one-second mean " + juce::String (worstDc, 6) + ")");
            check (memoryAtEnd - memoryAt20 < 16.0, "AUDIT STRESS: no memory growth over the long run ("
                   + juce::String (memoryAtEnd - memoryAt20, 2) + " MB)");
            check (tail.peak < 1.0e-3, "AUDIT STRESS: after note-offs on every channel the output falls silent (tail peak "
                   + juce::String (tail.peak, 6) + ")");
        }

        std::fflush (stdout);
        // 5. Extreme notes, velocities and pitch bends on an Init patch; no stuck notes.
        {
            AmbikaAudioProcessor xp;
            xp.presets().setDirectory (stressDir);
            xp.prepareToPlay (44100.0, 64);
            juce::AudioBuffer<float> audio (2, 64);
            AudioStats stats;
            for (int round = 0; round < 3; ++round)
            {
                juce::MidiBuffer midi;
                for (int ch = 1; ch <= 16; ++ch)
                    for (int n : { 0, 1, 64, 126, 127 })
                        midi.addEvent (juce::MidiMessage::noteOn (ch, n, (juce::uint8) (round == 0 ? 1 : 127)), 0);
                midi.addEvent (juce::MidiMessage::pitchWheel (1, round == 1 ? 0 : 16383), 1);
                // Every note of channel 1 at once: voice stealing.
                for (int n = 0; n < 128; ++n)
                    midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 127), 2);
                // Note-off before note-on in the same block, then a duplicate note-on.
                midi.addEvent (juce::MidiMessage::noteOff (2, 60), 3);
                midi.addEvent (juce::MidiMessage::noteOn (2, 60, (juce::uint8) 127), 3);
                midi.addEvent (juce::MidiMessage::noteOn (2, 60, (juce::uint8) 127), 4);
                xp.processBlock (audio, midi);
                stats.add (audio);
                for (int b = 0; b < 2000; ++b)
                {
                    juce::MidiBuffer none;
                    xp.processBlock (audio, none);
                    stats.add (audio);
                }
                juce::MidiBuffer off;
                allNotesOff (off);
                xp.processBlock (audio, off);
            }
            AudioStats tail;
            for (int b = 0; b < 44100 * 4 / 64; ++b)
            {
                juce::MidiBuffer none;
                xp.processBlock (audio, none);
                if (b >= 44100 * 3 / 64) tail.add (audio);
            }
            std::printf ("AUDIT STRESS extreme MIDI: %s, tail peak %.6f\n", stats.describe().toRawUTF8(), tail.peak);
            check (stats.clean() && stats.peak > 1.0e-3,
                   "AUDIT STRESS: notes 0/127, velocities 1/127, pitch bend 0/16383, 128-note chords render finite audio");
            check (tail.peak < 1.0e-4, "AUDIT STRESS: no stuck notes after extreme MIDI (tail peak " + juce::String (tail.peak, 6) + ")");
        }
    }
    } // end opt-in audit block

    PresetManager::documentsFolder() = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    docs.deleteRecursively();
    dir.deleteRecursively();
    settingsFile.deleteFile();
    std::printf ("%s (%d failure%s)\n", failures ? "FAILED" : "OK", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
