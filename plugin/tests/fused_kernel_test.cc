// Modified 2026 by Phaos: new file, part of Shambika.
// The fused multiply-add copies of the AVX2 SMR4 and 4P ladder kernels must
// match their unfused (scalar-exact) copies to float rounding level. Runs the
// two copies side by side on the same input and states; fails on a sample
// that differs by more than kTolerance, or on a dispatch miss.
#include "ambika_filters.h"
#include "dsp_cpu.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
namespace af = ambika_filters;
constexpr double native = 20000000.0 / 510.0;
// Resonant ladders carry a rounding difference forward, so it grows to about
// 1e-4 V (-86 dB re the 2 V DAC swing) over the run; a real fault is volts.
constexpr double kTolerance = 5e-4;

template<bool four_pole>
bool Run(int os, double& worst, uint64_t& compared) {
  std::array<af::VoiceFilter, 6> fused, plain;
  af::VoiceFilter *pf[6], *pp[6];
  for (int j = 0; j < 6; ++j) {
    fused[j].Init(native * os, native, 2);
    fused[j].SetCard(four_pole ? af::CARD_4P : af::CARD_SMR4);
    if (!four_pole) fused[j].SetTwoPole(j % 2 != 0);
    fused[j].SetControls(uint8_t(96 + j * 24), uint8_t(40 + j * 16), 0, 1.f);
    for (int i = 0; i < 4096; ++i) fused[j].Tick();
    plain[j] = fused[j];
    pf[j] = &fused[j];
    pp[j] = &plain[j];
  }
  uint32_t rng = 7654321;
  float phase[6] = {};
  for (int b = 0; b < 2048; ++b) {
    float in[16 * 6], a[16 * 4 * 6], c[16 * 4 * 6];
    if (b % 97 == 0)
      for (int j = 0; j < 6; ++j) {
        const auto cv = uint8_t(48 + (b + j * 29) % 200), r = uint8_t((b + j * 41) % 200);
        fused[j].SetControls(cv, r, 0, 1.f);
        plain[j].SetControls(cv, r, 0, 1.f);
        for (int i = 0; i < 64; ++i) { fused[j].Tick(); plain[j].Tick(); }
      }
    for (int i = 0; i < 16; ++i)
      for (int j = 0; j < 6; ++j) {
        // Sawtooth DAC levels with a little noise, as the voice card feeds them.
        phase[j] += 0.004f * (j + 1);
        if (phase[j] >= 1.f) phase[j] -= 1.f;
        rng = rng * 1664525u + 1013904223u;
        in[i * 6 + j] = 2.04f * (phase[j] - 0.5f) +
                        float(std::bit_cast<int32_t>(rng)) * (0.01f / 2147483648.f);
      }
    af::SetFusedKernels(true);
    const bool ranF = four_pole ? af::VoiceFilter::Process4PSix<6>(pf, in, a, 16 * os, os)
                                : af::VoiceFilter::ProcessSix<6>(pf, in, a, 16 * os, os);
    af::SetFusedKernels(false);
    const bool ranP = four_pole ? af::VoiceFilter::Process4PSix<6>(pp, in, c, 16 * os, os)
                                : af::VoiceFilter::ProcessSix<6>(pp, in, c, 16 * os, os);
    if (!ranF || !ranP) { std::printf("dispatch miss card=%s\n", four_pole ? "4P" : "SMR4"); return false; }
    for (int n = 0; n < 16 * os * 6; ++n) {
      const double d = std::fabs(double(a[n]) - c[n]);
      if (!std::isfinite(a[n]) || d > kTolerance) {
        std::printf("FAIL card=%s os=%d block=%d index=%d fused=%.9g plain=%.9g\n",
                    four_pole ? "4P" : "SMR4", os, b, n, a[n], c[n]);
        return false;
      }
      if (d > worst) worst = d;
      ++compared;
    }
  }
  return true;
}

int main() {
  if (!ambika::plugin::DspAvx2Enabled()) { std::printf("SKIP: no AVX2\n"); return 0; }
  af::SetFusedKernels(true);
  if (!af::FusedKernels()) { std::printf("SKIP: build has no fused kernels\n"); return 0; }
  double worst = 0;
  uint64_t compared = 0;
  for (int os : {1, 2, 4})
    if (!Run<false>(os, worst, compared) || !Run<true>(os, worst, compared)) return 1;
  std::printf("PASS %llu samples, largest fused/unfused difference %.3g V\n",
              static_cast<unsigned long long>(compared), worst);
  return 0;
}
