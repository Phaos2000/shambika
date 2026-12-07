// Verify cross-card batching, rejection without mutation, and continuation
// through scalar processing when a group loses a voice.
#include "ambika_filters.h"
#include "dsp_cpu.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace af = ambika_filters;

struct Counts {
  unsigned compared = 0, dispatched = 0, rejected = 0, scalar_spans = 0;
};

bool check(int os, bool mixed_rounding, Counts& counts) {
  constexpr double native = 20000000.0 / 510.0;
  constexpr float sentinel = 54321.f;
  std::array<af::VoiceFilter, 4> reference, candidate;
  for (int voice = 0; voice < 4; ++voice) {
    if (std::fesetround(mixed_rounding && voice == 3 ? FE_UPWARD : FE_TONEAREST))
      return false;
    auto& filter = reference[voice];
    filter.Init(native * os, native, 2);
    filter.SetCard(voice < 2 ? af::CARD_SMR4 : af::CARD_4P);
    filter.SetTwoPole(voice == 1);
    filter.SetTunedWhistle(voice % 2 == 1);
    filter.SetLevelMatch(voice % 2 == 0);
    filter.SetControls(180 + voice * 11, 156 + voice * 9, 0, 1.f);
    candidate[voice] = filter;
  }
  if (std::fesetround(FE_TONEAREST)) return false;

  uint32_t random = 0x6d8094adu;
  const int lengths[] = {16, 2, 1, 15, 7, 16};
  for (int block = 0; block < 640; ++block) {
    const int frames = lengths[block % 6];
    const int swap = (block / 5) % 2;
    af::VoiceFilter* filters[4];
    for (int lane = 0; lane < 4; ++lane) {
      const int voice = lane ^ swap;
      filters[lane] = &candidate[voice];
      if (block % 13 == 0) {
        const uint8_t cutoff = uint8_t(128 + (block + voice * 17) % 126);
        const uint8_t reso = block % 104 < 65 ? 248 : 72;
        for (auto* f : {&reference[voice], filters[lane]})
          f->SetControls(cutoff, reso, 0, block % 91 < 52 ? 1.f : .32f);
      }
      reference[voice].Tick();
      filters[lane]->Tick();
    }

    float input[16 * 6] = {};
    std::array<float, 16 * 4 * 6> output;
    output.fill(sentinel);
    for (int n = 0; n < frames; ++n) for (int lane = 0; lane < 4; ++lane) {
      random = random * 1664525u + 1013904223u;
      const float drive = block % 64 < 16 ? 8.f : block % 64 < 48 ? 2.04f : 0.f;
      input[n * 6 + lane] = float(std::bit_cast<int32_t>(random)) * (drive / 2147483648.f);
    }
    const bool attempt = block % 7 != 0;
    const bool ran = attempt && af::VoiceFilter::ProcessMixedLadderPairs(filters, input, output.data(),
                                                                         frames * os, os);
    if (ran != (attempt && !mixed_rounding)) return false;
    if (ran) ++counts.dispatched;
    else if (attempt) ++counts.rejected;
    else ++counts.scalar_spans;
    for (int n = 0; n < frames * os; ++n) {
      for (int lane = 0; lane < 4; ++lane) {
        const float in = input[(n / os) * 6 + lane];
        const float expected = reference[lane ^ swap].Process(in);
        const float actual = ran ? output[n * 6 + lane] : filters[lane]->Process(in);
        if (!std::isfinite(expected) || std::bit_cast<uint32_t>(expected) != std::bit_cast<uint32_t>(actual)) {
          std::printf("Mismatch os=%d mixed=%d block=%d sample=%d lane=%d %.9g %.9g\n",
                      os, int(mixed_rounding), block, n, lane, expected, actual);
          return false;
        }
        ++counts.compared;
      }
      for (int lane = ran ? 4 : 0; lane < 6; ++lane)
        if (output[n * 6 + lane] != sentinel) return false;
    }
    if (!std::all_of(output.begin() + frames * os * 6, output.end(),
                     [](float x) { return x == sentinel; })) return false;
  }
  return true;
}

int main() {
  if (!ambika::plugin::DspAvx2Enabled()) return 77;
  const int original = std::fegetround();
  Counts counts;
  bool ok = true;
  for (int os : {1, 2, 4})
    for (bool mixed : {false, true})
      ok = ok && check(os, mixed, counts);
  if (std::fesetround(original)) ok = false;
  std::printf("%s %u exact finite comparisons, %u fused spans, %u rejected, %u scalar spans\n",
              ok ? "PASS" : "FAIL", counts.compared, counts.dispatched, counts.rejected, counts.scalar_spans);
  return ok ? 0 : 1;
}
