// Diagnostic-only capture. Never enable in a shipping build.
// Single audio-thread writer; preallocated storage; no callback I/O or locks.
#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <memory>

namespace ambika::arp_trace {

struct RawContext {
  bool present = false;
  uint32_t state = 0;
  int32_t samples = 0, mode = 0, events = 0;
  int64_t project_samples = 0, continuous_samples = 0;
  int32_t numerator = 0, denominator = 0, next_clock = 0;
  double rate = 0, ppq = 0, bar = 0, cycle_start = 0, cycle_end = 0, bpm = 0;
};
inline thread_local RawContext raw;
struct RawScope {
  RawContext previous = raw;
  RawScope() { raw = {}; }
  ~RawScope() { raw = previous; }
};

struct Record {
  const char* kind = nullptr;
  uint64_t block = 0;
  int64_t frame = 0, segment = 0, tick = -1, native = -1;
  std::array<int64_t, 12> i{};
  std::array<double, 8> f{};
};
struct Buffer {
  static constexpr std::size_t capacity = 131072;
  std::unique_ptr<Record[]> rows = std::make_unique<Record[]>(capacity);
  std::size_t count = 0, dropped = 0;
  void append(const Record& row) noexcept {
    if (count < capacity) rows[count++] = row;
    else ++dropped;
  }
};
struct Context {
  Buffer* buffer = nullptr;
  uint64_t block = 0;
  int64_t frame = 0, segment = 0, tick = -1, native = -1;
};
inline thread_local Context current;
struct Scope {
  Context previous = current;
  Scope(Buffer* buffer, uint64_t block, int64_t frame) noexcept {
    current = {buffer, block, frame, frame, -1, -1};
  }
  ~Scope() { current = previous; }
};
inline void push(const char* kind, std::array<int64_t,12> i = {},
                 std::array<double,8> f = {}) noexcept {
  if (current.buffer)
    current.buffer->append({kind, current.block, current.frame, current.segment,
                            current.tick, current.native, i, f});
}
} // namespace ambika::arp_trace
