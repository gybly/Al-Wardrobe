// Game menyusun daftar "tanpa kembar" dari semua barang di wardrobe tiap kali satu barang ditanya, dan tiap barang baru dibandingkan
// dengan semua yang sudah masuk. Dengan 3.104 barang itu 4,8 juta perbandingan per tanya (diukur 2026-12-23: 74% dari patah 390 ms).
// Di sini hasilnya sama, tapi pencariannya lewat tabel. Daftar pendek tetap dibandingkan satu-satu.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <windows.h>
namespace cepat{
using U=uint32_t;using Q=uint64_t;
struct Id{Q a,b;bool operator==(const Id& o)const{return a==o.a&&b==o.b;}};
struct List{U room,count;Id* data;};
constexpr U Short=32;
using Push=void*(*)(List*,const Id*);inline Push old=nullptr;
struct Table{struct Cell{U round,at;};Cell* cells=nullptr;U size=0,round=0;const List* list=nullptr;const Id* data=nullptr;U count=0;
 static Q mix(const Id& i){Q h=(i.a^(i.b<<32|i.b>>32))*0x9E3779B97F4A7C15ull;return h^h>>32;}
 bool find(const List& l,const Id& i,U& spot)const{for(spot=U(mix(i))&(size-1);cells[spot].round==round;spot=(spot+1)&(size-1))if(l.data[cells[spot].at]==i)return true;return false;}
 bool fill(const List& l){
  if(!cells||l.count*4>size){U s=size?size:1024;while(l.count*4>s)s*=2;auto n=(Cell*)calloc(s,sizeof(Cell));if(!n)return false;free(cells);cells=n;size=s;round=0;}
  if(!++round){memset(cells,0,size*sizeof(Cell));round=1;}
  for(U k=0,s;k<l.count;k++)if(!find(l,l.data[k],s))cells[s]={round,k};
  list=&l;data=l.data;count=l.count;return true;
 }
};
inline void* push(List* l,const Id* item){
 static thread_local Table t;U n=l->count;const Id i=*item;
 if(!i.a||!i.b)return (void*)item;
 if(n<Short)return old(l,item);
 if(n==Short||t.list!=l||t.data!=l->data||t.count!=n||n*4>=t.size)if(!t.fill(*l))return old(l,item);
 U spot;if(t.find(*l,i,spot))return (void*)item;
 if(n==l->room){old(l,item);if(l->count!=n+1){t.list=nullptr;return (void*)item;}} // game yang membesarkan daftarnya
 else{l->data[n]=i;l->count=n+1;}
 t.cells[spot]={t.round,n};t.data=l->data;t.count=n+1;return (void*)item;
}

// ---- cari barang di wardrobe menurut nomornya. Game menelusuri semua isinya satu-satu (tiap barang di alamat memori berbeda);
// di sini dibuatkan daftar isi, dipakai paling lama 50 ms dan dibuang begitu ada barang masuk atau keluar.
inline Q image=0;constexpr U Any=0xA1212100,NoKey=0x0671A1D0,Many=64;constexpr U Stores[]={0x07ED55E0,0x07ED55E8};
template<class T> T get(const void* p){T v;memcpy(&v,p,sizeof v);return v;}
inline U keyOf(const uint8_t* child){auto i=get<const uint8_t*>(child+0x38);return i?get<U>(i+8):get<U>((void*)(image+NoKey));}
inline Q stamp(){Q s=0;for(U r:Stores)if(auto p=get<const uint8_t*>((void*)(image+r)))s=s*0x9E3779B97F4A7C15ull+get<Q>(p+0x20)+(Q(get<U>(p+0x10))<<40);return s;}
using Child=uint8_t*;
struct Index{struct Cell{U round,key,at;};Cell* cells=nullptr;U size=0,round=0;Child* copy=nullptr;U room=0;const Child* from=nullptr;U count=0;Q made=0,mark=0,used=0;
 static U spot(U k){return (k*2654435761u)^(k>>15);}
 bool fresh(const Child* list,U n,Q now,Q s)const{return from==list&&count==n&&now-made<50&&mark==s&&!memcmp(copy,list,n*8);}
 bool build(const Child* list,U n,Q now,Q s){
  from=nullptr;if(n>room){free(copy);copy=(Child*)malloc(n*16);room=copy?n*2:0;if(!copy)return false;}
  if(n*4>size){U z=1024;while(n*4>z)z*=2;free(cells);cells=(Cell*)calloc(z,sizeof(Cell));size=cells?z:0;round=0;if(!cells)return false;}
  if(!++round){memset(cells,0,size*sizeof(Cell));round=1;}
  memcpy(copy,list,n*8);
  for(U i=0;i<n;i++){U k=keyOf(copy[i]),h=spot(k)&(size-1);while(cells[h].round==round)h=(h+1)&(size-1);cells[h]={round,k,i};} // yang lebih dulu tetap ketemu lebih dulu
  from=list;count=n;made=now;mark=s;return true;
 }
};
// hasil: 1 ketemu (di out), 0 pasti tidak ada, -1 pakai cara game
inline int find(const Child* list,U n,U key,U slot,Child& out){
 static thread_local Index at[4];if(n<Many||!image)return -1;Q now=GetTickCount64(),s=stamp();Index* x=nullptr;
 for(auto& i:at)if(i.from==list)x=&i;
 if(!x){x=&at[0];for(auto& i:at)if(i.used<x->used)x=&i;}
 x->used=now;if(!x->fresh(list,n,now,s)&&!x->build(list,n,now,s))return -1;
 for(U h=Index::spot(key)&(x->size-1);x->cells[h].round==x->round;h=(h+1)&(x->size-1))if(x->cells[h].key==key){
  Child c=list[x->cells[h].at];if(keyOf(c)!=key){x->from=nullptr;return -1;}
  if(slot==Any||get<U>(c+0x40)==slot){out=c;return 1;}}
 return 0;
}
using Seek=Child(*)(const Child*,U,U,U);inline Seek oldSeek=nullptr;
inline Child seek(const Child* list,U n,U key,U slot){n&=0xFFFF;Child c=nullptr;int r=find(list,n,key,slot,c);return r<0?oldSeek(list,n,key,slot):r?c:nullptr;}
// versi kedua di game: mencari dulu wadahnya, lalu isinya
using Dig=Child(*)(uint8_t*,void*,void*,U,const Id*,U);inline Dig oldDig=nullptr;
inline Child dig(uint8_t* bag,void* a,void* b,U key,const Id* who,U slot){
 if(key&&who&&who->a&&who->b){
  auto node=((uint8_t*(*)(U,void*,const Id*))(image+0x054164A0))(get<U>(bag+0x60),get<void*>(bag+0x68),who);if(!node)return nullptr;
  U n=get<uint16_t>(node+0x10);if(!n)return nullptr;auto root=get<uint8_t*>(bag+0x70);
  if(root&&memcmp(root+0x20,node+0x20,16)){Child c=nullptr;int r=find(get<Child*>(node+8),n,key,slot,c);if(r>=0)return r?c:nullptr;}
 }
 return oldDig(bag,a,b,key,who,slot);
}
}
