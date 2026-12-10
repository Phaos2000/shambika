// GPL-3.0-or-later. Focused compatibility tests; no repeat of host timing matrix.
#include "engine.h"
#include "lfo_compat_cases.h"
#include <cstring>
#include <fstream>
#include <memory>
#include <string>

using namespace ambika;
using namespace ambika::plugin;
using namespace lfo_compat;

// The same probe can be built against the frozen Part API and the new one.
template<class P> void ClockPart(P& p,bool host,uint64_t tick) {
  if(host) {
    if constexpr(requires { p.ClockHost(tick); }) { p.ClockHost(tick); return; }
  }
  if constexpr(requires { p.Clock(host); }) p.Clock(host);
  else p.Clock();
}
template<class P> void UpdatePart(P& p,int refresh,bool host,double ticks) {
  if constexpr(requires { p.UpdateLfos(refresh,host,ticks); }) p.UpdateLfos(refresh,host,ticks);
  else p.UpdateLfos(refresh);
}

int Pulse() {
  auto e=std::make_unique<Engine>();
  auto configure=[&](double rate,int mask,int div,bool smooth) {
    e->Init(rate);
    Patch p=e->part(0).patch();
    for(int i=0;i<3;++i) {
      p.env_lfo[i].shape=LFO_WAVEFORM_RAMP;
      p.env_lfo[i].rate=(mask&(1<<i))?div:kNumSyncedLfoRates+24;
      p.env_lfo[i].retrigger_mode=LFO_SYNC_MODE_FREE;
    }
    e->part(0).SetPatch(p);e->part(0).set_smooth_sync_lfos(smooth);
  };
  auto render=[&](int n,Event event) {
    if(event==start){e->SetExternalClock(true);e->ExternalClockStart();}
    if(event==stop)e->ExternalClockStop();
    if(event==tick)e->ExternalClockTick();
    if(event==continue_at_30)e->ExternalClockStart(30);
    float l[64],r[64];e->Render(l,r,n);
    Values v{};for(int i=0;i<3;++i)v[i]=e->voice(0).modulation_source(MOD_SRC_LFO_1+i);
    return v;
  };
  return External("engine",configure,render);
}

int Envelopes() {
  int failures=0;
  for(bool host:{false,true}) for(bool smooth:{false,true}) {
    VoiceCard actual[kNumVoices], reference;
    for(auto& v:actual)v.Init();
    reference.Init();
    Part part;part.Init(actual);part.AssignVoices(1);
    Patch p=part.patch();
    const int divs[]={14,10,0};
    for(int i=0;i<3;++i) {
      p.env_lfo[i].attack=1;p.env_lfo[i].decay=1;p.env_lfo[i].sustain=0;
      p.env_lfo[i].rate=divs[i];p.env_lfo[i].shape=LFO_WAVEFORM_RAMP;
      p.env_lfo[i].retrigger_mode=LFO_SYNC_MODE_MASTER;
    }
    for(auto& m:p.modulation)m.amount=0;
    part.SetPatch(p);part.set_smooth_sync_lfos(smooth);
    reference.set_patch(part.patch());reference.Kill();
    // Let actual voicecard parameters populate ADSR rate tables.
    for(int n=0;n<4;++n){actual[0].ProcessBlock();reference.ProcessBlock();}
    part.Start(0);
    int errors[3]={},nonzero[3]={},triggers[3]={};
    const int active=193*20,total=active+100;
    for(int n=0;n<total;++n) {
      const bool pulse=n<active && n%20==0;
      if(pulse) {
        ClockPart(part,host,static_cast<uint64_t>(n/20));
        for(int i=0;i<3;++i) if((n/20)%lengths[divs[i]]==0) {
          reference.TriggerEnvelope(i,ATTACK);++triggers[i];
        }
      }
      // For host, freeze phase before the next boundary in the simulated
      // dropout section; for real MIDI no Clock call is made.
      const double ticks=std::min(n/20.,(active-1)/20.);
      UpdatePart(part,n&1,host,ticks);
      actual[0].ProcessBlock();reference.ProcessBlock();
      for(int i=0;i<3;++i) {
        int value=actual[0].modulation_source(MOD_SRC_ENV_1+i);
        errors[i]+=value!=reference.modulation_source(MOD_SRC_ENV_1+i);
        nonzero[i]+=value>0;
      }
    }
    for(int i=0;i<3;++i) {
      const bool pass=errors[i]==0&&nonzero[i]>0&&triggers[i]>1;
      std::printf("MASTER,%s,%d,%d,%d,%d,%d,%s\n",host?"host":"pulse",int(smooth),i+1,triggers[i],errors[i],nonzero[i],pass?"PASS":"FAIL");
      failures+=!pass;
    }
  }
  for(bool host:{false,true}) for(bool smooth:{false,true}) {
    VoiceCard actual[kNumVoices];
    for(auto& v:actual)v.Init();
    Part part;part.Init(actual);part.AssignVoices(1);
    Patch p=part.patch();
    // All three slave LFOs should reset on an actual note trigger. Use
    // a non-boundary note at tick 3.25, then confirm their next progression.
    for(int i=0;i<3;++i) {
      p.env_lfo[i].rate=10;p.env_lfo[i].shape=LFO_WAVEFORM_RAMP;
      p.env_lfo[i].retrigger_mode=LFO_SYNC_MODE_SLAVE;
    }
    part.SetPatch(p);part.set_smooth_sync_lfos(smooth);part.Start(0);
    Values before{},reset{},after{};
    for(int n=0;n<=101;++n) {
      if(n%20==0)ClockPart(part,host,static_cast<uint64_t>(n/20));
      if(n==65)part.PlayVoice(0,60,100,0);
      UpdatePart(part,n&1,host,n/20.);
      if(n==63||n==65||n==101) for(int i=0;i<3;++i) {
        auto& v=n==63?before:n==65?reset:after;
        v[i]=actual[0].modulation_source(MOD_SRC_LFO_1+i);
      }
    }
    for(int i=0;i<3;++i) {
      bool pass=before[i]>60&&reset[i]<=1&&after[i]>20;
      std::printf("SLAVE,%s,%d,%d,%d,%d,%d,%s\n",host?"host":"pulse",int(smooth),i+1,before[i],reset[i],after[i],pass?"PASS":"FAIL");
      failures+=!pass;
    }
  }
  std::printf("ENVELOPE_VERDICT,%d,%s\n",failures,failures?"FAIL":"PASS");
  return failures;
}

int Internal() {
  int failures=0;
  for(double rate:{44100.,48000.,96000.})for(bool smooth:{false,true}) {
    auto e=std::make_unique<Engine>();e->Init(rate);e->SetTempo(120.);
    Patch p=e->part(0).patch();
    for(int i=0;i<3;++i){p.env_lfo[i].rate=14;p.env_lfo[i].shape=LFO_WAVEFORM_RAMP;p.env_lfo[i].retrigger_mode=LFO_SYNC_MODE_FREE;}
    e->part(0).SetPatch(p);e->part(0).set_smooth_sync_lfos(smooth);e->NoteOn(0,60,100);
    int previous[3]={-1,-1,-1},wraps[3]={};double first[3]={},last[3]={};
    for(int at=0;at<int(rate*.28);at+=32){float l[32],r[32];e->Render(l,r,32);
      for(int i=0;i<3;++i){int v=e->voice(0).modulation_source(MOD_SRC_LFO_1+i);if(previous[i]>=128&&v<128){if(!wraps[i])first[i]=at/rate;last[i]=at/rate;++wraps[i];}previous[i]=v;}
    }
    for(int i=0;i<3;++i){double ms=wraps[i]>1?1000*(last[i]-first[i])/(wraps[i]-1):-1;
      bool pass=wraps[i]>=9&&std::abs(ms-1000./48.)<0.6;
      std::printf("INTERNAL,%.0f,%d,%d,%d,%.6f,%s\n",rate,int(smooth),i+1,wraps[i],ms,pass?"PASS":"FAIL");failures+=!pass;}
  }
  return failures;
}

int PCM(const char* path) {
  std::ofstream out(path,std::ios::binary);
  if(!out)return 2;
  int cases=0,failures=0;
  for(double rate:{44100.,48000.,96000.})for(int wave=0;wave<20;wave+=3)for(int mode=0;mode<3;++mode) {
    auto e=std::make_unique<Engine>();e->Init(rate);
    Patch p=e->part(0).patch();
    for(int i=0;i<3;++i) {
      p.env_lfo[i].shape=(wave+i)%LFO_WAVEFORM_LAST;
      p.env_lfo[i].rate=kNumSyncedLfoRates+68+i*12;
      p.env_lfo[i].retrigger_mode=mode;
      p.env_lfo[i].attack=1;p.env_lfo[i].decay=12;p.env_lfo[i].sustain=110;
    }
    p.modulation[2]={MOD_SRC_LFO_1,MOD_DST_OSC_1,10};
    p.modulation[4]={MOD_SRC_LFO_2,MOD_DST_FILTER_CUTOFF,22};
    p.modulation[6]={MOD_SRC_LFO_3,MOD_DST_MIX_BALANCE,20};
    e->part(0).SetPatch(p);e->part(0).set_smooth_sync_lfos((wave+mode)&1);
    const int clock=mode; // stopped host, playing host, external pulses
    if(clock==1)e->SetTransport(true,.371);
    if(clock==2){e->SetExternalClock(true);e->ExternalClockStart();}
    e->SetTempo(120.);e->NoteOn(0,60,100);
    const int interval=int(std::lround(rate/48.));
    const int total=int(rate*.35);int at=0;
    double energy=0;
    while(at<total) {
      if(clock==2 && at%interval==0)e->ExternalClockTick();
      if(clock==1)e->SetTransport(true,.371+at/rate*2.);
      int n=std::min(64,total-at);
      if(clock==2)n=std::min(n,interval-at%interval);
      if(at<total/2)n=std::min(n,total/2-at);
      if(at==total/2){e->NoteOff(0,60);e->NoteOn(0,67,104);}
      float l[64],r[64];e->Render(l,r,n);
      out.write(reinterpret_cast<const char*>(l),n*sizeof(float));
      out.write(reinterpret_cast<const char*>(r),n*sizeof(float));
      for(int i=0;i<n;++i)energy+=double(l[i])*l[i]+double(r[i])*r[i];
      for(int i=0;i<3;++i){const uint8_t v=e->voice(0).modulation_source(MOD_SRC_LFO_1+i);out.write(reinterpret_cast<const char*>(&v),1);}
      at+=n;
    }
    const bool pass=std::isfinite(energy)&&energy>1e-6;
    std::printf("FREE_PCM,%.0f,%d,%d,%.12g,%s\n",rate,wave,mode,energy,pass?"PASS":"FAIL");
    ++cases;failures+=!pass;
  }
  std::printf("FREE_PCM_VERDICT,%d,%d,%s\n",cases,failures,failures?"FAIL":"PASS");
  return failures||!out?1:0;
}

int main(int argc,char** argv) {
  if(argc==3&&std::strcmp(argv[1],"--pcm")==0)return PCM(argv[2]);
  if(argc==2&&std::strcmp(argv[1],"--pulse")==0)return Pulse()?1:0;
  if(argc==2&&std::strcmp(argv[1],"--envelopes")==0)return Envelopes()?1:0;
  int failures=Pulse()+Envelopes()+Internal();
  std::printf("COMPAT_VERDICT,%d,%s\n",failures,failures?"FAIL":"PASS");
  return failures?1:0;
}
