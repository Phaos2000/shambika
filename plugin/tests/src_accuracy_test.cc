// Standalone production SRC measurement and streaming regression.
#include "resampler.h"
#include <algorithm>
#include <bit>
#include <cstdint>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
using ambika::plugin::Resampler;
constexpr double pi=3.14159265358979323846, native=20000000.0/510.0;
double db(double amplitude) { return 20*std::log10(std::max(1e-15,amplitude)); }
struct Result { double line, image, cost; int delay; bool exact,finite; };
Result measure(double inRate,double outRate,double freq) {
  Resampler a,b,c;
  a.Init(inRate,outRate);b.InitLike(a);c.Init(inRate,outRate);
  const int delay=a.latency_in_input_samples();
  const int count=int(outRate*.23), settle=int(outRate*.03);
  const double folded=std::abs(freq-std::round(freq/outRate)*outRate);
  const double image=std::abs(inRate-freq-std::round((inRate-freq)/outRate)*outRate);
  double re=0,im=0,ri=0,ii=0,weight=0;
  int pos=0, n=0; bool exact=true,finite=true;
  const auto start=std::chrono::steady_clock::now();
  while(n<count) {
    if(!a.CanPop()) {
      float data[40];
      for(float& x:data) {x=float(std::sin(2*pi*freq*pos/inRate));++pos;}
      a.PushStereo(b,data,data,40);c.Push(data,40);
      continue;
    }
    float l,r; a.PopStereo(b,&l,&r);
    const float ref=c.Pop();
    exact &= l==r && l==ref; finite &= std::isfinite(l);
    if(n>=settle) {
      double t=double(n-settle)/outRate;
      const double w=0.5-0.5*std::cos(2*pi*(n-settle)/(count-settle));
      weight+=w;
      re+=w*l*std::cos(2*pi*folded*t);im+=w*l*std::sin(2*pi*folded*t);
      ri+=w*l*std::cos(2*pi*image*t);ii+=w*l*std::sin(2*pi*image*t);
    }
    ++n;
  }
  const auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
  return {db(2*std::hypot(re,im)/weight),db(2*std::hypot(ri,ii)/weight),
          elapsed/(count/outRate)*100,int(std::lround(delay*outRate/inRate)),exact,finite};
}
int main(int argc,char** argv) {
  const bool baseline=argc>1 && std::strcmp(argv[1],"baseline")==0;
  int cases=0, failures=0;
  double worstPass=0,worstStop=-300,worstImage=-300;
  for(int os:{2,4}) for(double out:{44100.,48000.,96000.}) {
    const double in=native*os, nyq=std::min(in,out)/2;
    // Integer multiples of 5 Hz make the 200ms projection coherent.
    for(double f:{1000.,10000.,18000.,19500.,20000.,21000.,22000.,22055.,22500.,24005.,25000.,31645.,35000.,39000.,49000.,60000.}) {
      if(f>=in/2) continue;
      const auto r=measure(in,out,f);
      const bool pass=f<=20000;
      const bool stop=f>out/2;
      if(pass) worstPass=std::max(worstPass,std::abs(r.line));
      if(stop) worstStop=std::max(worstStop,r.line);
      // A reconstruction image above input Nyquist but below host Nyquist
      // is also nonphysical. Hann projection rejects nearby carrier leakage.
      const bool upImage=out>in && in-f<out/2 && in-f>nyq && in-2*f>100;
      if(upImage) worstImage=std::max(worstImage,r.image);
      if(!r.exact||!r.finite||(!baseline&&((pass&&std::abs(r.line)>.1)||(stop&&r.line>-80)||(upImage&&r.image>-80)))) ++failures;
      ++cases;
      std::printf("%dx %.0fHz input %.0fHz line %+.3fdBFS image %.3fdBFS delay %d cost %.2f%% exact %d\n",os,out,f,r.line,r.image,r.delay,r.cost,r.exact);
    }
    Resampler a,b;
    a.Init(in,out);b.InitLike(a);
    float zeros[40]={}; bool zero=true;
    for(int i=0;i<100;++i) {
      a.PushStereo(b,zeros,zeros,40);
      while(a.CanPop()) {float l,r;a.PopStereo(b,&l,&r);zero &= l==0 && r==0;}
    }
    a.Reset();b.SyncTo(a);
    while(a.CanPop()) {float l,r;a.PopStereo(b,&l,&r);zero &= l==0 && r==0;}
    if(!zero) ++failures;
    // Impulse peak matches the advertised group delay to one sample.
    a.Reset();
    int n=0, pos=0, peakAt=-1; float peak=0;
    while(n<256) {
      if(!a.CanPop()) {
        float block[40]={}; if(pos==0) block[0]=1;
        a.Push(block,40);pos+=40;continue;
      }
      const float y=std::abs(a.Pop());
      if(y>peak){peak=y;peakAt=n;}
      ++n;
    }
    const double expected=a.latency_in_input_samples()*out/in;
    if(std::abs(peakAt-expected)>1.0) ++failures;
    // Arbitrary independent stereo channels, different push chunking,
    // multiple ring wraps, silent tail, reset and shared-kernel lifetime.
    Resampler l,r,monoL,monoR;
    l.Init(in,out);r.InitLike(l);monoL.Init(in,out);monoR.InitLike(monoL);
    std::vector<float> left(40000),right(40000);
    for(size_t i=0;i<left.size()-4000;++i) {
      left[i]=float(.6*std::sin(0.17*i)+.1*std::cos(0.63*i));
      right[i]=(i>=10000 && i<20000) || (i>=29000) ? left[i] : float(.3*std::cos(0.031*i)-.2*std::sin(0.37*i));
    }
    bool same=true;
    int lp=0,mp=0,compared=0;
    while(true) {
      if(!l.CanPop()&&lp<int(left.size())) {
        const int count=std::min(17,int(left.size())-lp);
        if ((lp/17)%97 == 0) {
          l.Push(left.data()+lp,count);r.Push(right.data()+lp,count);
        } else l.PushStereo(r,left.data()+lp,right.data()+lp,count);
        lp+=count;
      }
      if(!monoL.CanPop()&&mp<int(left.size())) {
        const int count=std::min(113,int(left.size())-mp);
        monoL.Push(left.data()+mp,count);monoR.Push(right.data()+mp,count);mp+=count;
      }
      if(l.CanPop()&&monoL.CanPop()) {
        const float refL=monoL.Pop(), refR=monoR.Pop();
        if (compared%257==0) l.DiscardStereo(r);
        else {
          float x,y;l.PopStereo(r,&x,&y);
          same &= std::bit_cast<uint32_t>(x)==std::bit_cast<uint32_t>(refL) &&
                  std::bit_cast<uint32_t>(y)==std::bit_cast<uint32_t>(refR);
        }
        ++compared;continue;
      }
      if((!l.CanPop()&&lp==int(left.size()))||(!monoL.CanPop()&&mp==int(left.size()))) break;
    }
    same &= !l.CanPop()&&!monoL.CanPop()&&lp==int(left.size())&&mp==int(left.size())&&compared>1000;
    // Re-init one owner must not invalidate the other converter's table.
    l.Init(in,out*2); r.Reset(); monoR.Reset();
    r.Push(right.data(),113);monoR.Push(right.data(),113);
    while(r.CanPop()) {same &= monoR.CanPop()&&r.Pop()==monoR.Pop();}
    if(!same) ++failures;
    std::printf("%dx %.0fHz impulse %d expected %.3f, streaming %d exact %d, silence %d\n",os,out,peakAt,expected,compared,same,zero);
  }
  std::printf("SRC: %d tone cases, max passband error %.3fdB, max stopband %.3fdBFS, max upsample image %.3fdBFS, %d failures\n",cases,worstPass,worstStop,worstImage,failures);
  return failures?1:0;
}
