// Banc d'essai hors du jeu : route, voiture, ciel, camera ; ecrit des images et le temps GPU.
// essai_pneus <burn|drift|rond|droit|trafic|glisse|pneu|nuit> [largeur hauteur [a]] ; TERRE=1 sol de terre, SOL=<route|beton|terre|sable|herbe|gravier|boue|neige|eau> nature du sol, PIETON=1 quelqu'un traverse,
// SOUFFLE=1 explosion voisine, HELICO=1. [REPRIS] de gta6-volumetric-drift-smoke (essai.cpp).
#include "rendu.hpp"
#include "soleil.hpp"
#include "pneus_rendu.hpp"
#include <d3d12sdklayers.h>
#include <dxgi1_6.h>
#include <cstdio>
#include <fstream>
using namespace boom;using namespace boom::pneus;
#define HR(x) do{HRESULT h_=(x);if(FAILED(h_)){printf("ECHEC %s 0x%08X\n",#x,(unsigned)h_);return 1;}}while(0)
static uint16_t half(float f){uint32_t x;memcpy(&x,&f,4);int e=int((x>>23)&255)-112;uint32_t m=(x>>13)&1023;if(e<=0)return 0;if(e>30)return 31743;return uint16_t(((x>>16)&0x8000)|(e<<10)|m);}
static float unhalf(uint16_t h){int e=(h>>10)&31;float m=(h&1023)/1024.f;float v=e?std::ldexp(1+m,e-15):std::ldexp(m,-14);return h&0x8000?-v:v;}
static ID3D12QueryHeap*PQ;static std::vector<int> PP;static void sonde_(ID3D12GraphicsCommandList*l,int p){if(PP.size()<255){PP.push_back(p);l->EndQuery(PQ,D3D12_QUERY_TYPE_TIMESTAMP,UINT(PP.size()));}}
int main(int ac,char**av){
 std::string mode=ac>1?av[1]:"drift";int W=ac>2?atoi(av[2]):1720,H=ac>3?atoi(av[3]):720;int apresDlss=ac>4&&av[4][0]=='a';
 ComPtr<ID3D12Debug1> dbg;if(!getenv("RAPIDE")&&SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&dbg))))dbg->EnableDebugLayer();
 ComPtr<IDXGIFactory6> fa;HR(CreateDXGIFactory1(IID_PPV_ARGS(&fa)));ComPtr<IDXGIAdapter1> ad;HR(fa->EnumAdapterByGpuPreference(0,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&ad)));
 ComPtr<ID3D12Device> dev;HR(D3D12CreateDevice(ad.Get(),D3D_FEATURE_LEVEL_12_0,IID_PPV_ARGS(&dev)));DXGI_ADAPTER_DESC1 d1;ad->GetDesc1(&d1);
 printf("carte %ls, couche de controle %s\n",d1.Description,dbg?"oui":"non");
 ComPtr<ID3D12CommandQueue> q;D3D12_COMMAND_QUEUE_DESC qd{D3D12_COMMAND_LIST_TYPE_DIRECT};HR(dev->CreateCommandQueue(&qd,IID_PPV_ARGS(&q)));
 ComPtr<ID3D12CommandAllocator> al;HR(dev->CreateCommandAllocator(qd.Type,IID_PPV_ARGS(&al)));ComPtr<ID3D12GraphicsCommandList> l;HR(dev->CreateCommandList(0,qd.Type,al.Get(),nullptr,IID_PPV_ARGS(&l)));
 ComPtr<ID3D12Fence> fe;HR(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fe)));UINT64 fv=0;HANDLE ev=CreateEvent(0,0,0,0);
 auto run=[&]{l->Close();ID3D12CommandList*ls[]={l.Get()};q->ExecuteCommandLists(1,ls);q->Signal(fe.Get(),++fv);fe->SetEventOnCompletion(fv,ev);WaitForSingleObject(ev,INFINITE);al->Reset();l->Reset(al.Get(),nullptr);};
 auto mk=[&](D3D12_HEAP_TYPE ht,D3D12_RESOURCE_DIMENSION dim,UINT64 w,UINT h,DXGI_FORMAT f,D3D12_RESOURCE_FLAGS fl,D3D12_RESOURCE_STATES s){ComPtr<ID3D12Resource> r;D3D12_HEAP_PROPERTIES hp{ht};D3D12_RESOURCE_DESC rd{};rd.Dimension=dim;rd.Width=w;rd.Height=h;rd.DepthOrArraySize=rd.MipLevels=1;rd.Format=f;rd.SampleDesc.Count=1;rd.Flags=fl;if(dim==D3D12_RESOURCE_DIMENSION_BUFFER)rd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;if(FAILED(dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&rd,s,nullptr,IID_PPV_ARGS(&r))))printf("ECHEC ressource\n");return r;};
 auto T2=D3D12_RESOURCE_DIMENSION_TEXTURE2D,BU=D3D12_RESOURCE_DIMENSION_BUFFER;const auto CF=DXGI_FORMAT_R16G16B16A16_FLOAT;
 auto col=mk(D3D12_HEAP_TYPE_DEFAULT,T2,W,H,CF,D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_COPY_DEST);auto dep=mk(D3D12_HEAP_TYPE_DEFAULT,T2,W,H,DXGI_FORMAT_R32_TYPELESS,D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_COPY_DEST);
 auto out=mk(D3D12_HEAP_TYPE_DEFAULT,T2,W,H,CF,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
 UINT pc=(W*8+255)&~255u,pd=(W*4+255)&~255u;auto up=mk(D3D12_HEAP_TYPE_UPLOAD,BU,UINT64(pc+pd)*H+512,1,DXGI_FORMAT_UNKNOWN,D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_GENERIC_READ);auto rb=mk(D3D12_HEAP_TYPE_READBACK,BU,UINT64(pc)*H,1,DXGI_FORMAT_UNKNOWN,D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_COPY_DEST);
 uint8_t*um;up->Map(0,nullptr,(void**)&um);ComPtr<ID3D12QueryHeap> qh;D3D12_QUERY_HEAP_DESC hq{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,2,0};dev->CreateQueryHeap(&hq,IID_PPV_ARGS(&qh));auto qr=mk(D3D12_HEAP_TYPE_READBACK,BU,256,1,DXGI_FORMAT_UNKNOWN,D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_COPY_DEST);UINT64 fr;q->GetTimestampFrequency(&fr);
 boom::pneus::Moteur mo;boom::Moteur boules;boules.synchrone=true;boom::Reglages gb=lire_reglages("volumetriks.ini");if(auto*h_=getenv("HEURE")){float t=float(atof(h_));auto c=boom::soleil::ciel_de(boom::soleil::estimer(t),boom::soleil::nuit(t));gb.ciel=c;mo.opt.lumiere=c.dir;mo.opt.soleil={c.soleil.x/1.18f,c.soleil.y,c.soleil.z/.8f};}bool chaine=getenv("CHAINE")!=nullptr;if(chaine&&!boules.init(dev.Get())){printf("ECHEC init %s\n",boules.erreur.c_str());return 1;} // CHAINE=1 : une explosion et un feu en plus, comme dans dlss.hpp
 if(!mo.init(dev.Get())){printf("ECHEC init %s\n",mo.erreur.c_str());return 1;}
 bool profil=getenv("PROFIL")!=nullptr;double PT[64]{};int PN=0;ComPtr<ID3D12QueryHeap> ph;D3D12_QUERY_HEAP_DESC hp_{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,256,0};dev->CreateQueryHeap(&hp_,IID_PPV_ARGS(&ph));PQ=ph.Get();auto pr_=mk(D3D12_HEAP_TYPE_READBACK,BU,2048,1,DXGI_FORMAT_UNKNOWN,D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_COPY_DEST);if(profil)mo.sonde=sonde_;
 bool nuit=mode=="nuit",sable=getenv("SABLE")||(getenv("SOL")&&!strcmp(getenv("SOL"),"sable")),terre=sable||getenv("TERRE")||getenv("SOL");std::string nsol=getenv("SOL")?getenv("SOL"):sable?"sable":terre?"terre":"route";const bool dur=nsol=="route"||nsol=="beton"||nsol=="eau";if(dur)terre=false;const int nat=nsol=="eau"?int(N_EAU):int(nature_de(nsol.c_str()));float lum=nuit?.02f:1.f;const V base{6200,-3100,12}; // loin de l'origine, comme dans le jeu
 V p=base;float cap=0;const float dt=1/60.f;double som=0,mx=0;int nb=0;int total=mode=="burn"||mode=="pneu"?300:420;
 Scene s;s.valide=true;s.autres.resize(1);
 auto clamp01=[](float x){return std::clamp(x,0.f,1.f);};
 for(int n=0;n<total;n++){float tt=n*dt;V vit;float angle=0,g=0;
  if(mode=="burn"||mode=="pneu"){vit={0,0,0};g=1;cap=0;}
  else if(mode=="rond"||mode=="glisse"){float R=6.5f,v=7.5f;cap=tt*v/R;vit={-std::sin(cap)*v,std::cos(cap)*v,0};angle=.7f;g=tt<6.f?1.f:0.f;}
  else if(mode=="droit"){vit={0,18,0};}
  else{float R=22,v=13;cap=tt*v/R;vit={-std::sin(cap)*v,std::cos(cap)*v,0};angle=.62f;g=tt<5.f?1.f:0.f;}
  p=p+vit*dt;float a=cap+angle;V av{-std::sin(a),std::cos(a),0},dr{std::cos(a),std::sin(a),0};
  s.dt=dt;s.sable=nsol=="sable"&&(!getenv("SABLE")||atoi(getenv("SABLE"))==1)?1.f:0.f;s.sol=base.z;s.moi={{p.x,p.y,base.z+.75f},dr,av,vit,.86f,2.15f,.5f};float wx[4]={-.8f,.8f,-.8f,.8f},wy[4]={1.35f,1.35f,-1.35f,-1.35f};
  for(int k=0;k<4;k++){V w=p+dr*wx[k]+av*wy[k];s.roue[k]={w.x,w.y,base.z+.22f};s.glisse[k]=k>1&&(!terre||getenv("MELE"))?g:0;float vi=len(vit);s.terre[k]=terre?(k>1?std::min(1.5f,std::clamp((vi-2.5f)/16,0.f,1.f)*.8f+g*.9f):std::min(.8f,std::clamp((vi-2.5f)/16,0.f,1.f)*.35f+(vi>1?g*.4f:0))):0;}
  for(int k=0;k<4;k++){float vi=len(vit),fo=k>1?std::clamp((vi-2.5f)/16,0.f,1.f)*.8f+g*.9f:std::clamp((vi-2.5f)/16,0.f,1.f)*.35f+(vi>1?g*.4f:0);s.nature[k]=nat;s.jets[k]=dur?(nat==N_EAU?std::clamp((vi-6)/20,0.f,1.f):k>1?g*.8f:0):std::min(1.5f,fo);
   if(nsol=="beton")s.terre[k]=(k>1?.20f:0.f)*g;if(nat==N_EAU){s.terre[k]=std::clamp((vi-7)/22,0.f,1.f)*(k>1?.9f:.25f);s.glisse[k]*=.3f;}
   if(getenv("SOL")&&terre)s.terre[k]*=nsol=="herbe"?.45f:nsol=="gravier"?.8f:nsol=="boue"?.25f:nsol=="neige"?.6f:1.f;}
  if(auto*me=getenv("MOTEUR")){s.moteur=tt<5.5f?1.f:0;s.suie=float(atof(me));s.sens=1;s.large=.5f;s.ou_moteur=p+av*1.25f+V{0,0,.99f};s.capot=s.ou_moteur.z-.08f;if(!getenv("PATINE")){s.glisse={};s.jets={};}if(auto*q_=getenv("DEBIT"))s.moteur*=float(atof(q_));} // moteur abime : 0 vapeur, 1 noire
  if(getenv("AVANT"))for(int k=0;k<2;k++){std::swap(s.glisse[k],s.glisse[k+2]);std::swap(s.jets[k],s.jets[k+2]);std::swap(s.terre[k],s.terre[k+2]);} // voiture a traction
  Obstacle&o=s.autres[0];float tr=mode=="trafic"?(tt-3.2f)*14:1000;V od{0,1,0};o={{base.x-6,base.y+tr+10,base.z+.75f},{1,0,0},od,od*14.f,.95f,2.3f,.65f};
  if(mode=="rond"||mode=="glisse")o={{base.x-6.5f,base.y,base.z+.75f},{0,-1,0},{1,0,0},{0,0,0},.95f,2.3f,.65f}; // voiture garee au centre du rond
  s.autres.resize(1);s.souffles.clear();
  if(getenv("PIETON")){Obstacle h;h.genre=PERSONNE;h.demiLarg=.26f;h.demiLong=.24f;h.demiHaut=.9f;float q=(tt-3.f)*3.2f;h.centre=mode=="burn"?base+V{-3.2f+q,-3.4f,.9f}:base+V{-6.5f+q-3,-5.5f,.9f};h.avant={1,0,0};h.droite={0,-1,0};h.vitesse={3.2f,0,0};s.autres.push_back(h);}
  if(getenv("HELICO")){Obstacle h;h.genre=HELICO;h.demiLarg=1.4f;h.demiLong=5.5f;h.demiHaut=1.5f;h.centre=base+V{0,-3,12};if(tt>3)s.autres.push_back(h);}
  if(getenv("SOUFFLE")){float a=tt-3.f;if(a>=0&&a<.5f)s.souffles.push_back({1,base+V{3,-9,1},24,20,a});}
  Camera cam;V vise=p+av*-2.5f+V{0,0,.8f},dcam=mode=="burn"?V{-.8f,-.6f,0}:av*-.75f+dr*-.65f;cam.pos=p+dcam*(mode=="burn"?9.f:12.f);cam.pos.z=base.z+3.4f;if(mode=="glisse"){V g=s.roue[2],h=s.roue[3];bool dr2=getenv("DROITE")!=nullptr;V w2=dr2?h:g;vise=w2+V{0,0,.2f};cam.pos=w2+dr*(dr2?2.6f:-2.6f)+av*-2.2f+V{0,0,3.2f};}
  if(getenv("MOTEUR")&&mode=="burn"){vise=p+V{0,.9f,1.5f};cam.pos=p+V{-5.2f,6.2f,1.9f};}if(getenv("MOTEUR")&&mode=="droit"){vise=p+av*-3.f+V{0,0,1.4f};cam.pos=p+V{-7.5f,1.5f,2.4f};}if(mode=="rond"){vise=base+V{-6.5f,1,.5f};cam.pos=base+V{-6.5f,-14,6.f};}if(mode=="pneu"){vise=p+V{-.6f,-1.6f,.45f};cam.pos=p+(getenv("BIAIS")?V{-2.6f,-4.2f,1.0f}:V{-3.9f,-1.5f,.8f});}if(mode=="trafic"){vise=base+V{-6,8,1};cam.pos=base+V{8,-3,4};}
  V f=vise-cam.pos;f=f*(1/len(f));cam.avant=f;cam.droite=cross(f,V{0,0,1});cam.droite=cam.droite*(1/len(cam.droite));cam.haut=cross(cam.droite,f);cam.py=1/std::tan(.42f);cam.px=cam.py*H/W;float ne=.1f,fa2=5000;cam.b=-ne/(fa2-ne);cam.a=ne*fa2/(fa2-ne);
  bool img=(n%60==59)||n==0||n==29||n==89||(mode=="pneu"&&n>=119&&n<=140&&n%7==0)||(mode=="glisse"&&n>=150&&n<=300&&n%50==0);
  if(img||true){ // image de synthese (route + boites), une ligne sur deux si pas d'image voulue
   if(img)for(int y=0;y<H;y++){auto*pc_=(uint16_t*)(um+size_t(y)*pc);auto*pz=(float*)(um+size_t(pc)*H+size_t(y)*pd);for(int x=0;x<W;x++){float ux=((x+.5f)/W-.5f)/(.5f*cam.px),uy=(.5f-(y+.5f)/H)/(.5f*cam.py);V r=f+cam.droite*ux+cam.haut*uy;
    float z=1e9f;V c{.35f*lum,.5f*lum,.8f*lum};if(r.z<0){float tz=(base.z-cam.pos.z)/r.z;if(tz<900){z=tz;V w=cam.pos+r*tz;float da=std::fmod(std::abs(w.y),6.f)<3&&std::abs(w.x-base.x+3)<.08f?.6f:.13f;da*=.93f+.07f*std::sin(w.x*9)*std::sin(w.y*7);c={da*lum,da*lum,da*1.03f*lum};if(terre){float k=.20f+.03f*std::sin(w.x*3.1f)*std::sin(w.y*2.3f)+.02f*std::sin(w.x*11)*std::sin(w.y*9);c=sable?V{1.09f,.98f,.86f}*(k*2.2f*lum):nsol=="herbe"?V{.40f,.62f,.18f}*(k*.8f*lum):nsol=="gravier"?V{1.03f,1,.94f}*(k*1.3f*lum):nsol=="boue"?V{1.2f,.92f,.64f}*(k*.5f*lum):nsol=="neige"?V{.95f,1,1.06f}*(k*3.4f*lum):V{1.25f,.95f,.62f}*(k*lum);}if(nsol=="eau")c=c*.6f;if(nsol=="beton")c=c*1.9f;}}
    auto bo=[&](const Obstacle&vo,V co,bool arc=false){V o2=cam.pos-vo.centre;float lo=0,hi=1e9f;V ax[3]={vo.droite,vo.avant,{0,0,1}};float de[3]={vo.demiLarg,vo.demiLong,vo.genre==VEHICULE?.5f:vo.demiHaut};int fc=0;for(int i=0;i<3;i++){float a0=dot(o2,ax[i]),b0=dot(r,ax[i]);if(std::abs(b0)<1e-6f){if(std::abs(a0)>de[i])return;continue;}float t1=(-de[i]-a0)/b0,t2=(de[i]-a0)/b0;if(t1>t2)std::swap(t1,t2);if(t1>lo){lo=t1;fc=i;}hi=std::min(hi,t2);}if(lo<hi&&lo<z&&lo>0){if(arc&&fc==0){V h=cam.pos+r*lo;for(int k=0;k<4;k++){V e=h-s.roue[k]-V{0,0,.11f};float ey=dot(e,av);if(ey*ey+e.z*e.z<.43f*.43f){float zz=lo+.28f/std::max(.2f,std::abs(dot(r,dr)));V b2=cam.pos+r*zz;if(b2.z>base.z&&zz<z){z=zz;c=V{.015f,.015f,.015f}*lum;}return;}}}z=lo;float k=(fc==2?1.f:fc==1?.6f:.45f)*lum;c=co*k;}};
    static const bool avec_moteur=getenv("MOTEUR")!=nullptr;if(avec_moteur){Obstacle ca=s.moi;ca.genre=PERSONNE;ca.demiLarg=.93f;ca.demiHaut=.35f;ca.centre.z=base.z+.6f;bo(ca,{.35f,.05f,.05f},true);ca.demiHaut=.26f;ca.demiLong=.95f;ca.demiLarg=.8f;ca.centre=ca.centre+av*-.45f+V{0,0,.58f};bo(ca,{.10f,.12f,.14f});}else{Obstacle ca=s.moi;ca.demiLarg=.93f;bo(ca,{.62f,.62f,.64f},true);}bo(o,{.05f,.2f,.6f});for(size_t i=1;i<s.autres.size();i++)bo(s.autres[i],{.7f,.12f,.1f});
    for(int k=0;k<4;k++){V c0=s.roue[k]+V{0,0,.11f},q=cam.pos-c0;float qx=dot(q,dr),rx=dot(r,dr);V qa=q-dr*qx,ra=r-dr*rx;float A=dot(ra,ra),B=dot(qa,ra),C2=dot(qa,qa)-.33f*.33f,D=B*B-A*C2;if(D<=0)continue;float t0=(-B-std::sqrt(D))/A,t1=(-B+std::sqrt(D))/A,h0=(-.13f-qx)/rx,h1=(.13f-qx)/rx;if(h0>h1)std::swap(h0,h1);float e0=std::max(t0,h0);if(e0<std::min(t1,h1)&&e0>0&&e0<z){z=e0;V pt=qa+ra*e0;bool jante=h0>t0&&len(pt)<.23f;c=(jante?V{.45f,.45f,.47f}:V{.02f,.02f,.022f})*lum;}}
    pc_[x*4]=half(c.x);pc_[x*4+1]=half(c.y);pc_[x*4+2]=half(c.z);pc_[x*4+3]=half(1);pz[x]=z>1e8f?0.f:cam.a/z+cam.b;}}
   if(img){D3D12_TEXTURE_COPY_LOCATION a1{col.Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX},b1{up.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};b1.PlacedFootprint={0,{CF,(UINT)W,(UINT)H,1,pc}};auto ba=[&](ID3D12Resource*r,D3D12_RESOURCE_STATES x,D3D12_RESOURCE_STATES y){D3D12_RESOURCE_BARRIER b{};b.Transition={r,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,x,y};l->ResourceBarrier(1,&b);};
    static bool prem=true;if(!prem){ba(col.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);ba(dep.Get(),D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_DEST);}prem=false;l->CopyTextureRegion(&a1,0,0,0,&b1,nullptr);
    a1.pResource=dep.Get();b1.PlacedFootprint={UINT64(pc)*H,{DXGI_FORMAT_R32_TYPELESS,(UINT)W,(UINT)H,1,pd}};l->CopyTextureRegion(&a1,0,0,0,&b1,nullptr);ba(col.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);ba(dep.Get(),D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);}}
  ID3D12Resource*re=nullptr;
  std::vector<Tir> tirs(2);if(chaine){tirs[0].id=1+n/200;tirs[0].age=(n%200)*dt;tirs[0].pos=base+V{2,-7,0};if(float ou=float(atof(getenv("CHAINE")));ou!=1&&ou>0){tirs[0].id=1;tirs[0].age=n*dt-1;V d=vise-cam.pos;tirs[0].pos=cam.pos+d*ou;tirs[0].pos.z=base.z;} /* CHAINE=.45 : l'explosion entre la camera et la fumee ; 2 : derriere elle */tirs[0].n=1;tirs[0].impact[0]=tirs[0].pos;tirs[0].dir={};tirs[0].echelle=.25f;tirs[0].duree=14;
   if(atof(getenv("CHAINE"))!=1)tirs.resize(1);else{tirs[1].id=900;tirs[1].type=BRASIER;tirs[1].age=n*dt;tirs[1].pos=base+V{5,2,0};tirs[1].n=1;tirs[1].impact[0]=tirs[1].pos+V{0,0,.6f};tirs[1].dir={};tirs[1].echelle=.5f;tirs[1].duree=1e9f;}
   s.souffles=souffles_de(tirs,gb);}
  bool vis=mo.prepare(s,cam,W,H,apresDlss?DXGI_FORMAT_UNKNOWN:CF);
  if(profil&&vis){PP.clear();l->EndQuery(PQ,D3D12_QUERY_TYPE_TIMESTAMP,0);}
  if(chaine&&vis){
   Monde mon;mon.obstacles=s.autres;Obstacle mo_=s.moi;mon.obstacles.push_back(mo_);mon.souffles=souffles_de(tirs,gb);boules.prepare(tirs,W,H,gb,apresDlss?DXGI_FORMAT_UNKNOWN:CF);
   l->EndQuery(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);ID3D12Resource*im=col.Get();for(int i=0;i<2;i++){bool pn=i==1;if(pn)mo.calque=boules.calque(l.Get());if(apresDlss){if(pn)mo.apres(l.Get(),im,dep.Get(),out.Get(),true);else boules.apres(l.Get(),im,dep.Get(),out.Get(),tirs,cam,gb,mon);}
     else if(pn)im=mo.avant(l.Get(),im,dep.Get(),true,col.Get());else if(auto*q_=boules.avant(l.Get(),im,dep.Get(),tirs,cam,gb,mon))im=q_;}re=apresDlss?nullptr:im;
   l->EndQuery(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);l->ResolveQueryData(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,qr.Get(),0);}
  else if(vis){l->EndQuery(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);if(apresDlss)mo.apres(l.Get(),col.Get(),dep.Get(),out.Get(),true);else re=mo.avant(l.Get(),col.Get(),dep.Get(),true);l->EndQuery(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);l->ResolveQueryData(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,qr.Get(),0);}
  if(img&&re){D3D12_RESOURCE_BARRIER b{};b.Transition={re,0xffffffff,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_SOURCE};l->ResourceBarrier(1,&b);D3D12_TEXTURE_COPY_LOCATION a1{rb.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT},b1{re,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};a1.PlacedFootprint={0,{CF,(UINT)W,(UINT)H,1,pc}};l->CopyTextureRegion(&a1,0,0,0,&b1,nullptr);std::swap(b.Transition.StateBefore,b.Transition.StateAfter);l->ResourceBarrier(1,&b);}
  if(profil&&vis)l->ResolveQueryData(PQ,D3D12_QUERY_TYPE_TIMESTAMP,0,UINT(PP.size()+1),pr_.Get(),0);
  run();if(profil&&vis&&n>30){UINT64*t_;pr_->Map(0,nullptr,(void**)&t_);for(size_t i=0;i<PP.size();i++)PT[PP[i]]+=(t_[i+1]-t_[i])*1000./fr;pr_->Unmap(0,nullptr);PN++;}
  if(vis){UINT64*ts;qr->Map(0,nullptr,(void**)&ts);double ms=(ts[1]-ts[0])*1000./fr;qr->Unmap(0,nullptr);if(n>30){som+=ms;nb++;mx=std::max(mx,ms);}}
  if(img){if(!re){printf("image %d : pas de fumee (moteur en veille)\n",n);continue;}uint16_t*r;rb->Map(0,nullptr,(void**)&r);char nom[128];snprintf(nom,128,"out/%s%s_%03d.ppm",getenv("NOM")?getenv("NOM"):"",mode.c_str(),n);std::ofstream o2(nom,std::ios::binary);o2<<"P6\n"<<W<<" "<<H<<"\n255\n";std::vector<uint8_t> li(W*3);bool nan=false;
   for(int y=0;y<H;y++){auto*q2=(uint16_t*)((uint8_t*)r+size_t(y)*pc);for(int x=0;x<W;x++)for(int k=0;k<3;k++){uint16_t hh=q2[x*4+k];if((hh&0x7c00)==0x7c00)nan=true;float v=unhalf(hh)/lum*1.1f;v=v/(1+v*.45f);li[x*3+k]=uint8_t(255*std::pow(clamp01(v),1/2.2f));}o2.write((char*)li.data(),li.size());}rb->Unmap(0,nullptr);printf("image %d%s\n",n,nan?" VALEUR INVALIDE":"");}}
 if(profil&&PN){const char*N_[]={"Advect","Curl","Confine","Diverge","Clear1","Rouge","Noir","Project","Predict","Transport","TrailStep","OccTrail","OccFine","Noise","Light","Ambient","MarchCS","Compose","ComposeOut"};for(int i=0;i<19;i++)printf("%s %.3f  ",N_[i],PT[i]/PN);printf("\n");}
 if(nb)printf("%s %dx%d : GPU %.2f ms en moyenne, %.2f au pire\n",mode.c_str(),W,H,som/nb,mx);
 ComPtr<ID3D12InfoQueue> iq;if(SUCCEEDED(dev.As(&iq))){UINT64 n=iq->GetNumStoredMessages();int e=0;for(UINT64 i=0;i<n;i++){SIZE_T sz=0;iq->GetMessage(i,nullptr,&sz);std::vector<char> b(sz);auto*m=(D3D12_MESSAGE*)b.data();iq->GetMessage(i,m,&sz);if(m->Severity<=D3D12_MESSAGE_SEVERITY_WARNING){if(e++<8)printf("CONTROLE: %s\n",m->pDescription);}}printf("couche de controle : %d reproche(s)\n",e);}
}
