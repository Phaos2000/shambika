// GPL-3.0-or-later. Observe real controller modulation through engine and processor.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace lfo_compat {
using Values=std::array<int,3>;
constexpr int lengths[]={96,72,64,48,36,32,24,16,12,8,6,4,3,2,1};
enum Event { none, start, tick, stop, continue_at_30 };

template<class Configure,class Render>
int External(const char* path,Configure configure,Render render,bool only_stepped_two=false) {
  int failures=0, rows=0;
  for(double rate:{44100.,48000.,96000.}) for(bool smooth:{false,true})
    for(int div=0;div<15;++div) for(int mask:{1,2,4,7}) {
      // All divisions together, plus individual LFOs at a representative
      // six-tick division and at the formerly broken single-tick division.
      if(mask!=7 && div!=10 && div!=14) continue;
      if(only_stepped_two && (smooth || div!=13 || mask!=7)) continue;
      // The existing 300 passing rows are retained. Focused recovery still
      // enables LFO1, but only reports the six affected LFO2/3 rows.
      const int witness=only_stepped_two ? (mask&6) : mask;
      configure(rate,mask,div,smooth);
      const int len=lengths[div], interval=int(std::lround(rate/48.));
      const double expected_ms=1000.*len*interval/rate;
      const int settle=int(std::ceil(rate*.005));
      auto advance=[&](int n,Event ev=none) {
        Values v{};
        bool first=true;
        while(n>0) {
          const int block=std::min(n,64);
          v=render(block,first?ev:none);
          first=false; n-=block;
        }
        return v;
      };
      advance(settle,start);
      int errors[3]={}, wraps[3]={}, previous[3]={-1,-1,-1}, points=0;
      double first[3]={},last[3]={},max_error[3]={};
      bool progressed[3]={};
      for(int k=0;k<=2*len+2;++k) {
        int offset=0;
        for(int quarter=1;quarter<=4;++quarter) {
          const int end=interval*quarter/4;
          const Values v=advance(end-offset,quarter==1?tick:none);
          offset=end;
          ++points;
          for(int i=0;i<3;++i) if(witness&(1<<i)) {
            const bool sweep=smooth || (mask&((1<<i)-1))==0 || len==1;
            // First pulse has no period estimate, so its phase is held.
            const double frac=sweep && k>0 ? double(end-1)/interval : 0.;
            const double phase=((k%len)+frac)/len;
            const double error=std::abs(std::remainder(v[i]/256.-phase,1.));
            // Previous pulse interval is measured at the native 1.02ms
            // cadence. Allow two held controls and interval quantization.
            const double tolerance=sweep && k>0 ? 0.0045/(len*interval/rate)+1.01/256. : 1.01/256.;
            errors[i]+=error>tolerance;
            max_error[i]=std::max(max_error[i],error*expected_ms);
            const double t=1000.*(k*interval+end)/rate;
            if(previous[i]>=128 && v[i]<128) {
              if(!wraps[i]) first[i]=t;
              last[i]=t; ++wraps[i];
            }
            // The intentionally stepped two-tick division has exactly
            // two values: 0 and 128. It must not be required to exceed 128.
            if(k>0 && v[i]>=128) progressed[i]=true;
            previous[i]=v[i];
          }
        }
      }
      // Missing clocks may complete the current interpolation, but must
      // not synthesize another tick or cycle. Explicit Stop freezes phase.
      const Values held=advance(interval*3), held2=advance(interval*2);
      const Values stopped=advance(settle,stop), ignored=advance(interval*2,tick);
      const Values continued=advance(settle,continue_at_30);
      const Values spp=advance(settle,tick);
      for(int i=0;i<3;++i) if(witness&(1<<i)) {
        const double measured=wraps[i]>1?(last[i]-first[i])/(wraps[i]-1):-1.;
        const bool dropout=held[i]==held2[i], stop_ok=stopped[i]==ignored[i];
        const int wanted=(30%len)*256/len;
        const bool spp_ok=std::abs(spp[i]-wanted)<=1 && std::abs(continued[i]-wanted)<=1;
        const bool pass=errors[i]==0 && wraps[i]>=2 && progressed[i] &&
          std::abs(measured-expected_ms)<5.5 && dropout && stop_ok && spp_ok;
        std::printf("PULSE,%s,%.0f,%d,%d,%d,%d,%.6f,%.6f,%d,%d,%d,%.6f,%d,%d,%d,%s\n",
          path,rate,int(smooth),mask,i+1,len,expected_ms,measured,wraps[i],points,errors[i],
          max_error[i],int(dropout),int(stop_ok),int(spp_ok),pass?"PASS":"FAIL");
        ++rows; failures+=!pass;
      }
    }
  std::printf("PULSE_VERDICT,%s,%d,%d,%s\n",path,rows,failures,failures?"FAIL":"PASS");
  return failures;
}
} // namespace lfo_compat
