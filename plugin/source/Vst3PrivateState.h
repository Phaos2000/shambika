#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace ambika_plugin
{
    enum class Vst3PrivateBypass { invalid, off, on };

    // The pinned JUCE 8.0.15 VST3 writer emits precisely one ValueTree
    // property ("Bypass", bool) and zero children. Do not call the generic
    // ValueTree reader on host-controlled private bytes: declared property,
    // array and child counts are not bounded by the byte length.
    inline Vst3PrivateBypass decodeVst3PrivateBypass (const void* data, std::size_t size) noexcept
    {
        constexpr std::uint8_t prefix[] = {
            'J','U','C','E','P','r','i','v','a','t','e','D','a','t','a',0,
            1,1, // one property (JUCE compressed int)
            'B','y','p','a','s','s',0,
            1,1  // bool variant length (one byte)
        };
        constexpr std::size_t marker = sizeof (prefix);
        if (data == nullptr || size != marker + 2)
            return Vst3PrivateBypass::invalid;
        const auto* bytes = static_cast<const std::uint8_t*> (data);
        if (std::memcmp (bytes, prefix, marker) != 0 || bytes[marker + 1] != 0)
            return Vst3PrivateBypass::invalid;
        if (bytes[marker] == 2) return Vst3PrivateBypass::on;
        if (bytes[marker] == 3) return Vst3PrivateBypass::off;
        return Vst3PrivateBypass::invalid;
    }
}
