// Bundled single-precision exponential for the Mission decay path.
//
// ExpF(x) reproduces, operation for operation, the expf exported by the
// Windows Universal C Runtime (ucrtbase.dll) that std::exp(float) called in the
// canonical decay code. It calls no C runtime function on the hot path.
//
// The ucrtbase routine (read from its machine code; ucrtbase.dll SHA256
// E6C3D2B2...68A1ED on the development machine) is the classic table method:
//   t = double(x) * 64/ln2;  t >= 8192 -> +inf;  t < -9600 -> +0;
//   n = cvtsd2si(t)  (current MXCSR rounding mode);  j = n & 63;  m = (n - j) >> 6
//   r = double(x) - n * (ln2/64)
//   q = r + r*r * (1/2 + r/6)
//   y = (T[j] + T[j]*q) * 2^m,  T[j] = 2^(j/64) rounded to double
//   result = float(y)  (cvtsd2ss)
// NaN -> the input with the quiet bit set, +inf -> +inf, -inf -> +0.
// It has two code paths that differ in rounding: with FMA3 (the default when
// the CPU has it, see _get_FMA3_enable) the steps marked above are fused
// multiply-adds; without, every multiply and add rounds separately. ExpF
// follows whichever path the loaded ucrtbase uses (RefreshCrtMode()).
//
// It is NOT correctly rounded (about 1 input in 180 000 differs by one unit
// from the exact result), which is why it is reproduced instead of replaced
// by a more accurate routine: the point is to change no output bit.
//
// Proof: work/cpu-own-exp-20261205/exp checks all 2^32 inputs against
// GetProcAddress(ucrtbase, "expf") for FMA3 on and off and MXCSR 0x1F80
// (nearest) and 0x9FC0 (nearest + FTZ + DAZ), plus the three directed rounding
// modes; see work/cpu-own-exp-20261205/RESULT.md.
#pragma once
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
#define AMBIKA_EXP_X86 1
#include <immintrin.h>
#endif
#if defined(_WIN32) && defined(_MSC_VER)
#include <math.h>  // _get_FMA3_enable (UCRT)
#endif

namespace ambika_exp {
namespace detail {
inline constexpr double kInvLn2x64 = 0x1.71547652b82fep+6;  // ucrtbase 0x1800BD7C0
inline constexpr double kLn2d64 = 0x1.62e42fefa39efp-7;     // ucrtbase 0x1800BD7D0
inline constexpr double kC3 = 0x1.5555555555555p-3;         // 1/6, ucrtbase 0x1800BD7E0
inline constexpr double kC2 = 0x1.0p-1;                     // 1/2, ucrtbase 0x1800BD7F0
inline constexpr double kOverT = 8192.0;                    // ucrtbase 0x1800BD7A0
inline constexpr double kUnderT = -9600.0;                  // ucrtbase 0x1800BD7B0
// 2^(j/64), ucrtbase 0x1800C3E80 (64 doubles, bit patterns as stored there).
inline constexpr uint64_t kTable[64] = {
    0x3FF0000000000000ULL, 0x3FF02C9A3E778061ULL, 0x3FF059B0D3158574ULL, 0x3FF0874518759BC8ULL,
    0x3FF0B5586CF9890FULL, 0x3FF0E3EC32D3D1A2ULL, 0x3FF11301D0125B51ULL, 0x3FF1429AAEA92DE0ULL,
    0x3FF172B83C7D517BULL, 0x3FF1A35BEB6FCB75ULL, 0x3FF1D4873168B9AAULL, 0x3FF2063B88628CD6ULL,
    0x3FF2387A6E756238ULL, 0x3FF26B4565E27CDDULL, 0x3FF29E9DF51FDEE1ULL, 0x3FF2D285A6E4030BULL,
    0x3FF306FE0A31B715ULL, 0x3FF33C08B26416FFULL, 0x3FF371A7373AA9CBULL, 0x3FF3A7DB34E59FF7ULL,
    0x3FF3DEA64C123422ULL, 0x3FF4160A21F72E2AULL, 0x3FF44E086061892DULL, 0x3FF486A2B5C13CD0ULL,
    0x3FF4BFDAD5362A27ULL, 0x3FF4F9B2769D2CA7ULL, 0x3FF5342B569D4F82ULL, 0x3FF56F4736B527DAULL,
    0x3FF5AB07DD485429ULL, 0x3FF5E76F15AD2148ULL, 0x3FF6247EB03A5585ULL, 0x3FF6623882552225ULL,
    0x3FF6A09E667F3BCDULL, 0x3FF6DFB23C651A2FULL, 0x3FF71F75E8EC5F74ULL, 0x3FF75FEB564267C9ULL,
    0x3FF7A11473EB0187ULL, 0x3FF7E2F336CF4E62ULL, 0x3FF82589994CCE13ULL, 0x3FF868D99B4492EDULL,
    0x3FF8ACE5422AA0DBULL, 0x3FF8F1AE99157736ULL, 0x3FF93737B0CDC5E5ULL, 0x3FF97D829FDE4E50ULL,
    0x3FF9C49182A3F090ULL, 0x3FFA0C667B5DE565ULL, 0x3FFA5503B23E255DULL, 0x3FFA9E6B5579FDBFULL,
    0x3FFAE89F995AD3ADULL, 0x3FFB33A2B84F15FBULL, 0x3FFB7F76F2FB5E47ULL, 0x3FFBCC1E904BC1D2ULL,
    0x3FFC199BDD85529CULL, 0x3FFC67F12E57D14BULL, 0x3FFCB720DCEF9069ULL, 0x3FFD072D4A07897CULL,
    0x3FFD5818DCFBA487ULL, 0x3FFDA9E603DB3285ULL, 0x3FFDFC97337B9B5FULL, 0x3FFE502EE78B3FF6ULL,
    0x3FFEA4AFA2A490DAULL, 0x3FFEFA1BEE615A27ULL, 0x3FFF50765B6E4540ULL, 0x3FFFA7C1819E90D8ULL};

// -1 = not read yet, 0 = separate multiply/add path, 1 = FMA3 path.
inline std::atomic<int> gCrtFma{-1};

inline int ReadCrtFma() {
#if defined(_WIN32) && defined(_MSC_VER)
  return _get_FMA3_enable() ? 1 : 0;
#else
  return 0;
#endif
}

#if defined(AMBIKA_EXP_X86)
// Everything below works on the low lane of SSE registers so the compiler can
// neither contract nor reorder anything: each intrinsic is the ucrtbase
// instruction it stands for.
#if defined(__clang__) || defined(__GNUC__)
__attribute__((target("fma")))
#endif
inline __m128d FmaPath(__m128d xd, __m128d nd, __m128d t, __m128d scale) {
  // vfnmadd231sd: r = xd - nd*ln2/64 (one rounding)
  const __m128d r = _mm_fnmadd_sd(nd, _mm_set_sd(kLn2d64), xd);
  // vfmadd213sd: p = r*(1/6) + 1/2
  const __m128d p = _mm_fmadd_sd(r, _mm_set_sd(kC3), _mm_set_sd(kC2));
  const __m128d rr = _mm_mul_sd(r, r);
  // vfmadd213sd: q = p*rr + r
  const __m128d q = _mm_fmadd_sd(p, rr, r);
  // vfmadd213sd: y = T*q + T
  const __m128d y = _mm_fmadd_sd(t, q, t);
  return _mm_mul_sd(y, scale);
}

inline __m128d PlainPath(__m128d xd, __m128d nd, __m128d t, __m128d scale) {
  const __m128d r = _mm_sub_sd(xd, _mm_mul_sd(_mm_set_sd(kLn2d64), nd));
  const __m128d p = _mm_add_sd(_mm_mul_sd(_mm_set_sd(kC3), r), _mm_set_sd(kC2));
  const __m128d q = _mm_add_sd(_mm_mul_sd(_mm_mul_sd(r, r), p), r);
  const __m128d y = _mm_add_sd(_mm_mul_sd(q, t), t);
  return _mm_mul_sd(y, scale);
}
#endif
}  // namespace detail

// Re-reads which ucrtbase code path is active. Called from DspPrepareRuntime
// (Engine::Init) and by the test after each _set_FMA3_enable; the first ExpF
// call reads it too if nobody has.
inline int RefreshCrtMode() {
  const int v = detail::ReadCrtFma();
  detail::gCrtFma.store(v, std::memory_order_relaxed);
  return v;
}

#if !defined(AMBIKA_EXP_X86)
// Other CPUs (Apple silicon): the same table method in plain doubles, every
// multiply and add rounded on its own (the ucrtbase non-FMA path; contraction
// off), n rounded to nearest as MXCSR's default. Identical results to the x86
// plain path except where flush-to-zero would apply.
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
inline float ExpF(float x) {
  const uint32_t bits = std::bit_cast<uint32_t>(x);
  if ((bits & 0x7fffffffu) >= 0x7f800000u) {
    if (bits == 0x7f800000u) return x;
    if (bits == 0xff800000u) return 0.0f;
    return std::bit_cast<float>(bits | 0x00400000u);
  }
  const double xd = (double) x;
  const double t = detail::kInvLn2x64 * xd;
  if (t >= detail::kOverT) return std::bit_cast<float>(0x7f800000u);
  if (t < detail::kUnderT) return 0.0f;
  const int n = (int) std::nearbyint(t);
  const double nd = (double) n;
  const int j = n & 63;
  const int m = (n - j) >> 6;
  const double tj = std::bit_cast<double>(detail::kTable[j]);
  const double scale = std::bit_cast<double>(uint64_t(uint32_t(m + 1023)) << 52);
  volatile double prod = detail::kLn2d64 * nd;  // volatile: no fused multiply-add
  const double r = xd - prod;
  volatile double a = detail::kC3 * r;
  const double p = a + detail::kC2;
  volatile double rr = r * r;
  volatile double b = rr * p;
  const double q = b + r;
  volatile double c = q * tj;
  const double y = c + tj;
  return (float) (y * scale);
}
#else
inline float ExpF(float x) {
  const uint32_t bits = std::bit_cast<uint32_t>(x);
  if ((bits & 0x7fffffffu) >= 0x7f800000u) {
    if (bits == 0x7f800000u) return x;                 // +inf
    if (bits == 0xff800000u) return 0.0f;              // -inf
    return std::bit_cast<float>(bits | 0x00400000u);   // NaN, quieted
  }
  const __m128d xd = _mm_cvtss_sd(_mm_setzero_pd(), _mm_set_ss(x));  // cvtss2sd (DAZ applies)
  const __m128d tt = _mm_mul_sd(_mm_set_sd(detail::kInvLn2x64), xd);
  const double t = _mm_cvtsd_f64(tt);
  if (t >= detail::kOverT) return std::bit_cast<float>(0x7f800000u);
  if (t < detail::kUnderT) return 0.0f;
  const int n = _mm_cvtsd_si32(tt);                    // cvtpd2dq: MXCSR rounding
  const __m128d nd = _mm_cvtsi32_sd(_mm_setzero_pd(), n);
  const int j = n & 63;
  const int m = (n - j) >> 6;
  const __m128d tj = _mm_castsi128_pd(_mm_cvtsi64_si128(int64_t(detail::kTable[j])));
  const __m128d scale = _mm_castsi128_pd(_mm_cvtsi64_si128(int64_t(uint64_t(uint32_t(m + 1023)) << 52)));
  int mode = detail::gCrtFma.load(std::memory_order_relaxed);
  if (mode < 0) mode = RefreshCrtMode();
  const __m128d y = mode ? detail::FmaPath(xd, nd, tj, scale) : detail::PlainPath(xd, nd, tj, scale);
  return _mm_cvtss_f32(_mm_cvtsd_ss(_mm_setzero_ps(), y));  // cvtsd2ss (FTZ applies)
}
#endif

// The Mission decay call sites use DecayExp so one source builds both ways:
// AMBIKA_OWN_EXP -> bundled ExpF, otherwise the C runtime's expf as before.
#if defined(AMBIKA_OWN_EXP)
inline float DecayExp(float x) { return ExpF(x); }
#else
inline float DecayExp(float x) { return std::exp(x); }
#endif
}  // namespace ambika_exp
