// Multi snapshot layout migration; independent of the host/UI and JSON parser.
#pragma once

#include <cstddef>
#include <vector>

namespace ambika_plugin
{
    // A pre-retirement snapshot has two extra slots per voice and one extra
    // switch. A pre-YAM snapshot has two fewer parameters per part. The four
    // possible lengths are distinct for Ambika's six parts and six voices.
    inline std::vector<int> migrateMultiSnapshot (const std::vector<int>& saved,
                                                 std::size_t expectedSize,
                                                 std::size_t partParameters,
                                                 std::size_t parts,
                                                 std::size_t voices,
                                                 std::size_t retiredExtraBit,
                                                 bool allowLegacy)
    {
        // Current-version snapshots never have a historical layout. In
        // particular, a damaged current snapshot with one extra value has
        // the same length as the pre-YAM Mission layout. Do not reinterpret it.
        if (! allowLegacy)
            return saved.size() == expectedSize ? saved : std::vector<int> {};
        const auto removed = 2 * voices + 1;
        const auto yamFields = 2 * parts;
        const auto count = saved.size();
        const bool oldMission = count == expectedSize + removed
                             || count + yamFields == expectedSize + removed;
        const auto expected = expectedSize + (oldMission ? removed : 0);
        const bool oldYam = count + yamFields == expected;
        if ((count != expected && ! oldYam) || partParameters <= 2)
            return {};

        const auto stride = partParameters - (oldYam ? 2 : 0);
        const auto partEnd = stride * parts;
        // Legacy globals: six clocks, five choices per voice, three per
        // part, EXTRAS master, and then the original stable extra-bit order.
        const auto retiredExtra = 6 + 5 * voices + 3 * parts + 1 + retiredExtraBit;
        std::vector<int> result;
        result.reserve (expectedSize);
        for (std::size_t i = 0; i < count; ++i)
        {
            if (oldMission && i >= partEnd)
            {
                const auto g = i - partEnd;
                if ((g >= 6 && g < 6 + 5 * voices && (g - 6) % 5 >= 3)
                    || g == retiredExtra)
                    continue;
            }
            result.push_back (saved[i]);
            if (oldYam && i < partEnd && (i + 1) % stride == 0)
            {
                result.push_back (0);
                result.push_back (0);
            }
        }
        return result.size() == expectedSize ? result : std::vector<int> {};
    }
}
