// Experimental SVF solver qualification. The render matrix is also useful
// with the experiment disabled: unchanged cards and default builds must
// preserve their original hashes. No timing measurements in this test.
#include "ambika_filters.h"
#include "dsp_cpu.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <limits>

namespace af = ambika_filters;
constexpr double native = 20000000.0 / 510.0;
static bool exact(float a, float b) {
  return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b);
}

#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT)
static double independentInverse(double x, double scale) {
  const double target = std::abs(x);
  double lo = 0, hi = std::min(target, 8.0);
  for (int k = 0; k < 42; ++k) {
    const double v = (lo + hi) * .5;
    const double at = v * 256;
    const int i = std::min(static_cast<int>(at), af::kPairLawIvSize - 2);
    const double current = af::kPairLawIv[i] +
        (at - i) * (af::kPairLawIv[i + 1] - af::kPairLawIv[i]);
    if (v + scale * current < target) lo = v; else hi = v;
  }
  return std::copysign((lo + hi) * .5, x);
}
static bool domain() {
  uint64_t count = 0, fallbackCount = 0;
  double worst = 0, worstFallback = 0;
#if defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
  double worstCombined = 0, worstCombinedReference = 0;
#endif
  for (double rate : {313600.0, 8 * native, 400123.0}) {
    const auto table = af::SharedSvfMidpoint(rate);
    if (!table || table != af::SharedSvfMidpoint(rate)) return false;
    af::SvfMidpointLookup lookup;
    for (int row = 0; row < 36; ++row) {
      const float d = float(0.996 + (1.549 - 0.996) * row / 35);
      lookup.configure(d, rate);
      if (lookup.rowOffset < 0) return false;
#if defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
      af::SvfMidpointLookup combined;
      combined.configure(d, rate, table.get());
      if (!combined.combinedValid) return false;
#endif
      const double scale = 0.5 / (double(d) * rate * 220e-12);
      for (int i = -3072; i <= 3072; ++i) {
        const float x = i / 256.f;
        const float y = lookup.solve(table.get(), x);
        const double ref = independentInverse(x, scale);
        if (!std::isfinite(y)) return false;
        worst = std::max(worst, std::abs(y - ref));
#if defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
        const float z = combined.solve(table.get(), x);
        if (!std::isfinite(z)) return false;
        worstCombined = std::max(worstCombined, std::abs(double(z) - y));
        worstCombinedReference = std::max(worstCombinedReference, std::abs(z - ref));
#endif
        ++count;
      }
    }
    for (float d : {0.95f, 1.1f, 1.65f, 4.f}) {
      lookup.configure(d, rate);
      const double scale = 0.5 / (double(d) * rate * 220e-12);
      for (float x : {-100.f,-16.f,-12.001f,-.1f,0.f,.1f,12.001f,16.f,100.f}) {
        if (lookup.rowOffset >= 0 && std::abs(x) <= 12.f) continue;
        const float y = lookup.solve(table.get(), x);
        const double ref = independentInverse(x, scale);
        if (!std::isfinite(y)) return false;
        worstFallback = std::max(worstFallback, std::abs(y - ref));
        ++fallbackCount;
      }
      if (!std::isfinite(lookup.solve(table.get(), std::numeric_limits<float>::infinity())) ||
          !std::isfinite(lookup.solve(table.get(), std::numeric_limits<float>::quiet_NaN())))
        return false;
    }
  }
  std::printf("DOMAIN %llu probes, max %.9g V; fallback %llu probes, max %.9g V\n",
      static_cast<unsigned long long>(count), worst,
      static_cast<unsigned long long>(fallbackCount), worstFallback);
#if defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
  std::printf("COMBINED %llu probes, max difference %.9g V; reference error %.9g V\n",
      static_cast<unsigned long long>(count), worstCombined, worstCombinedReference);
  if (worstCombined > 0.000002 || worstCombinedReference >= 0.0001) return false;
#endif
  return worst < 0.0001 && worstFallback < 0.000001;
}
#endif

template<int Count>
bool render(af::Card card, int os, bool useAvx, uint64_t& comparisons,
            bool transitions = false) {
  std::array<af::VoiceFilter,6> scalar, sse, avx;
  af::VoiceFilter* a[6], *b[6];
  for (int j = 0; j < 6; ++j) {
    scalar[j].Init(native * os, native, 2);
    scalar[j].SetCard(card);
    scalar[j].SetTwoPole((j & 1) != 0);
    scalar[j].SetTunedWhistle((j & 2) != 0);
    sse[j] = scalar[j]; avx[j] = scalar[j];
    a[j] = &avx[j]; b[j] = &sse[j];
  }
  for (int j=Count; j<6; ++j) { a[j]=a[0]; b[j]=b[0]; }
  uint32_t rng = 1234567;
  uint64_t hash = 14695981039346656037ull;
  double energy = 0;
  unsigned allReady = 0, noneReady = 0, mixedReady = 0;
  for (int n=0; n<4096; ++n) {
    float input[6]={}, vec[6*4]={};
    for (int j=0;j<Count;++j) {
      if (transitions) {
        // Independently move voices, then settle, then move the whole group.
        if (n == 0 || (n == 512 && j % 2 == 0) ||
            (n == 1024 && j % 2 != 0) || n == 2048 || n == 3072) {
          const auto cv = uint8_t(n == 0 ? 144 + 8*j : n == 2048 ? 80 + 7*j : 220 - 5*j);
          const auto r = uint8_t(n == 0 ? 128 + 9*j : n == 2048 ? 245 - 5*j : 180 + 3*j);
          for (auto* f : {&scalar[j], &sse[j], &avx[j]})
            f->SetControls(cv, r, uint8_t(j%3), 1.f);
        }
      } else if (n % 37 == 0) {
        rng=rng*1664525u+1013904223u;
        const auto cv=uint8_t(64+(rng>>24)%192), r=uint8_t(rng>>16);
        const auto mode=uint8_t((rng>>8)%4);
        const float vca=float((rng&255)+1)/256.f;
        for(auto* f:{&scalar[j],&sse[j],&avx[j]}) f->SetControls(cv,r,mode,vca);
      }
      scalar[j].Tick();sse[j].Tick();avx[j].Tick();
      rng=rng*1664525u+1013904223u;
      input[j]=float(std::bit_cast<int32_t>(rng))*(2.04f/2147483648.f);
    }
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT) && defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
    if (transitions) {
      int ready = 0;
      for (int j=0;j<Count;++j) {
        const bool r = scalar[j].MidpointRowReadyForTest();
        if (r != sse[j].MidpointRowReadyForTest() || r != avx[j].MidpointRowReadyForTest())
          return false;
        ready += r;
      }
      if (ready == Count) ++allReady;
      else if (ready == 0) ++noneReady;
      else ++mixedReady;
    }
#endif
    bool ran=false;
    if(useAvx) {
      ran=card==af::CARD_SVF?af::VoiceFilter::ProcessSvfSix<Count>(a,input,vec,os,os,af::ZenerClamp):
          card==af::CARD_4P?af::VoiceFilter::Process4PSix<Count>(a,input,vec,os,os):
                            af::VoiceFilter::ProcessSix<Count>(a,input,vec,os,os);
      if(!ran) {std::printf("Unexpected AVX2 fallback card=%d os=%d count=%d\n",int(card),os,Count);return false;}
    }
    for(int i=0;i<os;++i) {
      float out[6]={};
      if constexpr(Count<=4) {
        if(card==af::CARD_SVF)af::VoiceFilter::ProcessSvfBatch<Count>(b,input,out);
        else if(card==af::CARD_SMR4)af::VoiceFilter::ProcessFour<Count>(b,input,out);
        else for(int j=0;j<Count;++j)out[j]=sse[j].Process(input[j]);
      }
      for(int j=0;j<Count;++j) {
        const float expected=scalar[j].Process(input[j]);
        if(!std::isfinite(expected)) return false;
        if constexpr(Count<=4) {
          ++comparisons;
          if(!exact(expected,out[j])) {
            std::printf("SSE mismatch card=%d os=%d count=%d frame=%d sample=%d lane=%d %.9g %.9g\n",
                int(card),os,Count,n,i,j,expected,out[j]);return false;
          }
        }
        if(ran) {
          ++comparisons;
          if(!exact(expected,vec[i*6+j])) {
            std::printf("AVX2 mismatch card=%d os=%d count=%d frame=%d sample=%d lane=%d %.9g %.9g\n",
                int(card),os,Count,n,i,j,expected,vec[i*6+j]);return false;
          }
        }
        energy+=double(expected)*expected;
        hash=(hash^std::bit_cast<uint32_t>(expected))*1099511628211ull;
      }
    }
  }
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT) && defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
  if (transitions && af::PairLawEnabled()) {
    std::printf("ROW COVERAGE all=%u none=%u mixed=%u\n",allReady,noneReady,mixedReady);
    if (!allReady || !noneReady || !mixedReady) return false;
  }
#endif
  std::printf("%s card=%d os=%d voices=%d hash=%016llx\n",transitions?"TRANSITION":"RENDER",int(card),os,Count,
              static_cast<unsigned long long>(hash));
  return energy>0 && std::isfinite(energy);
}
int main() {
#if defined(AMBIKA_EXPERIMENTAL_SVF_MIDPOINT)
  if(!domain()) {std::puts("FAIL midpoint domain");return 1;}
#endif
  const bool avx=ambika::plugin::DspAvx2Enabled();
  std::printf("AVX2 %d\n",int(avx));
  uint64_t comparisons=0;
  for(int os:{1,2,4})for(auto card:{af::CARD_SVF,af::CARD_4P,af::CARD_SMR4}) {
    if(!render<2>(card,os,avx,comparisons)||!render<3>(card,os,avx,comparisons)||
       !render<4>(card,os,avx,comparisons)||!render<5>(card,os,avx,comparisons)||
       !render<6>(card,os,avx,comparisons))return 1;
  }
  for(int os:{2,4}) {
    if(!render<2>(af::CARD_SVF,os,avx,comparisons,true) ||
       !render<3>(af::CARD_SVF,os,avx,comparisons,true) ||
       !render<4>(af::CARD_SVF,os,avx,comparisons,true) ||
       !render<5>(af::CARD_SVF,os,avx,comparisons,true) ||
       !render<6>(af::CARD_SVF,os,avx,comparisons,true))return 1;
  }
  std::printf("PASS %llu exact finite scalar/SIMD comparisons\n",static_cast<unsigned long long>(comparisons));
  return 0;
}
