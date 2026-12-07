// Direct native filter regression: force the portable/SSE path independently
// of the AVX2 dispatcher, and compare every sample against scalar processing.
#include "ambika_filters.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>

namespace af = ambika_filters;
constexpr double native = 20000000.0 / 510.0;

template<int Count>
bool run(af::Card card, int os, uint64_t& hash, uint64_t& compared) {
  std::array<af::VoiceFilter, Count> scalar, batch;
  af::VoiceFilter* filters[Count];
  for (int v=0; v<Count; ++v) {
    scalar[v].Init(native * os, native, 2);
    scalar[v].SetCard(card);
    scalar[v].SetTwoPole((v & 1) != 0);
    scalar[v].SetTunedWhistle((v & 2) != 0);
    batch[v] = scalar[v];
    filters[v] = &batch[v];
  }
  uint32_t rng = 0x91e62451u;
  for (int frame=0; frame<4096; ++frame) {
    float in[Count], out[Count];
    for (int v=0; v<Count; ++v) {
      if (frame % 29 == 0) {
        rng = rng * 1664525u + 1013904223u;
        const auto cv = uint8_t(64 + (rng >> 24) % 192);
        const auto resonance = uint8_t(rng >> 16);
        const auto mode = uint8_t((rng >> 8) % 4);
        const float vca = float((rng & 255) + 1) / 256.f;
        scalar[v].SetControls(cv, resonance, mode, vca);
        batch[v].SetControls(cv, resonance, mode, vca);
      }
      scalar[v].Tick();
      batch[v].Tick();
      rng = rng * 1664525u + 1013904223u;
      in[v] = float(std::bit_cast<int32_t>(rng)) * (2.04f / 2147483648.f);
    }
    for (int i=0; i<os; ++i) {
      if (card == af::CARD_SVF)
        af::VoiceFilter::ProcessSvfBatch<Count>(filters, in, out);
      else if (card == af::CARD_SMR4)
        af::VoiceFilter::ProcessFour<Count>(filters, in, out);
      else
        for (int v=0; v<Count; ++v) out[v] = filters[v]->Process(in[v]);
      for (int v=0; v<Count; ++v) {
        const float expected = scalar[v].Process(in[v]);
        const uint32_t bits = std::bit_cast<uint32_t>(out[v]);
        ++compared;
        if (!std::isfinite(expected) || !std::isfinite(out[v]) ||
            bits != std::bit_cast<uint32_t>(expected)) {
          std::printf("FAIL card=%d os=%d voices=%d frame=%d sample=%d lane=%d\n",
                      int(card), os, Count, frame, i, v);
          return false;
        }
        hash = (hash ^ bits) * 1099511628211ull;
      }
    }
  }
  return true;
}

int main() {
  uint64_t compared = 0, hash = 14695981039346656037ull;
  for (int os : {1,2,4})
    for (auto card : {af::CARD_SVF, af::CARD_4P, af::CARD_SMR4}) {
      if (!run<2>(card,os,hash,compared) || !run<3>(card,os,hash,compared) ||
          !run<4>(card,os,hash,compared))
        return 1;
      std::printf("PASS card=%d os=%d cumulative_hash=%016llx\n",int(card),os,
                  static_cast<unsigned long long>(hash));
    }
  std::printf("Portable filter parity: %llu exact finite samples; hash=%016llx\n",
              static_cast<unsigned long long>(compared),static_cast<unsigned long long>(hash));
  return 0;
}
