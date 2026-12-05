// Replacement for avrlib/random.h in the plug-in build.
// Same firmware Galois LFSR; each emulated microcontroller owns its state.
// Thread-local binding only selects the current controller/card while
// running unchanged firmware helpers. Unbound callers have a private
// thread-local fallback (e.g. standalone oscillator tests).
#ifndef AVRLIB_RANDOM_H_
#define AVRLIB_RANDOM_H_

#include "avrlib/base.h"

namespace avrlib {

class Random {
 public:
  class ScopedState {
   public:
    explicit ScopedState(uint16_t& state) noexcept : previous_(active_) {
      active_ = &state;
    }
    ~ScopedState() { active_ = previous_; }
    ScopedState(const ScopedState&) = delete;
    ScopedState& operator=(const ScopedState&) = delete;
   private:
    uint16_t* previous_;
  };

  static void Update() {
    uint16_t& r = State();
    r = (r >> 1) ^ (-(r & 1) & 0xb400);
  }
  static uint16_t state() { return State(); }
  static void Seed(uint16_t seed) { State() = seed; }
  static uint8_t state_msb() { return static_cast<uint8_t>(State() >> 8); }
  static uint8_t GetByte() { Update(); return state_msb(); }
  static uint16_t GetWord() { Update(); return state(); }

 private:
  static uint16_t& State() { return active_ ? *active_ : rng_state_; }
  static thread_local uint16_t rng_state_;
  static thread_local uint16_t* active_;
  DISALLOW_COPY_AND_ASSIGN(Random);
};
}  // namespace avrlib

#endif  // AVRLIB_RANDOM_H_
