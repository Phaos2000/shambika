#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace ambika_plugin::ambika_format
{
    inline constexpr std::array<uint8_t, 6> kSysExHeader { 0xf0, 0, 0x21, 2, 0, 4 };
    inline constexpr size_t kPatchSize = 112;
    inline constexpr size_t kPartSize = 84;
    inline constexpr size_t kMultiSize = 56;
    inline constexpr size_t kSequenceSize = 72;

    enum class SysExError { none, length, nibble, checksum };

    // The caller identifies the command and supplies its exact payload size.
    inline SysExError decodeSysExPayload (std::span<const uint8_t> frame, std::span<uint8_t> payload)
    {
        if (frame.size() != 11 + 2 * payload.size() || frame.back() != 0xf7)
            return SysExError::length;
        const auto nibbles = frame.subspan (8, frame.size() - 9);
        if (std::any_of (nibbles.begin(), nibbles.end(), [] (uint8_t byte) { return byte > 15; }))
            return SysExError::nibble;

        uint8_t sum = 0;
        for (size_t i = 0; i < payload.size(); ++i)
        {
            payload[i] = static_cast<uint8_t> ((nibbles[2 * i] << 4) | nibbles[2 * i + 1]);
            sum = static_cast<uint8_t> (sum + payload[i]);
        }
        const auto expected = (nibbles[nibbles.size() - 2] << 4) | nibbles.back();
        return sum == expected ? SysExError::none : SysExError::checksum;
    }
}
