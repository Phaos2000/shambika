#include "dsp_cpu.h"
#if defined(AMBIKA_OWN_EXP)
#include "ambika_exp.h"
#endif
#include <atomic>
#if defined(AMBIKA_HAVE_AVX2_BATCH)
#include <intrin.h>
#include <immintrin.h>
#if !defined(AMBIKA_OWN_EXP) && !defined(AMBIKA_NO_MISSION_DECAY)
#include "mission_decay_runtime_identity.h"
#endif
#endif
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace ambika {
namespace plugin {
namespace {

bool DetectAvx2() {
#if defined(AMBIKA_HAVE_AVX2_BATCH)
  int regs[4];
  __cpuid(regs, 0);
  if (regs[0] < 7) return false;
  __cpuid(regs, 1);
  // OSXSAVE + AVX, plus FMA: mission_decay_pair.h uses FMA intrinsics.
  constexpr int kOsxsaveAvxFma = (1 << 27) | (1 << 28) | (1 << 12);
  if ((regs[2] & kOsxsaveAvxFma) != kOsxsaveAvxFma || (_xgetbv(0) & 6) != 6)
    return false;
  __cpuidex(regs, 7, 0);
  return (regs[1] & (1 << 5)) != 0;
#else
  return false;
#endif
}

// CPUID only (no I/O): evaluated once during module initialization, never on
// the render thread.
const bool kAvx2BatchEnabled = DetectAvx2();

// Mission decay fast path state. 0 = not probed yet (canonical std::exp path),
// 1 = verified runtime, fast path allowed, 2 = probed and refused.
// The probe (file read + SHA-256 of ucrtbase.dll) runs from DspPrepareRuntime,
// which Engine::Init calls on a non-realtime thread. The render thread only
// loads this atomic. It is never run from a static initializer, so nothing
// here executes under the loader lock.
std::atomic<int> gMissionDecayState{0};
// Why the state above was chosen; written once by DspPrepareRuntime before the state is published.
std::atomic<const char*> gMissionDecayDecision{"not probed yet: scalar decay path"};
#if defined(AMBIKA_DECAY_COUNT_HOOK)
std::atomic<unsigned long long> gMissionDecayBlocks{0};
#endif
#if defined(AMBIKA_DECAY_TEST_HOOK)
#if defined(_WIN32) && defined(AMBIKA_HAVE_AVX2_BATCH)
bool gForceScalarDecay = GetEnvironmentVariableW(L"AMBIKA_DECAY_TEST_FORCE_SCALAR", nullptr, 0) != 0;
#else
bool gForceScalarDecay = false;
#endif
#endif

#if defined(AMBIKA_SRC_TEST_HOOK)
bool gDenseDirectEnabled = true;
#endif
}  // namespace

bool DspAvx2Enabled() { return kAvx2BatchEnabled; }
void DspPrepareRuntime() {
#if defined(AMBIKA_HAVE_AVX2_BATCH)
  if (gMissionDecayState.load(std::memory_order_acquire) != 0) return;
#if defined(AMBIKA_NO_MISSION_DECAY)
  // Build option: the mission decay fast path is excluded; always refuse it.
  const bool ok = false;
  const char* why = "off: built with AMBIKA_NO_MISSION_DECAY; scalar decay path";
#elif defined(AMBIKA_OWN_EXP)
  // The fast path and the scalar fallback both reproduce ambika_exp::ExpF, the
  // bundled copy of the ucrtbase expf algorithm, so the only requirement is the
  // instruction set. CPUID is re-run here, outside any static initializer, and
  // ExpF re-reads which ucrtbase path (FMA3 or not) it must mirror.
  const bool ok = DetectAvx2();
  const bool fma3 = ambika_exp::RefreshCrtMode() != 0;
  const char* why = ok ? (fma3 ? "on: AVX2+FMA present; vector decay path, bundled ExpF (ucrt FMA3 form)"
                               : "on: AVX2+FMA present; vector decay path, bundled ExpF (ucrt non-FMA form)")
                       : (fma3 ? "off: no AVX2+FMA; scalar decay path, bundled ExpF (ucrt FMA3 form)"
                               : "off: no AVX2+FMA; scalar decay path, bundled ExpF (ucrt non-FMA form)");
#else
  const bool ok = kAvx2BatchEnabled && mission_decay_identity::DetectRuntime();
  const char* why = ok ? "on: tested CPU and ucrtbase.dll recognised; vector decay path"
                       : "off: runtime identity not recognised; scalar std::exp decay path";
#endif
  int expected = 0;
  if (gMissionDecayState.compare_exchange_strong(expected, ok ? 1 : 2, std::memory_order_acq_rel)) {
    gMissionDecayDecision.store(why, std::memory_order_release);
#if defined(_WIN32)
    OutputDebugStringA("Ambika mission decay: ");
    OutputDebugStringA(why);
    OutputDebugStringA("\n");
#endif
  }
#else
  gMissionDecayDecision.store("off: built without AVX2 batch support; scalar decay path", std::memory_order_release);
#endif
}
const char* DspMissionDecayDecision() { return gMissionDecayDecision.load(std::memory_order_acquire); }
bool DspMissionDecayEnabled() {
#if defined(AMBIKA_DECAY_TEST_HOOK)
  if (gForceScalarDecay) return false;
#endif
  return gMissionDecayState.load(std::memory_order_relaxed) == 1;
}
#if defined(AMBIKA_DECAY_COUNT_HOOK)
void DspMissionDecayCountBlock() { gMissionDecayBlocks.fetch_add(1, std::memory_order_relaxed); }
unsigned long long DspMissionDecayBlocks() { return gMissionDecayBlocks.load(std::memory_order_relaxed); }
#endif
#if defined(AMBIKA_DECAY_TEST_HOOK)
void DspMissionDecayTestForceScalar(bool value) { gForceScalarDecay = value; }
#endif

#if defined(AMBIKA_SRC_TEST_HOOK)
bool DspDenseDirectTestEnabled() { return gDenseDirectEnabled; }
void DspDenseDirectTestSet(bool enabled) { gDenseDirectEnabled = enabled; }
#endif
#if defined(AMBIKA_LUT_TEST_HOOK)
namespace { bool gLutEnabled=true; }
bool DspMissionLutTestEnabled(){return gLutEnabled;}
void DspMissionLutTestSet(bool value){gLutEnabled=value;}
#endif
}  // namespace plugin
}  // namespace ambika
