// Diagnostic-only host-to-engine timing trace. Never enable in a shipping build.
// Single audio-thread writer; fixed storage; no allocation, locks, or file I/O
// from processBlock/RenderControlBlock.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace ambika::host_timing_trace {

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
  static constexpr std::size_t capacity = 65536;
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
