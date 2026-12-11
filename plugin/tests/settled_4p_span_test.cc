#include "ambika_filters.h"
#include "dsp_cpu.h"
#include <array>
#include <bit>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
namespace af=ambika_filters;
constexpr double native=20000000.0/510.0;
template<int Count>
bool check(int os,bool mixed,uint64_t& compared,uint64_t& dispatched) {
  std::array<af::VoiceFilter,6> scalar, batch;
  af::VoiceFilter* p[6];
  for(int j=0;j<Count;++j) {
    if(std::fesetround(mixed && j==1?FE_UPWARD:FE_TONEAREST))return false;
    scalar[j].Init(native*os,native,2);
    scalar[j].SetCard(af::CARD_4P);
    scalar[j].SetControls(uint8_t(160+j*12),uint8_t(144+j*11),0,1.f);
    for(int i=0;i<4096;++i)scalar[j].Tick();
    batch[j]=scalar[j];
    p[j]=&batch[j];
  }
  for(int j=Count;j<6;++j)p[j]=p[0];
  if(std::fesetround(FE_TONEAREST))return false;
  uint32_t rng=1234567;
  for(int b=0;b<1024;++b){
    const int span=b%4==0?1:b%4==1?15:b%4==2?16:7;
    float in[16*6]={}, out[16*4*6]={};
    if(b%37==0)for(int j=0;j<Count;++j){
      auto cv=uint8_t(64+(b+j*13)%192);
      auto r=uint8_t(128+(b+j*17)%128);
      scalar[j].SetControls(cv,r,0,1.f);batch[j].SetControls(cv,r,0,1.f);
      for(int i=0;i<4096;++i){scalar[j].Tick();batch[j].Tick();}
    }
    for(int i=0;i<span;++i)for(int j=0;j<Count;++j){
      rng=rng*1664525u+1013904223u;
      in[i*6+j]=float(std::bit_cast<int32_t>(rng))*(2.04f/2147483648.f);
    }
    const bool ran=af::VoiceFilter::Process4PSix<Count>(p,in,out,span*os,os);
    if(ran==mixed)return false;
    if(ran && span==16)++dispatched;
    for(int i=0;i<span*os;++i)for(int j=0;j<Count;++j){
      const float expected=scalar[j].Process(in[(i/os)*6+j]);
      const float actual=ran?out[i*6+j]:batch[j].Process(in[(i/os)*6+j]);
      if(!std::isfinite(expected)||std::bit_cast<uint32_t>(expected)!=std::bit_cast<uint32_t>(actual)){
        std::printf("Mismatch count=%d os=%d mixed=%d block=%d sample=%d lane=%d\n",Count,os,int(mixed),b,i,j);
        return false;
      }
      ++compared;
    }
  }
  return true;
}
int main(){
  // Exact scalar parity: use the unfused AVX2 kernels (see SetFusedKernels).
  ambika_filters::SetFusedKernels(false);
  if(!ambika::plugin::DspAvx2Enabled()) { std::puts("SKIP: AVX2 unavailable"); return 77; }
  const int old=std::fegetround();
  uint64_t compared=0,dispatched=0;
  bool ok=true;
  for(int os:{1,2,4})for(bool mixed:{false,true})
    ok=ok&&check<4>(os,mixed,compared,dispatched)&&check<5>(os,mixed,compared,dispatched)&&check<6>(os,mixed,compared,dispatched);
  std::fesetround(old);
  std::printf("%s %llu exact finite comparisons; %llu homogeneous full-span batches dispatched\n",ok?"PASS":"FAIL",(unsigned long long)compared,(unsigned long long)dispatched);
  return ok?0:1;
}
