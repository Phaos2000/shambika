// Aggregate engine session capacity and independent-instance determinism.
// Timed region: automation, render and worker dispatch/join, not verification.
// Offline host model, not a real DAW or guaranteed realtime deadline.
#include "analog.h"
#include "engine.h"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#if defined(__SSE2__) || defined(_M_X64)
#include <pmmintrin.h>
#endif
using ambika::plugin::Engine;
using Clock = std::chrono::steady_clock;
namespace {
void audioEnvironment() {
#if defined(__SSE2__) || defined(_M_X64)
  _MM_SET_FLUSH_ZERO_MODE(_MM_FLUSH_ZERO_ON);
  _MM_SET_DENORMALS_ZERO_MODE(_MM_DENORMALS_ZERO_ON);
#endif
}
struct Instance {
  std::unique_ptr<Engine> engine = std::make_unique<Engine>();
  std::array<std::array<float,256>,14> output{};
  std::array<float*,12> buses{};
  int index;
  bool direct;
  uint64_t hash=14695981039346656037ULL;
  double energy=0, peak=0;
  uint64_t samples=0;
  Instance(int id,int rate,int os,int profile):index(id),direct(id%2==1) {
    engine->Init(rate);
    engine->SetOversampling(os);
    // Mixed sessions cycle through all three native card types and taps.
    // Worst-case sessions place every voice on the 4P ladder.
    const int mode=id%3;
    for(int v=0;v<6;++v)
      engine->SetVoiceCard(v,profile==1?1:(id+v)%3,profile==0 && ((id+v)%3==2) && (id%2));
    engine->SetDirectOutputs(direct?0x3f:0);
    auto& p=engine->part(0);
    p.SetPatchValue(ambika::PRM_PATCH_FILTER1_MODE,mode);
    p.SetPatchValue(ambika::PRM_PATCH_FILTER1_RESONANCE,56+id%5);
    p.SetPatchValue(ambika::PRM_PATCH_FILTER1_ENV,48);
    p.SetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF,60+id%20);
    for(int c=0;c<12;++c) buses[c]=output[c+2].data();
    const int notes[]={48,52,55,60,64,67};
    for(int n:notes) engine->NoteOn(0,n+id%5,100);
  }
  int active() const {
    int n=0;
    for(int v=0;v<6;++v) n+=engine->voice(v).gate() && engine->voice_level(v)!=0;
    return n;
  }
  void render(int b,int block) {
    if(b%8==0) engine->part(0).SetPatchValue(ambika::PRM_PATCH_FILTER1_CUTOFF,
                                            48+((b/8)*13+index*7)%72);
    engine->Render(output[0].data(),output[1].data(),block,direct?buses.data():nullptr);
  }
  bool collect(int block) {
    for(int c=0;c<(direct?14:2);++c) for(int n=0;n<block;++n) {
      const float x=output[c][n];
      if(!std::isfinite(x) || std::abs(x)>8.f) return false;
      hash=(hash^std::bit_cast<uint32_t>(x))*1099511628211ULL;
      energy+=double(x)*x;
      peak=std::max(peak,double(std::abs(x)));
      ++samples;
    }
    return true;
  }
};
using Bank=std::vector<std::unique_ptr<Instance>>;
// Two persistent audio workers, never two calls to the same instance.
// The caller publishes only complete block jobs and waits for completion.
class Workers {
  Bank& bank;
  const int block;
  std::array<std::thread,2> threads;
  std::mutex mutex;
  std::condition_variable cv;
  int epoch=0,job=0,done=0,ready=0;
  bool stop=false;
  void worker(int lane) {
    audioEnvironment();
    int seen=0;
    std::unique_lock<std::mutex> lock(mutex);
    ++ready; cv.notify_all();
    for(;;) {
      cv.wait(lock,[&]{return stop||epoch!=seen;});
      if(stop) return;
      const int b=job; seen=epoch;
      lock.unlock();
      for(size_t i=lane;i<bank.size();i+=2) bank[i]->render(b,block);
      lock.lock();
      ++done; cv.notify_all();
    }
  }
public:
  Workers(Bank& b,int n):bank(b),block(n) {
    try {
      for(int i=0;i<2;++i) threads[i]=std::thread([this,i]{worker(i);});
      std::unique_lock<std::mutex> lock(mutex);
      cv.wait(lock,[&]{return ready==2;});
    } catch(...) { shutdown(); throw; }
  }
  void run(int b) {
    std::unique_lock<std::mutex> lock(mutex);
    job=b;done=0;++epoch;cv.notify_all();
    cv.wait(lock,[&]{return done==2;});
  }
  void shutdown() {
    {std::lock_guard<std::mutex> lock(mutex);stop=true;cv.notify_all();}
    for(auto& t:threads) if(t.joinable()) t.join();
  }
  ~Workers(){shutdown();}
};
struct Result {
  std::vector<uint64_t> hashes;
  std::vector<double> energy,peak;
  uint64_t samples=0;
  double p50=0,p95=0,p99=0,worst=0;
  int misses=0;
};
bool execute(int n,int rate,int block,int os,int profile,int ms,int workers,Result& result) {
  audioEnvironment();
  Bank bank;
  for(int i=0;i<n;++i) bank.push_back(std::make_unique<Instance>(i,rate,os,profile));
  std::unique_ptr<Workers> pool;
  if(workers==2) pool=std::make_unique<Workers>(bank,block);
  auto render=[&](int b) {
    if(pool) pool->run(b);
    else for(auto& instance:bank) instance->render(b,block);
  };
  const int warm=(rate/4+block-1)/block;
  for(int b=0;b<warm;++b) render(b);
  for(auto& instance:bank) if(instance->active()!=6) {
    std::fprintf(stderr,"warmup active voices %d at instance %d\n",instance->active(),instance->index);return false;
  }
  const int blocks=(rate*ms/1000+block-1)/block;
  const double deadline=double(block)/rate;
  std::vector<double> times;
  times.reserve(blocks);
  for(int b=0;b<blocks;++b) {
    const auto start=Clock::now();
    render(warm+b);
    const double elapsed=std::chrono::duration<double>(Clock::now()-start).count();
    times.push_back(100*elapsed/deadline);
    result.misses+=elapsed>deadline;
    for(auto& instance:bank) if(!instance->collect(block)) return false;
  }
  for(auto& instance:bank) {
    if(instance->active()!=6 || !(instance->energy>0) || !std::isfinite(instance->energy)) {
      std::fprintf(stderr,"invalid final activity/energy at instance %d\n",instance->index);return false;
    }
    result.hashes.push_back(instance->hash);
    result.energy.push_back(instance->energy);result.peak.push_back(instance->peak);
    result.samples+=instance->samples;
  }
  std::sort(times.begin(),times.end());
  const auto quantile=[&](double p){return times[size_t(std::ceil(p*blocks))-1];};
  result.p50=quantile(.5);result.p95=quantile(.95);result.p99=quantile(.99);result.worst=times.back();
  return true;
}
void print(int n,int rate,int block,int os,int profile,int ms,int workers,const Result& r) {
  std::printf("RESULT,%d,%d,%d,%d,%d,%d,%d,%llu,%.9f,%.9f,%.9f,%.9f,%d,%.9f,%.9f\n",
    n,rate,block,os,profile,ms,workers,(unsigned long long)r.samples,r.p50,r.p95,r.p99,r.worst,r.misses,
    *std::min_element(r.energy.begin(),r.energy.end()),*std::max_element(r.peak.begin(),r.peak.end()));
}
}
int main(int argc,char** argv) {
  // Argument bounds protect test runners from accidental huge sessions.
  if(argc!=8) return 2;
  const int n=std::atoi(argv[1]),rate=std::atoi(argv[2]),block=std::atoi(argv[3]),
            os=std::atoi(argv[4]),profile=std::atoi(argv[5]),ms=std::atoi(argv[6]),order=std::atoi(argv[7]);
  if(n<1||n>16||(rate!=48000&&rate!=96000)||(block!=64&&block!=128&&block!=256)
     ||(os!=2&&os!=4)||(profile!=0&&profile!=1)||ms<100||ms>10000||(order!=0&&order!=1)) return 2;
  Result serial,parallel;
  const auto a=[&]{return execute(n,rate,block,os,profile,ms,1,serial);};
  const auto b=[&]{return execute(n,rate,block,os,profile,ms,2,parallel);};
  if(!(order==0?(a()&&b()):(b()&&a()))) return 3;
  print(n,rate,block,os,profile,ms,1,serial);
  print(n,rate,block,os,profile,ms,2,parallel);
  const uint64_t blocks=(rate*ms/1000+block-1)/block;
  const uint64_t expected=blocks*block*(uint64_t(2)*((n+1)/2)+uint64_t(14)*(n/2));
  if(serial.hashes.size()!=size_t(n)||parallel.hashes.size()!=size_t(n)||
      serial.samples!=expected||parallel.samples!=expected||
      serial.hashes!=parallel.hashes||serial.energy!=parallel.energy||serial.peak!=parallel.peak) {
    std::fprintf(stderr,"FAIL independent-instance serial/parallel comparison\n");return 4;
  }
  std::printf("PASS,%d,%d,%d,%d,%d,%d,%d,%llu",n,rate,block,os,profile,ms,order,
              (unsigned long long)expected);
  for(auto h:serial.hashes) std::printf(",%016llx",(unsigned long long)h);
  std::puts("");
  return 0;
}
