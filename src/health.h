// Status mod: jalan atau tidak, dan bagaimana sesi game sebelumnya berakhir. Sumbernya catatan yang sudah dibuat launcher dan Vodka.
#pragma once
#include <string>
#include <vector>
#include <cstdio>
#include <cstring>
#include <ctime>
namespace health{
using S=std::string;
S launcherLog,crashLog,sessionFile,self="WardrobeManager.asi"; // diisi tempat.h
struct Report{bool ran=false,crashed=false,ours=false,busy=false;S code,where,doing;}; // ran: mod ini ikut jalan di sesi sebelumnya
S tail(const S& path,long most){S out;if(auto f=fopen(path.c_str(),"rb")){fseek(f,0,SEEK_END);long n=ftell(f),k=n<most?n:most;fseek(f,n-k,SEEK_SET);out.resize(k);out.resize(fread(out.data(),1,k,f));fclose(f);}return out;}
template<class F> void lines(const S& t,F f){for(size_t a=0;a<t.size();){size_t e=t.find('\n',a);if(e==S::npos)e=t.size();S l=t.substr(a,e-a);if(!l.empty()&&l.back()=='\r')l.pop_back();f(l);a=e+1;}}
// cara sesi terakhir sebelum "Play" yang sekarang berakhir: "" normal atau tidak diketahui, selain itu kode crash
S ending(){
 S last,before;for(const S& p:{launcherLog+".1",launcherLog})lines(tail(p,8<<20),[&](const S& l){
  if(l.rfind("[launcher] ",0))return;
  if(!l.compare(11,5,"Play ")&&l.find("vodka",16)!=S::npos&&l.find("stopped")==S::npos)before=last,last.clear();
  else if(!l.compare(11,25,"Play stopped unexpectedly")){size_t a=l.find('(');last=a==S::npos?"?":l.substr(a+1,l.find(')',a)-a-1);}
  else if(!l.compare(11,13,"Play finished")||!l.compare(11,12,"Game stopped"))last.clear();});
 return before;
}
void mark(const S& doing){static long long start=time(nullptr);if(auto f=fopen(sessionFile.c_str(),"w")){fprintf(f,"%lld\n%s\n",start,doing.c_str());fclose(f);}}
Report check(){ // dipanggil sekali saat mulai, sebelum mark()
 Report r;long long since=0;S old=tail(sessionFile,4096);int n=0;
 lines(old,[&](const S& l){if(n==0)since=atoll(l.c_str());if(n==1)r.doing=l;n++;});
 r.ran=since>0;r.busy=r.ran&&!r.doing.empty()&&r.doing!="-";if(!r.ran)return r;
 r.code=ending();r.crashed=!r.code.empty();
 bool in=false;lines(tail(crashLog,1<<20),[&](const S& l){ // jejak crash yang waktunya sesudah sesi itu mulai
  if(!l.rfind("unix time ",0)){in=atoll(l.c_str()+10)>=since;if(in){r.crashed=true;r.ours=false;r.where.clear();}return;}
  if(!in)return;size_t a=l.find(" at ");
  if(l.find("unhandled exception")!=S::npos&&a!=S::npos)r.where=l.substr(a+4,l.find('+',a)-a-4);
  if(l.find(self)!=S::npos)r.ours=true;});
 if(!r.where.rfind("larp-image",0)||!r.where.rfind("game_",0))r.where="GTA 6";
 return r;
}
}
