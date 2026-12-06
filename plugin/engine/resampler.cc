// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

#include "resampler.h"
#include "dsp_cpu.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cfenv>
#include <mutex>
#include <cassert>
#include <cstring>
#if defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#endif

namespace ambika {
namespace plugin {

namespace {

const double kPi = 3.14159265358979323846;
const double kKaiserBeta = 9.0;

using Kernel = std::vector<float>;
struct KernelCacheEntry {
  int half_width = 0;
  double cutoff = 0.0;
  int rounding = 0;
  unsigned simd_mode = 0;
  std::weak_ptr<const Kernel> table;
};
// Bounded, process-local, non-render-thread cache. Never retain a table after
// the last resampler releases it. Build outside the lock, then deduplicate.
template<class Build>
std::shared_ptr<const Kernel> SharedKernel(int half_width, double cutoff, Build build) {
  const int rounding = std::fegetround();
  unsigned simd_mode = 0;
#if defined(_M_X64) || defined(__SSE2__)
  simd_mode = _mm_getcsr() & 0xe040u;  // rounding, FTZ and DAZ
#endif
  static std::mutex mutex;
  static std::array<KernelCacheEntry, 16> entries;
  {
    std::lock_guard<std::mutex> lock(mutex);
    for (auto& e : entries)
      if (e.half_width == half_width && e.cutoff == cutoff && e.rounding == rounding && e.simd_mode == simd_mode)
        if (auto table = e.table.lock()) return table;
  }
  std::shared_ptr<const Kernel> table = build();
  {
    std::lock_guard<std::mutex> lock(mutex);
    KernelCacheEntry* free = nullptr;
    for (auto& e : entries) {
      if (e.half_width == half_width && e.cutoff == cutoff && e.rounding == rounding && e.simd_mode == simd_mode)
        if (auto present = e.table.lock()) return present;
      if (!free && e.table.expired()) free = &e;
    }
    if (free) *free = {half_width, cutoff, rounding, simd_mode, table};
  }
  return table;
}

void CopyRing(float* dst, int capacity, int64_t start, const float* src, int count) {
  int copied = 0;
  while (copied < count) {
    const auto index = static_cast<int>((start + copied) & (capacity - 1));
    const int n = std::min(count - copied, capacity - index);
    const auto bytes = static_cast<size_t>(n) * sizeof(float);
    std::memcpy(dst + index, src + copied, bytes);
    std::memcpy(dst + index + capacity, src + copied, bytes);
    copied += n;
  }
}
int LastNonzero(const float* x, int count) {
  int i = count;
  if (i <= 0) return -1;
  if (x[--i] != 0.0f) return i;
#if defined(_M_X64) || defined(__SSE2__)
  const __m128 zero = _mm_setzero_ps();
  while (i >= 4) {
    i -= 4;
    const unsigned mask = _mm_movemask_ps(_mm_cmpneq_ps(_mm_loadu_ps(x+i),zero));
    if (mask) return i + static_cast<int>(std::bit_width(mask)) - 1;
  }
#endif
  while (i > 0) if (x[--i] != 0.0f) return i;
  return -1;
}
int LastDifferent(const float* l, const float* r, int count) {
  int i = count;
  if (i <= 0) return -1;
  auto differs = [&](int j){ return std::bit_cast<uint32_t>(l[j]) != std::bit_cast<uint32_t>(r[j]); };
  if (differs(--i)) return i;
#if defined(_M_X64) || defined(__SSE2__)
  while (i >= 4) {
    i -= 4;
    const __m128i a = _mm_castps_si128(_mm_loadu_ps(l+i)), b = _mm_castps_si128(_mm_loadu_ps(r+i));
    const unsigned mask = 15u ^ static_cast<unsigned>(_mm_movemask_ps(_mm_castsi128_ps(_mm_cmpeq_epi32(a,b))));
    if (mask) return i + static_cast<int>(std::bit_width(mask)) - 1;
  }
#endif
  while (i > 0) if (differs(--i)) return i;
  return -1;
}
double BesselI0(double x) {
  double sum = 1.0;
  double term = 1.0;
  const double half = x * 0.5;
  for (int k = 1; k < 64; ++k) {
    term *= (half / k) * (half / k);
    sum += term;
    if (term < sum * 1e-12) {
      break;
    }
  }
  return sum;
}

}  // namespace

void Resampler::Init(double input_rate, double output_rate, int max_feed_block) {
  step_ = input_rate / output_rate;
  // Preserve the audio band, but reject frequencies at and above the
  // lower Nyquist limit. The former fixed 16-crossing, 0.9-Nyquist
  // design attenuated real 19.5 kHz content and leaked near-Nyquist
  // images. Size the Kaiser kernel from its physical transition width.
  const double nyquist = 0.5 * std::min(input_rate, output_rate);
  const double passband = nyquist >= 22050.0 && nyquist <= 24000.0
      ? 20000.0 : 0.85 * nyquist;
  cutoff_ = (passband + nyquist) / input_rate;
  half_width_ = std::min(kBufferSize / 4,
      static_cast<int>(std::ceil(3.3 * input_rate / (nyquist - passband))));

  table_ = SharedKernel(half_width_, cutoff_, [&] {
    // Kernel table over t = 0 .. half_width_ input samples (symmetric).
    const int size = half_width_ * kTableResolution + 2;
    std::vector<float> radial(size, 0.0f);
    const double i0_beta = BesselI0(kKaiserBeta);
    for (int i = 0; i < size; ++i) {
      const double t = static_cast<double>(i) / kTableResolution;
      if (t >= half_width_) {
        radial[i] = 0.0f;
        continue;
      }
      const double x = cutoff_ * t;
      const double sinc = x == 0.0 ? 1.0 : std::sin(kPi * x) / (kPi * x);
      const double w = t / half_width_;
      const double window = BesselI0(kKaiserBeta * std::sqrt(1.0 - w * w)) / i0_beta;
      radial[i] = static_cast<float>(cutoff_ * sinc * window);
    }
    // Reorder the same interpolated kernel into contiguous phase rows.
    // An extra phase at 1.0 is required for interpolation across the boundary.
    const int taps = 2 * half_width_;
    auto phases = std::make_shared<std::vector<float>>((kTableResolution + 1) * taps);
    for (int phase = 0; phase <= kTableResolution; ++phase)
      for (int j = 0; j < taps; ++j) {
        const int radialIndex = std::abs((j - half_width_ + 1) * kTableResolution - phase);
        (*phases)[phase * taps + j] = radial[radialIndex];
      }
    return phases;
  });
  // The Engine pushes one bounded block only when CanPop() is false.
  // At that point the oldest needed sample is at base-half_width+1;
  // after the push at most 2*half_width+max_feed_block samples are live.
  ring_size_ = kBufferSize;
  if (max_feed_block > 0) { ring_size_ = 1; while (ring_size_ < 2 * half_width_ + max_feed_block && ring_size_ < kBufferSize) ring_size_ *= 2; }
  ring_mask_ = static_cast<size_t>(ring_size_ - 1);
  // Mirrored ring: a convolution window can be read contiguously even
  // when the original ring index wraps.
  buffer_.assign(2 * ring_size_, 0.0f);
  Reset();
}

void Resampler::InitLike(const Resampler& other) {
  step_ = other.step_;
  half_width_ = other.half_width_;
  cutoff_ = other.cutoff_;
  table_ = other.table_;
  ring_size_ = other.ring_size_;
  ring_mask_ = other.ring_mask_;
  buffer_.assign(2 * ring_size_, 0.0f);
  Reset();
}

void Resampler::Reset() {
  std::fill(buffer_.begin(), buffer_.end(), 0.0f);
  // Start as if 2 * half_width_ zeros had already been written, so the first
  // output is centred half_width_ samples in the past.
  written_ = 2 * half_width_;
  position_ = static_cast<double>(half_width_);
  last_sound_ = kNoSound;
  stereo_peer_ = nullptr;
  stereo_equal_from_ = written_;
}

void Resampler::SyncTo(const Resampler& other) {
  std::fill(buffer_.begin(), buffer_.end(), 0.0f);
  written_ = other.written_;
  position_ = other.position_;
  last_sound_ = kNoSound;
  stereo_peer_ = nullptr;
  stereo_equal_from_ = written_;
}

void Resampler::Push(const float* samples, int count) {
  stereo_peer_ = nullptr;
  if (count > 0) {
    CopyRing(buffer_.data(), ring_size_, written_, samples, count);
    const int last = LastNonzero(samples,count);
    if (last >= 0) last_sound_ = written_ + last;
    written_ += count;
  }
}

void Resampler::PushStereo(Resampler& other, const float* left, const float* right, int count) {
  if (&other == this || written_ != other.written_ || ring_size_ != other.ring_size_) {
    Push(left, count);
    other.Push(right, count);
    return;
  }
  // Earlier independent pushes, reset, sync or a different partner invalidate
  // the proof for all older samples. New equal samples gradually refill it.
  if (stereo_peer_ != &other || other.stereo_peer_ != this)
    stereo_equal_from_ = written_;
  if (count > 0) {
    CopyRing(buffer_.data(),ring_size_,written_,left,count);
    CopyRing(other.buffer_.data(),ring_size_,written_,right,count);
    const int l=LastNonzero(left,count), r=left==right?l:LastNonzero(right,count);
    const int different=left==right?-1:LastDifferent(left,right,count);
    if (l>=0) last_sound_=written_+l;
    if (r>=0) other.last_sound_=written_+r;
    if (different>=0) stereo_equal_from_=written_+different+1;
    written_+=count;
  }
  other.written_ = written_;
  stereo_peer_ = &other;
  other.stereo_peer_ = this;
  other.stereo_equal_from_ = stereo_equal_from_;
}

// With positive sample rates, the read position stays nonnegative
// during normal advancement and rebasing. Integer truncation yields its floor.
bool Resampler::CanPop() const {
  const int64_t base = static_cast<int64_t>(position_);
  return base + half_width_ < written_;
}

void Resampler::Convolve(const Resampler* other, int64_t base, double frac,
                         float* out, float* other_out) const {
  const int taps = 2 * half_width_;
  const double phase = frac * kTableResolution;
  const int row = std::min(kTableResolution - 1, static_cast<int>(phase));
  const float blend = static_cast<float>(phase - row);
  const float* a = table_->data() + row * taps;
  const float* b = a + taps;
  const auto index = (static_cast<size_t>(base - half_width_ + 1) & ring_mask_);
  const float* left = buffer_.data() + index;
  const float* right = other ? other->buffer_.data() + index : nullptr;
  if (DspAvx2Enabled() && ConvolveAvx2(a, b, left, right, taps, blend, out, other_out))
    return;
  float sum = 0.0f, second = 0.0f;
  int j = 0;
#if defined(_M_X64) || defined(__SSE2__)
  const __m128 f = _mm_set1_ps(blend);
  alignas(16) float lanes[4];
  if (right) {
    __m128 x = _mm_setzero_ps(), y = _mm_setzero_ps();
    for (; j + 4 <= taps; j += 4) {
      const __m128 p = _mm_loadu_ps(a + j);
      const __m128 w = _mm_add_ps(p, _mm_mul_ps(f, _mm_sub_ps(_mm_loadu_ps(b + j), p)));
      x = _mm_add_ps(x, _mm_mul_ps(_mm_loadu_ps(left + j), w));
      y = _mm_add_ps(y, _mm_mul_ps(_mm_loadu_ps(right + j), w));
    }
    _mm_store_ps(lanes, x);
    sum = (lanes[0] + lanes[1]) + (lanes[2] + lanes[3]);
    _mm_store_ps(lanes, y);
    second = (lanes[0] + lanes[1]) + (lanes[2] + lanes[3]);
  } else {
    __m128 x = _mm_setzero_ps();
    for (; j + 4 <= taps; j += 4) {
      const __m128 p = _mm_loadu_ps(a + j);
      const __m128 w = _mm_add_ps(p, _mm_mul_ps(f, _mm_sub_ps(_mm_loadu_ps(b + j), p)));
      x = _mm_add_ps(x, _mm_mul_ps(_mm_loadu_ps(left + j), w));
    }
    _mm_store_ps(lanes, x);
    sum = (lanes[0] + lanes[1]) + (lanes[2] + lanes[3]);
  }
#endif
  for (; j < taps; ++j) {
    const float w = a[j] + blend * (b[j] - a[j]);
    sum += left[j] * w;
    if (right) second += right[j] * w;
  }
  *out = sum;
  if (other_out) *other_out = second;
}

float Resampler::Pop() {
  const int64_t base = static_cast<int64_t>(position_);
  if (Quiet(base)) {
    Advance();
    return 0.0f;
  }
  const double frac = position_ - static_cast<double>(base);
  float sum;
  Convolve(nullptr, base, frac, &sum, nullptr);
  Advance();
  return sum;
}

void Resampler::PopStereo(Resampler& other, float* out, float* other_out) {
  assert(ring_mask_ == other.ring_mask_);
  const int64_t base = static_cast<int64_t>(position_);
  if (Quiet(base) && other.Quiet(base)) {
    // Every input under the kernel is +0 or -0: both sums would be +0.
    Advance();
    other.Advance();
    *out = 0.0f;
    *other_out = 0.0f;
    return;
  }
  const double frac = position_ - static_cast<double>(base);
  if (stereo_peer_ == &other && other.stereo_peer_ == this &&
      base - half_width_ + 1 >= stereo_equal_from_ &&
      base - half_width_ + 1 >= other.stereo_equal_from_) {
    Convolve(nullptr, base, frac, out, nullptr);
    *other_out = *out;
  } else {
    Convolve(&other, base, frac, out, other_out);
  }
  Advance();
  other.Advance();
}

int Resampler::PopStereoRun(Resampler& other, float* out, float* other_out, int max) {
  if (max > 4) max = 4;
  if (max < 2 || &other == this || ring_mask_ != other.ring_mask_ || !DspAvx2Enabled()) {
    PopStereo(other, out, other_out);
    return 1;
  }
  // Per output, take exactly PopStereo's decisions and kernel row, then
  // advance; Advance only moves counters, the ring contents read stay put.
  const int taps = 2 * half_width_;
  const float* a[4]; const float* b[4]; float blend[4];
  const float* lin[4]; const float* rin[4];
  int slot[4];  // run index per output, -1 for an exact-zero output
  bool stereo = false;
  int count = 0, jobs = 0;
  while (count < max && (count == 0 || CanPop())) {
    const int64_t base = static_cast<int64_t>(position_);
    if (Quiet(base) && other.Quiet(base)) {
      slot[count] = -1;
    } else {
      const double phase = (position_ - static_cast<double>(base)) * kTableResolution;
      const int row = std::min(kTableResolution - 1, static_cast<int>(phase));
      blend[jobs] = static_cast<float>(phase - row);
      a[jobs] = table_->data() + row * taps;
      b[jobs] = a[jobs] + taps;
      const auto index = (static_cast<size_t>(base - half_width_ + 1) & ring_mask_);
      lin[jobs] = buffer_.data() + index;
      const bool same = stereo_peer_ == &other && other.stereo_peer_ == this &&
          base - half_width_ + 1 >= stereo_equal_from_ &&
          base - half_width_ + 1 >= other.stereo_equal_from_;
      // A mono output inside a stereo run reads its left ring twice; that
      // second sum repeats the first one's operations, so it is the same value.
      rin[jobs] = same ? lin[jobs] : other.buffer_.data() + index;
      stereo = stereo || !same;
      slot[count] = jobs++;
    }
    Advance();
    other.Advance();
    ++count;
  }
  float sums[4], seconds[4];
  if (jobs == 1) {
    // ConvolveAvx2 is exactly what PopStereo would have called.
    ConvolveAvx2(a[0], b[0], lin[0], stereo ? rin[0] : nullptr, taps, blend[0], sums, stereo ? seconds : nullptr);
  } else if (jobs > 1) {
    ConvolveRunAvx2(a, b, blend, lin, stereo ? rin : nullptr, jobs, taps, sums, seconds);
  }
  for (int k = 0; k < count; ++k) {
    if (slot[k] < 0) { out[k] = 0.0f; other_out[k] = 0.0f; continue; }
    out[k] = sums[slot[k]];
    other_out[k] = (stereo && rin[slot[k]] != lin[slot[k]]) ? seconds[slot[k]] : sums[slot[k]];
  }
  return count;
}

void Resampler::PopStereoGroup(Resampler* const* left, Resampler* const* right,
                               float* const* out, float* const* other_out, int pairs, int frame) {
  auto sequential = [&] {
    for (int p=0;p<pairs;++p)
      if(out[p]) left[p]->PopStereo(*right[p],out[p]+frame,other_out[p]+frame);
      else left[p]->DiscardStereo(*right[p]);
  };
  if(pairs<2 || pairs>7 || !DspAvx2Enabled()) { sequential(); return; }
  const auto& first=*left[0];
  const int64_t base=static_cast<int64_t>(first.position_);
  const int taps=2*first.half_width_;
  const auto index=static_cast<size_t>(base-first.half_width_+1) & first.ring_mask_;
  const float* inputs[14];
  int map[14], channels=0;
  for(int p=0;p<pairs;++p) {
    map[2*p]=map[2*p+1]=-1;
    if(!out[p]) continue;
    const auto& l=*left[p];const auto& r=*right[p];
    if(l.ring_mask_!=first.ring_mask_ || r.ring_mask_!=first.ring_mask_ || l.position_!=first.position_ || r.position_!=first.position_ ||
       l.half_width_!=first.half_width_ || r.half_width_!=first.half_width_ ||
       l.table_.get()!=first.table_.get() || r.table_.get()!=first.table_.get()) {
      sequential(); return;
    }
    if(l.Quiet(base)&&r.Quiet(base)) continue;
    map[2*p]=channels;inputs[channels++]=l.buffer_.data()+index;
    if(l.stereo_peer_==&r&&r.stereo_peer_==&l &&
       base-l.half_width_+1>=l.stereo_equal_from_ &&
       base-l.half_width_+1>=r.stereo_equal_from_) map[2*p+1]=map[2*p];
    else {map[2*p+1]=channels;inputs[channels++]=r.buffer_.data()+index;}
  }
  float values[14];
  if(channels) {
    const double phase=(first.position_-static_cast<double>(base))*kTableResolution;
    const int row=std::min(kTableResolution-1,static_cast<int>(phase));
    const float blend=static_cast<float>(phase-row);
    const float* a=first.table_->data()+row*taps;const float* b=a+taps;
    const bool ok=channels<=2 ? ConvolveAvx2(a,b,inputs[0],channels==2?inputs[1]:nullptr,taps,blend,values,channels==2?values+1:nullptr)
                           : ConvolveGroupAvx2(a,b,inputs,channels,taps,blend,values);
    if(!ok){sequential();return;}
  }
  for(int p=0;p<pairs;++p) {
    if(out[p]) {
      out[p][frame]=map[2*p]<0?0.0f:values[map[2*p]];
      other_out[p][frame]=map[2*p+1]<0?0.0f:values[map[2*p+1]];
    }
    left[p]->Advance();right[p]->Advance();
  }
}

void Resampler::DiscardStereo(Resampler& other) {
  Advance();
  other.Advance();
}

void Resampler::Advance() {
  position_ += step_;
  // Keep the numbers small: rebase both counters together, by a multiple of
  // the ring size so that buffer indices are unchanged.
  if (position_ > 1e9) {
    const int64_t shift = (static_cast<int64_t>(position_) - 4 * half_width_) &
        ~static_cast<int64_t>(kBufferSize - 1);
    position_ -= static_cast<double>(shift);
    written_ -= shift;
    last_sound_ -= shift;
    stereo_equal_from_ -= shift;
  }
}

}  // namespace plugin
}  // namespace ambika
