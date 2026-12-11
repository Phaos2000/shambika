// Full-band accuracy gate: the production filter (2x engine rate, 313.6 kHz
// core, decimator) against the same circuit equations at a 16x finer step,
// across the audio band up to 19.5 kHz. Both see the same 39.2 kHz DAC hold.
// A numerical test of the model, not a measurement of a card.
#include <cmath>
#include <complex>
#include <cstdio>
#include <vector>

#include "ambika_filters.h"
#include "engine.h"

namespace af = ambika_filters;

namespace {

const double kNative = ambika::plugin::Engine::kNativeSampleRate;
const int kTones[] = { 100, 1000, 5000, 10000, 14000, 16000, 18000, 19500 };
const int kToneCount = sizeof(kTones) / sizeof(kTones[0]);

// Complex amplitude of each tone over the last second (tones are whole hertz,
// so one second holds whole periods).
void Response(af::Card card, int mode, int cutoff, int reso, int os, int steps,
              std::complex<double>* out) {
  af::VoiceFilter f;
  f.Init(kNative * os, kNative, steps);
  f.SetCard(card);
  f.SetControls(static_cast<uint8_t>(cutoff), static_cast<uint8_t>(reso),
                static_cast<uint8_t>(mode), 1.0f);
  const int seconds = 2;
  const int n = static_cast<int>(kNative) * seconds;
  const double rate = kNative * os;
  const long long tail = static_cast<long long>(std::llround(rate));
  const long long total = static_cast<long long>(n) * os;
  for (int k = 0; k < kToneCount; ++k) out[k] = 0.0;
  long long index = 0;
  for (int i = 0; i < n; ++i) {
    const double t = i / kNative;
    double x = 0.0;
    for (int k = 0; k < kToneCount; ++k) x += 0.004 * std::cos(2.0 * af::kPi * kTones[k] * t + k);
    f.Tick();
    for (int j = 0; j < os; ++j, ++index) {
      const float y = f.Process(static_cast<float>(x));
      if (index >= total - tail) {
        const double tt = static_cast<double>(index - (total - tail)) / rate;
        for (int k = 0; k < kToneCount; ++k)
          out[k] += static_cast<double>(y) * std::polar(1.0 / tail, -2.0 * af::kPi * kTones[k] * tt);
      }
    }
  }
}

}  // namespace

int main() {
  struct Case { af::Card card; int mode; const char* name; int reso; double limit_db; };
  // SVF limit: its trapezoidal integrators at the core rate compress the
  // frequency axis by about 1.3 % at 19.5 kHz, 0.2 dB on a steep skirt.
  const Case cases[] = {
    { af::CARD_SVF, 0, "SVF LP", 150, 0.30 },
    { af::CARD_SVF, 2, "SVF HP", 150, 0.30 },
    { af::CARD_4P, 0, "4P", 130, 0.10 },
    { af::CARD_SMR4, 0, "SMR4", 180, 0.10 },
  };
  const int cutoffs[] = { 128, 192, 240 };
  int failures = 0;
  double worst = 0.0;
  for (const Case& c : cases) {
    for (int cutoff : cutoffs) {
      for (int reso : { 0, c.reso }) {
        std::complex<double> prod[kToneCount], ref[kToneCount];
        Response(c.card, c.mode, cutoff, reso, 2, ambika::plugin::AnalogVoice::kSolverSteps, prod);
        Response(c.card, c.mode, cutoff, reso, 32, 1, ref);
        double peak = 0.0;
        for (int k = 0; k < kToneCount; ++k) peak = std::fmax(peak, std::abs(ref[k]));
        for (int k = 0; k < kToneCount; ++k) {
          // Points more than 50 dB under the strongest tone are left out.
          if (std::abs(ref[k]) < peak * 0.00316) continue;
          const double db = 20.0 * std::log10(std::abs(prod[k]) / std::abs(ref[k]));
          worst = std::fmax(worst, std::fabs(db));
          if (!std::isfinite(db) || std::fabs(db) > c.limit_db) {
            ++failures;
            std::printf("FAIL %s cutoff %d resonance %d: %d Hz %+.3f dB\n",
                        c.name, cutoff, reso, kTones[k], db);
          }
        }
      }
    }
  }
  std::printf("full band: worst %.3f dB against the fine-step reference, %d failures\n",
              worst, failures);
  return failures ? 1 : 0;
}
