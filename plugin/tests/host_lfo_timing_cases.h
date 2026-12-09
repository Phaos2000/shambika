// GPL-3.0-or-later. Measure delivered modulation, never a parameter readback.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>

namespace lfo_qa {
using Divisions = std::array<int, 3>;
using Values = std::array<int, 3>;
constexpr int lengths[] = {96,72,64,48,36,32,24,16,12,8,6,4,3,2,1};
constexpr const char* names[] = {"1/1","3/4","2/3","1/2","3/8","1/3","1/4","1/6",
    "1/8","1/12","1/16","1/24","1/32","1/48","1/96"};
constexpr double native_period = 40.0 / (20000000.0 / 510.0);

inline double Distance(double a, double b) {
  return std::abs(std::remainder(a - b, 1.0));
}

inline double Ideal(double ppq, int division, bool sweep) {
  double ticks = ppq * 24.0;
  if (!sweep) ticks = std::floor(ticks);
  const double cycles = ticks / lengths[division];
  return cycles - std::floor(cycles);
}

struct Stats {
  int points = 0, wrong = 0, previous = -1, wraps = 0;
  double max_error_ms = 0.0, first_wrap = 0.0, last_wrap = 0.0;
  void Observe(int value, double end_ppq, double time, double bpm,
               int division, bool sweep, double rate) {
    const double period = lengths[division] * 60.0 / (24.0 * bpm);
    // LFO2/3 publish every two native controls. SRC output time is
    // compensated by its reported latency; latest value can be held for
    // at most two controls plus one host sample. Also allow one DAC LSB.
    const double hold = 2.0 * native_period + 2.0 / rate;
    const double actual = value / 256.0;
    double error = Distance(actual, Ideal(end_ppq, division, sweep));
    if (!sweep) {
      error = std::min(error, Distance(actual, Ideal(end_ppq - hold * bpm / 60.0, division, false)));
    }
    const double tolerance = sweep ? hold / period + 1.01 / 256.0 : 1.01 / 256.0;
    ++points;
    wrong += error > tolerance;
    max_error_ms = std::max(max_error_ms, error * period * 1000.0);
    if (previous >= 128 && value < 128) {
      if (!wraps) first_wrap = time;
      last_wrap = time;
      ++wraps;
    }
    previous = value;
  }
  double MeasuredPeriodMs() const {
    return wraps > 1 ? 1000.0 * (last_wrap - first_wrap) / (wraps - 1) : -1.0;
  }
};

template<class Configure, class Render>
int Run(const char* path, Configure configure, Render render) {
  int failures = 0, rows = 0;
  // All three LFOs independently and concurrently at every division,
  // all sample rates and both smoothing modes. Mod sources are read from
  // actual allocated VoiceCard objects after the host has rendered.
  for (double rate : {44100.0, 48000.0, 96000.0})
    for (bool smooth : {false, true})
      for (int mask : {1,2,4,7})
        for (int div = 0; div < 15; ++div) {
          const Divisions divisions = {div,div,div};
          configure(rate, mask, divisions, smooth);
          Stats stats[3];
          const double bpm = 120.0;
          const double period = lengths[div] * 60.0 / (24.0 * bpm);
          const int64_t total = static_cast<int64_t>(std::ceil(rate * (period * 4.5 + 0.01)));
          int64_t at = 0;
          // Keep cadence below half a cycle at the fastest division.
          const int chunks[] = {17, 64, 91, 43};
          int block = 0;
          while (at < total) {
            int n = static_cast<int>(std::min<int64_t>(chunks[block++ & 3], total-at));
            const double ppq = at / rate * bpm / 60.0;
            Values values = render(bpm, ppq, at, at == 0, n, true);
            at += n;
            const double end = at / rate;
            for (int i=0;i<3;++i) if (mask & (1<<i)) {
              const bool sweep = smooth || (mask & ((1<<i)-1)) == 0 || lengths[div] == 1;
              stats[i].Observe(values[i],end*bpm/60.0,end,bpm,div,sweep,rate);
            }
          }
          for (int i=0;i<3;++i) if (mask & (1<<i)) {
            const auto& s = stats[i];
            const double measured = s.MeasuredPeriodMs();
            const bool pass = s.wrong == 0 && s.wraps >= 3 &&
                std::abs(measured - period*1000.0) <= 4.5;
            std::printf("LFO_TIMING,%s,%.0f,%d,%d,%d,%s,%.6f,%.6f,%d,%d,%d,%.6f,%s\n",
                path,rate,int(smooth),mask,i+1,names[div],period*1000,measured,
                s.wraps,s.points,s.wrong,s.max_error_ms,pass?"PASS":"FAIL");
            ++rows;
            failures += !pass;
          }
        }

  // Mixed divisions, arbitrary block partitions, a fractional start,
  // abrupt tempo changes, a backward loop, a sub-tick seek, stop/restart,
  // and a long continuous segment. Deliberately retain the native output
  // granularity; no special test clock or oscillator is substituted.
  for (double rate : {44100.0, 48000.0, 96000.0})
    for (bool smooth : {false,true}) {
      Divisions divs = {0,10,14};
      configure(rate,7,divs,smooth);
      int64_t sample = 0;
      double ppq = 0.371;
      int wrong = 0, points = 0;
      const int chunks[] = {31, 64, 137, 256, 19, 91};
      int block = 0;
      auto segment = [&](double bpm,double seconds,bool jump,bool playing) {
        const int64_t count = static_cast<int64_t>(rate*seconds);
        int64_t at = 0;
        while (at<count) {
          const int n=static_cast<int>(std::min<int64_t>(chunks[(block++)%6],count-at));
          const Values values=render(bpm,ppq,sample,jump && at==0,n,playing);
          ppq+=n/rate*bpm/60.0; sample+=n; at+=n;
          // Queued native blocks predate a seek/tempo boundary; they are
          // intentionally not destroyed. Check immediately after settling.
          if (playing && at/rate>0.005)
            for (int i=0;i<3;++i) {
              Stats s;
              const bool sweep=smooth || i==0 || lengths[divs[i]]==1;
              s.Observe(values[i],ppq,at/rate,bpm,divs[i],sweep,rate);
              wrong+=s.wrong; points+=s.points;
            }
        }
      };
      segment(120,2.5,true,true);
      segment(73,1.25,false,true);
      segment(178,1.25,false,true);
      sample=static_cast<int64_t>(rate*0.5); ppq=1.0;
      segment(178,1.0,true,true);
      sample+=17; ppq+=0.003;  // less than one 24-PPQ tick
      segment(178,1.0,true,true);
      segment(178,0.2,false,false);
      sample=0; ppq=0.0;
      segment(120,30.0,true,true);
      std::printf("LFO_TRANSPORT,%s,%.0f,%d,%d,%d,%s\n",
          path,rate,int(smooth),points,wrong,wrong?"FAIL":"PASS");
      failures += wrong!=0;
    }
  std::printf("LFO_TIMING_VERDICT,%s,%d,%d,%s\n",path,rows,failures,failures?"FAIL":"PASS");
  return failures;
}
}  // namespace lfo_qa
