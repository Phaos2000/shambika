// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include "Extras.h"
#include "HardwareLink.h"
#include "MidiClock.h"
#include "MidiRootMailbox.h"
#include "PageModel.h"
#include "PluginParameters.h"
#include "PresetManager.h"
#include "StorageClipboard.h"
#include "PluginParameterEventSink.h"
#include "engine.h"

namespace ambika_plugin
{
    class AmbikaAudioProcessor final : public juce::AudioProcessor, private juce::Timer, public VST3ParameterEventSink,
                                       private HardwareLink::Source
    {
    public:
        AmbikaAudioProcessor();
        ~AmbikaAudioProcessor() override;

        void prepareToPlay (double sampleRate, int samplesPerBlock) override;
        void releaseResources() override;
        void reset() override;
        // Development-only render-session entry points. Called with audio
        // processing stopped; not enabled by the shipped host lifecycle.
        // The bank remains owned until endPreparedMidiRender or destruction.
        bool prepareOfflineMidiBank() noexcept override;
        bool beginOfflineProcessing() noexcept override;
        bool finishOfflineProcessing() noexcept override;
        bool offlinePreparationAvailable() const noexcept override
        {
            return ! offlinePreparationUnavailable.load (std::memory_order_acquire);
        }
        void beginVST3ParameterChanges (bool flush) noexcept override;
        void addVST3ParameterPoint (juce::AudioProcessorParameter*, float, int) noexcept override;        bool beginPreparedMidiRender();
        void endPreparedMidiRender();
        juce::Result commitPreparedMidiRender();

        bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
        using AudioProcessor::processBlock;

        juce::AudioProcessorEditor* createEditor() override;
        bool hasEditor() const override { return true; }

        const juce::String getName() const override { return JucePlugin_Name; }
        bool acceptsMidi() const override { return true; }
        bool producesMidi() const override { return false; }
        bool isMidiEffect() const override { return false; }
        double getTailLengthSeconds() const override { return 0.0; }

        // VST3 exposes a root-unit program selector, without a MIDI channel.
        // 128 is a no-op "current setup" slot to avoid replacing the initial patch.
        int getNumPrograms() override { return 129; }
        int getCurrentProgram() override { return (int) MidiRootMailbox::slot (rootMailbox.snapshot()); }
        void setCurrentProgram (int) override;
        const juce::String getProgramName (int) override;
        void changeProgramName (int, const juce::String&) override {}

#if defined(AMBIKA_TEST_ROOT_MAILBOX)
        // In-process test only: pause a producer during routing-mask capture.
        // Installed/cleared with all test producers stopped.
        void setProgramMaskHookForTest (void (*hook)(void*), void* context) noexcept
        {
            programMaskHook = hook;
            programMaskContext = context;
        }
        void setOversamplingPreparationHookForTest (void (*hook)(void*, int, double), void* context) noexcept
        {
            oversamplingPreparationHook = hook;
            oversamplingPreparationContext = context;
        }
        void setPreparedRootClaimHookForTest (void (*hook)(AmbikaAudioProcessor&)) noexcept
        {
            preparedRootClaimHook = hook;
        }
#endif

        void getStateInformation (juce::MemoryBlock& destData) override;
        void setStateInformation (const void* data, int sizeInBytes) override;

        juce::AudioProcessorValueTreeState& parameters() { return state; }
        PresetManager& presets() { return presetManager; }
        // Clipboard and version history (copy / swap / paste / undo), as the
        // hardware's Storage: see StorageClipboard.h. Lives as long as the
        // instance; not saved.
        StorageClipboard& clipboard() { return storageClipboard; }

        // For the editor: activity (VCA level 0..255) and owner part of each voice.
        uint8_t voiceLevel (int voice) const { return voiceLevels[(size_t) voice].load (std::memory_order_relaxed); }
        uint8_t voiceOwner (int voice) const { return voiceOwners[(size_t) voice].load (std::memory_order_relaxed); }
        uint8_t voiceTriggers (int voice) const { return voiceTriggerCounts[(size_t) voice].load (std::memory_order_relaxed); }
        // Whether the host has enabled a voice's own output bus, and whether
        // the voice is playing on it (set to "own output" and enabled).
        bool voiceBusEnabled (int voice) const { return (voiceBusMask.load (std::memory_order_relaxed) >> voice) & 1; }
        bool voiceDirect (int voice) const { return (voiceDirectMask.load (std::memory_order_relaxed) >> voice) & 1; }

        // Output buses: 0 = main mix, 1..6 = voice 1..6.
        static constexpr int kVoiceBusOffset = 1;

        // Where each part's sequencers are, for the editor: sequence 0..2
        // (Seq 1, Seq 2, pattern) or 3 (arpeggiator rhythm); -1 = not started.
        int currentStep (int part, int sequence) const
        {
            const auto step = currentSteps[(size_t) (part * 4 + sequence)].load (std::memory_order_relaxed);
            return step == 0xff ? -1 : (int) step;
        }

        // The part shown in the editor; saved with the project.
        int editedPart() const { return editedPartIndex.load(); }
        void setEditedPart (int part) { editedPartIndex = juce::jlimit (0, kNumParts - 1, part); }
        // Editor pixel zoom in half steps (2 = 1x, 3 = 1.5x, 4 = 2x, 6 = 3x). A
        // per-user setting, not part of the song: the last size picked is saved
        // to userSettingsFile() and every new instance opens at it.
        int editorZoomHalves() const { return editorZoomFactor.load(); }
        void setEditorZoomHalves (int halves);
        // Editor theme ("pixel" or "hardware", see ThemeView.h) and the
        // hardware panel's size in quarter steps (3 = 0.75x, 4, 6 or 8 = 2x): per-user settings
        // like the zoom. Message thread only.
        juce::String theme() const { return themeSetting; }
        // Switching the look: the built-in skin of that look (a user skin on
        // the same look is kept).
        void setTheme (const juce::String& id);
        // The skin (skin::available() id, see Skin.h): a per-user setting. Its
        // base look is theme(). Message thread only.
        juce::String skin() const { return skinSetting; }
        void setSkin (const juce::String& id);
        bool showKnobValues() const { return showKnobValuesSetting; }
        void setShowKnobValues (bool show);
        // OPTIONS > PART COLOURS (off by default): the display and the part
        // keys in each part's own colour (skin roles part1..part6).
        bool partColours() const { return partColoursSetting; }
        void setPartColours (bool on);
        int hardwareZoomQuarters() const { return hardwareZoomSetting; }
        void setHardwareZoomQuarters (int quarters);
        // The preset lists' order (preset_sort::Order as a number, 0-3), shared
        // by both themes: a per-user setting ("presetSort"). Message thread only.
        int presetSortOrder() const { return presetSortSetting; }
        void setPresetSortOrder (int order);
        // Per-user filter card settings. The default card (stored choice:
        // SVF, 4P, SMR4, SMR4 2-pole) goes on every voice of a new instance
        // and on INIT ALL PARTS; OPTIONS > CARDS sets it. PRESET CARDS off
        // (the default, as the hardware): programs and multis play through
        // the cards fitted; on: they load their own cards.
        int defaultCard() const { return defaultCardSetting.load (std::memory_order_relaxed); }
        void setDefaultCard (int stored);
        bool loadsPresetCards() const { return presetCardsSetting.load (std::memory_order_relaxed); }
        void setLoadsPresetCards (bool on);
        // Voice layout INIT ALL gives (host parameter multi_all_voices_on_part1,
        // saved with the song): off = the hardware's (voices 1, 3, 5 on part 1
        // / channel 1, voices 2, 4, 6 on part 2 / channel 2), on = all six
        // voices on part 1, all channels; on needs EXTRAS and VOICE ROUTING.
        // From the editor, choosing the other layout also applies it now;
        // automation and state loads only change what INIT ALL gives.
        bool allVoicesOnPart1() const { return rawAllVoicesOnPart1->load (std::memory_order_relaxed) >= 0.5f; }
        void setAllVoicesOnPart1 (bool on);
        // OPTIONS > VOICES ON: 0 = PART 1, 1 = PARTS 1-2 (the hardware's start),
        // 2 = PARTS 1-6 (voice n on part n, part n on MIDI channel n). 2 is
        // read from the routing itself; it is not a stored default.
        enum VoiceLayout { kLayoutPart1 = 0, kLayoutParts12 = 1, kLayoutParts16 = 2 };
        int voiceLayout() const;
        bool partHasVoices (int part) const;  // from the MULTI routing parameters
        void setVoiceLayout (int layout);
        // Internal rate of the filter cards as a multiple of the hardware's
        // 39.2 kHz: 2 (default) or 4 (quality: the cutoff and the whistle stay
        // true up to the top of the range, at about twice the filter cost).
        // Saved with the project; a change from the editor is also the per-user
        // default ("oversampling") for new instances.
        bool receivesPrograms() const { return receivePrograms.load(std::memory_order_relaxed); }
        void setReceivesPrograms(bool on);
        bool importsYam() const { return yamImport.load(std::memory_order_relaxed); }
        // AMBIKA LINK (HardwareLink.h). Ports are a per-user setting (they
        // belong to this computer); on/off, SOUND and FOLLOW are saved with
        // the project. Message thread.
        HardwareLink& ambikaLink() { return *hardwareLink; }
        juce::Result connectAmbika (const juce::String& inputId, const juce::String& outputId);
        void disconnectAmbika();
        juce::String ambikaOutputId() const { return linkOutputId; }
        juce::String ambikaInputId() const { return linkInputId; }
        void setAmbikaSound (HardwareLink::Sound s);
        void setAmbikaFollow (bool on);
        void setImportsYam(bool on) { yamImport.store(on, std::memory_order_relaxed); }
        int oversampling() const { return oversamplingSetting.load(); }
        void setOversampling (int factor);
#if defined(AMBIKA_TEST_OVERSAMPLING)
        int engineOversamplingForTest()
        {
            const juce::ScopedLock lock (getCallbackLock());
            return engine->oversampling();
        }
#endif
        // EXTRAS: the features eureka adds to the hardware (see Extras.h),
        // each a host parameter saved with the song, under a master switch.
        // An EXTRA is on when the master and its own switch are on; with all
        // off the plug-in behaves as the hardware. Settings an EXTRA uses are
        // kept while it is off. New instances and INIT ALL take the per-user
        // default, which only saveExtrasAsDefault() writes.
        bool extrasMasterOn() const { return rawExtrasMaster->load (std::memory_order_relaxed) >= 0.5f; }
        bool extraSwitch (AdditionId id) const { const auto i = (size_t) id; return i < rawExtras.size() && rawExtras[i] != nullptr && rawExtras[i]->load (std::memory_order_relaxed) >= 0.5f; }
        bool extraOn (AdditionId id) const { return extrasMasterOn() && extraSwitch (id) && page_model::extraOffered (id); }
        uint32_t extrasMask() const;  // bit n = extraOn (AdditionId n)
        // Editor clicks: this instance only, as one host gesture each.
        void setExtrasMaster (bool on);
        void setExtra (AdditionId id, bool on);
        void setAllExtras (bool on);  // HARDWARE (false) or ALL ON (true): the master and every switch
        // The master, the switches and the voice layout option of this instance
        // become the default for new instances and INIT ALL.
        void saveExtrasAsDefault();
        ExtrasDefaults extrasDefaults() const;
        // The output gain knob in dB; 0 dB while OUTPUT GAIN is off.
        float outputGainDb() const { return extraOn (AdditionId::OutputGain) ? outputGain->load() : 0.0f; }
        // Faceplate colours: the lit display colour and the lit LED colour,
        // 0xrrggbb, 0 = the default. Per user, not an EXTRA.
        juce::uint32 displayColour() const { return displayColourSetting; }
        juce::uint32 ledColour() const { return ledColourSetting; }
        void setColours (juce::uint32 display, juce::uint32 led, bool save = true);  // save: write the settings file

        // Where presets are read and saved: PresetManager::defaultDirectory()
        // (Documents/Shambika/Presets) unless the user chose another folder,
        // which is a per-user setting ("presetFolder"). An empty file or the
        // default folder goes back to the default.
        juce::File presetFolder() const { return presetManager.getDirectory(); }
        bool presetFolderIsDefault() const { return presetManager.usesDefaultDirectory(); }
        void setPresetFolder (const juce::File& folder);

        // %APPDATA%\Shambika\Shambika.settings (macOS ~/Library/Shambika); tests
        // point it elsewhere. Until the first write the plug-in reads the
        // settings saved before Shambika (%APPDATA%\eureka\eureka.settings);
        // the first write copies them over and leaves the old file.
        static juce::File& userSettingsFile();
        static juce::File defaultUserSettingsFile();
        static juce::File legacyUserSettingsFile();

    private:
        static BusesProperties makeBuses();
        void applyParameters();
        // Audio owns these two preallocated frames. Bulk writers publish an
        // odd epoch before changing APVTS values and an even epoch afterwards.
        // A racing capture is discarded; the previous complete frame remains
        // valid without waiting for a writer or acquiring its transaction lock.
        struct RenderParameterFrame
        {
            std::array<std::vector<float>, kNumParts> parts;
            std::array<int, kNumVoices> owners {}, outputs {};
            std::array<int, kNumVoices> cards {};
            std::array<std::array<int, 3>, kNumParts> ranges {};
            uint32_t extras = 0;
            int mode = 0, unison = 1, groove = 0, grooveDepth = 0, release = 0;
            float bpm = 120.f, gainDb = 0.f;
        };
        RenderParameterFrame renderFrame, captureFrame;
        std::atomic<uint64_t> renderParameterEpoch { 0 };
        unsigned renderTransactionDepth = 0; // protected by programTransaction
        void beginRenderTransaction();
        void endRenderTransaction();
        bool captureRenderParameters();
        // Explicitly prepared experimental session. No bank access or
        // destruction outside the stopped lifecycle / audio reader contract.
        std::unique_ptr<const PreparedMidiBank> preparedRenderBank;
        std::atomic<bool> preparedRenderActive { false };
        MidiParameterImage preparedImage, observedImage;
        PreparedMidiCommit preparedCommit;
        // Single audio publisher, serialized non-audio state readers.
        // Each slot is pre-sized; ownership protects every non-atomic byte.
        struct PreparedPublication
        {
            MidiParameterImage image, observed;
            PreparedMidiCommit commit;
            uint64_t epoch = 0;
            std::atomic<unsigned> owned { 0 };
        };
        std::array<PreparedPublication,3> preparedPublications;
        std::atomic<int> preparedPublished { -1 };
        void publishPreparedRender() noexcept;
        bool copyPreparedRender(MidiParameterImage&, MidiParameterImage&, PreparedMidiCommit&, uint64_t&);

        struct ParameterTarget
        {
            juce::AudioProcessorParameter* parameter = nullptr;
            size_t targetIndex = 0;
        };
        struct ParameterPoint
        {
            size_t targetIndex = 0;
            juce::RangedAudioParameter* parameter = nullptr;
            float normalizedValue = 0.f;
            int sampleOffset = 0;
            uint32_t sequence = 0;
            uint64_t projectEpoch = 0;
        };
        static constexpr size_t maxVST3ParameterPoints = 4096;
        std::vector<ParameterTarget> parameterTargetsByPointer;
        std::vector<uint8_t> preparedParameterTouched;
        std::vector<ParameterPoint> parameterPoints;
        std::atomic<size_t> parameterPointCount { 0 };
        std::atomic<size_t> pendingFlushPointCount { 0 };
        std::atomic<bool> parameterPointOverflow { false };
        bool currentParameterBatchIsFlush = false; // VST3 process/flush calls are serialized by the host.
        uint32_t nextParameterPointSequence = 0;
        size_t partParameterCount = 0, globalParameterCount = 0, outputGainTargetIndex = 0;
        juce::RangedAudioParameter* outputGainParameter = nullptr;
        float capturedOutputGain = 0.f, preparedOutputGain = 0.f, observedOutputGain = 0.f;
        std::atomic<bool> preparedBankReady { false };
        std::atomic<bool> offlinePreparationUnavailable { false };
        std::atomic<bool> offlineTransitionPending { false };
        std::atomic<bool> timerDeliveryActive { false };
        bool preparePreparedMidiStorageLocked();
        void activatePreparedMidiRenderNoAlloc() noexcept;
        bool applyVST3ParameterPointsAt (int sampleOffset, size_t& index, size_t count) noexcept;
        void clearVST3ParameterPoints() noexcept;        std::vector<juce::RangedAudioParameter*> preparedGlobalParams;
        std::vector<std::atomic<float>*> preparedGlobalRaw;
        std::vector<float> capturedGlobals;
        uint64_t preparedEpoch = 0, acceptedRenderEpoch = 0;
        bool preparedObserved = false;
        void mergePreparedHostFrame();
        void projectPreparedFrame();
        bool applyPreparedProgram (uint8_t channel, uint8_t slot,
                                   std::optional<MidiRootMailbox::Epoch> claimedRootEpoch = {});


        void handleMidi (const juce::MidiMessage& message);
        // NRPN receive, as the hardware (controller/part.cc ControlChange):
        // CC99/98 select an 8-bit address, CC6 latches the value's top bit,
        // CC38 sets the value, CC96/97 step it. Audio-thread state, per part.
        struct NrpnState { uint8_t addressMsb = 0, address = 0, dataMsb = 0; };
        std::array<NrpnState, kNumParts> nrpn {};
        // Hardware address -> engine parameter index, -1 where the hardware
        // rejects the address. Pattern bytes carry a second parameter in
        // their top bit (note + gate, velocity + tie).
        std::array<int16_t, 256> nrpnParameter {}, nrpnFlagParameter {};
        // Values applied by NRPN, waiting for the timer to tell the host
        // (INT_MIN = none). Indexed part * parameter count + parameter.
        std::unique_ptr<std::atomic<int>[]> nrpnPending;
        std::atomic<bool> nrpnPendingAny { false };
        bool handleNrpn (uint8_t channel, int controller, uint8_t value);
        void applyNrpnValue (int part, int parameter, int value, bool prepared);
        void publishNrpnToHost();
        void clearNrpnPending();
        void timerCallback() override;
        uint8_t midiProgramPartMask (uint8_t channel) const;
        struct MidiProgramRequest { uint32_t epoch = 0; uint8_t bank = 0, slot = 0, parts = 0; };
        void enqueueMidiProgram (uint8_t channel, uint8_t slot);
        // Audio thread writes, message thread drains. No allocation, file I/O,
        // or host callbacks from the audio-thread program-change path.
        static constexpr int midiQueueCapacity = 65;
        juce::AbstractFifo midiProgramFifo { midiQueueCapacity };
        std::array<MidiProgramRequest, midiQueueCapacity> midiProgramQueue {};
        // The VST3 root selector can be called by either thread. Its selected
        // slot and pending payload must commit together; odd generations
        // still invalidate delayed producers and FIFO requests during recall.
        MidiRootMailbox rootMailbox;
        juce::CriticalSection programTransaction;
        void advanceMidiGeneration (bool resetSelection);
        void finishMidiGeneration();
        void selectMidiBank (uint8_t bank);
        std::atomic<bool> receivePrograms { true }, yamImport { false };
#if defined(AMBIKA_TEST_ROOT_MAILBOX)
        void (*programMaskHook)(void*) = nullptr;
        void* programMaskContext = nullptr;
        void (*preparedRootClaimHook)(AmbikaAudioProcessor&) = nullptr;
        void (*oversamplingPreparationHook)(void*, int, double) = nullptr;
        void* oversamplingPreparationContext = nullptr;
#endif
        void loadPresetFolderSetting (const juce::PropertiesFile& settings);

        // HardwareLink::Source
        void readPart (int part, int* values) override;
        void readMulti (hwlink::MultiBytes& multi) override;
        int partChannel (int part) override;
        bool yamHardware() override { return importsYam(); }
        void applyDump (int part, const std::vector<std::pair<int, hwlink::Bytes>>& objects) override;
        juce::String linkOutputId, linkInputId;
        std::atomic<bool> linkWanted { false };  // project state: reconnect on load
        std::atomic<bool> linkRestorePending { false };

        juce::AudioProcessorValueTreeState state;
        PresetManager presetManager { state };
        StorageClipboard storageClipboard { state };
        // Engine holds ~20 KB of voice state; keep it off the object.
        std::unique_ptr<ambika::plugin::Engine> engine;
        std::unique_ptr<HardwareLink> hardwareLink;

        // Engine parameters per part, in engine table order.
        std::array<std::vector<std::atomic<float>*>, kNumParts> rawParameters;
        std::array<std::vector<int>, kNumParts> appliedValues;
        std::array<std::vector<float>, kNumParts> appliedRawValues;
        std::array<bool, kNumParts> appliedRawValid {};
        std::array<std::atomic<float>*, kNumVoices> rawVoiceParts {};
        std::array<std::atomic<float>*, kNumVoices> rawVoiceOutputs {};
        std::vector<float> voiceScratch;  // Direct outputs the host gave no room for.
        std::atomic<int> voiceBusMask { 0 }, voiceDirectMask { 0 };
        std::atomic<float>* rawExtrasMaster = nullptr;
        std::array<std::atomic<float>*, kNumAdditions> rawExtras {};
        std::atomic<float>* rawAllVoicesOnPart1 = nullptr;
        int64_t appliedExtrasMask = -1;
        void setBoolParameter (const juce::String& id, bool on);
        bool applyOversampling (int factor, bool saveAsDefault = false);
        void publishEngineLatency();
        // The callback lock protects request order, engine rate changes and latency publication ownership.
        uint64_t oversamplingRequest = 0;
        bool publishingEngineLatency = false;
        std::atomic<int> oversamplingSetting { 2 };  // applied factor for the editor and project state
        juce::uint32 displayColourSetting = 0, ledColourSetting = 0;
        juce::String themeSetting { "hardware" };
        juce::String skinSetting { "panel" };
        void readSkinSetting (juce::PropertiesFile&);
        bool showKnobValuesSetting = false;
        bool partColoursSetting = false;
        int hardwareZoomSetting = 4;
        int presetSortSetting = 0;
        std::atomic<int> defaultCardSetting { 0 };
        std::atomic<bool> presetCardsSetting { false };
        std::array<int, kNumVoices> appliedVoiceParts {};
        // Filter card per physical voice.
        std::array<std::atomic<float>*, kNumVoices> rawVoiceCards {};
        std::array<int, kNumVoices> appliedVoiceCards {};
        std::atomic<float>* outputGain = nullptr;
        std::array<std::array<std::atomic<float>*, 3>, kNumParts> rawKeyRange {};  // low, high, channel
        std::array<std::array<int, 3>, kNumParts> appliedKeyRange {};
        std::atomic<float>* voiceMode = nullptr;
        std::atomic<float>* unison = nullptr;
        std::atomic<float>* tempo = nullptr;
        std::atomic<float>* grooveTemplate = nullptr;
        std::atomic<float>* grooveAmount = nullptr;
        std::atomic<float>* clockRelease = nullptr;
        MidiClockFollower midiClock;
        int64_t sampleClock = 0;  // samples since prepareToPlay, for MIDI clock timing
        int64_t expectedHostSample = 0;
        bool expectedHostSampleValid = false;
        int appliedVoiceMode = -1, appliedUnison = -1;
        juce::SmoothedValue<float> gainSmoothed;

        std::vector<float> left, right;
        std::array<std::atomic<uint8_t>, kNumVoices> voiceLevels {};
        std::array<std::atomic<uint8_t>, kNumVoices> voiceOwners {};
        std::array<std::atomic<uint8_t>, kNumVoices> voiceTriggerCounts {};
        std::array<std::atomic<uint8_t>, kNumParts * 4> currentSteps {};
        std::atomic<int> editedPartIndex { 0 };
        std::atomic<int> editorZoomFactor { 4 };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AmbikaAudioProcessor)
    };
}
