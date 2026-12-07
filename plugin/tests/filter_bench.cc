// Modified 2026 by Phaos: new file, part of Shambika (based on eureka).

// Cost and accuracy of the three filter cards at different internal rates.
// Not a test: it prints the numbers behind the oversampling decision.
//
//   ambika_filter_bench
//   ambika_filter_bench audit
//   ambika_filter_bench fold     (ctest ambika_filter_fold)
//   ambika_filter_bench whistle
//   ambika_filter_bench whistle-table > ../engine/ambika_whistle_table.h
//   ambika_filter_bench whistle-table Smr4  (regenerate just this card's declarations)
//   ambika_filter_bench smr4-resonance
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
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#include <string>

#if defined(_M_X64) || defined(__SSE2__)
#include <pmmintrin.h>
#include <xmmintrin.h>
#define BENCH_FTZ_DAZ() (_MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON), _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON))
#else
#define BENCH_FTZ_DAZ() ((void) 0)  // Apple silicon: no MXCSR
#endif

#include "ambika_filters.h"
#include "analog.h"
#include "engine.h"
#include "voicecard/resources.h"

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
  Filter(int card, int oversampling_, int steps, int cutoff, int resonance, double nativeRate = kNative)
      : oversampling(oversampling_) {
    filter.Init(nativeRate * oversampling, nativeRate, steps);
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
bool Grows(int card, int cutoff, int resonance, int os = kAuditOversampling,
           double nativeRate = kNative, bool twoPole = false) {
  Filter f(card, os, AnalogVoice::kSolverSteps, cutoff, resonance, nativeRate);
  f.filter.SetTwoPole(twoPole);
  const long rate = std::lround(nativeRate * os);
  double a = 0.0, b = 0.0;
  for (long i = 0; i < rate * 3 / 2; ++i) {
    const double y = f.Step(i < 8 * os ? 0.1f : 0.0f);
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

// Complex response to a coherent small-signal sine. Retain phase as well as
// magnitude: the old RMS-only audits could not detect a reversed output.
std::complex<double> ComplexResponse(af::Card card, int os, int cv, int res,
                                     int mode, bool two, double hz) {
  Filter f(card, os, AnalogVoice::kSolverSteps, cv, res);
  f.filter.SetTwoPole(two);
  f.filter.SetControls(cv, res, mode, 1.0f);
  const double rate = kNative * os;
  const int n = 16384 * os;
  const double volts = 0.01;
  const double cycles = std::round(hz * n / rate);
  std::complex<double> sum{};
  for (int i = -n; i < n; ++i) {
    const double phase = 2 * af::kPi * cycles * i / n;
    const double s = std::sin(phase), c = std::cos(phase);
    const double y = f.Step(static_cast<float>(volts * s));
    if (i >= 0) sum += y * std::complex<double>(s,c);
  }
  return sum * (2.0 / (n * volts));
}

// Original SVF: three inverting op-amp stages, with the final VCA op-amp
// inverting once more. Thus BP/LP = -s, HP/LP = s^2, where s=j*f/fc.
// SMR4: four inverting OTA-C stages; the even-stage taps share polarity.
int SvfSmrParity() {
  int failures=0, cases=0;
  double vcaError=0, bpError=0, hpError=0, smrError=0;
  for (int n=0; n<256; ++n) {
    const double expected=ambika::lut_res_vca_linearization[n] * (0.001/0.066) * (5000.0/5470.0) / 10.0;
    // 33 mV/dB -> 0.66 V per decade of amplitude attenuation.
    const double actual=af::SvfVcaAttenuation(n/255.0f);
    vcaError=std::max(vcaError,std::abs(actual-expected));
    if (std::abs(actual-expected)>1e-6) ++failures;
    ++cases;
  }
  std::printf("SVF DAC: max attenuation error %.9f decades\n",vcaError);
  for (int os : {2,4})
    for (int cv : {96,144,192,216})
      for (int res : {0,64,128}) {
        const double rate=kNative*os, n=16384.0*os;
        const double fc=af::CutoffToHz(af::CARD_SVF,cv);
        const double hz=std::round(fc*n/rate)*rate/n;
        const double core=rate*std::ceil(af::VoiceFilter::kCoreRate/rate-1e-9);
        const double ratio=std::tan(af::kPi*hz/core)/std::tan(af::kPi*fc/core);
        auto lp=ComplexResponse(af::CARD_SVF,os,cv,res,0,false,hz);
        auto bp=ComplexResponse(af::CARD_SVF,os,cv,res,1,false,hz)/lp;
        auto hp=ComplexResponse(af::CARD_SVF,os,cv,res,2,false,hz)/lp;
        const double be=std::abs(bp-std::complex<double>(0,-ratio));
        const double he=std::abs(hp-std::complex<double>(-ratio*ratio,0));
        bpError=std::max(bpError,be); hpError=std::max(hpError,he);
        if (be>0.0002 || he>0.0002) ++failures;
        ++cases;
        const double sf=af::CutoffToHz(af::CARD_SMR4,cv);
        const double shz=std::round(sf*n/rate)*rate/n;
        const auto l4=ComplexResponse(af::CARD_SMR4,os,cv,res,0,false,shz);
        const auto l2=ComplexResponse(af::CARD_SMR4,os,cv,res,0,true,shz);
        const std::complex<double> p(1,shz/sf);
        const double se=std::abs(l2/l4-p*p)/std::abs(p*p);
        smrError=std::max(smrError,se);
        if (se>0.0003) ++failures;
        ++cases;
        std::printf("%dx CV%d R%d SVF BP/LP %.5f %+.5fi HP/LP %.5f %+.5fi SMR4 tap relative error %.5f\n",
                    os,cv,res,bp.real(),bp.imag(),hp.real(),hp.imag(),se);
      }
  std::printf("SVF phase max BP %.7f HP %.7f; SMR4 tap max relative error %.7f; %d cases, %d failures\n",
              bpError,hpError,smrError,cases,failures);
  return failures?1:0;
}

// Independent small-signal circuit equations, plus a convergence comparison
// at 8x and 32x native rate. These are nominal circuit/model comparisons,
// NOT physical measurements; they deliberately exclude the 4P card.
int SvfSmrReference() {
  double worst[5]={};
  int cases=0, failures=0;
  for (int kind=0; kind<5; ++kind) {
    const auto card=kind<3?af::CARD_SVF:af::CARD_SMR4;
    const int mode=kind<3?kind:0;
    const bool two=kind==3;
    for(int cv : {96,144,192,216})
      for(int res : {0,64,128})
        for(double multiple : {0.25,1.0,2.0}) {
          const double fc=af::CutoffToHz(card,cv);
          const double hz=std::round(fc*multiple*16384/kNative)*kNative/16384;
          if(hz>8000) continue;
          const std::complex<double> s(0,hz/fc);
          const std::complex<double> j(0,hz);
          const auto& constants=af::ConstantsFor(card);
          const auto input=j/(j+double(constants.input_hp_hz));
          const auto output=j/(j+double(constants.output_hp_hz))
                            * double(constants.output_lp_hz)/(j+double(constants.output_lp_hz));
          std::complex<double> expected;
          if(card==af::CARD_SVF) {
            const double damp=2.2*std::pow(10.0,-1.894*res/255.0)-0.1;
            const auto numerator=mode==1?-s:mode==2?s*s:std::complex<double>(1,0);
            expected=input*output*numerator/(s*s+damp*s+1.0)
                      * std::pow(10.0,-double(af::SvfVcaAttenuation(1.0f)));
          } else {
            const double k=(1.0/11.0)*19.2*(5.0/18000.0)*10000.0*res/255.0;
            const auto p=1.0+s;
            const auto ff=j/(j+70.8);
            expected=output*1.185*(input+0.237*k*ff)/(p*p*p*p+k);
            if(two) expected*=p*p;
          }
          const auto measured=ComplexResponse(card,2,cv,res,mode,two,hz);
          const double error=20.0*std::log10(std::abs(measured)/std::abs(expected));
          worst[kind]=std::max(worst[kind],std::abs(error));
          if(!std::isfinite(error) || std::abs(error)>0.2) ++failures;
          ++cases;
        }
  }
  std::printf("Nominal circuit magnitude: %d cases, %d outside 0.2 dB\n",cases,failures);
  for(int i=0;i<5;++i) std::printf("%s worst magnitude error %.5f dB\n",
      i==0?"SVF LP":i==1?"SVF BP":i==2?"SVF HP":i==3?"SMR4 2P":"SMR4 4P",worst[i]);
  auto oscillation=[](af::Card card,bool two,int cv,int os) {
    const double rate=kNative*os;
    af::VoiceFilter f;
    f.Init(rate,kNative,1); f.SetCard(card); f.SetTwoPole(two);
    f.SetControls(cv,252,0,1.0f);
    const int settle=int(rate*0.75), measure=int(rate*0.35);
    double first=-1,last=-1,ss=0; int count=0; float previous=0;
    for(int i=-settle;i<measure;++i) {
      if(i%os==0) f.Tick();
      const float y=f.Process(0);
      if(i>=0) {
        ss+=double(y)*y;
        if(i>0 && previous<=0 && y>0) {
          const double at=i-1+double(previous)/(previous-y);
          if(first<0) first=at;
          last=at; ++count;
        }
      }
      previous=y;
    }
    return std::pair<double,double>(count>1?(count-1)*rate/(last-first):0,
                                     std::sqrt(ss/measure));
  };
  for(int kind : {0,3,4})
    for(int cv : {120,168,216,240}) {
      const auto card=kind==0?af::CARD_SVF:af::CARD_SMR4;
      const auto a=oscillation(card,kind==3,cv,8);
      const auto b=oscillation(card,kind==3,cv,32);
      const double cents=a.first>0&&b.first>0?1200*std::log2(a.first/b.first):9999;
      const double db=a.second>0&&b.second>0?20*std::log10(a.second/b.second):9999;
      std::printf("Convergence %s CV%d 8x %.3fHz %.5fVrms 32x %.3fHz %.5fVrms delta %+.3fc %+.3fdB\n",
          kind==0?"SVF LP":kind==3?"SMR4 2P":"SMR4 4P",cv,a.first,a.second,b.first,b.second,cents,db);
    }
  return failures?1:0;
}

// Forced response below the SMR4 oscillation threshold. R0 at the same tap
// and frequency removes the shared VCA gain, output RCs and decimator delay.
// The measured quantity is the complex resonant gain relative to that control.
constexpr double kSmrFeedbackDivider = 1000.0 / 11000.0;
constexpr double kSmrNominalLoop = kSmrFeedbackDivider * 19.2 * (5.0 / 18000.0) * 10000.0;
constexpr double kSmrNominalFeedforward = (220.0 / 10220.0) / kSmrFeedbackDivider;
constexpr double kSmrWindowSeconds = 6125.0 / 39200.0;  // 81 cycles at 518.4 Hz

struct SmrForcedMeasurement {
  std::complex<double> gain;
  double amplitudeChange, windowChange;
};

SmrForcedMeasurement MeasureSmrResonance(int cv, int res, bool twoPole, int bin,
                                         double nativeRate, int os, int windowSamples) {
  const double rate = nativeRate * os;
  const double fc = 16.2 * std::exp2(cv / 24.0);
  // Slowest real pole of (1+s/w)^4 + k. Wait ten time constants, then
  // compare consecutive coherent windows to verify actual ring-up has ended.
  const double decay = 2 * af::kPi * fc * (1 - std::pow(kSmrNominalLoop * res / (4 * 255), 0.25));
  const int warmWindows = std::max(1, static_cast<int>(std::ceil(10 * rate / (decay * windowSamples))));
  constexpr double amplitude = 2e-6;  // stay in the linear region even at the sharpest peak
  Filter small(af::CARD_SMR4, os, AnalogVoice::kSolverSteps, cv, res, nativeRate);
  Filter large(af::CARD_SMR4, os, AnalogVoice::kSolverSteps, cv, res, nativeRate);
  Filter silence(af::CARD_SMR4, os, AnalogVoice::kSolverSteps, cv, res, nativeRate);
  for (Filter* f : {&small, &large, &silence}) f->filter.SetTwoPole(twoPole);
  std::vector<std::complex<double>> detector(windowSamples);
  std::vector<float> held(windowSamples);
  for (int i = 0; i < windowSamples; ++i) {
    const double phase = 2 * af::kPi * bin * i / windowSamples;
    detector[i] = {std::sin(phase), std::cos(phase)};
    held[i] = static_cast<float>(amplitude * detector[i - i % os].real());
  }
  std::complex<double> previous{}, quiet{}, loud{};
  for (int window = 0; window < warmWindows + 2; ++window) {
    previous = quiet;
    quiet = loud = 0.0;
    for (int i = 0; i < windowSamples; ++i) {
      // Same reset seed and controls. Subtract the response to excitation
      // noise at zero external input before normalizing the two drive levels.
      const double background = silence.Step(0.0f);
      const double y1 = small.Step(held[i]) - background;
      const double y2 = large.Step(2 * held[i]) - background;
      if (window >= warmWindows) {
        quiet += y1 * detector[i];
        loud += y2 * detector[i];
      }
    }
  }
  return {quiet * (2.0 / (amplitude * windowSamples)),
          std::abs(loud / (2.0 * quiet) - 1.0), std::abs(previous / quiet - 1.0)};
}

int SmrResonanceReference(double nativeRate, int os) {
  using Complex = std::complex<double>;
  // A whole number of DAC holds keeps consecutive windows phase coherent.
  const int windowSamples = static_cast<int>(std::lround(nativeRate * kSmrWindowSeconds)) * os;
  int failures = 0, cases = 0;
  struct Probe { int cv, bin, firstRes; };
  // At the pole and on its lower flank. Use frequencies low enough that
  // converter image leakage into the normalized measurement is negligible.
  for (const auto& probe : {Probe{120,81,192}, Probe{168,323,208}}) {
    const double hz = probe.bin * nativeRate * os / windowSamples;
    const double fc = 16.2 * std::exp2(probe.cv / 24.0);
    const Complex j(0.0, hz), p(1.0, hz / fc);
    const auto denominator = p * p * p * p;
    const auto input = j / (j + 1.0 / (2 * af::kPi * 10000 * 4.7e-6));
    const auto feedforward = j / (j + 1.0 / (2 * af::kPi * 10220 * 220e-9));
    const auto compensation = kSmrNominalFeedforward * feedforward / input;
    for (bool twoPole : {false, true}) {
      const auto control = MeasureSmrResonance(probe.cv, 0, twoPole, probe.bin, nativeRate, os, windowSamples);
      for (int res : {192, 208, 210}) {
        if (res < probe.firstRes) continue;
        const auto sample = MeasureSmrResonance(probe.cv, res, twoPole, probe.bin, nativeRate, os, windowSamples);
        const auto ratio = sample.gain / control.gain;
        const double k = kSmrNominalLoop * res / 255.0;
        // At either tap H(k)/H(0) = (1+k*compensation)*p^4/(p^4+k).
        const auto expected = (1.0 + k * compensation) * denominator / (denominator + k);
        const auto error = ratio / expected;
        const double db = 20 * std::log10(std::abs(error));
        const double degrees = std::arg(error) * (180.0 / af::kPi);
        const auto inferred = denominator * (1.0 - ratio) / (ratio - denominator * compensation)
                              * (255.0 / res);
        const bool valid = control.amplitudeChange < 0.002 && control.windowChange < 0.002 &&
                           sample.amplitudeChange < 0.002 && sample.windowChange < 0.002;
        const bool pass = valid && std::abs(db) < 0.2 && std::abs(degrees) < 1.0;
        std::printf("%s SMR4 LP%d CV%d R%d %.1f Hz: %+.4f dB %+.4f deg, inferred kMax %.6f%+.6fi, "
                    "drive/window relative %.6g/%.6g (R0 %.6g/%.6g)\n",
                    pass ? "ok" : "FAIL", twoPole ? 2 : 4, probe.cv, res, hz, db, degrees,
                    inferred.real(), inferred.imag(), sample.amplitudeChange, sample.windowChange,
                    control.amplitudeChange, control.windowChange);
        ++cases;
        if (!pass) ++failures;
      }
    }
  }
  // Four equal poles cross the imaginary axis at k=4. At a midrange
  // cutoff the adjacent PWM bytes settle within the existing growth windows.
  const int onset = static_cast<int>(std::ceil(4.0 * 255 / kSmrNominalLoop));
  for (bool twoPole : {false, true}) {
    const bool below = Grows(af::CARD_SMR4, 168, onset - 1, os, nativeRate, twoPole);
    const bool above = Grows(af::CARD_SMR4, 168, onset, os, nativeRate, twoPole);
    if (below || !above) ++failures;
    std::printf("%s SMR4 LP%d CV168 onset %d/%d: growing %d/%d\n",
                !below && above ? "ok" : "FAIL", twoPole ? 2 : 4, onset - 1, onset, below, above);
  }
  std::printf("SMR4 %.6f Hz %dx: %d nominal forced responses, 2 onset brackets, %d failures, component kMax %.6f\n",
              nativeRate, os, cases, failures, kSmrNominalLoop);
  return failures ? 1 : 0;
}

int SmrResonanceReference() {
  int failures = SmrResonanceReference(kNative, 2);  // retain the original 518.4 Hz regression
  for (int os : {ambika::plugin::Engine::kOversampling, ambika::plugin::Engine::kMaxOversampling})
    failures += SmrResonanceReference(ambika::plugin::Engine::kNativeSampleRate, os);
  return failures ? 1 : 0;
}

// Offline nonlinear component study. The Vishay BZX55C3V6 nominal macro
// model is a representative 3.6 V part, not an identified Ambika BOM part.
// Only its DC conduction is modeled here; junction capacitance is treated
// as a sensitivity range rather than claimed as an exact circuit model.
class ZenerPairReference {
 public:
  ZenerPairReference() {
    v_.push_back(0); i_.push_back(0);
    for (int n=0; n<=1200; ++n) {
      const double i=std::pow(10.0,-13.0+n*11.0/1200.0);
      v_.push_back(DiodeVoltage(i)-DiodeVoltage(-i));
      i_.push_back(i);
    }
  }
  // Solve D*x + half_dt/C * I(x) = rhs, exploiting monotonicity and a
  // piecewise-linear interpolation of the series pair DC I/V curve.
  double Midpoint(double rhs, double D, double scale) const {
    const double sign=rhs<0?-1:1;
    rhs=std::abs(rhs);
    if(rhs==0) return 0;
    size_t lo=0,hi=v_.size()-1;
    while(hi-lo>1) {
      const size_t m=(lo+hi)/2;
      if(D*v_[m]+scale*i_[m]<rhs) lo=m; else hi=m;
    }
    const double slope=(i_[hi]-i_[lo])/(v_[hi]-v_[lo]);
    const double x=v_[lo]+(rhs-D*v_[lo]-scale*i_[lo])/(D+scale*slope);
    return sign*x;
  }
  double Voltage(double current) const {
    return DiodeVoltage(current)-DiodeVoltage(-current);
  }
 private:
  static constexpr double vt=0.02569258; // 25 C
  static double BreakdownCurrent(double voltage) {
    // Invert V = n*Vt*log1p(I/Is) + Rs*I. For negative branch
    // voltage the saturation current is negligible on this scale.
    if(voltage<=0) return 1e-14*std::expm1(voltage/vt);
    double lo=0,hi=voltage/10.0;
    for(int j=0;j<56;++j) {
      const double mid=(lo+hi)*0.5;
      if(vt*std::log1p(mid/1e-14)+10*mid<voltage) lo=mid;
      else hi=mid;
    }
    return (lo+hi)*0.5;
  }
  static double DiodeCurrent(double v) {
    const double df=9e-12*std::expm1(v/(1.5*vt));
    const double dr=1e-13*std::expm1(-v/(10*vt));
    return df-dr-BreakdownCurrent(-v-3.35);
  }
  static double DiodeVoltage(double current) {
    double lo=-8,hi=2;
    for(int j=0;j<56;++j) {
      const double mid=(lo+hi)*0.5;
      if(DiodeCurrent(mid)<current) lo=mid; else hi=mid;
    }
    return (lo+hi)*0.5;
  }
  std::vector<double> v_,i_;
};

// Midpoint SVF circuit with a physical current loss across the first
// integrator capacitor. This is intentionally separate from production.
// The exact nominal cutoff and damping law are held fixed so the study
// isolates nonlinear limiting rather than arbitrarily retuning the card.
struct NonlinearSvfReference {
  const ZenerPairReference& diode;
  double rate, g, damping, scale, s1=0, s2=0, inLow=0, outLow=0, outLP=0;
  double hpCoef, lpCoef, gain;
  NonlinearSvfReference(const ZenerPairReference& pair,double sampleRate,
                        int cv,int res,double capacitance)
      :diode(pair),rate(sampleRate) {
    g=std::tan(af::kPi*af::CutoffToHz(af::CARD_SVF,cv)/rate);
    damping=af::SvfDamping(res/255.0f);
    scale=0.5/(capacitance*rate);
    hpCoef=1-std::exp(-2*af::kPi*1.026/rate);
    lpCoef=1-std::exp(-2*af::kPi*33863/rate);
    gain=std::pow(10.0,-double(af::SvfVcaAttenuation(1.0f)));
  }
  double Step(double in,int mode) {
    inLow+=hpCoef*(in-inLow); in-=inLow;
    const double D=1+g*(damping+g);
    const double bp=diode.Midpoint(s1+g*(in-s2),D,scale);
    const double lp=s2+g*bp;
    const double hp=in-damping*bp-lp;
    s1=std::clamp(2*bp-s1,-6.5,6.5);
    s2=std::clamp(2*lp-s2,-6.5,6.5);
    const double tap=mode==1?-bp:mode==2?hp:lp;
    outLow+=hpCoef*(tap-outLow);
    outLP+=lpCoef*(gain*(tap-outLow)-outLP);
    return std::clamp(outLP,-double(af::kSvfOutputRail),double(af::kSvfOutputRail));
  }
};

struct NonlinearMeasure { double hz=0,rms=0,peak=0,thd=0; bool finite=true; };
template<class Step>
NonlinearMeasure MeasureNonlinear(Step step,double rate,double fc,double drive,
                                    double settleSeconds=0.7) {
  const int settle=int(rate*settleSeconds), n=int(rate*0.3);
  double first=-1,last=-1,ss=0,peak=0,prev=0;
  int crossings=0; bool finite=true;
  // For driven, sub-oscillation cases use a coherent measurement window.
  const double hz=drive>0?std::round(fc*n/rate)*rate/n:fc;
  std::complex<double> harmonic[8]={};
  // A short deterministic excitation starts self-oscillation.
  for(int i=-settle;i<n;++i) {
    const double angle=2*af::kPi*hz*i/rate;
    const double in=drive*std::sin(angle)+(i < -settle+32?0.01:0);
    const double y=step(in);
    finite &= std::isfinite(y);
    if(i>=0) {
      ss+=y*y; peak=std::max(peak,std::abs(y));
      if(drive>0) {
        const std::complex<double> z(std::cos(angle),std::sin(angle));
        auto p=z;
        for(auto& h:harmonic) { h+=y*p; p*=z; }
      }
      if(i>0 && prev<=0 && y>0) {
        const double t=i-1+prev/(prev-y);
        if(first<0) first=t;
        last=t; ++crossings;
      }
    }
    prev=y;
  }
  double distortion=0;
  if(drive>0 && std::norm(harmonic[0])>1e-20) {
    for(int h=1;h<8;++h) distortion+=std::norm(harmonic[h]);
    distortion=std::sqrt(distortion/std::norm(harmonic[0]));
  }
  return {crossings>1?(crossings-1)*rate/(last-first):0,
          std::sqrt(ss/n),peak,distortion,finite};
}

// Illustrative SMR4 loaded-buffer circuit. The buffer input bias is modeled
// from a range of effective Darlington current gains, not a measured chip.
// Each stage is inverting physically; alternating coordinates expose the
// actual DC loading sign. The OTA transfer itself remains odd, per TI.
struct LoadedSmrReference {
  double rate,w,k,beta,v[4]={},inLow=0,ffLow=0,outLow=0,outLP=0;
  double hpCoef,ffCoef,outCoef,lpCoef;
  bool two;
  LoadedSmrReference(double fs,int cv,int res,bool twoPole,double currentGain)
      :rate(fs),w(2*af::kPi*af::CutoffToHz(af::CARD_SMR4,cv)),
       k(af::Smr4LoopGain(res/255.0f)),beta(currentGain),two(twoPole) {
    hpCoef=outCoef=1-std::exp(-2*af::kPi*3.386/rate);
    ffCoef=1-std::exp(-2*af::kPi*70.8/rate);
    lpCoef=1-std::exp(-2*af::kPi*88419/rate);
  }
  void Derivative(const double* x,double in,double ff,double* d) const {
    constexpr double S=0.052/0.0211, Sfb=0.052/0.0909;
    double prev=in-k*Sfb*std::tanh((x[3]-0.237*ff)/Sfb);
    for(int j=0;j<4;++j) {
      const double sign=(j&1)?1:-1;
      const double out=sign*x[j];
      // 4.7k to -8 V; illustrative two 10k signal loads, ignoring small
      // summing-node voltages. Buffer Vbe modulation uses two junctions.
      const double load=std::max(1e-5,(out+8)/4700+2*out/10000);
      const double bias=load/beta;
      const double slope=1+0.052*(1.0/4700+2.0/10000)/load;
      d[j]=(w*S*std::tanh((prev-x[j])/S)-sign*bias/1e-9)/slope;
      prev=x[j];
    }
  }
  double Step(double raw) {
    inLow+=hpCoef*(raw-inLow); ffLow+=ffCoef*(raw-ffLow);
    const double in=raw-inLow,ff=raw-ffLow;
    double a[4],b[4],mid[4];
    Derivative(v,in,ff,a);
    for(int j=0;j<4;++j) mid[j]=v[j]+0.5/rate*a[j];
    Derivative(mid,in,ff,b);
    for(int j=0;j<4;++j) v[j]=std::clamp(v[j]+b[j]/rate,-6.5,6.5);
    const double tap=v[two?1:3];
    outLow+=outCoef*(tap-outLow);
    const double x=1.185*2.415*std::tanh((tap-outLow)/2.415);
    outLP+=lpCoef*(x-outLP);
    return outLP;
  }
};

int NonlinearComponentStudy() {
  ZenerPairReference pair;
  std::printf("# Representative BZX55C3V6 series pair; DC conduction only\n");
  for(double i : {1e-9,1e-8,1e-7,1e-6,1e-5,1e-4,1e-3,5e-3})
    std::printf("diode_pair %.9g A %.6f V\n",i,pair.Voltage(i));
  int cases=0,failures=0;
  double maxPitch=0,maxLevel=0,minDelta=1e9,maxDelta=-1e9;
  for(int cv : {72,96,120,144,168,192,216,240})
    for(int res : {224,252}) {
      const double fc=af::CutoffToHz(af::CARD_SVF,cv);
      const double rate=kNative*8;
      af::VoiceFilter production;
      production.Init(rate,kNative,1); production.SetCard(af::CARD_SVF);
      production.SetControls(cv,res,0,1.0f);
      int phase=0;
      const auto old=MeasureNonlinear([&](double x) {
        if(phase++%8==0) production.Tick();
        return production.Process(static_cast<float>(x));
      },rate,fc,0);
      NonlinearSvfReference reference(pair,rate,cv,res,220e-12);
      const auto a=MeasureNonlinear([&](double x){return reference.Step(x,0);},rate,fc,0);
      const double high=kNative*32;
      NonlinearSvfReference refined(pair,high,cv,res,220e-12);
      const auto b=MeasureNonlinear([&](double x){return refined.Step(x,0);},high,fc,0);
      NonlinearSvfReference cap(pair,high,cv,res,346e-12);
      const auto c=MeasureNonlinear([&](double x){return cap.Step(x,0);},high,fc,0);
      const bool valid=old.finite&&a.finite&&b.finite&&c.finite&&
          a.hz>0&&b.hz>0&&c.hz>0&&old.rms>1e-9&&a.rms>1e-9&&b.rms>1e-9&&c.rms>1e-9;
      const double pitch=valid?1200*std::log2(a.hz/b.hz):9999;
      const double level=valid?20*std::log10(a.rms/b.rms):9999;
      const double delta=valid?20*std::log10(b.rms/old.rms):9999;
      const double sensitivity=valid?20*std::log10(c.rms/b.rms):9999;
      if(!valid||std::abs(pitch)>10||std::abs(level)>0.35) ++failures;
      ++cases;
      maxPitch=std::max(maxPitch,std::abs(pitch)); maxLevel=std::max(maxLevel,std::abs(level));
      minDelta=std::min(minDelta,delta); maxDelta=std::max(maxDelta,delta);
      std::printf("SVF CV%d R%d production %.3fHz %.5fVrms reference %.3fHz %.5fVrms delta %+.3fdB; convergence %+.3fc %+.3fdB cap sensitivity %+.3fdB\n",
          cv,res,old.hz,old.rms,b.hz,b.rms,delta,pitch,level,sensitivity);
    }
  std::printf("SVF %d cases %d numerical failures; max convergence %.3fc %.3fdB; candidate level delta %+.3f to %+.3fdB\n",
              cases,failures,maxPitch,maxLevel,minDelta,maxDelta);
  // Driven stable SVF modes: compare harmonic distortion and magnitude.
  // A representative 3.6 V diode model is not a known physical voicecard.
  int drivenCases=0;
  double minDriven=1e9,maxDriven=-1e9,smallError=0;
  for(int cv:{96,144,192,216})
    for(int mode:{0,1,2})
      for(double drive:{0.01,0.3,1.8}) {
        const double rate=kNative*8,fc=af::CutoffToHz(af::CARD_SVF,cv);
        af::VoiceFilter prod;
        prod.Init(rate,kNative,1);prod.SetCard(af::CARD_SVF);prod.SetControls(cv,128,mode,1.0f);
        int phase=0;
        const auto a=MeasureNonlinear([&](double x){if(phase++%8==0)prod.Tick();return prod.Process(float(x));},rate,fc,drive);
        NonlinearSvfReference ref(pair,rate,cv,128,220e-12);
        const auto b=MeasureNonlinear([&](double x){return ref.Step(x,mode);},rate,fc,drive);
        const double db=20*std::log10(b.rms/a.rms);
        if(!a.finite||!b.finite||!std::isfinite(db)) ++failures;
        if(drive==0.01) smallError=std::max(smallError,std::abs(db));
        minDriven=std::min(minDriven,db);maxDriven=std::max(maxDriven,db);++drivenCases;
        std::printf("SVF driven CV%d mode%d %.2fV RMS delta %+.3fdB THD old %.5f%% ref %.5f%% peaks %.4f %.4f\n",
            cv,mode,drive,db,100*a.thd,100*b.thd,a.peak,b.peak);
      }
  std::printf("SVF driven %d cases, delta %+.3f to %+.3fdB; small-signal max %.4fdB\n",
      drivenCases,minDriven,maxDriven,smallError);
  // SMR4 buffer loading: TI nominal 0.5uA buffer input current at +/-15V
  // and 5k load. Scaling that typical current by the nominal output load
  // ratio is illustrative, not a measured Ambika beta/offset calibration.
  // Show why a constant even-order tanh term cannot establish equivalence.
  const double nominalBias=0.5e-6*(8.0/4700.0)/(15.0/5000.0);
  std::printf("# LM13700 nominal buffer input load estimate %.6f uA\n",nominalBias*1e6);
  for(int cv : {0,24,48,72,96,120,144,168,192,216,240,255}) {
    const double fc=af::CutoffToHz(af::CARD_SMR4,cv);
    const double iabc=2*af::kPi*fc*1e-9*0.052/0.0211;
    const double ratio=nominalBias/iabc;
    const double offset=ratio<1?0.052/0.0211*std::atanh(ratio):0;
    std::printf("SMR4 CV%d Iabc %.6f uA buffer/Iabc %.6f ideal differential offset %.6f V%s\n",
        cv,iabc*1e6,ratio,offset,ratio>=1?" (no equilibrium in simplified model)":"");
  }
  int smrCases=0;
  for(int cv:{24,48,72,96,120,168,216})
    for(int res:{128,252})
      for(bool two:{false,true}) {
        const double rate=kNative*8,fc=af::CutoffToHz(af::CARD_SMR4,cv);
        const double drive=res==128?0.3:0.0;
        af::VoiceFilter prod;
        prod.Init(rate,kNative,1);prod.SetCard(af::CARD_SMR4);prod.SetTwoPole(two);
        prod.SetControls(cv,res,0,1.0f);
        int phase=0;
        const double settle=res==252&&cv<=96?3.0:0.7;
        const auto a=MeasureNonlinear([&](double x){if(phase++%8==0)prod.Tick();return prod.Process(float(x));},rate,fc,drive,settle);
        // TI's distributed National Semiconductor macro model (SNOM267)
        // uses BF=266 and BF=50 for the two buffer transistors. Their
        // ideal combined emitter-to-base ratio is (266+1)*(50+1).
        for(double beta:{1500,6000,13617,24000}) {
          LoadedSmrReference ref(rate,cv,res,two,beta);
          const auto b=MeasureNonlinear([&](double x){return ref.Step(x);},rate,fc,drive,settle);
          if(!a.finite||!b.finite) ++failures;
          ++smrCases;
          std::printf("SMR4 %dP CV%d R%d beta%.0f old %.3fHz %.7fVrms %.4f%% THD; loaded %.3fHz %.7fVrms %.4f%% THD\n",
              two?2:4,cv,res,beta,a.hz,a.rms,100*a.thd,b.hz,b.rms,100*b.thd);
        }
      }
  std::printf("SMR4 illustrative load sensitivity %d cases; numerical failures %d\n",smrCases,failures);
  return failures?1:0;
}

// Audition-only A/B files, with identical excitation and gain. Native-rate
// PCM is generated by applying the same windowed-sinc low-pass/decimation
// to both 8x core outputs. These are simulated filters, not hardware audio.
bool WriteStudyWav(const std::string& path,const std::vector<int16_t>& samples) {
  FILE* f=std::fopen(path.c_str(),"wb");
  if(!f) return false;
  const auto tag=[&](const char* s){std::fwrite(s,1,4,f);};
  const auto u16=[&](uint16_t x){std::fputc(x&255,f);std::fputc(x>>8,f);};
  const auto u32=[&](uint32_t x){u16(uint16_t(x));u16(uint16_t(x>>16));};
  const uint32_t bytes=uint32_t(samples.size()*2);
  tag("RIFF");u32(36+bytes);tag("WAVE");tag("fmt ");u32(16);
  u16(1);u16(1);u32(39200);u32(78400);u16(2);u16(16);
  tag("data");u32(bytes);
  for(auto x:samples) u16(uint16_t(x));
  const bool ok=std::ferror(f)==0;
  return std::fclose(f)==0&&ok;
}

int NonlinearAudition(const char* directory) {
  ZenerPairReference pair;
  constexpr int os=8, half=64, nout=25480, gap=5880;
  const double rate=kNative*os;
  double fir[2*half+1],sum=0;
  for(int i=-half;i<=half;++i) {
    const double c=0.42/os, x=2*af::kPi*c*i;
    const double sinc=i==0?2*c:std::sin(x)/(af::kPi*i);
    fir[i+half]=sinc*(0.5+0.5*std::cos(af::kPi*i/half));
    sum+=fir[i+half];
  }
  for(auto& f:fir) f/=sum;
  int errors=0;
  for(int kind=0;kind<5;++kind) {
    const auto card=kind<3?af::CARD_SVF:af::CARD_SMR4;
    const int mode=kind<3?kind:0;
    const bool two=kind==3;
    const std::string base=kind==0?"svf-lp":kind==1?"svf-bp":kind==2?"svf-hp":
                            kind==3?"smr4-12db":"smr4-24db";
    std::vector<int16_t> pcm[2];
    for(int res:{128,252})
      for(int cv:{48,72,96,120,144,168}) {
        const double fc=af::CutoffToHz(card,cv);
        const double amplitude=res==128?(card==af::CARD_SVF?1.8:0.3):0;
        const int settle=int(rate*(res==252&&cv<=96?3.0:0.7));
        const int count=nout*os+2*half;
        af::VoiceFilter production;
        production.Init(rate,kNative,1);production.SetCard(card);production.SetTwoPole(two);
        production.SetControls(cv,res,mode,1);
        NonlinearSvfReference svf(pair,rate,cv,res,220e-12);
        LoadedSmrReference smr(rate,cv,res,two,13617);
        std::vector<double> high[2];
        for(auto& h:high) h.reserve(count);
        // Hold quantized DAC values at 39.2kHz. Driven segments use the
        // same sine frequency/amplitude as the controlled bench sweep.
        double held=0;
        int phase=0;
        for(int i=-settle;i<count;++i) {
          if(phase%os==0) {
            const double signal=amplitude*std::sin(2*af::kPi*fc*i/rate)
                +(i< -settle+32?0.01:0);
            held=std::round(signal*128/af::kDacVolts)*af::kDacVolts/128;
            production.Tick();
          }
          ++phase;
          const double a=production.Process(float(held));
          const double b=card==af::CARD_SVF?svf.Step(held,mode):smr.Step(held);
          if(i>=0) { high[0].push_back(a);high[1].push_back(b); }
        }
        for(int v=0;v<2;++v) {
          for(int n=0;n<nout;++n) {
            double y=0;
            for(int k=0;k<2*half+1;++k) y+=fir[k]*high[v][n*os+k];
            const double fade=std::min({1.0,n/392.0,(nout-1-n)/392.0});
            const double scaled=y*0.16*fade;
            if(!std::isfinite(scaled)||std::abs(scaled)>1) ++errors;
            pcm[v].push_back(int16_t(std::lround(std::clamp(scaled,-1.0,1.0)*32767)));
          }
          pcm[v].insert(pcm[v].end(),gap,0);
        }
      }
    for(int v=0;v<2;++v) {
      const std::string path=std::string(directory)+"/"+base+(v==0?"-current.wav":"-component.wav");
      if(!WriteStudyWav(path,pcm[v])) ++errors;
      std::printf("%s %zu frames\n",path.c_str(),pcm[v].size());
    }
  }
  std::printf("Audition 5 pairs, %d render/write failures\n",errors);
  return errors?1:0;
}

// Offline decimation-only alias attribution. The input to both FIRs is
// exactly the same core render. The sum over DFT image bands separates
// baseband from out-of-band energy folded by downsampling.
int NonlinearAliasStudy() {
  constexpr int os=8, base=16384, n=base*os;
  const double rate=kNative*os;
  auto response=[&](int half) {
    std::vector<std::complex<double>> h(n);
    double sum=0;
    for(int i=-half;i<=half;++i) {
      const double c=0.42/os;
      const double sinc=i==0?2*c:std::sin(2*af::kPi*c*i)/(af::kPi*i);
      const double w=sinc*(0.5+0.5*std::cos(af::kPi*i/half));
      h[(i+n)%n]=w;sum+=w;
    }
    for(auto& v:h) v/=sum;
    Fft(h);return h;
  };
  const auto shortFir=response(64), longFir=response(512);
  ZenerPairReference pair;
  double worstShort=-300,worstLong=-300;
  int cases=0,failures=0;
  for(int kind=0;kind<5;++kind)
    for(int cv:{144,168,216,240})
      for(int res:{128,252}) {
        const auto card=kind<3?af::CARD_SVF:af::CARD_SMR4;
        const int mode=kind<3?kind:0;
        const bool two=kind==3;
        const double fc=af::CutoffToHz(card,cv);
        const double drive=res==128?(card==af::CARD_SVF?1.8:0.3):0;
        af::VoiceFilter prod;
        prod.Init(rate,kNative,1);prod.SetCard(card);prod.SetTwoPole(two);
        prod.SetControls(cv,res,mode,1);
        NonlinearSvfReference svf(pair,rate,cv,res,220e-12);
        LoadedSmrReference smr(rate,cv,res,two,13617);
        std::vector<std::complex<double>> x[2]={std::vector<std::complex<double>>(n),std::vector<std::complex<double>>(n)};
        double held=0;
        for(int i=-int(rate);i<n;++i) {
          if(i%os==0) {
            const double raw=drive*std::sin(2*af::kPi*fc*i/rate)+(i< -int(rate)+32?0.01:0);
            held=std::round(raw*128/af::kDacVolts)*af::kDacVolts/128;
            prod.Tick();
          }
          const double a=prod.Process(float(held));
          const double b=kind<3?svf.Step(held,mode):smr.Step(held);
          if(i>=0) {
            const double win=0.5-0.5*std::cos(2*af::kPi*i/n);
            x[0][i]=a*win;x[1][i]=b*win;
          }
        }
        for(int v=0;v<2;++v) {
          Fft(x[v]);
          auto measure=[&](const std::vector<std::complex<double>>& h) {
            double wanted=0,folded=0,maxLine=0;int at=0;
            for(int k=1;k<base/2;++k) {
              // All positive output bins; images from negative-frequency
              // source bins wrap naturally around the full input DFT.
              const auto direct=x[v][k]*h[k];
              std::complex<double> alias{};
              for(int m=1;m<os;++m) alias+=x[v][k+m*base]*h[k+m*base];
              wanted+=std::norm(direct);folded+=std::norm(alias);
              if(std::norm(alias)>maxLine) { maxLine=std::norm(alias);at=k; }
            }
            const double db=10*std::log10((folded+1e-30)/(wanted+1e-30));
            return std::pair<double,double>(db,at*kNative/base);
          };
          const auto a=measure(shortFir),b=measure(longFir);
          if(!std::isfinite(a.first)||!std::isfinite(b.first)) ++failures;
          worstShort=std::max(worstShort,a.first);worstLong=std::max(worstLong,b.first);
          ++cases;
          std::printf("%s %s CV%d R%d 129tap fold %.2fdBc at %.1fHz; 1025tap %.2fdBc at %.1fHz\n",
              kind==0?"SVF LP":kind==1?"SVF BP":kind==2?"SVF HP":kind==3?"SMR4 12dB":"SMR4 24dB",
              v==0?"current":"component",cv,res,a.first,a.second,b.first,b.second);
        }
      }
  std::printf("Decimation-only %d cases, %d nonfinite, worst 129tap %.2fdBc 1025tap %.2fdBc\n",cases,failures,worstShort,worstLong);
  return failures?1:0;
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
// 4x alike. SMR4 can measure its lowest rows at 8x one octave up;
// the time-continuous 4P clamp instead depends on absolute step duration,
// so all 4P rows must use the production 2x step. Columns are resonance
// values from the onset of oscillation to 255.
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

int WhistleHeader(const char* card = nullptr) {
  if (card && std::strcmp(card, "4P") && std::strcmp(card, "Smr4")) {
    std::fprintf(stderr, "Expected whistle-table [4P|Smr4]\n");
    return 2;
  }
  if (!card) std::printf(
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
    if (card && std::strcmp(card, grid.name)) continue;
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
      const bool low = grid.card == af::CARD_SMR4 && cutoff < 48;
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
  if (!card) std::printf(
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
  struct Case {
    const char* name; int card; bool two_pole; int input; int cutoff, resonance, mode;
  };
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
  BENCH_FTZ_DAZ();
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

int CpuEquivalenceRender(const char* path) {
  FILE* file = std::fopen(path, "wb");
  if (!file) return 1;
  for (int card = 0; card < af::CARD_COUNT; ++card) {
    for (int os : {2, 4}) {
      for (int variant = 0; variant < 4; ++variant) {
        Filter f(card, os, AnalogVoice::kSolverSteps, 120, 0);
        f.filter.SetTwoPole((variant & 1) != 0);
        f.filter.SetTunedWhistle((variant & 2) != 0);
        f.filter.SetLevelMatch((variant & 2) != 0);
        std::vector<float> samples(39200 * os);
        for (int i = 0; i < static_cast<int>(samples.size()); ++i) {
          const int block = i / (40 * os);
          if (i % (40 * os) == 0) {
            const int cutoff = block < 350
                ? (block * 7 + variant * 31) & 255 : 168;
            const int resonance = block < 80 ? 0 :
                block < 200 ? 128 : block < 350 ? 224 : 255;
            const float level = block >= 600 && block < 800
                ? 0.0f : 1.0f;
            f.filter.SetControls(static_cast<uint8_t>(cutoff),
                static_cast<uint8_t>(resonance), 0, level);
          }
          const int wave = ((i / os * 3) & 255) - 128;
          const float input = block >= 350 && block < 500
              ? 0.0f : wave * (af::kDacVolts / 128.0f);
          const float y = f.Step(input);
          if (!std::isfinite(y)) {
            std::fclose(file);
            return 2;
          }
          samples[i] = y;
        }
        if (std::fwrite(samples.data(), sizeof(float),
                       samples.size(), file) != samples.size()) {
          std::fclose(file);
          return 3;
        }
      }
    }
  }
  return std::fclose(file) == 0 ? 0 : 4;
}

int main(int argc, char** argv) {
  if (argc > 2 && std::strcmp(argv[1], "cpu-render") == 0)
    return CpuEquivalenceRender(argv[2]);
  if (argc > 1 && std::strcmp(argv[1], "cpu-analog") == 0) {
    for (int card = 0; card < af::CARD_COUNT; ++card)
      std::printf("%s 2x %.3f%%\n", kCardNames[card], TimeAnalogVoice(card, 2) / 1e4);
    return 0;
  }
  if (argc > 1 && std::strcmp(argv[1], "fold") == 0) return FoldCheck();
  if (argc > 1 && std::strcmp(argv[1], "svf-smr-parity") == 0) return SvfSmrParity();
  if (argc > 1 && std::strcmp(argv[1], "svf-smr-reference") == 0) return SvfSmrReference();
  if (argc > 1 && std::strcmp(argv[1], "smr4-resonance") == 0) return SmrResonanceReference();
  if (argc > 1 && std::strcmp(argv[1], "nonlinear-component-study") == 0) return NonlinearComponentStudy();
  if (argc > 2 && std::strcmp(argv[1], "nonlinear-audition") == 0) return NonlinearAudition(argv[2]);
  if (argc > 1 && std::strcmp(argv[1], "nonlinear-alias-study") == 0) return NonlinearAliasStudy();
  if (argc > 1 && std::strcmp(argv[1], "audit") == 0) return Audit();
  if (argc > 1 && std::strcmp(argv[1], "whistle") == 0) return WhistleCheck();
  if (argc > 1 && std::strcmp(argv[1], "whistle-table") == 0)
    return WhistleHeader(argc > 2 ? argv[2] : nullptr);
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
