#pragma once
#include "svf_midpoint.h"
#include <immintrin.h>

namespace ambika_filters {
// Call only after the caller has verified every active lane is in domain.
// Packed rows are offsets in the common immutable table, not pointers.
inline __m256 SvfMidpointAvx2(const SvfMidpointTable& table, __m256 x,
                               __m256i rowOffset, __m256 mix) noexcept {
  const auto b = [](float v) { return _mm256_set1_ps(v); };
  const __m256 at = _mm256_mul_ps(_mm256_andnot_ps(b(-0.f), x), b(float(kSvfMidPerVolt)));
  const __m256i i = _mm256_min_epi32(_mm256_cvttps_epi32(at), _mm256_set1_epi32(kSvfMidColumns - 2));
  const __m256 t = _mm256_sub_ps(at, _mm256_cvtepi32_ps(i));
  const __m256i lo = _mm256_add_epi32(rowOffset, i);
  const __m256i hi = _mm256_add_epi32(lo, _mm256_set1_epi32(kSvfMidColumns));
  const __m256 a0 = _mm256_i32gather_ps(table.loss.data(), lo, 4);
  const __m256 a1 = _mm256_i32gather_ps(table.loss.data(), _mm256_add_epi32(lo, _mm256_set1_epi32(1)), 4);
  const __m256 b0 = _mm256_i32gather_ps(table.loss.data(), hi, 4);
  const __m256 b1 = _mm256_i32gather_ps(table.loss.data(), _mm256_add_epi32(hi, _mm256_set1_epi32(1)), 4);
  const __m256 a = _mm256_add_ps(a0, _mm256_mul_ps(t, _mm256_sub_ps(a1, a0)));
  const __m256 c = _mm256_add_ps(b0, _mm256_mul_ps(t, _mm256_sub_ps(b1, b0)));
  const __m256 loss = _mm256_add_ps(a, _mm256_mul_ps(mix, _mm256_sub_ps(c, a)));
  const __m256 signedLoss = _mm256_or_ps(_mm256_andnot_ps(b(-0.f), loss), _mm256_and_ps(x, b(-0.f)));
  return _mm256_sub_ps(x, signedLoss);
}
}  // namespace ambika_filters
