// Menambah barang lewat transaksi pembelian game sendiri, tanpa harga. Cara dan alamat dari Kerosene, src/wallet.cpp
// (MIT License, Copyright (c) 2026 ACDevkit and the Kerosene contributors), untuk build 1.0.2.1 saja.
#pragma once
#include <cstdint>
#include <cstring>
#include <cstddef>
namespace add{
using U=uint32_t;using Q=uint64_t;
struct Sig{U rva;uint8_t b[12];};
static constexpr Sig sigs[]={
 {0x00129270,{0x48,0x89,0xD0,0x48,0x85,0xD2,0x74,0x0A,0x89,0xCA,0x48,0x89}}, // siap
 {0x050AB0D0,{0x48,0x83,0xEC,0x28,0xE8,0x17,0x00,0x00,0x00,0x48,0x85,0xC0}}, // inventaris dari nomor ped
 {0x0526E340,{0x56,0x48,0x83,0xEC,0x20,0xE8,0x86,0x8F,0x1C,0xFB,0x48,0x85}}, // ped
 {0x02EC2410,{0x48,0x83,0xEC,0x28,0x89,0xD0,0x48,0x8D,0x54,0x24,0x27,0x44}}, // transaksi baru
 {0x008F8C70,{0x41,0x57,0x41,0x56,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81}}, // cari slot
 {0x02EBA520,{0x41,0x57,0x41,0x56,0x56,0x57,0x55,0x53,0x48,0x81,0xEC,0x48}}, // buat perubahan
 {0x015A4F20,{0x41,0x56,0x56,0x57,0x53,0x48,0x81,0xEC,0x18,0x02,0x00,0x00}}, // tambah perubahan
 {0x00BFE920,{0x41,0x57,0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xEC,0x20,0x48}}, // lepas perubahan
 {0x00DAABA0,{0x56,0x57,0x53,0x48,0x83,0xEC,0x20,0x48,0x89,0xD6,0x49,0x8B}}, // kirim
 {0x04D9C130,{0xE9,0x1B,0x00,0x00,0x00,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC,0xCC}}, // free
};
constexpr U reason=0xBC9403C8u,slotSize=0x38;
inline Q base=0;
inline bool match(Q b){for(auto& s:sigs)if(memcmp((void*)(b+s.rva),s.b,12))return false;base=b;return true;}
struct alignas(16) Slots{U capacity=4,count=0;uint8_t* data=own;uint8_t own[4*slotSize]{};};
static_assert(offsetof(Slots,data)==8&&offsetof(Slots,own)==16);
template<class R,class... A> R fn(U rva,A... a){return ((R(*)(A...))(base+rva))(a...);}
struct Bag{U id=0;Q storage=0,query=0;};
inline bool bagOf(const Q ped[2],Bag& b){
 alignas(16) Q ref[2]={ped[0],ped[1]};
 Q e=fn<Q>(0x0526E340,(const Q*)ref);if(!e)return false;
 U h=*(U*)(e+0x9C);if(!h)return false;
 Q inv=fn<Q>(0x050AB0D0,h);if(!inv)return false;
 b={*(U*)(inv+0x0C),*(Q*)(inv+0x10),*(Q*)(inv+0x198)};
 return b.query&&fn<U>(0x00129270,b.id,b.storage);
}
inline Q swap(Q v){return v<<32|v>>32;}
// slot lemari yang masih muat; salinannya ke out, hasilnya jenis slot (0: tidak ada)
inline U slotFor(const Bag& b,U item,const Q wardrobe[2],uint8_t* out){
 Slots s;U id=0;
 bool found=fn<uint8_t>(0x008F8C70,b.query,item,(int64_t)1,&s,(void*)nullptr,(void*)nullptr);
 for(U k=0;found&&s.data&&k<s.count&&k<256&&!id;k++){
  auto p=s.data+k*slotSize;Q o[2];memcpy(o,p,16);U t=*(U*)(p+0x30);
  bool mine=(o[0]==wardrobe[0]&&o[1]==wardrobe[1])||(swap(o[0])==wardrobe[0]&&swap(o[1])==wardrobe[1]);
  if(t&&mine&&*(int64_t*)(p+0x20)>0){memcpy(out,p,slotSize);id=t;}
 }
 if(s.data&&s.data!=s.own)fn<void>(0x04D9C130,(void*)s.data);
 return id;
}
inline bool room(const Q ped[2],const Q wardrobe[2],U item){
 Bag b;alignas(16) uint8_t s[slotSize];return bagOf(ped,b)&&slotFor(b,item,wardrobe,s);
}
// 0 terkirim, 1 inventaris belum siap, 2 tidak ada transaksi, 3 tidak ada yang dikirim
inline int commit(const Q ped[2],const Q wardrobe[2],const U* items,int n){
 Bag b;if(!bagOf(ped,b))return 1;
 const U none=*(U*)(base+0x0AB3CD80);U id=none;
 Q tx=fn<Q>(0x02EC2410,b.query,reason,(uint8_t)0,(U)0);if(!tx)return 2;
 for(int i=0;i<n;i++){
  alignas(16) uint8_t slot[slotSize]{},change[0x200]{},fresh[16];
  U type=slotFor(b,items[i],wardrobe,slot);if(!type)continue;
  memcpy(fresh,(void*)(base+0x0ABB6900),16);
  fn<void>(0x02EBA520,(void*)change,items[i],(int64_t)1,(const uint8_t*)slot,type,(uint8_t)0,reason,(const uint8_t*)fresh,(Q)0,(uint8_t)1);
  fn<void>(0x015A4F20,tx,(void*)change,(uint8_t)0);
  fn<void>(0x00BFE920,(void*)change);
 }
 if(*(U*)(tx+0x16C))fn<void>(0x00DAABA0,b.query,&id,&tx);
 else ((*(void(***)(Q,U))tx)[3])(tx,1);
 return id!=none?0:3;
}
}
