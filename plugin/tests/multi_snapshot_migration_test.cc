// Test all four historical flattened MULTI layouts without a JUCE host.
#include "../source/LegacyMultiSnapshot.h"

#include <cstdlib>
#include <cstdio>

int main()
{
    using ambika_plugin::migrateMultiSnapshot;
    constexpr size_t parts = 6, voices = 6, retiredBit = 8, activeExtras = 11;
    constexpr size_t globals = 6 + 3 * voices + 3 * parts + 1 + activeExtras + 1;
    unsigned checks = 0;
    for (size_t partParameters = 3; partParameters <= 512; ++partParameters)
    {
        const size_t expectedSize = partParameters * parts + globals;
        std::vector<int> reference;
        for (size_t i = 0; i < expectedSize; ++i)
            reference.push_back ((int) i + 1); // distinguish every surviving slot
        for (bool oldYam : {false, true})
            for (bool oldMission : {false, true})
            {
                auto expected = reference;
                if (oldYam)
                    for (size_t p = 0; p < parts; ++p)
                    {
                        expected[(p + 1) * partParameters - 2] = 0;
                        expected[(p + 1) * partParameters - 1] = 0;
                    }
                // Construct the old image independently, in logical order.
                std::vector<int> saved;
                const auto add = [&](size_t index) { saved.push_back (reference[index]); };
                for (size_t p = 0; p < parts; ++p)
                    for (size_t k = 0; k < partParameters - (oldYam ? 2 : 0); ++k)
                        add(p * partParameters + k);
                size_t g = parts * partParameters;
                for (size_t k = 0; k < 6; ++k) add(g++);
                for (size_t v = 0; v < voices; ++v)
                {
                    for (size_t k = 0; k < 3; ++k) add(g++);
                    if (oldMission) { saved.push_back(-1111); saved.push_back(-2222); }
                }
                for (size_t k = 0; k < 3 * parts + 1; ++k) add(g++);
                for (size_t k = 0; k <= activeExtras; ++k)
                {
                    if (k == retiredBit)
                    {
                        if (oldMission) saved.push_back(-3333);
                    }
                    else add(g++);
                }
                add(g++); // all-voices layout preference
                if (g != expectedSize || migrateMultiSnapshot(saved, expectedSize,
                        partParameters, parts, voices, retiredBit, true) != expected)
                {
                    std::fprintf(stderr, "layout mismatch p=%zu yam=%d mission=%d\n",
                                 partParameters, oldYam, oldMission);
                    return EXIT_FAILURE;
                }
                ++checks;
                // The same legacy images must not be accepted in state v5+.
                const auto current = migrateMultiSnapshot(saved, expectedSize,
                    partParameters, parts, voices, retiredBit, false);
                if (oldYam || oldMission ? ! current.empty() : current != reference)
                {
                    std::fprintf(stderr, "current-version layout mismatch p=%zu yam=%d mission=%d\n",
                                 partParameters, oldYam, oldMission);
                    return EXIT_FAILURE;
                }
                ++checks;
            }
        for (int delta = -16; delta <= 16; ++delta)
        {
            if (delta == 0) continue;
            if (! migrateMultiSnapshot(std::vector<int>(expectedSize + delta),
                        expectedSize, partParameters, parts, voices, retiredBit, false).empty())
                return EXIT_FAILURE;
            ++checks;
            if (delta == -12 || delta == 13 || delta == 1) continue;
            if (! migrateMultiSnapshot(std::vector<int>(expectedSize + delta),
                        expectedSize, partParameters, parts, voices, retiredBit, true).empty())
                return EXIT_FAILURE;
            ++checks;
        }
    }
    std::printf("%u snapshot migration and invalid-length checks passed\n", checks);
}
