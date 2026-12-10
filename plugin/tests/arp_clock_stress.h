// Stress the real processor, not a substitute timing engine.
// Independent expected event grid from the published hardware patterns.
// No production instrumentation or user preset data is needed.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>
#include <limits>

namespace arp_stress {
static constexpr int divisions[] = {96,72,64,48,36,32,24,16,12,8,6,4,3,2,1};
static constexpr unsigned masks[] = {
  21845,62965,46517,54741,43861,22869,38293,2313,37449,21065,18761,
  54553,27499,23387,30583,28087,22359,28527,30431,43281,28609,53505
};

struct Case {
  int id=0, rate=48000, os=4, bpm=170, divider=10, mask=0;
  int bars=0, repeats=0, steps=0, seed=1, max_block=256;
  bool varying_tempo=false, varying_blocks=false, monotonic=false, pattern=false;
  bool rebase_samples=false;
};

struct Step {
  double at=0, end=0;
  int local_step=0, expected_index=0;
  bool attack=false;
  unsigned delivered=0, probes=0, wrong_gate=0, wrong_step=0;
  float peak=0;
};

struct Probe {
  int64_t frame=0, host_sample=0;
  double tick=0, end=0, ppq=0, bpm=0;
  int n=0, midi_offset=-1, delta=0, gate=0, step=-1;
  float peak=0;
};

struct Result {
  uint64_t cases=0, failed=0, attacks=0, delivered=0, missing=0, duplicate=0;
  uint64_t off_grid=0, silence=0, wrong_gate=0, wrong_step=0, unprobed=0;
  uint64_t callbacks=0, frames=0, cycles=0, stop_fail=0;
  bool ok() const {
    return failed==0 && missing==0 && duplicate==0 && off_grid==0 &&
           silence==0 && wrong_gate==0 && wrong_step==0 && unprobed==0 &&
           stop_fail==0 && attacks==delivered;
  }
  void add(const Result& r) {
    cases+=r.cases; failed+=r.failed; attacks+=r.attacks; delivered+=r.delivered;
    missing+=r.missing; duplicate+=r.duplicate; off_grid+=r.off_grid;
    silence+=r.silence; wrong_gate+=r.wrong_gate; wrong_step+=r.wrong_step;
    unprobed+=r.unprobed; callbacks+=r.callbacks; frames+=r.frames;
    cycles+=r.cycles; stop_fail+=r.stop_fail;
  }
};

static uint32_t next_random(uint32_t& s) {
  s^=s<<13; s^=s>>17; s^=s<<5; return s;
}

static Result run(const Case& c) {
  Result r; r.cases=1;
  const bool loop=c.bars>0;
  const int div=divisions[c.divider];
  const int loop_ticks=c.bars*24; // bars field denotes quarter-note beats.
  const double duration=loop?double(loop_ticks)*c.repeats:double(div)*c.steps;
  const unsigned mask=masks[c.mask];
  std::vector<Step> steps;
  std::vector<size_t> attacks;
  // The local project grid determines the rhythm even after loop wraps.
  // Generate it in chronological order independently of the engine.
  const int epochs=loop?c.repeats:1;
  for(int epoch=0;epoch<epochs;++epoch) {
    const int count=loop?(loop_ticks+div-1)/div:c.steps;
    for(int n=0;n<count;++n) {
      const double at=double(epoch)*loop_ticks+double(n)*div;
      const double end=loop?std::min(at+div,double(epoch+1)*loop_ticks):at+div;
      const bool hit=(mask & (1u<<(n%16)))!=0;
      if(hit)attacks.push_back(steps.size());
      steps.push_back({at,end,n,c.pattern?n%16:n%16,hit});
    }
  }
  r.attacks=attacks.size();
  struct Head final : juce::AudioPlayHead {
    double bpm=170, ppq=0, loop_end=8;
    int64_t sample=0;
    bool playing=false, looping=false;
    juce::Optional<PositionInfo> getPosition() const override {
      PositionInfo p;
      p.setBpm(bpm); p.setPpqPosition(ppq); p.setTimeInSamples(sample);
      p.setIsPlaying(playing); p.setIsLooping(looping);
      if(looping)p.setLoopPoints(LoopPoints{0.0,loop_end});
      return p;
    }
  } head;
  AmbikaAudioProcessor p;
  p.setPlayHead(&head);
  p.setAllExtras(false);
  for(int v=0;v<kNumVoices;++v)
    set(p,voicePartId(v),v==0?1.0f:2.0f);
  for(int part=0;part<kNumParts;++part)
    set(p,partChannelId(part),float(part+1));
  set(p,"arp_mode",c.pattern?2.0f:1.0f);
  set(p,"arp_direction",0.0f); set(p,"arp_octave",1.0f);
  set(p,"arp_pattern",float(c.mask)); set(p,"arp_divider",float(c.divider));
  set(p,"part_polyphony",1.0f); set(p,"part_volume",120.0f);
  set(p,"part_legato",0.0f); set(p,"env1_attack",0.0f);
  set(p,"env1_decay",40.0f); set(p,"env1_sustain",100.0f);
  set(p,"env1_release",0.0f);
  if(c.pattern) {
    set(p,"pattern_length",16.0f);
    for(int i=0;i<16;++i) {
      const juce::String suffix(i+1);
      set(p,"pattern_note"+suffix,60.0f);
      set(p,"pattern_velocity"+suffix,100.0f);
      set(p,"pattern_gate"+suffix,(mask&(1u<<i))?1.0f:0.0f);
      set(p,"pattern_legato"+suffix,0.0f);
    }
  }
  p.setOversampling(c.os);
  p.prepareToPlay(c.rate,c.max_block);
  head.bpm=c.bpm;head.looping=loop;head.loop_end=c.bars;
  juce::AudioBuffer<float> audio(2,c.max_block);
  juce::MidiBuffer midi;
  std::array<unsigned,kNumVoices> old{};
  auto render=[&](int n)->unsigned {
    audio.setSize(2,n,false,false,true);audio.clear();
    p.processBlock(audio,midi);midi.clear();
    unsigned delta=0;
    for(int v=0;v<kNumVoices;++v) {
      const unsigned now=p.voiceTriggers(v);
      delta+=(now-old[v])&255u;
      old[v]=now;
    }
    return delta;
  };
  uint32_t rng=uint32_t(c.seed)|1u;
  // Vary native phase BEFORE the first host note; don't change the engine.
  const int idle=1+int(next_random(rng)%31);
  for(int i=0;i<idle;++i) {
    const int n=1+int(next_random(rng)%unsigned(c.max_block));
    r.off_grid+=render(n);
  }
  head.playing=true;
  int64_t frame=0, last_boundary_frame=0;
  double elapsed=0.0;
  int next_retrigger=0;
  std::vector<Probe> trace;
  std::vector<Probe> unexpected;
  size_t step_cursor=0, attack_cursor=0;
  unsigned nonfinite=0;
  // End before admitting a new cycle or the next continuous step.
  // The last eligible gate has a full native control/observation window.
  while(elapsed<duration-1e-7) {
    const double bpm=c.varying_tempo?c.bpm*std::array<double,4>{1.0,.73,1.21,.89}[(r.callbacks/137)%4]:c.bpm;
    const double slope=bpm*24.0/(60.0*c.rate);
    const double guard=2.2e-3*bpm*24.0/60.0;
    // At most one step per callback, including the two native-edge
    // tolerances. Fast 1/96 cases get short callbacks so no count can hide
    // a second missing event. The configured ceiling is still varied.
    const int bound=std::max(1,int(std::floor(div/(8.0*slope))));
    const int max_n=std::min(c.max_block,bound);
    const int chosen=c.varying_blocks?1+int(next_random(rng)%unsigned(max_n)):max_n;
    const int left=std::max(0,int(std::floor((duration-elapsed-1e-7)/slope)));
    const int n=std::min(chosen,left);
    if(n==0)break;
    const double end=elapsed+n*slope;
    const int epoch=loop?int(std::floor((elapsed+1e-9)/loop_ticks)):0;
    const double local=loop?std::max(0.0,elapsed-double(epoch)*loop_ticks):elapsed;
    head.ppq=local/24.0;head.bpm=bpm;
    head.sample=c.monotonic?frame:frame-last_boundary_frame;
    // A host sample-counter rebase with continuous PPQ is not a seek.
    if(c.rebase_samples && !loop && r.callbacks%97==0)head.sample+=9;
    int midi_offset=-1;
    while(next_retrigger==0 || (loop && next_retrigger<c.repeats)) {
      const double at=double(next_retrigger)*loop_ticks;
      const int offset=std::max(0,int(std::ceil((at-elapsed)/slope-1e-8)));
      if(offset>=n)break;
      if(next_retrigger>0)midi.addEvent(juce::MidiMessage::noteOff(1,48),offset);
      midi.addEvent(juce::MidiMessage::noteOn(1,48,(juce::uint8)127),offset);
      last_boundary_frame=frame+offset;
      midi_offset=offset;
      ++next_retrigger;
    }
    // If the host reports a project-relative sample counter at a new
    // callback, it must use the origin of that traversal. The MIDI pair
    // may already have appeared in the preceding callback.
    if(!c.monotonic && loop && last_boundary_frame<=frame)
      head.sample=frame-last_boundary_frame;
    const unsigned delta=render(n);
    const int gates=p.arpGateCountForTimingTest();
    const int step=p.currentStep(0,c.pattern?2:3);
    float peak=0;
    for(int ch=0;ch<2;++ch)
      for(int s=0;s<n;++s) {
        const float x=audio.getSample(ch,s);
        if(!std::isfinite(x))++nonfinite;
        else peak=std::max(peak,std::abs(x));
      }
    Probe probe{frame,head.sample,elapsed,end,head.ppq,bpm,n,midi_offset,int(delta),gates,step,peak};
    trace.push_back(probe);
    r.delivered+=delta;r.callbacks++;r.frames+=n;
    if(delta) {
      while(attack_cursor<attacks.size() && steps[attacks[attack_cursor]].at<elapsed-guard)
        ++attack_cursor;
      size_t first=attack_cursor;
      size_t last=first;
      while(last<attacks.size()&&steps[attacks[last]].at<=end+guard)++last;
      if(last!=first+1) {r.off_grid+=delta;unexpected.push_back(probe);}
      else steps[attacks[first]].delivered+=delta;
    }
    while(step_cursor+1<steps.size() && steps[step_cursor].end<=elapsed+1e-9)
      ++step_cursor;
    auto& s=steps[step_cursor];
    if(elapsed>=s.at+guard && end<=s.end-guard) {
      ++s.probes;
      if((gates!=0)!=s.attack)++s.wrong_gate;
      if(step!=s.expected_index)++s.wrong_step;
      s.peak=std::max(s.peak,peak);
    }
    elapsed=end;frame+=n;
  }
  r.cycles=loop?next_retrigger:0;
  auto printProbe=[&](const Probe& a,int64_t slot) {
    std::printf("ARP_STRESS_CALLBACK case=%d slot=%lld frame=%lld host_sample=%lld ppq=%.12f bpm=%.9f n=%d midi_offset=%d delta=%d gate=%d step=%d peak=%.9g\n",
      c.id,(long long)slot,(long long)a.frame,(long long)a.host_sample,a.ppq,
      a.bpm,a.n,a.midi_offset,a.delta,a.gate,a.step,a.peak);
  };
  for(const auto& u:unexpected)printProbe(u,-1);
  for(size_t i=0;i<steps.size();++i) {
    const auto& s=steps[i];
    const bool miss=s.attack&&s.delivered==0;
    const unsigned dup=s.delivered>(s.attack?1u:0u)?s.delivered-(s.attack?1u:0u):0u;
    const bool silent=s.attack&&s.peak<=1e-6f;
    r.missing+=miss;r.duplicate+=dup;r.silence+=silent;
    r.wrong_gate+=s.wrong_gate;r.wrong_step+=s.wrong_step;
    // For the tested aligned cycles every step is long enough to observe.
    const bool no_probe=s.probes==0;
    r.unprobed+=no_probe;
    if(miss||dup||silent||s.wrong_gate||s.wrong_step||no_probe) {
      std::printf("ARP_STRESS_FAILURE case=%d slot=%zu tick=%.12f expected=%d observed=%u probes=%u wrong_gate=%u wrong_step=%u peak=%.9g\n",
        c.id,i,s.at,int(s.attack),s.delivered,s.probes,s.wrong_gate,s.wrong_step,s.peak);
      // Preserve the actual callback chain surrounding every bad step.
      const double before=s.at-1.0, after=s.end+1.0;
      auto it=std::lower_bound(trace.begin(),trace.end(),before,
          [](const Probe& a,double t){return a.end<t;});
      for(;it!=trace.end()&&it->tick<=after;++it) {
        // Keep boundary/trigger witnesses plus the first and last stable
        // observations; skip the huge uniform middle of slow divisions.
        if(it->delta||it->midi_offset>=0||it->tick<=s.at+1.0||
           it->end>=s.end-1.0)printProbe(*it,int64_t(i));
      }
    }
  }
  head.playing=false;
  midi.addEvent(juce::MidiMessage::noteOff(1,48),0);
  const unsigned tail=render(c.max_block);
  r.stop_fail=(tail!=0||p.arpGateCountForTimingTest()!=0)?1:0;
  r.off_grid+=nonfinite;
  if(loop&&next_retrigger!=c.repeats)++r.off_grid;
  if(!r.ok())r.failed=1;
  std::printf("ARP_STRESS_CASE id=%d rate=%d os=%d bpm=%d divider=%d pattern=%d mask=%d beats=%d repeats=%d steps=%d seed=%d buffer=%d variable_blocks=%d tempo_changes=%d monotonic=%d rebase=%d expected=%llu delivered=%llu missing=%llu duplicate=%llu off_grid=%llu silent=%llu wrong_gate=%llu wrong_step=%llu unprobed=%llu stop_fail=%llu callbacks=%llu frames=%llu %s\n",
    c.id,c.rate,c.os,c.bpm,c.divider,int(c.pattern),c.mask,c.bars,c.repeats,c.steps,c.seed,c.max_block,
    int(c.varying_blocks),int(c.varying_tempo),int(c.monotonic),int(c.rebase_samples),
    (unsigned long long)r.attacks,(unsigned long long)r.delivered,(unsigned long long)r.missing,
    (unsigned long long)r.duplicate,(unsigned long long)r.off_grid,(unsigned long long)r.silence,
    (unsigned long long)r.wrong_gate,(unsigned long long)r.wrong_step,(unsigned long long)r.unprobed,
    (unsigned long long)r.stop_fail,(unsigned long long)r.callbacks,(unsigned long long)r.frames,r.ok()?"PASS":"FAIL");
  p.setPlayHead(nullptr);p.releaseResources();
  return r;
}

static int Run(const char* mode) {
  const juce::String kind(mode);
  Result sum;
  int id=0;
  auto exercise=[&](Case c){c.id=++id;sum.add(run(c));};
  if(kind=="loops"||kind=="negative") {
    // The observed 170 BPM fault, 1001 independent loop traversals.
    Case c;c.bars=8;c.repeats=kind=="negative"?101:1001;
    c.seed=1254;c.max_block=256;
    exercise(c);
    if(kind=="loops") {
      // Stress phase, sample-rate, native factor, callback size and tempo.
      // Avoid multiplying identical cases just to inflate the count.
      for(int rate:{44100,48000,96000})for(int os:{2,4})
        for(int bpm:{73,125,170,220,333}) {
          Case v;v.rate=rate;v.os=os;v.bpm=bpm;
          v.bars=(id%2)?2:8;v.repeats=101;
          v.seed=31337+id*619;v.max_block=std::array<int,6>{17,64,127,256,512,1024}[id%6];
          v.varying_blocks=(id%3)!=0;v.varying_tempo=(id%4)==0;
          v.monotonic=(id%2)!=0;
          exercise(v);
        }
    }
  } else if(kind=="masks") {
    // Cover every firmware ARP rhythm at every divider, including the
    // fastest 1/96 setting, and two complete 16-step rhythm traversals.
    for(int div=0;div<15;++div)for(int mask=0;mask<22;++mask) {
      Case c;c.divider=div;c.mask=mask;c.steps=32;c.bpm=333;
      c.rate=std::array<int,3>{44100,48000,96000}[id%3];
      c.os=id%2?2:4;c.seed=67891+id*491;c.max_block=512;
      c.varying_blocks=true;c.varying_tempo=(id%5)==0;c.monotonic=true;
      c.rebase_samples=(id%3)==0;
      exercise(c);
    }
  } else if(kind=="patterns") {
    // Independently exercise Pattern mode rather than infer its correctness
    // from the ARP. A gated non-legato step must produce exactly one hit.
    for(int div:{6,8,10,12,14})for(int mask:{0,1,7,13,21}) {
      Case c;c.divider=div;c.mask=mask;c.pattern=true;
      c.bpm=170;c.rate=id%2?44100:48000;c.os=id%3?4:2;
      c.seed=8971+id*313;c.max_block=512;c.varying_blocks=true;
      c.varying_tempo=(id%4)==0;c.monotonic=(id%2)!=0;
      // All selected divisions divide 192 exactly; a complete 8-beat
      // loop never truncates a step, including the fastest setting.
      c.bars=8;c.repeats=21;
      exercise(c);
    }
  } else {
    std::printf("ARP_STRESS unknown mode\n");return 2;
  }
  std::printf("ARP_STRESS_VERDICT mode=%s cases=%llu failed=%llu expected=%llu delivered=%llu missing=%llu duplicate=%llu off_grid=%llu silent=%llu wrong_gate=%llu wrong_step=%llu unprobed=%llu stop_fail=%llu callbacks=%llu frames=%llu cycles=%llu %s\n",
    mode,(unsigned long long)sum.cases,(unsigned long long)sum.failed,
    (unsigned long long)sum.attacks,(unsigned long long)sum.delivered,
    (unsigned long long)sum.missing,(unsigned long long)sum.duplicate,
    (unsigned long long)sum.off_grid,(unsigned long long)sum.silence,
    (unsigned long long)sum.wrong_gate,(unsigned long long)sum.wrong_step,
    (unsigned long long)sum.unprobed,(unsigned long long)sum.stop_fail,
    (unsigned long long)sum.callbacks,(unsigned long long)sum.frames,
    (unsigned long long)sum.cycles,sum.ok()?"PASS":"FAIL");
  return sum.ok()?0:1;
}
} // namespace arp_stress
