#pragma once

#include <juce_core/juce_core.h>

#include <cstdint>
#include <vector>

#include "Extras.h"

// What the editor shows, apart from how it is drawn: the pages and their
// keys, the popups, the EXTRAS rows and the EXTRAS summary. The pixel editor
// reads it; a themed editor reuses it so both offer the same controls.
namespace ambika_plugin::page_model
{
    // Page indices, as AmbikaAudioProcessorEditor::showPage takes them.
    enum Page : int { kSynth = 0, kMod = 1, kMulti = 2, kPresets = 3, kSeq = 4, kExtras = 5, kNumPages = 6 };

    struct PageKey
    {
        const char* label;
        int page;
    };
    // The PAGE box, left to right (the Seq page sits after Mod).
    const std::vector<PageKey>& pageKeys();
    // The EXTRAS page has its own key in the SETUP box, beside OPTIONS.
    inline constexpr const char* kOptionsKey = "OPTIONS";
    inline constexpr const char* kExtrasKey = "EXTRAS";
    const char* pageName (int page);  // "SYNTH" ... "EXTRAS"

    // The popups and dialogs over a page.
    enum class Dialog { None, Save, SaveMulti, Rename, Init, Options, Colours };

    // One row of the EXTRAS page: the master (id == Count) first, then one
    // per EXTRA in AdditionId order.
    struct ExtrasRow
    {
        AdditionId id;            // Count for the master row
        juce::String hostId;      // the AudioParameterBool behind the row
        juce::String label;       // "PAN MOD"
        juce::String description; // what it does, and what off means
    };
    const std::vector<ExtrasRow>& extrasRows();
    const ExtrasRow* extrasRowOf (const juce::String& hostId);

    // The page's three buttons.
    inline constexpr const char* kHardwareButton = "HARDWARE";
    inline constexpr const char* kAllOnButton = "ALL ON";
    inline constexpr const char* kSaveDefaultButton = "SAVE AS DEFAULT";

    // The OPTIONS "extras" row: HARDWARE (the master off, or every switch
    // off), ALL ON (the master and every switch on), else "n OF m" (how many
    // EXTRAS are on). switches: bit n = the switch of AdditionId n.
    juce::String extrasSummary (bool master, uint32_t switches);

    // The host parameters a page edits, where they follow from the layout
    // (the multi page and the EXTRAS page; the synth, mod and seq pages show
    // the edited part's engine parameters).
    juce::StringArray pageParameterIds (int page);
}
