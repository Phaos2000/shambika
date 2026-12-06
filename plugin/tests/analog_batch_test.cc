#include <initializer_list>
// Regression: batched analog processing must be sample-exact with scalar cards.
#include "analog.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>

#if defined(_M_X64) || defined(__SSE2__)
#include <pmmintrin.h>
#endif

using ambika::plugin::AnalogVoice;
namespace af = ambika_filters;

namespace {
constexpr int kVoices = 6;
constexpr int kSamples = 40;
constexpr double kNativeRate = 20000000.0 / 510.0;

bool RunCase(int os, int scenario, size_t& compared, int voices = kVoices) {
  AnalogVoice scalar[kVoices], batch[kVoices];
  bool skipped[kVoices] = {};
  double energy = 0.0;
  for (int v = 0; v < voices; ++v) {
    const int card = scenario >= 6 ? af::CARD_4P :
                     scenario == 1 && v == 1 ? af::CARD_SVF :
                     scenario == 1 && v == 4 ? af::CARD_4P :
                     scenario == 2 ? v % 3 :
                     scenario == 3 ? af::CARD_SVF :
                     scenario == 4 && v < 4 ? af::CARD_SVF :
                     scenario == 5 && v < 3 ? af::CARD_SVF :
                     af::CARD_SMR4;
    for (auto* voice : {&scalar[v], &batch[v]}) {
      voice->Init(kNativeRate * os, os);
      voice->SetCard(card);
      voice->SetTwoPole((v & 1) != 0);
      voice->SetTunedWhistle((v & 2) != 0);
      voice->SetLevelMatch((v & 4) != 0);
    }
  }

  for (int b = 0; b < 2100; ++b) {
    uint8_t input[kVoices][kSamples];
    float expected[kVoices][kSamples * 4], actual[kVoices][kSamples * 4];
    AnalogVoice::Block blocks[kVoices];
    bool sounding[kVoices], scalar_sounding[kVoices];
    for (int v = 0; v < voices; ++v) {
      // Independently stagger the VCA shutdown, then exercise reactivation.
      const bool muted = b >= 200 + 30 * v && b < 1750;
      const uint8_t cutoff = static_cast<uint8_t>(80 + (b * 3 + v * 17) % 160);
      const uint8_t resonance = muted ? 0 :
          static_cast<uint8_t>(100 + (b + v * 19) % 156);
      const uint8_t vca = muted ? 0 : static_cast<uint8_t>(120 + 20 * v);
      const uint8_t crush = static_cast<uint8_t>((b / 13 + v) % 6);
      const uint8_t mode = scenario >= 3 && !muted ?
          static_cast<uint8_t>((b / 19 + v) % 4) : 0;
      if (b == 1780 && scenario == 0 && v == 3) {
        scalar[v].SetCard(af::CARD_4P);
        batch[v].SetCard(af::CARD_4P);
      }
      if (b == 1830 && scenario == 0 && v == 3) {
        scalar[v].SetCard(af::CARD_SMR4);
        batch[v].SetCard(af::CARD_SMR4);
      }
      if (scenario == 7) {
        const bool extras = b >= 1780 && b < 1950;
        const int mix = v % af::PM_COUNT;
        const int flavour = v % af::FLAVOUR_COUNT;
        scalar[v].SetFourPoleExtras(extras, mix, flavour);
        batch[v].SetFourPoleExtras(extras, mix, flavour);
      } else if (scenario >= 8) {
        const bool extras = b >= 1780 && b < 1950;
        const int mix = scenario >= 13 ? (scenario-13)%af::PM_COUNT : scenario == 9 ? af::PM_LP3 : scenario == 10 ? af::PM_HP3 : scenario == 11 ? af::PM_PHASER : scenario == 12 && v >= 3 ? af::PM_LP3 : af::PM_LP4;
        const int flavour = scenario >= 13 ? (scenario-13)/af::PM_COUNT : af::FLAVOUR_LIQUID;
        scalar[v].SetFourPoleExtras(extras, mix, flavour);
        batch[v].SetFourPoleExtras(extras, mix, flavour);
      }
      for (int s = 0; s < kSamples; ++s)
        input[v][s] = muted ? 128 :
            static_cast<uint8_t>((b * kSamples + s) * (v + 3) + 23 * v);
      // Nonzero initial values exercise the additive output contract.
      for (int s = 0; s < kSamples * os; ++s)
        expected[v][s] = actual[v][s] = (s & 1) ? 0.03125f : -0.0625f;
      blocks[v] = {input[v], cutoff, resonance, mode, vca, crush, actual[v]};
      scalar_sounding[v] = scalar[v].Process(input[v], kSamples, cutoff,
                                              resonance, mode, vca, crush, expected[v]);
    }
    AnalogVoice::ProcessBatch(batch, blocks, voices, kSamples, sounding);
    for (int v = 0; v < voices; ++v) {
      if (sounding[v] != scalar_sounding[v]) {
        std::printf("Sounding mismatch os=%d case=%d block=%d voice=%d\n",
                    os, scenario, b, v);
        return false;
      }
      skipped[v] |= !sounding[v];
      for (int s = 0; s < kSamples * os; ++s) {
        ++compared;
        const float a = actual[v][s], e = expected[v][s];
        if (!std::isfinite(a) || !std::isfinite(e) ||
            std::bit_cast<uint32_t>(a) != std::bit_cast<uint32_t>(e)) {
          std::printf("Audio mismatch os=%d case=%d block=%d voice=%d sample=%d: %.9g vs %.9g\n",
                      os, scenario, b, v, s, a, e);
          return false;
        }
        if (sounding[v] && b >= 1750) {
          const float base = (s & 1) ? 0.03125f : -0.0625f;
          energy += static_cast<double>(a-base)*(a-base);
        }
      }
    }
  }
  for (int v = 0; v < voices; ++v) {
    if (!skipped[v]) {
      std::printf("Silent-skip case not exercised: os=%d case=%d\n", os, scenario);
      return false;
    }
  }
  if (!(energy > 0.0)) return false;
  std::printf("PASS os=%d case=%d (silent hold and reactivation exercised)\n", os, scenario);
  return true;
}
}  // namespace

int main() {
#if defined(_M_X64) || defined(__SSE2__)
  _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
  _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif
  std::printf("AVX2 batch dispatch: %d\n", AnalogVoice::Avx2BatchEnabled());
  size_t compared = 0;
  for (int os : {1, 2, 4})
    for (int scenario = 0; scenario < 13 + 4*af::PM_COUNT; ++scenario)
      if (!RunCase(os, scenario, compared)) return 1;
  // Explicit partial batches including the specialized liquid LP4 4PM path.
  for (int os : {1, 2, 4})
    for (int scenario = 0; scenario < 13 + 4*af::PM_COUNT; ++scenario)
      for (int voices : {2, 3, 4, 5})
        if (!RunCase(os, scenario, compared, voices)) return 1;
  std::printf("PASS: %zu sample-exact comparisons\n", compared);
  return 0;
}
