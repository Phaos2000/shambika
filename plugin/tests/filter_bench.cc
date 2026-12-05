// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

// Cost and accuracy of the three filter cards at different internal rates.
// Not a test: it prints the numbers behind the oversampling decision.
//
//   ambika_filter_bench
//   ambika_filter_bench audit
//   ambika_filter_bench fold     (ctest ambika_filter_fold)
//   ambika_filter_bench whistle
//   ambika_filter_bench whistle-table > ../engine/ambika_whistle_table.h
//   ambika_filter_bench idle
//
// Part 1 times AnalogVoice, the real per-voice path (DAC, filter, VCA, DC
// blocker), at 1x, 2x and 4x the firmware's 39.2 kHz. Part 2 runs the filter
// alone at each rate and solver step count and reports cost, the highest
// cutoff the solver allows, the pitch of the self-oscillation against a
// finely stepped reference, and the aliasing of a loud sine.
//
// "audit" prints what the built model does at the shipped rate (2x), one
// "name arguments value" line per measurement: where the cutoff really sits,
// where each card starts to oscillate, the VCA law, the smoothing corners.
// docs/filters/tools/audit.js compares these lines with the figures it
// derives from the schematics.
//
// "whistle" prints how far the self-oscillation of the two ladders sits from
// the cutoff law, in cents, against resonance and cutoff, at 2x and 4x and
// with the in-tune whistle addition off and on, at points between those of
// the correction table. "whistle-table" prints that table as the header
// ambika_whistle_table.h; run it again after any change to the 4P or SMR4
// model (it measures with the addition off, so it does not depend on the
// table it replaces).

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#if defined(__i386__) || defined(__x86_64__) || defined(_M_IX86) || defined(_M_X64)
#include <pmmintrin.h>
#include <xmmintrin.h>
#endif

#include "ambika_filters.h"
#include "analog.h"
#include "engine.h"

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

// ---- Audit mode ------------------------------------------------------------

const int kAuditOversampling = 2;   // as shipped
const double kAuditRate = kNative * kAuditOversampling;

struct Tone { double gain; double peak; };

// Response to a steady sine after settling: gain at that frequency (by
// correlation over whole cycles, so harmonics and noise drop out) and peak.
Tone MeasureTone(Filter* f, double hz, double volts) {
  const double cycles = std::max(4.0, std::ceil(0.3 * hz));
  const long settle = static_cast<long>(cycles * kAuditRate / hz);
  const long n = std::lround(cycles * kAuditRate / hz);
  double re = 0.0, im = 0.0, peak = 0.0;
  for (long i = 0; i < settle + n; ++i) {
    const double phase = 2.0 * af::kPi * hz * static_cast<double>(i) / kAuditRate;
    const double s = std::sin(phase);
    const double y = f->Step(static_cast<float>(volts * s));
    if (i >= settle) {
      re += y * s;
      im += y * std::cos(phase);
      peak = std::max(peak, std::fabs(y));
    }
  }
  return { 2.0 * std::sqrt(re * re + im * im) / (static_cast<double>(n) * volts), peak };
}

Tone ToneThrough(int card, int cutoff, int resonance, double hz, double volts, int mode = 0,
                 bool two_pole = false, int level = 255) {
  Filter f(card, kAuditOversampling, AnalogVoice::kSolverSteps, cutoff, resonance);
  f.filter.SetTwoPole(two_pole);
  f.filter.SetControls(static_cast<uint8_t>(cutoff), static_cast<uint8_t>(resonance),
                       static_cast<uint8_t>(mode), static_cast<float>(level) / 255.0f);
  return MeasureTone(&f, hz, volts);
}

// Gain of the output stage alone with the VCA fully open.
double FullLevelGain(int card) {
  return card == af::CARD_SVF ? std::pow(10.0, -static_cast<double>(af::SvfVcaAttenuation(1.0f)))
                              : af::ConstantsFor(static_cast<af::Card>(card)).vca_gain;
}

// Where the cutoff really sits at resonance 0: the frequency at which the
// low-pass gain equals what theory gives at the cutoff (four equal poles:
// 1/4; the SVF: 1 over its damping).
double MeasuredCutoffHz(int card, int cutoff) {
  const double target = FullLevelGain(card)
                        * (card == af::CARD_SVF ? 1.0 / af::SvfDamping(0.0f) : 0.25);
  const double law = af::CutoffToHz(static_cast<af::Card>(card), cutoff);
  double lo = law / 2.0, hi = law * 2.0;
  for (int i = 0; i < 30; ++i) {
    const double mid = std::sqrt(lo * hi);
    if (ToneThrough(card, cutoff, 0, mid, 0.05).gain > target) lo = mid; else hi = mid;
  }
  return std::sqrt(lo * hi);
}

// After a small kick, does the ringing grow? Compares the energy of two
// half-second windows, so it finds the point where the damping changes sign
// rather than the point where the oscillation has become loud.
bool Grows(int card, int cutoff, int resonance) {
  Filter f(card, kAuditOversampling, AnalogVoice::kSolverSteps, cutoff, resonance);
  const long rate = static_cast<long>(kAuditRate);
  double a = 0.0, b = 0.0;
  for (long i = 0; i < rate * 3 / 2; ++i) {
    const double y = f.Step(i < 16 ? 0.1f : 0.0f);
    if (i >= rate) b += y * y; else if (i >= rate / 2) a += y * y;
  }
  // The floor keeps a ring that has already died away (two windows of the
  // noise trace inside the model, which differ by chance) from counting as
  // growth.
  const double rms = std::sqrt(b / (rate / 2.0));
  return (b > 1.05 * a && rms > 1e-4) || rms > 0.05;
}

int OnsetByte(int card, int cutoff) {
  int lo = 1, hi = 255;
  if (!Grows(card, cutoff, hi)) return 0;
  while (hi - lo > 1) {
    const int mid = (lo + hi) / 2;
    if (Grows(card, cutoff, mid)) hi = mid; else lo = mid;
  }
  return hi;
}

// Self-oscillation with no input: pitch, rms and peak of the last half second.
void SelfOscillation(int card, int cutoff, int resonance, double* hz, double* rms, double* peak) {
  Filter f(card, kAuditOversampling, AnalogVoice::kSolverSteps, cutoff, resonance);
  const long rate = static_cast<long>(kAuditRate);
  double sum = 0.0, top = 0.0, first = -1.0, last = -1.0, previous = 0.0;
  long crossings = 0;
  for (long i = 0; i < 3 * rate; ++i) {
    const double y = f.Step(0.0f);
    if (i >= 5 * rate / 2) {
      sum += y * y;
      top = std::max(top, std::fabs(y));
      if (previous < 0.0 && y >= 0.0) {
        const double at = static_cast<double>(i) - y / (y - previous);
        if (first < 0.0) first = at; else ++crossings;
        last = at;
      }
    }
    previous = y;
  }
  *hz = crossings > 0 ? crossings * kAuditRate / (last - first) : 0.0;
  *rms = std::sqrt(sum / (rate / 2.0));
  *peak = top;
}

// Corner of a one-pole smoothing from how much of the remaining distance is
// left after "ticks" more control ticks (one tick per two samples).
double CornerFromRemainders(double first, double later, int ticks) {
  return -std::log(later / first) * kNative / (2.0 * af::kPi * ticks);
}

// Corner of the cutoff smoothing, from the control voltage (the logarithm of
// the cutoff) after a two-octave step.
double CutoffSmoothingHz(int card) {
  Filter f(card, kAuditOversampling, AnalogVoice::kSolverSteps, 96, 0);
  for (int i = 0; i < 8000; ++i) f.Step(0.0f);
  const double start = std::log2(f.filter.cutoff_hz());
  f.filter.SetControls(144, 0, 0, 1.0f);
  const int ticks = 8;
  double first = 0.0, later = 0.0;
  for (int i = 1; i <= 1 + 2 * ticks; ++i) {
    f.Step(0.0f);
    const double left = 1.0 - (std::log2(f.filter.cutoff_hz()) - start) / 2.0;
    if (i == 1) first = left;
    later = left;
  }
  return CornerFromRemainders(first, later, ticks);
}

// Corner of the VCA smoothing, from a level step 64 -> 255 on a DC input.
// SVF: the RC sits on a decibel-linear pin, so the logarithm of the output
// is what moves exponentially; on the other cards the output itself.
double VcaSmoothingHz(int card) {
  Filter f(card, kAuditOversampling, AnalogVoice::kSolverSteps, 255, 0);
  f.filter.SetControls(255, 0, 0, 64.0f / 255.0f);
  double y = 0.0;
  for (int i = 0; i < 8000; ++i) y = f.Step(0.5f);
  const bool log_domain = card == af::CARD_SVF;
  const double from = log_domain ? std::log(y) : y;
  // The end value, from a second filter left to settle at full level.
  Filter settled(card, kAuditOversampling, AnalogVoice::kSolverSteps, 255, 0);
  double end = 0.0;
  for (int i = 0; i < 16000; ++i) end = settled.Step(0.5f);
  const double to = log_domain ? std::log(end) : end;
  f.filter.SetControls(255, 0, 0, 1.0f);
  const int ticks = 4;
  double first = 0.0, later = 0.0;
  for (int i = 1; i <= 1 + 2 * ticks; ++i) {
    y = f.Step(0.5f);
    const double left = 1.0 - ((log_domain ? std::log(y) : y) - from) / (to - from);
    if (i == 1) first = left;
    later = left;
  }
  return CornerFromRemainders(first, later, ticks);
}

int Audit() {
  std::printf("# ambika_filter_bench audit: %dx oversampling, %d solver steps\n", kAuditOversampling,
              AnalogVoice::kSolverSteps);
  for (int card = 0; card < af::CARD_COUNT; ++card) {
    const char* name = kCardNames[card];
    const af::Card id = static_cast<af::Card>(card);
    const double fc = af::CutoffToHz(id, 120);
    std::printf("law_hz %s 0 %.4f\n", name, af::CutoffToHz(id, 0));
    for (int cutoff : { 72, 120, 168, 216, 240 }) {
      std::printf("cutoff_hz %s %d %.3f\n", name, cutoff, MeasuredCutoffHz(card, cutoff));
    }
    for (int cutoff : { 72, 120, 216 }) {
      std::printf("onset_byte %s %d %d\n", name, cutoff, OnsetByte(card, cutoff));
    }
    for (int cutoff : { 72, 120, 168 }) {
      double hz, rms, peak;
      SelfOscillation(card, cutoff, 252, &hz, &rms, &peak);
      std::printf("selfosc_hz %s %d %.3f\n", name, cutoff, hz);
      if (cutoff == 120) {
        std::printf("selfosc_rms %s %d %.4f\n", name, cutoff, rms);
        std::printf("selfosc_peak %s %d %.4f\n", name, cutoff, peak);
      }
    }
    // Slope: low-pass gain around the cutoff, resonance 0.
    for (double ratio : { 0.125, 1.0, 2.0, 4.0 }) {
      std::printf("lowpass_gain %s %.3f %.6f\n", name, ratio,
                  ToneThrough(card, 120, 0, fc * ratio, 0.05).gain / FullLevelGain(card));
    }
    // Gain at the cutoff with some resonance (small signal).
    for (int resonance : { 64, 128 }) {
      std::printf("resonant_gain %s %d %.6f\n", name, resonance,
                  ToneThrough(card, 120, resonance, fc, 0.002).gain / FullLevelGain(card));
    }
    // VCA law: gain of a small 200 Hz sine against the level byte.
    for (int level : { 0, 16, 64, 128, 192, 255 }) {
      std::printf("vca_gain %s %d %.6f\n", name, level, ToneThrough(card, 255, 0, 200.0, 0.05, 0, false, level).gain);
    }
    // Output stage: peak of a full-level 100 Hz sine with the VCA open.
    std::printf("full_level_peak %s 0 %.4f\n", name, ToneThrough(card, 255, 0, 100.0, af::kDacVolts).peak);
    std::printf("cutoff_smoothing_hz %s 0 %.2f\n", name, CutoffSmoothingHz(card));
    std::printf("vca_smoothing_hz %s 0 %.2f\n", name, VcaSmoothingHz(card));
    if (card == af::CARD_SVF) {
      for (int mode = 0; mode < 4; ++mode) {
        for (double ratio : { 0.125, 1.0, 8.0 }) {
          std::printf("svf_mode_gain %d %.3f %.6f\n", mode, ratio,
                      ToneThrough(card, 120, 0, fc * ratio, 0.05, mode).gain / FullLevelGain(card));
        }
      }
    } else {
      // Loudness feedforward: passband gain with the loop gain near 3, from
      // below its coupling corner to well above it.
      const int resonance = card == af::CARD_4P ? 118 : 158;
      for (double hz : { 8.0, 33.0, 71.0, 500.0 }) {
        std::printf("feedforward_gain %s %.0f %.6f\n", name, hz,
                    ToneThrough(card, 240, resonance, hz, 0.02).gain / FullLevelGain(card));
      }
    }
    if (card == af::CARD_SMR4) {
      for (double ratio : { 1.0, 4.0 }) {
        std::printf("two_pole_gain SMR4 %.3f %.6f\n", ratio,
                    ToneThrough(card, 120, 0, fc * ratio, 0.05, 0, true).gain / FullLevelGain(card));
      }
    }
  }
  return 0;
}

// Self-oscillation after a small kick: cents against the cutoff law and the
// level, measured once the oscillation has settled (3 s and 1000 cycles at
// least), over 1 s and 60 cycles at least.
void Whistle(int card, int oversampling, int cutoff, int resonance, bool tuned, double* cents, double* rms) {
  Filter f(card, oversampling, AnalogVoice::kSolverSteps, cutoff, resonance);
  f.filter.SetTunedWhistle(tuned);
  const double rate = kNative * oversampling;
  const double law = af::CutoffToHz(static_cast<af::Card>(card), cutoff);
  const long settle = static_cast<long>(rate * std::max(3.0, 1000.0 / law));
  const long measure = static_cast<long>(rate * std::max(1.0, 60.0 / law));
  const long kick = static_cast<long>(rate / (4.0 * law));
  double sum = 0.0, first = -1.0, last = -1.0, previous = 0.0;
  long crossings = 0;
  for (long i = 0; i < settle + measure; ++i) {
    const double y = f.Step(i < kick ? 0.25f : 0.0f);
    if (i >= settle) {
      sum += y * y;
      if (previous < 0.0 && y >= 0.0) {
        const double at = static_cast<double>(i) - y / (y - previous);
        if (first < 0.0) first = at; else ++crossings;
        last = at;
      }
    }
    previous = y;
  }
  const double hz = crossings > 0 ? crossings * rate / (last - first) : 0.0;
  *rms = std::sqrt(sum / measure);
  *cents = hz > 0.0 ? 1200.0 * std::log2(hz / law) : 0.0;
}

// The grid of the correction table. Rows are cutoff values at 2x, a quarter
// of an octave apart. The solver step is 1 / VoiceFilter::kCoreRate at 2x and
// 4x alike; the lowest rows are measured at 8x with two solver steps one
// octave up, which is the same cutoff per solver step. Columns are resonance values from the onset of oscillation to 255.
struct WhistleGrid { int card; const char* name; int top_cutoff; int first_byte; int byte_step; int columns; };
const int kWhistleRows = 41;
const int kWhistleCutoffStep = 6;
const WhistleGrid kWhistleGrids[] = {
  { af::CARD_4P, "4P", 250, 159, 3, 33 },
  { af::CARD_SMR4, "Smr4", 241, 211, 4, 12 },
};
const double kNoWhistle = 0.02;  // volts rms: below this nothing oscillates

int WhistleCheck() {
  std::printf("# ambika_filter_bench whistle: card rate switch cutoff resonance cents rms\n");
  for (const WhistleGrid& grid : kWhistleGrids) {
    const int from = grid.card == af::CARD_4P ? 157 : 201;
    const int step = grid.card == af::CARD_4P ? 7 : 6;
    for (int oversampling : { 2, 4 }) {
      for (int tuned = 0; tuned < 2; ++tuned) {
        for (int cutoff = 24; cutoff <= 252; cutoff += 12) {
          for (int resonance = from; resonance <= 255; resonance += step) {
            double cents, rms;
            Whistle(grid.card, oversampling, cutoff, resonance, tuned != 0, &cents, &rms);
            std::printf("whistle %s %dx %s %d %d %.2f %.4f\n", kCardNames[grid.card], oversampling,
                        tuned ? "on" : "off", cutoff, resonance, cents, rms);
          }
        }
      }
    }
  }
  return 0;
}

int WhistleHeader() {
  std::printf(
      "// Generated by \"ambika_filter_bench whistle-table\" from the filter model in\n"
      "// ambika_filters.h with the in-tune whistle off. Do not edit; generate it\n"
      "// again after any change to the 4P or SMR4 model.\n"
      "//\n"
      "// Pitch of the self-oscillation against the cutoff law, in cents.\n"
      "// Rows: cutoff in radians per solver step, x = 2^(Log2X0 + row / 4).\n"
      "// Columns: resonance value 0..255, FirstByte + ByteStep * column.\n"
      "// A cell where nothing oscillates yet continues its row's trend.\n"
      "\n"
      "#ifndef AMBIKA_PLUGIN_AMBIKA_WHISTLE_TABLE_H_\n"
      "#define AMBIKA_PLUGIN_AMBIKA_WHISTLE_TABLE_H_\n"
      "\n"
      "namespace ambika_filters {\n"
      "\n"
      "const int kWhistleRows = %d;\n"
      "const float kWhistleRowsPerOctave = %.1ff;\n",
      kWhistleRows, 24.0 / kWhistleCutoffStep);
  for (const WhistleGrid& grid : kWhistleGrids) {
    const int low_cutoff = grid.top_cutoff - kWhistleCutoffStep * (kWhistleRows - 1);
    const double x0 = 2.0 * af::kPi * af::CutoffToHz(static_cast<af::Card>(grid.card), low_cutoff)
                      / af::VoiceFilter::kCoreRate;
    std::printf("\nconst int kWhistle%sColumns = %d;\n", grid.name, grid.columns);
    std::printf("const float kWhistle%sLog2X0 = %.6ff;\n", grid.name, std::log2(x0));
    std::printf("const float kWhistle%sFirstByte = %d.0f;\n", grid.name, grid.first_byte);
    std::printf("const float kWhistle%sByteStep = %d.0f;\n", grid.name, grid.byte_step);
    std::printf("const float kWhistle%s[kWhistleRows][kWhistle%sColumns] = {\n", grid.name, grid.name);
    std::vector<double> cents(static_cast<size_t>(grid.columns)), rms(static_cast<size_t>(grid.columns));
    for (int row = 0; row < kWhistleRows; ++row) {
      const int cutoff = low_cutoff + kWhistleCutoffStep * row;
      const bool low = cutoff < 48;
      for (int column = 0; column < grid.columns; ++column) {
        Whistle(grid.card, low ? 8 : 2, low ? cutoff + 24 : cutoff, grid.first_byte + grid.byte_step * column,
                false, &cents[column], &rms[column]);
      }
      // Under the onset: the cell next to the oscillating ones continues their
      // line, any further ones repeat it.
      bool continued = false;
      for (int column = grid.columns - 2; column >= 0; --column) {
        if (rms[column] >= kNoWhistle) continue;
        const bool line = !continued && column + 2 < grid.columns && rms[column + 1] >= kNoWhistle;
        cents[column] = line ? 2.0 * cents[column + 1] - cents[column + 2] : cents[column + 1];
        continued = true;
      }
      std::printf("  {");
      for (int column = 0; column < grid.columns; ++column) {
        std::printf("%s%.2ff", column == 0 ? " " : (column % 11 == 0 ? ",\n    " : ", "), cents[column]);
      }
      std::printf(" },  // cutoff %d at 2x\n", cutoff);
      std::fflush(stdout);
    }
    std::printf("};\n");
  }
  std::printf(
      "\n"
      "}  // namespace ambika_filters\n"
      "\n"
      "#endif  // AMBIKA_PLUGIN_AMBIKA_WHISTLE_TABLE_H_\n");
  return 0;
}

// Fold-back test (ctest ambika_filter_fold). Spectrum of one card, 10 Hz bands
// up to 20 kHz, dB against a full-scale sine. Input: 0 silence, 1 saw, 2
// square, 110 Hz, through the 8-bit DAC and its hold.
std::vector<double> FoldSpectrum(int card, bool two_pole, int oversampling, int steps, int input,
                                 int cutoff, int resonance, int mode) {
  Filter f(card, oversampling, steps, cutoff, resonance);
  f.filter.SetTwoPole(two_pole);
  f.filter.SetControls(static_cast<uint8_t>(cutoff), static_cast<uint8_t>(resonance),
                       static_cast<uint8_t>(mode), 1.0f);
  const double rate = kNative * oversampling;
  const size_t n = static_cast<size_t>(1) << static_cast<int>(std::ceil(std::log2(rate * 0.8)));
  std::vector<std::complex<double>> x(n);
  double phase = 0.0;
  float held = 0.0f;
  for (long i = -static_cast<long>(rate); i < static_cast<long>(n); ++i) {
    if (((i % oversampling) + oversampling) % oversampling == 0) {
      phase += 110.0 / kNative;
      phase -= std::floor(phase);
      const double v = input == 1 ? 2.0 * phase - 1.0 : input == 2 ? (phase < 0.5 ? 1.0 : -1.0) : 0.0;
      held = static_cast<float>(std::round(v * 127.0) / 128.0 * af::kDacVolts);
    }
    const double y = f.Step(held) / af::kDacVolts;
    if (i >= 0) x[static_cast<size_t>(i)] = y * (0.5 - 0.5 * std::cos(2.0 * af::kPi * i / n));
  }
  Fft(x);
  std::vector<double> band(2000, 1e-30);
  for (size_t k = 1; k < n / 2; ++k) {
    const double hz = k * rate / n;
    // Hann: a full-scale sine sums to 1.5 / 16 over its three bins.
    if (hz < 20000.0) band[static_cast<size_t>(hz / 10.0)] += std::norm(x[k]) / (double(n) * n) * 16.0 / 1.5;
  }
  for (double& b : band) b = 10.0 * std::log10(b);
  return band;
}

// A folded line is a band below 19 kHz more than 6 dB louder than anything in
// the reference within 150 Hz of it. The loudest one, dB.
double LoudestFold(const std::vector<double>& b, const std::vector<double>& ref, double* at_hz) {
  double worst = -300.0;
  *at_hz = 0.0;
  for (int i = 10; i < 1900; ++i) {
    double near = -300.0;
    for (int j = std::max(0, i - 15); j <= std::min(1999, i + 15); ++j) near = std::max(near, ref[j]);
    if (b[i] > near + 6.0 && b[i] > worst) {
      worst = b[i];
      *at_hz = i * 10.0 + 5.0;
    }
  }
  return worst;
}

// Every card at full cutoff and high resonance, silent and driven with a full
// level saw or square, at 2x and 4x against a 16x reference: no folded line
// below 19 kHz may be louder than -50 dB.
int FoldCheck() {
  struct Case { const char* name; int card; bool two_pole; int input; int cutoff, resonance, mode; };
  const Case cases[] = {
    { "SVF HP res 255", af::CARD_SVF, false, 0, 255, 255, 2 },
    { "SVF HP res 255 saw", af::CARD_SVF, false, 1, 255, 255, 2 },
    { "SVF HP res 200 saw", af::CARD_SVF, false, 1, 255, 200, 2 },
    { "SVF LP res 255", af::CARD_SVF, false, 0, 255, 255, 0 },
    { "SVF BP res 255", af::CARD_SVF, false, 0, 255, 255, 1 },
    { "SVF BP res 200 square", af::CARD_SVF, false, 2, 255, 200, 1 },
    { "4P res 255", af::CARD_4P, false, 0, 255, 255, 0 },
    { "4P res 200 square", af::CARD_4P, false, 2, 255, 200, 0 },
    { "SMR4 res 255", af::CARD_SMR4, false, 0, 255, 255, 0 },
    { "SMR4 res 200 square", af::CARD_SMR4, false, 2, 255, 200, 0 },
    { "SMR4 2-pole res 255", af::CARD_SMR4, true, 0, 255, 255, 0 },
  };
  int failures = 0;
  for (const Case& c : cases) {
    const auto ref = FoldSpectrum(c.card, c.two_pole, 16, 2, c.input, c.cutoff, c.resonance, c.mode);
    for (int oversampling : { 2, 4 }) {
      const auto b = FoldSpectrum(c.card, c.two_pole, oversampling, AnalogVoice::kSolverSteps, c.input,
                                  c.cutoff, c.resonance, c.mode);
      double at = 0.0;
      const double db = LoudestFold(b, ref, &at);
      const bool ok = db < -50.0;
      failures += ok ? 0 : 1;
      if (db < -250.0) {
        std::printf("%s  %-24s %dx  no folded line\n", ok ? "ok  " : "FAIL", c.name, oversampling);
      } else {
        std::printf("%s  %-24s %dx  loudest folded line %.1f dB at %.0f Hz\n", ok ? "ok  " : "FAIL", c.name,
                    oversampling, db, at);
      }
    }
  }
  std::printf("%d failure(s)\n", failures);
  return failures == 0 ? 0 : 1;
}

// "idle": the whole engine at 48 kHz in 512-sample blocks with no note
// sounding, as a host sees it: percent of one core per real-time second.
// Measured from a fresh engine and again after a chord has been played and
// released, with all six voices on each card type, and with the chord held.
int IdleBench() {
  // As in the plugin (juce::ScopedNoDenormals): denormals flushed to zero.
#if defined(__i386__) || defined(__x86_64__) || defined(_M_IX86) || defined(_M_X64)
  _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
  _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#elif (defined(__aarch64__) || defined(__arm64__)) && (defined(__clang__) || defined(__GNUC__))
  // AArch64 uses FPCR.FZ rather than x86 MXCSR's FTZ/DAZ bits. This
  // matches JUCE's native denormal control; existing x86 timing is unchanged.
  uint64_t fpcr = 0;
  __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
  fpcr |= uint64_t{1} << 24;
  __asm__ volatile("msr fpcr, %0" : : "r"(fpcr));
#else
  std::fprintf(stderr, "Idle benchmark requires native denormal control on this architecture.\n");
  return 2;
#endif
  const double rate = 48000.0;
  const int block = 512;
  std::vector<float> left(block), right(block);
  auto run = [&](ambika::plugin::Engine& engine, double seconds) {
    const int blocks = static_cast<int>(seconds * rate / block);
    const auto start = std::chrono::steady_clock::now();
    for (int b = 0; b < blocks; ++b) engine.Render(left.data(), right.data(), block);
    const auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(end - start).count() / seconds * 100.0;
  };
  std::printf("%-5s %14s %14s %14s\n", "card", "fresh idle %", "after notes %", "playing %");
  for (int card = 0; card < af::CARD_COUNT; ++card) {
    double fresh = 1e9, after = 1e9, playing = 1e9;
    for (int repeat = 0; repeat < 3; ++repeat) {
      static ambika::plugin::Engine engine;
      engine.Init(rate);
      for (uint8_t v = 0; v < ambika::plugin::kNumVoices; ++v) engine.SetVoiceCard(v, card, false);
      run(engine, 0.5);
      fresh = std::min(fresh, run(engine, 5.0));
      for (uint8_t n : { 48, 52, 55, 60, 64, 67 }) engine.NoteOn(0, n, 100);
      playing = std::min(playing, run(engine, 2.0));
      for (uint8_t n : { 48, 52, 55, 60, 64, 67 }) engine.NoteOff(0, n);
      run(engine, 3.0);
      after = std::min(after, run(engine, 5.0));
    }
    std::printf("%-5s %14.3f %14.3f %14.3f\n", kCardNames[card], fresh, after, playing);
  }
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1 && std::strcmp(argv[1], "fold") == 0) return FoldCheck();
  if (argc > 1 && std::strcmp(argv[1], "audit") == 0) return Audit();
  if (argc > 1 && std::strcmp(argv[1], "whistle") == 0) return WhistleCheck();
  if (argc > 1 && std::strcmp(argv[1], "whistle-table") == 0) return WhistleHeader();
  if (argc > 1 && std::strcmp(argv[1], "idle") == 0) return IdleBench();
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
