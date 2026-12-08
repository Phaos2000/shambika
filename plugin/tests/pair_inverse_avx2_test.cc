// AVX2 instructions live exclusively in this test translation unit.
// The portable caller checks the production CPU/OS dispatch first.
#if defined(__AVX2__) || defined(_M_AVX2)
#include "../engine/pair_limit_avx2.h"

void PairLimitVectorTest(const float* table, const float* input, float* output) {
  _mm256_storeu_ps(output, ambika_filters::PairLimitAvx2(table, _mm256_loadu_ps(input)));
}

void Continuous4PVectorTest(const float* input, float factor, float* output) {
  _mm256_storeu_ps(output, ambika_filters::Continuous4PClampAvx2(_mm256_loadu_ps(input), factor));
}
#endif
