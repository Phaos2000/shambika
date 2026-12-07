#pragma once

#include "pair_inverse.h"
#include <immintrin.h>

namespace ambika_filters {

// Identical interpolation order to PairLimit; clamp all indices before
// gathering, including NaN and infinity. The caller dispatches AVX2 only
// after checking CPU/OS support. No FMA / fast-math contraction.
inline __m256 PairLimitAvx2(const float* table, __m256 x) {
  const auto b = [](float a) { return _mm256_set1_ps(a); };
  const auto a = _mm256_mul_ps(_mm256_andnot_ps(b(-0.f), x), b(256.f));
  const auto ordered = _mm256_cmp_ps(a, a, _CMP_ORD_Q);
  const auto bounded = _mm256_min_ps(a, b(float(kPairInvSize - 1)));
  const auto idx = _mm256_min_epi32(_mm256_cvttps_epi32(bounded),
                                   _mm256_set1_epi32(kPairInvSize - 2));
  const auto l = _mm256_i32gather_ps(table, idx, 4);
  const auto r = _mm256_i32gather_ps(table, _mm256_add_epi32(idx, _mm256_set1_epi32(1)), 4);
  auto y = _mm256_add_ps(l, _mm256_mul_ps(_mm256_sub_ps(bounded, _mm256_cvtepi32_ps(idx)),
                                         _mm256_sub_ps(r, l)));
  const auto inside = _mm256_cmp_ps(a, b(float(kPairInvSize - 1)), _CMP_LT_OQ);
  y = _mm256_blendv_ps(b(table[kPairInvSize - 1]), y, inside);
  return _mm256_or_ps(_mm256_and_ps(y, ordered), _mm256_and_ps(x, b(-0.f)));
}

// Continuous empirical 4P clamp. Keep the exact scalar arithmetic order:
// d / sqrt(1 + factor * q * q), with factor precomputed for the step.
inline __m256 Continuous4PClampAvx2(__m256 x, float factor) {
  const auto b = [](float a) { return _mm256_set1_ps(a); };
  const auto a = _mm256_andnot_ps(b(-0.f), x);
  const auto d = _mm256_sub_ps(a, b(4.3f));
  const auto q = _mm256_div_ps(d, b(0.70f));
  const auto denom = _mm256_sqrt_ps(_mm256_add_ps(b(1.f),
      _mm256_mul_ps(_mm256_mul_ps(b(factor), q), q)));
  auto y = _mm256_add_ps(b(4.3f), _mm256_div_ps(d, denom));
  y = _mm256_or_ps(_mm256_andnot_ps(b(-0.f), y), _mm256_and_ps(x, b(-0.f)));
  return _mm256_blendv_ps(y, x, _mm256_cmp_ps(a, b(4.3f), _CMP_LE_OQ));
}

}  // namespace ambika_filters
