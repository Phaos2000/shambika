// Controlled whole-engine realtime qualification; independent of host/UI.
// C++ allocation interception covers this render thread, not C malloc or
// allocations on unrelated threads. Setup, statistics and file I/O are untimed.
#include "analog.h"
#include "engine.h"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#if defined(AMBIKA_THREAD_CLOCK) && defined(__linux__)
#include <time.h>
#endif
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <vector>
#if defined(_WIN32)
#include <malloc.h>
#endif
#if defined(__SSE2__) || defined(_M_X64)
#include <pmmintrin.h>
#endif

namespace allocation {
thread_local bool watching = false;
thread_local uint64_t allocations = 0, frees = 0;
void acquired(void* p) noexcept { if (watching && p) ++allocations; }
void released(void* p) noexcept { if (watching && p) ++frees; }
void* allocate(std::size_t n) {
  if (n == 0) n = 1;
  for (;;) {
    if (void* p = std::malloc(n)) { acquired(p); return p; }
    if (auto h = std::get_new_handler()) h(); else throw std::bad_alloc{};
  }
}
void* allocateAligned(std::size_t n, std::size_t alignment) {
  if (n == 0) n = 1;
  for (;;) {
    void* p = nullptr;
#if defined(_WIN32)
    p = _aligned_malloc(n, alignment);
#else
    if (posix_memalign(&p, alignment, n) != 0) p = nullptr;
#endif
    if (p) { acquired(p); return p; }
    if (auto h = std::get_new_handler()) h(); else throw std::bad_alloc{};
  }
}
void free(void* p) noexcept { released(p); std::free(p); }
void freeAligned(void* p) noexcept {
  released(p);
#if defined(_WIN32)
  _aligned_free(p);
#else
  std::free(p);
#endif
}
struct Watch {
  Watch() noexcept { watching = true; }
  ~Watch() { watching = false; }
  Watch(const Watch&) = delete;
  Watch& operator=(const Watch&) = delete;
};
}

void* operator new(std::size_t n) { return allocation::allocate(n); }
void* operator new[](std::size_t n) { return allocation::allocate(n); }
void operator delete(void* p) noexcept { allocation::free(p); }
void operator delete[](void* p) noexcept { allocation::free(p); }
void operator delete(void* p, std::size_t) noexcept { allocation::free(p); }
void operator delete[](void* p, std::size_t) noexcept { allocation::free(p); }
void* operator new(std::size_t n, std::align_val_t a) { return allocation::allocateAligned(n, std::size_t(a)); }
void* operator new[](std::size_t n, std::align_val_t a) { return allocation::allocateAligned(n, std::size_t(a)); }
void operator delete(void* p, std::align_val_t) noexcept { allocation::freeAligned(p); }
void operator delete[](void* p, std::align_val_t) noexcept { allocation::freeAligned(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { allocation::freeAligned(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { allocation::freeAligned(p); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept {
  try { return allocation::allocate(n); } catch (...) { return nullptr; }
}
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept {
  try { return allocation::allocate(n); } catch (...) { return nullptr; }
}
void operator delete(void* p, const std::nothrow_t&) noexcept { allocation::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { allocation::free(p); }
void* operator new(std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept {
  try { return allocation::allocateAligned(n, std::size_t(a)); } catch (...) { return nullptr; }
}
void* operator new[](std::size_t n, std::align_val_t a, const std::nothrow_t&) noexcept {
  try { return allocation::allocateAligned(n, std::size_t(a)); } catch (...) { return nullptr; }
}
void operator delete(void* p, std::align_val_t, const std::nothrow_t&) noexcept { allocation::freeAligned(p); }
void operator delete[](void* p, std::align_val_t, const std::nothrow_t&) noexcept { allocation::freeAligned(p); }

using ambika::plugin::Engine;
#if defined(AMBIKA_THREAD_CLOCK) && defined(__linux__)
struct Clock {
  static std::chrono::nanoseconds now() {
    timespec t{};
    if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t)) std::abort();
    return std::chrono::seconds(t.tv_sec) + std::chrono::nanoseconds(t.tv_nsec);
  }
};
#else
using Clock = std::chrono::steady_clock;
#endif

static bool allocationSelfTest() {
  allocation::allocations = allocation::frees = 0;
  {
    allocation::Watch watch;
    void* a = ::operator new(32);
    void* b = ::operator new[](48, std::align_val_t(64));
    void* c = ::operator new(64, std::nothrow);
    if (!a || !b || !c) return false;
    ::operator delete(a);
    ::operator delete[](b, std::align_val_t(64));
    ::operator delete(c, std::nothrow);
  }
  const bool ok = allocation::allocations == 3 && allocation::frees == 3 && !allocation::watching;
  allocation::allocations = allocation::frees = 0;
  return ok;
}

static bool parseInt(const char* text, int& value) {
  char* end = nullptr;
  const long parsed = std::strtol(text, &end, 10);
  if (end == text || *end || parsed < 0 || parsed > std::numeric_limits<int>::max()) return false;
  value = static_cast<int>(parsed);
  return true;
}

int main(int argc, char** argv) {
  if (!allocationSelfTest()) { std::fputs("allocation counter self-test failed\n", stderr); return 5; }
  if (argc == 2 && std::strcmp(argv[1], "--self-test") == 0) {
    std::puts("C++ render-thread allocation counter self-test passed");
    return 0;
  }
  if (argc != 10) {
    std::fputs("usage: realtime_check PATH OS VOICES RATE BLOCK STRESS DIRECT MS RAW.bin\n", stderr);
    return 2;
  }
  int args[8];
  for (int i=0;i<8;++i) if (!parseInt(argv[i+1],args[i])) return 2;
  const int path=args[0], os=args[1], voices=args[2], rate=args[3], block=args[4];
  const int stress=args[5], direct=args[6], ms=args[7];
  if (path>6 || (path==6 && voices!=6) || (os!=2 && os!=4) ||
      (voices!=1 && voices!=6) || (rate!=44100 && rate!=48000 && rate!=96000) ||
      (block!=64 && block!=256) || stress>1 || direct>1 || direct!=stress ||
      ms<10 || ms>120000) return 2;
  static_assert(std::endian::native == std::endian::little, "raw timings use little-endian uint64");
#if defined(__SSE2__) || defined(_M_X64)
  _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
  _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif
  auto engine=std::make_unique<Engine>();
  engine->Init(rate);
  engine->SetOversampling(os);
  const int card=path<=2?0:path==5?1:2;
  for(int i=0;i<6;++i) engine->SetVoiceCard(i,path==6?i%3:card,path==6?i==5:path==3);
  engine->SetDirectOutputs(direct?0x3f:0);
  auto& part=engine->part(0);
  if(!card || path==6) part.SetPatchValue(ambika::PRM_PATCH_FILTER1_MODE,path<=2?path:0);
  if(stress) {
    part.SetPatchValue(ambika::PRM_PATCH_FILTER1_RESONANCE,60);
    part.SetPatchValue(ambika::PRM_PATCH_FILTER1_ENV,48);
  }
  std::array<int,6> notes={48,52,55,60,64,67};
  for(int i=0;i<voices;++i)engine->NoteOn(0,notes[i],100);
  std::array<std::array<float,256>,14> output{};
  std::array<float*,12> buses{};
  for(int i=0;i<12;++i)buses[i]=output[i+2].data();
  auto render=[&](){engine->Render(output[0].data(),output[1].data(),block,direct?buses.data():nullptr);};
  const int warm=(rate/4+block-1)/block;
  for(int b=0;b<warm;++b)render();
  auto active=[&](){int n=0;for(int i=0;i<6;++i)n+=engine->voice(i).gate()&&engine->voice_level(i)!=0;return n;};
  if(active()!=voices){std::fprintf(stderr,"active voices after warmup %d, expected %d\n",active(),voices);return 3;}
  const int count=static_cast<int>((uint64_t(rate)*ms+uint64_t(1000)*block-1)/(uint64_t(1000)*block));
  std::vector<uint64_t> timings(static_cast<size_t>(count));
  uint64_t hash=14695981039346656037ull, misses=0;
  double energy=0;
  const uint64_t deadlineNumerator=uint64_t(block)*1000000000ull;
  int routingMask=direct?0x3f:0;
  // Keep the original regular/stress patch and add deterministic mixed-card
  // routing, note replacement and MIDI modulation only to the mixed stress case.
  for(int b=0;b<count;++b) {
    if(path==6 && stress) for(auto& channel:output) channel.fill(0.f);
    const auto start=Clock::now();
    {
      allocation::Watch watch;
      if(stress && b%8==0)
        part.SetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF,60+((b/8)*13)%60);
      if(path==6 && stress) {
        if(b%64==0) {
          routingMask=routingMask==0x3f?0x15:0x3f;
          engine->SetDirectOutputs(static_cast<uint8_t>(routingMask));
          engine->ControlChange(0,1,static_cast<uint8_t>((b/64*17)%128));
          engine->PitchBend(0,static_cast<uint16_t>(8192+((b/64)%7-3)*128));
        }
        if(b%257==128) {
          const int i=(b/257)%6;
          engine->NoteOff(0,static_cast<uint8_t>(notes[i]));
          notes[i]=notes[i]<72?notes[i]+24:notes[i]-24;
          engine->NoteOn(0,static_cast<uint8_t>(notes[i]),100);
        }
      }
      render();
    }
    const auto elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
    if(elapsed<=0) {std::fputs("non-positive clock interval\n",stderr);return 3;}
    timings[b]=static_cast<uint64_t>(elapsed);
    misses+=timings[b]>deadlineNumerator/static_cast<uint64_t>(rate);
    for(int c=0;c<(direct?14:2);++c)for(int n=0;n<block;++n){
      const float x=output[c][n];
      if(!std::isfinite(x)){std::fprintf(stderr,"nonfinite audio block %d bus %d sample %d\n",b,c,n);return 3;}
      hash=(hash^std::bit_cast<uint32_t>(x))*1099511628211ull;
      energy+=double(x)*x;
    }
  }
  // Mixed stress deliberately changes voices; require all six gates, rather
  // than an envelope already being nonzero on the last retriggered sample.
  int gates=0;for(int i=0;i<6;++i)gates+=engine->voice(i).gate()!=0;
  if((path==6&&stress?gates:active())!=voices || !(energy>0) || !std::isfinite(energy)) {
    std::fprintf(stderr,"invalid final state: active=%d gates=%d expected=%d energy=%.9g\n",active(),gates,voices,energy);
    return 3;
  }
  FILE* raw=std::fopen(argv[9],"wb");
  if(!raw){std::fputs("cannot write raw timings\n",stderr);return 4;}
  const bool written=std::fwrite(timings.data(),sizeof(uint64_t),timings.size(),raw)==timings.size();
  const bool closed=std::fclose(raw)==0;
  if(!written||!closed){std::fputs("incomplete raw timings\n",stderr);return 4;}
  std::printf("%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%llu,%llu,%llu,%016llx,%.17g,%d\n",
      path,os,voices,rate,block,stress,direct,ms,
      int(ambika::plugin::AnalogVoice::Avx2BatchEnabled()),count,
      static_cast<unsigned long long>(allocation::allocations),
      static_cast<unsigned long long>(allocation::frees),
      static_cast<unsigned long long>(misses),static_cast<unsigned long long>(hash),
      energy,engine->latency_samples());
  return 0; // Allocation/miss counts are acceptance data, checked by the runner.
}
