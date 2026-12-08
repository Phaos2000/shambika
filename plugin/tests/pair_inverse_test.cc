#include "../engine/pair_inverse.h"

#include <algorithm>
#include <atomic>
#include <bit>
#include <cfenv>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <thread>
#include <vector>
#if defined(AMBIKA_PAIR_TEST_RUNTIME_AVX2)
#include "../engine/dsp_cpu.h"
#endif
#if defined(AMBIKA_PAIR_TEST_RUNTIME_AVX2) && (defined(__x86_64__) || defined(_M_X64))
#define AMBIKA_PAIR_TEST_RUNTIME_AVX2_X86 1
void PairLimitVectorTest(const float* table, const float* input, float* output);
void Continuous4PVectorTest(const float* input, float factor, float* output);
#elif defined(__AVX2__) || defined(_M_AVX2)
#include "../engine/pair_limit_avx2.h"
static void PairLimitVectorTest(const float* table, const float* input, float* output) {
  _mm256_storeu_ps(output, ambika_filters::PairLimitAvx2(table, _mm256_loadu_ps(input)));
}
static void Continuous4PVectorTest(const float* input, float factor, float* output) {
  _mm256_storeu_ps(output, ambika_filters::Continuous4PClampAvx2(_mm256_loadu_ps(input), factor));
}
#endif

namespace af = ambika_filters;

static unsigned failures = 0;
static void check(bool ok, const char* what) {
  if (!ok) { ++failures; std::printf("FAIL: %s\n", what); }
}

static bool matches(const af::PairInverseTable& table, double kappa) {
  // Independently invert the monotonic transformed diode I/V grid.
  std::array<double, af::kPairLawIvSize> transformed {};
  for (int j = 0; j < af::kPairLawIvSize; ++j)
    transformed[j] = j / 256.0 + kappa * af::kPairLawIv[j];
  for (int i = 0; i < af::kPairInvSize; ++i) {
    const double x = i / 256.0;
    auto upper = std::lower_bound(transformed.begin() + 1, transformed.end(), x);
    double value;
    if (upper == transformed.end()) value = (af::kPairLawIvSize - 1) / 256.0;
    else {
      const auto j = upper - transformed.begin() - 1;
      const double a = transformed[j], b = transformed[j+1];
      value = (j + (x - a) / (b - a)) / 256.0;
    }
    if (std::bit_cast<uint32_t>(table[i]) != std::bit_cast<uint32_t>(float(value)))
      return false;
  }
  return true;
}

int main() {
  // Hold more distinct rates than the old lifetime cache could accommodate.
  std::vector<af::PairInverseOwner> retained;
  for (int i = 0; i < 48; ++i) {
    const double kappa = 1.0 / ((313600.0 + i * 7123.0) * 220e-12);
    auto table = af::PairInverse(kappa);
    check(table && matches(*table, kappa), "all retained rate tables match reference");
    retained.push_back(std::move(table));
  }
  check(af::PairInverse(1.0 / (313600.0 * 220e-12)) == retained[0],
        "in-use cached table is reused");
  for (int i = 0; i < 48; ++i) {
    const double kappa = 1.0 / ((313600.0 + i * 7123.0) * 220e-12);
    check(retained[i] && matches(*retained[i], kappa), "cache pressure preserves live owners");
  }
  retained.clear();

  std::atomic<bool> ok {true};
  std::vector<std::thread> threads;
  for (int worker = 0; worker < 4; ++worker)
    threads.emplace_back([&, worker] {
      for (int i = 0; i < 32; ++i) {
        const double kappa = 1.0 / ((400000.0 + (worker * 32 + i) * 1234.0) * 220e-12);
        auto table = af::PairInverse(kappa);
        if (!table || !matches(*table, kappa)) ok.store(false, std::memory_order_relaxed);
      }
    });
  for (auto& thread : threads) thread.join();
  check(ok.load(), "concurrent cache allocation/eviction matches reference");
  std::printf("Pair inverse: %d complete table checks (%d cells)\n", 224, 224 * af::kPairInvSize);

  // A host may prepare different instances with different rounding modes.
  // Reusing the first table for all modes makes initialization order matter.
  const int savedRounding = std::fegetround();
  unsigned roundingChecks = 0;
  if (savedRounding != -1) {
    const double kappa = 14500.123456;
    std::array<af::PairInverseOwner, 4> modeOwners;
    unsigned modes = 0;
    for (int mode : {FE_TONEAREST, FE_UPWARD, FE_DOWNWARD, FE_TOWARDZERO}) {
      if (std::fesetround(mode) != 0) continue;
      af::PairInverseTable direct{};
      af::BuildPairInverse(direct, kappa);
      auto table = af::PairInverse(kappa);
      check(table != nullptr && af::PairInverse(kappa) == table,
            "same floating-point environment reuses inverse table");
      bool exact = table != nullptr;
      if (table) {
        for (int i = 0; i < af::kPairInvSize; ++i) {
          exact &= std::bit_cast<uint32_t>(direct[i]) ==
                   std::bit_cast<uint32_t>((*table)[i]);
          ++roundingChecks;
        }
      }
      check(exact, "inverse cache matches direct build in each rounding mode");
      for (unsigned n = 0; n < modes; ++n)
        check(table != modeOwners[n], "distinct rounding modes have distinct cache keys");
      modeOwners[modes++] = std::move(table);
    }
    check(std::fesetround(savedRounding) == 0, "restore test floating-point environment");
    std::printf("Pair inverse rounding environments: %u modes, %u cells\n", modes, roundingChecks);
  }

#if defined(AMBIKA_PAIR_TEST_RUNTIME_AVX2) && !defined(AMBIKA_PAIR_TEST_RUNTIME_AVX2_X86)
  check(!ambika::plugin::DspAvx2Enabled(), "non-x86 slice must not enable AVX2");
  std::printf("AVX2 pair/clamp tests skipped: non-x86 slice\n");
#endif
#if defined(AMBIKA_PAIR_TEST_RUNTIME_AVX2_X86) || defined(__AVX2__) || defined(_M_AVX2)
#if defined(AMBIKA_PAIR_TEST_RUNTIME_AVX2_X86)
  // The caller remains baseline ISA; only the vector wrappers use AVX2.
  if (!ambika::plugin::DspAvx2Enabled()) {
    std::printf("AVX2 pair/clamp tests skipped: CPU/OS dispatch not supported\n");
    std::printf("%u failures\n", failures);
    return failures ? 1 : 0;
  }
#endif
  // Standalone explicitly AVX2-compiled executables still require AVX2.
  uint32_t rng = 1;
  size_t comparisons = 0, mismatches = 0;
  for (int rate = 0; rate < 8; ++rate) {
    auto table = af::PairInverse(1.0 / ((313600.0 + rate * 39200.0) * 220e-12));
    for (float range : {0.1f, 2.0f, 5.0f, 16.0f}) {
      for (int i = 0; i < 16384; ++i) {
        alignas(32) float x[8], y[8];
        for (float& sample : x) {
          rng = rng * 1664525u + 1013904223u;
          sample = float(std::bit_cast<int32_t>(rng)) * (range / 2147483648.0f);
        }
        if (i == 0) {
          x[0] = 0.f; x[1] = -0.f; x[2] = 12.f; x[3] = -12.f;
          x[4] = std::numeric_limits<float>::infinity(); x[5] = -x[4];
          x[6] = std::numeric_limits<float>::quiet_NaN(); x[7] = -x[6];
        }
        if (i == 1) {
          x[0] = std::numeric_limits<float>::max(); x[1] = -x[0];
          x[2] = std::numeric_limits<float>::denorm_min(); x[3] = -x[2];
          x[4] = std::nextafter(12.f, 0.f); x[5] = -x[4];
          x[6] = std::nextafter(12.f, 16.f); x[7] = -x[6];
        }
        PairLimitVectorTest(table->data(), x, y);
        for (int lane = 0; lane < 8; ++lane) {
          ++comparisons;
          mismatches += std::bit_cast<uint32_t>(y[lane]) !=
                        std::bit_cast<uint32_t>(af::PairLimit(table->data(), x[lane]));
        }
      }
    }
  }
  std::printf("AVX2 pair interpolation: %zu comparisons, %zu mismatches\n", comparisons, mismatches);
  check(mismatches == 0, "AVX2 exact scalar interpolation");

  size_t clampChecks = 0, clampMismatch = 0;
  for (float step : {1.f/313600.f, 1.f/627200.f, 1.f/940800.f, 1.f/400123.f}) {
    const float factor = (2.f/3.f) * (step*313600.f);
    for (float range : {4.3f, 4.5f, 6.5f, 12.f}) {
      for (int i = 0; i < 32768; ++i) {
        alignas(32) float x[8], y[8];
        for (float& sample : x) {
          rng = rng * 1664525u + 1013904223u;
          sample = float(std::bit_cast<int32_t>(rng)) * (range / 2147483648.f);
        }
        if (i == 0) {
          x[0] = 0.f; x[1] = -0.f; x[2] = 4.3f; x[3] = -4.3f;
          x[4] = std::nextafter(4.3f, 100.f); x[5] = -x[4];
          x[6] = 6.5f; x[7] = -6.5f;
        }
        Continuous4PVectorTest(x, factor, y);
        for (int lane = 0; lane < 8; ++lane) {
          const float a = std::fabs(x[lane]);
          float expected = x[lane];
          if (a > 4.3f) {
            const float d = a - 4.3f, q = d / 0.70f;
            expected = std::copysign(4.3f + d / std::sqrt(1.f + factor*q*q), x[lane]);
          }
          ++clampChecks;
          clampMismatch += std::bit_cast<uint32_t>(expected) != std::bit_cast<uint32_t>(y[lane]);
        }
      }
    }
  }
  std::printf("AVX2 continuous 4P clamp: %zu comparisons, %zu mismatches\n", clampChecks, clampMismatch);
  check(clampMismatch == 0, "AVX2 exact scalar 4P clamp");
#endif
  std::printf("%u failures\n", failures);
  return failures ? 1 : 0;
}
