// Gambar menu: panel kaca dan pilihan bergradasi menurut tema, logo Konz dari garis. Ukuran teks mengikuti Kerosene (baris 19 px di 1080p), semua kapital dan tebal.
#pragma once
// VISE ABI 1.8: teks tebal dengan ukuran pas. Letaknya persis setelah isi vise_draw_api_v1 versi lama.
struct DrawBold{vise_draw_api_v1 old;void(VISE_CALL*text)(void*,float,float,vise_str_view_t,float,int32_t,float,float,float,float,int32_t);void(VISE_CALL*measure)(void*,vise_str_view_t,float,int32_t,float*,float*);};
constexpr int VISE_BOLD=2;constexpr float RowH=50;
S caps(S t){for(size_t i=0;i<t.size();i++){unsigned char c=t[i];if(c>='a'&&c<='z')t[i]-=32;else if(c==0xC3&&i+1<t.size()){unsigned char n=t[++i];if(n>=0xA0&&n<=0xBE&&n!=0xB7)t[i]=char(n-32);}}return t;}
void hud(void*,const vise_draw_api_v1* d){
 if(!d||!d->draw_rect||!d->draw_text||!d->measure_text||!d->draw_line||!d->draw_rect_outline)return;
 std::lock_guard<std::mutex> g(viewLock);auto& v=view;
 bool open=v.open&&isOpen,hello=!open&&GetTickCount64()<card.until;auto& g0=v.prog;Q clock=GetTickCount64();
 bool busy=g0.all>1&&(g0.run||clock<g0.until),mini=!open&&!hello&&busy,pop=!open&&!hello&&!g0.run&&clock<v.until&&!v.toast.empty();if(!open&&!hello&&!mini&&!pop)return;
 const float s=d->viewport_height/1080,W=(open?560:500)*s,P=24*s,I=14*s,x=open?d->viewport_width*.03f:d->viewport_width*.97f-W;float y=d->viewport_height*.06f,mw=0,unit=0;
 d->measure_text(d->ctx,{"Ag",2},1,&mw,&unit);if(unit<=0)return;
 auto bold=d->size>=sizeof(DrawBold)?(const DrawBold*)d:nullptr;if(bold&&(!bold->text||!bold->measure))bold=nullptr;
 struct C{float r,g,b,a;};const Theme& T=themes[v.theme];const bool L0=T.light;
 auto of=[](Color c,float a){return C{c.r,c.g,c.b,a};};
 // ink: teks di kaca. white: teks di atas gradasi. well/chip: cekungan dan kapsul
 const C white{1,1,1,1},ink=L0?C{.07f,.07f,.08f,1}:white,dim=L0?C{.07f,.07f,.08f,.7f}:C{1,1,1,.76f},ok=L0?C{.04f,.48f,.27f,1}:C{.56f,1,.80f,1},pink=L0?C{.64f,.2f,.31f,1}:C{1,.78f,.86f,1},well=L0?C{0,0,0,.10f}:C{0,0,0,.30f},chip=L0?C{1,1,1,.75f}:C{1,1,1,.19f},red{.93f,.22f,.27f,1},amber{.98f,.45f,.25f,1};
 auto rect=[&](float a,float b,float w,float h,C c,float r=0){d->draw_rect(d->ctx,a,b,w,h,c.r,c.g,c.b,c.a,r);};
 auto grad=[&](float a,float b,float w,float h,float r,bool warn=false){ // ujung membulat, tengahnya irisan warna
  C p=warn?red:of(T.a,1),k=of(T.m,1),q=warn?amber:of(T.b,1);if(warn)k={(p.r+q.r)/2,(p.g+q.g)/2,(p.b+q.b)/2,1};r=std::min(r,h/2);rect(a,b,2*r,h,p,r);rect(a+w-2*r,b,2*r,h,q,r);constexpr int N=56;float in=w-2*r;
  for(int i=0;i<N;i++){float t=(i+.5f)/N*2;C f=t<1?p:k,e=t<1?k:q;t-=int(t);rect(a+r+in*i/N,b,in/N+1,h,{f.r+(e.r-f.r)*t,f.g+(e.g-f.g)*t,f.b+(e.b-f.b)*t,1});}};
 auto glass=[&](float h){float r=26*s;rect(x+3*s,y+8*s,W,h,{0,0,0,.28f},r);rect(x,y,W,h,of(T.glass,T.alpha),r);
  constexpr int N=16;for(int i=1;i<=N;i++){float t=h*.6f*i/N,u=h*.5f*i/N;if(t>=2*r)rect(x,y,W,t,of(T.top,.052f),r);if(u>=2*r)rect(x,y+h-u,W,u,of(T.low,.047f),r);} // warna atas dan bawah memudar ke tengah
  d->draw_rect_outline(d->ctx,x,y,W,h,1,1,1,L0?.9f:.32f,r,1.3f*s);d->draw_line(d->ctx,x+r,y+1.5f*s,x+W-r,y+1.5f*s,1,1,1,.4f,1.2f*s);};
 auto wide=[&](const S& x,float px){S t=caps(x);float w=0,h=0;if(bold)bold->measure(d->ctx,{t.data(),t.size()},px*s,VISE_BOLD,&w,&h);else d->measure_text(d->ctx,{t.data(),t.size()},px*s/unit,&w,&h);return w;};
 auto text=[&](float a,float b,S t,float px,C c,float room,int al=0){t=caps(t);
  float w=wide(t,px);
  if(w>room&&t.size()>4){size_t n=t.size()*room/w;for(;;){while(n&&(t[n]&0xC0)==0x80)n--;if(n<2||wide(t.substr(0,n)+"...",px)<=room)break;n--;}t=t.substr(0,n)+"...";}
  if(bold){bold->text(d->ctx,a,b-px*s*.6f,{t.data(),t.size()},px*s,VISE_BOLD,c.r,c.g,c.b,c.a,al);return;}
  for(float o:{-.35f,.35f})d->draw_text(d->ctx,a+o*s,b-px*s/2,{t.data(),t.size()},px*s/unit,c.r,c.g,c.b,c.a,al);}; // host lama: ditebalkan dengan digambar dua kali
 auto wrap=[&](const S& t,float px,float room,size_t most){ // pecah jadi baris; sisanya digabung di baris terakhir
  std::vector<S> out;S line;for(size_t a=0;a<t.size();){size_t e=t.find(' ',a);if(e==S::npos)e=t.size();S w=t.substr(a,e-a),n=line.empty()?w:line+" "+w;
   if(!line.empty()&&out.size()+1<most&&wide(n,px)>room){out.push_back(line);line=w;}else line=n;a=e+1;}
  if(!line.empty())out.push_back(line);return out;};
 const C soft=L0?C{.12f,.12f,.14f,1}:C{1,1,1,.92f};
 // teks di tengah kotak, mendatar dan tegak; mengecil kalau tidak muat tiga baris
 auto centre=[&](float cx,float cy,const S& t,float px,C c,float room){if(t.empty())return;auto l=wrap(t,px,room,3);while(px>13&&wide(l.back(),px)>room)l=wrap(t,--px,room,3);float h=(px+6)*s,b=cy-h*(l.size()-1)/2;for(auto& x:l){text(cx,b,x,px,c,room,1);b+=h;}};
 auto pill=[&](float cx,float cy,const S& t,float px,C back,C ink){float w=wide(t,px)+20*s,h=(px+11)*s;rect(cx-w/2,cy-h/2,w,h,back,h/2);text(cx,cy,t,px,ink,w,1);return w;};
 // kartu saat menu ditutup ada di kanan bawah, di atas tombol wardrobe game, supaya tidak tertutup menu mod lain
 auto low=[&](float h){y=d->viewport_height*.90f-h;glass(h);};
 auto working=[&](float a,float b,float w){ // batang kemajuan dan jumlahnya, tinggi 46
  text(a,b+9*s,fmt("%s %d / %d",g0.lock?"Lock":"Unlock",g0.ok+g0.fail,g0.all),16,ink,w*.45f);
  text(a+w,b+9*s,fmt(tr("Berhasil %d   Gagal %d","Done %d   Failed %d"),g0.ok,g0.fail),16,g0.fail?pink:ok,w*.55f,2);
  float f=std::clamp(float(g0.ok+g0.fail)/g0.all,0.f,1.f);rect(a,b+24*s,w,10*s,well,5*s);if(f>0)grad(a,b+24*s,std::max(10*s,w*f),10*s,5*s,g0.lock);};
 if(hello){ // kartu status
  std::vector<std::pair<C,S>> all;const C mark[3]={soft,ok,L0?C{.75f,.3f,.05f,1}:C{1,.80f,.42f,1}};
  for(auto& [c,t]:card.rows)for(auto& l:wrap(t,16,W-2*P,4))all.push_back({mark[c],l});
  low((74+24*all.size()+14)*s);constexpr float L=70;for(auto& l:logo)d->draw_line(d->ctx,x+P+l[0]*L*s,y+18*s+l[1]*L*s,x+P+l[2]*L*s,y+18*s+l[3]*L*s,ink.r,ink.g,ink.b,1,1.8f*s);
  text(x+P+(L+14)*s,y+36*s,S(ModName)+" "+ModVersion,20,ink,W*.7f);float b=y+80*s;for(auto& [c,t]:all){text(x+P,b,t,16,c,W-2*P);b+=24*s;}
  return;}
 if(!open){if(mini){low((pop?120:66)*s);working(x+P,y+16*s,W-2*P);if(pop)centre(x+W/2,y+88*s,v.toast,16,ink,W-2*P);}else{low(84*s);centre(x+W/2,y+42*s,v.toast,18,ink,W-2*P);}return;}
 glass((64+44+30+(v.tabs.empty()?0:62)+(v.box?56:0)+RowH*Visible+96+(busy?52:0)+40)*s);
 constexpr float L=88;for(auto& l:logo)d->draw_line(d->ctx,x+P+l[0]*L*s,y+17*s+l[1]*L*s,x+P+l[2]*L*s,y+17*s+l[3]*L*s,ink.r,ink.g,ink.b,1,2*s);
 text(x+P+(L+14)*s,y+28*s,ModName,20,ink,300*s);text(x+P+(L+14)*s,y+50*s,ModSub,14.5f,dim,300*s);
 {float w=wide(v.who,16)+28*s;rect(x+W-P-w,y+22*s,w,28*s,chip,14*s);text(x+W-P-w/2,y+36*s,v.who,16,ink,w,1);}
 y+=64*s;text(x+P,y+24*s,v.title,28,ink,W*.76f);text(x+W-P,y+27*s,v.count,16,dim,W*.2f,2);y+=44*s;
 text(x+P,y+12*s,v.crumb,14.6f,dim,W-2*P);y+=30*s;
 if(!v.tabs.empty()){ // asal barang: nama di atas, jumlah di bawah
  pill(x+I+19*s,y+26*s,"L1",14,chip,ink);pill(x+W-I-19*s,y+26*s,"R1",14,chip,ink);
  float a=x+I+44*s,w=(W-2*I-88*s),e=w/v.tabs.size();rect(a,y,w,52*s,well,20*s);grad(a+e*v.tab+3*s,y+3*s,e-6*s,46*s,18*s);
  for(size_t i=0;i<v.tabs.size();i++){bool on=int(i)==v.tab;float c=a+e*(i+.5f);text(c,y+18*s,v.tabs[i].first,14.6f,on?white:ink,e-8*s,1);text(c,y+36*s,fmt("%d",v.tabs[i].second),14,on?white:dim,e-8*s,1);}
  y+=62*s;}
 if(v.box){rect(x+I,y,W-2*I,44*s,well,22*s);d->draw_rect_outline(d->ctx,x+I,y,W-2*I,44*s,1,1,1,.32f,22*s,1.2f*s);
  bool blink=GetTickCount64()/500%2;text(x+I+20*s,y+22*s,v.find.empty()?S(tr("Ketik nama barang","Type an item's name")):v.find+(blink?"|":""),19,v.find.empty()?dim:ink,W-2*I-40*s);y+=56*s;}
 float listY=y;int skip=0;
 if(!v.body.empty()){auto l=wrap(v.body,18,W-2*P,8);float b=y+16*s;for(auto& t:l){text(x+P,b,t,18,ink,W-2*P);b+=26*s;}skip=std::min<int>((26*l.size()+20+RowH-1)/RowH,Visible-int(v.rows.size()));}
 for(int i=0;i<Visible;i++,y+=RowH*s){
  if(i<skip||i-skip>=int(v.rows.size()))continue;
  auto& r=v.rows[i-skip];bool on=i-skip==v.sel;float a=x+I,w=W-2*I-10*s,c=y+RowH/2*s;
  if(!r.other.empty()){ // baris geser: Unlock semua | Lock semua
   rect(a,y+3*s,w,42*s,well,21*s);float h=w/2-3*s;
   if(v.lock)grad(a+w/2,y+6*s,h,36*s,18*s,true);else grad(a+3*s,y+6*s,h,36*s,18*s);
   text(a+w/4,c,r.label,17,v.lock?dim:white,w/2-16*s,1);text(a+w*3/4,c,r.other,17,v.lock?white:dim,w/2-16*s,1);
   if(on)d->draw_rect_outline(d->ctx,a,y+3*s,w,42*s,ink.r,ink.g,ink.b,.95f,21*s,2*s);
   continue;}
  if(on)grad(a,y+1*s,w,(RowH-2)*s,14*s);
  float vw=r.value.empty()?0:wide(r.value,16)+12*s,bar=r.part>=0?76*s:0;
  float in=0;if(r.check>=0){in=36*s;float q=24*s,qx=a+14*s,qy=c-q/2;if(r.check)rect(qx,qy,q,q,on?white:of(T.m,1),7*s);d->draw_rect_outline(d->ctx,qx,qy,q,q,on?1:ink.r,on?1:ink.g,on?1:ink.b,.9f,7*s,2*s);
   if(r.check){C t=on?of(T.m,1):white;d->draw_line(d->ctx,qx+6*s,qy+12*s,qx+10.5f*s,qy+17*s,t.r,t.g,t.b,1,2.6f*s);d->draw_line(d->ctx,qx+10.5f*s,qy+17*s,qx+18*s,qy+7*s,t.r,t.g,t.b,1,2.6f*s);}}
  float room=w-28*s-vw-bar-in;if(r.note.empty())text(a+14*s+in,c,r.label,19.4f,on?white:ink,room);else{text(a+14*s,c-9*s,r.label,18.5f,on?white:ink,room);text(a+14*s,c+12*s,r.note,14.6f,on?white:dim,room);}
  if(bar){float bx=a+w-14*s-vw-64*s;rect(bx,c-2.5f*s,64*s,5*s,on?C{1,1,1,.3f}:L0?C{0,0,0,.14f}:C{1,1,1,.24f},2.5f*s);if(r.part>0)rect(bx,c-2.5f*s,std::max(5*s,64*s*r.part),5*s,on?white:ink,2.5f*s);}
  if(vw)text(a+w-14*s,c,r.value,16,on?white:r.color==1?ok:r.color==2?pink:dim,W/2,2);
 }
 if(v.size<1){float h=RowH*Visible*s;rect(x+W-I-4*s,listY+h*v.from,4*s,std::max(18*s,h*v.size),L0?C{0,0,0,.4f}:C{1,1,1,.65f},2*s);}
 rect(x+I,y+8*s,W-2*I,80*s,well,16*s);centre(x+W/2,y+48*s,v.desc,17,v.tone==1?ok:v.tone==2?pink:ink,W-2*I-32*s);y+=96*s;
 if(busy){working(x+P,y,W-2*P);y+=52*s;}
 text(x+W/2,y+16*s,g0.run&&busy?tr("Tab / kotak: detail proses   Backspace: balik   F1: tutup","Tab / square: progress   Backspace: back   F1: close"):!v.tabs.empty()?tr("Panah: pilih   Q / E: tab   Enter: oke   Backspace: balik","Arrows: move   Q / E: tab   Enter: OK   Backspace: back"):tr("Panah: pilih   Enter: oke   Backspace: balik   F1: tutup","Arrows: move   Enter: OK   Backspace: back   F1: close"),13.5f,dim,W-2*I,1);
}
