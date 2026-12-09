// Shambika DAW-synchronized LFO phase (24 musical ticks per quarter note).
// Independent of waveform, MIDI pulse interpolation and hardware rate tables.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ambika {
namespace plugin {

struct HostLfoPhaseResult {
  uint16_t phase;
  bool cycle_started;
  bool refresh_sample;
};

class HostLfoPhase {
 public:
  void Reset() { origin_ = 0.0; previous_cycle_ = 0; length_ = 0; retrigger_ = false; }
  void Retrigger() { retrigger_ = true; }

  HostLfoPhaseResult Evaluate(double ticks, uint8_t length, bool sweep) {
    // Match the sequencer's count-in policy: hold phase zero before beat 1.
    if (ticks < 0.0) {
      length_ = 0;
      return {0, false, false};
    }
    if (!length) length = 1;
    if (retrigger_) {
      origin_ = ticks;
      length_ = 0;
      retrigger_ = false;
    }
    const double local = ticks - origin_;
    // A backward jump without an explicit sample-position discontinuity
    // must still follow the absolute song grid.
    const double position = sweep ? local : std::floor(local);
    const double cycle = std::floor(position / length);
    const double within = position - cycle * length;
    const int64_t cycle_index = static_cast<int64_t>(cycle);
    const bool initial = length_ != length;
    const bool started = initial ? within == 0.0 : cycle_index > previous_cycle_;
    const bool refresh = initial || cycle_index != previous_cycle_;
    previous_cycle_ = cycle_index;
    length_ = length;
    const double fixed = std::clamp(within * 65536.0 / length, 0.0, 65535.0);
    return {static_cast<uint16_t>(fixed), started, refresh};
  }

 private:
  double origin_ = 0.0;
  int64_t previous_cycle_ = 0;
  uint8_t length_ = 0;
  bool retrigger_ = false;
};

}  // namespace plugin
}  // namespace ambika
