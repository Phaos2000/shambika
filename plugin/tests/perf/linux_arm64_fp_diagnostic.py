#!/usr/bin/env python3
"""Generate a diagnostic from exact frozen/shared SMR4 function bodies.
No production flags, sources, or build products are modified."""
import pathlib, subprocess, sys
def file_at(ref):
    return subprocess.check_output(["git","show",ref+":plugin/engine/ambika_filters.h"],text=True)
ref=file_at("ef9f6a074fba51aff074c41d670cf6af96b2eab5")
opt=file_at("be6c5eda29db0efd9c1bca847dfd117fc873973d")
def body(text,signature):
    start=text.index(signature)
    i=text.index("{",start)
    depth=1
    j=i+1
    while depth:
        depth += (text[j]=="{")-(text[j]=="}")
        j+=1
    return text[start:j]
common=[body(ref,"inline float FastTanh("),body(ref,"inline float HardClip(")]
scalar=[body(ref,"static void DerivativeSmr4("),body(ref,"float ProcessSmr4(")]
neon=[body(opt,"static SmrStages SmrStageTanh("),body(opt,"static SmrStages DerivativeSmr4Neon("),body(opt,"float ProcessSmr4Neon(")]
prefix=r'''#include <arm_neon.h>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
const float kThermal2=0.052f;
'''
fixture=r'''
struct Fixture {
 using SmrStages=float32x4_t;
 float v_[4]{};
 float step_=1.f/313600.f,w_=12000.f,k_=3.f;
 int substeps_=1;
 bool two_pole_=false;
'''
test=r'''
};
__attribute__((noinline)) void scalar_tanh(const float* x,float* y) {
 for(int i=0;i<4;++i)y[i]=FastTanh(x[i]);
}
__attribute__((noinline)) void vector_tanh(const float* x,float* y) {
 vst1q_f32(y,Fixture::SmrStageTanh(vld1q_f32(x)));
}
__attribute__((noinline)) void scalar_derivative(const float* v,float in,float ff,float w,float k,float* d) {
 Fixture::DerivativeSmr4(v,in,ff,w,k,d);
}
__attribute__((noinline)) void vector_derivative(const float* v,float in,float ff,float w,float k,float* d) {
 vst1q_f32(d,Fixture::DerivativeSmr4Neon(vld1q_f32(v),in,ff,w,k));
}
__attribute__((noinline)) void scalar_step(Fixture& f,float in,float ff){f.ProcessSmr4(in,ff);}
__attribute__((noinline)) void vector_step(Fixture& f,float in,float ff){f.ProcessSmr4Neon(in,ff);}
uint32_t rng=0x6f632a13u;
float random(float limit) {
 rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
 return static_cast<float>(int32_t(rng))* (1.f/2147483648.f)*limit;
}
struct Result{
 const char* name; uint64_t count=0,bad=0,a=14695981039346656037ull,b=14695981039346656037ull;
 double max_abs=0;
 void compare(float x,float y,int trial,int lane){
  auto u=std::bit_cast<uint32_t>(x),v=std::bit_cast<uint32_t>(y);
  if(u!=v){if(!bad) std::printf("FIRST %s trial=%d lane=%d scalar=%08x neon=%08x\n",name,trial,lane,u,v);++bad;}
  ++count;a=(a^u)*1099511628211ull;b=(b^v)*1099511628211ull;
  if(!std::isfinite(x)||!std::isfinite(y))std::abort();
  max_abs=std::max(max_abs,std::abs(double(x)-double(y)));
 }
 void report(){std::printf("RESULT %s words=%llu mismatches=%llu scalar=%016llx neon=%016llx max_abs=%.9g\n",name,(unsigned long long)count,(unsigned long long)bad,(unsigned long long)a,(unsigned long long)b,max_abs);}
};
int main(int argc,char**argv){
 if(argc>1)rng=uint32_t(std::strtoul(argv[1],nullptr,0));
 Result t{"tanh"},d{"derivative"},r{"RK4"},c{"continuous"};
 for(int j=0;j<250000;++j){
  float x[4],a[4],b[4];for(float& z:x)z=random(8.f);
  if(j==0){x[0]=0.f;x[1]=-0.f;x[2]=4.97f;x[3]=-4.97f;}
  scalar_tanh(x,a);vector_tanh(x,b);
  for(int i=0;i<4;++i)t.compare(a[i],b[i],j,i);
  for(float& z:x)z=random(6.5f);
  float in=random(8.f),ff=random(8.f),w=20000.f+random(19900.f),k=2.5f+random(2.5f);
  scalar_derivative(x,in,ff,w,k,a);vector_derivative(x,in,ff,w,k,b);
  for(int i=0;i<4;++i)d.compare(a[i],b[i],j,i);
  if(j<50000){
   Fixture ref,opt;for(int i=0;i<4;++i)ref.v_[i]=opt.v_[i]=x[i];
   ref.w_=opt.w_=w;ref.k_=opt.k_=k;ref.substeps_=opt.substeps_=1+j%4;
   ref.step_=opt.step_=1.f/(313600.f*ref.substeps_);
   scalar_step(ref,in,ff);vector_step(opt,in,ff);
   for(int i=0;i<4;++i)r.compare(ref.v_[i],opt.v_[i],j,i);
  }
 }
 for(int scenario=0;scenario<4;++scenario){
  Fixture ref,opt;
  for(int j=0;j<20000;++j){
   ref.k_=opt.k_=scenario==0?0.f:3.f+float(j%1024)*.001f;
   ref.w_=opt.w_=10000.f+float(j%2048)*8.f;
   float in=scenario==3&&j>8?0.f:random(scenario==2?8.f:2.f);
   scalar_step(ref,in,in);vector_step(opt,in,in);
   for(int i=0;i<4;++i)c.compare(ref.v_[i],opt.v_[i],scenario*20000+j,i);
  }
 }
 t.report();d.report();r.report();c.report();
}
'''
pathlib.Path(sys.argv[1]).write_text(prefix+"\n".join(common)+fixture+"\n".join(scalar+neon)+test)
