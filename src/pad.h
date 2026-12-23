// Stik: dibaca lewat SDL3 yang sudah dipakai program game (PlayStation, Xbox, Switch). Selama menu terbuka game melihat stik diam.
#pragma once
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstring>
namespace pad{
using U=uint32_t;
enum Key{A=0,B1=1,X=2,Y=3,L1=9,R1=10,Up=11,Down=12,Left=13,Right=14,Count=15}; // nomor tombol SDL: A = silang, B1 = bulat
using Button=bool(*)(void*,int);using Axis=int16_t(*)(void*,int);using List=U*(*)(int*);using From=void*(*)(U);using Free=void(*)(void*);
std::atomic<uint64_t> until{0}; // diperpanjang tiap tick: kalau mod macet, stik balik normal sendiri
bool block(){return GetTickCount64()<until;}
Button realButton;Axis realAxis;List list;From from;Free release;
bool fakeButton(void* p,int b){bool r=realButton(p,b);return !block()&&r&&!(b==Down&&realButton(p,R1));} // R1 + Bawah milik menu, jangan memindah kamera
int16_t fakeAxis(void* p,int a){int16_t r=realAxis(p,a);return block()?0:r;}
// ekspor SDL3 cuma "jmp [tabel]": isi tabelnya yang diganti, kodenya tidak disentuh
void** slot(HMODULE m,const char* n){auto p=(uint8_t*)GetProcAddress(m,n);if(!p||p[0]!=0x48||p[1]!=0xFF||p[2]!=0x25)return nullptr;int32_t d;memcpy(&d,p+3,4);return (void**)(p+7+d);}
bool put(void** s,void* v){DWORD o;if(!VirtualProtect(s,8,PAGE_READWRITE,&o))return false;InterlockedExchangePointer(s,v);VirtualProtect(s,8,o,&o);return true;}
void **sb=nullptr,**sa=nullptr;
bool start(){
 HMODULE m=GetModuleHandleW(L"SDL3.dll");if(!m)return false;
 list=(List)GetProcAddress(m,"SDL_GetGamepads");from=(From)GetProcAddress(m,"SDL_GetGamepadFromID");release=(Free)GetProcAddress(m,"SDL_free");
 sb=slot(m,"SDL_GetGamepadButton");sa=slot(m,"SDL_GetGamepadAxis");if(!list||!from||!release||!sb||!sa){sb=sa=nullptr;return false;}
 realButton=(Button)*sb;realAxis=(Axis)*sa;
 if(!put(sb,(void*)fakeButton))return false;
 if(!put(sa,(void*)fakeAxis)){put(sb,(void*)realButton);return false;}
 return true;
}
void stop(){until=0;if(sb&&*sb==(void*)fakeButton)put(sb,(void*)realButton);if(sa&&*sa==(void*)fakeAxis)put(sa,(void*)realAxis);sb=sa=nullptr;}
U read(){ // tombol yang ditekan di stik mana pun
 if(!sb)return 0;int n=0;U out=0;U* ids=list(&n);if(!ids)return 0;
 for(int i=0;i<n&&i<8;i++)if(void* p=from(ids[i]))for(int b=0;b<Count;b++)if(realButton(p,b))out|=1u<<b;
 release(ids);return out;
}
}
