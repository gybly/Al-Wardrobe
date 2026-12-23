// Pengukur patah: kalau satu frame lewat 90 ms, catat kode apa yang sedang jalan. Diam total di frame normal.
// Utas dihentikan cuma selama menyalin 6 KB tumpukan; di antara henti dan lanjut tidak ada alokasi, log, atau kunci.
#pragma once
#include <windows.h>
#include <tlhelp32.h>
#include <atomic>
#include <thread>
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cstdint>
namespace ukur{
using U=uint32_t;using Q=uint64_t;
std::string path="patah.log";
std::atomic<Q> beat{0};std::atomic<bool> stop{false};std::thread worker;Q image=0,imageSize=0,self=0,selfSize=0;int limitMs=90,most=60;
struct One{HANDLE h;U id;Q cpu,used;};
struct Shot{U id;Q rip;int n;Q stack[768];};
Q cpuOf(HANDLE h){FILETIME a,b,k,u;if(!GetThreadTimes(h,&a,&b,&k,&u))return 0;return (Q(k.dwHighDateTime)<<32|k.dwLowDateTime)+(Q(u.dwHighDateTime)<<32|u.dwLowDateTime);}
void threads(std::vector<One>& v){
 for(auto& x:v)CloseHandle(x.h);v.clear();HANDLE s=CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);if(s==INVALID_HANDLE_VALUE)return;THREADENTRY32 e{sizeof e};U me=GetCurrentThreadId(),pid=GetCurrentProcessId();
 for(BOOL k=Thread32First(s,&e);k;k=Thread32Next(s,&e))if(e.th32OwnerProcessID==pid&&e.th32ThreadID!=me)if(HANDLE h=OpenThread(THREAD_SUSPEND_RESUME|THREAD_GET_CONTEXT|THREAD_QUERY_INFORMATION,FALSE,e.th32ThreadID))v.push_back({h,e.th32ThreadID,0,0});
 CloseHandle(s);
}
bool shoot(const One& x,Shot& o){
 alignas(16) CONTEXT c;c.ContextFlags=CONTEXT_CONTROL;o.id=x.id;o.n=0;if(SuspendThread(x.h)==DWORD(-1))return false;
 bool ok=GetThreadContext(x.h,&c);SIZE_T got=0;if(ok){ReadProcessMemory(GetCurrentProcess(),(void*)c.Rsp,o.stack,sizeof o.stack,&got);if(!got)ReadProcessMemory(GetCurrentProcess(),(void*)c.Rsp,o.stack,512,&got);}
 ResumeThread(x.h);o.rip=c.Rip;o.n=int(got/8);return ok;
}
void name(FILE* f,Q a){if(a-image<imageSize)fprintf(f," %llx",(unsigned long long)(a-image));else if(a-self<selfSize)fprintf(f," mod+%llx",(unsigned long long)(a-self));}
void run(){
 LARGE_INTEGER f;QueryPerformanceFrequency(&f);auto ms=[&]{LARGE_INTEGER n;QueryPerformanceCounter(&n);return Q(n.QuadPart*1000/f.QuadPart);};
 std::vector<One> all;std::vector<Shot> shots(240);Q listed=0;int done=0;
 while(!stop){
  Sleep(4);Q b=beat.load(),now=ms();
  if(done>=most||!b||now-b>5000)continue;
  if(now-b<Q(limitMs)){if(now-listed>15000&&now-b<20){threads(all);listed=now;}continue;}
  for(auto& x:all)x.cpu=cpuOf(x.h);Sleep(16);for(auto& x:all)x.used=cpuOf(x.h)-x.cpu;
  std::sort(all.begin(),all.end(),[](auto& p,auto& q){return p.used>q.used;});
  size_t n=0,pick=std::min<size_t>(4,all.size());while(beat.load()==b&&n+pick<=shots.size()&&!stop){for(size_t i=0;i<pick;i++)if(shoot(all[i],shots[n]))n++;Sleep(3);}
  Q len=ms()-b;done++;
  if(auto o=fopen(path.c_str(),"a")){
   fprintf(o,"PATAH %llu ms, %d contoh, tick %llu",(unsigned long long)len,int(n),(unsigned long long)GetTickCount64());fputc('\n',o);
   for(size_t i=0;i<n;i++){auto& s=shots[i];fprintf(o,"%u |",s.id);if(s.rip-image<imageSize||s.rip-self<selfSize)name(o,s.rip);else fprintf(o," luar");fputs(" |",o);int w=0;for(int k=0;k<s.n&&w<40;k++)if(s.stack[k]-image<imageSize||s.stack[k]-self<selfSize)name(o,s.stack[k]),w++;fputc('\n',o);}
   fclose(o);}
  while(beat.load()==b&&!stop)Sleep(4);
 }
 for(auto& x:all)CloseHandle(x.h);
}
void start(Q img,Q size){
 image=img;imageSize=size;HMODULE m=nullptr;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)&start,&m);self=Q(m);
 if(m){auto nt=(IMAGE_NT_HEADERS*)(self+((IMAGE_DOS_HEADER*)m)->e_lfanew);selfSize=nt->OptionalHeader.SizeOfImage;}
 worker=std::thread(run);
}
void tick(){LARGE_INTEGER n,f;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&n);beat=Q(n.QuadPart*1000/f.QuadPart);}
void finish(){stop=true;if(worker.joinable())worker.join();}
}
