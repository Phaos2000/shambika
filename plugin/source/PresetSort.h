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
    enum class Order { NameAZ = 0, NameZA = 1, Tags = 2, Type = 3,
                       AuthorAZ = 4, AuthorZA = 5 };
    constexpr int kNumOrders = 6;
    constexpr int kNumSortButtons = 5;

    inline bool buttonActive (int current, int button)
    {
        return current == button || (button == 4 && current == 5);
    }

    inline int buttonOrder (int current, int button)
    {
        return button == 4 && current == 4 ? 5 : button;
    }

    inline Order orderFromInt (int i) { return i >= 0 && i < kNumOrders ? (Order) i : Order::NameAZ; }

    // Short label for the sort keys, and the full one for headings.
    inline const char* shortLabel (Order o)
    {
        switch (o)
        {
            case Order::AuthorAZ:
            case Order::AuthorZA: return "AUTH";
            case Order::NameZA: return "Z-A";
            case Order::Tags: return "TAGS";
            case Order::Type: return "TYPE";
            default: return "A-Z";
        }
    }

    // The list's column headings sort too: PRESET toggles NAME A-Z / Z-A
    // (A-Z first when another order was on), TAGS and FILE pick theirs.
    enum class Column { Name, Tags, File, Author };

    inline Order headerClick (Order current, Column column)
    {
        switch (column)
        {
            case Column::Author:
                return current == Order::AuthorAZ ? Order::AuthorZA : Order::AuthorAZ;
            case Column::Tags: return Order::Tags;
            case Column::File: return Order::Type;
            default: return current == Order::NameAZ ? Order::NameZA : Order::NameAZ;
        }
    }

    // The column whose heading shows the order as active.
    inline Column columnOf (Order o)
    {
        return o == Order::AuthorAZ || o == Order::AuthorZA ? Column::Author
             : o == Order::Tags ? Column::Tags
             : o == Order::Type ? Column::File : Column::Name;
    }

    inline const char* longLabel (Order o)
    {
        switch (o)
        {
            case Order::AuthorAZ: return "AUTHOR A-Z";
            case Order::AuthorZA: return "AUTHOR Z-A";
            case Order::NameZA: return "NAME Z-A";
            case Order::Tags: return "TAGS";
            case Order::Type: return "OBJECT TYPE";
            default: return "NAME A-Z";
        }
    }

    // Object scope and provenance are independent. Existing sort-order IDs stay stable.
    using Type = StorageObjectType;
    inline Type typeOf (const PresetInfo& info) { return info.objectType; }
    inline const char* typeLabel (Type t)
    {
        switch (t)
        {
            case Type::Patch: return "PATCH";
            case Type::Sequence: return "SEQ";
            case Type::Multi: return "MULTI";
            default: return "PROG";
        }
    }
    inline const char* fullTypeLabel (Type t)
    {
        return t == Type::Sequence ? "SEQUENCE" : t == Type::Program ? "PROGRAM" : typeLabel (t);
    }
    constexpr Type scopeChoices[] { Type::Patch, Type::Sequence, Type::Program, Type::Multi };
    inline const char* filterLabel (int n) { return n == 0 ? "ALL" : typeLabel (scopeChoices[n - 1]); }
    inline bool typeMatches (const PresetInfo& info, int n)
    {
        return n == 0 || (n >= 1 && n <= 4 && info.objectType == scopeChoices[n - 1]);
    }
    inline bool fromAmbika (const PresetInfo& info)
    {
        return ! info.factory && (info.imported || info.ambikaOrigin || info.file.getParentDirectory().getFileName().equalsIgnoreCase ("Imported")
                                   || info.tags.contains ("Ambika", true));
    }
    inline const char* provenanceLabel (const PresetInfo& info)
    {
        return info.factory ? "ROM" : fromAmbika (info) ? "AMBIKA" : "USER";
    }
    inline ScopedPresetType scopedType (Type t) { return t == Type::Patch ? ScopedPresetType::Patch : ScopedPresetType::Sequence; }
    inline PresetInfo currentInfo (const PresetManager& p, int part, Type t)
    {
        return p.currentInfo (part, t);
    }
    inline bool isCurrent (const PresetManager& p, int part, const PresetInfo& i)
    {
        return i.file != juce::File() && i.file == currentInfo (p, part, i.objectType).file;
    }
    inline bool currentModified (const PresetManager& p, int part, Type t)
    {
        if (t == Type::Multi) return p.isMultiModified();
        if (t == Type::Program) return p.isModified (part);
        return p.isScopedModified (part, scopedType (t));
    }
    inline juce::File destination (const PresetManager& p, Type t, const juce::String& name)
    {
        if (t == Type::Multi) return p.multiFileForName (name);
        if (t == Type::Program) return p.fileForName (name);
        return p.scopedFileForName (scopedType (t), name);
    }
    inline bool writableCurrent (const PresetManager& p, int part, Type t)
    {
        const auto i = currentInfo (p, part, t);
        PresetInfo disk;
        return ! i.factory && i.file.existsAsFile() && PresetManager::readInfo (i.file, disk)
               && ! disk.imported && disk.objectType == t;
    }
    inline juce::Result overwriteCurrent (PresetManager& p, int part, Type t)
    {
        if (t == Type::Multi) return p.overwriteMulti();
        if (t == Type::Program) return p.overwriteProgram (part);
        return p.overwriteScoped (part, scopedType (t));
    }
    inline juce::Result saveAs (PresetManager& p, int part, Type t, const juce::String& name,
                               const juce::StringArray& tags, const juce::String& author,
                               const juce::String& comment, bool replace)
    {
        const auto file = destination (p, t, name);
        if (file.existsAsFile())
        {
            PresetInfo disk;
            if (! PresetManager::readInfo (file, disk) || disk.imported || disk.objectType != t)
                return juce::Result::fail ("Destination is not a writable native object of this type.");
        }
        if (t == Type::Multi) return p.saveMulti (name, tags, author, comment, replace);
        if (t == Type::Program) return p.save (part, name, tags, author, comment, replace);
        return p.saveScoped (part, scopedType (t), name, tags, author, replace);
    }

    inline juce::StringArray soundTags (const PresetInfo& info)
    {
        auto tags = info.tags;
        tags.removeString ("Factory", true);
        tags.removeString ("Ambika", true);
        tags.removeString ("Multi", true);
        return tags;
    }

    inline bool originMatches (const PresetInfo& info, int origin)
    {
        return origin == 0 || (origin == 1 && ! info.factory && ! fromAmbika (info)) || (origin == 2 && info.factory)
               || (origin == 3 && fromAmbika (info));
    }

    inline const char* originLabel (int origin)
    {
        return origin == 1 ? "USER" : origin == 2 ? "ROM" : origin == 3 ? "AMBIKA" : "ALL";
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

    // Resolve the selected file only after filtering and sorting. A rename can
    // move the same file identity to a completely different row.
    inline int indexOfFile (const std::vector<PresetInfo>& presets, const juce::File& file)
    {
        if (file == juce::File())
            return -1;

        for (size_t i = 0; i < presets.size(); ++i)
            if (presets[i].file == file)
                return (int) i;

        return -1;
    }

    // Keep the current viewport if the row is already visible. Otherwise move
    // only as far as needed to expose it; this is shared by Panel and Pixel.
    inline int scrollOffsetToReveal (int currentOffset, int selectedRow, int visibleRows, int totalRows)
    {
        if (visibleRows <= 0 || totalRows <= 0 || selectedRow < 0 || selectedRow >= totalRows)
            return currentOffset;

        const int maximum = std::max (0, totalRows - visibleRows);
        auto offset = std::clamp (currentOffset, 0, maximum);

        if (selectedRow < offset)
            offset = selectedRow;
        else if (selectedRow >= offset + visibleRows)
            offset = selectedRow - visibleRows + 1;

        return std::clamp (offset, 0, maximum);
    }

    // Call only after a successful rename and after the view has rebuilt its
    // filtered/sorted rows. Failure/cancellation deliberately preserve both
    // the prior file identity and viewport.
    inline int followRename (const std::vector<PresetInfo>& filtered,
                             bool succeeded, const juce::File& renamedFile,
                             juce::File& selectedFile, int visibleRows, int& firstVisible)
    {
        if (! succeeded)
            return indexOfFile (filtered, selectedFile);

        selectedFile = renamedFile;
        const int row = indexOfFile (filtered, selectedFile);
        if (row >= 0)
            firstVisible = scrollOffsetToReveal (firstVisible, row, visibleRows, (int) filtered.size());
        return row;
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
            case Order::AuthorAZ:
            case Order::AuthorZA:
                std::stable_sort (presets.begin(), presets.end(),
                    [byName, order] (const PresetInfo& a, const PresetInfo& b)
                    {
                        const auto aa = a.author.trim();
                        const auto bb = b.author.trim();
                        if (aa.isEmpty() != bb.isEmpty())
                            return bb.isEmpty();

                        const int c = aa.compareIgnoreCase (bb);
                        if (c != 0)
                            return order == Order::AuthorAZ ? c < 0 : c > 0;

                        return byName (a, b);
                    });
                break;

            case Order::Type:
                std::stable_sort (presets.begin(), presets.end(), [byName] (const PresetInfo& a, const PresetInfo& b)
                {
                    const auto rank = [] (Type t) { return t == Type::Patch ? 0 : t == Type::Sequence ? 1 : t == Type::Program ? 2 : 3; };
                    const int ta = rank (typeOf (a)), tb = rank (typeOf (b));
                    return ta != tb ? ta < tb : byName (a, b);
                });
                break;
        }
    }
}
