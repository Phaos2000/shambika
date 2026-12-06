// Vector Mission decay path (AVX2+FMA). It computes exp(x) for the decay
// coefficients in double precision and rounds to float; lanes whose double
// result lies too close to a float rounding midpoint, all lanes of a group of
// four when any of them is outside [-8, -2^-16], and every lane when MXCSR is
// not round-to-nearest (or step is outside the tested range) go to the
// scalar ambika_exp::DecayExp, so each output equals DecayExp bit for bit.
//
// With AMBIKA_OWN_EXP, DecayExp is ambika_exp::ExpF (ambika_exp.h), a bundled
// operation-for-operation copy of the ucrtbase expf algorithm,
// which is exhaustively proven equal to the ucrtbase.dll expf the canonical
// code called (all 2^32 inputs, FMA3 path on and off, FTZ/DAZ on and off), and
// this file is proven equal to ExpF over every float in [-8, -2^-16] including
// the integrated calculate<1..6> loop (work/cpu-own-exp-20261205/decay-oracle).
// The enable decision is then just "AVX2+FMA present" (dsp_cpu.cc,
// DspPrepareRuntime, run from Engine::Init, never from a static initializer);
// it no longer depends on the exact ucrtbase.dll build the host loaded (ExpF
// only reads its FMA3 on/off setting, in DspPrepareRuntime).
// Without AMBIKA_OWN_EXP the older identity-gated policy in dsp_cpu.cc applies.
#pragma once
#include <immintrin.h>
#include <cmath>
#include <cstdint>
#include <array>
#include <bit>
#include "ambika_exp.h"
namespace mission_decay_pair {
static inline __m256d b(double x){return _mm256_set1_pd(x);}
static inline __m256d add(__m256d x,__m256d y){return _mm256_add_pd(x,y);}
static inline __m256d mul(__m256d x,__m256d y){return _mm256_mul_pd(x,y);}
// x is exactly a binary32 negative argument, magnitude [2^-16,8].


static constexpr double kBase[64]={0x1.0000000000000p+0,0x1.02c9a3e778061p+0,0x1.059b0d3158574p+0,0x1.0874518759bc8p+0,0x1.0b5586cf9890fp+0,0x1.0e3ec32d3d1a2p+0,0x1.11301d0125b51p+0,0x1.1429aaea92de0p+0,0x1.172b83c7d517bp+0,0x1.1a35beb6fcb75p+0,0x1.1d4873168b9aap+0,0x1.2063b88628cd6p+0,0x1.2387a6e756238p+0,0x1.26b4565e27cddp+0,0x1.29e9df51fdee1p+0,0x1.2d285a6e4030bp+0,0x1.306fe0a31b715p+0,0x1.33c08b26416ffp+0,0x1.371a7373aa9cbp+0,0x1.3a7db34e59ff7p+0,0x1.3dea64c123422p+0,0x1.4160a21f72e2ap+0,0x1.44e086061892dp+0,0x1.486a2b5c13cd0p+0,0x1.4bfdad5362a27p+0,0x1.4f9b2769d2ca7p+0,0x1.5342b569d4f82p+0,0x1.56f4736b527dap+0,0x1.5ab07dd485429p+0,0x1.5e76f15ad2148p+0,0x1.6247eb03a5585p+0,0x1.6623882552225p+0,0x1.6a09e667f3bcdp+0,0x1.6dfb23c651a2fp+0,0x1.71f75e8ec5f74p+0,0x1.75feb564267c9p+0,0x1.7a11473eb0187p+0,0x1.7e2f336cf4e62p+0,0x1.82589994cce13p+0,0x1.868d99b4492edp+0,0x1.8ace5422aa0dbp+0,0x1.8f1ae99157736p+0,0x1.93737b0cdc5e5p+0,0x1.97d829fde4e50p+0,0x1.9c49182a3f090p+0,0x1.a0c667b5de565p+0,0x1.a5503b23e255dp+0,0x1.a9e6b5579fdbfp+0,0x1.ae89f995ad3adp+0,0x1.b33a2b84f15fbp+0,0x1.b7f76f2fb5e47p+0,0x1.bcc1e904bc1d2p+0,0x1.c199bdd85529cp+0,0x1.c67f12e57d14bp+0,0x1.cb720dcef9069p+0,0x1.d072d4a07897cp+0,0x1.d5818dcfba487p+0,0x1.da9e603db3285p+0,0x1.dfc97337b9b5fp+0,0x1.e502ee78b3ff6p+0,0x1.ea4afa2a490dap+0,0x1.efa1bee615a27p+0,0x1.f50765b6e4540p+0,0x1.fa7c1819e90d8p+0};
static constexpr auto makeScaleTable(){
 std::array<double,740> table{};
 for(int i=0;i<740;++i){int q=-i/64,idx=-i%64;if(idx<0){idx+=64;--q;}
  table[i]=std::bit_cast<double>(std::bit_cast<uint64_t>(kBase[idx])+(uint64_t(q)<<52));}
 return table;
}
alignas(32) static constexpr auto kExp2=makeScaleTable();static inline __m256d expHalf(__m128 xf){
 const __m128i ni=_mm_cvtps_epi32(_mm_mul_ps(xf,_mm_set1_ps(92.33248261689366f)));
 const __m256d x=_mm256_cvtps_pd(xf);
 const __m256d n=_mm256_cvtepi32_pd(ni);
 const __m256d r=_mm256_fnmadd_pd(n,b(0.010830424696249145),x);
#if defined(AMBIKA_SCALAR_EXPGATHER)
 // Same four table entries as the gather, loaded one by one (identical values).
 const __m128i nn=_mm_sub_epi32(_mm_setzero_si128(),ni);
 const __m256d scale=_mm256_setr_pd(kExp2[_mm_cvtsi128_si32(nn)],kExp2[_mm_extract_epi32(nn,1)],kExp2[_mm_extract_epi32(nn,2)],kExp2[_mm_extract_epi32(nn,3)]);
#else
 const __m256d scale=_mm256_i32gather_pd(kExp2.data(),_mm_sub_epi32(_mm_setzero_si128(),ni),8);
#endif
 const __m256d r2=mul(r,r),p01=add(b(1.),r),p23=_mm256_fmadd_pd(r,b(1./6.),b(.5));
 return mul(_mm256_fmadd_pd(r2,p23,p01),scale);
}
static inline __m256i tieMask(__m256d x) {
  constexpr long long mid=1LL<<28,margin=1LL<<21,mask=(1LL<<29)-(1LL<<22);
  const auto bits=_mm256_castpd_si256(x);
  return _mm256_cmpeq_epi64(_mm256_and_si256(_mm256_add_epi64(bits,_mm256_set1_epi64x(margin)),_mm256_set1_epi64x(mask)),_mm256_set1_epi64x(mid));
}
static inline __m128d expHalf2(__m128 xf) {
 const __m128i ni=_mm_cvtps_epi32(_mm_mul_ps(xf,_mm_set1_ps(92.33248261689366f)));
 const __m128d x=_mm_cvtps_pd(xf);
 const __m128d n=_mm_cvtepi32_pd(ni);
 const __m128d r=_mm_fnmadd_pd(n,_mm_set1_pd(0.010830424696249145),x);
 const __m128d scale=_mm_set_pd(kExp2[-_mm_extract_epi32(ni,1)],kExp2[-_mm_cvtsi128_si32(ni)]);
 const __m128d r2=_mm_mul_pd(r,r),p01=_mm_add_pd(_mm_set1_pd(1.),r),p23=_mm_fmadd_pd(r,_mm_set1_pd(1./6.),_mm_set1_pd(.5));
 return _mm_mul_pd(_mm_fmadd_pd(r2,p23,p01),scale);
}
static inline __m128i tieMask2(__m128d x) {
 constexpr long long mid=1LL<<28,margin=1LL<<21,mask=(1LL<<29)-(1LL<<22);
 return _mm_cmpeq_epi64(_mm_and_si128(_mm_add_epi64(_mm_castpd_si128(x),_mm_set1_epi64x(margin)),_mm_set1_epi64x(mask)),_mm_set1_epi64x(mid));
}
template<int Active>
inline void pair4(__m128 x, __m128 r, float step, __m128& hOut, __m128& fOut, bool nearest) {
  constexpr unsigned active=(1u<<Active)-1u;
  const __m128i lanes=_mm_setr_epi32(Active>=1?-1:0,Active>=2?-1:0,Active>=3?-1:0,Active>=4?-1:0);
  const __m128 mask=_mm_castsi128_ps(lanes);
  const __m128 valid=_mm_castsi128_ps(_mm_cmpgt_epi32(_mm_set1_epi32(int(0x89800001u)),_mm_add_epi32(_mm_castps_si128(x),_mm_set1_epi32(int(0xc8800000u)))));
  unsigned fallback=active;
  if(nearest && (unsigned(_mm_movemask_ps(valid))&active)==active) {
    const __m128 safe=_mm_blendv_ps(_mm_set1_ps(-.25f),x,mask);
    if constexpr(Active<=2) {
      const auto h=expHalf2(safe),f=_mm_mul_pd(h,h);
      hOut=_mm_and_ps(_mm_cvtpd_ps(h),mask);fOut=_mm_and_ps(_mm_cvtpd_ps(f),mask);
      fallback=unsigned(_mm_movemask_pd(_mm_castsi128_pd(_mm_or_si128(tieMask2(h),tieMask2(f)))))&active;
    } else {
      const auto h=expHalf(safe),f=mul(h,h);
      hOut=_mm_and_ps(_mm256_cvtpd_ps(h),mask);fOut=_mm_and_ps(_mm256_cvtpd_ps(f),mask);
      fallback=unsigned(_mm256_movemask_pd(_mm256_castsi256_pd(_mm256_or_si256(tieMask(h),tieMask(f)))))&active;
    }
    if(!fallback)return;
  } else { hOut=_mm_setzero_ps();fOut=_mm_setzero_ps(); }
  alignas(16) float hx[4],fx[4],h[4],f[4];
  _mm_store_ps(hx,x);_mm_store_ps(fx,_mm_mul_ps(r,_mm_set1_ps(step)));_mm_store_ps(h,hOut);_mm_store_ps(f,fOut);
  for(int j=0;j<Active;++j)if(fallback&(1u<<j)){h[j]=ambika_exp::DecayExp(hx[j]);f[j]=ambika_exp::DecayExp(fx[j]);}
  hOut=_mm_load_ps(h);fOut=_mm_load_ps(f);
}
template<int Count>
inline void calculate(__m256 rate,float step,__m256& decayHalf,__m256& decayFull,bool nearest) {
  const __m256 r=_mm256_mul_ps(rate,_mm256_set1_ps(-22.0f));
  const __m256 hArg=_mm256_mul_ps(r,_mm256_set1_ps(0.5f*step));
  nearest=nearest && step>=0x1p-125f && step<=0x1.fffffep127f;
  __m128 h0,f0,h1=_mm_setzero_ps(),f1=_mm_setzero_ps();
  pair4<(Count<4?Count:4)>(_mm256_castps256_ps128(hArg),_mm256_castps256_ps128(r),step,h0,f0,nearest);
  if constexpr(Count>4) pair4<Count-4>(_mm256_extractf128_ps(hArg,1),_mm256_extractf128_ps(r,1),step,h1,f1,nearest);
  decayHalf=_mm256_insertf128_ps(_mm256_castps128_ps256(h0),h1,1);
  decayFull=_mm256_insertf128_ps(_mm256_castps128_ps256(f0),f1,1);
}
}
