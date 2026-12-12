// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "engine.h"
#include "parameters.h"
#include "AmbikaHardwareMidi.h"
#include <optional>

namespace ambika_plugin
{
    constexpr int kNumParts = ambika::plugin::kNumParts;
    constexpr int kNumVoices = ambika::plugin::kNumVoices;

    // The plug-in's own output gain.
    inline constexpr const char* kOutputGainId = "output_gain";

    // Host parameter ID of an engine parameter for a part (0-based).
    // Part 1 keeps the plain IDs used before multi-part mode existed, so
    // projects saved with earlier builds load unchanged; parts 2-6 use p2_...
    // A few engine parameters get another host ID; see renamedHostIds().
    juce::String partParameterId (int part, const ambika::plugin::ParameterInfo& info);
    juce::String partParameterId (int part, const juce::String& engineId);
    // Old host IDs and the IDs that replaced them (all parts), for loading
    // projects saved before the waveform and length ranges grew (bug 7).
    std::vector<std::pair<juce::String, juce::String>> renamedHostIds();
    // The engine parameter ID of a host parameter ID (the reverse of
    // partParameterId, without the part).
    juce::String engineParameterId (const juce::String& hostId);

    // Multi parameters: the part each voice card plays, and how notes are
    // given to the cards.
    juce::String voicePartId (int voice);
    // Where each voice card is heard: 0 = the main output, 1 = its own
    // output bus ("Voice 1".."Voice 6"), if the host has that bus enabled.
    juce::String voiceOutputId (int voice);
    // The filter card each voice is built with (hardware: one card type per
    // voice): SVF, 4P, SMR4, or SMR4 with its 2-pole jumper set.
    juce::String voiceCardId (int voice);
    inline constexpr int kNumVoiceCards = 4;
    // Old state IDs, retained only for migration and regression fixtures.
    juce::String voicePoleMixId (int voice);
    juce::String voiceFlavourId (int voice);
    // Display names, in parameter order.
    juce::StringArray voiceCardNames();
    // Keyboard split per part (same IDs as earlier builds, so their key
    // ranges load again).
    juce::String partKeyLowId (int part);
    // MIDI channel each part listens on: 0 = all, 1..16. Like the hardware,
    // part N defaults to channel N.
    juce::String partChannelId (int part);
    juce::String partKeyHighId (int part);
    inline constexpr const char* kVoiceModeId = "multi_voice_mode";
    inline constexpr const char* kUnisonId = "multi_unison";
    // Internal clock (BPM), as on the hardware's multi page. Host tempo, or
    // incoming MIDI clock in the standalone app, wins when present.
    inline constexpr const char* kTempoId = "multi_bpm";
    // Multi bytes 25-27: the internal clock's groove template and amount, and
    // the clock release (beats without a key before the internal clock stops).
    inline constexpr const char* kGrooveTemplateId = "multi_groove_template";
    inline constexpr const char* kGrooveAmountId = "multi_groove_amount";
    inline constexpr const char* kClockReleaseId = "multi_clock_release";

    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Converts a host parameter's raw value to the engine's integer value.
    int toEngineValue (const ambika::plugin::ParameterInfo& info, float rawValue);

    std::optional<int> readStockParameter (juce::AudioProcessorValueTreeState&, int part, int offset,
                                           stock_ambika::Firmware = stock_ambika::Firmware::stock);
    bool applyStockParameter (juce::AudioProcessorValueTreeState&, int part, int offset, int value,
                              stock_ambika::Firmware = stock_ambika::Firmware::stock);

    std::optional<stock_ambika::Patch> captureStockControls (
        juce::AudioProcessorValueTreeState&, int part, stock_ambika::Object, const stock_ambika::Patch& hardware,
        stock_ambika::Firmware = stock_ambika::Firmware::stock);
    bool applyStockControls (juce::AudioProcessorValueTreeState&, int part, stock_ambika::Object, const stock_ambika::Patch&,
                             stock_ambika::Firmware = stock_ambika::Firmware::stock);

    juce::String noteName (int note);
}
