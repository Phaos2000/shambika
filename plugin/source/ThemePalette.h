// Modified 2026 by Phaos: new file, part of Shambika.

// The colour roles of both themes, in one table (M101 / Q127, round 4):
// one accent per theme, a blue for note activity, and a tint per section
// family. Both views build their inks from this, so a loadable theme later
// replaces one table.

#pragma once

#include <juce_core/juce_core.h>

namespace ambika_plugin::palette
{
    struct Theme
    {
        juce::uint32 accent;        // selected chips, lit lights, value bars
        juce::uint32 accentDim;     // the shade behind or below the accent
        juce::uint32 activity;      // note activity
        juce::uint32 textOnAccent;
        juce::uint32 dimLegend;
        juce::uint32 tintWarm;      // OSC, MIXER
        juce::uint32 tintCool;      // FILTER, VOICE LFO, OUT
        juce::uint32 tintSlate;     // ENV, LFO, MOD
        juce::uint32 neutralStrip;  // control groups (PART, PAGE, SETUP, PROGRAM ...)
        juce::uint32 warning;
    };

    constexpr Theme kHardware { 0xfff09a1e, 0xff3a2610, 0xff5aa8e6, 0xff0a0b0d, 0xff8a8e95,
                                0xff4f4636, 0xff44503a, 0xff384a58, 0xff474a50, 0xffd83a2a };
    constexpr Theme kPixel { 0xffd8b04a, 0xff5a4818, 0xff5ff0c8, 0xff101418, 0xff808084,
                             0xff5a3a12, 0xff1f5a4e, 0xff2a3a6a, 0xff5a1008, 0xffff3a2a };

    enum class Section { neutral, warm, cool, slate };

    // A section's family from its title, the same words in both themes.
    // Control groups and everything else stay neutral.
    inline Section sectionOf (const juce::String& title)
    {
        if (title.startsWith ("OSC") || title == "MIXER")
            return Section::warm;
        if (title == "FILTER" || title == "VOICE LFO" || title == "OUT")
            return Section::cool;
        if (title.startsWith ("ENV") || title.startsWith ("LFO ") || title == "SLOT" || title == "MODIFIERS")
            return Section::slate;
        return Section::neutral;
    }

    inline juce::uint32 tintOf (const Theme& t, Section s)
    {
        switch (s)
        {
            case Section::warm:  return t.tintWarm;
            case Section::cool:  return t.tintCool;
            case Section::slate: return t.tintSlate;
            default:             return t.neutralStrip;
        }
    }
}
