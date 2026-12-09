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
                  "Stereo position of each part. Off: every part is centred (a PAN MOD slot still moves a voice)", false,
                  "Part stereo position. Off: centred" },
                { AdditionId::PanMod, "pan_mod", "PAN MOD",
                  "Lets modulation sources move sound left and right. Off: pan modulation is ignored", false,
                  "Modulate stereo position" },
                { AdditionId::VoiceModes, "voice_modes", "VOICING",
                  "Enables cyclic and poly allocation across the voices of several parts. Off: each part plays its own voices with its own VOICING", false,
                  "Share voices across parts" },
                { AdditionId::Unison, "unison", "GLOBAL UNISON",
                  "Stacks several voices on each note in the MULTI page's cyclic and poly allocation. Off: one voice per note", false,
                  "Stack voices per note in cyclic/poly" },
                { AdditionId::Yam, "yam", "YAM",
                  "Enables YAM waveforms and filter velocity/key modulation. Off: stock fallback; YAM settings kept", false,
                  "YAM waves and filter modulation" },
                { AdditionId::VoiceRouting, "voice_routing", "VOICE LAYOUT",
                  "Enables the ALL ON 1 voice layout option (all voices on part 1, every part omni). Off: INIT ALL splits the six voices between parts 1 and 2", false,
                  "Allow all six voices on Part 1" },
                { AdditionId::MixOnly, "own_outputs", "MIX ONLY",
                  "Forces all voices into the main stereo mix; stored OWN assignments are kept. Off: MIX/OWN routing works when the host bus is available. Independent of BYPASS ALL", false,
                  "Force main mix; OWN assignments kept" },
                { AdditionId::OutputGain, "output_gain", "OUT GAIN",
                  "Master volume. Off: 0 dB", false,
                  "Master volume. Off: 0 dB" },
                // Reserved state ID/bit only. It has no user-visible control.
                { AdditionId::FourPoleModes, "four_pole_modes", "", "", false, "" },
                { AdditionId::TunedWhistle, "tuned_whistle", "RESO TUNE",
                  "Tunes SMR4 and 4P self-oscillation to the cutoff frequency. Off: modeled circuit tuning", false,
                  "Tune SMR4/4P resonance to cutoff pitch" },
                { AdditionId::LevelMatch, "level_match", "LEVEL MATCH",
                  "Adjusts SVF low-pass and SMR4 output levels and boosts 4P output at high resonance. Off: original modeled levels", false,
                  "Even out SVF, SMR4 and 4P levels" },
                { AdditionId::SmoothSyncLfos, "smooth_sync_lfos", "SMOOTH LFOS",
                  "Clock-synced LFOs after the first one in a patch sweep smoothly. Off: as on the hardware, they jump once per MIDI clock tick (24 per beat)", false,
                  "Synced LFOs sweep. Off: hardware steps" },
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
            if (additionOffered (additionAt (i))) ids.add (additionHostId (additionAt (i)));
        ids.add (kAllVoicesOnPart1Id);
        return ids;
    }

    ExtrasDefaults::ExtrasDefaults()
    {
        for (int i = 0; i < kNumAdditions; ++i)
            flags[(size_t) i] = additionInfo (additionAt (i)).defaultOn;
    }

    ExtrasDefaults ExtrasDefaults::legacy()
    {
        ExtrasDefaults d;
        d.master = true;
        for (int i = 0; i < kNumAdditions; ++i)
            d.flags[(size_t) i] = additionAt (i) != AdditionId::MixOnly
                && (ambika::plugin::kLegacyExtras & additionBit (additionAt (i))) != 0;
        return d;
    }

    bool ExtrasDefaults::valueOf (const juce::String& hostId, bool& value) const
    {
        if (hostId == kExtrasMasterId)
            value = master;
        else if (hostId == kAllVoicesOnPart1Id)
            value = allVoicesOnPart1;
        else if (const auto id = additionOfHostId (hostId); id != AdditionId::Count && additionOffered (id))
            value = encodeAdditionFlag (id, flags[(size_t) id]);
        else
            return false;
        return true;
    }

    ExtrasDefaults readExtrasDefaults (const juce::PropertySet& settings)
    {
        // Honour explicitly saved defaults, including the old single switch.
        ExtrasDefaults d = settings.containsKey ("additions") && ! settings.containsKey (kExtrasMasterId)
                               ? ExtrasDefaults::legacy() : ExtrasDefaults();
        d.master = settings.getBoolValue (kExtrasMasterId, settings.getBoolValue ("additions", d.master));
        for (int i = 0; i < kNumAdditions; ++i)
        {
            const auto id = additionAt (i);
            if (! additionOffered (id) || id == AdditionId::MixOnly) continue;
            d.flags[(size_t) i] = settings.getBoolValue (additionHostId (id), d.flags[(size_t) i]);
        }
        auto& mixOnly = d.flags[(size_t) AdditionId::MixOnly];
        if (settings.containsKey (kMixOnlySettingsKey))
            mixOnly = settings.getBoolValue (kMixOnlySettingsKey, false);
        else if (settings.containsKey (kMixOnlyHostId) || settings.containsKey ("additions") || settings.containsKey (kExtrasMasterId))
        {
            // Old settings gated individual outputs through the master.
            // Preserve their effective routing, including a bypassed master.
            const bool oldOwn = settings.getBoolValue (kMixOnlyHostId,
                settings.containsKey ("additions") && ! settings.containsKey (kExtrasMasterId));
            mixOnly = ! (d.master && oldOwn);
        }
        d.allVoicesOnPart1 = settings.getBoolValue ("allVoicesOnPart1", false);
        return d;
    }

    void writeExtrasDefaults (juce::PropertySet& settings, const ExtrasDefaults& d)
    {
        settings.setValue (kExtrasMasterId, d.master);
        for (int i = 0; i < kNumAdditions; ++i)
            if (additionOffered (additionAt (i)))
                settings.setValue (additionHostId (additionAt (i)), encodeAdditionFlag (additionAt (i), d.flags[(size_t) i]));
        settings.setValue (kMixOnlySettingsKey, d.flags[(size_t) AdditionId::MixOnly]);
        settings.removeValue (additionHostId (AdditionId::FourPoleModes));
        settings.setValue ("allVoicesOnPart1", d.allVoicesOnPart1);
        settings.removeValue ("additions");
    }
}
