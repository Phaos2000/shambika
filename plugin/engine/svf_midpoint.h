#pragma once

// Experimental implicit-midpoint SVF diode current solver. This table
// uses the same representative I/V law as the shipping split solver.
// No hardware calibration or production enablement is implied.
#include "pair_inverse.h"
#include <algorithm>
#include <limits>

namespace ambika_filters {
constexpr int kSvfMidRows = 17;
constexpr int kSvfMidPerVolt = 128;
constexpr int kSvfMidColumns = 12 * kSvfMidPerVolt + 1;
constexpr double kSvfMidMinD = 0.995, kSvfMidMaxD = 1.55;

struct SvfMidpointTable {
  std::array<float, kSvfMidRows * kSvfMidColumns> loss{};
  explicit SvfMidpointTable(double coreRate) {
    for (int row = 0; row < kSvfMidRows; ++row) {
      const double d = kSvfMidMinD + (kSvfMidMaxD - kSvfMidMinD) * row / (kSvfMidRows - 1);
      const double scale = (0.5 / (coreRate * 220e-12)) / d;
      const auto knot = [scale](int i) { return i / 256.0 + scale * kPairLawIv[i]; };
      int lo = 0;
      for (int col = 0; col < kSvfMidColumns; ++col) {
        const double x = col / double(kSvfMidPerVolt);
        while (lo + 1 < kPairLawIvSize - 1 && knot(lo + 1) < x) ++lo;
        const double a = knot(lo), b = knot(lo + 1);
        const double root = x >= b ? (lo + 1) / 256.0 : (lo + (x - a) / (b - a)) / 256.0;
        loss[row * kSvfMidColumns + col] = static_cast<float>(x - root);
      }
    }
  }
};
using SvfMidpointOwner = std::shared_ptr<const SvfMidpointTable>;

// Preparation only, using the same arithmetic-environment key as PairInverse.
// Four retained slots, with uncached ownership on pressure. Never accessed
// from the per-sample processing path.
inline SvfMidpointOwner SharedSvfMidpoint(double coreRate) {
  struct Slot { double rate=0; int rounding=0; unsigned simd=0; SvfMidpointOwner table; };
  static std::array<Slot, 4> slots;
  static std::mutex mutex;
  const int rounding = std::fegetround();
  const unsigned simd = PairSimdMode();
  const auto match = [&](const Slot& s) {
    return s.table && s.rate == coreRate && s.rounding == rounding && s.simd == simd;
  };
  {
    std::lock_guard<std::mutex> lock(mutex);
    for (const auto& s : slots) if (match(s)) return s.table;
  }
  auto table = std::make_shared<SvfMidpointTable>(coreRate);
  {
    std::lock_guard<std::mutex> lock(mutex);
    Slot* available = nullptr;
    for (auto& s : slots) {
      if (match(s)) return s.table;
      if ((!s.table || s.table.use_count() == 1) && (!available || !s.table)) available = &s;
    }
    if (available) *available = {coreRate, rounding, simd, table};
  }
  return table;
}

struct SvfMidpointLookup {
  int rowOffset = -1;
  float mix = 0;
  double scale = 0;
#if defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
  std::array<float, kSvfMidColumns> combined{};
  bool combinedValid = false;
  void configure(float d, double rate, const SvfMidpointTable* settled = nullptr) noexcept {
    combinedValid = false;
#else
  void configure(float d, double rate) noexcept {
#endif
    scale = 0.5 / (double(d) * rate * 220e-12);
    rowOffset = -1;
    mix = 0;
    if (!(d >= kSvfMidMinD && d <= kSvfMidMaxD)) return;
    const float at = static_cast<float>((d - kSvfMidMinD) * (kSvfMidRows - 1) /
                                        (kSvfMidMaxD - kSvfMidMinD));
    const int row = std::min(static_cast<int>(at), kSvfMidRows - 2);
    rowOffset = row * kSvfMidColumns;
    mix = at - row;
#if defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
    if (settled) {
      const float* lower = settled->loss.data() + rowOffset;
      const float* upper = lower + kSvfMidColumns;
      for (int i = 0; i < kSvfMidColumns; ++i)
        combined[i] = lower[i] + mix * (upper[i] - lower[i]);
      combinedValid = true;
    }
#endif
  }
  // Monotonic inverse of the same piecewise-linear I/V law. Bounded
  // binary search for exceptional normalized RHS / coefficient values.
  float exact(float x) const noexcept {
    if (!std::isfinite(x) || !(scale > 0.0) || !std::isfinite(scale))
      return std::copysign(0.f, x);
    const double target = std::abs(double(x));
    int lo = 0, hi = kPairLawIvSize - 1;
    const auto knot = [&](int i) { return i / 256.0 + scale * kPairLawIv[i]; };
    if (target >= knot(hi)) return std::copysign(float(hi) / 256.f, x);
    while (hi - lo > 1) {
      const int mid = (lo + hi) / 2;
      if (knot(mid) < target) lo = mid; else hi = mid;
    }
    const double a = knot(lo), b = knot(hi);
    return std::copysign(static_cast<float>((lo + (target - a) / (b - a)) / 256.0), x);
  }
  float solve(const SvfMidpointTable* table, float x) const noexcept {
    const float at = std::abs(x) * float(kSvfMidPerVolt);
    if (!table || rowOffset < 0 || !(at <= kSvfMidColumns - 1)) return exact(x);
    const int i = std::min(static_cast<int>(at), kSvfMidColumns - 2);
    const float t = at - i;
#if defined(AMBIKA_EXPERIMENTAL_SVF_SETTLED_ROWS)
    if (combinedValid)
      return x - std::copysign(combined[i] + t * (combined[i + 1] - combined[i]), x);
#endif
    const float* lower = table->loss.data() + rowOffset;
    const float* upper = lower + kSvfMidColumns;
    const float a = lower[i] + t * (lower[i + 1] - lower[i]);
    const float b = upper[i] + t * (upper[i + 1] - upper[i]);
    return x - std::copysign(a + mix * (b - a), x);
  }
};
}  // namespace ambika_filters
