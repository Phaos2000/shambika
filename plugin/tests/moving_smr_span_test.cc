// Six independently moving SMR4 controls, including failed-span rollback.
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
using Filter = af::VoiceFilter;

struct Counts { unsigned exact = 0, valid = 0, rejected = 0, scalar = 0; };
constexpr float canary = 7132.f;

bool compare(int factor, bool mixed, Counts& counts) {
  constexpr double rate = 20000000.0 / 510.0;
  std::array<Filter, 6> ref, candidate;
  for (int v = 0; v < 6; ++v) {
    if (std::fesetround(mixed && v == 5 ? FE_UPWARD : FE_TONEAREST)) return false;
    ref[v].Init(rate * factor, rate, 2);
    ref[v].SetCard(af::CARD_SMR4);
    ref[v].SetTwoPole(v % 2 == 1);
    ref[v].SetTunedWhistle((v & 2) == 0);
    ref[v].SetLevelMatch(v % 2 == 0);
    ref[v].SetControls(uint8_t(160 + 12*v), 0, 0, .7f);
    candidate[v] = ref[v];
  }
  if (std::fesetround(FE_TONEAREST)) return false;
  uint32_t seed = 0x5c290fu;
  constexpr int sizes[] = {1, 3, 7, 8, 15, 16};
  for (int span = 0; span < 240; ++span) {
    const int ticks = sizes[span % 6];
    Filter* filters[6];
    int indices[6];
    for (int j = 0; j < 6; ++j) {
      const int v = (j + span / 3) % 6;
      indices[j] = v;
      filters[j] = &candidate[v];
      if (span % 9 == 0) {
        const auto cutoff = uint8_t(72 + (span * 7 + v * 21) % 182);
        const auto resonance = uint8_t(span % 72 < 45 ? 248 - 3*v : 0);
        const float vca = (span % 27 < 18 ? 1.f : .17f) - .02f*v;
        ref[v].SetControls(cutoff, resonance, 0, vca);
        candidate[v].SetControls(cutoff, resonance, 0, vca);
      }
    }
    std::array<float, 17 * 6> input{};
    std::array<float, 17 * 4 * 6> output;
    output.fill(canary);
    for (int n = 0; n < ticks*6; ++n) {
      seed = seed*1664525u + 1013904223u;
      const float drive = span % 36 < 12 ? 8.f : span % 36 < 24 ? 2.04f : 0.f;
      input[n] = static_cast<float>(std::bit_cast<int32_t>(seed)) * (drive / 2147483648.f);
    }
    const auto run = [&](int samples, int hold) {
      return Filter::ProcessMovingSmr6(filters, input.data(), output.data(), samples, hold);
    };
    // A malformed request must be rejected before Tick(), noise evolution,
    // coupling, solver state, and all output writes.
    if (span % 11 == 0) {
      if (run(17*factor, factor) || run(3*factor-1, factor) || run(0, factor) || run(1, 0)) return false;
      if (!std::all_of(output.begin(), output.end(), [](float x) {return x == canary;})) return false;
      counts.rejected += 4;
    }
    // Periodic scalar handoff exposes a stale register or missed writeback.
    const bool attempt = span % 7 != 0;
    const bool ran = attempt && run(ticks*factor, factor);
    if (ran != (attempt && !mixed)) return false;
    if (ran) ++counts.valid;
    else if (attempt) ++counts.rejected;
    else ++counts.scalar;
    for (int t = 0; t < ticks; ++t) {
      for (int j = 0; j < 6; ++j) {
        ref[indices[j]].Tick();
        if (!ran) filters[j]->Tick();
      }
      for (int h = 0; h < factor; ++h) for (int j = 0; j < 6; ++j) {
        const float x = input[t*6+j];
        const float expected = ref[indices[j]].Process(x);
        const float got = ran ? output[(t*factor+h)*6+j] : filters[j]->Process(x);
        if (!std::isfinite(expected) || std::bit_cast<uint32_t>(got) != std::bit_cast<uint32_t>(expected)) {
          std::printf("FAIL factor=%d mixed=%d span=%d tick=%d phase=%d lane=%d got=%.9g expected=%.9g\n",
                      factor, int(mixed), span, t, h, j, got, expected);
          return false;
        }
        ++counts.exact;
      }
    }
    const auto written = ran ? ticks * factor * 6 : 0;
    if (!std::all_of(output.begin() + written, output.end(), [](float x) {return x == canary;})) return false;
  }
  return true;
}

int main() {
  if (!ambika::plugin::DspAvx2Enabled()) return 77;
  const int saved = std::fegetround();
  Counts counts;
  bool ok = true;
  for (int factor : {2, 4}) for (bool mixed : {false, true}) ok = ok && compare(factor, mixed, counts);
  if (std::fesetround(saved)) ok = false;
  std::printf("%s %u exact finite samples; %u valid spans; %u rejected requests; %u scalar handoffs\n",
              ok ? "PASS" : "FAIL", counts.exact, counts.valid, counts.rejected, counts.scalar);
  return ok ? 0 : 1;
}
