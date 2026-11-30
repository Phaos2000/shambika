// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

#include "Extras.h"
#include "MidiClock.h"
#include "PluginParameters.h"
#include "PresetManager.h"
#include "engine.h"

namespace ambika_plugin
{
    class AmbikaAudioProcessor final : public juce::AudioProcessor
    {
    public:
        AmbikaAudioProcessor();
        ~AmbikaAudioProcessor() override = default;

        void prepareToPlay (double sampleRate, int samplesPerBlock) override;
        void releaseResources() override {}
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

        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override { return {}; }
        void changeProgramName (int, const juce::String&) override {}

        void getStateInformation (juce::MemoryBlock& destData) override;
        void setStateInformation (const void* data, int sizeInBytes) override;

        juce::AudioProcessorValueTreeState& parameters() { return state; }
        PresetManager& presets() { return presetManager; }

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
        void setTheme (const juce::String& id);
        bool showKnobValues() const { return showKnobValuesSetting; }
        void setShowKnobValues (bool show);
        int hardwareZoomQuarters() const { return hardwareZoomSetting; }
        void setHardwareZoomQuarters (int quarters);
        // The preset lists' order (preset_sort::Order as a number, 0-3), shared
        // by both themes: a per-user setting ("presetSort"). Message thread only.
        int presetSortOrder() const { return presetSortSetting; }
        void setPresetSortOrder (int order);
        // Voice layout INIT ALL gives (host parameter multi_all_voices_on_part1,
        // saved with the song): off = the hardware's (voices 1, 3, 5 on part 1
        // / channel 1, voices 2, 4, 6 on part 2 / channel 2), on = all six
        // voices on part 1, all channels; on needs EXTRAS and VOICE ROUTING.
        // From the editor, choosing the other layout also applies it now;
        // automation and state loads only change what INIT ALL gives.
        bool allVoicesOnPart1() const { return rawAllVoicesOnPart1->load (std::memory_order_relaxed) >= 0.5f; }
        void setAllVoicesOnPart1 (bool on);
        // Internal rate of the filter cards as a multiple of the hardware's
        // 39.2 kHz: 2 (default) or 4 (quality: the cutoff and the whistle stay
        // true up to the top of the range, at about twice the filter cost).
        // Saved with the project; a change from the editor is also the per-user
        // default ("oversampling") for new instances. Applied at once; the
        // audio pauses for a moment while it changes.
        int oversampling() const { return oversamplingSetting.load(); }
        void setOversampling (int factor);
        // EXTRAS: the features eureka adds to the hardware (see Extras.h),
        // each a host parameter saved with the song, under a master switch.
        // An EXTRA is on when the master and its own switch are on; with all
        // off the plug-in behaves as the hardware. Settings an EXTRA uses are
        // kept while it is off. New instances and INIT ALL take the per-user
        // default, which only saveExtrasAsDefault() writes.
        bool extrasMasterOn() const { return rawExtrasMaster->load (std::memory_order_relaxed) >= 0.5f; }
        bool extraSwitch (AdditionId id) const { return rawExtras[(size_t) id]->load (std::memory_order_relaxed) >= 0.5f; }
        bool extraOn (AdditionId id) const { return extrasMasterOn() && extraSwitch (id); }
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
        void handleMidi (const juce::MidiMessage& message);
        void loadPresetFolderSetting (const juce::PropertiesFile& settings);

        juce::AudioProcessorValueTreeState state;
        PresetManager presetManager { state };
        // Engine holds ~20 KB of voice state; keep it off the object.
        std::unique_ptr<ambika::plugin::Engine> engine;

        // Engine parameters per part, in engine table order.
        std::array<std::vector<std::atomic<float>*>, kNumParts> rawParameters;
        std::array<std::vector<int>, kNumParts> appliedValues;
        std::array<std::atomic<float>*, kNumVoices> rawVoiceParts {};
        std::array<std::atomic<float>*, kNumVoices> rawVoiceOutputs {};
        std::vector<float> voiceScratch;  // Direct outputs the host gave no room for.
        std::atomic<int> voiceBusMask { 0 }, voiceDirectMask { 0 };
        std::atomic<float>* rawExtrasMaster = nullptr;
        std::array<std::atomic<float>*, kNumAdditions> rawExtras {};
        std::atomic<float>* rawAllVoicesOnPart1 = nullptr;
        int64_t appliedExtrasMask = -1;
        void setBoolParameter (const juce::String& id, bool on);
        void applyOversampling (int factor);  // this instance only
        std::atomic<int> oversamplingSetting { 2 };
        juce::uint32 displayColourSetting = 0, ledColourSetting = 0;
        juce::String themeSetting { "pixel" };
        bool showKnobValuesSetting = false;
        int hardwareZoomSetting = 4;
        int presetSortSetting = 0;
        std::array<int, kNumVoices> appliedVoiceParts {};
        // Filter card per voice: card, 4P mode, 4P flavour.
        std::array<std::array<std::atomic<float>*, 3>, kNumVoices> rawVoiceCards {};
        std::array<std::array<int, 3>, kNumVoices> appliedVoiceCards {};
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
