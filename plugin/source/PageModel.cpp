// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#include "PageModel.h"

#include "PluginParameters.h"
#include "yam_oscillator.h"

namespace ambika_plugin::page_model
{
    bool isOscillatorShape (const juce::String& id)
    {
        return id == "osc1_shape" || id == "osc2_shape";
    }

    int effectiveOscillatorValue (const juce::String& id, int raw, bool yamOn)
    {
        return isOscillatorShape (id) ? ambika::plugin::EffectiveOscillatorShape ((uint8_t) raw, yamOn) : raw;
    }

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

    juce::String partCardId (int setting, int voice)
    {
        return setting == kPartCard ? voiceCardId (voice) : setting == kPartPoleMix ? voicePoleMixId (voice) : voiceFlavourId (voice);
    }

    PartCards partCards (int part, const std::function<int (const juce::String&)>& raw)
    {
        PartCards cards;
        for (int v = 0; v < kNumVoices; ++v)
        {
            if (raw (voicePartId (v)) != part + 1)
                continue;
            for (int s = 0; s < kNumPartCardSettings; ++s)
            {
                const int value = raw (partCardId (s, v));
                if (cards.voices.empty())
                    cards.value[s] = value;
                else if (cards.value[s] != value)
                    cards.value[s] = -1;
            }
            cards.fourPole = cards.fourPole || cardOf (raw (voiceCardId (v))) == k4PCard;
            cards.voices.push_back (v);
        }
        return cards;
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

    juce::String fitValue (const juce::String& text, int room)
    {
        room = juce::jmax (1, room);
        auto s = text.trim().toLowerCase();
        if (s.length() <= room)
            return s.toUpperCase();
        if (s.containsOnly ("x. "))
            return s.substring (0, room).toUpperCase();  // an arp rhythm: its first beats
        static const std::pair<const char*, const char*> declared[] = {
            { "arpeggio", "ARP" }, { "pattern", "PATT" }, { "per part", "PART" }, { "cyclic", "CYCL" },
            { "2x unison", "2XUNI" }, { "main", "MIX" }, { "own output", "OWN" }, { "triangle", "TRI" },
            { "square", "SQR" }, { "ztriangle", "ZTRI" }, { "female", "FEMAL" }, { "metallic", "METAL" },
            { "wavquence", "WAVQ" }, { "tampura", "TAMPR" }, { "digital", "DIGIT" }, { "velocity", "VELO" },
            { "pythagorean", "PYTHG" }, { "aftertouch", "AFTRT" }, { "smr4 2-pole", "SMR2P" }, { "smr4 4-pole", "SMR4P" }, { "wobbly", "WOBLY" },
        };
        for (const auto& d : declared)
            if (s == d.first && juce::String (d.second).length() <= room)
                return d.second;
        if (s.startsWith ("part ") && s.substring (5).containsOnly ("0123456789") && room >= 5)
            return "PART" + s.substring (5);  // a voice's part: PART1
        if (s.contains ("~") && room >= 5)  // env~lfo, lfo~env
            return (s.substring (0, 1) + "~" + s.fromFirstOccurrenceOf ("~", false, false).substring (0, room - 2)).toUpperCase();
        juce::String prefix;
        if (s.startsWith ("yam_"))
        {
            prefix = "y";
            s = s.substring (4);
        }
        const int left = juce::jmax (1, room - prefix.length());
        s = s.replace ("_", " ");
        // Too long: drop vowels from the end (never a word's first letter), then spaces.
        for (int i = s.length() - 1; i > 0 && s.removeCharacters (" ").length() > left; --i)
            if (juce::String ("aeiou").containsChar (s[i]) && s[i - 1] != ' ')
                s = s.substring (0, i) + s.substring (i + 1);
        s = s.removeCharacters (" ");
        if (s.length() > left)
            s = s.substring (0, juce::jmax (1, left - 1)) + ".";  // the visible cut mark
        return (prefix + s).toUpperCase();
    }
}
