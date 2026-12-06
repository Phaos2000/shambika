// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#pragma once

#include <juce_core/juce_core.h>

#include <cstdint>
#include <functional>
#include <vector>

#include "Extras.h"

// What the editor shows, apart from how it is drawn: the pages and their
// keys, the popups, the EXTRAS rows and the EXTRAS summary. The pixel editor
// reads it; a themed editor reuses it so both offer the same controls.
namespace ambika_plugin::page_model
{
    // Stepped knobs (modes, shapes, operators, short ranges, lists): one value per
    // kStepDragPixels of drag at 1x, scaled with the UI size, so a value can be landed on.
    // Stepped: a named list of at most kMaxSteppedChoices values (LFO rate, with its
    // 140-odd values, stays continuous), an on/off, a number of at most kMaxSteppedNumbers
    // values (octave), or an oscillator range in semitones.
    inline constexpr int kStepDragPixels = 10;
    inline constexpr int kMaxSteppedChoices = 64;
    inline constexpr int kMaxSteppedNumbers = 8;
    inline bool isSteppedKnob (const juce::String& parameterId, int values, bool named)
    {
        if (values < 2) return false;
        if (named) return values <= kMaxSteppedChoices;
        return values <= kMaxSteppedNumbers || parameterId.endsWith ("_range");
    }
    // One wheel notch (JUCE on Windows: 120 / 512). Trackpads send parts of it; they add up.
    inline constexpr float kWheelNotch = 0.234375f;
    // Whole steps in rest + delta (at most 8 at once); the remainder stays in rest.
    inline int wheelSteps (float& rest, float delta)
    {
        if (delta == 0.0f)
            return 0;
        if ((rest > 0.0f) != (delta > 0.0f))
            rest = 0.0f;  // turned back: start a new notch
        rest += delta;
        const int n = (int) (rest / (kWheelNotch * 0.999f));
        rest -= (float) n * kWheelNotch;
        if (std::abs (rest) >= kWheelNotch)
            rest = 0.0f;
        return juce::jlimit (-8, 8, n);
    }

    // Page indices, as the views' showPage takes them.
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
    enum class Dialog { None, Save, SaveMulti, Rename, Init, Options, Colours, List };

    // The MOD page's source and destination lists (a plug-in convenience:
    // the hardware only turns a knob). Every value in the firmware's order,
    // cut into headed groups.
    struct ListGroup
    {
        const char* title;
        int first, count;
    };
    // Shared presentation of the actual oscillator selection; raw state remains unchanged.
    bool isOscillatorShape (const juce::String& engineId);
    int effectiveOscillatorValue (const juce::String& engineId, int raw, bool yamOn);
    const std::vector<ListGroup>& modSourceGroups();
    std::vector<ListGroup> modDestinationGroups (bool pan);  // pan: the PAN MOD extra's target at the end
    // Drop-down lists with heads: the oscillator and LFO shapes. Other
    // drop-downs list their values with no heads (an empty vector here).
    std::vector<ListGroup> listGroupsFor (const juce::String& engineId, int values);
    inline constexpr int kPanDestination = 19;  // ambika::kModDstPan
    inline constexpr const char* kListNote = "plug-in only: a list of every value";

    // One row of the EXTRAS page: the master (id == Count) first, then one
    // per EXTRA in AdditionId order.
    struct ExtrasRow
    {
        AdditionId id;            // Count for the master row
        juce::String hostId;      // the AudioParameterBool behind the row
        juce::String label;       // "PAN MOD"
        juce::String description; // what it does, and what off means
        juce::String lcdNote;     // the same in 40 characters or fewer (hardware display)
    };
    const std::vector<ExtrasRow>& extrasRows();
    const ExtrasRow* extrasRowOf (const juce::String& hostId);

    // The page's SET ALL keys. BYPASS ALL is the master switch inverted (lit =
    // the extras are bypassed); each extra keeps its own switch meanwhile.
    inline constexpr const char* kHardwareButton = "HARDWARE";
    inline constexpr const char* kAllOnButton = "ALL ON";
    inline constexpr const char* kBypassAllButton = "BYPASS ALL";
    inline constexpr const char* kBypassAllHelp = "bypass all: plays exactly like the Ambika; each extra keeps its own setting for when you switch it back.";
    inline constexpr const char* kSaveDefaultButton = "SAVE AS DEFAULT";

    // The EXTRAS summary: HARDWARE (the master off, or every switch
    // off), ALL ON (the master and every switch on), else "n OF m" (how many
    // EXTRAS are on). switches: bit n = the switch of AdditionId n.
    juce::String extrasSummary (bool master, uint32_t switches);

    // Filter cards. The stored choice is SVF, 4P, SMR4, or SMR4 with its
    // 2-pole jumper set; the interface shows three cards and the jumper as a
    // switch of its own, as on the hardware.
    inline constexpr int k4PCard = 1;  // the card whose POLE MIX and FLAVOUR act
    inline constexpr int kSmr4Card = 2;
    inline int cardOf (int stored) { return stored < kSmr4Card ? stored : kSmr4Card; }
    inline bool jumperOf (int stored) { return stored > kSmr4Card; }
    // Full selected SMR4 name. Compact selectors use fitValue(..., 5).
    inline const char* smr4PoleName (int stored) { return jumperOf (stored) ? "SMR4 2-POLE" : "SMR4 4-POLE"; }
    inline int storedCard (int card, bool jumper) { return card == kSmr4Card && jumper ? kSmr4Card + 1 : card; }
    // true hides the 4P card: no card choice offers it, and the 4P MODES
    // extra and the POLE MIX and FLAVOUR controls are not shown. The engine
    // and the parameters keep it either way, so presets and songs that use
    // it still load and play. Shown (false) since the 4P work was finished.
    inline constexpr bool k4PHidden = false;
    // true hides the Shruthi 4-Pole Mission additions on the 4P card (POLE
    // MIX, FLAVOUR and the 4P MODES extra): the Ambika 4P card has only its
    // 4-pole low-pass, and Shambika keeps to the Ambika's own cards (phaos,
    // 2026-12-06). The engine and the parameters keep them, so old presets
    // still load, but the extra is never on, so they play LP4 liquid.
    inline constexpr bool kMissionHidden = true;
    inline constexpr bool kPoleMixHidden = k4PHidden || kMissionHidden;
    inline constexpr int kOfferedCards = k4PHidden ? 2 : 3;
    inline bool cardOffered (int card) { return ! (k4PHidden && card == k4PCard); }
    inline bool storedCardOffered (int stored) { return cardOffered (cardOf (stored)); }
    inline bool extraOffered (AdditionId id) { return ! (kPoleMixHidden && id == AdditionId::FourPoleModes); }
    // A card's place among the offered cards (-1: not offered), and back.
    inline int cardPosition (int card) { return ! k4PHidden || card < k4PCard ? card : card == k4PCard ? -1 : card - 1; }
    inline int offeredCard (int position) { return k4PHidden && position >= k4PCard ? position + 1 : position; }
    // The stored choice one step (delta +-1) from `stored` among `count`,
    // past a card not offered; `stored` itself when there is none that way.
    inline int stepStoredCard (int stored, int delta, int count)
    {
        for (int next = stored + delta; next >= 0 && next < count; next += delta)
            if (storedCardOffered (next))
                return next;
        return stored;
    }
    inline constexpr const char* kJumperNote = "Hardware jumper on the SMR4 card: 2-POLE takes the output after the second "
                                               "stage (12 dB/oct) instead of the fourth (24 dB/oct).";
    inline constexpr const char* kSmr4ModeNote = "The SMR4 card is low-pass only; the mode setting has no effect on it, "
                                                 "as on the hardware.";
    // True when every voice playing the part is on an SMR4 card (and at
    // least one does). raw: a parameter id to its stored value.
    bool partOnSmr4 (int part, const std::function<int (const juce::String&)>& raw);
    // True when every voice playing the part is on a 4P card (and at least
    // one does): the card ignores MODE (POLE MIX chooses its response).
    bool partOn4P (int part, const std::function<int (const juce::String&)>& raw);
    inline constexpr const char* k4PModeNote = "The 4P card ignores the mode setting: POLE MIX (EXTRAS > 4P MODES) "
                                               "chooses its response; off, it is a 4-pole low-pass.";

    // The part's CARD, POLE MIX and FLAVOUR on its FILTER section: the filter
    // hardware of every voice playing the part, set all at once (per voice:
    // the MULTI page). A value is -1 when the part's voices differ.
    enum PartCardSetting { kPartCard, kPartPoleMix, kPartFlavour, kNumPartCardSettings };
    inline constexpr const char* kPartCardLabels[kNumPartCardSettings] = { "CARD", "POLE MIX", "FLAVOUR" };
    inline constexpr const char* kPartCardMixed = "MIXED";
    inline constexpr const char* kPartCardNote = "Sets every voice on this part (per voice: the MULTI page)";
    struct PartCards
    {
        std::vector<int> voices;           // the voices on the part
        int value[kNumPartCardSettings] { -1, -1, -1 };  // card as stored (with the jumper)
        bool fourPole = false;             // a voice on the part has the 4P card
    };
    PartCards partCards (int part, const std::function<int (const juce::String&)>& raw);
    juce::String partCardId (int setting, int voice);  // the voice's parameter for a setting

    // A value shown in `room` characters, upper case, the same in both themes
    // (UA-014): whole when it fits, else a declared abbreviation, else vowels
    // dropped from the end (never the first letter) and spaces removed, and
    // only then cut, with a '.' as the visible cut mark. The full text stays
    // for the LCD and the list.
    juce::String fitValue (const juce::String& text, int room);
}
