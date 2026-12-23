// Tempat barang game ("kolam"): ukurannya ditanyakan sekali saat game mulai, setelah mod dimuat. Di sini angkanya dinaikkan
// di tabel ukuran game sendiri, lalu hook langsung dilepas. Diukur 2026-12-23: wardrobe memakai 4FB9004E, aslinya 5.700.
#pragma once
#include "found.h"
namespace pools{
using namespace found;
constexpr U Size=0x050CEF40,Wardrobe=0x4FB9004E,WardrobeAt=0x07ED55E0,WardrobeItem=0x58;
struct Rule{U key,size,was;};
Rule rules[]={{Wardrobe,24000,0},{0xDF261E39,9000,0}}; // yang kedua: barang dengan data tambahan, aslinya 4.500 dan dipakai bareng NPC
Q keep=0,home=0;std::mutex lock;
void finish(){std::lock_guard<std::mutex> g(lock);if(keep){write8(home+Size,keep);keep=0;}}
U answer(B* t,U buckets,U key,U fallback){
 B* e=buckets?at<B*>(t+Q(key%buckets)*8):nullptr;while(e&&at<U>(e)!=key)e=at<B*>(e+8);
 U v=e?at<U>(e+4):~0u;if(v==~0u)v=fallback;
 for(auto& r:rules)if(r.key==key){
  if(!r.was){r.was=v;if(r.size>v){v=r.size;if(e){DWORD o;if(VirtualProtect(e+4,4,PAGE_READWRITE,&o)){memcpy(e+4,&v,4);DWORD x;VirtualProtect(e+4,4,o,&x);}}}}
  else v=std::max(v,r.size);
  if(std::all_of(std::begin(rules),std::end(rules),[](auto& x){return x.was!=0;}))finish(); // semua sudah dibuat, game kembali memakai kodenya sendiri
 }
 return v;
}
bool start(Q image){
 static const B head[]={0x85,0xD2,0x74,0x2A,0x41,0x89,0xD2,0x44,0x89,0xC0,0x31,0xD2,0x41,0xF7,0xF2};
 Q at=image+Size;if(keep||at&7||memcmp((void*)at,head,sizeof head)||rd<Q>((void*)(image+WardrobeAt)))return false; // sudah dibuat: terlambat
 B* p=near4k(image);if(!p)return false;jump(p,(const void*)answer);
 int64_t dist=int64_t(Q(p))-int64_t(at+5);if(dist!=int32_t(dist))return false;
 Q code=rd<Q>((void*)at);B n[8];memcpy(n,&code,8);n[0]=0xE9;int32_t d=dist;memcpy(n+1,&d,4);home=image;keep=code;if(!write8(at,rd<Q>(n))){keep=0;return false;}
 return true;
}
// sisa tempat wardrobe yang sebenarnya, dibaca dari game; -1 kalau belum ada
int64_t room(Q image){
 B* p=rd<B*>((void*)(image+WardrobeAt));if(!sane(p)||rd<U>(p+8)!=WardrobeItem)return -1;
 U size=rules[0].was?std::max(rules[0].was,rules[0].size):5700,used=rd<U>(p+16);return used>size?-1:int64_t(size)-used;
}
}
