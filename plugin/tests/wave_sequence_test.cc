// GPL-3.0-or-later. Stock Ambika wave-sequence regression from actual AVR machine code.
// Oracle: official ambika_voicecard.hex SHA256
// 0d25962452bc715ffe1978e4446261c17cffd4e1f729601302ae83ea329b6e21
// Routine byte address 0x5964; independent avr8js 0.21.0 execution.
// Full-phase sample SHA256: 8dcf6715ee621282bbb521e3af2e08100c4ad6c2cbc42df593a2249b7c90aa21
// Scenario sample+sync SHA256: ec44b2c294e3cd97e2ad033ac5a22d8bc6fad9a3e82d605a698b891c9fe789ce
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include "avrlib/random.h"
#include "voicecard/oscillator.h"
#include "preview.h"
using namespace ambika;
namespace {
constexpr uint64_t kSeed=14695981039346656037ULL, kPrime=1099511628211ULL;
constexpr std::array<uint64_t,128> kPhaseHash={
  0x78648a14420d37eeULL, 0xff5bdf8476655a4fULL, 0x17d2c1ee2accd613ULL, 0xa4b01d21eb4f1d12ULL,
  0x2c854e20a140c54bULL, 0xc3c0709b04f41a03ULL, 0xa86a1295059d5e71ULL, 0x23abd4e5a2fb72f1ULL,
  0x3eaf2334b5936c39ULL, 0xe54081ed11aaf151ULL, 0x996edd48f06b8eb8ULL, 0x58e038990fcd3989ULL,
  0xbad36024f56b62a1ULL, 0x78681b4499ef422fULL, 0x6eb4b92779489a8cULL, 0x0029df3fb93e145aULL,
  0x3bb11230a2bb6ecfULL, 0xd733d07e81b87ddfULL, 0x20e3ca8261b612d8ULL, 0x4d064026e5682dceULL,
  0xff5532ff7c30a75fULL, 0x73adb067f09dffacULL, 0xe309238846f3c510ULL, 0xb61eaa7f8b34b469ULL,
  0xc824939c36df609dULL, 0x12b287c51ea78c41ULL, 0x40bbf2b854ab1bccULL, 0xbf720374c1847c6fULL,
  0x892148802a2488c6ULL, 0x98d30611b5a1c00cULL, 0xc1a2f4504895ed5aULL, 0xb8ffdf10c2c6d1feULL,
  0x88157c658f7298feULL, 0xee75424bc0587f66ULL, 0x0a94b763fa4b051bULL, 0x0abb87ccdeb85f95ULL,
  0x3217c3e9770df226ULL, 0x5dc11dc70ee12ebcULL, 0x5cf99241c8f0675aULL, 0xa7b0443454c9ca27ULL,
  0x856bcd7725243e2dULL, 0xfbd4417fdd2e4ee3ULL, 0x5a392db12c2a0122ULL, 0xe7c943b8f3efc304ULL,
  0x942e25d5fa2ed8bdULL, 0x5d54cd7af1e7c191ULL, 0x96a8041a880b2b6cULL, 0xc18b940e943d953dULL,
  0xd098919df7329088ULL, 0x19d9734b1ff044a3ULL, 0x382e009c504c3838ULL, 0x89823396d6c88865ULL,
  0xb13b98a74708bd5eULL, 0xda83e5a83acdc9ffULL, 0x867412d7f9540fe7ULL, 0x67d937f517c563edULL,
  0x039f64d5fd8e43a2ULL, 0xdddbc7c8166dce83ULL, 0xd23cc1b976fad150ULL, 0x243e2db172d53e13ULL,
  0x0e507a5b6fcd6b69ULL, 0x5fd4fb092b209ee3ULL, 0xa65dfe62436f6359ULL, 0x9d58091e75310504ULL,
  0x60e17d6b8d05855fULL, 0xd1000d5351a771beULL, 0x41407fcae2c3d3eeULL, 0x04aae2649d50a364ULL,
  0xbe124f91e3008b1aULL, 0x530e1f7e8547103fULL, 0x68d41e9d87d91898ULL, 0xf9aff757981f8413ULL,
  0x59a57d203f2d2cf9ULL, 0x6e9928eb828ba99cULL, 0x2f28dd7ad2560506ULL, 0x42413b7db88e425dULL,
  0x4cf972bbf979a4d8ULL, 0xc5ac438d69463192ULL, 0x69b3f3c825aa9fdfULL, 0xf5d5a17ec476072fULL,
  0x2f4087e3e28ae123ULL, 0x089800cfcf225ee4ULL, 0x200c1005757e5cdbULL, 0x71cf2ef38d99156fULL,
  0xc32987b6f8e78b62ULL, 0xa7bf51f5be0b4b20ULL, 0x5f0ee5d80406a8a7ULL, 0x3c9cad5b770ad177ULL,
  0x103bbcb484de5e7dULL, 0xaac13e3386ff1b74ULL, 0x25e302c1be09fde6ULL, 0x280b8820872c9f22ULL,
  0x32a136add47441b7ULL, 0x3b08a6e8af45076fULL, 0x8323fed43fb3774bULL, 0xbb8e40f9d588aed3ULL,
  0x33efcb1079b1c52bULL, 0xe321d4a63beacfc9ULL, 0xa11815b23b6abd37ULL, 0x2f86bb46b2d90246ULL,
  0x42d06ccb1ff2a26eULL, 0xa21adef04e67c9f4ULL, 0xa2ee3cf672c6234eULL, 0x5073467520431c9bULL,
  0xf68623c6641d8b2dULL, 0xfa5a3318428f0df9ULL, 0x09b5f6cda1ef01b8ULL, 0x8a49b6d9a575ffdfULL,
  0xa8e7b3c43cbe8c5bULL, 0xecdf6dee5c39cb0aULL, 0x4317e42bcded95bbULL, 0xf92257404b8aff98ULL,
  0xdc03d35efddec34dULL, 0x7769862c08637352ULL, 0xd929cf69ad576f9dULL, 0x6ac413c1dee3311cULL,
  0x24d01073f473aaf6ULL, 0x2bc35fa233816db7ULL, 0x371a064faf39d7dfULL, 0x7205ccc817da94c7ULL,
  0xdd02dd229032d534ULL, 0x2a2bd7f8674b79c1ULL, 0xdc6a12d11b7a1968ULL, 0xdd7f11a5efb14cd4ULL,
  0x7d3da9446724d377ULL, 0xd5c3d4da80dc8964ULL, 0x1742cd6a37facf04ULL, 0xa1b5fd340941095eULL,

};
constexpr uint64_t kSyncHash=0xf5a313aaa9d2f5a5ULL;
constexpr std::array<uint64_t,128> kScenarioHash={
  0x779361c734cf06c4ULL, 0x0bb6aae863944135ULL, 0xb2738cc856321307ULL, 0xd2ae08a15ee17c68ULL,
  0xe0f0b154549ce00eULL, 0x22a55c1eba409bacULL, 0xa3b0fed2b0c96da5ULL, 0xc8861caa1518b455ULL,
  0xfe4737f2e97b2082ULL, 0x7f5a46e902f1bd5fULL, 0x7b8b2fec0a705175ULL, 0x6b1b4d60750190f5ULL,
  0x7b1878c6f2330694ULL, 0xb4349a5c5ad28f6fULL, 0xdebfc8c20ac82c7eULL, 0xb630794de313937cULL,
  0xca07766ba60c0e44ULL, 0x66046afc024f361bULL, 0x8e8be35f79d2bb21ULL, 0x9361f98e537c96d1ULL,
  0x9381cc984c1532c7ULL, 0xeffe3be045d1ff3bULL, 0xb0f3ddf6a53880b2ULL, 0x74b0d4f1568b7280ULL,
  0xb4651555a9c7786eULL, 0x7894fc34e34b45b9ULL, 0x2306d7ccb70a6ce3ULL, 0x0bcf79c32a0b63d7ULL,
  0xdde9e2d1770b5ea4ULL, 0xe79aad411be2532aULL, 0xd5ec00a3579101c8ULL, 0xbc28ff41115df2b8ULL,
  0xbdae82ac79d1d96dULL, 0x625199792d420d45ULL, 0x3a07f696434fcc29ULL, 0x8cd1f6052eb841feULL,
  0xb5fc3d26e8435189ULL, 0x9ce49fbd62c0fe75ULL, 0x46dc5d8e2e3d0208ULL, 0x35dd78e9154fcd52ULL,
  0x4395b80952496376ULL, 0xd55285f861ed72dbULL, 0x74be6c758cf26389ULL, 0x3dc39f9348604022ULL,
  0x35d54cd33ef07592ULL, 0x9ebbb40527f67c41ULL, 0xac1bd44e33a752c3ULL, 0x7c16d0972514ee83ULL,
  0x41316d6e8db02d94ULL, 0x3813cfbf0beb4ba9ULL, 0xe053dc0fb10910a6ULL, 0x1ed7310e0c387c7dULL,
  0xdbcbb78bcd3c1284ULL, 0xbd267b59e8dc127eULL, 0x4fa6b467831bf5d6ULL, 0x2c7e29dfe1ba646aULL,
  0xe3188500aea186b6ULL, 0x8a9d0ea96ed9ca74ULL, 0x6ac34a71f9896cbbULL, 0x047945ee183dfcdaULL,
  0xf4d782d9c7017f39ULL, 0x0fcc1b2147b2994cULL, 0xde972f1c0a46fcecULL, 0x03508b98c9155d9cULL,
  0x90cf5796f0a28937ULL, 0x8c23740d58f591e4ULL, 0xb4f69b65b9b3ca0cULL, 0x8cb7b557d67e631eULL,
  0x48d1abfc1674b011ULL, 0x11f532bb52e9026bULL, 0x2a2695d4b7726d82ULL, 0xaf1cea0617203e89ULL,
  0xb19eae951d5b1b8cULL, 0x14a125e613cb2db7ULL, 0x47f1121c4498c5b7ULL, 0x914a2d7a855ab1ffULL,
  0x6d73df7079357437ULL, 0x00f2aa56a01e720aULL, 0x3517cfe2b09fc378ULL, 0x5303e2545731ac69ULL,
  0x07d2a364e2b4dd07ULL, 0x867b02c67ac25632ULL, 0x3aaa9ad0cf2c3fdeULL, 0xe053f7f1d8417a78ULL,
  0x4137ddb129a2608bULL, 0x89e37f5f6f5f7724ULL, 0x5f49cb07ed9ae504ULL, 0x911b433ff95bba88ULL,
  0xc5b2b0b35be225faULL, 0x8efe323d8047932cULL, 0xd83bd1b48e6c1e17ULL, 0x462d666fe694a932ULL,
  0xa02cde7014f7081fULL, 0xd731237212d71183ULL, 0xc16a10327ed25128ULL, 0xeee1ad7b48952d7fULL,
  0x911c7758bc9b1cf5ULL, 0xae1f34d9dede5b12ULL, 0xce0d18d6b5bc5f68ULL, 0x7cc473b67a769d64ULL,
  0x86101912ba64db6bULL, 0xb168d6d2e5e83d14ULL, 0x86ad44d5f5189b52ULL, 0x8298bc7feae9d3fdULL,
  0x13e73d3dad59d0e5ULL, 0x402e18ed7a57d124ULL, 0xd15ffb49807b0da8ULL, 0xcb51ee8dac2f8918ULL,
  0xe379a5cb8dcd83e2ULL, 0x82e8998ced5faae7ULL, 0x974b7d3befd3bf5aULL, 0x4f418c158f00a920ULL,
  0x76a00621a012e81fULL, 0x7b29afbad313f2b3ULL, 0x01c2516a6dc40dbfULL, 0xdda5eaf94ee674a3ULL,
  0x04ded0cddff0719dULL, 0xe40ad0b704272768ULL, 0xf7faa4a98a3c73fbULL, 0xbf5fc75c895e35ffULL,
  0x3408fe734d3e2cfbULL, 0x9125d54d9770d6b0ULL, 0x3d662159392b83c9ULL, 0x4b3170677c70eca8ULL,
  0x7764619f3578cdf4ULL, 0xce57597272b5344aULL, 0x22cb2a3c3981e5eaULL, 0x2953eaefa504c299ULL,

};
using Block=std::array<uint8_t,40>;
uint64_t Add(uint64_t h,const Block& x){for(uint8_t v:x)h=(h^v)*kPrime;return h;}
void Prepare(Oscillator& o){std::memset(static_cast<void*>(&o),0,sizeof(o));o.Reset();}
void Render(Oscillator& o,unsigned parameter,uint32_t step,Block input,Block& sync,Block& out){
  uint24_t inc{};inc.integral=static_cast<uint16_t>(step>>8);inc.fractional=static_cast<uint8_t>(step);
  o.set_parameter(static_cast<uint8_t>(parameter));
  o.Render(WAVEFORM_WAVEQUENCE,24,inc,input.data(),sync.data(),out.data());
}
void Phase(Oscillator& o,unsigned index,uint32_t p,Block& sync,Block& out){
  Block in{};in.back()=1;Render(o,index,p,in,sync,out);
}
}
int main(){
  uint16_t seed=0x21;avrlib::Random::ScopedState random(seed);Block in{},sync{},out{};
  constexpr uint32_t phases[]={0,0xfffffe,0x123456,0x012345,0xabcdef,0xff0000};
  constexpr uint32_t increments[]={0x54321,1,0xabcdef,0x192837,0,0x100000};
  for(unsigned index=0;index<128;index++){
    Oscillator o;Prepare(o);Phase(o,index,0xfffe00,sync,out);
    uint64_t h=kSeed,sh=kSeed;
    for(int b=0;b<820;b++){Render(o,index,512,in,sync,out);h=Add(h,out);sh=Add(sh,sync);}
    if(h!=kPhaseHash[index]||sh!=kSyncHash){std::cerr<<"FAIL stock AVR phase index "<<index<<'\n';return 1;}
    uint64_t sc=kSeed;
    for(unsigned i=0;i<6;i++){
      Oscillator x;Prepare(x);Phase(x,index,phases[i],sync,out);Block si{};
      if(i==3||i==4)for(unsigned j=0;j<si.size();j++)si[j]=j%7==3;
      Render(x,index,increments[i],si,sync,out);sc=Add(Add(sc,out),sync);
    }
    if(sc!=kScenarioHash[index]){std::cerr<<"FAIL stock AVR sync/phase scenario index "<<index<<'\n';return 1;}
  }
  std::array<uint8_t,160> expected{},actual{};
  ambika::plugin::RenderOscillatorPreview(WAVEFORM_WAVEQUENCE,127,0,expected.data(),160);
  for(unsigned p=128;p<=255;p++){
    ambika::plugin::RenderOscillatorPreview(WAVEFORM_WAVEQUENCE,static_cast<uint8_t>(p),0,actual.data(),160);
    if(actual!=expected){std::cerr<<"FAIL malformed preview parameter "<<p<<'\n';return 1;}
  }
  std::cout<<"PASS 128x32768 distinct stock AVR interpolation phases (+wrap overlap), 768 sync/phase scenarios, 128 malformed preview inputs\n";
  return 0;
}
