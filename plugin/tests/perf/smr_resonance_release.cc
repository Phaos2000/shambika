// Whole-engine bit comparison using captured float PCM for all six direct buses and main.
#include "engine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

#if defined(_M_X64) || defined(__SSE2__)
#include <pmmintrin.h>
#endif

namespace {
using namespace ambika;
using namespace ambika::plugin;
constexpr int kFrames = 64;
constexpr std::array<int, 6> notes{48, 52, 55, 60, 64, 67};
using Audio = std::array<std::array<float, kFrames>, 14>;

struct Layout { const char* name; int card; int mode; bool twoPole; };
constexpr Layout layouts[] = {
  {"SMR4-LP2", 2, 0, true}, {"SMR4-LP4", 2, 0, false}
};

class Reference {
 public:
  Reference(const char* path, bool capture) : capture_(capture) {
    file_ = std::fopen(path, capture ? "wb" : "rb");
    if (!file_) throw std::runtime_error("cannot open reference");
  }
  ~Reference() { if (file_) std::fclose(file_); }
  void compare(const void* bytes, std::size_t size, const std::string& label) {
    if (capture_) {
      if (std::fwrite(bytes, 1, size, file_) != size) throw std::runtime_error("write failed");
    } else {
      if (std::fread(buffer_.data(), 1, size, file_) != size) throw std::runtime_error("short reference");
      if (std::memcmp(buffer_.data(), bytes, size) != 0) {
        const auto* actual = static_cast<const unsigned char*>(bytes);
        auto it = std::mismatch(buffer_.begin(), buffer_.begin()+size, actual);
        const auto word = (it.first-buffer_.begin())/4;
        throw std::runtime_error(label+" differs at word "+std::to_string(word));
      }
    }
  }
  void finish() {
    if (!capture_ && (std::fgetc(file_) != EOF || std::ferror(file_)))
      throw std::runtime_error("trailing reference bytes or read error");
    int result = std::fclose(file_);
    file_ = nullptr;
    if (result != 0) throw std::runtime_error("file close failed");
  }
 private:
  FILE* file_;
  bool capture_;
  std::array<unsigned char, sizeof(Audio)> buffer_{};
};

void switchFactor(Engine& engine, double rate, int factor) {
  auto token = Engine::PrepareOversampling(factor, rate);
  if (!engine.InstallPreparedOversampling(factor, token) || engine.oversampling() != factor)
    throw std::runtime_error("failed live factor transition");
}

struct Stage {
  const char* name;
  int ms, os, osc, balance, resonance;
  bool moving;
  bool release=false;
};
// Six keys stay held through a rising and falling sweep and both live factor changes.
// Removing oscillator excitation with open VCAs isolates the whistle and its decay.
constexpr Stage stages[] = {
  {"weak-drive", 90, 2, WAVEFORM_SQUARE, 58, 34, false},
  {"strong-drive", 90, 2, WAVEFORM_SQUARE, 0, 34, false},
  {"driven-sweep", 170, 4, WAVEFORM_SQUARE, 0, 35, true},
  {"zero-drive-above", 380, 4, WAVEFORM_NONE, 0, 63, false},
  {"zero-drive-below", 380, 4, WAVEFORM_NONE, 0, 32, false},
  {"revive", 90, 2, WAVEFORM_SAW, 6, 48, false},
  {"release-driven", 350, 2, WAVEFORM_SAW, 6, 48, false, true},
  {"excite-2x", 120, 2, WAVEFORM_SQUARE, 0, 63, false},
  {"unexcited-whistle-2x", 380, 2, WAVEFORM_NONE, 0, 63, false},
  {"release-whistle-2x", 350, 2, WAVEFORM_NONE, 0, 63, false, true},
  {"excite-4x", 120, 4, WAVEFORM_SQUARE, 0, 63, false},
  {"unexcited-whistle-4x", 380, 4, WAVEFORM_NONE, 0, 63, false},
  {"release-whistle-4x", 350, 4, WAVEFORM_NONE, 0, 63, false, true},
  {"post-release-retrigger", 120, 4, WAVEFORM_SAW, 0, 48, false}
};

void run(Engine& engine, Reference& ref, int rate, int layoutIndex) {
  const auto& layout = layouts[layoutIndex];
  avrlib::Random::Seed(0x21);
  engine.Init(rate);
  engine.SetOversampling(2);
  engine.SetDirectOutputs(0x3f);
  for (int v = 0; v < 6; ++v)
    engine.SetVoiceCard(v, layout.card < 0 ? v%3 : layout.card,
                       layout.card < 0 ? v == 5 : layout.twoPole);

  auto& part = engine.part(0);
  auto patch = part.patch();
  patch.osc[1].shape = WAVEFORM_NONE;
  patch.mix_op = OP_SUM;
  patch.mix_noise = patch.mix_sub_osc = patch.mix_fuzz = patch.mix_crush = 0;
  patch.filter[0].mode = layout.mode;
  patch.filter_lfo = patch.filter_env = 0;
  for (auto& route : patch.modulation) route.amount = 0;
  patch.modulation[0] = {MOD_SRC_ENV_1, MOD_DST_VCA, 63};
  patch.env_lfo[0].attack = patch.env_lfo[0].decay = 0;
  patch.env_lfo[0].sustain = 127;
  patch.env_lfo[0].release = 26;
  part.SetPatch(patch);
  for (int note : notes) engine.NoteOn(0, note, 110);

  Audio audio{};
  std::array<float*,12> buses{};
  for (int bus=0; bus<12; ++bus) buses[bus] = audio[bus+2].data();
  int weakDrive = 0;
  std::array<double,6> aboveEnergy{};
  for (int s=0; s<int(std::size(stages)); ++s) {
    const auto& stage = stages[s];
    if (engine.oversampling()!=stage.os) switchFactor(engine, rate, stage.os);
    part.SetPatchValue(PRM_PATCH_OSC1_SHAPE, stage.osc);
    part.SetPatchValue(PRM_PATCH_MIX_BALANCE, stage.balance);
    part.SetPatchValue(PRM_PATCH_FILTER1_CUTOFF, 91);
    part.SetPatchValue(PRM_PATCH_FILTER1_RESONANCE, stage.resonance);
    if (s>0 && stages[s-1].release) for (int note : notes) engine.NoteOn(0, note, 110);
    if (stage.release) for (int note : notes) engine.NoteOff(0, note);
    const auto blocks=(rate*stage.ms+1000*kFrames-1)/(1000*kFrames);
    const std::string label=std::string(layout.name)+" "+std::to_string(rate)+" "+stage.name;
    const std::array<int,5> header{layoutIndex, rate, s, engine.latency_samples(), blocks};
    ref.compare(header.data(), sizeof(header), label+" metadata");
    std::array<double,6> energy{}, firstPeak{}, endPeak{};
    int largestInputSpan=0, minRes=255, maxRes=0;
    for (int b=0;b<blocks;++b) {
      if (stage.moving && b%4==0) {
        const int upDown=std::min(b,blocks-1-b);
        part.SetPatchValue(PRM_PATCH_FILTER1_RESONANCE, 35 + 28*2*upDown/blocks);
        part.SetPatchValue(PRM_PATCH_FILTER1_CUTOFF, 65 + (b/4*11)%51);
        part.SetPatchValue(PRM_PATCH_MIX_BALANCE, (b/4*9)%59);
        part.SetPatchValue(PRM_PATCH_MIX_FUZZ, (b/4*7)%64);
      }
      if (!stage.moving && b==0) part.SetPatchValue(PRM_PATCH_MIX_FUZZ, 0);
      for (auto& channel : audio) channel.fill(0);
      engine.Render(audio[0].data(),audio[1].data(),kFrames,buses.data());
      ref.compare(audio.data(),sizeof(audio),label+" block "+std::to_string(b));
      for (auto& channel : audio) for (float x:channel)
        if (!std::isfinite(x)) throw std::runtime_error(label+" nonfinite output");
      for(int v=0;v<6;++v) {
        const auto& vc=engine.voice(v);
        if (b>2 && !stage.release && (!vc.gate() || !engine.voice_level(v)))
          throw std::runtime_error(label+" voice stopped");
        minRes=std::min(minRes,int(vc.resonance())); maxRes=std::max(maxRes,int(vc.resonance()));
        if (stage.release) for (float sample: audio[2+2*v]) {
          const double level=std::abs(double(sample));
          if (b<blocks/4) firstPeak[v]=std::max(firstPeak[v],level);
          if (b>=3*blocks/4) endPeak[v]=std::max(endPeak[v],level);
        }
        if (b<blocks/2) continue;
        const auto* in=vc.output();
        auto mm=std::minmax_element(in,in+kAudioBlockSize);
        largestInputSpan=std::max(largestInputSpan,*mm.second-*mm.first);
        for(float sample: audio[2+2*v]) energy[v]+=double(sample)*sample;
      }
    }
    if (s==0) weakDrive=largestInputSpan;
    if (s==1 && !(weakDrive>0 && largestInputSpan>3*weakDrive))
      throw std::runtime_error(label+" expected a stronger measured DAC drive");
    if (stage.moving && (minRes>161 || maxRes<218))
      throw std::runtime_error(label+" did not cross resonance CV range");
    if (stage.osc==WAVEFORM_NONE && largestInputSpan!=0)
      throw std::runtime_error(label+" oscillator input is not constant");
    if (s==3) aboveEnergy=energy;
    if (s==4) for(int v=0;v<6;++v)
      if (!(aboveEnergy[v]>4*energy[v] && aboveEnergy[v]>1e-8))
        throw std::runtime_error(label+" missing cessation, voice "+std::to_string(v));
    if (stage.release) for (int v=0;v<6;++v)
      if (engine.voice(v).gate() || engine.voice_level(v) || firstPeak[v]<=1e-4 || endPeak[v]>=1e-10)
        throw std::runtime_error(label+" release gate/VCA or tail failure, voice "+std::to_string(v));
    if (std::strncmp(stage.name,"unexcited-whistle-",17)==0) for (double x:energy)
      if (!(x>1e-7*(blocks-blocks/2)*kFrames))
        throw std::runtime_error(label+" absent self oscillation");
    if (s>0 && stages[s-1].release) for (double x:energy)
      if (!(x>1e-7*(blocks-blocks/2)*kFrames))
        throw std::runtime_error(label+" silent retrigger");
    double sum=0;
    for (double x:energy) sum+=x;
    std::cout<<layout.name<<','<<rate<<','<<stage.name<<','<<stage.os<<','<<blocks*kFrames
             <<','<<engine.latency_samples()<<','<<largestInputSpan<<','<<minRes<<','<<maxRes
             <<','<<std::sqrt(sum/(6.0*(blocks-blocks/2)*kFrames))<<'\n';
  }
}
}
int main(int argc, char** argv) {
  if (argc!=3 || (std::strcmp(argv[1],"capture") && std::strcmp(argv[1],"verify"))) {
    std::cerr<<"usage: tonal_transition capture|verify REFERENCE.bin\n";
    return 2;
  }
  try {
#if defined(_M_X64) || defined(__SSE2__)
    _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
    _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif
    Reference ref(argv[2],std::strcmp(argv[1],"capture")==0);
    auto engine=std::make_unique<Engine>();
    std::cout<<"card,rate,stage,os,frames,latency,dac_span,res_min,res_max,late_rms\n";
    for (int i=0;i<int(std::size(layouts));++i)
      for (int rate:{44100,96000,48000}) run(*engine,ref,rate,i);
    ref.finish();
  } catch (const std::exception& err) {
    std::cerr<<err.what()<<'\n';
    return 1;
  }
}
