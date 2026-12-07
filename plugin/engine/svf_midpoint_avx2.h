#pragma once
#include "svf_midpoint.h"
#include <immintrin.h>

namespace ambika_filters {
#if defined(AMBIKA_EXPERIMENTAL_SVF_LOAD_LOOKUP)
// Load each adjacent float pair once, then transpose into SIMD lanes.
// The caller has clamped the voltage and row indices before this helper.
inline void SvfMidpointFourPairs(const float* table, const int* idx,
                                __m128& a, __m128& b) noexcept {
  const auto p0 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(table + idx[0]));
  const auto p1 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(table + idx[1]));
  const auto p2 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(table + idx[2]));
  const auto p3 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(table + idx[3]));
  const auto lo = _mm_castsi128_ps(_mm_unpacklo_epi64(p0, p1));
  const auto hi = _mm_castsi128_ps(_mm_unpacklo_epi64(p2, p3));
  a = _mm_shuffle_ps(lo, hi, _MM_SHUFFLE(2, 0, 2, 0));
  b = _mm_shuffle_ps(lo, hi, _MM_SHUFFLE(3, 1, 3, 1));
}
inline void SvfMidpointPairs(const float* table, const int* idx,
                             __m256& a, __m256& b) noexcept {
  __m128 a0, a1, b0, b1;
  SvfMidpointFourPairs(table, idx, a0, b0);
  SvfMidpointFourPairs(table, idx + 4, a1, b1);
  a = _mm256_insertf128_ps(_mm256_castps128_ps256(a0), a1, 1);
  b = _mm256_insertf128_ps(_mm256_castps128_ps256(b0), b1, 1);
}
#endif
#if defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
inline void SvfMidpointFourPointerPairs(const float* const* rows, const int* idx,
                                       __m128& a, __m128& b) noexcept {
  const auto p0 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(rows[0] + idx[0]));
  const auto p1 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(rows[1] + idx[1]));
  const auto p2 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(rows[2] + idx[2]));
  const auto p3 = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(rows[3] + idx[3]));
  const auto lo = _mm_castsi128_ps(_mm_unpacklo_epi64(p0, p1));
  const auto hi = _mm_castsi128_ps(_mm_unpacklo_epi64(p2, p3));
  a = _mm_shuffle_ps(lo, hi, _MM_SHUFFLE(2, 0, 2, 0));
  b = _mm_shuffle_ps(lo, hi, _MM_SHUFFLE(3, 1, 3, 1));
}
inline void SvfMidpointPointerPairs(const float* const* rows, const int* idx,
                                   __m256& a, __m256& b) noexcept {
  __m128 a0, a1, b0, b1;
  SvfMidpointFourPointerPairs(rows, idx, a0, b0);
  SvfMidpointFourPointerPairs(rows + 4, idx + 4, a1, b1);
  a = _mm256_insertf128_ps(_mm256_castps128_ps256(a0), a1, 1);
  b = _mm256_insertf128_ps(_mm256_castps128_ps256(b0), b1, 1);
}
// Every lane carries its own immutable row pointers. For combined lanes the
// upper row equals the lower row and mix is zero; moving lanes retain the
// original bilinear interpolation. All-combined groups avoid the second load.
inline __m256 SvfMidpointPointerAvx2(const float* const* lower,
                                    const float* const* upper, __m256 x,
                                    __m256 mix, bool allCombined) noexcept {
  const auto b = [](float v) { return _mm256_set1_ps(v); };
  const __m256 at = _mm256_mul_ps(_mm256_andnot_ps(b(-0.f), x), b(float(kSvfMidPerVolt)));
  const __m256i i = _mm256_min_epi32(_mm256_cvttps_epi32(at), _mm256_set1_epi32(kSvfMidColumns - 2));
  const __m256 t = _mm256_sub_ps(at, _mm256_cvtepi32_ps(i));
  alignas(32) int idx[8];
  _mm256_store_si256(reinterpret_cast<__m256i*>(idx), i);
  __m256 a0, a1;
  SvfMidpointPointerPairs(lower, idx, a0, a1);
  const __m256 a = _mm256_add_ps(a0, _mm256_mul_ps(t, _mm256_sub_ps(a1, a0)));
  __m256 loss = a;
  if (!allCombined) {
    __m256 b0, b1;
    SvfMidpointPointerPairs(upper, idx, b0, b1);
    const __m256 c = _mm256_add_ps(b0, _mm256_mul_ps(t, _mm256_sub_ps(b1, b0)));
    loss = _mm256_add_ps(a, _mm256_mul_ps(mix, _mm256_sub_ps(c, a)));
  }
  return _mm256_sub_ps(x, _mm256_or_ps(_mm256_andnot_ps(b(-0.f), loss),
                                      _mm256_and_ps(x, b(-0.f))));
}
#endif
// Call only after the caller has verified every active lane is in domain.
// Packed rows are offsets in the common immutable table, not pointers.
inline __m256 SvfMidpointAvx2(const SvfMidpointTable& table, __m256 x,
                               __m256i rowOffset, __m256 mix) noexcept {
  const auto b = [](float v) { return _mm256_set1_ps(v); };
  const __m256 at = _mm256_mul_ps(_mm256_andnot_ps(b(-0.f), x), b(float(kSvfMidPerVolt)));
  const __m256i i = _mm256_min_epi32(_mm256_cvttps_epi32(at), _mm256_set1_epi32(kSvfMidColumns - 2));
  const __m256 t = _mm256_sub_ps(at, _mm256_cvtepi32_ps(i));
  const __m256i lo = _mm256_add_epi32(rowOffset, i);
#if defined(AMBIKA_EXPERIMENTAL_SVF_LOAD_LOOKUP)
  alignas(32) int idx[8];
  _mm256_store_si256(reinterpret_cast<__m256i*>(idx), lo);
  __m256 a0, a1, b0, b1;
  SvfMidpointPairs(table.loss.data(), idx, a0, a1);
  SvfMidpointPairs(table.loss.data() + kSvfMidColumns, idx, b0, b1);
#else
  const __m256i hi = _mm256_add_epi32(lo, _mm256_set1_epi32(kSvfMidColumns));
  const __m256 a0 = _mm256_i32gather_ps(table.loss.data(), lo, 4);
  const __m256 a1 = _mm256_i32gather_ps(table.loss.data(), _mm256_add_epi32(lo, _mm256_set1_epi32(1)), 4);
  const __m256 b0 = _mm256_i32gather_ps(table.loss.data(), hi, 4);
  const __m256 b1 = _mm256_i32gather_ps(table.loss.data(), _mm256_add_epi32(hi, _mm256_set1_epi32(1)), 4);
#endif
  const __m256 a = _mm256_add_ps(a0, _mm256_mul_ps(t, _mm256_sub_ps(a1, a0)));
  const __m256 c = _mm256_add_ps(b0, _mm256_mul_ps(t, _mm256_sub_ps(b1, b0)));
  const __m256 loss = _mm256_add_ps(a, _mm256_mul_ps(mix, _mm256_sub_ps(c, a)));
  const __m256 signedLoss = _mm256_or_ps(_mm256_andnot_ps(b(-0.f), loss), _mm256_and_ps(x, b(-0.f)));
  return _mm256_sub_ps(x, signedLoss);
}
}  // namespace ambika_filters
