#pragma once

#include <chrono>
#include <cstdint>

class RealtimeSchedule {
 public:
  using Clock = std::chrono::steady_clock;

  explicit RealtimeSchedule(double period) : period_(period) {
    timer_ = CreateWaitableTimerExW(nullptr, nullptr,
        CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_MODIFY_STATE | SYNCHRONIZE);
    if (!timer_) throw std::runtime_error("create high-resolution timer");
    start_ = Clock::now() + std::chrono::milliseconds(20);
  }
  ~RealtimeSchedule() { CloseHandle(timer_); }
  RealtimeSchedule(const RealtimeSchedule&) = delete;
  RealtimeSchedule& operator=(const RealtimeSchedule&) = delete;

  Clock::time_point Release(int block) const {
    return start_ + std::chrono::duration_cast<Clock::duration>(
        std::chrono::duration<double>(block * period_));
  }

  void WaitUntil(Clock::time_point target) const {
    const auto remaining = target - Clock::now() - std::chrono::microseconds(60);
    using TimerTick = std::chrono::duration<int64_t, std::ratio<1, 10000000>>;
    const auto ticks = std::chrono::duration_cast<TimerTick>(remaining).count();
    if (ticks > 0) {
      LARGE_INTEGER due;
      due.QuadPart = -ticks;
      if (!SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE))
        throw std::runtime_error("set high-resolution timer");
      if (WaitForSingleObject(timer_, INFINITE) != WAIT_OBJECT_0)
        throw std::runtime_error("wait for high-resolution timer");
    }
    // Poll only the last few microseconds to reduce timer wakeup jitter.
    while (Clock::now() < target) YieldProcessor();
  }

 private:
  double period_;
  HANDLE timer_ = nullptr;
  Clock::time_point start_;
};
