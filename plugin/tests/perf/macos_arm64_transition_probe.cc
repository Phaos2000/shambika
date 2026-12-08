// Same-architecture, byte-exact six-voice engine transition fixture.
// Timings are not measured here: this is a raw PCM and latency gate.
#include "engine.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>

using ambika::plugin::Engine;

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  FILE* raw=std::fopen(argv[1], "wb");
  if (!raw) return 2;
  constexpr int block=64;
  constexpr std::array<int,6> notes={48,52,55,59,62,65};
  std::array<std::array<float,block>,14> output{};
  std::array<float*,12> buses{};
  for (int c=0;c<12;++c) buses[c]=output[c+2].data();
  for (int rate : {48000,96000}) for (int patch : {0,1,2}) {
    // 0 = SMR4 LP4, 1 = SMR4 LP2, 2 = mixed SVF/SMR4/4P.
    avrlib::Random::Seed(0x21);
    auto engine=std::make_unique<Engine>();
    engine->Init(rate);
    engine->SetOversampling(2);
    for (int v=0;v<6;++v)
      engine->SetVoiceCard(v,patch==2 ? v%3 : 2,patch==1 || (patch==2 && v==5));
    engine->SetDirectOutputs(0x15);
    auto& part=engine->part(0);
    part.SetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF,96);
    part.SetPatchValue(ambika::PRM_PATCH_FILTER1_RESONANCE,40);
    part.SetPatchValue(ambika::PRM_PATCH_ENV_ATTACK,0);
    part.SetPatchValue(ambika::PRM_PATCH_ENV_DECAY,32);
    part.SetPatchValue(ambika::PRM_PATCH_ENV_SUSTAIN,127);
    part.SetPatchValue(ambika::PRM_PATCH_ENV_RELEASE,48);
    for (int n:notes) engine->NoteOn(0,n,127);
    // Each stage runs for 0.25 seconds at the same host rate. Save exact
    // interleaved-by-block channel arrays, including released/silent tails.
    constexpr int stages=8;
    const int blocks=(rate/4+block-1)/block;
    for (int stage=0;stage<stages;++stage) {
      if (stage==1) engine->SetOversampling(4);
      if (stage==2) {
        engine->SetDirectOutputs(0x3f);
        part.SetPatchValue(ambika::PRM_PATCH_FILTER1_RESONANCE,127);
        part.SetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF,120);
      }
      if (stage==3) {
        for (int n:notes) engine->NoteOff(0,n);
      }
      if (stage==4) {
        engine->SetOversampling(2);
        engine->SetDirectOutputs(0x15);
      }
      if (stage==5) {
        for (int n:notes) engine->NoteOn(0,n,100);
        part.SetPatchValue(ambika::PRM_PATCH_FILTER1_RESONANCE,80);
      }
      if (stage==6) {
        engine->SetOversampling(4);
        for (int v=0;v<6;++v)
          if (patch!=2 || v%3==2) engine->SetVoiceCard(v,2,patch!=1);
      }
      if (stage==7) {
        engine->SetDirectOutputs(0);
        for (int n:notes) engine->NoteOff(0,n);
      }
      if (engine->latency_samples()<0) {std::fclose(raw);return 3;}
      std::printf("rate=%d patch=%d stage=%d os=%d latency=%d blocks=%d\n",
                  rate,patch,stage,engine->oversampling(),engine->latency_samples(),blocks);
      double energy=0;
      for (int b=0;b<blocks;++b) {
        if (stage==1 || stage==5) {
          if (b%8==0) {
            part.SetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF,32+(b/8*13)%96);
            part.SetPatchValue(ambika::PRM_PATCH_FILTER1_RESONANCE,24+(b/8*7)%104);
          }
        }
        for(auto& c:output) c.fill(0.f);
        engine->Render(output[0].data(),output[1].data(),block,buses.data());
        for (const auto& c:output) {
          for(float x:c) {
            if(!std::isfinite(x)){std::fclose(raw);return 3;}
            energy+=double(x)*x;
          }
          if(std::fwrite(c.data(),sizeof(float),c.size(),raw)!=c.size()){
            std::fclose(raw);return 4;
          }
        }
      }
      if ((stage<=2 || stage==5 || stage==6) && !(energy>0.0)) {
        std::fclose(raw);return 3;
      }
    }
  }
  return std::fclose(raw)!=0;
}
