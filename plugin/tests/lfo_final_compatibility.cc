// GPL-3.0-or-later. Focused follow-up; no repeat of host timing matrix.
#include "engine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <string>
using namespace ambika;
using namespace ambika::plugin;
using Values = std::array<int,3>;

static Values read(Engine& e, int src) {
  return {e.voice(0).modulation_source(src),e.voice(0).modulation_source(src+1),
          e.voice(0).modulation_source(src+2)};
}
static void render(Engine& e,int count) {
  float l[256],r[256];
  while(count>0){int n=std::min(count,256);e.Render(l,r,n);count-=n;}
}
static std::unique_ptr<Engine> setup(double rate, int div, int sync, bool smooth) {
  auto e=std::make_unique<Engine>();
  e->Init(rate);
  e->SetTempo(120.0);
  auto p=e->part(0).patch();
  for(int i=0;i<3;++i){
    p.env_lfo[i].rate=div;
    p.env_lfo[i].shape=LFO_WAVEFORM_RAMP;
    p.env_lfo[i].retrigger_mode=sync;
  }
  e->part(0).SetPatch(p);
  e->part(0).set_smooth_sync_lfos(smooth);
  return e;
}
static int free_pcm(const std::string& dir) {
  int failures=0,cases=0;
  for(double rate:{44100.,48000.,96000.})for(bool playing:{false,true})
    for(int variant:{0,1}){
      auto e=setup(rate,kNumSyncedLfoRates+100,LFO_SYNC_MODE_FREE,false);
      auto p=e->part(0).patch();
      const int shapes[2][3]={{LFO_WAVEFORM_RAMP,LFO_WAVEFORM_TRIANGLE,LFO_WAVEFORM_S_H},
                             {LFO_WAVEFORM_SQUARE,LFO_WAVEFORM_WAVE_1,LFO_WAVEFORM_WAVE_16}};
      for(int i=0;i<3;++i){
        p.env_lfo[i].shape=shapes[variant][i];
        p.env_lfo[i].rate=kNumSyncedLfoRates+105+i*8;
        p.env_lfo[i].retrigger_mode=variant&&i==1?LFO_SYNC_MODE_SLAVE:
                                    variant&&i==2?LFO_SYNC_MODE_MASTER:LFO_SYNC_MODE_FREE;
        p.env_lfo[i].attack=1;p.env_lfo[i].decay=1;
        p.env_lfo[i].sustain=100;p.env_lfo[i].release=20;
      }
      p.modulation[2]={MOD_SRC_LFO_1,MOD_DST_OSC_1_2_FINE,16};
      p.modulation[4]={MOD_SRC_LFO_2,MOD_DST_FILTER_CUTOFF,12};
      p.modulation[6]={MOD_SRC_LFO_3,MOD_DST_MIX_BALANCE,16};
      e->part(0).SetPatch(p);
      std::string name=dir+"/free-"+std::to_string(int(rate))+"-"+std::to_string(playing)+"-"+std::to_string(variant)+".pcm";
      std::ofstream pcm(name,std::ios::binary);
      Values low={255,255,255},high={0,0,0};
      double energy=0;bool finite=true;
      int total=int(rate),at=0;float l[64],r[64];
      while(at<total){
        e->SetTransport(playing,2.*at/rate,at==0);
        if(at==0)e->NoteOn(0,60,100);
        int n=std::min(64,total-at);
        e->Render(l,r,n);
        auto v=read(*e,MOD_SRC_LFO_1);
        for(int i=0;i<3;++i){low[i]=std::min(low[i],v[i]);high[i]=std::max(high[i],v[i]);}
        for(int i=0;i<n;++i){finite &= std::isfinite(l[i])&&std::isfinite(r[i]);
          energy+=double(l[i])*l[i]+double(r[i])*r[i];
          pcm.write(reinterpret_cast<const char*>(&l[i]),sizeof(float));
          pcm.write(reinterpret_cast<const char*>(&r[i]),sizeof(float));}
        at+=n;
      }
      bool ok=finite&&energy>0.001&&bool(pcm);
      for(int i=0;i<3;++i)ok &= high[i]-low[i]>5;
      std::printf("FREE_PCM,%d,%d,%d,%d,%.9f,%d,%d,%d,%s\n",int(rate),int(playing),variant,total,energy,
                  high[0]-low[0],high[1]-low[1],high[2]-low[2],ok?"PASS":"FAIL");
      failures+=!ok;++cases;
    }
  std::printf("FREE_PCM_VERDICT,%d,%d\n",cases,failures);
  return failures;
}
static int external(const std::string& dir,bool baseline) {
  std::ofstream trace(dir+"/external-legacy.csv");
  int failures=0,rows=0,overflow_fail=0;
  for(double rate:{44100.,48000.,96000.})for(bool smooth:{false,true})
    for(int div=0;div<15;++div){
      auto e=setup(rate,div,LFO_SYNC_MODE_FREE,smooth);
      e->SetExternalClock(true);e->ExternalClockStart();
      e->NoteOn(0,60,100);
      const int interval=int(std::lround(rate/48.));
      bool ok=true;int samples=0;
      for(int pulse=0;pulse<6;++pulse){
        e->ExternalClockTick();
        int prev=0;
        for(int q=1;q<=4;++q){
          int next=interval*q/4;render(*e,next-prev);prev=next;
          auto v=read(*e,MOD_SRC_LFO_1);
          if(div<14) trace<<int(rate)<<','<<smooth<<','<<div<<','<<pulse<<','<<q<<','<<v[0]<<','<<v[1]<<','<<v[2]<<'\n';
          // Ignore initial pulse and full-period edge, where native hold
          // and a previous-period estimate can straddle the next pulse.
          if(div==14&&pulse>=2&&q<=3){
            for(int i=0;i<3;++i){int expected=q*64;ok &= std::abs(v[i]-expected)<=40;++samples;}
          }
        }
      }
      if(div==14){
        std::printf("EXTERNAL_96,%d,%d,%d,%s\n",int(rate),int(smooth),samples,ok?"PASS":"FAIL");
        overflow_fail+=!ok;++rows;
      }
    }
  failures+=!bool(trace);
  // Explicit negative control: the uncorrected table must fail the ramp
  // oracle, while the corrected source must pass all six scenarios.
  failures+=baseline?(overflow_fail!=rows):(overflow_fail!=0);
  std::printf("EXTERNAL_VERDICT,%d,%d,%s\n",rows,overflow_fail,failures?"FAIL":"PASS");
  return failures;
}
static int retrigger() {
  int failures=0;
  for(double rate:{44100.,48000.,96000.})for(bool smooth:{false,true}){
    // All three host-master envelopes must attack once on each quarter
    // cycle, then decay back to zero, without being held in attack.
    auto e=setup(rate,6,LFO_SYNC_MODE_MASTER,smooth);
    auto p=e->part(0).patch();
    for(int i=0;i<3;++i){p.env_lfo[i].attack=1;p.env_lfo[i].decay=1;p.env_lfo[i].sustain=0;p.env_lfo[i].release=1;}
    for(auto& m:p.modulation) if(m.destination==MOD_DST_ATTACK||m.destination==MOD_DST_DECAY||m.destination==MOD_DST_RELEASE)m.amount=0;
    e->part(0).SetPatch(p);
    int peaks[2][3]{};int quiet[3]{};
    int rises[2][3]{};Values previous={0,0,0};
    float l[16],r[16];int total=int(rate*1.2);
    for(int at=0;at<total;at+=16){
      int n=std::min(16,total-at);
      e->SetTransport(true,2.*at/rate,at==0);e->Render(l,r,n);
      auto v=read(*e,MOD_SRC_ENV_1);double t=(at+n)/rate;
      for(int i=0;i<3;++i){
        for(int k=0;k<2;++k){
          double boundary=.5*(k+1);
          if(t>=boundary-.006&&t<boundary+.025){
            peaks[k][i]=std::max(peaks[k][i],v[i]);
            if(previous[i]<100&&v[i]>=100)++rises[k][i];
          }
        }
        if((t>.07&&t<.45)||(t>.57&&t<.95)||(t>1.07))quiet[i]=std::max(quiet[i],v[i]);
      }
      previous=v;
    }
    bool ok=true;
    for(int i=0;i<3;++i)ok &= peaks[0][i]>100&&peaks[1][i]>100&&rises[0][i]==1&&rises[1][i]==1&&quiet[i]<20;
    std::printf("HOST_MASTER,%d,%d,%d,%d,%d,%d,%d,%d,%s\n",int(rate),int(smooth),rises[0][0],rises[0][1],rises[0][2],rises[1][0],rises[1][1],rises[1][2],ok?"PASS":"FAIL");
    failures+=!ok;
    // A new note retriggers all host-slave LFOs from zero on a fractional
    // host grid; they continue relative to the note rather than absolute PPQ.
    e=setup(rate,6,LFO_SYNC_MODE_SLAVE,smooth);
    int at=0;
    auto segment=[&](int count){
      while(count>0){int n=std::min(count,16);e->SetTransport(true,.371+2.*at/rate,at==0);
        e->Render(l,r,n);at+=n;count-=n;}
      return read(*e,MOD_SRC_LFO_1);
    };
    auto before=segment(int(rate*.07));e->NoteOn(0,60,100);
    auto reset=segment(int(rate*.005));auto later=segment(int(rate*.12));
    bool slave=true;for(int i=0;i<3;++i)slave &= before[i]>70&&reset[i]<20&&std::abs(later[i]-64)<=24;
    std::printf("HOST_SLAVE,%d,%d,%d,%d,%d,%d,%d,%d,%s\n",int(rate),int(smooth),reset[0],reset[1],reset[2],later[0],later[1],later[2],slave?"PASS":"FAIL");
    failures+=!slave;
  }
  std::printf("RETRIGGER_VERDICT,12,%d\n",failures);return failures;
}
int main(int argc,char**argv) {
  if(argc!=3)return 2;
  bool baseline=std::string(argv[1])=="baseline";
  int failures=free_pcm(argv[2])+external(argv[2],baseline);
  if(!baseline)failures+=retrigger();
  return failures?1:0;
}
