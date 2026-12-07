#include "dsp_cpu.h"
#if defined(AMBIKA_HAVE_AVX2_BATCH) && defined(_MSC_VER)
#include <intrin.h>
#include <immintrin.h>
#endif
namespace ambika {
namespace plugin {
namespace {

bool DetectAvx2() {
#if defined(AMBIKA_HAVE_AVX2_BATCH) && defined(_MSC_VER)
  int regs[4];
  __cpuid(regs, 0);
  if (regs[0] < 7) return false;
  __cpuid(regs, 1);
  // Preserve the established AVX2/FMA runtime dispatch guard.
  constexpr int kOsxsaveAvxFma = (1 << 27) | (1 << 28) | (1 << 12);
  if ((regs[2] & kOsxsaveAvxFma) != kOsxsaveAvxFma || (_xgetbv(0) & 6) != 6)
    return false;
  __cpuidex(regs, 7, 0);
  return (regs[1] & (1 << 5)) != 0;
#elif defined(AMBIKA_HAVE_AVX2_BATCH) && defined(__x86_64__)
  // The compiler runtime includes OS support for saving YMM state in its
  // AVX feature bits. This query uses the baseline x86-64 instruction set.
  __builtin_cpu_init();
  return __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
#else
  return false;
#endif
}

// CPUID only (no I/O): evaluated once during module initialization, never on
// the render thread.
const bool kAvx2BatchEnabled = DetectAvx2();

#if defined(AMBIKA_SRC_TEST_HOOK)
bool gDenseDirectEnabled = true;
#endif
}  // namespace

bool DspAvx2Enabled() { return kAvx2BatchEnabled; }
#if defined(AMBIKA_SRC_TEST_HOOK)
bool DspDenseDirectTestEnabled() { return gDenseDirectEnabled; }
void DspDenseDirectTestSet(bool enabled) { gDenseDirectEnabled = enabled; }
#endif
}  // namespace plugin
}  // namespace ambika
