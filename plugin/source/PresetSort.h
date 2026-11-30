#pragma once

// Search and sort for the preset lists of both themes. PresetManager::scan()
// returns the library in natural name order; the views filter it with
// presetMatches() and order it with sortPresets().

#include <algorithm>
#include <vector>

#include "PresetManager.h"

namespace ambika_plugin::preset_sort
{
    // The four orders the lists offer. Stored as the per-user setting
    // "presetSort" (the number), so keep the values.
    enum class Order { NameAZ = 0, NameZA = 1, Tags = 2, Type = 3 };
    constexpr int kNumOrders = 4;

    inline Order orderFromInt (int i) { return i >= 0 && i < kNumOrders ? (Order) i : Order::NameAZ; }

    // Short label for the sort keys, and the full one for headings.
    inline const char* shortLabel (Order o)
    {
        switch (o)
        {
            case Order::NameZA: return "Z-A";
            case Order::Tags: return "TAGS";
            case Order::Type: return "TYPE";
            default: return "A-Z";
        }
    }

    // The list's column headings sort too: PRESET toggles NAME A-Z / Z-A
    // (A-Z first when another order was on), TAGS and FILE pick theirs.
    enum class Column { Name, Tags, File };

    inline Order headerClick (Order current, Column column)
    {
        switch (column)
        {
            case Column::Tags: return Order::Tags;
            case Column::File: return Order::Type;
            default: return current == Order::NameAZ ? Order::NameZA : Order::NameAZ;
        }
    }

    // The column whose heading shows the order as active.
    inline Column columnOf (Order o)
    {
        return o == Order::Tags ? Column::Tags : o == Order::Type ? Column::File : Column::Name;
    }

    inline const char* longLabel (Order o)
    {
        switch (o)
        {
            case Order::NameZA: return "NAME Z-A";
            case Order::Tags: return "TAGS";
            case Order::Type: return "FILE TYPE";
            default: return "NAME A-Z";
        }
    }

    // File type, in the order TYPE sorts: a part preset (.eurekapreset), a
    // multi (.eurekamulti), an Ambika file imported into the library (.PAT,
    // .PRO, .MUL, .syx, kept in <presets>/Imported), a factory program.
    enum class Type { Part = 0, Multi = 1, Imported = 2, Factory = 3 };

    inline Type typeOf (const PresetInfo& info)
    {
        if (info.factory)
            return Type::Factory;
        if (info.multi)
            return Type::Multi;
        // PresetManager::importToLibrary() writes straight into Imported.
        return info.file.getParentDirectory().getFileName().equalsIgnoreCase ("Imported") ? Type::Imported : Type::Part;
    }

    inline const char* typeLabel (Type t)
    {
        switch (t)
        {
            case Type::Multi: return "MULTI";
            case Type::Imported: return "AMBIKA";
            case Type::Factory: return "ROM";
            default: return "PART";
        }
    }

    // Search: every word of the query must appear in the name, a tag, the
    // author or the comment (case ignored). An empty query matches all.
    inline bool presetMatches (const PresetInfo& info, const juce::String& query)
    {
        juce::StringArray words;
        words.addTokens (query, " ", "\"");
        words.removeEmptyStrings();
        for (const auto& w : words)
        {
            bool found = info.name.containsIgnoreCase (w) || info.author.containsIgnoreCase (w)
                         || info.comment.containsIgnoreCase (w);
            for (const auto& tag : info.tags)
                found = found || tag.containsIgnoreCase (w);
            if (! found)
                return false;
        }
        return true;
    }

    // Stable: equal keys keep the natural name order scan() gave. TAGS sorts
    // by the first tag (presets without tags last), TYPE by typeOf(); both
    // then by name A-Z.
    inline void sortPresets (std::vector<PresetInfo>& presets, Order order)
    {
        const auto byName = [] (const PresetInfo& a, const PresetInfo& b) { return a.name.compareNatural (b.name) < 0; };
        switch (order)
        {
            case Order::NameAZ:
                std::stable_sort (presets.begin(), presets.end(), byName);
                break;
            case Order::NameZA:
                std::stable_sort (presets.begin(), presets.end(),
                                  [] (const PresetInfo& a, const PresetInfo& b) { return b.name.compareNatural (a.name) < 0; });
                break;
            case Order::Tags:
                std::stable_sort (presets.begin(), presets.end(), [byName] (const PresetInfo& a, const PresetInfo& b)
                {
                    const bool ea = a.tags.isEmpty(), eb = b.tags.isEmpty();
                    if (ea != eb)
                        return eb;
                    if (! ea)
                        if (const int c = a.tags[0].compareIgnoreCase (b.tags[0]); c != 0)
                            return c < 0;
                    return byName (a, b);
                });
                break;
            case Order::Type:
                std::stable_sort (presets.begin(), presets.end(), [byName] (const PresetInfo& a, const PresetInfo& b)
                {
                    const int ta = (int) typeOf (a), tb = (int) typeOf (b);
                    return ta != tb ? ta < tb : byName (a, b);
                });
                break;
        }
    }
}
