#include "dsp_cpu.h"
#if defined(AMBIKA_HAVE_AVX2_BATCH) && defined(_MSC_VER)
#include <intrin.h>
#include <immintrin.h>
#elif defined(AMBIKA_HAVE_AVX2_BATCH) && defined(__APPLE__) && defined(__x86_64__)
#include <cpuid.h>
#endif
#if defined(__linux__) && defined(__aarch64__) && defined(AMBIKA_EXPERIMENTAL_ARM64_SMR4_NEON)
#include <sys/auxv.h>
#include <asm/hwcap.h>
#endif
namespace ambika {
namespace plugin {
#if defined(__linux__) && defined(__aarch64__)
// Initialized at module load, never by the render thread. Selects the shared
// SMR4 kernel only; this is not a claim that the entire AArch64 binary can
// execute on a machine lacking the toolchain's baseline SIMD instructions.
const bool kArm64Smr4NeonEnabled =
#if defined(AMBIKA_EXPERIMENTAL_ARM64_SMR4_NEON)
    (getauxval(AT_HWCAP) & HWCAP_ASIMD) != 0;
#else
    false;
#endif
bool DspArm64Smr4NeonEnabled() { return kArm64Smr4NeonEnabled; }
#endif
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
#elif defined(AMBIKA_HAVE_AVX2_BATCH) && defined(__APPLE__) && defined(__x86_64__)
  // Match the Windows CPU and OS guard without depending on Apple Clang's
  // compiler-runtime implementation of __builtin_cpu_supports.
  unsigned eax, ebx, ecx, edx;
  if (!__get_cpuid(1, &eax, &ebx, &ecx, &edx)) return false;
  constexpr unsigned kOsxsaveAvxFma = (1u << 27) | (1u << 28) | (1u << 12);
  if ((ecx & kOsxsaveAvxFma) != kOsxsaveAvxFma) return false;
  unsigned xcr0_low, xcr0_high;
  __asm__ volatile("xgetbv" : "=a"(xcr0_low), "=d"(xcr0_high) : "c"(0));
  if ((xcr0_low & 6u) != 6u) return false;
  if (!__get_cpuid_count(7, 0, &eax, &ebx, &ecx, &edx)) return false;
  return (ebx & (1u << 5)) != 0;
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
