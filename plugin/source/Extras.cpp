// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#include "Extras.h"

namespace ambika_plugin
{
    namespace
    {
        const std::array<AdditionInfo, kNumAdditions>& table()
        {
            static const std::array<AdditionInfo, kNumAdditions> infos { {
                { AdditionId::Pan, "pan", "PAN",
                  "Part pan setting. Off: every voice at centre", true,
                  "Part pan. Off: every voice at centre" },
                { AdditionId::PanMod, "pan_mod", "PAN MOD",
                  "Pan as a mod destination. Off: those slots do nothing", true,
                  "Pan mod target. Off: slots do nothing" },
                { AdditionId::VoiceModes, "voice_modes", "VOICING",
                  "Cyclic and poly across cards. Off: voicing per part", true,
                  "Cyclic, poly over cards. Off: per part" },
                { AdditionId::Unison, "unison", "UNISON",
                  "Cards per note in those modes. Off: one card per note", true,
                  "Cards per note. Off: one card per note" },
                { AdditionId::Yam, "yam", "YAM",
                  "YAM oscillator shapes. Off: they play as shape none", true,
                  "YAM shapes. Off: they play as none" },
                { AdditionId::VoiceRouting, "voice_routing", "ROUTING",
                  "ALL ON 1 layout for INIT ALL. Off: voices split 1/2", true,
                  "ALL ON 1 for INIT ALL. Off: split 1/2" },
                { AdditionId::OwnOutputs, "own_outputs", "OWN OUTS",
                  "A voice on its own output. Off: all in the main mix", true,
                  "Own voice output. Off: all in main mix" },
                { AdditionId::OutputGain, "output_gain", "OUT GAIN",
                  "Output gain knob. Off: 0 db", true,
                  "Output gain knob. Off: 0 db" },
                { AdditionId::FourPoleModes, "four_pole_modes", "4P MODES",
                  "4-Pole Mission modes on 4P cards. Off: 4-pole low-pass", true,
                  "4P Mission modes. Off: 4-pole low-pass" },
                { AdditionId::TunedWhistle, "tuned_whistle", "WHISTLE",
                  "4P / SMR4 whistle in tune. Off: it whistles as the circuit", false,
                  "Whistle in tune. Off: as the circuit" },
                { AdditionId::LevelMatch, "level_match", "LEVEL MATCH",
                  "Whistle at one level on every card. Off: as each circuit", true,
                  "Whistle level matched. Off: per card" },
            } };
            return infos;
        }
    }

    const AdditionInfo& additionInfo (AdditionId id)
    {
        return table()[(size_t) juce::jlimit (0, kNumAdditions - 1, (int) id)];
    }

    juce::String additionHostId (AdditionId id)
    {
        return juce::String ("extras_") + additionInfo (id).name;
    }

    AdditionId additionOfHostId (const juce::String& id)
    {
        for (int i = 0; i < kNumAdditions; ++i)
            if (id == additionHostId (additionAt (i)))
                return additionAt (i);
        return AdditionId::Count;
    }

    juce::StringArray extrasHostIds()
    {
        juce::StringArray ids { kExtrasMasterId };
        for (int i = 0; i < kNumAdditions; ++i)
            ids.add (additionHostId (additionAt (i)));
        ids.add (kAllVoicesOnPart1Id);
        return ids;
    }

    ExtrasDefaults::ExtrasDefaults()
    {
        for (int i = 0; i < kNumAdditions; ++i)
            flags[(size_t) i] = additionInfo (additionAt (i)).defaultOn;
    }

    bool ExtrasDefaults::valueOf (const juce::String& hostId, bool& value) const
    {
        if (hostId == kExtrasMasterId)
            value = master;
        else if (hostId == kAllVoicesOnPart1Id)
            value = allVoicesOnPart1;
        else if (const auto id = additionOfHostId (hostId); id != AdditionId::Count)
            value = flags[(size_t) id];
        else
            return false;
        return true;
    }

    ExtrasDefaults readExtrasDefaults (const juce::PropertySet& settings)
    {
        ExtrasDefaults d;
        d.master = settings.getBoolValue (kExtrasMasterId, settings.getBoolValue ("additions", true));
        for (int i = 0; i < kNumAdditions; ++i)
            d.flags[(size_t) i] = settings.getBoolValue (additionHostId (additionAt (i)), d.flags[(size_t) i]);
        d.allVoicesOnPart1 = settings.getBoolValue ("allVoicesOnPart1", false);
        return d;
    }

    void writeExtrasDefaults (juce::PropertySet& settings, const ExtrasDefaults& d)
    {
        settings.setValue (kExtrasMasterId, d.master);
        for (int i = 0; i < kNumAdditions; ++i)
            settings.setValue (additionHostId (additionAt (i)), d.flags[(size_t) i]);
        settings.setValue ("allVoicesOnPart1", d.allVoicesOnPart1);
        settings.removeValue ("additions");
    }
}
