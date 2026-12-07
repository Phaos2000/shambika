#include <utility>
#include "dsp_cpu.h"

#if defined(_M_AVX2) || defined(__AVX2__)
#include <immintrin.h>
#endif

namespace ambika {
namespace plugin {

#if defined(_M_AVX2) || defined(__AVX2__)
namespace {
template<bool stereo>
void ConvolveKernel(const float* a, const float* b, const float* left,
                    const float* right, int taps, float blend,
                    float* out, float* other_out) {
  const __m256 f8 = _mm256_set1_ps(blend);
  const __m128 f4 = _mm_set1_ps(blend);
  __m128 x = _mm_setzero_ps(), y = _mm_setzero_ps();
  int j = 0;
  // Compute eight products in parallel, but add both halves into the same
  // four accumulators in the original order. No FMA or reassociation.
  for (; j + 8 <= taps; j += 8) {
    const __m256 p = _mm256_loadu_ps(a + j);
    const __m256 w = _mm256_add_ps(p, _mm256_mul_ps(f8, _mm256_sub_ps(_mm256_loadu_ps(b + j), p)));
    const __m256 v = _mm256_mul_ps(_mm256_loadu_ps(left + j), w);
    x = _mm_add_ps(x, _mm256_castps256_ps128(v));
    x = _mm_add_ps(x, _mm256_extractf128_ps(v, 1));
    if constexpr (stereo) {
      const __m256 r = _mm256_mul_ps(_mm256_loadu_ps(right + j), w);
      y = _mm_add_ps(y, _mm256_castps256_ps128(r));
      y = _mm_add_ps(y, _mm256_extractf128_ps(r, 1));
    }
  }
  for (; j + 4 <= taps; j += 4) {
    const __m128 p = _mm_loadu_ps(a + j);
    const __m128 w = _mm_add_ps(p, _mm_mul_ps(f4, _mm_sub_ps(_mm_loadu_ps(b + j), p)));
    x = _mm_add_ps(x, _mm_mul_ps(_mm_loadu_ps(left + j), w));
    if constexpr (stereo) y = _mm_add_ps(y, _mm_mul_ps(_mm_loadu_ps(right + j), w));
  }
  alignas(16) float lanes[4];
  _mm_store_ps(lanes, x);
  float sum = (lanes[0] + lanes[1]) + (lanes[2] + lanes[3]);
  float second = 0.0f;
  if constexpr (stereo) {
    _mm_store_ps(lanes, y);
    second = (lanes[0] + lanes[1]) + (lanes[2] + lanes[3]);
  }
  for (; j < taps; ++j) {
    const float w = a[j] + blend * (b[j] - a[j]);
    sum += left[j] * w;
    if constexpr (stereo) second += right[j] * w;
  }
  *out = sum;
  if (other_out) *other_out = second;
}
}  // namespace
#endif

bool ConvolveAvx2(const float* a, const float* b, const float* left,
                  const float* right, int taps, float blend,
                  float* out, float* other_out) {
#if defined(_M_AVX2) || defined(__AVX2__)
  if (right) ConvolveKernel<true>(a,b,left,right,taps,blend,out,other_out);
  else ConvolveKernel<false>(a,b,left,right,taps,blend,out,other_out);
  return true;
#else
  // Never called: DspAvx2Enabled() returns false for this build.
  (void)a; (void)b; (void)left; (void)right; (void)taps; (void)blend;
  (void)out; (void)other_out;
  return false;
#endif
}

#if defined(_M_AVX2) || defined(__AVX2__)
// Consecutive outputs of one resampler: independent sums, interleaved so the
// add chains overlap. Per output and channel the operations and their order
// are exactly those of ConvolveKernel above (no FMA, no reassociation).
template<bool stereo, std::size_t... I>
static void ConvolveRunKernel(const float* const* a, const float* const* b, const float* blend,
                              const float* const* left, const float* const* right, int taps,
                              float* out, float* other_out, std::index_sequence<I...>) {
  constexpr int N = static_cast<int>(sizeof...(I));
  __m128 x[N], y[N];
  ((x[I] = _mm_setzero_ps(), y[I] = _mm_setzero_ps()), ...);
  const __m256 f8[N] = {_mm256_set1_ps(blend[I])...};
  const __m128 f4[N] = {_mm_set1_ps(blend[I])...};
  int j = 0;
  for (; j + 8 <= taps; j += 8) {
    auto step = [&](std::size_t k) {
      const __m256 p = _mm256_loadu_ps(a[k] + j);
      const __m256 w = _mm256_add_ps(p, _mm256_mul_ps(f8[k], _mm256_sub_ps(_mm256_loadu_ps(b[k] + j), p)));
      const __m256 v = _mm256_mul_ps(_mm256_loadu_ps(left[k] + j), w);
      x[k] = _mm_add_ps(x[k], _mm256_castps256_ps128(v));
      x[k] = _mm_add_ps(x[k], _mm256_extractf128_ps(v, 1));
      if constexpr (stereo) {
        const __m256 r = _mm256_mul_ps(_mm256_loadu_ps(right[k] + j), w);
        y[k] = _mm_add_ps(y[k], _mm256_castps256_ps128(r));
        y[k] = _mm_add_ps(y[k], _mm256_extractf128_ps(r, 1));
      }
    };
    (step(I), ...);
  }
  for (; j + 4 <= taps; j += 4) {
    auto step = [&](std::size_t k) {
      const __m128 p = _mm_loadu_ps(a[k] + j);
      const __m128 w = _mm_add_ps(p, _mm_mul_ps(f4[k], _mm_sub_ps(_mm_loadu_ps(b[k] + j), p)));
      x[k] = _mm_add_ps(x[k], _mm_mul_ps(_mm_loadu_ps(left[k] + j), w));
      if constexpr (stereo) y[k] = _mm_add_ps(y[k], _mm_mul_ps(_mm_loadu_ps(right[k] + j), w));
    };
    (step(I), ...);
  }
  for (int k = 0; k < N; ++k) {
    alignas(16) float lanes[4];
    _mm_store_ps(lanes, x[k]);
    float sum = (lanes[0] + lanes[1]) + (lanes[2] + lanes[3]);
    float second = 0.0f;
    if constexpr (stereo) {
      _mm_store_ps(lanes, y[k]);
      second = (lanes[0] + lanes[1]) + (lanes[2] + lanes[3]);
    }
    const float* ak = a[k]; const float* bk = b[k]; const float bl = blend[k];
    for (int t = j; t < taps; ++t) {
      const float w = ak[t] + bl * (bk[t] - ak[t]);
      sum += left[k][t] * w;
      if constexpr (stereo) second += right[k][t] * w;
    }
    out[k] = sum;
    if constexpr (stereo) other_out[k] = second;
  }
}
template<bool stereo>
static bool ConvolveRunDispatch(const float* const* a, const float* const* b, const float* blend,
                                const float* const* left, const float* const* right, int outputs,
                                int taps, float* out, float* other_out) {
  switch (outputs) {
    case 2: ConvolveRunKernel<stereo>(a,b,blend,left,right,taps,out,other_out,std::make_index_sequence<2>{}); return true;
    case 3: ConvolveRunKernel<stereo>(a,b,blend,left,right,taps,out,other_out,std::make_index_sequence<3>{}); return true;
    case 4: ConvolveRunKernel<stereo>(a,b,blend,left,right,taps,out,other_out,std::make_index_sequence<4>{}); return true;
    default: return false;
  }
}
#endif

bool ConvolveRunAvx2(const float* const* a, const float* const* b, const float* blend,
                     const float* const* left, const float* const* right, int outputs,
                     int taps, float* out, float* other_out) {
#if defined(_M_AVX2) || defined(__AVX2__)
  return right ? ConvolveRunDispatch<true>(a,b,blend,left,right,outputs,taps,out,other_out)
               : ConvolveRunDispatch<false>(a,b,blend,left,right,outputs,taps,out,other_out);
#else
  (void)a; (void)b; (void)blend; (void)left; (void)right; (void)outputs; (void)taps;
  (void)out; (void)other_out;
  return false;
#endif
}

#if defined(_M_AVX2) || defined(__AVX2__)
template<std::size_t... I>
static inline void GroupAccumulate8(__m128* sums, const float* const* inputs,
                                    int j, __m256 w, std::index_sequence<I...>) {
  auto step = [&](std::size_t c) {
    const __m256 v = _mm256_mul_ps(_mm256_loadu_ps(inputs[c]+j), w);
    sums[c] = _mm_add_ps(sums[c], _mm256_castps256_ps128(v));
    sums[c] = _mm_add_ps(sums[c], _mm256_extractf128_ps(v,1));
  };
  (step(I), ...);
}
template<std::size_t... I>
static inline void GroupAccumulate4(__m128* sums, const float* const* inputs,
                                    int j, __m128 w, std::index_sequence<I...>) {
  ((sums[I] = _mm_add_ps(sums[I], _mm_mul_ps(_mm_loadu_ps(inputs[I]+j),w))),...);
}
template<int Channels>
static inline void ConvolveTile(const float* weights, const float* const* inputs,
                                int taps, float* outputs) {
  __m128 sums[Channels];
  for(auto& s:sums) s=_mm_setzero_ps();
  int j=0;
  for(;j+8<=taps;j+=8)
    GroupAccumulate8(sums,inputs,j,_mm256_load_ps(weights+j),
                     std::make_index_sequence<Channels>{});
  for(;j+4<=taps;j+=4)
    GroupAccumulate4(sums,inputs,j,_mm_load_ps(weights+j),
                     std::make_index_sequence<Channels>{});
  for(int c=0;c<Channels;++c) {
    alignas(16) float lanes[4];
    _mm_store_ps(lanes,sums[c]);
    float s=(lanes[0]+lanes[1])+(lanes[2]+lanes[3]);
    for(int k=j;k<taps;++k) s+=inputs[c][k]*weights[k];
    outputs[c]=s;
  }
}
#endif

#if defined(AMBIKA_EXPERIMENTAL_FUSED_DIRECT_SRC) && (defined(_M_AVX2) || defined(__AVX2__))
#define AMBIKA_HAVE_FUSED_DIRECT_SRC
// A centered direct voice already shares one FIR between L and R. When all
// remaining unique channels fit in a tile, consume each interpolated weight
// immediately across those channels instead of writing and rereading it.
template<int Channels>
static bool ConvolveInterpolatedGroup(const float* a, const float* b, const float* const* inputs,
                                     int taps, float blend, float* outputs) {
  const auto indices = std::make_index_sequence<Channels>{};
  const __m256 blend8 = _mm256_set1_ps(blend);
  const __m128 blend4 = _mm_set1_ps(blend);
  __m128 sums[Channels];
  for (auto& sum : sums) sum = _mm_setzero_ps();
  int tap = 0;
  for (; tap + 8 <= taps; tap += 8) {
    const __m256 w0 = _mm256_loadu_ps(a + tap);
    const __m256 delta = _mm256_sub_ps(_mm256_loadu_ps(b + tap), w0);
    const __m256 w = _mm256_add_ps(w0, _mm256_mul_ps(blend8, delta));
    GroupAccumulate8(sums, inputs, tap, w, indices);
  }
  if (tap + 4 <= taps) {
    const __m128 w0 = _mm_loadu_ps(a + tap);
    const __m128 delta = _mm_sub_ps(_mm_loadu_ps(b + tap), w0);
    const __m128 w = _mm_add_ps(w0, _mm_mul_ps(blend4, delta));
    GroupAccumulate4(sums, inputs, tap, w, indices);
    tap += 4;
  }
  float tailWeights[3];
  for (int i = tap; i < taps; ++i) tailWeights[i - tap] = a[i] + blend * (b[i] - a[i]);
  for (int ch = 0; ch < Channels; ++ch) {
    alignas(16) float lanes[4];
    _mm_store_ps(lanes, sums[ch]);
    float value = (lanes[0] + lanes[1]) + (lanes[2] + lanes[3]);
    for (int i = tap; i < taps; ++i) value += inputs[ch][i] * tailWeights[i - tap];
    outputs[ch] = value;
  }
  return true;
}

// Keep the general case's 16-KiB scratch array out of the small-group frame.
#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static bool ConvolveStagedGroup(
#else
bool ConvolveGroupAvx2(
#endif
    const float* a, const float* b, const float* const* inputs,
    int channels, int taps, float blend, float* outputs) {
#if defined(_M_AVX2) || defined(__AVX2__)
  if (taps > 4096 || channels < 3) return false;
  alignas(32) float weights[4096];
  const __m256 f8 = _mm256_set1_ps(blend);
  const __m128 f4 = _mm_set1_ps(blend);
  int j=0;
  for (;j+8<=taps;j+=8) {
    const auto p=_mm256_loadu_ps(a+j);
    _mm256_store_ps(weights+j,_mm256_add_ps(p,_mm256_mul_ps(f8,_mm256_sub_ps(_mm256_loadu_ps(b+j),p))));
  }
  for (;j+4<=taps;j+=4) {
    const auto p=_mm_loadu_ps(a+j);
    _mm_store_ps(weights+j,_mm_add_ps(p,_mm_mul_ps(f4,_mm_sub_ps(_mm_loadu_ps(b+j),p))));
  }
  for (;j<taps;++j) weights[j]=a[j]+blend*(b[j]-a[j]);
  int c=0;
#if defined(AMBIKA_WIDE_TILES)
  // Wider tiles: fewer passes over the weights. Each channel keeps its own
  // accumulator and add order, so results are bit-identical to 4-wide tiles.
  for(;c+8<=channels;c+=8) ConvolveTile<8>(weights,inputs+c,taps,outputs+c);
  switch(channels-c) {
    case 7: ConvolveTile<7>(weights,inputs+c,taps,outputs+c); c=channels; break;
    case 6: ConvolveTile<6>(weights,inputs+c,taps,outputs+c); c=channels; break;
    case 5: ConvolveTile<5>(weights,inputs+c,taps,outputs+c); c=channels; break;
    default: break;
  }
#endif
  for(;c+4<=channels;c+=4) ConvolveTile<4>(weights,inputs+c,taps,outputs+c);
  switch(channels-c) {
    case 3: ConvolveTile<3>(weights,inputs+c,taps,outputs+c); break;
    case 2: ConvolveTile<2>(weights,inputs+c,taps,outputs+c); break;
    case 1: ConvolveTile<1>(weights,inputs+c,taps,outputs+c); break;
    default: break;
  }
  return true;
#else
  return false;
#endif
}

#if defined(AMBIKA_HAVE_FUSED_DIRECT_SRC)
bool ConvolveGroupAvx2(const float* a, const float* b, const float* const* inputs,
                       int channels, int taps, float blend, float* outputs) {
  if (taps > 4096) return false;
  switch (channels) {
    case 3: return ConvolveInterpolatedGroup<3>(a, b, inputs, taps, blend, outputs);
    case 4: return ConvolveInterpolatedGroup<4>(a, b, inputs, taps, blend, outputs);
    case 5: return ConvolveInterpolatedGroup<5>(a, b, inputs, taps, blend, outputs);
    case 6: return ConvolveInterpolatedGroup<6>(a, b, inputs, taps, blend, outputs);
    case 7: return ConvolveInterpolatedGroup<7>(a, b, inputs, taps, blend, outputs);
    case 8: return ConvolveInterpolatedGroup<8>(a, b, inputs, taps, blend, outputs);
    default: return ConvolveStagedGroup(a, b, inputs, channels, taps, blend, outputs);
  }
}
#endif

}  // namespace plugin
}  // namespace ambika