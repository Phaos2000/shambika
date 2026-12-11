// Modified 2026 by Phaos: new file, part of Shambika.
// Renders the full engine (main mix, mono) with all six voice cards on one
// filter card, for comparing builds and core rates (CORE_RATE, study builds
// built with -DAMBIKA_CORE_RATE_STUDY). Used by docs/filters/tools/core_rate_sweep.py.
//
//   core_rate_render <out.f32> card twopole mode os seconds cutoff resonance env voices rate [sweep]
#include "engine.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>
#include <array>
#include <pmmintrin.h>
using ambika::plugin::Engine;
int main(int argc,char**argv){
  if(argc<12) return 2;
  int card=atoi(argv[2]),tp=atoi(argv[3]),mode=atoi(argv[4]),os=atoi(argv[5]);
  double sec=atof(argv[6]); int cut=atoi(argv[7]),res=atoi(argv[8]),env=atoi(argv[9]),voices=atoi(argv[10]),rate=atoi(argv[11]);
  int sweep = argc>12 ? atoi(argv[12]) : 0;
  _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON); _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
  auto e=std::make_unique<Engine>(); e->Init(rate); e->SetOversampling(os);
  for(int i=0;i<6;++i) e->SetVoiceCard(i,card,tp);
  auto&p=e->part(0);
  p.SetPatchValue(ambika::PRM_PATCH_FILTER1_MODE,mode);
  p.SetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF,cut);
  p.SetPatchValue(ambika::PRM_PATCH_FILTER1_RESONANCE,res);
  p.SetPatchValue(ambika::PRM_PATCH_FILTER1_ENV,env);
  const int notes[6]={36,43,48,52,55,60};
  for(int i=0;i<voices;++i) e->NoteOn(0,notes[i],100);
  const int block=128; long total=(long)(sec*rate); std::vector<float> out; out.reserve(total*2);
  std::array<float,block> l,r;
  for(long n=0,b=0;n<total;n+=block,++b){
    if(sweep && b%8==0) p.SetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF,(int)(127.0*n/total));
    e->Render(l.data(),r.data(),block,nullptr);
    for(int i=0;i<block;++i){out.push_back(l[i]);}
  }
  FILE*f=fopen(argv[1],"wb"); fwrite(out.data(),4,out.size(),f); fclose(f); return 0;
}
