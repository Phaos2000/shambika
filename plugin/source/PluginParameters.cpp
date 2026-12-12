// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#include "PluginParameters.h"
#include "Extras.h"

namespace ambika_plugin
{
    namespace
    {
        // Engine parameters whose range grew past what master builds had
        // (bug 7): the host sees them under a new ID, so automation recorded
        // with the old range (stored by hosts as a 0..1 position) is ignored
        // instead of landing on other values.
        const char* const kRenamedHostIds[][2] = {
            { "osc1_shape", "osc1_waveform" },     // + YAM shapes
            { "osc2_shape", "osc2_waveform" },
            { "seq1_length", "seq1_steps" },       // 1..16 -> 1..32
            { "seq2_length", "seq2_steps" },
            { "pattern_length", "pattern_steps" },
        };
    }

    juce::String partParameterId (int part, const juce::String& engineId)
    {
        juce::String hostId = engineId;
        for (const auto& r : kRenamedHostIds)
            if (engineId == r[0])
                hostId = r[1];
        return part == 0 ? hostId : "p" + juce::String (part + 1) + "_" + hostId;
    }

    juce::String engineParameterId (const juce::String& hostId)
    {
        juce::String id = hostId;
        if (id.length() > 3 && id[0] == 'p' && juce::CharacterFunctions::isDigit (id[1]) && id[2] == '_')
            id = id.substring (3);
        for (const auto& r : kRenamedHostIds)
            if (id == r[1])
                return r[0];
        return id;
    }

    std::vector<std::pair<juce::String, juce::String>> renamedHostIds()
    {
        std::vector<std::pair<juce::String, juce::String>> ids;
        for (int part = 0; part < kNumParts; ++part)
            for (const auto& r : kRenamedHostIds)
            {
                const juce::String prefix = part == 0 ? juce::String() : "p" + juce::String (part + 1) + "_";
                ids.emplace_back (prefix + r[0], prefix + r[1]);
            }
        return ids;
    }

    juce::String partParameterId (int part, const ambika::plugin::ParameterInfo& info)
    {
        return partParameterId (part, juce::String (info.id));
    }

    juce::String partChannelId (int part) { return "multi_part" + juce::String (part + 1) + "_channel"; }
    juce::String partKeyLowId (int part) { return "multi_part" + juce::String (part + 1) + "_key_low"; }
    juce::String partKeyHighId (int part) { return "multi_part" + juce::String (part + 1) + "_key_high"; }
    juce::String voicePartId (int voice) { return "multi_voice" + juce::String (voice + 1) + "_part"; }
    juce::String voiceOutputId (int voice) { return "multi_voice" + juce::String (voice + 1) + "_output"; }
    juce::String voiceCardId (int voice) { return "multi_voice" + juce::String (voice + 1) + "_card"; }
    juce::String voicePoleMixId (int voice) { return "multi_voice" + juce::String (voice + 1) + "_4p_mode"; }
    juce::String voiceFlavourId (int voice) { return "multi_voice" + juce::String (voice + 1) + "_4p_flavour"; }

    juce::StringArray voiceCardNames() { return { "SVF", "4P", "SMR4", "SMR4 2-pole" }; }
    // As the hardware prints a note (controller/parameter.cc PrintNote):
    // middle C is C4, and the lowest octave shows '-' for its number (C-).
    juce::String noteName (int note)
    {
        const auto name = juce::MidiMessage::getMidiNoteName (note, true, true, 4);
        return name.endsWith ("-1") ? name.dropLastCharacters (1) : name;
    }

    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;

        for (int part = 0; part < kNumParts; ++part)
        {
            const auto partName = "Part " + juce::String (part + 1);
            const auto prefix = "P" + juce::String (part + 1) + " ";
            auto partGroup = std::make_unique<juce::AudioProcessorParameterGroup> (
                "part" + juce::String (part + 1), partName, "|");

            // Sub-groups as in the engine table (Oscillator 1, Mixer, ...).
            std::vector<std::unique_ptr<juce::AudioProcessorParameterGroup>> groups;
            auto groupFor = [&] (const juce::String& name) -> juce::AudioProcessorParameterGroup&
            {
                for (auto& group : groups)
                    if (group->getName() == name)
                        return *group;
                const auto id = "part" + juce::String (part + 1) + "_"
                                + name.toLowerCase().replaceCharacters (" /", "__");
                groups.push_back (std::make_unique<juce::AudioProcessorParameterGroup> (id, name, "|"));
                return *groups.back();
            };

            for (int i = 0; i < ambika::plugin::NumParameters(); ++i)
            {
                const auto& info = ambika::plugin::GetParameter (i);
                const juce::ParameterID id { partParameterId (part, info), 1 };
                const auto name = prefix + info.name;

                if (info.choices != nullptr)
                {
                    juce::StringArray choices;
                    for (int v = info.min_value; v <= info.max_value; ++v)
                        choices.add (info.choices[v - info.min_value]);
                    groupFor (info.group).addChild (std::make_unique<juce::AudioParameterChoice> (
                        id, name, choices, info.default_value - info.min_value));
                }
                else
                {
                    groupFor (info.group).addChild (std::make_unique<juce::AudioParameterInt> (
                        id, name, info.min_value, info.max_value, info.default_value));
                }
            }
            for (auto& group : groups)
                partGroup->addChild (std::move (group));
            layout.add (std::move (partGroup));
        }

        // Multi: the part each voice card plays (default: voices 1, 3, 5 on
        // part 1 and 2, 4, 6 on part 2, as the hardware) and how notes are given to the cards.
        auto multi = std::make_unique<juce::AudioProcessorParameterGroup> ("multi", "Multi", "|");
        juce::StringArray owners { "off" };
        for (int part = 1; part <= kNumParts; ++part)
            owners.add ("part " + juce::String (part));
        for (int voice = 0; voice < kNumVoices; ++voice)
            multi->addChild (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { voicePartId (voice), 1 }, "Voice " + juce::String (voice + 1) + " Part",
                owners, voice % 2 + 1));  // Hardware layout: 1, 3, 5 on part 1; 2, 4, 6 on part 2.
        for (int voice = 0; voice < kNumVoices; ++voice)
            multi->addChild (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { voiceOutputId (voice), 1 }, "Voice " + juce::String (voice + 1) + " Output",
                juce::StringArray { "main", "own output" }, 0));
        // The filter card of each voice. The card and the SMR4's 2-pole jumper
        // are hardware.
        for (int voice = 0; voice < kNumVoices; ++voice)
            multi->addChild (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { voiceCardId (voice), 1 }, "Voice " + juce::String (voice + 1) + " Filter Card",
                voiceCardNames(), 0));
        const auto noteAttributes = juce::AudioParameterIntAttributes()
                                        .withStringFromValueFunction ([] (int v, int) { return noteName (v); })
                                        .withValueFromStringFunction ([] (const juce::String& text)
                                        {
                                            for (int n = 0; n < 128; ++n)
                                                if (noteName (n).equalsIgnoreCase (text.trim())
                                                    || (n < 12 && (noteName (n) + "1").equalsIgnoreCase (text.trim())))  // the old "C-1"
                                                    return n;
                                            return text.getIntValue();
                                        });
        for (int part = 0; part < kNumParts; ++part)
        {
            const auto name = "Part " + juce::String (part + 1) + " ";
            multi->addChild (std::make_unique<juce::AudioParameterInt> (
                juce::ParameterID { partKeyLowId (part), 1 }, name + "Key Low", 0, 127, 0, noteAttributes));
            multi->addChild (std::make_unique<juce::AudioParameterInt> (
                juce::ParameterID { partKeyHighId (part), 1 }, name + "Key High", 0, 127, 127, noteAttributes));
            juce::StringArray channels { "omni" };  // the hardware's name for channel 0
            for (int c = 1; c <= 16; ++c)
                channels.add (juce::String (c));
            multi->addChild (std::make_unique<juce::AudioParameterChoice> (
                juce::ParameterID { partChannelId (part), 1 }, name + "MIDI Channel", channels, part + 1));
        }
        multi->addChild (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { kVoiceModeId, 1 }, "Voice Mode",
            juce::StringArray { "per part", "cyclic", "poly" }, 0));  // per part, as the hardware
        multi->addChild (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { kUnisonId, 1 }, "Global Unison", 1, kNumVoices, 1));
        multi->addChild (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { kTempoId, 1 }, "BPM", 40, 240, 120));
        multi->addChild (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { kGrooveTemplateId, 1 }, "Groove",
            juce::StringArray { "swing", "shuffle", "push", "lag", "human", "monkey" }, 0));
        multi->addChild (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { kGrooveAmountId, 1 }, "Groove Amount", 0, 127, 0));
        multi->addChild (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { kClockReleaseId, 1 }, "Clock Latch", 0, 8, 4));
        layout.add (std::move (multi));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { kOutputGainId, 1 }, "Output",
            juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));

        // EXTRAS: the master switch, one switch per addition, and the voice
        // layout option for INIT ALL. The processor sets them from the
        // per-user default after construction.
        auto extras = std::make_unique<juce::AudioProcessorParameterGroup> ("extras", "Extras", "|");
        extras->addChild (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { kExtrasMasterId, 1 }, "Extras", true));
        for (int i = 0; i < kNumAdditions; ++i)
        {
            if (! additionOffered (additionAt (i))) continue;
            const auto& info = additionInfo (additionAt (i));
            const auto attributes = info.id == AdditionId::MixOnly
                ? juce::AudioParameterBoolAttributes()
                    .withStringFromValueFunction ([] (bool raw, int) { return raw ? juce::String ("Off") : juce::String ("On"); })
                    .withValueFromStringFunction ([] (const juce::String& value) {
                        const auto text = value.trim().toLowerCase();
                        return ! (text == "on" || text == "true" || text == "yes" || text == "1");
                    })
                : juce::AudioParameterBoolAttributes();
            extras->addChild (std::make_unique<juce::AudioParameterBool> (
                juce::ParameterID { additionHostId (info.id), 1 },
                "Extra " + juce::String (info.label).toLowerCase(),
                encodeAdditionFlag (info.id, info.defaultOn), attributes));
        }
        extras->addChild (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { kAllVoicesOnPart1Id, 1 }, "All Voices On Part 1", false));
        layout.add (std::move (extras));

        return layout;
    }

    int toEngineValue (const ambika::plugin::ParameterInfo& info, float rawValue)
    {
        // Choice parameters hold the index, int parameters the value itself.
        const int value = juce::roundToInt (rawValue)
                          + (info.choices != nullptr ? info.min_value : 0);
        return juce::jlimit<int> (info.min_value, info.max_value, value);
    }

    namespace
    {
        const ambika::plugin::ParameterInfo* stockParameterInfo (int offset, stock_ambika::Firmware firmware)
        {
            using namespace ambika::plugin;
            const auto* stock = stock_ambika::findParameter (offset, firmware);
            if (stock == nullptr)
                return nullptr;
            constexpr std::array partFields {
                PART_VOLUME, PART_OCTAVE, PART_TUNING, PART_SPREAD, PART_RAGA, PART_LEGATO, PART_PORTAMENTO,
                PART_ARP_MODE, PART_ARP_DIRECTION, PART_ARP_OCTAVE, PART_ARP_PATTERN, PART_ARP_DIVIDER,
                PART_SEQUENCE_LENGTH, static_cast<PartField> (PART_SEQUENCE_LENGTH + 1),
                static_cast<PartField> (PART_SEQUENCE_LENGTH + 2), PART_POLYPHONY_MODE
            };
            const bool part = stock->object() == stock_ambika::Object::part;
            int address = part ? partFields.at (stock->payloadOffset()) : offset;
            if (firmware == stock_ambika::Firmware::yam && (offset == 104 || offset == 105))
                address = offset == 104 ? kPatchYamVelocity : kPatchYamTracking;
            for (int i = 0; i < NumParameters(); ++i)
            {
                const auto& info = GetParameter (i);
                if (info.target == (part ? TARGET_PART : TARGET_PATCH) && info.address == address)
                    return &info;
            }
            return nullptr;
        }

        int toPanelControl (stock_ambika::Firmware firmware, int offset, int validValue)
        {
            if (firmware == stock_ambika::Firmware::yam && (offset == 0 || offset == 4))
                return ambika_format::kYamWaveformToEngine[static_cast<size_t> (validValue)];
            return validValue;
        }
    }

    std::optional<int> readStockParameter (juce::AudioProcessorValueTreeState& state, int part, int offset,
                                           stock_ambika::Firmware firmware)
    {
        const auto* info = stockParameterInfo (offset, firmware);
        if (info == nullptr || part < 0 || part >= kNumParts)
            return {};
        if (const auto* value = state.getRawParameterValue (partParameterId (part, *info)))
        {
            int decoded = toEngineValue (*info, value->load());
            if (firmware == stock_ambika::Firmware::yam && (offset == 0 || offset == 4))
            {
                const auto& map = ambika_format::kYamWaveformToEngine;
                const auto it = std::find (map.begin(), map.end(), decoded);
                if (it == map.end())
                    return {};
                decoded = static_cast<int> (it - map.begin());
            }
            if (stock_ambika::findParameter (offset, firmware)->accepts (decoded))
                return decoded;
        }
        return {};
    }

    bool applyStockParameter (juce::AudioProcessorValueTreeState& state, int part, int offset, int value,
                              stock_ambika::Firmware firmware)
    {
        const auto* info = stockParameterInfo (offset, firmware);
        if (info == nullptr || part < 0 || part >= kNumParts || ! stock_ambika::findParameter (offset, firmware)->accepts (value))
            return false;
        value = toPanelControl (firmware, offset, value);
        if (value < info->min_value || value > info->max_value)
            return false;
        auto* param = state.getParameter (partParameterId (part, *info));
        if (param == nullptr)
            return false;
        const auto normalized = param->convertTo0to1 (static_cast<float> (info->choices != nullptr ? value - info->min_value : value));
        if (! juce::exactlyEqual (param->getValue(), normalized))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (normalized);
            param->endChangeGesture();
        }
        return true;
    }

    std::optional<stock_ambika::Patch> captureStockControls (
        juce::AudioProcessorValueTreeState& state, int part, stock_ambika::Object object, const stock_ambika::Patch& hardware,
        stock_ambika::Firmware firmware)
    {
        if (object != stock_ambika::Object::patch && object != stock_ambika::Object::part)
            return {};
        auto updated = hardware;
        for (const auto& field : stock_ambika::parametersFor (firmware))
        {
            if (field.object() != object || stockParameterInfo (field.offset, firmware) == nullptr)
                continue;
            const auto value = readStockParameter (state, part, field.offset, firmware);
            if (! value)
                return {};
            updated[field.payloadOffset()] = static_cast<uint8_t> (*value);
        }
        return updated;
    }

    bool applyStockControls (juce::AudioProcessorValueTreeState& state, int part, stock_ambika::Object object,
                             const stock_ambika::Patch& hardware,
        stock_ambika::Firmware firmware)
    {
        if (part < 0 || part >= kNumParts
            || (object != stock_ambika::Object::patch && object != stock_ambika::Object::part))
            return false;
        // Validate every control before changing any host parameter.
        for (const auto& field : stock_ambika::parametersFor (firmware))
        {
            if (field.object() != object)
                continue;
            const auto* info = stockParameterInfo (field.offset, firmware);
            if (info == nullptr)
                continue;
            const int value = field.decode (hardware[field.payloadOffset()]);
            if (! field.accepts (value))
                return false;
            const int mapped = toPanelControl (firmware, field.offset, value);
            if (mapped < info->min_value || mapped > info->max_value
                || state.getParameter (partParameterId (part, *info)) == nullptr)
                return false;
        }
        for (const auto& field : stock_ambika::parametersFor (firmware))
            if (field.object() == object && stockParameterInfo (field.offset, firmware) != nullptr)
                applyStockParameter (state, part, field.offset, field.decode (hardware[field.payloadOffset()]), firmware);
        return true;
    }
}
