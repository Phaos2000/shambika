// Independent analytical event oracle for the actual HostSequencerClock.
#include "host_sequencer_clock.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <vector>
#include <limits>
#include <cstdint>

using ambika::plugin::HostCycle;
using ambika::plugin::HostSequencerClock;
struct Event { double time; int64_t tick; };
static int failures=0;
static uint64_t total_events=0;
static void check(bool pass,const char* what) {
  std::printf("%s: %s\n",pass?"PASS":"FAIL",what);
  failures+=!pass;
}
static bool simulate(double rate,double bpm,HostCycle cycle,
                     double start,int repeats,int partition,int phase,
                     bool tempo_changes) {
  constexpr double control_period=40.0/(20000000.0/510.0);
  const double span=cycle.valid()?cycle.length():0.0;
  const double finish=cycle.valid()?cycle.end+(repeats-1)*span:start+192.0;
  std::vector<Event> oracle;
  // Construct the full chronological event list independently of the
  // implementation. The end is exclusive, and each traversal has its
  // own absolute project-grid identity.
  if(cycle.valid()) {
    for(int64_t t=static_cast<int64_t>(std::ceil(start));double(t)<cycle.end;++t)
      oracle.push_back({double(t),t});
    for(int k=1;k<repeats;++k)
      for(int64_t t=static_cast<int64_t>(std::ceil(cycle.start));double(t)<cycle.end;++t)
        oracle.push_back({double(t)+k*span,t});
  } else {
    for(int64_t t=static_cast<int64_t>(std::ceil(start));double(t)<finish;++t)
      oracle.push_back({double(t),t});
  }

  HostSequencerClock clock;
  clock.Reset(start,cycle);
  const std::array<int,9> chunks{{17,64,91,256,43,512,127,1024,4096}};
  size_t consumed=0;
  int64_t previous_epoch=0;
  double global=start, seconds=0.0, native=phase*control_period/17.0;
  double max_late=0.0;
  double last_at=-std::numeric_limits<double>::infinity();
  bool ok=true;
  int callbacks=0, multiwraps=0;
  while(global<finish && ok) {
    int64_t epoch=0;
    if(cycle.valid() && global>=cycle.end)
      epoch=1+static_cast<int64_t>(std::floor((global-cycle.end)/span));
    const double local=global-epoch*span;
    const auto wraps=static_cast<uint32_t>(epoch-previous_epoch);
    if(wraps>1) ++multiwraps;
    ok=ok&&clock.Observe(local,cycle,wraps);
    previous_epoch=epoch;
    double current_bpm=bpm;
    if(tempo_changes) {
      const double factors[]={1.0,0.61,1.37,0.83};
      current_bpm=bpm*factors[(callbacks/13)%4];
    }
    const double slope=current_bpm*24.0/60.0;
    const int n=chunks[(callbacks+partition)%chunks.size()];
    const double duration=n/rate;
    const double end=seconds+duration;
    while(native<end && ok) {
      const double at=global+(native-seconds)*slope;
      if(at>=finish-1e-8)break;
      last_at=at;
      int64_t tick;
      int count=0;
      while(clock.PopDue(at-epoch*span,tick)) {
        if(++count>16 || consumed>=oracle.size()) {ok=false;break;}
        const auto& expected=oracle[consumed++];
        const double lag=at-expected.time;
        max_late=std::max(max_late,lag);
        // At most one original hardware control period, using the
        // largest tempo in the variable-tempo test, plus roundoff.
        if(tick!=expected.tick || lag< -1e-7 ||
           lag>control_period*bpm*1.37*24.0/60.0+1e-6) {
          std::printf("MISMATCH actual=%lld expected=%lld lag=%.12f frame=%d\n",
              (long long)tick,(long long)expected.tick,lag,callbacks);
          ok=false;break;
        }
      }
      native+=control_period;
    }
    // Do not admit the next traversal at finish. The final eligible tick
    // is deliberately earlier than finish in all long-cycle cases.
    seconds=end; global+=duration*slope; ++callbacks;
    if(callbacks>10000000){ok=false;break;}
  }
  size_t expected=0;
  while(expected<oracle.size() && oracle[expected].time<=last_at+1e-8)
    ++expected;
  ok=ok&&consumed==expected;
  total_events+=consumed;
  std::printf("CLOCK_ORACLE rate=%.0f bpm=%.3f cycle=%.4f:%.4f start=%.4f reps=%d partition=%d phase=%d tempo_changes=%d wraps_multi=%d expected=%zu delivered=%zu max_late_ticks=%.9f %s\n",
      rate,bpm,cycle.start,cycle.end,start,repeats,partition,phase,int(tempo_changes),
      multiwraps,expected,consumed,max_late,ok?"PASS":"FAIL");
  return ok;
}
int main() {
  for(double rate:{44100.,48000.,96000.})
    for(double bpm:{73.,125.,170.,333.})
      for(int phase:{0,5,11}) {
        check(simulate(rate,bpm,{0,192},0,101,phase%9,phase,false),
              "101 full cycles: no lost or duplicate project-grid pulses");
        check(simulate(rate,bpm,{0,48},0,101,phase%9,phase,true),
              "101 two-beat cycles with changing tempo and variable callback sizes");
        check(simulate(rate,bpm,{7.25,55.75},7.25,101,phase%9,phase,true),
              "101 nonzero fractional cycles: independent local grid");
      }
  check(simulate(48000.,900.,{0.25,1.75},0.25,1001,8,7,true),
        "multiple complete cycle translations within one callback");
  check(simulate(48000.,170.,{},-24.,1,1,3,true),
        "uninterrupted host position and negative count-in");
  HostSequencerClock clock; int64_t tick;
  clock.Reset(0.0,{0,48});
  check(clock.PopDue(0,tick)&&tick==0&&!clock.PopDue(0,tick),"tick zero commits once");
  // A callback can report the wrap before its boundary control block.
  for(int i=1;i<48;++i)check(clock.PopDue(i,tick)&&tick==i,"pending old traversal pulse");
  check(clock.Observe(0.002,{0,48},1)&&clock.PopDue(0.002,tick)&&tick==0&&
        !clock.PopDue(0.002,tick),"late wrap retains pending tick zero, exactly once");
  clock.Reset(47.0,{0,48});
  check(clock.PopDue(47,tick)&&tick==47&&clock.PopDue(48,tick)&&tick==0,
        "control rendering may commit boundary before host wraps");
  check(clock.Observe(0.002,{0,48},1)&&!clock.PopDue(0.002,tick)&&
        clock.PopDue(1.0,tick)&&tick==1,"wrap preserves already committed boundary");
  check(clock.Observe(1.0,{},0)&&!clock.PopDue(1.0,tick)&&
        clock.PopDue(2.0,tick)&&tick==2,"disable cycle without duplicate current event");
  check(clock.Observe(2.0,{0,4},0)&&!clock.PopDue(2.0,tick)&&
        clock.PopDue(3.0,tick)&&tick==3,"enable cycle without duplicate current event");
  clock.Reset(10.4,{});
  check(!clock.PopDue(10.99,tick)&&clock.PopDue(11.0,tick)&&tick==11,
        "fractional seek admits only future events");
  clock.Reset(0.0,{},1);
  check(!clock.PopDue(0.5,tick)&&clock.PopDue(1.0,tick)&&tick==1,
        "already consumed free-running admission tick is not replayed");
  clock.Reset(1.0e10,{});
  check(clock.PopDue(1.0e10,tick)&&clock.Observe(1.0e10,{1.0e10,1.0e10+48},0)
        &&!clock.PopDue(1.0e10,tick),"watermark remains strict at large positions");
  check(!clock.PopDue(std::numeric_limits<double>::quiet_NaN(),tick),
        "invalid native time cannot drain event cursor");
  std::printf("HOST_CLOCK_ORACLE: %s (%d failures, %llu committed events)\n",
      failures?"FAIL":"PASS",failures,(unsigned long long)total_events);
  return failures?1:0;
}
