// Diagnostic-only host-to-engine timing trace. Never enable in a shipping build.
// Single audio-thread writer; fixed storage; no allocation, locks, or file I/O
// from processBlock/RenderControlBlock.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace ambika::host_timing_trace {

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
  int64_t frame = 0;
  int64_t segment = 0;
  int64_t native = -1;
  std::array<int64_t, 12> i{};
  std::array<double, 8> f{};
};

struct Buffer {
  static constexpr std::size_t capacity = 131072;
  std::unique_ptr<Record[]> rows = std::make_unique<Record[]>(capacity);
  std::size_t count = 0;
  std::size_t dropped = 0;

  void append(const Record& row) noexcept {
    if (count < capacity) rows[count++] = row;
    else ++dropped;
  }
};

struct Context {
  Buffer* buffer = nullptr;
  uint64_t block = 0;
  int64_t frame = 0;
  int64_t segment = 0;
  int64_t native = -1;
};

inline thread_local Context current;

struct Scope {
  Context previous = current;
  Scope(Buffer* buffer, uint64_t block, int64_t frame) noexcept {
    current = {buffer, block, frame, frame, -1};
  }
  ~Scope() { current = previous; }
};

inline void push(const char* kind,
                 std::array<int64_t, 12> i = {},
                 std::array<double, 8> f = {}) noexcept {
  if (current.buffer)
    current.buffer->append({kind, current.block, current.frame,
                            current.segment, current.native, i, f});
}

} // namespace ambika::host_timing_trace
