#pragma once
#include "mission_decay_sha256.h"
#if defined(_WIN32) && defined(_M_X64) && defined(_MSC_VER)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <intrin.h>
#include <cmath>
namespace mission_decay_identity {
inline bool sameDigest(Sha256& hash,const uint8_t expected[32]){
 uint8_t actual[32];hash.finish(actual);return std::memcmp(actual,expected,32)==0;
}
inline bool verifiedCpu(){
 int r[4];__cpuid(r,0);
 if(r[0]<7||r[1]!=0x68747541||r[2]!=0x444d4163||r[3]!=0x69746e65)return false;
 __cpuid(r,1);
 if(r[0]!=0x00a50f00||r[2]!=int(0xfed83203u)||r[3]!=0x178bfbff)return false;
 __cpuidex(r,7,0);
 if(r[0]!=0||r[1]!=0x219c93a9||r[2]!=0x00400684||r[3]!=0x00000010)return false;
 __cpuid(r,int(0x80000000u));if(unsigned(r[0])<0x80000001u)return false;
 __cpuid(r,int(0x80000001u));if(r[0]!=0x00a50f00||r[1]!=0||r[2]!=0x004023f3||r[3]!=0x2fd3fbff)return false;
 return _xgetbv(0)==7;
}
inline bool verifiedExpf(HMODULE module){
 const auto target=GetProcAddress(module,"expf");
 if(!target)return false;
 const auto actual=reinterpret_cast<const unsigned char*>(&::expf);
 if(reinterpret_cast<const void*>(actual)==reinterpret_cast<const void*>(target))return true;
 // Accept only the verified x64 RIP-relative import thunk form, not a guessed chain.
 if(actual[0]!=0xff||actual[1]!=0x25)return false;
 int32_t rel;std::memcpy(&rel,actual+2,4);
 const auto slot=actual+6+rel;
 MEMORY_BASIC_INFORMATION mbi{};
 if(!VirtualQuery(slot,&mbi,sizeof(mbi))||mbi.State!=MEM_COMMIT||
   (mbi.Protect&(PAGE_GUARD|PAGE_NOACCESS)))return false;
 if(reinterpret_cast<uintptr_t>(slot)+sizeof(void*)>reinterpret_cast<uintptr_t>(mbi.BaseAddress)+mbi.RegionSize)return false;
 const void* resolved=nullptr;std::memcpy(&resolved,slot,sizeof(resolved));
 return resolved==reinterpret_cast<const void*>(target);
}
inline bool verifiedFile(HMODULE module){
 static constexpr uint8_t kSha[32]={0xe6,0xc3,0xd2,0xb2,0x51,0x04,0xfa,0x81,0xcd,0x12,0x38,0x3c,0xbc,0x4b,0x9f,0xbf,0x7e,0xbf,0x47,0x34,0xa2,0xbd,0x0b,0x16,0x3f,0x64,0x4d,0xc8,0xd4,0x68,0xa1,0xed};
 wchar_t path[1024];const DWORD len=GetModuleFileNameW(module,path,1024);
 if(!len||len>=1024)return false;
 const HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
 if(file==INVALID_HANDLE_VALUE)return false;
 LARGE_INTEGER size{};if(!GetFileSizeEx(file,&size)||size.QuadPart<=0||size.QuadPart>2097152){CloseHandle(file);return false;}
 Sha256 hash;uint8_t buf[4096];uint64_t total=0;bool ok=true;
 for(;;){DWORD count=0;if(!ReadFile(file,buf,sizeof(buf),&count,nullptr)){ok=false;break;}if(!count)break;total+=count;if(total>uint64_t(size.QuadPart)){ok=false;break;}hash.update(buf,count);}
 CloseHandle(file);return ok&&total==uint64_t(size.QuadPart)&&sameDigest(hash,kSha);
}
inline bool verifiedCode(HMODULE module){
 static constexpr uint8_t kSha[32]={0x93,0xa0,0x35,0x93,0x69,0x6a,0xc3,0xde,0xa1,0xa4,0x7c,0x87,0x02,0xa2,0xda,0xce,0x37,0x96,0x6b,0x29,0xa9,0xa0,0xb2,0xe0,0x5b,0xf3,0x3b,0x2c,0x11,0x68,0xa2,0x9c};
 const auto base=reinterpret_cast<const uint8_t*>(module);
 const auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
 if(dos->e_magic!=IMAGE_DOS_SIGNATURE||dos->e_lfanew<64||dos->e_lfanew>4096)return false;
 const auto nt=reinterpret_cast<const IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
 if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||
   nt->FileHeader.TimeDateStamp!=735529151||nt->OptionalHeader.SizeOfImage!=1048576||nt->OptionalHeader.CheckSum!=1096697)return false;
 const auto sec=IMAGE_FIRST_SECTION(nt);
 unsigned execCount=0;bool match=false;for(unsigned i=0;i<nt->FileHeader.NumberOfSections;++i){
  if(!(sec[i].Characteristics&IMAGE_SCN_MEM_EXECUTE))continue;++execCount;
  if(std::memcmp(sec[i].Name,".text",5)!=0||sec[i].Misc.VirtualSize!=735520||sec[i].VirtualAddress>1048576-735520)return false;
  Sha256 hash;hash.update(base+sec[i].VirtualAddress,sec[i].Misc.VirtualSize);match=sameDigest(hash,kSha);
 }
 return execCount==1&&match;
}
inline bool DetectRuntime(){
 if(!verifiedCpu())return false;
 const auto module=GetModuleHandleW(L"ucrtbase.dll");
 return module&&verifiedExpf(module)&&verifiedCode(module)&&verifiedFile(module);
}
}
#else
namespace mission_decay_identity {inline bool DetectRuntime(){return false;}}
#endif
