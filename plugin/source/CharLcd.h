// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <cstdint>

// The character display of the hardware theme: a 40 x 2 HD44780-type module
// (character ROM A00, 5 x 8 dots), with the firmware's custom characters 1-7.
namespace ambika_plugin::char_lcd
{
    inline constexpr int kColumns = 40;
    inline constexpr int kRows = 2;

    // The eight rows of a character, top first; dot c (0 = leftmost) is lit
    // when (row >> c) & 1. Codes 0x20-0x7F come from ROM A00 (0x5C is the
    // yen sign there, so a backslash maps to custom code 6), 1-7 are the
    // firmware's custom characters, 0xFF is a full block, anything else is
    // blank.
    std::array<uint8_t, 8> glyph (uint8_t code);

    // Text to display codes, cut or padded to kColumns; a backslash becomes
    // code 6 and anything outside the ROM becomes '?'.
    std::array<uint8_t, kColumns> fit (const juce::String& text);
}
