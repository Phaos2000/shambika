// Host-driven sequencer event ownership, independent of the firmware clock.
// Coordinates are MIDI-clock ticks (24 per quarter note). A host callback
// anchors native time; the cursor owns events, not elapsed audio samples.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace ambika {
namespace plugin {

struct HostCycle {
  double start = 0.0;
  double end = 0.0;
  static HostCycle FromPpq(double first, double last) {
    HostCycle c{first * 24.0, last * 24.0};
    return c.valid() ? c : HostCycle{};
  }
  bool valid() const {
    // A MIDI-clock cycle must contain at least one clock-grid interval.
    return std::isfinite(start) && std::isfinite(end) &&
           start >= 0.0 && end <= 24.0e9 && end - start >= 1.0;
  }
  double length() const { return end - start; }
  bool operator==(const HostCycle& other) const {
    return start == other.start && end == other.end;
  }
};

struct HostClockPosition {
  double project_ticks;
  double continuous_ticks;
};

class HostSequencerClock {
 public:
  static constexpr double kGridEpsilon = 1e-9;
  static int64_t FirstAtOrAfter(double ticks) {
    return static_cast<int64_t>(std::ceil(ticks - kGridEpsilon));
  }

  void Reset(double host_ticks, HostCycle cycle,
             int64_t first_tick = std::numeric_limits<int64_t>::min()) {
    cycle_ = ActiveCycle(host_ticks, cycle);
    next_tick_ = std::max(FirstAtOrAfter(host_ticks), first_tick);
    offset_ = 0.0;
    elapsed_translation_ = 0.0;
    traversed_cycle_ = false;
    admission_ = std::max(host_ticks, static_cast<double>(first_tick));
    last_due_ = 0.0;
    has_committed_ = false;
    NormalizeNext();
  }

  // The host has reported a normal continuation, possibly crossing a
  // declared cycle boundary. Translation changes the coordinate system,
  // never whether a pending event has already been consumed.
  // Returns false if a wrap cannot be reconciled with the old topology;
  // that case requires an explicit transport discontinuity.
  bool Observe(double host_ticks, HostCycle cycle, uint32_t wraps) {
    // A host may report exactly the end immediately before its new cycle.
    // Keep the same declared topology until it actually leaves that range.
    if (!(cycle_.valid() && cycle_ == cycle &&
          host_ticks <= cycle.end + kGridEpsilon))
      cycle = ActiveCycle(host_ticks, cycle);
    if (wraps) {
      if (!cycle_.valid() || !(cycle_ == cycle)) return false;
      const double span = cycle_.length() * static_cast<double>(wraps);
      offset_ -= span;
      elapsed_translation_ += span;
      traversed_cycle_ = true;
      admission_ -= span;
      if (has_committed_) last_due_ -= span;
    }
    if (!(cycle_ == cycle)) {
      // A live loop-range/enable edit alters only the future grid.
      // The lower bound is strictly after the last delivered event, or
      // the original admission position if no event has been delivered.
      // Do not restart the synthesizer or replay earlier events.
      cycle_ = cycle;
      traversed_cycle_ = false;
      offset_ = 0.0;
      next_tick_ = has_committed_
          ? static_cast<int64_t>(std::floor(last_due_ + kGridEpsilon)) + 1
          : FirstAtOrAfter(admission_);
      NormalizeNext();
    }
    return true;
  }

  bool PopDue(double native_ticks, int64_t& local_tick) {
    const double due = next_due();
    if (!std::isfinite(native_ticks) || due > native_ticks + kGridEpsilon)
      return false;
    local_tick = next_tick_;
    last_due_ = due;
    has_committed_ = true;
    ++next_tick_;
    NormalizeNext();
    return true;
  }

  // Project phase follows the declared loop even inside the callback that
  // crosses its end. The continuous coordinate is for note-relative LFOs,
  // whose origin must not be discarded at an ordinary cycle translation.
  HostClockPosition Position(double native_ticks) const {
    double project = native_ticks;
    if (cycle_.valid() &&
        (project >= cycle_.end - kGridEpsilon ||
         (traversed_cycle_ && project < cycle_.start))) {
      const double span = cycle_.length();
      double phase = std::fmod(project - cycle_.start, span);
      if (phase < 0.0) phase += span;
      // The event cursor uses the same inclusive start / exclusive end
      // tolerance. A native anchor just below an exact wrap must not
      // publish the previous traversal's phase for one control period.
      if (phase >= span - kGridEpsilon) phase = 0.0;
      project = cycle_.start + phase;
    }
    return {project, native_ticks + elapsed_translation_};
  }

  int64_t next_tick() const { return next_tick_; }
  double next_due() const { return offset_ + static_cast<double>(next_tick_); }
  const HostCycle& cycle() const { return cycle_; }

 private:
  static HostCycle ActiveCycle(double host_ticks, HostCycle c) {
    // Before entering a declared cycle, the song continues normally.
    // A host starting beyond its end is not assumed to be looping.
    return c.valid() && host_ticks < c.end ? c : HostCycle{};
  }

  void NormalizeNext() {
    // End-exclusive cycle: the boundary belongs to the new traversal.
    // This also supports cycles not aligned with the 24-PPQ pulse grid.
    if (cycle_.valid() && static_cast<double>(next_tick_) >=
                          cycle_.end - kGridEpsilon) {
      next_tick_ = FirstAtOrAfter(cycle_.start);
      offset_ += cycle_.length();
    }
  }

  HostCycle cycle_{};
  int64_t next_tick_ = 0;     // project-grid tick of next event
  double offset_ = 0.0;       // traversal translation relative to host report
  double elapsed_translation_ = 0.0; // continuous time across reported wraps
  bool traversed_cycle_ = false;
  double admission_ = 0.0;   // inclusive lower bound before first event
  double last_due_ = 0.0;    // exact committed event time, in current coordinates
  bool has_committed_ = false;
};

} // namespace plugin
} // namespace ambika
