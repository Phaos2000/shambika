// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <cstdint>

#include "engine.h"

namespace ambika_plugin
{
    // The EXTRAS: every feature eureka adds to the Ambika hardware, each with
    // its own on/off switch, plus a master switch over all of them. With
    // every switch off (or the master off) the plug-in behaves as the
    // hardware. The order matches the engine's ExtraBit, so a mask built
    // here goes to Engine::SetAdditions unchanged.
    enum class AdditionId : int
    {
        Pan,
        PanMod,
        VoiceModes,
        Unison,
        Yam,
        VoiceRouting,
        MixOnly,  // stable legacy OWN OUTS slot; logical polarity is inverted
        OutputGain,
        FourPoleModes,
        TunedWhistle,
        LevelMatch,
        SmoothSyncLfos,
        Count
    };

    constexpr int kNumAdditions = (int) AdditionId::Count;
    static_assert (kNumAdditions == ambika::plugin::kNumExtras, "AdditionId and ExtraBit must match");
    static_assert ((int) AdditionId::TunedWhistle == ambika::plugin::kExtraTunedWhistle, "AdditionId and ExtraBit must match");
    static_assert ((int) AdditionId::FourPoleModes == ambika::plugin::kExtraFourPoleModes, "AdditionId and ExtraBit must match");

    struct AdditionInfo
    {
        AdditionId id;
        const char* name;         // "pan_mod": settings key and host ID suffix
        const char* label;        // "PAN MOD": the EXTRAS page row
        const char* description;  // one line: what it does, and what off means
        bool defaultOn;           // before the user saves a default of their own
        const char* lcdNote;      // the same in 40 characters or fewer, for the hardware display
    };

    const AdditionInfo& additionInfo (AdditionId id);
    inline AdditionId additionAt (int index) { return (AdditionId) index; }
    inline constexpr uint32_t additionBit (AdditionId id) { return 1u << (int) id; }
    // Reserve the old bit forever; never shift the surviving engine bits.
    inline constexpr bool additionOffered (AdditionId id) { return id != AdditionId::FourPoleModes; }
    constexpr int kNumOfferedAdditions = kNumAdditions - 1;
    constexpr uint32_t kAllAdditionsMask = ((1u << kNumAdditions) - 1) & ~additionBit (AdditionId::FourPoleModes);

    // Host parameter IDs: the master, each flag ("extras_<name>"), and the
    // voice layout option.
    inline constexpr const char* kExtrasMasterId = "extras";
    // Preserve the old VST3 parameter ID AND its raw automation polarity.
    // Raw 1 = allow OWN, raw 0 = force MIX. The editor and host text expose
    // the inverse logical switch, MIX ONLY. No parameter indices move.
    inline constexpr const char* kMixOnlyHostId = "extras_own_outputs";
    inline constexpr const char* kMixOnlySettingsKey = "extras_mix_only";
    inline constexpr const char* kMixOnlyRoutingVersionKey = "mix_only_routing_version";
    inline constexpr bool encodeAdditionFlag (AdditionId id, bool on)
    { return id == AdditionId::MixOnly ? ! on : on; }
    inline constexpr bool decodeAdditionFlag (AdditionId id, bool raw)
    { return encodeAdditionFlag (id, raw); }
    inline constexpr const char* kAllVoicesOnPart1Id = "multi_all_voices_on_part1";
    juce::String additionHostId (AdditionId id);
    // The flag a host ID belongs to, or Count.
    AdditionId additionOfHostId (const juce::String& id);
    // The master, the flags and the voice layout option: every EXTRAS host ID.
    juce::StringArray extrasHostIds();

    // The per-user default (eureka.settings): what new instances and INIT ALL
    // get. Written only by SAVE AS DEFAULT on the EXTRAS page.
    struct ExtrasDefaults
    {
        bool master = true;
        std::array<bool, kNumAdditions> flags {};
        bool allVoicesOnPart1 = false;

        ExtrasDefaults();
        static ExtrasDefaults legacy();  // versions before individual switches
        // The value for a host ID from extrasHostIds(); false if not one.
        bool valueOf (const juce::String& hostId, bool& value) const;
    };
    // Settings keys: "extras" (the master; older settings files have the
    // single "additions" switch, read in its place), "extras_<name>" per flag,
    // "allVoicesOnPart1".
    ExtrasDefaults readExtrasDefaults (const juce::PropertySet& settings);
    void writeExtrasDefaults (juce::PropertySet& settings, const ExtrasDefaults& defaults);
}
