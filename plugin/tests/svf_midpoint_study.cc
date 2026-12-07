// Scalar circuit study at the Ambika clock. Production runs through VoiceFilter's
// public API at its actual 8x core rate. DAC voltage, noise, control values and
// post-tap circuitry are matched. Host SRC and 2x/4x decimation are outside this study.
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <stdexcept>
#include <vector>
#include "ambika_filters.h"
#include "engine.h"

namespace {
namespace af = ambika_filters;
constexpr double native = ambika::plugin::Engine::kNativeSampleRate;
constexpr double rate = 8 * native;
constexpr int stepsPerDac = 8;
constexpr int settle = 98304, measure = 65536;
constexpr double capacitance = 220e-12;
using Taps = std::array<double, 3>;  // jack polarity: LP, -BP, HP

double pole(double hz) {
  return 1.0 - std::exp(-2.0 * af::kPi * hz / rate);
}

// VoiceFilter::Process consumes one noise draw per public call. Refining
// the integrator must not change the noise bandwidth or the voltage it sees.
struct InputStage {
  uint32_t rng = 0x12345678u;
  double low = 0;
  double coefficient = pole(af::ConstantsFor(af::CARD_SVF).input_hp_hz);
  float coupled(float raw) {
    rng = rng * 1664525u + 1013904223u;
    raw += static_cast<float>(static_cast<int32_t>(rng)) * (1e-5f / 2147483648.0f);
    low += coefficient * (raw - low);
    return raw - static_cast<float>(low);
  }
};

struct OutputStage {
  double hp = pole(af::ConstantsFor(af::CARD_SVF).output_hp_hz);
  float lp = static_cast<float>(pole(af::ConstantsFor(af::CARD_SVF).output_lp_hz));
  float gain = std::exp(-2.3025851f * af::SvfVcaAttenuation(1.0f));
  double dc[3]{};
  float out[3]{};
  Taps process(Taps taps) {
    for (int m = 0; m < 3; ++m) {
      const float v = static_cast<float>(taps[m]);
      dc[m] += hp * (v - dc[m]);
      const float filtered = (v - static_cast<float>(dc[m])) * gain;
      out[m] += lp * (filtered - out[m]);
      taps[m] = af::HardClip(out[m], af::kSvfOutputRail);
    }
    return taps;
  }
};

class Midpoint {
 public:
  Midpoint(double cutoffHz, double damping, int subdivisions)
      : count_(subdivisions), damping_(damping) {
    setCutoff(cutoffHz);
  }
  void setCutoff(double cutoffHz) {
    g_ = std::tan(af::kPi * cutoffHz / (rate * count_));
    const double denominator = 1 + g_ * (damping_ + g_);
    const double scale = 0.5 / (rate * count_ * capacitance);
    for (int i = 0; i < af::kPairLawIvSize; ++i) {
      const double volts = i / static_cast<double>(af::kPairLawIvPerVolt);
      rhs_[i] = denominator * volts + scale * af::kPairLawIv[i];
      if (i && !(rhs_[i] > rhs_[i - 1]))
        throw std::runtime_error("non-monotone pair inverse");
    }
  }

  Taps process(double in, std::vector<float>* rawBp = nullptr) {
    Taps mid{};
    for (int s = 0; s < count_; ++s) {
      const double bp = solve(bpState_ + g_ * (in - lpState_));
      if (rawBp) rawBp->push_back(static_cast<float>(-bp));
      const double lp = lpState_ + g_ * bp;
      bpState_ = 2 * bp - bpState_;
      lpState_ = std::clamp(2 * lp - lpState_, -6.5, 6.5);
      // The production BP/LP observations represent the midpoint of a core
      // interval. At even subdivision the same time is an internal endpoint.
      if (count_ == 1) mid = {lp, -bp, in - damping_ * bp - lp};
      if ((s + 1) * 2 == count_)
        mid = {lpState_, -bpState_, in - damping_ * bpState_ - lpState_};
    }
    return output_.process(mid);
  }

 private:
  // Solve D*b + h*I(b)/(2*C) = rhs. Between consecutive tabulated
  // voltages the equation is linear, so bracket interpolation gives its root.
  double solve(double rhs) const {
    const double target = std::abs(rhs);
    auto hi = std::lower_bound(rhs_.begin() + 1, rhs_.end(), target);
    if (hi == rhs_.end() || !std::isfinite(target))
      throw std::runtime_error("midpoint outside shipped I/V domain");
    const auto lo = hi - 1;
    const double fraction = (target - *lo) / (*hi - *lo);
    return std::copysign((static_cast<double>(lo - rhs_.begin()) + fraction)
                         / af::kPairLawIvPerVolt, rhs);
  }
  int count_;
  double damping_, g_, bpState_ = 0, lpState_ = 0;
  std::array<double, af::kPairLawIvSize> rhs_{};
  OutputStage output_;
};

enum class Input { kick, sine, saw };
enum class Probe { fixed, movingCutoff, fold };
struct Case {
  const char* name;
  int cv, res;
  Input input;
  double amplitude;
  Probe probe = Probe::fixed;
};

float dac(const Case& c, int frame) {
  if (c.input == Input::kick) return frame < 2 ? 0.25f : 0.0f;
  const double phase = (frame * 37 % 1024) / 1024.0;
  const double value = c.input == Input::sine ? std::sin(2 * af::kPi * phase) : 2 * phase - 1;
  const int code = std::clamp(static_cast<int>(std::lround(c.amplitude * value * 128 / af::kDacVolts)),
                              -128, 127);
  return af::kDacVolts * (code / 128.0f);
}

struct Stats {
  Taps energy{}, difference{}, dot{};
  double earlyBp = 0, lateBp = 0;
  double previous = 0, first = 0, last = 0;
  int crossings = 0;
  void add(int n, const Taps& taps, const Taps& reference) {
    for (int m = 0; m < 3; ++m) {
      if (!std::isfinite(taps[m])) throw std::runtime_error("non-finite output");
      energy[m] += taps[m] * taps[m];
      const double d = taps[m] - reference[m];
      difference[m] += d * d;
      dot[m] += taps[m] * reference[m];
    }
    if (n && previous < 0 && taps[1] >= 0) {
      const double t = n - 1 - previous / (taps[1] - previous);
      if (crossings++ == 0) first = t;
      last = t;
    }
    if (n < measure / 4) earlyBp += taps[1] * taps[1];
    if (n >= 3 * measure / 4) lateBp += taps[1] * taps[1];
    previous = taps[1];
  }
  double pitch() const { return crossings >= 2 ? (crossings - 1) * rate / (last - first) : 0; }
};

// Finite-window Fourier amplitude at an arbitrary physical frequency.
// Stride selects an unfiltered downsample of the identical fine trace.
double amplitude(const std::vector<float>& samples, int stride, double fs, double hz) {
  const size_t n = samples.size() / stride;
  double weight = 0;
  std::complex<double> sum{};
  for (size_t i = 0; i < n; ++i) {
    const double phase = 2 * af::kPi * i / (n - 1);
    const double w = 0.35875 - 0.48829 * std::cos(phase)
                   + 0.14128 * std::cos(2 * phase) - 0.01168 * std::cos(3 * phase);
    sum += (w * samples[i * stride]) * std::polar(1.0, -2 * af::kPi * hz * i / fs);
    weight += w;
  }
  return 2 * std::abs(sum) / weight;
}

void reportFold(const std::vector<float>& fineBp,
                const std::array<std::vector<float>, 4>& postBp,
                const Stats (&stats)[4], const char* const (&names)[4]) {
  const auto folded = [](double hz) { return std::abs(std::remainder(15 * hz, rate)); };
  const auto dbc = [](double line, double carrier) {
    if (!(line > 0 && carrier > 0)) throw std::runtime_error("empty spectral projection");
    return 20 * std::log10(line / carrier);
  };
  const double fundamental = stats[3].pitch(), image = folded(fundamental);
  if (fineBp.size() != size_t(measure) * 16 || !(15 * fundamental > rate / 2 &&
      15 * fundamental < 8 * rate && image < 20000 && image > 0))
    throw std::runtime_error("expected in-band fold of a resolved 15th harmonic");
  const double sourceCarrier = amplitude(fineBp, 1, 16 * rate, fundamental);
  const double sourceHarmonic = amplitude(fineBp, 1, 16 * rate, 15 * fundamental);
  const double sourceAtImage = amplitude(fineBp, 1, 16 * rate, image);
  const double sampledCarrier = amplitude(fineBp, 16, rate, fundamental);
  const double sampledAtImage = amplitude(fineBp, 16, rate, image);
  std::printf("# raw BP mid16: H15 %.5f Hz %.3f dBc, image %.5f Hz %.3f dBc on fine "
              "grid, %.3f dBc after unfiltered 16:1 sampling of the same trace\n",
              15 * fundamental, dbc(sourceHarmonic, sourceCarrier), image,
              dbc(sourceAtImage, sourceCarrier), dbc(sampledAtImage, sampledCarrier));
  for (int model = 0; model < 4; ++model) {
    const double f0 = stats[model].pitch();
    const double target = folded(f0);
    std::printf("# %s core-rate post-VCA BP: carrier %.5f Hz, H15 fold location %.5f Hz, "
                "%.3f dBc\n", names[model], f0, target,
                dbc(amplitude(postBp[model], 1, rate, target),
                    amplitude(postBp[model], 1, rate, f0)));
  }
}

bool study(const Case& c) {
  std::array<af::VoiceFilter, 3> split;
  for (int m = 0; m < 3; ++m) {
    split[m].Init(rate, native, 1);
    split[m].SetControls(static_cast<uint8_t>(c.cv), static_cast<uint8_t>(c.res),
                         static_cast<uint8_t>(m), 1.0f);
    for (int i = 0; i < 4096; ++i) split[m].Tick();
    if (!split[m].ControlsSettled() || split[m].core_rate() != rate)
      throw std::runtime_error("mismatched production clock or controls");
  }
  // Share the production control mapping, then solve the current independently.
  const double hz = split[0].cutoff_hz();
  const double damping = af::SvfDamping(c.res * (1.0f / 255.0f));
  Midpoint coarse(hz, damping, 1), finer(hz, damping, 4), fine(hz, damping, 16);
  InputStage input;
  Stats stats[4]{};
  std::vector<float> fineBp;
  std::array<std::vector<float>, 4> postBp;
  if (c.probe == Probe::fold) {
    fineBp.reserve(measure * 16);
    for (auto& samples : postBp) samples.reserve(measure);
  }
  double activeHz = hz, minMeasuredHz = hz, maxMeasuredHz = hz;
  float raw = 0;
  for (int i = 0; i < settle + measure; ++i) {
    if (i % stepsPerDac == 0) {
      const int frame = i / stepsPerDac;
      raw = dac(c, frame);
      if (c.probe == Probe::movingCutoff) {
        // The firmware sends a fresh cutoff byte every forty DAC samples.
        // All references follow the actual per-DAC-tick smoothed cutoff.
        if (frame % 40 == 0) {
          const int cutoff = c.cv + 3 * (32 - std::abs((frame / 40) % 64 - 32));
          for (int m = 0; m < 3; ++m)
            split[m].SetControls(static_cast<uint8_t>(cutoff), static_cast<uint8_t>(c.res),
                                 static_cast<uint8_t>(m), 1.0f);
        }
        for (auto& f : split) f.Tick();
        const double next = split[0].cutoff_hz();
        if (next != activeHz) {
          activeHz = next;
          coarse.setCutoff(next);
          finer.setCutoff(next);
          fine.setCutoff(next);
        }
        if (i == settle) minMeasuredHz = maxMeasuredHz = activeHz;
        if (i >= settle) {
          minMeasuredHz = std::min(minMeasuredHz, activeHz);
          maxMeasuredHz = std::max(maxMeasuredHz, activeHz);
        }
      }
    }
    Taps production{};
    for (int m = 0; m < 3; ++m) production[m] = split[m].Process(raw);
    const float coupled = input.coupled(raw);
    const bool capture = c.probe == Probe::fold && i >= settle;
    const Taps observations[] = {production, coarse.process(coupled), finer.process(coupled),
                                 fine.process(coupled, capture ? &fineBp : nullptr)};
    if (i >= settle) {
      for (int model = 0; model < 4; ++model) {
        stats[model].add(i - settle, observations[model], observations[3]);
        if (capture) postBp[model].push_back(static_cast<float>(observations[model][1]));
      }
    }
  }

  const char* names[] = {"candidate", "mid1", "mid4", "mid16"};
  const char* modes[] = {"LP", "BP", "HP"};
  if (c.probe == Probe::movingCutoff) {
    std::printf("# %s cutoff targets %d..%d; measured smoothed range %.3f..%.3f Hz\n",
                c.name, c.cv, c.cv + 96, minMeasuredHz, maxMeasuredHz);
    if (!(maxMeasuredHz > 10 * minMeasuredHz))
      throw std::runtime_error("cutoff sweep failed to traverse its range");
  }
  if (c.probe == Probe::fold) reportFold(fineBp, postBp, stats, names);
  bool valid = true;
  for (int model = 0; model < 4; ++model) {
    const bool free = c.input == Input::kick;
    const bool phaseLocked = !free && damping > 0;
    for (int m = 0; m < 3; ++m) {
      const double e = stats[model].energy[m], r = stats[3].energy[m];
      if (!(e > 0 && r > 0)) throw std::runtime_error("empty measurement");
      // Qualify both sides of the small-signal self-oscillation threshold.
      if (model == 0 && c.cv == 168 && (c.res == 180 || c.res == 181)) {
        const double errorDb = std::abs(10 * std::log10(e / r));
        if (!(errorDb < 0.01)) {
          std::fprintf(stderr, "Onset level error exceeds 0.01 dB: %s tap %d %.9g\n", c.name, m, errorDb);
          valid = false;
        }
      }
      std::printf("%s,%d,%d,%s,%s,%.9g,%+.6f,", c.name, c.cv, c.res, names[model],
                  modes[m], std::sqrt(e / measure), 10 * std::log10(e / r));
      if (phaseLocked) {
        const double corr = stats[model].dot[m] / std::sqrt(e * r);
        std::printf("%.7g,%.8f", std::sqrt(stats[model].difference[m] / r), corr);
        valid &= corr > 0;  // The modeled jack polarity must agree on a locked drive.
      } else {
        std::printf("NA,NA");
      }
      std::printf("\n");
    }
    if (free) {
      const double hzMeasured = stats[model].pitch(), reference = stats[3].pitch();
      if (!(hzMeasured > 0 && reference > 0)) throw std::runtime_error("no measured crossings");
      if (!(stats[model].earlyBp > 0 && stats[model].lateBp > 0))
        throw std::runtime_error("no BP ring envelope");
      std::printf("# %s %s BP crossing frequency %.7f Hz, %+.6f cents vs mid16, "
                  "last vs first quarter %+.6f dB (noise present)\n", c.name, names[model],
                  hzMeasured, 1200 * std::log2(hzMeasured / reference),
                  10 * std::log10(stats[model].lateBp / stats[model].earlyBp));
    }
  }
  return valid;
}
}  // namespace

int main() {
  if (!af::PairLawEnabled()) {
    std::fprintf(stderr, "Study requires the shipped SVF pair law (AMBIKA_PAIR_LAW=1).\n");
    return 1;
  }
  std::printf("# native %.10f Hz, core %.10f Hz; signed post-VCA taps. "
              "mid16 is a numerical reference. No host resampling.\n", native, rate);
  std::puts("case,cv,res,solver,tap,Vrms,dB_vs_mid16,waveform_relative_rms,correlation");
  const Case cases[] = {
    {"weak-sine", 168, 128, Input::sine, 0.125},
    {"full-saw", 216, 128, Input::saw, 2.04},
    {"below-onset", 168, 180, Input::kick, 0},
    {"above-onset", 168, 181, Input::kick, 0},
    {"mid-whistle", 192, 252, Input::kick, 0},
    {"upper-whistle", 254, 252, Input::kick, 0},
    {"highest-whistle", 255, 255, Input::kick, 0, Probe::fold},
    {"upper-driven", 254, 252, Input::saw, 2.04},
    {"moving-saw", 144, 160, Input::saw, 2.04, Probe::movingCutoff},
  };
  try {
    bool valid = true;
    for (const Case& c : cases) valid &= study(c);
    return valid ? 0 : 1;
  } catch (const std::exception& e) {
    std::fprintf(stderr, "Study failed: %s\n", e.what());
    return 1;
  }
}
