// Nominal *Ambika* 4P card, not the Shruthi 4-Pole Mission.
// Independent small-signal response from the schematic's four inverting
// 2164 cells, OTA feedback, feedforward and coupling networks.
// No physical hardware accuracy is implied by this regression.
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include "ambika_filters.h"
#include "analog.h"

namespace af = ambika_filters;
using C = std::complex<double>;
constexpr double native = 39200.0;
constexpr double pi = 3.14159265358979323846;

C response(int os, int cv, int res, double hz, int steps = ambika::plugin::AnalogVoice::kSolverSteps) {
  af::VoiceFilter f;
  f.Init(native * os, native, steps);
  f.SetCard(af::CARD_4P);
  f.SetControls(cv, res, 0, 1.0f);
  constexpr int length = 16384;
  constexpr double amplitude = 0.002;
  C sum{};
  const int n = length * os;
  for (int i = -4*n; i < n; ++i) {
    if (i % os == 0) f.Tick();
    const double phase = 2*pi*hz*i/(native*os);
    const double s = std::sin(phase), c = std::cos(phase);
    const double y = f.Process(float(amplitude*s));
    if (i >= 0) sum += y*C(s,c);
  }
  return sum * (2.0/(n*amplitude));
}

C reference(int cv, int res, double hz) {
  const double fc = 12.7*std::exp2(cv/24.0);
  const C j(0,hz), p(1,hz/fc);
  const double inputCorner = 1/(2*pi*33000*4.7e-6);
  const double outputCorner = 1/(2*pi*33000*100e-12);
  const double ffCorner = 1/(2*pi*22220*220e-9);
  const C hp = j/(j+inputCorner);
  const C ff = j/(j+ffCorner);
  // 10k/470 divider, nominal OTA gm = 19.2 * Iabc, 22k bias resistor.
  const double k = (470.0/10470)*19.2*(5.0/22000)*33000*res/255.0;
  return 1.16*hp*outputCorner/(j+outputCorner)*
         (hp+((220.0/22220)/(470.0/10470))*k*ff)/(p*p*p*p+k);
}

int main() {
  int count = 0, failures = 0;
  double worst = 0, worstAudible = 0;
  for (int cv : {48,96,144,192,216,240})
    for (int res : {0,64,128,144,152})
      for (double multiple : {0.25,0.5,1.0,2.0}) {
        const double fc = 12.7*std::exp2(cv/24.0);
        const double hz = std::round(fc*multiple*16384/native)*native/16384;
        if (hz > 16000) continue;
        const auto expected = reference(cv,res,hz);
        const auto measured = response(2,cv,res,hz);
        const double error = 20*std::log10(std::abs(measured/expected));
        ++count;
        worst = std::max(worst,std::abs(error));
        if (hz <= 8000) worstAudible = std::max(worstAudible,std::abs(error));
        if (!std::isfinite(error) || std::abs(error)>(hz<=8000 ? 0.20 : 0.50)) {
          ++failures;
          std::printf("FAIL CV %d RES %d Hz %.2f: %.5f dB\n",cv,res,hz,error);
        }
      }
  std::printf("Ambika 4P nominal circuit: %d points, worst magnitude %.5f dB, %d failures\n",count,worst,failures);
  std::printf("Below 8 kHz: worst magnitude %.5f dB\n",worstAudible);
  // Same input hold, decimator and nonlinear circuit, but eight times
  // more ladder steps; this isolates integration error from converter
  // and coupling response. Check complex response, not just magnitude.
  double worstIntegration = 0;
  for (int cv : {192,216,240})
    for (int res : {128,144,152}) {
      const double hz = std::round(12.7*std::exp2(cv/24.0)*16384/native)*native/16384;
      const auto coarse = response(2,cv,res,hz);
      const auto fine = response(2,cv,res,hz,32);
      const double relative = std::abs(coarse/fine - C(1,0));
      worstIntegration = std::max(worstIntegration,relative);
      if (!std::isfinite(relative) || relative > 0.005) {
        ++failures;
        std::printf("FAIL integration CV %d RES %d: %.6f relative\n",cv,res,relative);
      }
    }
  std::printf("4P complex solver convergence: 9 points, worst relative %.6f\n",worstIntegration);
  return failures ? 1 : 0;
}
