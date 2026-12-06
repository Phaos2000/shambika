#pragma once

namespace ambika {
namespace plugin {

// The shared AVX2 dispatcher is evaluated once at module initialization (CPUID only).
bool DspAvx2Enabled();
// Probes the Mission decay runtime identity once (file I/O + hashing). Call from a
// non-realtime thread; Engine::Init does. Until it has run, the canonical path is used.
void DspPrepareRuntime();
// Realtime-safe: one relaxed atomic load.
bool DspMissionDecayEnabled();
// Plain-text record of the decision DspPrepareRuntime made (on/off and why).
// Not for the render thread's hot loop; read after Engine::Init.
const char* DspMissionDecayDecision();
#if defined(AMBIKA_DECAY_COUNT_HOOK)
void DspMissionDecayCountBlock();
unsigned long long DspMissionDecayBlocks();
#endif
#if defined(AMBIKA_LUT_TEST_HOOK)
bool DspMissionLutTestEnabled();
void DspMissionLutTestSet(bool);
#endif
#if defined(AMBIKA_DECAY_TEST_HOOK)
void DspMissionDecayTestForceScalar(bool value);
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
