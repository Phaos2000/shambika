#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
// Internal, allocation-free SHA-256 used only for one-time runtime identity.
namespace mission_decay_identity {
class Sha256 {
  uint32_t h_[8]={0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u};
  uint8_t tail_[64]={}; uint64_t bytes_=0; size_t used_=0;
  static constexpr uint32_t K[64]={
    0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,0x59f111f1u,0x923f82a4u,0xab1c5ed5u,
    0xd807aa98u,0x12835b01u,0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,0xc19bf174u,
    0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,
    0x983e5152u,0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,0x06ca6351u,0x14292967u,
    0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
    0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,0xd6990624u,0xf40e3585u,0x106aa070u,
    0x19a4c116u,0x1e376c08u,0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,0x682e6ff3u,
    0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u};
  static constexpr uint32_t R(uint32_t x,unsigned n){return (x>>n)|(x<<(32-n));}
  void block(const uint8_t* p){
    uint32_t w[64];
    for(unsigned i=0;i<16;++i)w[i]=(uint32_t(p[4*i])<<24)|(uint32_t(p[4*i+1])<<16)|(uint32_t(p[4*i+2])<<8)|p[4*i+3];
    for(unsigned i=16;i<64;++i){const auto a=w[i-15],b=w[i-2];w[i]=w[i-16]+(R(a,7)^R(a,18)^(a>>3))+w[i-7]+(R(b,17)^R(b,19)^(b>>10));}
    uint32_t a=h_[0],b=h_[1],c=h_[2],d=h_[3],e=h_[4],f=h_[5],g=h_[6],h=h_[7];
    for(unsigned i=0;i<64;++i){const uint32_t t1=h+(R(e,6)^R(e,11)^R(e,25))+((e&f)^((~e)&g))+K[i]+w[i],t2=(R(a,2)^R(a,13)^R(a,22))+((a&b)^(a&c)^(b&c));h=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;}
    h_[0]+=a;h_[1]+=b;h_[2]+=c;h_[3]+=d;h_[4]+=e;h_[5]+=f;h_[6]+=g;h_[7]+=h;
  }
 public:
  void update(const void* data,size_t n){
    auto p=static_cast<const uint8_t*>(data);bytes_+=n;
    if(used_){const size_t take=n<64-used_?n:64-used_;std::memcpy(tail_+used_,p,take);used_+=take;p+=take;n-=take;if(used_==64){block(tail_);used_=0;}}
    while(n>=64){block(p);p+=64;n-=64;}
    if(n){std::memcpy(tail_,p,n);used_=n;}
  }
  void finish(uint8_t out[32]){
    const auto bits=bytes_*8;tail_[used_++]=0x80;
    if(used_>56){std::memset(tail_+used_,0,64-used_);block(tail_);used_=0;}
    std::memset(tail_+used_,0,56-used_);for(unsigned i=0;i<8;++i)tail_[63-i]=uint8_t(bits>>(8*i));block(tail_);
    for(unsigned i=0;i<8;++i)for(unsigned j=0;j<4;++j)out[i*4+j]=uint8_t(h_[i]>>(24-8*j));
  }
};
}
