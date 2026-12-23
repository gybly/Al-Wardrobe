#define NOMINMAX
#include <map>
#include <windows.h>
#include <vise.h>
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <future>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include "game_add.h"
#include "found.h"
#include "pools.h"
#include "tempat.h"
#include "ukur.h"
#include "pad.h"
#include "logo.inc"
#include "health.h"
constexpr const char *ModName="AL-WARDROBE",*ModSub="Wardrobe Unlocker",*ModVersion="0.9.9"; // nama mod: ganti di sini saja
using U=uint32_t;using Q=uint64_t;using S=std::string;
struct Sub{const char *tab,*name;bool bulk;};
struct Product{U key;uint8_t sub,who,src;const char *name,*look;}; // src: urutan sources di bawah
#include "catalog.inc"
constexpr int Count=std::size(shop),SubCount=std::size(subs),Visible=8,Shop=0,Cut=4,Npc=5,Bad=6; // Bad: barang NPC yang nggak kelihatan di badan atau kembar persis
bool english=false;
// tema: kaca atas, kaca tengah, kaca bawah, lalu gradasi pilihan (kiri, tengah, kanan). light: teks gelap
struct Color{float r,g,b;};
struct Theme{const char* name;Color top,glass,low,a,m,b;float alpha;bool light;};
constexpr Theme themes[]={
 {"Vice City",{.36f,.13f,.52f},{.15f,.06f,.21f},{.86f,.30f,.38f},{1,.62f,.26f},{1,.29f,.55f},{.60f,.27f,.93f},.76f,false},
 {"Ocean Drive",{.02f,.42f,.52f},{.03f,.13f,.22f},{.80f,.25f,.55f},{.10f,.80f,.82f},{.42f,.56f,.92f},{1,.36f,.66f},.76f,false},
 {"Leonida Sunset",{.80f,.30f,.16f},{.22f,.07f,.09f},{.55f,.12f,.36f},{1,.72f,.22f},{1,.44f,.22f},{.91f,.18f,.42f},.78f,false},
 {"Neon Night",{.20f,.15f,.34f},{.11f,.075f,.19f},{.11f,.075f,.19f},{.545f,.36f,1},{.77f,.37f,.83f},{1,.373f,.659f},.78f,false},
 {"Konz White",{1,1,1},{.93f,.93f,.95f},{.86f,.86f,.90f},{.07f,.07f,.08f},{.07f,.07f,.08f},{.07f,.07f,.08f},.86f,true}};
constexpr int ThemeCount=std::size(themes);int theme=0;
const char* tr(const char* id,const char* en){return english?en:id;}
const char* source(int i){static const char* n[][2]={{"Toko","Shop"},{"Hadiah / progres","Reward / progress"},{"Nggak dijual","Not sold"},{"Cerita","Story"},{"Terkunci di game","Locked by the game"},{"NPC","NPC"},{"NPC","NPC"}};return n[i][english];}
struct Guid{Q a=0,b=0;bool operator==(const Guid&)const=default;explicit operator bool()const{return a||b;}};
struct alignas(16) Row{
 unsigned char data[128]{};
 template<class T> T at(int i)const{T t;memcpy(&t,data+i,sizeof t);return t;}
 Guid id()const{return at<Guid>(0);} Guid parent()const{return at<Guid>(20);}
 U key()const{return at<U>(16);} U count()const{return at<U>(56);}
};
struct Fail{const char *id,*en;};
const vise_host_api_v1* api;
S logPath="manager.log",setPath="konz.ini",modPath="found-dimiliki.txt"/* barang yang di-unlock mod ini, per tokoh */,saveDir,backupBase,backupRoot;
void places_(const tempat::Tree& t){
 S h=tempat::text(t.home)+"/";logPath=h+"manager.log";setPath=h+"konz.ini";modPath=h+"found-dimiliki.txt";backupRoot=h+"backup";backupBase=backupRoot+"/save-";saveDir=t.profile.empty()?S():tempat::text(t.profile/"saves");
 found::packPath=h+"paket.bin";ukur::path=h+"patah.log";health::sessionFile=h+"sesi.txt";health::launcherLog=tempat::text(t.game/"logs"/"launcher.log");health::crashLog=t.profile.empty()?S():tempat::text(t.profile/"crashes.log");health::self=t.asi.filename().string();
}
// diganti di tes
bool(*hasRoom)(const Q*,const Q*,U)=add::room;
int(*sendItems)(const Q*,const Q*,const U*,int)=add::commit;
bool(*registered)(U)=found::ours; // barang paket NPC tidak terdaftar kalau paket.bin tidak ada
bool(*foundReady)()=[]{return found::ready.load();};

void note(const char* f,...){static FILE* fp=fopen(logPath.c_str(),"a");if(fp){fprintf(fp,"%llu ",GetTickCount64());va_list v;va_start(v,f);vfprintf(fp,f,v);va_end(v);fputc('\n',fp);fflush(fp);}} // tetap terbuka: membuka file tiap baris bikin game tersendat
S fmt(const char* f,...){char b[400];va_list v;va_start(v,f);vsnprintf(b,sizeof b,f,v);va_end(v);return b;}

// ---- inventaris (cara baca dan hapus dari WardrobeReset 0.3, sudah terbukti di game)
Q call(Q hash,std::initializer_list<Q> args,Q* high=nullptr){
 vise_native_ctx_v1 c{};c.size=sizeof c;c.arg_count=args.size();std::copy(args.begin(),args.end(),c.args);
 if(api->invoke_native(api->ctx,hash,&c)!=VISE_OK)throw Fail{"Native VISE gagal","VISE call failed"};
 if(high)*high=c.returns[1];
 return c.returns[0];
}
struct Owner{U inv=0,model=0;Guid bag;Q ped[2]{};bool operator==(const Owner& o)const{return inv==o.inv&&model==o.model&&bag==o.bag;}};
bool readRow(U inv,Guid g,Row& r){alignas(16) Q b[4]={g.a,g.b};return (call(0x3B546F7668FF1710,{inv,Q(b),Q(&r),0})&255)&&r.id()==g;}
Owner owner(){
 Q hi=0,lo=call(0x6471F11FF69D8A77,{},&hi);
 if(!(lo|hi))throw Fail{"Tokoh belum siap","Character not ready"};
 U m=call(0x6DEF2C9A2589560C,{lo,hi}),body=m==0x1545B75D?0x28B9713F:m==0x3F959856?0xF31883A7:0;
 if(!body)throw Fail{"Pakai Jason atau Lucia asli","Play as Jason or Lucia"};
 U inv=call(0x5C09919CEC2DCB5D,{lo,hi});alignas(16) Q z[4]{},g[4]{};
 if(!inv||inv==~0u||!(call(0xE7A37576779202C1,{inv,Q(z),body,0xA1212100,Q(g)})&255))throw Fail{"Wardrobe tidak ditemukan","Wardrobe not found"};
 Row b,w;
 if(!readRow(inv,{g[0],g[1]},b)||b.key()!=body||!b.parent()||!readRow(inv,b.parent(),w)||w.key()!=0x350BCC77||w.at<U>(36)!=0x3DABBFA7||w.count()>16384)throw Fail{"Wardrobe tidak valid","Wardrobe not valid"};
 return {inv,m,w.id(),{lo,hi}};
}
constexpr Q useTag=0x5C1D1191FBC36CF7ull;
bool tagged(Q t){Q tag=0;SIZE_T n=0;return t>=65536&&t<=0x7ffffffff000ull&&!(t&7)&&ReadProcessMemory(GetCurrentProcess(),(void*)(t+16),&tag,8,&n)&&n==8&&tag==useTag;}
// Jenis catatan transaksi milik script game. Letaknya di kelipatan 1 MB + 0xCABE0 (35 sesi, build 1.0.2.1), tandanya diperiksa sebelum dipakai.
// Tidak ketemu: 0, lalu barang dibuang lewat nomor uniknya.
Q useType(){
 static Q known=0;if(tagged(known))return known;known=0;MEMORY_BASIC_INFORMATION m;
 for(Q a=0x10000;a<0x7FFFFFFF0000ull&&VirtualQuery((void*)a,&m,sizeof m);a=Q(m.BaseAddress)+m.RegionSize){
  if(m.State!=MEM_COMMIT||(m.Protect&0xFF)!=PAGE_READWRITE&&(m.Protect&0xFF)!=PAGE_EXECUTE_READWRITE||m.Protect&PAGE_GUARD)continue;
  Q b=Q(m.BaseAddress),e=b+m.RegionSize;for(Q p=(b&~0xFFFFFull)+0xCABE0;p+24<=e;p+=0x100000)if(p>=b&&tagged(p))return known=p;}
 return 0;
}
Q lastBackup=0;std::future<S> saving; // hasil: kosong kalau berhasil
bool needBackup(Q now,bool force){return force||!lastBackup||now-lastBackup>=600000;}
S backup(){ // jalan di thread sendiri: menyalin file di frame game bikin tersendat
 SYSTEMTIME t;GetLocalTime(&t);S to=backupBase+fmt("%04d%02d%02d-%02d%02d%02d",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
 std::error_code e;if(saveDir.empty())return "folder save tidak ketemu";if(!backupRoot.empty())std::filesystem::create_directories(backupRoot,e);std::filesystem::copy(saveDir,to,std::filesystem::copy_options::recursive|std::filesystem::copy_options::overwrite_existing,e);
 if(e)return e.message();
 if(!backupRoot.empty())tempat::prune(backupRoot);
 note("SAVE dicadangkan ke %s",to.c_str());return "";
}

// ---- keadaan
struct Have{Guid id;bool worn,simple;int copies;};
std::unordered_map<U,Have> own,reading;std::unordered_set<U> byMod; // reading: hasil baca yang belum selesai
enum Job{Idle,Scan,Save,Filter,Commit,Settle,LockSend,LockCheck} job=Idle,after=Idle;
Owner who;bool ready=false,stale=true,dirty=true,report=false,second=false,tally=true;
U total=0,rowAt=0;size_t at=0;int noRoom=0,retry=0,sent=0,locked=0,skipped=0;
Q nextTime=0,deadline=0,kind=0,msgUntil=0;
std::vector<int> todo,sending;std::vector<U> fits; // sending: indeks barang di fits
S msg;
enum Kind{Home,Tab,SubPage,Find,Ask,Warn,Setup,Pick,Group,Choose,Work,Folder};bool warnOn=true,picked=false; // picked: bahasa sudah pernah dipilih
struct Page{Kind k;int arg=0,at=0;};
std::vector<Page> st{{Home}};
S find,askTitle,askText;std::vector<int> askList,lost;bool askLock=false,lockMode=false;
// tab asal barang di dalam kategori. 0 = semua
enum Origin{All,FromShop,FromNpc,FromGift,FromStory,Other,Origins};int origin=All;
std::vector<int> choice[Origins];bool ticked[Origins];
std::vector<S> plain;std::vector<const char*> tabs;int first[SubCount+1];
enum Act{None,GoFind,Bulk,GoTab,GoSub,One,Yes,No,Restore,Lang,Look,WarnSet,WarnOff,GoSetup,Speak,Repair,GoGroup,Tick,Run,GoWork,Hide,Stop,GoFolder,Shrink};
struct Line{S label,value;int color=0;Act act=None;int arg=0;S desc;float part=-1;S other,note;int check=-1;}; // check: kotak centang, -1 tidak ada. other: sisi "Lock" baris geser. note: warna atau varian, baris kecil di bawah nama
std::vector<Line> lines;S title;
// kemajuan unlock / lock yang sedang atau terakhir jalan
struct Progress{bool lock=false,run=false,halted=false;int all=0,ok=0,fail=0;Q start=0,until=0;std::vector<int> failed;} prog;U base=0;
struct View{Progress prog;int theme=0;bool open=false,box=false,lock=false;int tone=0,tab=0;std::vector<std::pair<S,int>> tabs;S title,crumb,count,desc,who,find;std::vector<Line> rows;int sel=0;float from=0,size=1;Q until=0;S body,toast;} view; // toast: pesan yang tetap muncul saat menu ditutup. tone: 1 berhasil, 2 gagal
struct Card{std::vector<std::pair<int,S>> rows;Q until=0;} card; // notifikasi setelah game siap. warna: 0 biasa, 1 aman, 2 perhatian
std::mutex viewLock,keyLock;std::deque<int> keys;
std::atomic<bool> isOpen{false};std::atomic<Q> lastTick{0};
constexpr int PadBack=0x1001,PadL=0x1002,PadR=0x1003,PadX=0x1004;

int tone=0;S toast;
void say(const S& s,int t=0){msg=toast=s;tone=t;msgUntil=GetTickCount64()+9000;dirty=true;note("%s",s.c_str());}
S norm(const char* s){
 S o;for(auto p=(const unsigned char*)s;*p;p++){
  if(*p==0xC3&&p[1]){unsigned c=*++p&0x5F|0x80;o+=c>=0x80&&c<=0x85?'a':c>=0x88&&c<=0x8B?'e':c>=0x8C&&c<=0x8F?'i':c==0x91?'n':c>=0x92&&c<=0x96?'o':c>=0x99&&c<=0x9C?'u':' ';}
  else if(isalnum(*p)&&*p<128)o+=char(tolower(*p));else if(*p<128&&!o.empty()&&o.back()!=' ')o+=' ';
 }
 return o;
}
int bit(){return who.model==0x1545B75D?1:2;}
const char* name(){return !ready?"...":bit()==1?"Jason":"Lucia";}
bool isNpc(int i){return shop[i].src==Npc;}
bool has(int i){return own.count(shop[i].key);}
bool mine(int i){return shop[i].who&bit()&&(shop[i].src!=Bad||has(i))&&(!isNpc(i)||!foundReady()||registered(shop[i].key)||has(i));} // barang yang datanya tidak terpasang (tanpa paket.bin) tidak ditampilkan
S full(int i){return *shop[i].look?S(shop[i].name)+", "+shop[i].look:S(shop[i].name);}
int from(int i){static constexpr int o[]={FromShop,FromGift,Other,FromStory,Other,FromNpc,FromNpc};return o[shop[i].src];}
const char* originName(int o){return o==All?tr("Semua","All"):o==FromShop?tr("Toko","Shop"):o==FromNpc?"Found":o==FromGift?tr("Hadiah","Reward"):o==FromStory?tr("Cerita","Story"):tr("Lainnya","Other");}
bool can(int i){return mine(i)&&!has(i)&&shop[i].src!=Cut&&shop[i].src!=Bad&&(isNpc(i)||subs[shop[i].sub].bulk);}
bool outfit(int i){return !strcmp(subs[shop[i].sub].tab,"Outfits");}
// Lock = hilang dari wardrobe, harus beli lagi. Barang yang nggak dijual cuma ikut kalau mod ini yang memasukkannya.
bool lockable(int i){auto h=own.find(shop[i].key);return h!=own.end()&&mine(i)&&!h->second.worn&&h->second.simple&&!outfit(i)&&(shop[i].src==Shop||shop[i].src==Bad||byMod.count(shop[i].key));}
struct Sum{int all=0,own=0,can=0,lock=0;void operator+=(const Sum& o){all+=o.all;own+=o.own;can+=o.can;lock+=o.lock;}} sums[SubCount][Origins];
std::vector<int> broken,extra; // extra: barang yang dimasukkan mod ini, bukan yang dibeli atau ditemukan sendiri
void count(){broken.clear();extra.clear();for(auto& s:sums)for(auto& o:s)o={};for(int i=0;i<Count;i++)if(mine(i)){Sum x{1,has(i),can(i),lockable(i)};sums[shop[i].sub][All]+=x;sums[shop[i].sub][from(i)]+=x;if(shop[i].src==Bad&&lockable(i))broken.push_back(i);if(byMod.count(shop[i].key)&&lockable(i))extra.push_back(i);}tally=false;}
bool same(int a,int b){return shop[a].sub==shop[b].sub&&!strcmp(shop[a].name,shop[b].name);}
constexpr int Variants=1000,Folders=-1000;
// section bersaudara: "Jackets > Blazers" dan "Jackets > Denim" satu folder
size_t folder(int s){auto p=strstr(subs[s].name," > ");return p?p-subs[s].name:0;}
S folderName(int s){return S(subs[s].name,folder(s)?folder(s):strlen(subs[s].name));}
const char* leafName(int s){return folder(s)?subs[s].name+folder(s)+3:subs[s].name;}
bool kin(int a,int b){return !strcmp(subs[a].tab,subs[b].tab)&&folderName(a)==folderName(b);}
// lingkup aksi massal: -1 semua, -2-t satu tab, 0.. satu kategori, Variants+i satu nama dengan semua variannya (dua terakhir ikut tab asal yang terbuka)
bool inScope(int i,int scope){
 if(scope==-1)return true;if(scope<=Folders)return kin(shop[i].sub,Folders-scope);if(scope<0)return !strcmp(subs[shop[i].sub].tab,tabs[-2-scope]);
 return (scope>=Variants?same(i,scope-Variants):shop[i].sub==scope)&&(origin==All||from(i)==origin);
}
Sum groupSum(int i,int o){Sum c;for(int k=i;k<Count&&same(k,i);k++)if(mine(k)&&(o==All||from(k)==o))c+=Sum{1,has(k),can(k),lockable(k)};return c;}
Sum pageSum(const Page& p,int o){return p.k==Group?groupSum(p.arg,o):sums[p.arg][o];}
Sum scopeSum(int scope){if(scope>=Variants)return groupSum(scope-Variants,origin);if(scope>=0)return sums[scope][origin];Sum c;for(int s=0;s<SubCount;s++)if(scope==-1||(scope<=Folders?kin(s,Folders-scope):!strcmp(subs[s].tab,tabs[-2-scope])))c+=sums[s][All];return c;}
Line bulkLine(int scope){
 auto c=scopeSum(scope);Line l{fmt(tr("Unlock semua %d","Unlock all %d"),c.can),"",0,Bulk,scope,"",-1,fmt(tr("Lock semua %d","Lock all %d"),c.lock)};
 l.desc=lockMode?tr("Harus dibeli lagi di toko. Enter = pilih dulu asal barangnya. Kiri = balik ke Unlock.","They must be bought again. Enter = choose the sources first. Left = back to Unlock."):
  tr("Enter = pilih dulu asal barangnya. Kanan = ganti ke Lock semua.","Enter = choose the sources first. Right = switch to Lock all.");
 return l;
}
Line sumLine(const S& label,Sum c,Act a,int arg){return {label,fmt("%d / %d",c.own,c.all),0,a,arg,fmt(tr("%d dari %d barang sudah kebuka.","%d of %d items unlocked."),c.own,c.all),c.all?float(c.own)/c.all:0};}
Line itemLine(int i){
 auto h=own.find(shop[i].key);bool o=h!=own.end(),w=o&&h->second.worn,bad=shop[i].src==Bad;
 Line l{shop[i].name,bad?tr("Rusak","Broken"):w?tr("Dipakai","Worn"):o?tr("Punya","Owned"):tr("Belum","Locked"),w||bad?2:o?1:0,One,i};l.note=shop[i].look;return l;
}
S itemDesc(int i){auto& s=subs[shop[i].sub];return shop[i].src==Bad?tr("Rusak atau kembar dengan barang lain. Enter = lock.","Broken, or the same as another item. Enter = lock."):fmt(tr("%s > %s. Asal: %s. Enter = %s.","%s > %s. Source: %s. Enter = %s."),s.tab,s.name,source(shop[i].src),has(i)?"lock":"unlock");}
void build(){
 if(tally)count();
 lines.clear();auto& p=st.back();
 if(p.k==Home){
  title=tr("Menu utama","Main menu");
  if(prog.all>1)lines.push_back({prog.run?tr("Proses jalan","Working"):tr("Hasil terakhir","Last result"),fmt("%d / %d",prog.ok,prog.all),prog.fail?2:1,GoWork,0,fmt(tr("Berhasil %d, gagal %d. Enter = detail.","%d done, %d failed. Enter = details."),prog.ok,prog.fail),float(prog.ok+prog.fail)/prog.all});
  lines.push_back({tr("Cari barang","Search items"),">",0,GoFind,0,tr("Ketik nama barang, lalu lock atau unlock.","Type an item's name, then lock or unlock it.")});
  lines.push_back(bulkLine(-1));
  if(!lost.empty())lines.push_back({tr("Pulihkan barang Found","Restore Found items"),fmt("%d",int(lost.size())),2,Restore,0,tr("Barang NPC yang pernah di-unlock tapi hilang dari wardrobe.","NPC items you unlocked that are missing from the wardrobe.")});
  if(!broken.empty())lines.push_back({tr("Buang baju rusak dan kembar","Remove broken and duplicate clothes"),fmt("%d",int(broken.size())),2,Repair,0,tr("Baju NPC yang nggak kelihatan di badan, atau sama persis dengan barang lain.","NPC clothes that don't show on the body, or look exactly like another item.")});
  if(!extra.empty())lines.push_back({tr("Keluarkan barang dari mod","Take out the mod's items"),fmt("%d",int(extra.size())),2,Shrink,0,tr("Cuma yang dimasukkan mod ini. Barang yang lu beli atau temukan sendiri, dan yang lagi dipakai, tetap ada.","Only what this mod added. What you bought or found yourself, and what you are wearing, stays.")});
  for(int t=0;t<int(tabs.size());t++){Sum c;for(int s=0;s<SubCount;s++)if(!strcmp(subs[s].tab,tabs[t]))c+=sums[s][All];lines.push_back(sumLine(tabs[t],c,GoTab,t));}
  lines.push_back({tr("Personalisasi","Personalize"),">",0,GoSetup,0,tr("Tema, bahasa, dan peringatan misi.","Theme, language, and the mission warning.")});
 }else if(p.k==Tab){
  title=tabs[p.arg];lines.push_back(bulkLine(-2-p.arg));
  for(int s=0,n;s<SubCount;s+=n){
   Sum c;int seen=0,only=s;for(n=0;s+n<SubCount&&kin(s+n,s);n++)if(sums[s+n][All].all){c+=sums[s+n][All];seen++;only=s+n;}
   if(title==subs[s].tab&&seen)lines.push_back(sumLine(folderName(s),c,seen>1?GoFolder:GoSub,seen>1?s:only));
  }
 }else if(p.k==Folder){
  title=folderName(p.arg);lines.push_back(bulkLine(Folders-p.arg));
  for(int s=0;s<SubCount;s++)if(kin(s,p.arg)&&sums[s][All].all)lines.push_back(sumLine(leafName(s),sums[s][All],GoSub,s));
 }else if(p.k==SubPage){
  title=leafName(p.arg);if(!sums[p.arg][origin].all)origin=All;
  lines.push_back(bulkLine(p.arg));
  for(int i=first[p.arg],n;i<first[p.arg+1];i+=n){ // nama yang sama jadi satu baris
   for(n=1;i+n<Count&&same(i+n,i);n++);
   auto c=groupSum(i,origin);if(!c.all)continue;
   if(c.all==1){for(int k=i;k<i+n;k++)if(mine(k)&&inScope(k,p.arg))lines.push_back(itemLine(k));continue;}
   auto l=sumLine(shop[i].name,c,GoGroup,i);l.note=fmt(tr("%d varian","%d variants"),c.all);l.color=c.own==c.all?1:0;lines.push_back(l);
  }
 }else if(p.k==Group){
  title=shop[p.arg].name;if(!groupSum(p.arg,origin).all)origin=All;
  lines.push_back(bulkLine(Variants+p.arg));
  for(int i=p.arg;i<Count&&same(i,p.arg);i++)if(mine(i)&&inScope(i,Variants+p.arg)){auto l=itemLine(i);if(!l.note.empty())l.label=l.note;l.note=originName(from(i));lines.push_back(l);}
 }else if(p.k==Choose){
  title=lockMode?tr("Lock yang mana?","Lock which ones?"):tr("Unlock yang mana?","Unlock which ones?");int n=0;
  for(int o=1;o<Origins;o++)if(int c=choice[o].size()){
   Line l{originName(o),fmt("%d",c),0,Tick,o};l.check=ticked[o];if(ticked[o])n+=c;
   l.desc=o==FromNpc?lockMode?tr("Barang NPC. Bisa di-unlock lagi dari mod ini.","NPC items. This mod can unlock them again."):tr("Barang NPC. Hilang dari save kalau mod ini dihapus.","NPC items. They leave the save if you remove this mod."):
    o==FromShop?lockMode?tr("Harus dibeli lagi di toko, termasuk yang dulu lu beli sendiri.","They must be bought again, even ones you paid for."):tr("Barang yang dijual di toko.","Items sold in shops."):
    lockMode?tr("Nggak dijual di toko. Cuma yang pernah di-unlock mod ini.","Not sold in shops. Only the ones this mod unlocked."):tr("Barang resmi yang nggak dijual di toko.","Official items that shops don't sell.");
   lines.push_back(l);
  }
  lines.push_back({fmt(lockMode?tr("Jalankan: lock %d item","Run: lock %d items"):tr("Jalankan: unlock %d item","Run: unlock %d items"),n),"",0,Run,n,n?fmt(tr("Sekitar %d detik. Tetap jalan walau menu ditutup.","About %d seconds. It keeps going when the menu is closed."),lockMode?n/9+2:n*6/250+3):S(tr("Centang dulu minimal satu.","Tick at least one first."))});
 }else if(p.k==Work){
  title=prog.run?tr("Proses jalan","Working"):tr("Hasil terakhir","Last result");
  if(prog.run){lines.push_back({tr("Tutup menu, tetap jalan","Close the menu, keep going"),"",0,Hide,0,tr("Kemajuannya muncul kecil di kanan bawah.","Progress shows in a small card at the bottom right.")});lines.push_back({tr("Hentikan sekarang","Stop now"),"",2,Stop,0,tr("Yang sudah selesai tetap tersimpan.","Finished items stay as they are.")});}
  else lines.push_back({tr("Oke","OK"),"",0,No,0,tr("Jangan lupa save game.","Remember to save the game.")});
 }else if(p.k==Find){
  title=tr("Cari barang","Search items");std::vector<S> w;S q=norm(find.c_str());for(size_t a=0;a<q.size();){size_t e=q.find(' ',a);if(e==S::npos)e=q.size();if(e>a)w.push_back(q.substr(a,e-a));a=e+1;}
  if(!w.empty())for(int i=0;i<Count;i++)if(mine(i)&&std::all_of(w.begin(),w.end(),[&](auto& x){return plain[i].find(x)!=S::npos;}))lines.push_back(itemLine(i));
  if(lines.empty())lines.push_back({w.empty()?tr("Ketik dulu nama barangnya","Type an item's name"):tr("Nggak ada yang cocok","Nothing matches"),"",0,None,0,tr("Contoh: shodi hoodie. Ngetiknya pakai keyboard.","Example: shodi hoodie. Typing needs the keyboard.")});
 }else if(p.k==Setup){
  title=tr("Personalisasi","Personalize");
  lines.push_back({tr("Tema","Theme"),S("< ")+themes[theme].name+" >",0,Look,0,tr("Kiri atau kanan buat ganti warna menu.","Left or right changes the menu colors.")});
  lines.push_back({tr("Peringatan misi beli baju","Clothes mission warning"),S("< ")+(warnOn?tr("Nyala","On"):tr("Mati","Off"))+" >",0,WarnSet,0,tr("Muncul sekali tiap habis buka game, pas menu ini dibuka.","Shown once per game start, when this menu opens.")});
  lines.push_back({"Bahasa / Language",S("< ")+tr("Indonesia","English")+" >",0,Lang,0,tr("Kiri atau kanan buat ganti bahasa.","Left or right changes the language.")});
 }else if(p.k==Pick){
  title="Bahasa / Language";lines.push_back({"Bahasa Indonesia","",0,Speak,0,"Enter / X = pilih"});lines.push_back({"English","",0,Speak,1,"Enter / X = choose"});
 }else if(p.k==Warn){
  title=tr("Sebelum mulai","Before you start");
  lines.push_back({tr("Ngerti, buka menu","Got it, open the menu"),"",0,No,0,""});lines.push_back({tr("Cari barang sekarang","Search an item now"),"",0,GoFind,0,""});lines.push_back({tr("Jangan ingetin lagi","Don't remind me again"),"",0,WarnOff,0,""});
  for(auto& l:lines)l.desc=tr("Peringatan ini bisa dinyalain atau dimatiin dari Personalisasi.","You can switch this warning on or off under Personalize.");
 }else{title=askTitle;lines.push_back({tr("Ya, lanjut","Yes, go on"),"",0,Yes,0,askText});lines.push_back({tr("Batal","Cancel"),"",0,No,0,askText});}
 p.at=std::clamp(p.at,0,int(lines.size())-1);
}
void publish(){
 build();auto& p=st.back();int n=lines.size(),top=std::max(0,std::min(p.at-Visible/2,n-Visible));
 View v;v.open=isOpen;v.title=title;v.count=fmt("%d / %d",p.at+1,n);v.who=name();v.sel=p.at-top;v.until=msgUntil;v.lock=lockMode;v.theme=theme;v.toast=toast;
 if(p.k==SubPage||p.k==Group){for(int o=0;o<Origins;o++)if(int c=pageSum(p,o).all){if(o==origin)v.tab=v.tabs.size();v.tabs.push_back({originName(o),c});}if(v.tabs.size()<3)v.tabs.clear();}
 v.box=p.k==Find;v.find=find;v.from=float(top)/n;v.size=std::min(1.f,float(Visible)/n);
 for(auto& x:st)v.crumb+=(v.crumb.empty()?"":" > ")+S(x.k==Home?"Home":x.k==Tab?tabs[x.arg]:x.k==SubPage?S(leafName(x.arg)):x.k==Folder?folderName(x.arg):x.k==Find?tr("Cari","Search"):x.k==Warn?tr("Peringatan","Warning"):x.k==Setup?tr("Personalisasi","Personalize"):x.k==Pick?"Language":x.k==Group?shop[x.arg].name:x.k==Choose?tr("Pilih","Choose"):x.k==Work?tr("Proses","Progress"):tr("Konfirmasi","Confirm"));
 if(p.k==Warn)v.body=tr("Ada misi yang nyuruh beli baju? Kalau bajunya udah lu unlock, misinya bisa macet karena barangnya udah lu punya. Cari nama bajunya di sini, lock, terus beli lagi di toko.","Does a mission ask you to buy clothes? If you already unlocked them, it can get stuck because you own them. Search the item here, lock it, then buy it again in the shop.");
 if(p.k==Pick)v.body="Pilih bahasa menu ini. Bisa diganti kapan aja dari Personalisasi. / Choose the menu language. You can change it later under Personalize.";
 if(p.k==Work){
  v.body=fmt(tr("%s: %d dari %d. Berhasil %d, gagal %d","%s: %d of %d. %d done, %d failed"),prog.lock?"Lock":"Unlock",prog.ok+prog.fail,prog.all,prog.ok,prog.fail)+(prog.halted?fmt(tr(", belum dikerjain %d",", %d not started"),prog.all-prog.ok-prog.fail):"")+".";
  if(!prog.failed.empty()){v.body+=tr(" Yang gagal: "," Failed: ");for(size_t i=0;i<prog.failed.size()&&i<3;i++)v.body+=(i?"; ":"")+full(prog.failed[i]);if(prog.failed.size()>3)v.body+=fmt(tr("; dan %d lagi","; and %d more"),int(prog.failed.size())-3);v.body+=".";}
 }
 v.prog=prog;v.prog.failed.clear();
 auto& l=lines[p.at];v.tone=msg.empty()?0:tone;v.desc=!msg.empty()?msg:l.act==One?itemDesc(l.arg):l.desc;
 for(int i=top;i<std::min(n,top+Visible);i++)v.rows.push_back(lines[i]);
 std::lock_guard<std::mutex> g(viewLock);view=std::move(v);dirty=false;
}

// ---- pengaturan dan catatan barang dari mod
void settings(bool save){
 if(save){if(auto f=fopen(setPath.c_str(),"w")){fprintf(f,"language=%s\ntheme=%s\nmission_warning=%d\n",english?"en":"id",themes[theme].name,warnOn);fclose(f);}}
 else if(auto f=fopen(setPath.c_str(),"r")){char b[60]{};while(fgets(b,sizeof b,f)){if(!strncmp(b,"language=",9)){picked=true;english=!strncmp(b+9,"en",2);}if(!strncmp(b,"mission_warning=",16))warnOn=b[16]!='0';if(!strncmp(b,"theme=",6))for(int i=0;i<ThemeCount;i++)if(!strncmp(b+6,themes[i].name,strlen(themes[i].name)))theme=i;}fclose(f);}
}
std::vector<std::pair<int,U>>& kept(){static std::vector<std::pair<int,U>> all;static bool read=false;if(!read){read=true;if(auto f=fopen(modPath.c_str(),"r")){int w;U k;while(fscanf(f,"%d %x",&w,&k)==2)all.push_back({w,k});fclose(f);}}return all;}
void grant(){std::vector<U> v;for(auto& e:kept())v.push_back(e.second);found::allow(std::move(v));}
// add: barang yang barusan di-unlock mod. Barang NPC yang tercatat tapi hilang (game membuangnya saat save dibuka) bisa dipulihkan.
void remember(const std::vector<int>& add={},const std::vector<int>& drop={}){
 auto& all=kept();
 bool changed=false;int b=bit();std::unordered_set<U> gone;byMod.clear();lost.clear();
 for(int i:drop)gone.insert(shop[i].key);
 if(std::erase_if(all,[&](auto& e){return e.first==b&&gone.count(e.second);}))changed=true;
 for(auto& e:all)if(e.first==b)byMod.insert(e.second);
 auto put=[&](U k){if(byMod.insert(k).second){all.push_back({b,k});changed=true;}};
 for(int i:add)if(has(i))put(shop[i].key);
 for(int i=0;i<Count;i++)if(isNpc(i)&&mine(i)){if(has(i))put(shop[i].key);else if(byMod.count(shop[i].key))lost.push_back(i);}
 if(changed)grant();
 if(changed)if(auto f=fopen(modPath.c_str(),"w")){for(auto& [w,k]:all)fprintf(f,"%d %08X\n",w,k);fclose(f);}
 tally=dirty=true;
}

// ---- kerja per tick. Pekerjaan panjang dibatasi beberapa milidetik per frame supaya game nggak patah-patah.
struct Budget{LARGE_INTEGER a,f;Budget(){QueryPerformanceFrequency(&f);QueryPerformanceCounter(&a);}bool left(){LARGE_INTEGER n;QueryPerformanceCounter(&n);return (n.QuadPart-a.QuadPart)*1000<4*f.QuadPart;}};
// Tempatnya dibaca langsung dari game (pools.h). Di atas 5.700 belum pernah masuk save, jadi naiknya bertahap:
// 8.000 dulu, lalu setiap save yang terbukti kebuka lagi dengan isi N boleh ditambah Step.
S fullText;U Roomy=8000;constexpr U Step=2500,Spare=200;std::map<U,U> loaded;int later=0,stuck=0;size_t firm=0;U before=0;bool full_up=false,tight=false;
int64_t(*poolRoom)()=[]()->int64_t{return -1;};
U roomFor(){auto l=loaded.find(who.model);U step=std::max(Roomy,l==loaded.end()?0:l->second+Step);int64_t free=poolRoom();
 U real=total+U(std::max<int64_t>(0,(free<0?5700-int64_t(total):free)-Spare));tight=real<=step;return std::min(step,real);}
void beginScan(){
 Owner o=owner();if(o!=who)own.clear();who=o;Row w;if(!readRow(who.inv,who.bag,w))throw Fail{"Wardrobe tidak terbaca","Wardrobe not readable"};
 total=w.count();loaded.try_emplace(who.model,total);rowAt=0;reading.clear();job=Scan;ready=true;stale=false;tally=dirty=true;
}
void ask(const S& t,const S& x,std::vector<int> v,bool lock){askTitle=t;askText=x;askList=std::move(v);askLock=lock;st.push_back({Ask});}
void begin(std::vector<int> v,bool lock,Q now){
 for(int i:v)if(!lock&&isNpc(i)&&!foundReady())throw Fail{"Barang Found belum siap, lihat manager.log","Found items are not ready, see manager.log"};
 if(!lock)std::erase_if(v,[](int i){return isNpc(i)&&!registered(shop[i].key);});if(v.empty())throw Fail{"Barang ini butuh paket.bin, lihat manager.log","This item needs paket.bin, see manager.log"};
 if(owner()!=who)throw Fail{"Tokoh berubah, coba lagi","The character changed, try again"};
 later=stuck=0;full_up=false;if(!lock&&total+v.size()>roomFor()){
  if(total>=roomFor()){if(!tight)throw Fail{"Save dulu, buka ulang game, baru lanjut unlock","Save, restart the game, then unlock more"};fullText=fmt(tr("Wardrobe penuh: isinya %d, batas amannya %d. Kunci dulu baju yang nggak kepake","The wardrobe is full: it holds %d, the safe limit is %d. Lock clothes you don't use first"),int(total),int(roomFor()));throw Fail{fullText.c_str(),fullText.c_str()};}
  size_t fit=roomFor()-total;later=v.size()-fit;v.resize(fit);note("dibatasi: %d barang ditunda, wardrobe %u, batas %u",later,total,roomFor());}
 bool safe=needBackup(now,v.size()>1);todo=std::move(v);at=0;nextTime=0;
 if(lock){locked=skipped=0;second=false;kind=useType();job=LockSend;}
 else{fits.clear();sending.clear();noRoom=retry=sent=0;job=Filter;}
 if(safe){after=job;job=Save;saving=std::async(std::launch::async,backup);}
 prog={lock,true,false,int(todo.size())};prog.start=now;base=total;toast.clear();
 health::mark(fmt("%s %u",lock?"lock":"unlock",U(todo.size())));
 note("KOLAM asli %u, sekarang %u, sisa %lld",pools::rules[0].was,std::max(pools::rules[0].was,pools::rules[0].size),(long long)poolRoom());note("%s mulai %s, %u barang, wardrobe %u",lock?"LOCK":"UNLOCK",name(),U(todo.size()),total);
}
void finishLock(const char* why){
 std::vector<int> gone;for(size_t i=0;i<at&&i<todo.size();i++)if(!has(todo[i]))gone.push_back(todo[i]);
 bool one=todo.size()==1;job=Idle;remember({},gone);prog.run=false;prog.halted=at<todo.size();prog.ok=locked;prog.fail=skipped;prog.until=GetTickCount64()+12000;
 if(one&&locked)say(full(todo[0])+tr(" sudah kekunci. Save game sekarang."," is locked. Save the game now."),1);
 else say(why+fmt(tr("%d item sudah kekunci","%d items are locked"),locked)+fmt(tr(", %d gagal",", %d failed"),skipped)+tr(". Save game sekarang.",". Save the game now."),locked?1:2);
}
void step(Q now){
 if(job==Idle||now<nextTime)return;
 Owner o=owner();if(o!=who)throw Fail{"Tokoh berubah, berhenti","The character changed, stopped"};
 who.ped[0]=o.ped[0];who.ped[1]=o.ped[1];
 const Q bag[2]={who.bag.a,who.bag.b};Row w;Budget time;
 if(!readRow(who.inv,who.bag,w)||w.key()!=0x350BCC77)throw Fail{"Wardrobe berubah","The wardrobe changed"};
 if(job==Scan){
  if(w.count()!=total){total=w.count();rowAt=0;reading.clear();}
  for(;rowAt<total&&time.left();rowAt++){
   alignas(16) Q g[4]={bag[0],bag[1]};Row r;
   if(!(call(0xD4C7C4BB3265B7A0,{who.inv,Q(g),rowAt,Q(&r)})&255))throw Fail{"Wardrobe tidak terbaca lengkap","Wardrobe not fully readable"};
   bool worn=r.data[40],simple=r.id()&&r.parent()==who.bag&&!r.count()&&r.at<U>(48)==1;
   auto [it,fresh]=reading.try_emplace(r.key(),Have{r.id(),worn,simple,1});
   if(!fresh){it->second.copies++;it->second.worn|=worn;}
  }
  if(rowAt<total)return;
  own.swap(reading);reading.clear();job=Idle;nextTime=0;remember(report?todo:std::vector<int>{});
  if(report){report=false;int got=0;for(int i:todo)got+=has(i);
   for(size_t i=0;i<at&&i<sending.size();i++)if(!has(sending[i])){prog.failed.push_back(sending[i]);note("GAGAL %08X %s",shop[sending[i]].key,full(sending[i]).c_str());}
   prog.run=false;prog.ok=got;prog.fail=prog.failed.size();prog.until=GetTickCount64()+12000;
   S keep=tr(" Save game sekarang."," Save the game now.");int n=todo.size(),rest=n-got-prog.fail;
   if(n==1)say(full(todo[0])+(got?tr(" sudah kebuka."," is unlocked.")+keep:S(tr(" belum kebuka."," is not unlocked."))),got?1:2);
   else say(fmt(tr("%d item sudah kebuka, %d gagal","%d items are unlocked, %d failed"),got,prog.fail)+(prog.halted&&rest>0?fmt(tr(", %d belum dikerjain",", %d not started"),rest):"")+"."+(got?keep:"")+(later&&!tight?fmt(tr(" Sisa %d: save, buka ulang game, unlock lagi."," %d left: save, restart the game, unlock again."),later):later||full_up?S(tr(" Wardrobe penuh, kunci baju yang nggak kepake kalau mau nambah."," The wardrobe is full: lock clothes you don't use to add more.")):""),got&&!prog.fail?1:2);}
  return;
 }
 if(job==Save){
  if(saving.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
  S e=saving.get();if(!e.empty()){note("cadangan save gagal: %s",e.c_str());throw Fail{"Save gagal dicadangkan, tidak ada yang diubah","Save backup failed, nothing was changed"};}
  lastBackup=now;job=after;return;
 }
 if(job==Filter){
  for(;at<todo.size()&&time.left();at++){U k=shop[todo[at]].key;if(hasRoom(who.ped,bag,k)){fits.push_back(k);sending.push_back(todo[at]);}else{noRoom++;prog.fail++;prog.failed.push_back(todo[at]);note("TANPA SLOT %08X %s",k,shop[todo[at]].name);}}
  if(at<todo.size()){if(now>=deadline){deadline=now+500;dirty=true;}return;}
  if(fits.empty()){job=Idle;prog.run=false;prog.until=GetTickCount64()+12000;say(tr("Wardrobe nggak punya slot buat barang ini, jadi nggak bisa di-unlock.","The wardrobe has no slot for this, so it can't be unlocked."));return;}
  at=0;job=Commit;return;
 }
 if(job==Commit){
  prog.ok=std::min<int>(sent,w.count()>base?w.count()-base:0);dirty=true; // yang sudah benar-benar ada di wardrobe
  // dua kiriman berturut-turut tanpa hasil: tempatnya habis, jangan dipaksa
  if(!sent)before=w.count(),firm=0;else if(w.count()>before)before=w.count(),stuck=0,firm=at;else if(!retry&&++stuck>=2){note("PENUH di %u, berhenti setelah %d kiriman",w.count(),int(at));at=firm;full_up=prog.halted=true;job=Settle;nextTime=now+1200;return;}
  int n=std::min<size_t>(25,fits.size()-at);int r=sendItems(who.ped,bag,fits.data()+at,n);
  nextTime=now+600;
  if(r==1&&++retry<=10)return;
  note("KIRIM %d + %d: hasil %d",int(at),n,r);
  if(r==1)throw Fail{"Inventaris game belum siap","The game's inventory is not ready"};
  if(r)throw Fail{"Game menolak transaksi","The game refused the transaction"};
  retry=0;at+=n;sent+=n;dirty=true;
  if(at>=fits.size()){job=Settle;nextTime=now+1200;}
  return;
 }
 if(job==Settle){prog.ok=std::min<int>(sent,w.count()>base?w.count()-base:0);report=true;beginScan();return;}
 if(at>=todo.size()){finishLock("");return;}
 bool one=todo.size()==1;auto& it=shop[todo[at]];auto h=own.find(it.key);Row r;
 auto pass=[&](const char* why){note("LEWAT %08X %s: %s",it.key,it.name,why);skipped++;prog.fail++;prog.failed.push_back(todo[at]);dirty=true;at++;second=false;job=LockSend;};
 if(job==LockSend){
  if(w.count()!=total)throw Fail{"Isi wardrobe berubah, coba lagi","The wardrobe changed, try again"};
  if(h==own.end()||!readRow(who.inv,h->second.id,r)||r.key()!=it.key||r.parent()!=who.bag){if(one)throw Fail{"Barang berubah, coba lagi","The item changed, try again"};pass("berubah");return;}
  if(r.data[40]){if(one)throw Fail{"Barang lagi dipakai, lepas dulu","You are wearing it, take it off first"};pass("dipakai");return;}
  if(r.count()||r.at<U>(48)!=1){if(one)throw Fail{"Barang ini nggak bisa di-lock","This item can't be locked"};pass("berisi");return;}
  bool use=kind&&!second;note("LOCK %s %08X %s %s",name(),it.key,use?"use":"guid",it.name);
  job=LockCheck;deadline=now+2500;nextTime=now+40;
  if(use){if(!tagged(kind))throw Fail{"Tipe transaksi berubah","The transaction type changed"};
   alignas(16) Q rec[8]={kind,0x518E5C1C,(Q(it.key)<<32)|0x350BCC77,h->second.id.a,h->second.id.b,1};call(0x57630A15EAAA0AC4,{who.inv,Q(rec)});
  }else{alignas(16) Q g[4]={h->second.id.a,h->second.id.b};call(0x3785B81DE362C478,{who.inv,Q(g)});}
  return;
 }
 if(w.count()+1==total&&!readRow(who.inv,h->second.id,r)){
  if(h->second.copies>1)stale=true;
  own.erase(h);total--;locked++;prog.ok++;at++;second=false;job=LockSend;
  if(one||locked%10==0)tally=dirty=true;
 }else if(w.count()!=total)throw Fail{"Isi wardrobe berubah, coba lagi","The wardrobe changed, try again"};
 else if(now>deadline){
  if(kind&&!second){second=true;job=LockSend;}
  else if(one)throw Fail{"Game menolak, barang tetap ada","The game refused, the item stays"};
  else pass("ditolak game");
 }
}
void halt(){ // cuma dari halaman Proses
 prog.halted=true;
 if(job==LockSend||job==LockCheck){finishLock(tr("Dihentikan. ","Stopped. "));stale=true;}
 else if(job==Commit&&at)job=Settle;
 else if(job==Save||job==Filter||job==Commit){if(saving.valid())saving.wait();job=Idle;prog.run=false;prog.until=GetTickCount64()+12000;say(tr("Dihentikan. Belum ada yang diubah.","Stopped. Nothing was changed."));}
}
void enter(Q now,int dir=1){
 auto l=lines[st.back().at];
 if(job!=Idle&&(l.act==One||l.act==Bulk||l.act==Yes||l.act==Run||l.act==Restore||l.act==Repair||l.act==Shrink)){msg=job==Scan?tr("Sebentar, lagi baca wardrobe.","One moment, reading the wardrobe."):tr("Masih ada proses jalan. Tunggu selesai, atau hentikan dari halaman Proses.","Still working. Wait, or stop it on the Progress page.");tone=2;return;}
 if(l.act==GoWork)st.push_back({Work});
 if(l.act==Hide)isOpen=false;
 if(l.act==Stop){halt();return;}
 if(l.act==GoGroup)st.push_back({Group,l.arg});
 if(l.act==Tick){ticked[l.arg]=!ticked[l.arg];return;}
 if(l.act==Run&&l.arg){std::vector<int> v;for(int o=1;o<Origins;o++)if(ticked[o])v.insert(v.end(),choice[o].begin(),choice[o].end());st.pop_back();begin(v,lockMode,now);if(st.back().k!=Work)st.push_back({Work});return;}
 if(l.act==Look){theme=(theme+dir+ThemeCount)%ThemeCount;settings(true);return;}
 if(l.act==Speak){english=l.arg;picked=true;settings(true);st.pop_back();return;}
 if(l.act==GoSetup)st.push_back({Setup});
 if(l.act==Shrink){ask(fmt(tr("Keluarkan %d barang?","Take out %d items?"),int(extra.size())),fmt(tr("Kira-kira %d menit. Bisa dihentikan, dan bisa di-unlock lagi.","About %d minutes. You can stop it, and unlock them again."),int(extra.size()/400+1)),extra,true);return;}
 if(l.act==Repair){ask(fmt(tr("Buang %d baju rusak?","Remove %d broken items?"),int(broken.size())),tr("Bajunya nggak kelihatan di badan. Dihapus dari wardrobe.","They don't show on the body. They leave the wardrobe."),broken,true);return;}
 if(l.act==WarnSet||l.act==WarnOff){warnOn=l.act==WarnSet&&!warnOn;settings(true);if(l.act==WarnOff)st.pop_back();return;}
 if(l.act==Lang){english=!english;settings(true);return;}
 if(l.act==Restore){ask(fmt(tr("Pulihkan %d barang?","Restore %d items?"),int(lost.size())),tr("Barang NPC yang pernah di-unlock dimasukkan lagi ke wardrobe.","NPC items you unlocked go back into the wardrobe."),lost,false);return;}
 if(l.act==GoFind){if(st.back().k==Warn)st.pop_back();st.push_back({Find});}
 if(l.act==GoTab)st.push_back({Tab,l.arg});
 if(l.act==GoFolder)st.push_back({Folder,l.arg});
 if(l.act==GoSub){origin=All;st.push_back({SubPage,l.arg});}
 if(l.act==No)st.pop_back();
 if(l.act==Yes){st.pop_back();begin(askList,askLock,now);}
 if(l.act==Bulk){
  int n=0,kinds=0;for(auto& c:choice)c.clear();
  for(int i=0;i<Count;i++)if(inScope(i,l.arg)&&(lockMode?lockable(i):can(i))){choice[from(i)].push_back(i);n++;}
  for(int o=1;o<Origins;o++)kinds+=!choice[o].empty();
  for(int o=1;o<Origins;o++)ticked[o]=!choice[o].empty()&&(kinds==1||o!=FromNpc); // Found harus dicentang sendiri
  if(!n)say(lockMode?tr("Nggak ada yang bisa di-lock.","Nothing to lock."):tr("Nggak ada yang perlu di-unlock.","Nothing to unlock."));else st.push_back({Choose});
 }
 if(l.act==One){
  auto& p=shop[l.arg];auto h=own.find(p.key);
  if(h==own.end()){if(p.src==Cut)say(tr("Barang ini dikunci di game, jadi nggak di-unlock.","The game locks this item, so it stays locked."));else begin({l.arg},false,now);}
  else if(outfit(l.arg))say(tr("Outfit dipakai sistem game, jadi nggak bisa di-lock.","The game itself uses outfits, so they can't be locked."));
  else if(h->second.worn)say(full(l.arg)+tr(" lagi dipakai. Lepas dulu, baru bisa di-lock."," is being worn. Take it off first."));
  else ask(tr("Lock barang ini?","Lock this item?"),full(l.arg)+(p.src==Bad?tr(" dihapus dari wardrobe."," is removed."):p.src==Shop?tr(" harus dibeli lagi di toko."," must be bought again in a shop."):isNpc(l.arg)?tr(" hilang. Nggak dijual di toko, tapi bisa di-unlock lagi dari mod."," is removed. No shop sells it, but this mod can unlock it again."):tr(" hilang dan nggak dijual di toko, jadi nggak bisa dibeli lagi."," is removed and no shop sells it, so you can't buy it back.")),{l.arg},true);
 }
}
void press(int k,Q now){
 auto& p=st.back();int n=lines.size();msg.clear();dirty=true;
 auto l=lines[p.at];auto swap=[&](int d){if(p.k!=SubPage&&p.k!=Group)return;do origin=(origin+d+Origins)%Origins;while(!pageSum(p,origin).all);p.at=0;}; // berputar, tab kosong dilewati
 if(k==VK_DOWN)p.at=(p.at+1)%n;
 else if(k==VK_UP)p.at=(p.at+n-1)%n;
 else if(k==VK_RETURN){if(ready)enter(now);}
 else if(k==VK_LEFT||k==VK_RIGHT){if(l.act==Bulk)lockMode=k==VK_RIGHT;else if(l.act==Lang||l.act==Look||l.act==WarnSet)enter(now,k==VK_LEFT?-1:1);else p.at=std::clamp(p.at+(k==VK_LEFT?-Visible:Visible),0,n-1);}
 else if(k==VK_TAB||k==PadX){if(prog.all>1&&p.k!=Work)st.push_back({Work});}
 else if(k==PadL||k==PadR)swap(k==PadR?1:-1);
 else if(k==VK_BACK||k==PadBack){if(k==VK_BACK&&p.k==Find&&!find.empty()){find.pop_back();p.at=0;}else if(st.size()>1)st.pop_back();else isOpen=false;}
 else if(p.k==Find){if(find.size()<40&&(k==' '||(k>='0'&&k<='9')||(k>='A'&&k<='Z'))){find+=char(tolower(k));p.at=0;}}
 else if(k=='Q'||k=='E')swap(k=='E'?1:-1);
 build();
}

// ---- keyboard: hook cuma hidup selama menu terbuka, dan cuma saat game di depan
std::thread hookThread;std::atomic<DWORD> hookId{0};
bool gameInFront(){DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);return pid==GetCurrentProcessId();}
bool f1Ready=false,f1Down=false;
LRESULT CALLBACK onKey(int c,WPARAM w,LPARAM l){
 auto& k=*(KBDLLHOOKSTRUCT*)l;
 if(c==HC_ACTION&&k.vkCode==VK_F1&&gameInFront()){
  if(w==WM_KEYUP){if(f1Ready&&f1Down)isOpen=false;f1Ready=true;f1Down=false;}
  else if(isOpen){if(f1Ready)f1Down=true;return 1;}
  return CallNextHookEx(nullptr,c,w,l);
 }
 if(c==HC_ACTION&&isOpen&&(w==WM_KEYDOWN||w==WM_SYSKEYDOWN)&&!(k.flags&(LLKHF_INJECTED|LLKHF_ALTDOWN))&&k.vkCode!=VK_LWIN&&k.vkCode!=VK_RWIN&&k.vkCode!=VK_LMENU&&k.vkCode!=VK_RMENU&&gameInFront()&&GetTickCount64()-lastTick<1500){
  if(k.vkCode==VK_ESCAPE)isOpen=false;
  else{std::lock_guard<std::mutex> g(keyLock);if(keys.size()<64)keys.push_back(k.vkCode);}
  return 1;
 }
 return CallNextHookEx(nullptr,c,w,l);
}
void hookStop(){if(hookThread.joinable()){PostThreadMessageW(hookId,WM_QUIT,0,0);hookThread.join();}hookId=0;}
void hookStart(){
 hookStop();f1Ready=!(GetAsyncKeyState(VK_F1)&0x8000);f1Down=false;
 hookThread=std::thread([]{MSG m;PeekMessageW(&m,nullptr,0,0,PM_NOREMOVE);hookId=GetCurrentThreadId();
  auto h=SetWindowsHookExW(WH_KEYBOARD_LL,onKey,GetModuleHandleW(nullptr),0);if(!h)note("hook keyboard gagal %lu",GetLastError());
  while(GetMessageW(&m,nullptr,0,0)>0){}if(h)UnhookWindowsHookEx(h);});
 while(!hookId)Sleep(1);
}
void openMenu(){static bool warned=false;st={{Home}};if(warnOn&&!warned)st.push_back({Warn});warned=true;if(!picked)st.push_back({Pick});find.clear();msg.clear();stale=true;isOpen=true;}
// stik: tombol jadi tombol menu, panah berulang kalau ditahan. Buka dan tutup menu: pencet R1 + Bawah bareng, tanpa ditahan, urutan bebas.
void padStep(Q now,pad::U p){
 static pad::U was=0;static Q again=0;pad::U hit=p&~was;auto down=[](pad::U v,int b){return (v>>b&1)!=0;};
 static bool fired=false,used=false; // used: R1 sudah dipakai untuk kombinasi, jangan pindah tab saat dilepas
 bool r1=down(p,pad::R1),combo=r1&&down(p,pad::Down),fire=combo&&!fired;fired=combo;if(combo)used=true;
 bool tab=!r1&&down(was,pad::R1)&&!used;if(!r1)used=false;
 if(fire&&isOpen){isOpen=false;was=p;return;}
 if(isOpen){
  pad::until=now+700;
  static constexpr int map[][2]={{pad::Up,VK_UP},{pad::Down,VK_DOWN},{pad::Left,VK_LEFT},{pad::Right,VK_RIGHT},{pad::A,VK_RETURN},{pad::B1,PadBack},{pad::L1,PadL},{pad::X,PadX}};
  bool repeat=false;if(hit)again=now+350;else if(p&&now>=again){repeat=true;again=now+70;}
  std::lock_guard<std::mutex> g(keyLock);
  if(tab)keys.push_back(PadR);
  for(auto& m:map)if(!(r1&&m[0]==pad::Down))if(down(hit,m[0])||(repeat&&m[0]>=pad::Up&&down(p,m[0])))keys.push_back(m[1]);
 }else{
  if(p&&pad::block())pad::until=now+700;else if(!p)pad::until=0; // tombol yang masih ditahan saat menu ditutup jangan sampai ke game
  if(fire){openMenu();pad::until=now+700;}
 }
 was=p;
}
void padKeys(Q now){
 static bool on=false;static Q tryAt=0;
 if(!on){if(now<tryAt)return;tryAt=now+5000;on=pad::start();if(!on)return;note("stik siap");}
 padStep(now,gameInFront()?pad::read():0);
}
// ---- status setelah game siap: sekali tiap habis buka game
health::Report last;
std::vector<std::pair<int,S>> status(bool playable){
 std::vector<std::pair<int,S>> r;bool full=foundReady()&&found::section;
 if(!playable)r.push_back({2,tr("Mod kebuka, tapi tokohnya belum kebaca. Main sebagai Jason atau Lucia dulu.","The mod is loaded but can't read the character yet. Play as Jason or Lucia.")});
 else if(full)r.push_back({1,fmt(tr("Mod jalan normal. %d barang Found siap.","The mod is running. %d Found items ready."),found::shown())});
 else r.push_back({2,foundReady()?tr("Mod jalan, tapi tab Found belum masuk ke wardrobe game.","The mod is running, but the Found tabs are not in the game's wardrobe."):tr("Mod jalan, tapi barang Found gagal disiapkan. Unlock barang biasa tetap bisa.","The mod is running, but the Found items failed to load. Regular items still work.")});
 if(last.crashed){
  S w=last.ours?tr("Sesi sebelumnya crash dan mod INI ada di catatan crash-nya.","The last session crashed and THIS mod is in the crash record."):
   last.busy?S(tr("Sesi sebelumnya crash pas mod ini lagi kerja: ","The last session crashed while this mod was working: "))+last.doing+tr(". Mungkin dari mod ini.",". It may be this mod."):
   !last.where.empty()?fmt(tr("Sesi sebelumnya crash di %s. Mod ini nggak ada di catatan crash-nya.","The last session crashed in %s. This mod is not in the crash record."),last.where.c_str()):
   fmt(tr("Sesi sebelumnya ketutup mendadak (%s). Penyebabnya nggak tercatat, mod ini lagi nggak kerja.","The last session closed unexpectedly (%s). The cause was not recorded; this mod was idle."),last.code.c_str());
  r.push_back({2,w});
  if(found::skipPack)r.push_back({2,tr("Barang paket NPC dimatikan dulu sesi ini. Jangan save game kalau mau barangnya tetap ada.","NPC pack items are off this session. Don't save the game if you want to keep them.")});
 }
 r.push_back({0,tr("Buka menu: F1, atau pencet R1 + panah bawah.","Open the menu: F1, or press R1 + D-pad down.")});
 return r;
}
void greet(Q now){
 static bool done=false;static Q begin=now,since=0,look=0;if(done||now<look)return;look=now+500;
 bool ok=true;try{owner();}catch(Fail){ok=false;}
 if(!ok)since=0;else if(!since)since=now;
 bool full=foundReady()&&found::section;
 if(ok?now-since<(full?3000u:20000u):now-begin<180000)return;
 auto r=status(ok);for(auto& x:r)note("STATUS %s",x.second.c_str());
 std::lock_guard<std::mutex> g(viewLock);card.rows=r;card.until=now+(last.crashed?22000:14000);done=true;
}
void work(Q now){
 std::deque<int> in;{std::lock_guard<std::mutex> g(keyLock);in.swap(keys);}
 try{
  for(int k:in)press(k,now);
  static Q look=0;
  if(isOpen&&job==Idle&&now>=look){look=now+1000;
   if(!stale){Owner o=owner();Row w;if(o!=who||!readRow(o.inv,o.bag,w)||w.count()!=total)stale=true;}
   if(stale)beginScan();
  }
  step(now);
 }catch(Fail e){
  if(job!=Idle)note("berhenti di tahap %d: %s",job,e.id);
  if(job==LockSend||job==LockCheck){std::vector<int> gone;for(size_t i=0;i<at&&i<todo.size();i++)if(!has(todo[i]))gone.push_back(todo[i]);remember({},gone);}
  S t=S(tr(e.id,e.en))+".";bool same=msg==t;job=Idle;if(prog.run){prog.run=false;prog.halted=true;prog.until=GetTickCount64()+12000;}report=false;stale=true;nextTime=0;
  if(!same)say(t);
 }
 static bool was=false;if(isOpen!=was){was=isOpen;dirty=true;}
 static bool busy=false;if(busy&&job==Idle)health::mark("-");busy=job!=Idle&&job!=Scan;
 if(dirty)publish();
}
Q image=0;
void tick(void*,double){
 ukur::tick();
 Q now=GetTickCount64();lastTick=now;static bool held=false,hooked=false;
 auto down=[](int k){return (GetAsyncKeyState(k)&0x8000)!=0;};
 bool hot=down(VK_F1)&&gameInFront();
 {// catatan sementara: apa yang diminta game saat pemain berpindah barang di wardrobe, dan kapan Atas ditekan
  static int seen=0,lines_=0;static bool up=false;int n=found::askedCount;auto p=pad::read();bool u=down(VK_UP)||p>>pad::Up&1;
  static bool on=[]{std::error_code e;return std::filesystem::exists(tempat::module().parent_path()/"AlWardrobe"/"intip.txt",e);}();
  if(on&&lines_<1500&&!isOpen&&(n!=seen||u!=up)){note("INTIP teks %08X (+%d) atas %d tombol %X",found::asked.load(),n-seen,int(u),unsigned(p));lines_++;}seen=n;up=u;}
 if(hot&&!held&&!isOpen)openMenu();
 held=hot;padKeys(now);greet(now);
 if(isOpen!=hooked){hooked=isOpen;if(hooked)hookStart();else hookStop();}
 static bool was=false;if(foundReady()!=was){was=!was;tally=dirty=true;}
 work(now);
}

#include "hud.h"
vise_handle_t tickId{},hudId{};
void prepare(){
 plain.clear();tabs.clear();for(auto& p:shop)plain.push_back(norm((S(p.name)+" "+p.look).c_str()));
 for(auto& s:subs)if(tabs.empty()||strcmp(tabs.back(),s.tab))tabs.push_back(s.tab);
 for(int s=0,i=0;s<=SubCount;s++){while(i<Count&&shop[i].sub<s)i++;first[s]=i;}
 settings(false);
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* h,vise_plugin_info_v1* info){
 if(!info||!vise_host_compatible(h)||!h->invoke_native||!h->target_image||!h->register_hud||!h->register_tick)return VISE_ERR_ABI_MISMATCH;
 vise_target_image_info_v1 t{};t.size=sizeof t;
 if(h->target_image(h->ctx,&t)!=VISE_OK||t.coff_timestamp!=0x6AF783D4||t.image_size!=184995840||!add::match(t.base_address))return VISE_ERR_NOT_SUPPORTED;
 *info={sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,{ModName,strlen(ModName)},{ModVersion,strlen(ModVersion)},{"Local",5}};
 api=h;places_(tempat::find(tempat::module()));prepare();found::log=note;last=health::check();found::skipPack=last.crashed&&last.ours;health::mark("-");
 note("%s %s mulai. Sesi sebelumnya: %s %s %s",ModName,ModVersion,!last.ran?"tidak ada catatan":last.crashed?"crash":"normal",last.code.c_str(),last.where.c_str());
 image=t.base_address;bool big=pools::start(image);note("KOLAM %s",big?"siap digedein":"terlambat atau kodenya beda, ukuran asli dipakai");poolRoom=[]{return pools::room(image);};if(std::error_code none;std::filesystem::exists(tempat::module().parent_path()/"AlWardrobe"/"ukur.txt",none))ukur::start(image,t.image_size); // cuma untuk mencari penyebab patah
 auto s=h->register_hud(h->ctx,hud,nullptr,&hudId);if(s!=VISE_OK)return s;
 s=h->register_tick(h->ctx,tick,nullptr,&tickId);
 if(s!=VISE_OK)h->unregister_hud(h->ctx,hudId);else{grant();found::start(t.base_address);}
 return s;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* h){isOpen=false;hookStop();pad::stop();ukur::finish();pools::finish();found::finish();h->unregister_tick(h->ctx,tickId);h->unregister_hud(h->ctx,hudId);}
