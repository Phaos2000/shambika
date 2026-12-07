#include "../source/Vst3PrivateState.h"

#include <array>
#include <cstdio>
#include <vector>

int main()
{
    using ambika_plugin::Vst3PrivateBypass;
    using ambika_plugin::decodeVst3PrivateBypass;
    constexpr std::array<std::uint8_t, 29> canonical {
        'J','U','C','E','P','r','i','v','a','t','e','D','a','t','a',0,
        1,1,'B','y','p','a','s','s',0,1,1,3,0
    };
    unsigned checks = 0, failures = 0;
    const auto check = [&] (const void* ptr, std::size_t len, Vst3PrivateBypass expected)
    {
        ++checks;
        if (decodeVst3PrivateBypass (ptr, len) != expected) ++failures;
    };
    check (canonical.data(), canonical.size(), Vst3PrivateBypass::off);
    auto on = canonical;
    on[27] = 2;
    check (on.data(), on.size(), Vst3PrivateBypass::on);
    check (nullptr, canonical.size(), Vst3PrivateBypass::invalid);
    // Every possible single-byte substitution, including alternate bool.
    for (auto source : {canonical, on})
    {
        for (std::size_t i = 0; i < source.size(); ++i)
            for (unsigned b = 0; b <= 255; ++b)
            {
                auto changed = source;
                changed[i] = static_cast<std::uint8_t> (b);
                const auto expected =
                    changed == canonical ? Vst3PrivateBypass::off :
                    changed == on ? Vst3PrivateBypass::on : Vst3PrivateBypass::invalid;
                check (changed.data(), changed.size(), expected);
            }
        for (std::size_t n = 0; n < source.size(); ++n)
            check (source.data(), n, Vst3PrivateBypass::invalid);
        std::vector<std::uint8_t> extended (source.begin(), source.end());
        for (std::size_t n = source.size() + 1; n <= 1024; ++n)
        {
            extended.push_back (0);
            check (extended.data(), n, Vst3PrivateBypass::invalid);
        }
        // Impossible counts must be rejected without parsing or allocating.
        auto huge = std::vector<std::uint8_t> (source.begin(), source.end() - 1);
        huge.insert (huge.end(), {4, 0xff, 0xff, 0xff, 0x7f});
        check (huge.data(), huge.size(), Vst3PrivateBypass::invalid);
    }
    std::printf ("VST3 private bypass: %u checks, %u failures\n", checks, failures);
    return failures ? 1 : 0;
}
