#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <immintrin.h>
namespace ambika_filters::mission_periodic_lut {
constexpr int mode = 2;
constexpr auto bits(float f){return std::bit_cast<uint32_t>(f);}
constexpr auto mant(bool delta,bool low){
  std::array<uint32_t,8> t{};
  for(int i=0;i<8;++i){const int k=i+(low?0:8);t[i]=bits(delta?(kFastCutoffExp2Table[k+1]-kFastCutoffExp2Table[k]):kFastCutoffExp2Table[k])-(low?0:(1u<<23));}
  return t;
}
alignas(32) inline constexpr auto A=mant(false,false),Z=mant(true,false),A0=mant(false,true),Z0=mant(true,true);
constexpr bool exact_table(){
  for(int i=0;i<49;++i){const auto& a=i<8?A0:A;const auto& z=i<8?Z0:Z;
    if(a[i%8]+((i/8)<<23)!=bits(kFastCutoffExp2Table[i]))return false;
    if(i<48&&z[i%8]+((i/8)<<23)!=bits(kFastCutoffExp2Table[i+1]-kFastCutoffExp2Table[i]))return false;
  }return true;
}
static_assert(exact_table(),"Original cutoff table no longer octave-periodic");
inline void lookup(__m256i idx,__m256& a,__m256& d){
  auto perm=[&](const auto& t){return _mm256_permutevar8x32_epi32(_mm256_load_si256(reinterpret_cast<const __m256i*>(t.data())),idx);};
  auto ai=perm(A),di=perm(Z),low=_mm256_cmpgt_epi32(_mm256_set1_epi32(8),idx);
  if constexpr(mode==1){ai=_mm256_blendv_epi8(ai,perm(A0),low);di=_mm256_blendv_epi8(di,perm(Z0),low);}
  if constexpr(mode==2){if(_mm256_movemask_ps(_mm256_castsi256_ps(low))){ai=_mm256_blendv_epi8(ai,perm(A0),low);di=_mm256_blendv_epi8(di,perm(Z0),low);}}
  if constexpr(mode==3){if(_mm256_movemask_ps(_mm256_castsi256_ps(low))){a=_mm256_i32gather_ps(kFastCutoffExp2Table,idx,4);d=_mm256_sub_ps(_mm256_i32gather_ps(kFastCutoffExp2Table,_mm256_add_epi32(idx,_mm256_set1_epi32(1)),4),a);return;}}
  auto ex=_mm256_slli_epi32(_mm256_srli_epi32(idx,3),23);
  a=_mm256_castsi256_ps(_mm256_add_epi32(ai,ex));
  // At index 48 the original clamped position is exactly 48 and frac=0.
  // The positive periodic delta therefore gives the identical interpolation result.
  d=_mm256_castsi256_ps(_mm256_add_epi32(di,ex));
}
}
