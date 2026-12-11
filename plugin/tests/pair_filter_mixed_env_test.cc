#include "ambika_filters.h"
#include "dsp_cpu.h"
#include <array>
#include <bit>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <initializer_list>

namespace af=ambika_filters;
constexpr double rate=20000000.0/510.0*2;
static bool same(float a,float b){return std::bit_cast<uint32_t>(a)==std::bit_cast<uint32_t>(b);}
static bool init(af::VoiceFilter& f,af::Card card,int mode){
  if(std::fesetround(mode)!=0)return false;
  f.Init(rate,rate/2,2);
  f.SetCard(card);
  f.SetControls(240,248,1,1.f);
  return true;
}
int main(){
  // Exact scalar parity: use the unfused AVX2 kernels (see SetFusedKernels).
  ambika_filters::SetFusedKernels(false);
  const bool avxAvailable=ambika::plugin::DspAvx2Enabled();
  const int saved=std::fegetround();
  if(saved<0 || std::fesetround(FE_UPWARD)!=0){
    std::puts("Mixed rounding regression skipped: environment unsupported");return 0;
  }
  std::fesetround(saved);
  unsigned mismatches=0, acceptedMixed=0, compared=0;
  for(auto card:{af::CARD_SVF,af::CARD_4P,af::CARD_SMR4}){
    for(bool mixed:{false,true}){
      std::array<af::VoiceFilter,2> ref, sse, avx;
      for(int v=0;v<2;++v){
        if(!init(ref[v],card,mixed&&v?FE_UPWARD:FE_TONEAREST)){
          std::fesetround(saved);return 2;
        }
        sse[v]=ref[v];avx[v]=ref[v];
      }
      std::fesetround(FE_TONEAREST);
      af::VoiceFilter* a[6]={&avx[0],&avx[1],&avx[0],&avx[0],&avx[0],&avx[0]};
      af::VoiceFilter* b[2]={&sse[0],&sse[1]};
      unsigned bad=0, accepted=0;
      uint32_t rng=1234567;
      for(int n=0;n<8192;++n){
        float input[6]={}, expected[2], portable[2], vector[6]={};
        for(int v=0;v<2;++v){
          ref[v].Tick();sse[v].Tick();avx[v].Tick();
          rng=rng*1664525u+1013904223u;
          input[v]=float(std::bit_cast<int32_t>(rng))*(2.04f/2147483648.f);
          expected[v]=ref[v].Process(input[v]);
        }
        if(card==af::CARD_SVF)af::VoiceFilter::ProcessSvfBatch<2>(b,input,portable);
        else if(card==af::CARD_SMR4)af::VoiceFilter::ProcessFour<2>(b,input,portable);
        else for(int v=0;v<2;++v)portable[v]=sse[v].Process(input[v]);
        const bool ran=avxAvailable && (card==af::CARD_SVF?af::VoiceFilter::ProcessSvfSix<2>(a,input,vector,1,1,af::ZenerClamp):
                       card==af::CARD_4P?af::VoiceFilter::Process4PSix<2>(a,input,vector,1,1):
                                         af::VoiceFilter::ProcessSix<2>(a,input,vector,1,1));
        accepted+=ran;
        if(!ran)for(int v=0;v<2;++v)vector[v]=avx[v].Process(input[v]);
        for(int v=0;v<2;++v){
          bad+=!same(expected[v],portable[v])||!same(expected[v],vector[v])||!std::isfinite(expected[v]);
          ++compared;
        }
      }
      std::printf("card=%d mixed=%d AVX2 accepted %u/8192, mismatched lane samples=%u\n",int(card),int(mixed),accepted,bad);
      mismatches+=bad;
      if(mixed)acceptedMixed+=accepted;
      else if(avxAvailable && accepted!=8192){std::fesetround(saved);return 3;}
    }
  }
  std::fesetround(saved);
  std::printf("Compared %u lane samples, mismatches %u, mixed accepted %u\n",compared,mismatches,acceptedMixed);
  return mismatches||acceptedMixed?1:0;
}
