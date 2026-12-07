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
                { AdditionId::OwnOutputs, "own_outputs", "OWN OUTS",
                  "Allows individual voice audio outputs. Off: every voice goes to the main mix", false,
                  "Separate audio outputs for voices" },
                { AdditionId::OutputGain, "output_gain", "OUT GAIN",
                  "Master volume. Off: 0 dB", false,
                  "Master volume. Off: 0 dB" },
                { AdditionId::FourPoleModes, "four_pole_modes", "4P MODES",
                  "4-Pole Mission POLE MIX and FLAVOUR on 4P cards. Off: 4-pole low-pass", false,
                  "4P Mission modes. Off: 4-pole low-pass" },
                { AdditionId::TunedWhistle, "tuned_whistle", "RESO TUNE",
                  "Tunes SMR4 and 4P self-oscillation to the cutoff frequency. Off: original circuit tuning", false,
                  "Tune SMR4/4P resonance to cutoff pitch" },
                { AdditionId::LevelMatch, "level_match", "LEVEL MATCH",
                  "Evens out the filter cards: tames the SVF low-pass resonance peak, levels the SMR4 and raises 4P self-oscillation. Off: original modeled levels", false,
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
            d.flags[(size_t) i] = (ambika::plugin::kLegacyExtras & additionBit (additionAt (i))) != 0;
        return d;
    }

    bool ExtrasDefaults::valueOf (const juce::String& hostId, bool& value) const
    {
        if (hostId == kExtrasMasterId)
            value = master;
        else if (hostId == kAllVoicesOnPart1Id)
            value = allVoicesOnPart1;
        else if (const auto id = additionOfHostId (hostId); id != AdditionId::Count && additionOffered (id))
            value = flags[(size_t) id];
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
            if (additionOffered (additionAt (i))) d.flags[(size_t) i] = settings.getBoolValue (additionHostId (additionAt (i)), d.flags[(size_t) i]);
        d.allVoicesOnPart1 = settings.getBoolValue ("allVoicesOnPart1", false);
        return d;
    }

    void writeExtrasDefaults (juce::PropertySet& settings, const ExtrasDefaults& d)
    {
        settings.setValue (kExtrasMasterId, d.master);
        for (int i = 0; i < kNumAdditions; ++i)
            if (additionOffered (additionAt (i))) settings.setValue (additionHostId (additionAt (i)), d.flags[(size_t) i]);
        settings.removeValue (additionHostId (AdditionId::FourPoleModes));
        settings.setValue ("allVoicesOnPart1", d.allVoicesOnPart1);
        settings.removeValue ("additions");
    }
}
