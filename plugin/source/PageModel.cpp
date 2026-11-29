// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#include "PageModel.h"

#include "PluginParameters.h"

namespace ambika_plugin::page_model
{
    const std::vector<PageKey>& pageKeys()
    {
        static const std::vector<PageKey> keys {
            { "SYNTH", kSynth }, { "MOD", kMod }, { "SEQ", kSeq }, { "MULTI", kMulti }, { "PRESET", kPresets },
        };
        return keys;
    }

    const char* pageName (int page)
    {
        static const char* const names[] = { "SYNTH", "MOD", "MULTI", "PRESET", "SEQ", "EXTRAS" };
        return page >= 0 && page < kNumPages ? names[page] : "";
    }

    const std::vector<ExtrasRow>& extrasRows()
    {
        static const std::vector<ExtrasRow> rows = []
        {
            std::vector<ExtrasRow> r;
            r.push_back ({ AdditionId::Count, kExtrasMasterId, "EXTRAS",
                           "Master switch over every EXTRA. Off: the plug-in behaves as the hardware",
                           "Every EXTRA. Off: as the hardware" });
            for (int i = 0; i < kNumAdditions; ++i)
            {
                const auto& info = additionInfo (additionAt (i));
                r.push_back ({ info.id, additionHostId (info.id), info.label, info.description, info.lcdNote });
            }
            return r;
        }();
        return rows;
    }

    const ExtrasRow* extrasRowOf (const juce::String& hostId)
    {
        for (const auto& row : extrasRows())
            if (row.hostId == hostId)
                return &row;
        return nullptr;
    }

    bool partOnSmr4 (int part, const std::function<int (const juce::String&)>& raw)
    {
        bool any = false;
        for (int v = 0; v < kNumVoices; ++v)
            if (raw (voicePartId (v)) == part + 1)
            {
                if (cardOf (raw (voiceCardId (v))) != kSmr4Card)
                    return false;
                any = true;
            }
        return any;
    }

    const std::vector<ListGroup>& modSourceGroups()
    {
        // kModulationSources (engine/parameters.cc). The source range ends at
        // "= 256" (index 24), as on the hardware: the lower constants are not offered.
        static const std::vector<ListGroup> groups {
            { "ENVELOPES", 0, 3 }, { "LFOS", 3, 4 }, { "MODIFIERS", 7, 4 }, { "SEQUENCER", 11, 3 },
            { "PERFORMANCE", 14, 6 }, { "VOICE", 20, 4 }, { "CONSTANT", 24, 1 },
        };
        return groups;
    }

    std::vector<ListGroup> modDestinationGroups (bool pan)
    {
        // kModulationDestinations (engine/parameters.cc), 19 values, then pan.
        std::vector<ListGroup> groups {
            { "OSCILLATORS", 0, 6 }, { "MIXER", 6, 6 }, { "FILTER", 12, 2 }, { "ENVELOPES", 14, 3 },
            { "LFO & VCA", 17, 2 },
        };
        if (pan)
            groups.push_back ({ "EXTRA", kPanDestination, 1 });
        return groups;
    }

    std::vector<ListGroup> listGroupsFor (const juce::String& engineId, int values)
    {
        std::vector<ListGroup> groups;
        if (engineId.startsWith ("osc") && engineId.endsWith ("_shape"))
            groups = { { "CLASSIC", 0, 5 }, { "DIGITAL", 5, 14 }, { "NOISE", 19, 1 }, { "WAVETABLE", 20, 18 }, { "YAM", 38, 7 } };
        else if (engineId.contains ("lfo") && engineId.endsWith ("_shape"))
            groups = { { "BASIC", 0, 4 }, { "WAVETABLE", 4, 16 } };
        // Only the values there are (the YAM shapes are left out when their extra is off).
        std::vector<ListGroup> kept;
        for (auto g : groups)
        {
            g.count = std::min (g.count, values - g.first);
            if (g.count > 0)
                kept.push_back (g);
        }
        return kept;
    }

    juce::String extrasSummary (bool master, uint32_t switches)
    {
        switches &= kAllAdditionsMask;
        if (! master || switches == 0)
            return kHardwareButton;
        if (switches == kAllAdditionsMask)
            return kAllOnButton;
        int on = 0;
        for (int i = 0; i < kNumAdditions; ++i)
            on += (int) ((switches >> i) & 1u);
        return juce::String (on) + " OF " + juce::String (kNumAdditions);
    }

    juce::StringArray pageParameterIds (int page)
    {
        juce::StringArray ids;
        if (page == kMulti)
        {
            for (int v = 0; v < kNumVoices; ++v)
                ids.addArray ({ voicePartId (v), voiceOutputId (v), voiceCardId (v), voicePoleMixId (v), voiceFlavourId (v) });
            ids.addArray ({ kVoiceModeId, kUnisonId });
        }
        else if (page == kExtras)
            for (const auto& row : extrasRows())
                ids.add (row.hostId);
        return ids;
    }
}
