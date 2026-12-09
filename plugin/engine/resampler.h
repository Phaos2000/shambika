// Modified 2026 by Phaos: changed for Shambika (see the git history for details).

// Band-limited sample rate converter (Kaiser-windowed sinc).
//
// Converts the engine's fixed internal rate to the host rate. The cutoff is
// placed below the lower of the two Nyquist frequencies, so downsampling
// (e.g. 78.4 kHz -> 44.1/48 kHz) strongly rejects alias-producing images.

#ifndef AMBIKA_PLUGIN_RESAMPLER_H_
#define AMBIKA_PLUGIN_RESAMPLER_H_

#include <stdint.h>

#include <vector>
#include <memory>

namespace ambika {
namespace plugin {

class Resampler {
 public:
  void Init(double input_rate, double output_rate, int max_feed_block = 0);
  // Share only the immutable rate-specific kernel; stream history is private.
  void InitLike(const Resampler& other);
  void Reset();
  // Empties the buffer and takes other's read/write positions, so this
  // resampler stays sample-aligned with other from now on (both must have
  // been initialised with the same rates).
  void SyncTo(const Resampler& other);

  // Input side.
  void Push(const float* samples, int count);
  // Synchronized pair input; tracks the suffix proven bit-identical.
  void PushStereo(Resampler& other, const float* left, const float* right, int count);

  // Output side: true if Pop() can produce a sample without more input.
  bool CanPop() const;
  float Pop();
  // Pops this resampler and `other` together. Both must have been set up and
  // fed identically with matching history capacity except for the samples (the two channels of a stereo
  // signal); the kernel is then evaluated once for both.
  void PopStereo(Resampler& other, float* out, float* other_out);
  // Up to `max` (at most 4) consecutive PopStereo calls in one go, stopping
  // early when CanPop() turns false. Same results as calling PopStereo for
  // each; the kernels are evaluated together. Requires CanPop(). Returns the
  // number of outputs written.
  int PopStereoRun(Resampler& other, float* out, float* other_out, int max);
  static void PopStereoGroup(Resampler* const* left, Resampler* const* right, float* const* out, float* const* other_out, int pairs, int frame);
  // Consume a synchronized output whose destination is not connected.
  void DiscardStereo(Resampler& other);

  // Input samples between the newest input and the next output (latency).
  int latency_in_input_samples() const { return half_width_; }
  // The next input block's time relative to the host's next output sample,
  // after removing the intentional SRC latency (Reset gives zero).
  double input_frames_ahead_of_host() const {
    return static_cast<double>(written_) - position_ - half_width_;
  }

 private:
  // Shared mono/stereo kernel and accumulation order.
  void Convolve(const Resampler* other, int64_t base, double frac,
                float* out, float* other_out) const;
  void Advance();

  static const int kTableResolution = 256;  // Fractional phases per input sample.
  static const int kBufferSize = 8192;       // Original capacity and kernel/rebase bound.
  int ring_size_ = kBufferSize;
  std::size_t ring_mask_ = kBufferSize - 1;

  double step_ = 1.0;     // Input samples per output sample.
  double position_ = 0.0;  // Absolute input position of the next output.
  int64_t written_ = 0;    // Input samples written so far.
  // Absolute input position of the newest non-zero sample. An output whose
  // kernel lies wholly after it is exact zero and is not computed, so
  // silence costs next to nothing.
  static constexpr int64_t kNoSound = INT64_MIN / 4;
  int64_t last_sound_ = kNoSound;
  const Resampler* stereo_peer_ = nullptr;
  int64_t stereo_equal_from_ = 0;
  bool Quiet(int64_t base) const { return base - half_width_ + 1 > last_sound_; }
  int half_width_ = 16;    // Kernel half width in input samples.
  double cutoff_ = 1.0;    // Relative to the input Nyquist frequency.
  std::shared_ptr<const std::vector<float>> table_;
  std::vector<float> buffer_;
};

}  // namespace plugin
}  // namespace ambika

#endif  // AMBIKA_PLUGIN_RESAMPLER_H_
