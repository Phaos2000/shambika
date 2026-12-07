#include "analog.h"
#include "engine.h"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
#if defined(__SSE2__) || defined(_M_X64)
#include <pmmintrin.h>
#endif
using ambika::plugin::Engine;
using Clock = std::chrono::steady_clock;
int main(int argc, char** argv) {
  if (argc != 9) return 2;
  const int path = std::atoi(argv[1]), os = std::atoi(argv[2]), voices = std::atoi(argv[3]);
  const int rate = std::atoi(argv[4]), block = std::atoi(argv[5]), stress = std::atoi(argv[6]);
  const int direct = std::atoi(argv[7]), ms = std::atoi(argv[8]);
  if (path<0 || path>5 || (os!=2 && os!=4) || (voices!=1 && voices!=6)
      || (rate!=44100 && rate!=48000 && rate!=96000) || (block!=64 && block!=256)
      || (stress!=0 && stress!=1) || (direct!=0 && direct!=1) || ms<10 || ms>120000) return 2;
#if defined(__SSE2__) || defined(_M_X64)
  _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
  _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif
  auto engine = std::make_unique<Engine>();
  engine->Init(rate);
  engine->SetOversampling(os);
  int card = path <= 2 ? 0 : path == 5 ? 1 : 2;
  for (int i=0;i<6;++i) engine->SetVoiceCard(i,card,path==3);
  engine->SetDirectOutputs(direct ? 0x3f : 0);
  auto& part = engine->part(0);
  if (!card) part.SetPatchValue(ambika::PRM_PATCH_FILTER1_MODE,path);
  if (stress) {
    part.SetPatchValue(ambika::PRM_PATCH_FILTER1_RESONANCE,60);
    part.SetPatchValue(ambika::PRM_PATCH_FILTER1_ENV,48);
  }
  constexpr std::array<int,6> notes={48,52,55,60,64,67};
  for(int i=0;i<voices;++i) engine->NoteOn(0,notes[i],100);
  std::array<std::array<float,256>,14> output{};
  std::array<float*,12> buses{};
  for(int i=0;i<12;++i) buses[i]=output[i+2].data();
  auto render=[&](){engine->Render(output[0].data(),output[1].data(),block,direct?buses.data():nullptr);};
  const int warm=(rate/4+block-1)/block;
  for(int b=0;b<warm;++b) render();
  auto active=[&](){int n=0;for(int i=0;i<6;++i)n+=engine->voice(i).gate() && engine->voice_level(i)!=0;return n;};
  if(active()!=voices) {std::fprintf(stderr,"active voices after warmup %d, expected %d\n",active(),voices);return 3;}
  const int count=static_cast<int>(std::ceil(rate*(0.001*ms)/block));
  const double deadline=static_cast<double>(block)/rate;
  std::vector<double> samples; samples.reserve(count);
  uint64_t hash=14695981039346656037ULL;
  double energy=0;
  int misses=0;
  for(int b=0;b<count;++b) {
    if(stress && b%8==0) part.SetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF,60+((b/8)*13)%60);
    const auto start=Clock::now();
    render();
    const double elapsed=std::chrono::duration<double>(Clock::now()-start).count();
    samples.push_back(100.0*elapsed/deadline);
    misses+=elapsed>deadline;
    for(int c=0;c<(direct?14:2);++c) for(int n=0;n<block;++n) {
      const float x=output[c][n];
      hash=(hash^std::bit_cast<uint32_t>(x))*1099511628211ULL;
      energy+=static_cast<double>(x)*x;
    }
  }
  if(active()!=voices || !(energy>0) || !std::isfinite(energy)) return 3;
  std::sort(samples.begin(),samples.end());
  auto q=[&](double p){return samples[static_cast<size_t>(std::ceil(p*count))-1];};
  std::printf("%d,%d,%d,%d,%d,%d,%d,%d,%d,%.9f,%.9f,%.9f,%.9f,%d,%016llx\n",path,os,voices,rate,block,stress,direct,
      static_cast<int>(ambika::plugin::AnalogVoice::Avx2BatchEnabled()),count,q(.5),q(.95),q(.99),samples.back(),misses,
      static_cast<unsigned long long>(hash));
}
