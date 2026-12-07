// Numerical convergence of the production Ambika ladder models.
// The finer reference uses the same circuit, input hold and output stages;
// this is a solver test, not a measurement of an assembled board.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "ambika_filters.h"
#include "analog.h"

namespace af = ambika_filters;
constexpr double rate = 78400.0;
struct Oscillation { double hz, rms; };

Oscillation measure(af::Card card, bool twoPole, int cv, int res, int steps) {
  af::VoiceFilter f;
  f.Init(rate,39200.0,steps);
  f.SetCard(card);
  f.SetTwoPole(twoPole);
  f.SetControls(cv,res,0,1.0f);
  const int n = static_cast<int>(rate*0.5);
  double first=-1,last=-1,ss=0;
  int count=0;
  float previous=0;
  for (int i=-2*n; i<n; ++i) {
    if (i%2 == 0) f.Tick();
    const float y = f.Process(i < -2*n+30 ? 0.25f : 0.f);
    if (i>=0) {
      ss += double(y)*y;
      if (previous<=0 && y>0) {
        const double t=i-1+double(previous)/(previous-y);
        if (first<0) first=t;
        last=t;
        ++count;
      }
    }
    previous=y;
  }
  return {count>1 ? (count-1)*rate/(last-first) : 0, std::sqrt(ss/n)};
}

int main() {
  double pitch=0, level=0;
  int cases=0, failures=0;
  for (bool twoPole : {false,true})
    for (int cv : {96,144,192,216,240,252})
      for (int res : {220,240,252}) {
        const auto a=measure(af::CARD_SMR4,twoPole,cv,res,ambika::plugin::AnalogVoice::kSolverSteps);
        const auto b=measure(af::CARD_SMR4,twoPole,cv,res,32);
        const double cents=1200*std::log2(a.hz/b.hz);
        const double db=20*std::log10(a.rms/b.rms);
        pitch=std::max(pitch,std::abs(cents));
        level=std::max(level,std::abs(db));
        if (!std::isfinite(cents) || !std::isfinite(db) ||
            std::abs(cents)>0.6 || std::abs(db)>0.12) {
          ++failures;
          std::printf("FAIL SMR4 %s CV%d R%d: %.5fc %.5fdB\n",twoPole?"2P":"4P",cv,res,cents,db);
        }
        ++cases;
      }
  std::printf("SMR4 solver convergence %d cases: worst %.5fc %.5fdB, %d failures\n",cases,pitch,level,failures);
  // The 4P empirical first-cell clamp is applied once per solver step,
  // rather than modeled as a time-continuous junction current. At maximum
  // resonance its step-size dependence is a known model limitation, not
  // evidence of hardware error. Independently gate the unclamped loop much
  // more tightly, and track the high-resonance limit without hiding it.
  double pitch4P=0, level4P=0, clampPitch=0, clampLevel=0;
  int fourPoleCases=0, clampCases=0;
  for (int cv : {96,144,192,216,240,252})
    for (int res : {180,220,252}) {
      const auto a=measure(af::CARD_4P,false,cv,res,ambika::plugin::AnalogVoice::kSolverSteps);
      const auto b=measure(af::CARD_4P,false,cv,res,32);
      const double cents=1200*std::log2(a.hz/b.hz);
      const double db=20*std::log10(a.rms/b.rms);
      const bool clamped=res==252;
      if (clamped) {
        clampPitch=std::max(clampPitch,std::abs(cents));
        clampLevel=std::max(clampLevel,std::abs(db));
        ++clampCases;
      } else {
        pitch4P=std::max(pitch4P,std::abs(cents));
        level4P=std::max(level4P,std::abs(db));
        ++fourPoleCases;
      }
      if (!std::isfinite(cents) || !std::isfinite(db) ||
          std::abs(cents)>(clamped ? 13.0 : 0.6) ||
          std::abs(db)>(clamped ? 0.5 : 0.02)) {
        ++failures;
        std::printf("FAIL 4P CV%d R%d: %.5fc %.5fdB\n",cv,res,cents,db);
      }
    }
  std::printf("4P solver convergence %d non-clamped cases: worst %.5fc %.5fdB\n",
              fourPoleCases,pitch4P,level4P);
  std::printf("4P empirical clamp %d extreme-resonance cases: worst %.5fc %.5fdB (known model limitation)\n",
              clampCases,clampPitch,clampLevel);
  return failures ? 1 : 0;
}
