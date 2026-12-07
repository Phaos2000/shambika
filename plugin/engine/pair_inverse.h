#pragma once

#include <array>
#include <cmath>
#include <cfenv>
#if defined(_M_X64) || defined(__SSE2__)
#include <xmmintrin.h>
#endif
#include <memory>
#include <mutex>
#include "pair_law_iv.h"

namespace ambika_filters {

constexpr int kPairInvSize = 12 * 256 + 1;
using PairInverseTable = std::array<float, kPairInvSize>;
using PairInverseOwner = std::shared_ptr<const PairInverseTable>;

// Same inverse grid and arithmetic as the original fixed cache.
inline void BuildPairInverse(PairInverseTable& t, double kappa) {
  int k = 0;
  auto big_x = [&](int j) { return j / 256.0 + kappa * kPairLawIv[j]; };
  for (int m = 0; m < kPairInvSize; ++m) {
    const double x = m / 256.0;
    while (k + 1 < kPairLawIvSize - 1 && big_x(k + 1) < x) ++k;
    const double x0 = big_x(k), x1 = big_x(k + 1);
    double y;
    if (x >= x1) y = (k + 1) / 256.0;
    else y = (k + (x - x0) / (x1 - x0)) / 256.0;
    t[m] = static_cast<float>(y);
  }
}

// Capture only the arithmetic mode bits, not accrued exception flags.
inline unsigned PairSimdMode() noexcept {
#if defined(_M_X64) || defined(__SSE2__)
  return _mm_getcsr() & 0xe040u;
#else
  return 0;
#endif
}

// Control-thread initialization only. Cache at most 32 immutable tables;
// an in-use entry can never be overwritten. If every slot is in use, own
// an uncached table instead of silently changing the modeled diode law.
// Like the SRC cache, distinguish the host's floating-point environments.
inline PairInverseOwner PairInverse(double kappa) {
  struct Slot {
    double kappa = 0;
    int rounding = 0;
    unsigned simd_mode = 0;
    PairInverseOwner table;
  };
  static std::array<Slot, 32> slots;
  static std::mutex lock;
  const int rounding = std::fegetround();
  const unsigned simd_mode = PairSimdMode();
  const auto matches = [&](const Slot& slot) {
    return slot.table && slot.kappa == kappa &&
           slot.rounding == rounding && slot.simd_mode == simd_mode;
  };
  {
    std::lock_guard<std::mutex> guard(lock);
    for (const auto& slot : slots)
      if (matches(slot)) return slot.table;
  }

  // Expensive generation is outside the lock. Deduplicate a simultaneous
  // construction before publishing the immutable result.
  auto result = std::make_shared<PairInverseTable>();
  BuildPairInverse(*result, kappa);
  {
    std::lock_guard<std::mutex> guard(lock);
    Slot* available = nullptr;
    for (auto& slot : slots) {
      if (matches(slot)) return slot.table;
      if (!slot.table || slot.table.use_count() == 1) {
        if (!available || !slot.table) available = &slot;
      }
    }
    if (available) *available = {kappa, rounding, simd_mode, result};
  }
  return result;
}

inline float PairLimit(const float* t, float x) {
  const float a = std::fabs(x) * 256.0f;
  float y;
  if (!(a < static_cast<float>(kPairInvSize - 1))) {
    y = a == a ? t[kPairInvSize - 1] : 0.0f;
  } else {
    const int i = static_cast<int>(a);
    y = t[i] + (a - static_cast<float>(i)) * (t[i + 1] - t[i]);
  }
  return std::copysign(y, x);
}

}  // namespace ambika_filters
