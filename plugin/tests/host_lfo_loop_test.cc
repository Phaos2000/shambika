// Host-loop LFO regression against the actual Engine and VoiceCard envelopes.
// Run the exact same test against R7 (historical LFO re-anchor) and R8.
// The oracle enumerates all project-grid cycle starts independently.
#include "engine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>
#include <cstdint>

using namespace ambika;
using namespace ambika::plugin;

namespace {
constexpr double rate=Engine::kNativeSampleRate;
constexpr int control=40;
constexpr double eps=1e-9;
struct Event { double due; int lfo; };

struct Result {
  uint64_t controls=0, wraps=0, expected_attacks=0;
  uint64_t envelope_errors=0, phase_errors=0;
};

void Configure(Engine& e, VoiceCard& reference, bool smooth, bool slave,
               const std::array<int,3>& divs) {
  e.Init(rate);
  const uint8_t owners[kNumVoices]={0,kNoPart,kNoPart,kNoPart,kNoPart,kNoPart};
  e.SetVoiceAssignment(owners);
  PartSettings settings=e.part(0).settings();
  settings.arp_mode=ARP_SEQUENCER_MODE_STEP;
  e.part(0).SetSettings(settings);
  Patch patch=e.part(0).patch();
  for(int i=0;i<3;++i) {
    patch.env_lfo[i].attack=1;
    patch.env_lfo[i].decay=1;
    patch.env_lfo[i].sustain=0;
    patch.env_lfo[i].rate=divs[i];
    patch.env_lfo[i].shape=LFO_WAVEFORM_RAMP;
    patch.env_lfo[i].retrigger_mode=slave?LFO_SYNC_MODE_SLAVE:LFO_SYNC_MODE_MASTER;
  }
  for(auto& mod:patch.modulation)mod.amount=0;
  e.part(0).SetPatch(patch);
  e.part(0).set_smooth_sync_lfos(smooth);
  e.part(0).AllSoundOff();
  reference.Init();
  reference.set_patch(e.part(0).patch());
  reference.Kill();
  // Both use the original native envelope update, including parameter setup.
  for(int i=0;i<4;++i) {
    float l[control],r[control];
    e.Render(l,r,control);
    reference.ProcessBlock();
  }
}

Result Run(double bpm,HostCycle cycle,int repetitions,bool smooth,bool slave,
           int partition) {
  auto engine=std::make_unique<Engine>();
  auto reference=std::make_unique<VoiceCard>();
  constexpr int lengths[]={96,72,64,48,36,32,24,16,12,8,6,4,3,2,1};
  const std::array<int,3> divs=slave?std::array<int,3>{10,10,10}:
      std::array<int,3>{14,13,10};
  Configure(*engine,*reference,smooth,slave,divs);
  engine->SetTempo(bpm);
  const double span=cycle.end-cycle.start;
  const double slope=bpm*24.0/(60.0*rate);
  std::vector<Event> events;
  // Independent list of all eligible cycle starts, end-exclusive.
  for(int ep=0;ep<repetitions;++ep)
    for(int64_t tick=static_cast<int64_t>(std::ceil(cycle.start));tick<cycle.end;++tick)
      for(int i=0;i<3;++i)
        if(tick%lengths[divs[i]]==0)
          events.push_back({double(tick)+ep*span,i});
  const int64_t frames=static_cast<int64_t>(std::ceil(repetitions*span/slope));
  const std::array<int,7> chunks{{17,31,113,256,43,77,64}};
  uint64_t event_cursor=0;
  int64_t frame=0,previous_epoch=0,callbacks=0;
  Result result;
  uint64_t shown=0;
  while(frame<frames) {
    const double global=cycle.start+double(frame)*slope;
    const int64_t epoch=static_cast<int64_t>(std::floor((global-cycle.start)/span+eps));
    const double ppq=(global-double(epoch)*span)/24.0;
    const uint32_t wraps=static_cast<uint32_t>(epoch-previous_epoch);
    result.wraps+=wraps;
    previous_epoch=epoch;
    engine->SetTransport(true,ppq,false,wraps,false,cycle,true);
    if(frame==0 && slave)engine->NoteOn(0,60,100);
    const int n=static_cast<int>(std::min<int64_t>(chunks[(callbacks+partition)%chunks.size()],frames-frame));
    const int64_t callback_end=frame+n;
    while(frame<callback_end) {
      const bool native_start=frame%control==0;
      const double at=cycle.start+double(frame)*slope;
      int count=static_cast<int>(std::min<int64_t>(control-frame%control,callback_end-frame));
      if(native_start&&!slave) {
        while(event_cursor<events.size()&&events[event_cursor].due<=at+eps) {
          reference->TriggerEnvelope(events[event_cursor].lfo,ATTACK);
          ++event_cursor;
          ++result.expected_attacks;
        }
        reference->ProcessBlock();
      }
      float l[control],r[control];
      engine->Render(l,r,count);
      if(native_start) {
        ++result.controls;
        if(!slave) {
          for(int i=0;i<3;++i) {
            const int actual=engine->voice(0).modulation_source(MOD_SRC_ENV_1+i);
            const int expected=reference->modulation_source(MOD_SRC_ENV_1+i);
            if(actual!=expected) {
              ++result.envelope_errors;
              if(shown++<12)
                std::printf("LFO_LOOP_MISMATCH bpm=%.1f cycle=%.4f:%.4f smooth=%d frame=%lld epoch=%lld global_tick=%.12f lfo=%d envelope=%d expected=%d\n",
                  bpm,cycle.start,cycle.end,int(smooth),(long long)frame,(long long)epoch,at,i+1,actual,expected);
            }
          }
        }
        // LFO1 has native-rate publication in both smoothing modes.
        const double ep=std::floor((at-cycle.start)/span+eps);
        const double project=at-ep*span;
        const double coordinate=slave?at-cycle.start:project;
        const double c=coordinate/lengths[divs[0]];
        const double phase=c-std::floor(c+eps);
        const int expected=std::clamp(int(std::floor(std::max(0.0,phase)*256.0)),0,255);
        const int actual=engine->voice(0).modulation_source(MOD_SRC_LFO_1);
        const int delta=std::abs(actual-expected);
        if(std::min(delta,256-delta)>1) {
          ++result.phase_errors;
          if(shown++<12)
            std::printf("LFO_PHASE_MISMATCH bpm=%.1f slave=%d frame=%lld tick=%.12f actual=%d expected=%d\n",
              bpm,int(slave),(long long)frame,at,actual,expected);
        }
      }
      frame+=count;
    }
    ++callbacks;
  }
  const bool pass=result.envelope_errors==0&&result.phase_errors==0&&result.wraps==uint64_t(repetitions-1);
  std::printf("LFO_LOOP_RESULT bpm=%.1f cycle=%.4f:%.4f smooth=%d slave=%d partition=%d loops=%d wraps=%llu controls=%llu expected_master_attacks=%llu envelope_errors=%llu phase_errors=%llu %s\n",
    bpm,cycle.start,cycle.end,int(smooth),int(slave),partition,repetitions,
    (unsigned long long)result.wraps,(unsigned long long)result.controls,
    (unsigned long long)result.expected_attacks,(unsigned long long)result.envelope_errors,
    (unsigned long long)result.phase_errors,pass?"PASS":"FAIL");
  return result;
}
}

// Test the precise ownership boundary without changing the native replay oracle.
// The pre-wrap position may be infinitesimally below the declared end because
// a native control block starts at an independently accumulated host anchor.
static unsigned CheckProjectBoundary() {
  HostSequencerClock clock;
  const HostCycle c{7.25,55.75};
  const double e=HostSequencerClock::kGridEpsilon;
  clock.Reset(c.start-1.0,c);
  unsigned n=0,failed=0;
  auto check=[&](bool ok){++n; if(!ok) ++failed;};
  check(clock.Position(c.start-0.5).project_ticks==c.start-0.5);
  check(clock.Position(c.end-2*e).project_ticks==c.end-2*e);
  check(clock.Position(c.end-e/2).project_ticks==c.start);
  check(clock.Position(c.end).project_ticks==c.start);
  check(std::abs(clock.Position(c.end+0.125).project_ticks-(c.start+0.125))<e);
  check(clock.Position(c.end-e/2).continuous_ticks==c.end-e/2);
  check(clock.Observe(c.start,c,1));
  check(clock.Position(c.start-e/2).project_ticks==c.start);
  check(std::abs(clock.Position(c.start-0.125).project_ticks-(c.end-0.125))<e);
  check(std::abs(clock.Position(c.start+0.125).continuous_ticks-(c.end+0.125))<e);
  std::printf("LFO_BOUNDARY_VERDICT cases=%u failed=%u %s\n",n,failed,failed?"FAIL":"PASS");
  return failed;
}

int main() {
  const unsigned boundary_failed=CheckProjectBoundary();
  unsigned cases=0,failed=0;
  uint64_t expected=0,envelope=0,phase=0,controls=0;
  for(double bpm:{125.,170.,333.})
    for(bool smooth:{false,true})
      for(bool slave:{false,true})
        for(HostCycle cycle:{HostCycle{0,48},HostCycle{7.25,55.75}}) {
          const auto r=Run(bpm,cycle,101,smooth,slave,int(cases%7));
          ++cases;failed+=r.envelope_errors!=0||r.phase_errors!=0||r.wraps!=100;
          expected+=r.expected_attacks;envelope+=r.envelope_errors;
          phase+=r.phase_errors;controls+=r.controls;
        }
  std::printf("LFO_LOOP_VERDICT cases=%u failed=%u controls=%llu expected_master_attacks=%llu envelope_errors=%llu phase_errors=%llu %s\n",
    cases,failed,(unsigned long long)controls,(unsigned long long)expected,
    (unsigned long long)envelope,(unsigned long long)phase,failed?"FAIL":"PASS");
  return (failed||boundary_failed)?1:0;
}
