// Cost and accuracy of the three filter cards at different internal rates.
// Not a test: it prints the numbers behind the oversampling decision.
//
//   ambika_filter_bench
//
// Part 1 times AnalogVoice, the real per-voice path (DAC, filter, VCA, DC
// blocker), at 1x, 2x and 4x the firmware's 39.2 kHz. Part 2 runs the filter
// alone at each rate and solver step count and reports cost, the highest
// cutoff the solver allows, the pitch of the self-oscillation against a
// finely stepped reference, and the aliasing of a loud sine.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "ambika_filters.h"
#include "analog.h"

namespace af = ambika_filters;
using ambika::plugin::AnalogVoice;

namespace {

const double kNative = 39200.0;
const int kBlock = 40;  // firmware control block, samples at 39.2 kHz
const char* const kCardNames[] = { "SVF", "4P", "SMR4" };

double Seconds() {
  using clock = std::chrono::steady_clock;
  return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

// Microseconds of CPU per second of audio for one voice: best of five runs
// of ten seconds, a sawtooth through a half-open, resonant filter.
double TimeAnalogVoice(int card, int oversampling) {
  AnalogVoice voice;
  voice.Init(kNative * oversampling, oversampling);
  voice.SetCard(card);
  uint8_t samples[kBlock];
  std::vector<float> out(static_cast<size_t>(kBlock * oversampling));
  const int blocks = static_cast<int>(10.0 * kNative / kBlock);
  double best = 1e30;
  volatile float sink = 0.0f;
  for (int run = 0; run < 5; ++run) {
    uint8_t phase = 0;
    const double start = Seconds();
    for (int b = 0; b < blocks; ++b) {
      for (int i = 0; i < kBlock; ++i) {
        samples[i] = phase;
        phase = static_cast<uint8_t>(phase + 3);
      }
      std::fill(out.begin(), out.end(), 0.0f);
      // The cutoff moves a little every block, as with an envelope or LFO.
      voice.Process(samples, kBlock, static_cast<uint8_t>(150 + (b & 31)), 160, 0, 255, 0, out.data());
      sink = sink + out[0];
    }
    best = std::min(best, Seconds() - start);
  }
  return best * 1e6 / 10.0;
}

struct Filter {
  af::VoiceFilter filter;
  int oversampling;
  int phase = 0;
  Filter(int card, int oversampling_, int steps, int cutoff, int resonance) : oversampling(oversampling_) {
    filter.Init(kNative * oversampling, kNative, steps);
    filter.SetCard(static_cast<af::Card>(card));
    filter.SetControls(static_cast<uint8_t>(cutoff), static_cast<uint8_t>(resonance), 0, 1.0f);
  }
  float Step(float in) {
    if (phase == 0) filter.Tick();
    phase = (phase + 1) % oversampling;
    return filter.Process(in);
  }
};

double TimeFilter(int card, int oversampling, int steps) {
  const int n = static_cast<int>(5.0 * kNative) * oversampling;
  double best = 1e30;
  volatile float sink = 0.0f;
  for (int run = 0; run < 5; ++run) {
    Filter f(card, oversampling, steps, 170, 160);
    float saw = -1.0f;
    const float slope = 2.0f * 110.0f / static_cast<float>(kNative * oversampling);
    float sum = 0.0f;
    const double start = Seconds();
    for (int i = 0; i < n; ++i) {
      saw += slope;
      if (saw > 1.0f) saw -= 2.0f;
      sum += f.Step(saw * af::kDacVolts);
    }
    best = std::min(best, Seconds() - start);
    sink = sink + sum;
  }
  return best * 1e6 / 5.0;
}

// Pitch of the self-oscillation, hertz: half a second to settle, one second
// measured between rising zero crossings.
double SelfOscillationHz(int card, int oversampling, int steps, int cutoff) {
  Filter f(card, oversampling, steps, cutoff, 252);
  const double rate = kNative * oversampling;
  const int n = static_cast<int>(rate);
  for (int i = 0; i < n / 2; ++i) f.Step(0.0f);
  double first = -1.0, last = -1.0;
  int crossings = 0;
  float previous = 0.0f;
  for (int i = 0; i < n; ++i) {
    const float y = f.Step(0.0f);
    if (i > 0 && previous <= 0.0f && y > 0.0f) {
      const double t = (i - 1) + previous / (previous - y);
      if (first < 0.0) first = t;
      last = t;
      ++crossings;
    }
    previous = y;
  }
  return crossings > 1 ? (crossings - 1) * rate / (last - first) : 0.0;
}

void Fft(std::vector<std::complex<double>>& x) {
  const size_t n = x.size();
  for (size_t i = 1, j = 0; i < n; ++i) {
    size_t bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(x[i], x[j]);
  }
  const double pi = 3.14159265358979323846;
  for (size_t len = 2; len <= n; len <<= 1) {
    const std::complex<double> w = std::polar(1.0, -2.0 * pi / static_cast<double>(len));
    for (size_t i = 0; i < n; i += len) {
      std::complex<double> wk = 1.0;
      for (size_t k = 0; k < len / 2; ++k) {
        const std::complex<double> u = x[i + k], v = x[i + k + len / 2] * wk;
        x[i + k] = u + v;
        x[i + k + len / 2] = u - v;
        wk *= w;
      }
    }
  }
}

// A full-level sine at 4.17 kHz through the filter (cutoff 10 kHz). The sine
// sits exactly on a spectrum line, and so do its harmonics and their folded
// images; lines below 16 kHz that are not harmonics are aliasing. Returned
// in dB against everything below 16 kHz.
double AliasingDb(int card, int oversampling, int steps, int resonance) {
  const int base = 16384, line = 1741;  // odd: images never land on harmonics
  const int n = base * oversampling;
  Filter f(card, oversampling, steps, 228, resonance);
  const double pi = 3.14159265358979323846;
  std::vector<std::complex<double>> x(static_cast<size_t>(n));
  for (int i = -4 * n; i < n; ++i) {
    const float in = af::kDacVolts * static_cast<float>(std::sin(2.0 * pi * line * static_cast<double>(i) / n));
    const float y = f.Step(in);
    if (i >= 0) x[static_cast<size_t>(i)] = y;
  }
  Fft(x);
  const int top = static_cast<int>(16000.0 * base / kNative);
  double harmonics = 0.0, rest = 0.0;
  for (int m = 1; m < top; ++m) {
    const double power = std::norm(x[static_cast<size_t>(m)]);
    (m % line == 0 ? harmonics : rest) += power;
  }
  return 10.0 * std::log10(rest / (harmonics + rest) + 1e-30);
}

}  // namespace

int main() {
  std::printf("Per voice, whole analog path (AnalogVoice, %d solver steps for 4P and SMR4)\n",
              AnalogVoice::kSolverSteps);
  std::printf("%-5s %-5s %14s %12s\n", "card", "rate", "us per second", "% of a core");
  for (int card = 0; card < af::CARD_COUNT; ++card) {
    for (int oversampling : { 1, 2, 4 }) {
      const double us = TimeAnalogVoice(card, oversampling);
      std::printf("%-5s %dx %17.0f %12.3f\n", kCardNames[card], oversampling, us, us / 1e4);
    }
  }

  std::printf("\nFilter alone. Pitch: cents off a 16x, 4-step reference when self-oscillating\n"
              "at cutoff values 148 (1 kHz), 196 (4 kHz) and 228 (10 kHz).\n"
              "Aliasing: dB, 4.17 kHz full-level sine, resonance 0 and 128.\n");
  std::printf("%-5s %-4s %-5s %10s %10s %8s %8s %8s %9s %9s\n", "card", "rate", "steps", "us per s",
              "top Hz", "1k ct", "4k ct", "10k ct", "alias r0", "alias r128");
  for (int card = 0; card < af::CARD_COUNT; ++card) {
    double reference[3];
    const int cutoffs[3] = { 148, 196, 228 };
    for (int c = 0; c < 3; ++c) reference[c] = SelfOscillationHz(card, 16, 4, cutoffs[c]);
    std::printf("%-5s reference pitch: %.1f, %.1f, %.1f Hz\n", kCardNames[card], reference[0], reference[1],
                reference[2]);
    for (int oversampling : { 1, 2, 4 }) {
      for (int steps : { 1, 2, 4 }) {
        if (card == af::CARD_SVF && steps != 1) continue;  // the SVF has no solver steps
        const double us = TimeFilter(card, oversampling, steps);
        // Highest cutoff: the solver ceiling of the ladders, w * step <= 0.7.
        const double top = card == af::CARD_SVF ? 0.0 : 0.7 * kNative * oversampling * steps / (2.0 * 3.14159265358979);
        std::printf("%-5s %dx   %-5d %10.0f %10.0f", kCardNames[card], oversampling, steps, us, top);
        for (int c = 0; c < 3; ++c) {
          const double hz = SelfOscillationHz(card, oversampling, steps, cutoffs[c]);
          if (hz > 0.0 && reference[c] > 0.0) {
            std::printf(" %8.1f", 1200.0 * std::log2(hz / reference[c]));
          } else {
            std::printf(" %8s", "-");
          }
        }
        std::printf(" %9.1f %9.1f\n", AliasingDb(card, oversampling, steps, 0),
                    AliasingDb(card, oversampling, steps, 128));
      }
    }
  }
  return 0;
}
