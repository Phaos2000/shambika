#pragma once

namespace ambika {
namespace plugin {

// The shared AVX2 dispatcher is evaluated once at module initialization (CPUID only).
bool DspAvx2Enabled();
#if defined(__linux__) && defined(__aarch64__)
extern const bool kArm64Smr4NeonEnabled;
bool DspArm64Smr4NeonEnabled();
#endif
#if defined(AMBIKA_SRC_TEST_HOOK)
bool DspDenseDirectTestEnabled();
void DspDenseDirectTestSet(bool enabled);
#endif
bool ConvolveGroupAvx2(const float* a, const float* b, const float* const* inputs, int channels, int taps, float blend, float* outputs);
// Up to four consecutive outputs (own kernel row and blend each), evaluated
// together. Each output's sums keep ConvolveAvx2's exact order; right may be null.
bool ConvolveRunAvx2(const float* const* a, const float* const* b, const float* blend,
                     const float* const* left, const float* const* right, int outputs,
                     int taps, float* out, float* other_out);
bool ConvolveAvx2(const float* a, const float* b, const float* left,
                  const float* right, int taps, float blend,
                  float* out, float* other_out);

}  // namespace plugin
}  // namespace ambika
