// Numerical convergence of the production Ambika ladder models.
// The finer reference uses the same circuit, input hold and output stages;
// this is a solver test, not a measurement of an assembled board.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "ambika_filters.h"
#include "analog.h"
#include "engine.h"

namespace af = ambika_filters;
constexpr double rate = 78400.0;
struct Oscillation { double hz, rms; };

Oscillation measure(af::Card card, bool twoPole, int cv, int res, int steps, bool tuned=false,
                    double nativeRate=rate/2, int os=2) {
  const double sampleRate=nativeRate*os;
  af::VoiceFilter f;
  f.Init(sampleRate,nativeRate,steps);
  f.SetCard(card);
  f.SetTwoPole(twoPole);
  f.SetTunedWhistle(tuned);
  f.SetControls(cv,res,0,1.0f);
  const int n = static_cast<int>(sampleRate*0.5);
  double first=-1,last=-1,ss=0;
  int count=0;
  float previous=0;
  for (int i=-2*n; i<n; ++i) {
    if ((i+2*n)%os == 0) f.Tick();
    const float y = f.Process(i < -2*n+15*os ? 0.25f : 0.f);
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
  return {count>1 ? (count-1)*sampleRate/(last-first) : 0, std::sqrt(ss/n)};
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
  // The time-continuous empirical first-cell clamp must converge under
  // subdivision even at extreme resonance. It remains an approximation,
  // not a measured diode current law.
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
          std::abs(cents)>0.6 ||
          std::abs(db)>0.02) {
        ++failures;
        std::printf("FAIL 4P CV%d R%d: %.5fc %.5fdB\n",cv,res,cents,db);
      }
    }
  std::printf("4P solver convergence %d non-clamped cases: worst %.5fc %.5fdB\n",
              fourPoleCases,pitch4P,level4P);
  std::printf("4P empirical clamp %d extreme-resonance cases: worst %.5fc %.5fdB\n",
              clampCases,clampPitch,clampLevel);
  // Recalibrated optional tuning must track the nominal cutoff law.
  // Natural circuit detuning remains unchanged when this addition is off.
  double worstTuned=0;
  int tunedCases=0;
  for (int cv : {96,144,192,216,240,252})
    for (int res : {180,220,252}) {
      const auto osc=measure(af::CARD_4P,false,cv,res,ambika::plugin::AnalogVoice::kSolverSteps,true);
      const double cents=1200*std::log2(osc.hz/af::CutoffToHz(af::CARD_4P,cv));
      worstTuned=std::max(worstTuned,std::abs(cents));
      if (!std::isfinite(cents) || std::abs(cents)>0.6) {
        ++failures;
        std::printf("FAIL tuned 4P CV%d R%d: %.5fc\n",cv,res,cents);
      }
      ++tunedCases;
    }
  std::printf("4P tuned whistle %d cases: worst %.5fc\n",tunedCases,worstTuned);
  // Each pair lies halfway between cutoff rows (1 + 6*n) and resonance
  // columns (211 + 4*n). A regenerated SMR4 table must tune both output taps.
  struct TunedPoint { int cv, res; };
  const auto checkSmrTuning = [&](double nativeRate, int os) {
    double worstSmrTuned=0;
    for (const auto& point : {TunedPoint{160,213}, TunedPoint{214,233}, TunedPoint{238,249}}) {
      for (bool twoPole : {false,true}) {
        const auto osc=measure(af::CARD_SMR4,twoPole,point.cv,point.res,
                               ambika::plugin::AnalogVoice::kSolverSteps,true,nativeRate,os);
        const double cents=1200*std::log2(osc.hz/af::CutoffToHz(af::CARD_SMR4,point.cv));
        const bool pass=std::isfinite(cents) && std::abs(cents)<=0.6 &&
                        std::isfinite(osc.rms) && osc.rms>=0.02;
        if (!pass) ++failures;
        worstSmrTuned=std::max(worstSmrTuned,std::abs(cents));
        std::printf("%s tuned SMR4 LP%d CV%d R%d: %+.5fc %.5fVrms\n",
                    pass?"ok":"FAIL",twoPole?2:4,point.cv,point.res,cents,osc.rms);
      }
    }
    std::printf("SMR4 %.6f Hz %dx off-grid tuned whistle: worst %.5fc\n",nativeRate,os,worstSmrTuned);
  };
  checkSmrTuning(rate/2,2);  // original nominal-clock regression
  for (int os : {ambika::plugin::Engine::kOversampling, ambika::plugin::Engine::kMaxOversampling})
    checkSmrTuning(ambika::plugin::Engine::kNativeSampleRate,os);
  // Driven response with the same native DAC hold and input as the engine,
  // against a 16x finer solver. Do not compare waveform phase above the
  // oscillation onset: the unlocked oscillator phase is not reproducible.
  double worstDriven=0, worstWave=0;
  int drivenCases=0;
  constexpr int n=static_cast<int>(rate/4);
  for (int cv : {96,144,192,216,240,252})
    for (int res : {0,128,152,240,252})
      for (bool square : {false,true}) {
        af::VoiceFilter coarse, fine;
        coarse.Init(rate,rate/2,ambika::plugin::AnalogVoice::kSolverSteps);
        fine.Init(rate,rate/2,32);
        coarse.SetCard(af::CARD_4P);
        fine.SetCard(af::CARD_4P);
        coarse.SetControls(cv,res,0,1.f);
        fine.SetControls(cv,res,0,1.f);
        double aa=0,bb=0,dd=0;
        for (int i=-4*n; i<n; ++i) {
          const int phase=(((i+4*n)/2)*13)%392;
          const float input=af::kDacVolts*(square ? (phase<196?1.f:-1.f) : float(phase*2-392)/392.f);
          if (i%2==0) { coarse.Tick(); fine.Tick(); }
          const float x=coarse.Process(input), y=fine.Process(input);
          if (i>=0) { aa+=x*x; bb+=y*y; dd+=(x-y)*(x-y); }
        }
        const double db=10*std::log10(aa/bb), relative=std::sqrt(dd/bb);
        worstDriven=std::max(worstDriven,std::abs(db));
        if (res<=152) worstWave=std::max(worstWave,relative);
        if (!std::isfinite(db) || !std::isfinite(relative) || std::abs(db)>0.09
            || (res<=152 && relative>0.008)) {
          ++failures;
          std::printf("FAIL driven 4P CV%d R%d %s: %.5fdB %.6f relative\n",
                      cv,res,square?"square":"saw",db,relative);
        }
        ++drivenCases;
      }
  std::printf("4P driven convergence %d cases: worst %.5fdB RMS; below onset %.6f waveform-relative\n",
              drivenCases,worstDriven,worstWave);
  return failures ? 1 : 0;
}
