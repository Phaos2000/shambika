// Exact same-architecture SMR4 render probe. The binary PCM is compared
// byte for byte between the frozen reference and the opt-in candidate.
#include "ambika_filters.h"
#include "analog.h"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>
#include <cstdint>

int main(int argc, char** argv) {
  if (argc != 2) return 2;
  FILE* out=std::fopen(argv[1],"wb");
  if (!out) return 2;
  using Clock=std::chrono::steady_clock;
  using namespace ambika_filters;
  for (int os : {2,4}) for (bool twoPole : {false,true}) {
    for (int scenario=0; scenario<5; ++scenario) {
      VoiceFilter f;
      f.Init(39200.0*os,39200.0,ambika::plugin::AnalogVoice::kSolverSteps);
      f.SetCard(CARD_SMR4);
      f.SetTwoPole(twoPole);
      const int cutoffs[] = {96,216,240,120,230};
      const int resos[] = {0,252,240,160,252};
      f.SetControls(cutoffs[scenario],resos[scenario],0,1.0f);
      const int frames=39200*os;
      std::vector<float> pcm(frames);
      auto start=Clock::now();
      for (int i=0;i<frames;++i) {
        if (i%os==0) {
          int tick=i/os;
          if (scenario==3) {
            if (tick%128==0)
              f.SetControls(32+(tick/128*13)%220,24+(tick/128*7)%230,0,1.f);
            if (tick==13000) f.SetTwoPole(!twoPole);
            if (tick==19600) f.SetCard(CARD_4P);
            if (tick==26000) f.SetCard(CARD_SMR4);
          }
          if (scenario==4) {
            if (tick==9800) f.SetControls(246,255,0,1.f);
            if (tick==19600) f.SetControls(220,246,0,0.f);
            if (tick==29400) f.SetControls(192,252,0,1.f);
          }
          f.Tick();
        }
        const float input=(scenario==1 || scenario==2)
          ? (i<15*os ? .25f : 0.f)
          : float(((i/os)*17)%256-128) * (scenario==4 ? 8.0f/128.0f : 2.0f/128.0f);
        pcm[i]=f.Process(input);
      }
      const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
      double energy=0,tail=0;
      for(int i=0;i<frames;++i) {
        if (!std::isfinite(pcm[i])) {std::fclose(out);return 3;}
        energy+=double(pcm[i])*pcm[i];
        if (i>=frames*3/4) tail+=double(pcm[i])*pcm[i];
      }
      if (!(energy>0) || (scenario==1 && !(tail>0))) {std::fclose(out);return 3;}
      if (std::fwrite(pcm.data(),sizeof(float),pcm.size(),out)!=pcm.size()) {
        std::fclose(out); return 4;
      }
      std::printf("os=%d two_pole=%d scenario=%d samples=%d elapsed_ns=%lld tail_rms=%.9g\n",
          os,int(twoPole),scenario,frames,static_cast<long long>(ns),std::sqrt(tail/(frames/4)));
    }
  }
  return std::fclose(out)!=0;
}
