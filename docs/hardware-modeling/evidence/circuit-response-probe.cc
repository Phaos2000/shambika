#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include "ambika_filters.h"
namespace af=ambika_filters;
constexpr double kNative=39200.0;
std::complex<double> Response(af::Card card,int cv,int res,int mode,bool two,double hz) {
  constexpr int os=2,n=16384*os;
  af::VoiceFilter filter;
  filter.Init(kNative*os,kNative,2);
  filter.SetCard(card);
  filter.SetControls(cv,res,0,1.0f);
  filter.SetTwoPole(two);
  filter.SetControls(cv,res,mode,1.0f);
  double cycles=std::round(hz*n/(kNative*os));
  std::complex<double> sum{};
  for(int i=-n;i<n;++i) {
    if((i+n)%os==0)filter.Tick();
    double phase=2*af::kPi*cycles*i/n,s=std::sin(phase),c=std::cos(phase);
    double y=filter.Process(float(.01*s));
    if(i>=0)sum+=y*std::complex<double>(s,c);
  }
  return sum*(2.0/(n*.01));
}
void probe(int kind,int cv,int res,double multiple){
 const auto card=kind<3?af::CARD_SVF:af::CARD_SMR4;
 int mode=kind<3?kind:0;bool two=kind==3;
 double fc=af::CutoffToHz(card,cv);
 double hz=std::round(fc*multiple*16384/kNative)*kNative/16384;
 if(hz>8000||hz<=0)return;
 const std::complex<double>s(0,hz/fc),j(0,hz);
 const auto& c=af::ConstantsFor(card);
 auto input=j/(j+double(c.input_hp_hz));
 auto output=j/(j+double(c.output_hp_hz))*double(c.output_lp_hz)/(j+double(c.output_lp_hz));
 std::complex<double> expected;
 if(card==af::CARD_SVF){
  double damp=2.2*std::pow(10.0,-1.894*res/255.0)-.1;
  auto numerator=mode==1?-s:mode==2?s*s:std::complex<double>(1,0);
  expected=input*output*numerator/(s*s+damp*s+1.0)*std::pow(10.,-double(af::SvfVcaAttenuation(1.0f)));
 }else{
  double k=4.84*res/255.;auto p=1.0+s;auto ff=j/(j+70.8);
  expected=output*1.185*(input+.237*k*ff)/(p*p*p*p+k);
  if(two)expected*=p*p;
 }
 auto measured=Response(card,cv,res,mode,two,hz);
 double ref=20*std::log10(std::abs(expected)),actual=20*std::log10(std::abs(measured));
 std::printf("%d,%d,%d,%.9f,%.9f,%.9f,%.9f,%.9f\n",kind,cv,res,fc,hz,ref,actual,actual-ref);
}
int main(){
 std::puts("kind,cv,res,fc_hz,hz,reference_db,shambika_db,error_db");
 for(int kind=0;kind<5;++kind)
  for(int i=0;i<=48;++i)probe(kind,144,64,std::pow(2.,-3+i/8.));
}
