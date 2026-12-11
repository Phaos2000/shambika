// Direct state continuity across changing AVX2 group membership and size.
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
bool batch(af::Card card,af::VoiceFilter* const* p,const float* in,float* out,int n,int os){
  if(card==af::CARD_SVF) return af::VoiceFilter::ProcessSvfSix<Count>(p,in,out,n,os,af::ZenerClamp);
  if(card==af::CARD_4P) return af::VoiceFilter::Process4PSix<Count>(p,in,out,n,os);
  return af::VoiceFilter::ProcessSix<Count>(p,in,out,n,os);
}
struct Counts { uint64_t compared=0,accepted=0,rejected=0,scalar=0,hash=14695981039346656037ull; };
bool check(af::Card card,int os,bool mixed,Counts& c){
  std::array<af::VoiceFilter,6> ref, actual;
  for(int j=0;j<6;++j){
    if(std::fesetround(mixed && j%2 ? FE_UPWARD:FE_TONEAREST)) return false;
    ref[j].Init(native*os,native,2);
    ref[j].SetCard(card);
    ref[j].SetTwoPole(j%2!=0);
    ref[j].SetControls(uint8_t(96+j*21),uint8_t(144+j*15),j%3,.8f);
    for(int i=0;i<4096;++i) ref[j].Tick();
    actual[j]=ref[j];
  }
  if(std::fesetround(FE_TONEAREST)) return false;
  uint32_t rng=0x513a7b49u;
  const int sizes[]={2,6,3,5,1,4,2,4,6,1,3,5};
  const int spans[]={1,15,16,7,2};
  constexpr float sentinel=12345.f;
  for(int b=0;b<360;++b){
    const int count=sizes[b%12],span=spans[b%5];
    const int offset=(b/2+b/12)%6;
    af::VoiceFilter* p[6];
    int index[6]={};
    bool incompatible=false;
    for(int j=0;j<count;++j){
      index[j]=(offset+j)%6;
      incompatible|=mixed && (index[j]%2 != index[0]%2);
      p[j]=&actual[index[j]];
    }
    for(int j=count;j<6;++j)p[j]=p[0];
    if(b%13==0) for(int j=0;j<6;++j){
      const uint8_t cv=uint8_t(48+(b*3+j*19)%200),res=uint8_t(80+(b*5+j*17)%176);
      const float vca=float(32+(b+j*43)%224)/255.f;
      ref[j].SetControls(cv,res,(b+j)%3,vca);
      actual[j].SetControls(cv,res,(b+j)%3,vca);
    }
    for(int j=0;j<6;++j){ref[j].Tick();actual[j].Tick();}
    float in[16*6]={};
    std::array<float,16*4*6> out;
    out.fill(sentinel);
    for(int i=0;i<span;++i)for(int j=0;j<count;++j){
      rng=rng*1664525u+1013904223u;
      in[i*6+j]=float(std::bit_cast<int32_t>(rng))*(2.04f/2147483648.f);
    }
    bool ran=false;
    switch(count){
      case 1: ++c.scalar;break;
      case 2: ran=batch<2>(card,p,in,out.data(),span*os,os);break;
      case 3: ran=batch<3>(card,p,in,out.data(),span*os,os);break;
      case 4: ran=batch<4>(card,p,in,out.data(),span*os,os);break;
      case 5: ran=batch<5>(card,p,in,out.data(),span*os,os);break;
      case 6: ran=batch<6>(card,p,in,out.data(),span*os,os);break;
    }
    if(count>1){
      if(ran==incompatible){
        std::printf("FAIL dispatch card=%d os=%d mixed=%d count=%d b=%d\n",int(card),os,int(mixed),count,b);
        return false;
      }
      ran?++c.accepted:++c.rejected;
    }
    for(int i=0;i<span*os;++i)for(int j=0;j<6;++j){
      if((!ran||j>=count)&&out[i*6+j]!=sentinel){
        std::printf("FAIL inactive output write card=%d count=%d lane=%d\n",int(card),count,j);return false;
      }
      if(j>=count) continue;
      const float x=ref[index[j]].Process(in[(i/os)*6+j]);
      const float y=ran?out[i*6+j]:actual[index[j]].Process(in[(i/os)*6+j]);
      if(!std::isfinite(x)||!std::isfinite(y)||std::bit_cast<uint32_t>(x)!=std::bit_cast<uint32_t>(y)){
        std::printf("FAIL output card=%d os=%d mixed=%d count=%d block=%d sample=%d lane=%d x=%.9g y=%.9g\n",int(card),os,int(mixed),count,b,i,j,x,y);
        return false;
      }
      ++c.compared;
      c.hash=(c.hash^std::bit_cast<uint32_t>(y))*1099511628211ull;
    }
    for(size_t i=size_t(span*os*6);i<out.size();++i) if(out[i]!=sentinel) return false;
  }
  // Continue all voices in scalar mode: state errors in former unused
  // lanes cannot be hidden by a later reset or by changing group membership.
  for(int i=0;i<128;++i)for(int j=0;j<6;++j){
    const float x=ref[j].Process(.0125f),y=actual[j].Process(.0125f);
    if(!std::isfinite(x)||std::bit_cast<uint32_t>(x)!=std::bit_cast<uint32_t>(y))return false;
    ++c.compared;
    c.hash=(c.hash^std::bit_cast<uint32_t>(y))*1099511628211ull;
  }
  return true;
}
int main(){
  // Exact scalar parity: use the unfused AVX2 kernels (see SetFusedKernels).
  ambika_filters::SetFusedKernels(false);
  if(!ambika::plugin::DspAvx2Enabled()) { std::puts("SKIP AVX2 unavailable"); return 77; }
  int original=std::fegetround();
  Counts c;
  bool ok=true;
  for(auto card:{af::CARD_SVF,af::CARD_4P,af::CARD_SMR4})
    for(int os:{1,2,4})for(bool mixed:{false,true})
      if(ok)ok=check(card,os,mixed,c);
  if(std::fesetround(original))ok=false;
  std::printf("%s %llu exact finite comparisons; %llu AVX2 batches, %llu incompatible rejections, %llu scalar spans; hash %016llx\n",
       ok?"PASS":"FAIL",(unsigned long long)c.compared,(unsigned long long)c.accepted,
       (unsigned long long)c.rejected,(unsigned long long)c.scalar,(unsigned long long)c.hash);
  return ok?0:1;
}
