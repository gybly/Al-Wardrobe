// Baju, sepatu, topi dan aksesori NPC didaftarkan sebagai barang wardrobe biasa, dengan tab "Found" di tiap kategori wardrobe game.
// Alamat, susunan tabel dan titik hook dari VISE, core/src/native_items.cpp dan docs/re-notes-wardrobe-sections.md
// (MIT License, Copyright (c) 2026 letilav0). Hanya build 1.0.2.1. Hanya di memori; tidak ada file game yang diubah.
#pragma once
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include "cepat.h"
#include <vector>
namespace found{
using U=uint32_t;using Q=uint64_t;using B=uint8_t;using H=uint16_t;
struct Item{U key,like,node;B who,trial;const char *name,*look;U color;bool pack;}; // node: kategori di wardrobe game
struct Swap{U key,to,from;}; // barang yang gambarnya nunjuk tekstur titipan: pakai record gambar paket "from"
struct Place{U key,node;B who;}; // barang resmi yang wardrobe game tidak kasih tempat: ikut tab tambahan
#include "found.inc"
constexpr int Total=std::size(items),Shown=[]{int n=0;for(auto& i:items)n+=i.who!=0;return n;}();
void(*log)(const char*,...);
Q base=0;std::atomic<bool> stop{false},ready{false},section{false},named{false};std::thread worker;
// baca lewat Windows: alamat yang keburu hilang hasilnya 0, bukan crash
bool take(void* to,const void* p,size_t n){SIZE_T g=0;if(ReadProcessMemory(GetCurrentProcess(),p,to,n,&g)&&g==n)return true;memset(to,0,n);return false;}
template<class T> T rd(const void* p){T v{};take(&v,p,sizeof v);return v;}
template<class T> T at(const void* p){T v;memcpy(&v,p,sizeof v);return v;}
U joaat(const std::string& s){U h=0;for(char c:s){h+=B(c>='A'&&c<='Z'?c+32:c);h+=h<<10;h^=h>>6;}h+=h<<3;h^=h>>11;return h+(h<<15);}
bool skipPack=false;/* sesi sebelumnya crash karena mod ini: coba sekali tanpa kit paket */bool packed=false; // kit paket NPC terpasang. Tanpa itu barang paket tidak didaftarkan sama sekali
std::vector<U> known; // barang yang didaftarkan, urut
bool sane(const void* p){Q v=Q(p);return v>=65536&&v<0x7FFFFFFF0000ull&&!(v&7);}

// ---- tabel terurut: {array, u16 jumlah, u16 kapasitas}
struct Table{U object,offset,stride;const char* name;bool must;};
constexpr Table tables[]={{0xABB75A0,0x58,0x68,"barang",true},{0xABB9AA8,0x18,64,"transaksi",true},{0xABB9AA8,0x30,40,"tambahan",false},{0xABB75A0,0x110,0x30,"nama dan gambar",true},{0xABB75A0,0xC8,0x0C,"warna",false}};
struct Head{B* at=nullptr;B* rows=nullptr;H count=0;bool operator==(const Head&)const=default;};
Head head(const Table& t){
 B* o=rd<B*>((void*)(base+t.object));if(!sane(o))return {};
 B* h=o+t.offset;return {h,rd<B*>(h),rd<H>(h+8)};
}
const B* seek(const Head& h,U stride,U key){
 U a=0,b=h.count;while(a<b){U m=(a+b)/2;if(rd<U>(h.rows+Q(m)*stride)<key)a=m+1;else b=m;}
 auto p=h.rows+Q(a)*stride;return a<h.count&&rd<U>(p)==key?p:nullptr;
}
std::vector<U> nameText,lookText; // hash teks per barang
// satu baris baru: salinan baris barang contoh, kuncinya diganti
const B* find(const B* rows,size_t n,U stride,U key){size_t a=0,b=n;while(a<b){size_t m=(a+b)/2;if(at<U>(rows+m*stride)<key)a=m+1;else b=m;}auto p=rows+a*stride;return a<n&&at<U>(p)==key?p:nullptr;}
bool makeRow(const Table& t,const B* rows,size_t count,int i,B* out){
 auto& it=items[i];if(it.pack&&!packed)return false;auto src=find(rows,count,t.stride,it.like);if(!src)return false;
 memcpy(out,src,t.stride);
 for(U o=0;o+4<=t.stride;o+=4)if(at<U>(out+o)==it.like&&!(it.trial&&t.offset==0x110&&o==8))memcpy(out+o,&it.key,4); // trial: percobaan gambar, identitas gambar tetap barang contoh
 if(t.offset==0x110&&named){ // label nama sendiri
  auto labels=at<B*>(out+0x10);H n=at<H>(out+0x18);
  if(n&&n<=64&&sane(labels)){
   auto mine=new B[n*24+8];if(!take(mine,labels,n*24))return false;auto text=new U(nameText[i]),look=new U(lookText[i]);H one=1;
   for(H k=0;k<n;k++){B* l=mine+k*24;U type=at<U>(l);if(type==0x73186832||type==0x00DCA6E6||type==0x1E32A1BB){memcpy(l+8,type==0x73186832?&look:&text,8);memcpy(l+16,&one,2);memcpy(l+18,&one,2);}}
   memcpy(out+0x10,&mine,8);memcpy(out+0x1A,&n,2);
  }
 }
 return true;
}
bool put(const Table& t){ // true kalau tabel sekarang memuat semua barang yang bisa
 Head h=head(t);if(!h.at||!sane(h.rows)||h.count<100)return false;
 U s=t.stride;std::vector<B> old(size_t(h.count)*s),add;if(!take(old.data(),h.rows,old.size()))return false;
 std::vector<std::pair<U,size_t>> order;
 for(int i=0;i<Total;i++){if(find(old.data(),h.count,s,items[i].key))continue;size_t to=add.size();add.resize(to+s);if(makeRow(t,old.data(),h.count,i,add.data()+to))order.push_back({items[i].key,to});else add.resize(to);}
 if(order.empty())return true;
 size_t n=h.count+order.size();if(n>65535)return false;
 std::sort(order.begin(),order.end());
 auto fresh=(B*)_aligned_malloc(n*s,64);if(!fresh)return false; // tidak pernah dilepas: game terus membacanya
 size_t a=0,b=0,w=0;while(a<h.count||b<order.size()){bool mine=a==h.count||(b<order.size()&&order[b].first<at<U>(old.data()+a*s));memcpy(fresh+w++*s,mine?add.data()+order[b++].second:old.data()+a++*s,s);}
 for(size_t i=1;i<n;i++)if(at<U>(fresh+(i-1)*s)>=at<U>(fresh+i*s)){_aligned_free(fresh);log("FOUND tabel %s tidak terurut, dibatalkan",t.name);return false;}
 if(!(head(t)==h)){_aligned_free(fresh);return false;} // diubah mod lain barusan: ulangi nanti
 if(InterlockedCompareExchangePointer((void**)h.at,fresh,h.rows)!=h.rows){_aligned_free(fresh);return false;}
 H c=n;if(rd<H>(h.at+10)>=h.count)memcpy(h.at+10,&c,2);
 std::atomic_thread_fence(std::memory_order_release);memcpy(h.at+8,&c,2);
 log("FOUND tabel %s: %d + %d barang",t.name,h.count,int(order.size()));return true;
}
// ---- warna kotak barang di wardrobe game. Tabel hash milik game: grup 0x290 byte = 16 byte tanda + 16 baris 40 byte.
// Barang yang tidak ada di sini digambar abu-abu (0xFF808080). Kalau tempatnya kurang, tabel disalin ke yang lebih besar; tabel asli dikembalikan saat mod berhenti.
B* colorOld=nullptr;B* colorNew=nullptr;U colorSize=0,colorCount=0;
constexpr U ColorTable=0x8D479F8,Group=0x290;
int paint(){ // jumlah barang yang punya warna sekarang, -1 belum siap atau bentuknya tidak dikenal
 B* t=rd<B*>((void*)(base+ColorTable));if(!sane(t))return -1;
 U n=rd<U>(t),count=rd<U>(t+4);B* g=rd<B*>(t+8);if(!sane(g)||n<16||n>65536||(n&(n-1))||count<1000||count>n*16)return -1;
 std::vector<B> now(size_t(n)*Group);if(!take(now.data(),g,now.size()))return -1;
 int need=0;for(auto& i:items)need+=i.color&&i.who&&(!i.pack||packed);
 if(g!=colorNew&&count+need>n*13){ // salin ke tabel 2x, 4x... Penunjuk ditulis dulu, baru ukurannya: pembaca tidak pernah melewati ujung tabel
  U big=n;while(count+need>big*13&&big<65536)big*=2;std::vector<B> wide(size_t(big)*Group);for(U i=0;i<big;i++)memset(&wide[size_t(i)*Group],0x80,16);
  U moved=0;for(U i=0;i<n;i++)for(int j=0;j<16;j++){B* c=&now[size_t(i)*Group];if(c[j]&0x80)continue;B* row=c+16+40*j;U key=at<U>(row);
   for(U h=key>>7&(big-1);;h=(h+1)&(big-1)){B* d=&wide[size_t(h)*Group];int e=0;while(e<16&&d[e]!=0x80)e++;if(e==16)continue;d[e]=c[j];memcpy(d+16+40*e,row,40);moved++;break;}}
  if(moved!=count)return -1;auto fresh=(B*)_aligned_malloc(wide.size(),64);if(!fresh)return -1;memcpy(fresh,wide.data(),wide.size());
  colorOld=g;colorSize=n;colorCount=count;colorNew=fresh;*(B* volatile*)(t+8)=fresh;std::atomic_thread_fence(std::memory_order_release);*(volatile U*)t=big;
  log("FOUND tabel warna kotak diperbesar: %u ke %u grup",n,big);n=big;g=fresh;now.swap(wide);
 }
 int have=0,added=0;
 for(auto& i:items){
  if(!i.color||!i.who||(i.pack&&!packed))continue;
  int spot=-1;bool found=false;
  for(U h=i.key>>7&(n-1),s=0;s<n&&!found;s++,h=(h+1)&(n-1)){
   B* c=&now[size_t(h)*Group];bool open=false;
   for(int j=0;j<16;j++){if(c[j]==(i.key&127)&&at<U>(c+16+40*j)==i.key)found=true;if(c[j]&0x80&&spot<0)spot=h*16+j;open|=c[j]==0x80;}
   if(open)break; // rantai pencarian game berhenti di grup yang masih punya tempat kosong
  }
  if(found){have++;continue;}
  if(spot<0||count+added+1>n*15)continue; // sisakan ruang, pencarian game butuh tempat kosong
  size_t o=size_t(spot/16)*Group;B row[40]{};memcpy(row,&i.key,4);memcpy(row+8,&i.color,4);
  memcpy(&now[o+16+40*(spot%16)],row,40);now[o+spot%16]=i.key&127;
  memcpy(g+o+16+40*(spot%16),row,40);std::atomic_thread_fence(std::memory_order_release);*(volatile B*)(g+o+spot%16)=i.key&127;added++;have++;
 }
 if(added){U c=count+added;memcpy(t+4,&c,4);log("FOUND warna kotak: %d barang, tabel %u dari %u",added,c,n*16);}
 return have;
}
bool present(const Table& t){Head h=head(t);if(!sane(h.rows)||!h.count)return false;for(size_t i:{size_t(0),known.size()/2,known.size()-1})if(!seek(h,t.stride,known[i]))return false;return true;}

// ---- tab di wardrobe game. Simpul 0x38 byte: +0 kunci (juga teks judul), +4 jenis, +0x18 anak, +0x28 barang.
// Page = kategori (T-Shirts), Leaf = tab R1/L1 di dalam kategori.
constexpr U sets[2]={0x584369CB,0xD1F7F979},Page=0x89BA4F9A,Leaf=0x70734FA0;
struct Span{B** p;H n;B* operator[](H i)const{return rd<B*>(p+i);}};
Span kids(B* node,U at=0x18){Span s{rd<B**>(node+at),rd<H>(node+at+8)};if(!sane(s.p)||s.n>4096)s.n=0;return s;}
B* child(Span s,U key){for(H i=0;i<s.n;i++){B* x=s[i];if(sane(x)&&rd<U>(x)==key)return x;}return nullptr;}
B* deep(Span s,U key,int d=0){for(H i=0;i<s.n&&d<8;i++){B* x=s[i];if(!sane(x))continue;if(rd<U>(x)==key)return x;if(auto r=deep(kids(x),key,d+1))return r;}return nullptr;}
void list(B* node,U at,void* p,size_t n){H c=n;memcpy(node+at,&p,8);memcpy(node+at+8,&c,2);memcpy(node+at+10,&c,2);}
constexpr size_t PerTab=80;
std::string hex(U v){char b[12];snprintf(b,sizeof b,"%08x",v);return b;}
U tabKey(U node,int part){return joaat("wm_found_"+hex(node)+"_"+std::to_string(part));}
U baseKey(U node){return joaat("wm_base_"+hex(node));}
B* record(U set){
 B* db=rd<B*>((void*)(base+0xABB8E50));if(!sane(db))return nullptr;
 B* r=rd<B*>(db+0x10);H n=rd<H>(db+0x18);if(!sane(r)||n>4096)return nullptr;
 for(H i=0;i<n;i++)if(rd<U>(r+i*0x28)==set)return r+i*0x28;
 return nullptr;
}
struct Spot{int who;U node;std::vector<U> keys;};std::vector<Spot> spots;
B* leaf(U key,U* entries,size_t n){auto t=(B*)new Q[8]();U type=Leaf;memcpy(t,&key,4);memcpy(t+4,&type,4);list(t,0x18,nullptr,0);list(t,0x28,entries,n);return t;}
int sections(bool write){ // jumlah kategori yang sudah punya tab Found, -1 belum siap
 int have=0;B* rec[2]={record(sets[0]),record(sets[1])};if(!rec[0]||!rec[1])return -1;
 for(auto& s:spots){
  B* node=deep(kids(rec[s.who],8),s.node);if(!node||rd<U>(node+4)!=Page)return -1;
  auto k=kids(node);if(child(k,tabKey(s.node,0))){have++;continue;}
  if(!write)continue;
  auto own=kids(node,0x28);if(!k.n&&!own.n)return -1;
  B* first=k.n?k[0]:node;auto e=kids(first,0x28);U tag=e.n?rd<U>((B*)e.p+4):0xC460B3D3;
  std::vector<B*> all;for(H i=0;i<k.n;i++)all.push_back(k[i]);
  if(!k.n){ // belum punya tab: barang aslinya pindah ke tab pertama
   auto copy=new U[size_t(own.n)*6];if(!take(copy,own.p,size_t(own.n)*24))return -1;
   all.push_back(leaf(baseKey(s.node),copy,own.n));
  }
  for(size_t at=0;at<s.keys.size();at+=PerTab){
   size_t n=std::min(PerTab,s.keys.size()-at);auto x=new U[n*6]();for(size_t i=0;i<n;i++){x[i*6]=s.keys[at+i];x[i*6+1]=tag;}
   all.push_back(leaf(tabKey(s.node,at/PerTab),x,n));
  }
  auto fresh=new B*[all.size()];std::copy(all.begin(),all.end(),fresh);
  if(kids(node).n!=k.n)return -1;
  void* was=rd<void*>(node+0x18);if(k.n&&was!=k.p)return -1;
  if(InterlockedCompareExchangePointer((void**)(node+0x18),fresh,was)!=was)return -1;
  H n=all.size();memcpy(node+0x22,&n,2);std::atomic_thread_fence(std::memory_order_release);memcpy(node+0x20,&n,2);
  if(!k.n){H zero=0;std::atomic_thread_fence(std::memory_order_release);memcpy(node+0x30,&zero,2);}
  have++;
 }
 return have;
}

// ---- hook kecil: jawaban "terbuka" dan teks untuk barang kita, sisanya diteruskan ke game
std::vector<std::pair<U,const char*>> words;
int shown(){int n=0;for(auto& i:items)n+=i.who&&(!i.pack||packed);return n;}
// saringan cepat: hampir semua pertanyaan game bukan soal barang mod
struct Sieve{std::vector<Q> bits=std::vector<Q>(1<<14);void add(U k){bits[k>>18]|=1ull<<(k>>12&63);}bool operator()(U k)const{return bits[k>>18]>>(k>>12&63)&1;}};
Sieve knownBits,kitBits,swapBits,wordBits;
bool ours(U k){return knownBits(k)&&std::binary_search(known.begin(),known.end(),k);}
using Flag=bool(*)(U,U);using Text=const char*(*)(void*,U,B);
Flag oldFlag[3];Text oldText;std::vector<std::pair<U,U>> alias; // judul tab asli = judul kategorinya di bahasa game
// barang yang di-unlock mod: wardrobe menyembunyikan barang yang menurut game belum terbuka (hadiah, paket edisi), walau sudah ada di inventaris
std::atomic<const std::vector<U>*> granted{nullptr};
void allow(std::vector<U> v){std::sort(v.begin(),v.end());granted=new std::vector<U>(std::move(v));} // yang lama sengaja tidak dilepas: thread game mungkin sedang membacanya
bool allowed(U k){auto v=granted.load();return v&&std::binary_search(v->begin(),v->end(),k);}
template<int N> bool flag(U k,U a){return ours(k)||allowed(k)||oldFlag[N](k,a);}
std::atomic<U> asked{0};std::atomic<int> askedCount{0}; // teks barang mod terakhir yang diminta game
const char* text(void* c,U k,B raw){
 if(!wordBits(k))return oldText(c,k,raw);
 auto p=std::lower_bound(words.begin(),words.end(),k,[](auto& w,U v){return w.first<v;});
 if(p!=words.end()&&p->first==k){if(asked.exchange(k,std::memory_order_relaxed)!=k)askedCount++;return p->second;}
 auto a=std::lower_bound(alias.begin(),alias.end(),k,[](auto& w,U v){return w.first<v;});
 return oldText(c,a!=alias.end()&&a->first==k?a->second:k,raw);
}
// ---- kit paket NPC. Game cuma memuatnya bersama NPC-nya; di sini datanya disiapkan sendiri (paket.bin, dibuat kemas.py dari file game)
// dan diberikan kalau game mencari kit itu dan belum punya. Susunan toko kit: penunjuk di 0xAB566C0, record 0x58 byte.
std::string packPath="paket.bin";
struct Pair{U a,b;};B* pack=nullptr;std::vector<Pair> kits;constexpr U KitStore=0xAB566C0;
bool loadPack(){
 FILE* f=fopen(packPath.c_str(),"rb");if(!f)return false;U h[5]{};bool ok=fread(h,4,5,f)==5&&h[0]==0x315A4E4B&&h[1]<64u<<20&&h[2]<1u<<22&&h[3]<1u<<20&&h[4]<1u<<20;
 std::vector<Pair> at,obj;
 if(ok){pack=(B*)_aligned_malloc(h[1],64);at.resize(h[2]);obj.resize(h[3]);kits.resize(h[4]); // tidak pernah dilepas: game menyimpan penunjuknya
  ok=pack&&fread(pack,1,h[1],f)==h[1]&&fread(at.data(),8,h[2],f)==h[2]&&fread(obj.data(),8,h[3],f)==h[3]&&fread(kits.data(),8,h[4],f)==h[4];}
 fclose(f);
 if(ok)for(auto& x:at)ok=ok&&x.a+8<=h[1]&&x.b<h[1];if(ok)for(auto& x:obj)ok=ok&&x.a+8<=h[1];if(ok)for(auto& x:kits)ok=ok&&x.b+88<=h[1];
 if(!ok){kits.clear();return false;}
 for(auto& x:kits)kitBits.add(x.a);
 for(auto& x:at){B* p=pack+x.b;memcpy(pack+x.a,&p,8);}for(auto& x:obj){Q v=base+x.b;memcpy(pack+x.a,&v,8);}
 return true;
}
using Kit=void*(*)(void*,U);Kit oldKit;
void* source(void* store,U key);B* mine(U key);
// salinan kit dengan satu record gambar tambahan di depan: isi paket "from", nomornya "to". Record asli tetap ada di belakangnya.
std::mutex swapLock;std::unordered_map<U,B*> swapped;
void* repaint(void* store,const Swap& w,B* own){
 if(auto o=mine(w.key))own=o; // salinan disimpan selamanya: jangan menunjuk ke berkas NPC yang bisa dilepas game
 std::lock_guard<std::mutex> g(swapLock);if(auto s=swapped.find(w.key);s!=swapped.end())return s->second;
 static std::unordered_map<U,int> tries;if(tries[w.key]>=20)return own; // gagal terus: jangan dicari ulang tiap frame
 B draw[0xB8];bool have=false;U key=w.key;
 for(int deep=0;key&&deep<12;deep++){
  auto r=mine(key);if(!r)r=(B*)source(store,key);if(!r)break;U n=rd<U>(r+12);B* d=rd<B*>(r+16);
  if(sane(d)&&n<256)for(U i=0;i<n;i++)if(rd<U>(d+i*0xB8)==w.from){
   B x[0xB8];if(!take(x,d+i*0xB8,sizeof x))return own;
   if(!have){memcpy(draw,x,sizeof x);have=true;break;}
   for(U o:{8,16,24,32})if(!at<Q>(draw+o))memcpy(draw+o,x+o,8);
   for(U o:{0x30,0x48,0x60,0x78,0x90,0xA8})if(!at<Q>(draw+o)&&!(o==0x48&&at<Q>(draw+0x50)))memcpy(draw+o,x+o,16);
   break;}
  key=rd<U>(r+4);
 }
 if(!have||!at<Q>(draw+8)){tries[w.key]++;return own;}
 U n=rd<U>(own+12);B* old=rd<B*>(own+16);if(n>255||(n&&!sane(old))){tries[w.key]++;return own;}
 auto fresh=(B*)_aligned_malloc(0x60+0xB8*(n+1),64);memset(fresh,0,0x60);if(!take(fresh,own,0x58)||(n&&!take(fresh+0x60+0xB8,old,0xB8*n))){_aligned_free(fresh);return own;}
 memcpy(draw,&w.to,4);memcpy(fresh+0x60,draw,0xB8);U m=n+1;B* p=fresh+0x60;memcpy(fresh+8,&m,4);memcpy(fresh+12,&m,4);memcpy(fresh+16,&p,8);
 swapped[w.key]=fresh;return fresh;
}
void* kit(void* store,U key){
 auto r=source(store,key);if(!r||store!=*(void**)(base+KitStore))return r;
 if(!swapBits(key))return r;auto w=std::lower_bound(std::begin(swaps),std::end(swaps),key,[](auto& x,U v){return x.key<v;});
 return w!=std::end(swaps)&&w->key==key?repaint(store,*w,(B*)r):r;
}
B* mine(U key){if(!kitBits(key))return nullptr;auto k=std::lower_bound(kits.begin(),kits.end(),key,[](auto& x,U v){return x.a<v;});return key&&k!=kits.end()&&k->a==key?pack+k->b:nullptr;}
void* source(void* store,U key){
 if(auto r=oldKit(store,key))return r;return store==*(void**)(base+KitStore)?mine(key):nullptr;
}
struct Hook{U rva;void* to;void** old;U move;B bytes[12];U check;};
const Hook hooks[]={
 {0x044D2510,(void*)flag<0>,(void**)&oldFlag[0],6,{0x56,0x57,0x48,0x83,0xEC,0x28,0x48,0x8B,0x3D},9},
 {0x01500390,(void*)flag<1>,(void**)&oldFlag[1],6,{0x56,0x57,0x48,0x83,0xEC,0x28,0x48,0x8B,0x3D},9},
 {0x020F4290,(void*)flag<2>,(void**)&oldFlag[2],6,{0x56,0x57,0x48,0x83,0xEC,0x28,0x48,0x8B,0x3D},9},
 {0x0375D280,(void*)text,(void**)&oldText,7,{0x56,0x57,0x53,0x48,0x83,0xEC,0x40,0x45,0x31,0xC9,0x31,0xF6},12},
 {0x03E24460,(void*)kit,(void**)&oldKit,7,{0x56,0x57,0x53,0x80,0x79,0x28,0x01},7},
 {0x014D5130,(void*)cepat::push,(void**)&cepat::old,9,{0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xEC,0x28,0x4C,0x8B,0x0A},12},
 {0x02EB6CA0,(void*)cepat::seek,(void**)&cepat::oldSeek,5,{0x56,0x57,0x66,0x85,0xD2,0x74,0x6D,0x0F,0xB7,0xD2,0xC1,0xE2},12},
 {0x00C16380,(void*)cepat::dig,(void**)&cepat::oldDig,8,{0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53},12}};
Q saved[8]{};
bool write8(Q at,Q v){DWORD o;if(at&7||!VirtualProtect((void*)at,8,PAGE_EXECUTE_READWRITE,&o))return false;InterlockedExchange64((LONG64*)at,v);VirtualProtect((void*)at,8,o,&o);FlushInstructionCache(GetCurrentProcess(),(void*)at,8);return true;}
B* near4k(Q at){ // satu halaman dalam jangkauan lompat 2 GB
 for(Q d=0x10000;d<0x70000000;d+=0x10000)for(Q p:{at-d,at+d}){if(p>at+d||p<65536)continue;if(auto r=VirtualAlloc((void*)(p&~0xFFFFull),4096,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE))return (B*)r;}
 return nullptr;
}
B* jump(B* p,const void* to){B j[14]={0xFF,0x25,0,0,0,0};memcpy(j+6,&to,8);memcpy(p,j,14);return p+14;}
bool hook(int i){
 auto& h=hooks[i];Q at=base+h.rva;if(memcmp((void*)at,h.bytes,h.check))return false;
 static B* page=nullptr;if(!page&&!(page=near4k(base)))return false;
 B* p=page+i*64;auto back=p;memcpy(p,(void*)at,h.move);jump(p+h.move,(void*)(at+h.move));B* relay=page+512+i*16;jump(relay,h.to);
 int64_t dist=int64_t(Q(relay))-int64_t(at+5);if(dist!=int32_t(dist))return false;
 *h.old=back;Q code=rd<Q>((void*)at);saved[i]=code;B n[8];memcpy(n,&code,8);n[0]=0xE9;int32_t d=dist;memcpy(n+1,&d,4);
 if(!write8(at,rd<Q>(n))){saved[i]=0;return false;}
 return true;
}
void unhook(){for(int i=0;i<8;i++)if(saved[i]){write8(base+hooks[i].rva,saved[i]);saved[i]=0;}}

void prepare(){
 known.clear();words.clear();alias.clear();spots.clear();nameText.clear();lookText.clear();
 auto spot=[&](int c,U node,U key){auto s=std::find_if(spots.begin(),spots.end(),[&](auto& s){return s.who==c&&s.node==node;});if(s==spots.end())s=spots.insert(s,{c,node,{}});s->keys.push_back(key);};
 for(auto& i:items){if(i.pack&&!packed)continue;known.push_back(i.key);nameText.push_back(joaat("wm_item_"+hex(i.key)));words.push_back({nameText.back(),i.name});lookText.push_back(joaat("wm_varian_"+hex(i.key)));words.push_back({lookText.back(),i.look});
  for(int c=0;c<2;c++)if(i.who>>c&1)spot(c,i.node,i.key);}
 for(auto& p:places)for(int c=0;c<2;c++)if(p.who>>c&1)spot(c,p.node,p.key);
 for(auto& s:spots){
  if(std::none_of(alias.begin(),alias.end(),[&](auto& a){return a.second==s.node;}))alias.push_back({baseKey(s.node),s.node});
  for(size_t p=0;p*PerTab<s.keys.size();p++){U k=tabKey(s.node,p);if(std::any_of(words.begin(),words.end(),[&](auto& w){return w.first==k;}))continue;
   std::string t=p?"Found "+std::to_string(p+1):"Found";auto w=new char[t.size()+1];memcpy(w,t.c_str(),t.size()+1);words.push_back({k,w});}
 }
 for(U k:known)knownBits.add(k);for(auto& w:words)wordBits.add(w.first);for(auto& w:alias)wordBits.add(w.first);std::sort(known.begin(),known.end());std::sort(words.begin(),words.end());std::sort(alias.begin(),alias.end());
}
bool step(){ // satu putaran; true kalau semuanya sudah terpasang
 bool ok=true;for(auto& t:tables)if(!present(t)&&!put(t)&&t.must)ok=false;
 if(ok&&!ready){ready=true;log("FOUND %d barang siap",int(known.size()));}
 int all=spots.size(),s=ok?sections(true):-1;if(s==all&&!section){section=true;log("FOUND tab di %d kategori siap",all);}
 static int turns=0;if(ok&&turns++%5==0)paint();return ok&&s==all;
}
bool counts(U* c){bool ok=true;for(size_t i=0;i<std::size(tables);i++){Head h=head(tables[i]);c[i]=h.count;if(tables[i].must&&h.count<1000)ok=false;}return ok;}
void run(){
 U a[5]{},b[5]{};int steady=0;
 while(!stop&&steady<5){Sleep(10);bool ok=counts(b);steady=ok&&!memcmp(a,b,sizeof a)?steady+1:0;memcpy(a,b,sizeof a);}
 Q begin=GetTickCount64();while(!stop){bool ok=step();for(int i=0;i<(ok&&GetTickCount64()-begin>60000?50:2)&&!stop;i++)Sleep(10);}
}
void start(Q image){
 base=image;for(auto& w:swaps)swapBits.add(w.key);packed=!skipPack&&loadPack()&&hook(4);prepare();named=hook(3);log("WARDROBE pencarian cepat %s",(cepat::image=base,hook(5)&&hook(6)&&hook(7))?"siap":"sebagian tidak cocok, pakai cara game");log("FOUND kit paket NPC: %d %s",int(kits.size()),packed?"siap":"tidak bisa dipasang, barangnya dilewati");
 bool open=hook(0)&&hook(1)&&hook(2);
 log("FOUND teks %s, status terbuka %s",named?"siap":"tidak cocok, pakai nama barang contoh",open?"siap":"tidak cocok");
 if(!open){unhook();named=false;log("FOUND dimatikan");return;}

 worker=std::thread(run);
}
void finish(){stop=true;if(worker.joinable())worker.join();unhook();
 if(colorOld){B* t=rd<B*>((void*)(base+ColorTable));if(sane(t)&&rd<B*>(t+8)==colorNew){*(volatile U*)t=colorSize;std::atomic_thread_fence(std::memory_order_release);*(B* volatile*)(t+8)=colorOld;*(volatile U*)(t+4)=colorCount;}}}
}
