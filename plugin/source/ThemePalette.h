// Modified 2026 by Phaos: new file, part of Shambika.

// Semantic colour roles for the built-in Panel. Skins replace these roles
// with data without replacing controls, geometry or interaction.

#pragma once

#include <juce_core/juce_core.h>

namespace ambika_plugin::palette
{
    struct Theme
    {
        juce::uint32 accent;
        juce::uint32 accentDim;
        juce::uint32 activity;
        juce::uint32 textOnAccent;
        juce::uint32 dimLegend;
        juce::uint32 tintWarm;
        juce::uint32 tintCool;
        juce::uint32 tintSlate;
        juce::uint32 neutralStrip;
        juce::uint32 warning;
        juce::uint32 tintSequence;
        juce::uint32 tintMulti;
        juce::uint32 tintConfig;
    };

    constexpr Theme kHardware {
        0xfff09a1e, 0xff3a2610, 0xff5aa8e6,
        0xff0a0b0d, 0xff8a8e95,
        0xff684821, 0xff285e50, 0xff354d78,
        0xff474a50, 0xffd83a2a,
        0xff59436d, 0xff396475, 0xff602a27
    };
    // Panel is the only built-in editor; keep the old constant as a source
    // alias for tests and historical references.
    constexpr Theme kPanel = kHardware;

    constexpr Theme kPixel {
        0xffd8b04a, 0xff5a4818, 0xff5ff0c8,
        0xff101418, 0xff808084,
        0xff5a3a12, 0xff1f5a4e, 0xff2a3a6a,
        0xff5a1008, 0xffff3a2a,
        0xff463f56, 0xff315661, 0xff5a1008
    };

    constexpr juce::uint32 kPixelTintSeq = kPixel.tintSequence;
    constexpr juce::uint32 kPixelTintMulti = kPixel.tintMulti;

    struct PartAccent
    {
        juce::uint32 bright;
        juce::uint32 sustained;
    };

    // The six part hues from the Panel colour study, in PART key order.
    constexpr PartAccent kPartAccents[] {
        { 0xfff0a33a, 0xffa8701c },  // amber
        { 0xff3cc8b4, 0xff24887a },  // teal
        { 0xfff0647a, 0xffa83e50 },  // coral
        { 0xffa6d84a, 0xff6c922a },  // lime
        { 0xff5aa8f0, 0xff3270b0 },  // sky
        { 0xffb08cf5, 0xff6e54a8 }   // violet
    };

    enum class Section { neutral, warm, cool, slate, sequence, multi };
    enum class NotesContext { modulation, pattern };

    // Colour follows function, not page membership.
    inline Section sectionOf (
        const juce::String& title,
        NotesContext notes = NotesContext::modulation)
    {
        // Sound generation.
        if (title.startsWith ("OSC") || title == "MIXER")
            return Section::warm;

        // Sound shaping.
        if (title == "FILTER" || title == "VOICE LFO"
            || title == "OUT")
            return Section::cool;

        // Context-dependent meaning of NOTES.
        if (title == "NOTES")
            return notes == NotesContext::pattern
                ? Section::sequence : Section::slate;

        // Modulation sources and processing.
        if (title.startsWith ("ENV")
            || title.startsWith ("LFO ")
            || title == "SLOT"
            || title == "MODULATION MATRIX"
            || title == "MODIFIERS"
            || title.startsWith ("MODIFIER ")
            || title.startsWith ("SEQUENCE "))
            return Section::slate;

        // Musical event generation.
        if (title == "ARPEGGIATOR" || title == "ARP PATTERN"
            || title == "PATTERN" || title == "VELOCITY"
            || title == "GATE")
            return Section::sequence;

        // Physical voice management.
        if (title == "VOICES" || title.startsWith ("VOICE "))
            return Section::multi;

        // Configuration and administration.
        return Section::neutral;
    }

    inline juce::uint32 tintOf (const Theme& t, Section s)
    {
        switch (s)
        {
            case Section::warm:     return t.tintWarm;
            case Section::cool:     return t.tintCool;
            case Section::slate:    return t.tintSlate;
            case Section::sequence: return t.tintSequence;
            case Section::multi:    return t.tintMulti;
            default:                return t.tintConfig;
        }
    }
}
