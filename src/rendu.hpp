// Moteur volumetrique : n'enregistre que des calculs dans la liste de commandes recue.
// Adapte de rendu.hpp (gta6-volumetric-drift-smoke) : signature racine, anneau de descripteurs,
// passe()/barrieres, avant()/apres() DLSS. Les formes sont calculees sur le processeur (forme.hpp),
// la matiere (fumee, chaleur, poussiere, combustible) est une simulation de fluide, une grille par effet.
#pragma once
#include <windows.h>
#include <d3d12.h>
#include <wrl/client.h>
#include <vector>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <string>
#include <algorithm>
#include <atomic>
#include <memory>
#include <thread>
#include "relief.hpp"
#include "shaders.h"
#include "commun.hpp"
#include "forme.hpp"
namespace boom {
using Microsoft::WRL::ComPtr;
struct F3{float x=0,y=0,z=0;F3()=default;F3(V v):x(v.x),y(v.y),z(v.z){}};
struct alignas(16) Const{ // memes champs, dans le meme ordre, que le cbuffer de boom.hlsl
 F3 VolO;float H;F3 Center;float Age;float Dt,Reset,Time,Seed;float WindX,WindY,Buoyancy,Vorticity;float FireRadius,Fade,Kind,Taille;
 float SmokeAmount,DustAmount,SmokeHalfLife,pad0;float FireBrightness,SmokeOpacity,SmokeBrightness,FlashPower;
 F3 CamPos;float DepthA;F3 CamRight;float Fx;F3 CamUp;float Fy;F3 CamFwd;float DepthB;
 float LowW,LowH,FullW,FullH;F3 LightDir;float ShadowStrength;float Image,Debug,NImp,NEtin;float Zone[4];float BombDir[4];
 F3 GridN;float Air;float Shift[4];float Nk0[4];float Nk1[4];float Imp[NB_BOMBES][4];Bombe Bo[NB_BOMBES];Jet Je[NB_JETS];Etincelle Et[NB_ETINCELLES];
 float NObs,NSouf,Force,SolGrille;float Obs[NB_OBSTACLES*4][4];float Souf[NB_SOUFFLES][4];float SoufV[NB_SOUFFLES][4];float Sol[4],Voute[4],Pous[4];};
static_assert(sizeof(Bombe)==48&&sizeof(Jet)==48&&sizeof(Etincelle)==32);
// repere local d'une grille : origine fixe au sol, x dans l'axe de la frappe
struct Repere{V o{},x{1,0,0},y{0,1,0};V vec(V v)const{return{dot(v,x),dot(v,y),v.z};}V loc(V p)const{return vec(p-o);}
 V monde(V p)const{return o+x*p.x+y*p.y+V{0,0,p.z};}};
struct Grille{Repere re;int nx=0,ny=0,nz=0;float h=1;bool air=false;V origine()const{return{-nx*h*.5f,-ny*h*.5f,air?-nz*h*.5f:-2*h};}}; // en l'air : centree
// La grille est taillee pour l'effet : assez fine pour la boule de feu, assez large pour tout contenir.
inline Grille grille_de(const Tir&t,const Reglages&g){Grille d;d.re.o=t.pos;
 if(t.type==TIR){d.air=true;d.nx=d.ny=d.nz=t.touche&&!t.pneu?48:64;d.h=t.pneu?.060f:t.touche?.056f:.034f;return d;}
 if(t.type==BRASIER){d.nx=d.ny=64;d.nz=128;d.h=.175f*t.echelle*2;return d;}
 float R=g.FireballRadius*t.echelle*g.PlumeScale;bool frappe=dot(t.dir,t.dir)>.5f;
 if(!frappe&&t.style[0]==ACCIDENT){d.nx=d.ny=d.nz=80;d.h=.064f+.0026f*std::clamp(t.force[0],3.f,16.f);return d;} // un choc : fin et bas
 if(!frappe){d.air=t.air;d.nx=d.ny=d.nz=80;d.h=R/10.5f;return d;}
 if(t.n>1){V a=t.impact[t.n-1]-t.impact[0];a.z=0;if(len(a)>1){d.re.x=a*(1/len(a));d.re.y={-d.re.x.y,d.re.x.x,0};}}
 float loin=0;for(int i=0;i<t.n&&i<NB_BOMBES;i++)loin=std::max(loin,std::abs(d.re.loc(t.impact[i]).x));
 d.ny=64;d.nz=64;d.h=std::max(R/9,2*(loin+3*R)/192);d.nx=std::clamp((int(2*(loin+3*R)/d.h)+15)/16*16,96,192);return d;}
struct Zone{float x0=1e9f,y0=1e9f,x1=-1e9f,y1=-1e9f;bool vide()const{return x1<=x0||y1<=y0;} // en fractions de l'image, 0 a 1
 void unir(const Zone&o){x0=std::min(x0,o.x0);y0=std::min(y0,o.y0);x1=std::max(x1,o.x1);y1=std::max(y1,o.y1);}
 void borner(){x0=std::max(x0,0.f);y0=std::max(y0,0.f);x1=std::min(x1,1.f);y1=std::min(y1,1.f);}};
inline constexpr int NB_VOLUMES=72; // emplacements ; en pratique c'est la memoire video qui decide (marge)
// Mailles de fluide en memoire (28,3 octets chacune, plus un jeu de textures de travail par taille). Leur nombre n'est
// borne que par la memoire video encore libre, relevee en cours de jeu (dlss.hpp, Moteur::marge) : quand elle manque,
// les effets les plus lointains et les plus anciens laissent leur place. DEPART : avant le premier releve.
// MINIMUM : garde quoi qu'il arrive (deux explosions). REPOS : textures inutilisees gardees pour la suite, 120 Mo : la reserve
// faite au chargement (echauffer), pour qu'une explosion n'ait presque jamais a en creer en plein jeu.
inline constexpr size_t DEPART=2500000,MINIMUM=1125000,REPOS=4400000;inline constexpr int64_t OCTETS=29;
struct Tex{ComPtr<ID3D12Resource> r;D3D12_RESOURCE_STATES s{};DXGI_FORMAT f{};bool d3=false;};
// Creer ou detruire une texture prend plusieurs millisecondes (bien plus si la memoire video est pleine) :
// jamais sur le fil d'affichage. "travaux" compte les fils en cours, a attendre avant de decharger le greffon.
inline std::atomic<int> travaux{0};
template<class F> void hors_affichage(F f){travaux++;std::thread([f=std::move(f)]()mutable{try{f();}catch(...){}{F fin=std::move(f);}travaux--;}).detach();}
inline HRESULT creer(ID3D12Device*dev,Tex&t,DXGI_FORMAT f,UINT w,UINT h,UINT d){D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};D3D12_RESOURCE_DESC r{};
 r.Dimension=d?D3D12_RESOURCE_DIMENSION_TEXTURE3D:D3D12_RESOURCE_DIMENSION_TEXTURE2D;r.Width=w;r.Height=h;r.DepthOrArraySize=UINT16(d?d:1);r.MipLevels=1;r.Format=f;r.SampleDesc.Count=1;r.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
 t.s=D3D12_RESOURCE_STATE_UNORDERED_ACCESS;t.f=f;t.d3=d!=0;return dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,t.s,nullptr,IID_PPV_ARGS(&t.r));}
struct Calque{ID3D12Resource*coul=nullptr,*loin=nullptr;float w=0,h=0;}; // explosions, feux et tirs d'une image : couleur, distance ; partie utilisee
struct Moteur{
 enum{NOISE,CHOU,LOW,LOWZ,LOIN,COPIE,NS};
 enum{VEL,ADV,CURL,FORCED,DIV,PA,MA,MB,PRED,OCC,LIGHT,NV};
 enum Pass{Noise,Chou,Ambient,Debut,Advect,Curl,Confine,Diverge,Clear1,Rouge,Noir,Project,Predict,Transport,OccFine,Light,BoomCS,NukeCS,FeuCS,Compose,ComposeOut,NP};
 static constexpr UINT RING=16,PAR=4864,CBT=(sizeof(Const)+255)&~255u,PAS_CB=CBT*(NB_VOLUMES+12+9+1),MAX_PAS=12,MAX_PETITS=9;
 struct Vol{uint64_t id=0;Tex t[NV];Grille gr;int tx=0,ty=0,tz=0;bool mPing=false,neuf=true;float simAge=0,demande=-1;V ancre;};
 static constexpr int DURABLES[]={VEL,MA,MB,PA,OCC,LIGHT},TEMPS[]={ADV,CURL,FORCED,DIV,PRED};
 // textures qui ne servent que pendant un pas : un seul jeu pour tous les volumes de meme taille
 struct Brouillon{int x=0,y=0,z=0;Tex t[5];};std::vector<Brouillon> brouillons;
 struct Commande{int x,y,z;bool travail=true; /* avec les textures de travail */Tex t[NV];HRESULT hr=S_OK;std::atomic<bool> finie{false};int age=0;};std::shared_ptr<Commande> commande;uint32_t refus=0;
 UINT64 frequence=0; // de l'horloge de la carte graphique
 // Finesse de l'image des volumes, en huitiemes : baisse quand le mod prend plus que son budget sur la carte graphique, puis remonte.
 std::atomic<int> cran{8};float cout=0;int attente=0;UINT ew=0,eh=0;
 void adapter(float ms,float budget){if(budget<=0||!(ms>=0)||ms>1000){cran=8;return;}cout+=(ms-cout)*.2f;if(attente>0){attente--;return;}
  if(cout>budget&&cran>4){cran--;attente=20;}else if(cout<budget*.55f&&cran<8){cran++;attente=90;}}
 bool synchrone=false; // banc d'essai : attendre les textures pour des images toujours identiques
 std::atomic<size_t> plafond{DEPART},tenues{0};std::atomic<bool> serre{false};std::atomic<int> montres{0}; // mailles permises, mailles en memoire ; memoire presque pleine ; volumes a l'image
 // "libre" : memoire video encore disponible ; "garder" : ce qu'on laisse au jeu (octets). Au-dessus, les volumes peuvent
 // s'ajouter ; juste en dessous, plus aucun de plus ; nettement en dessous, on en rend.
 void marge(int64_t libre,int64_t garder){int64_t t=int64_t(tenues.load()),a=libre>garder?(libre-garder)/OCTETS:libre>garder*2/3?0:(libre-garder*2/3)/OCTETS;
  plafond=size_t(std::max(int64_t(MINIMUM),t+a));serre=a<=0||serre&&libre<garder*3/2;}
 ComPtr<ID3D12Device> dev;ComPtr<ID3D12RootSignature> rs;ComPtr<ID3D12PipelineState> pso[NP];
 ComPtr<ID3D12DescriptorHeap> heap;UINT inc=0,ring=0,pos=0;ComPtr<ID3D12Resource> cb;uint8_t* map=nullptr;
 std::vector<std::pair<int,ComPtr<ID3D12Resource>>> tombe;Tex sh[NS];Vol vol[NB_VOLUMES];Tex ambiante;uint32_t mesure=0;bool mesure_faite=false;
 UINT fw=0,fh=0,lw=0,lh=0;bool ok=false,bruit=false;int pas_simules=0;std::string erreur;uint32_t image=0;int repos=0;
 ID3D12Resource*scene=nullptr,*prof=nullptr;
 void(*sonde)(ID3D12GraphicsCommandList*,int)=nullptr; // banc d'essai : appele apres chaque passe
 bool echec(const char*w,HRESULT h){char b[160];snprintf(b,160,"%s (0x%08X)",w,(unsigned)h);erreur=b;ok=false;return false;}
 void jeter(Tex&t){if(t.r)tombe.push_back({32,t.r});t.r.Reset();} // libere 32 images plus tard : la carte peut encore la lire
 bool tex(Tex&t,DXGI_FORMAT f,UINT w,UINT h,UINT d){jeter(t);HRESULT hr=creer(dev.Get(),t,f,w,h,d);return SUCCEEDED(hr)||echec("texture",hr);}
 bool init(ID3D12Device*d){dev=d;
  D3D12_DESCRIPTOR_RANGE ra[2]{{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,18,0,0,0},{D3D12_DESCRIPTOR_RANGE_TYPE_UAV,2,0,0,0}};D3D12_ROOT_PARAMETER rp[3]{};
  rp[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_CBV;for(int i=0;i<2;i++){rp[1+i].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;rp[1+i].DescriptorTable={1,&ra[i]};}
  D3D12_STATIC_SAMPLER_DESC sa[2]{};for(int i=0;i<2;i++){sa[i].Filter=D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;sa[i].AddressU=sa[i].AddressV=sa[i].AddressW=i?D3D12_TEXTURE_ADDRESS_MODE_WRAP:D3D12_TEXTURE_ADDRESS_MODE_CLAMP;sa[i].MaxLOD=D3D12_FLOAT32_MAX;sa[i].ShaderRegister=i;}
  D3D12_ROOT_SIGNATURE_DESC rd{3,rp,2,sa,D3D12_ROOT_SIGNATURE_FLAG_NONE};ComPtr<ID3DBlob> bl,er;
  auto ser=(PFN_D3D12_SERIALIZE_ROOT_SIGNATURE)GetProcAddress(LoadLibraryW(L"d3d12.dll"),"D3D12SerializeRootSignature");if(!ser)return echec("d3d12",0);
  HRESULT hr=ser(&rd,D3D_ROOT_SIGNATURE_VERSION_1,&bl,&er);if(FAILED(hr))return echec("signature",hr);
  if(FAILED(hr=dev->CreateRootSignature(0,bl->GetBufferPointer(),bl->GetBufferSize(),IID_PPV_ARGS(&rs))))return echec("signature",hr);
  struct{const void*p;size_t n;}co[NP]{
#define B(x) {g_##x,sizeof(g_##x)}
  B(Noise),B(Chou),B(Ambient),B(Debut),B(Advect),B(Curl),B(Confine),B(Diverge),B(Clear1),B(Rouge),B(Noir),B(Project),B(Predict),B(Transport),B(OccFine),B(Light),B(BoomCS),B(NukeCS),B(FeuCS),B(Compose),B(ComposeOut)};
#undef B
  for(int i=0;i<NP;i++){D3D12_COMPUTE_PIPELINE_STATE_DESC pd{};pd.pRootSignature=rs.Get();pd.CS={co[i].p,co[i].n};if(FAILED(hr=dev->CreateComputePipelineState(&pd,IID_PPV_ARGS(&pso[i]))))return echec("programme",hr);}
  D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,RING*PAR,D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,0};
  if(FAILED(hr=dev->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap))))return echec("descripteurs",hr);inc=dev->GetDescriptorHandleIncrementSize(hd.Type);
  D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_UPLOAD};D3D12_RESOURCE_DESC r{};r.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;r.Width=RING*PAS_CB;r.Height=r.DepthOrArraySize=r.MipLevels=1;r.SampleDesc.Count=1;r.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  if(FAILED(hr=dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&cb))))return echec("tampon",hr);cb->Map(0,nullptr,(void**)&map);
  if(!tex(sh[NOISE],DXGI_FORMAT_R16G16B16A16_FLOAT,64,64,64)||!tex(sh[CHOU],DXGI_FORMAT_R16G16B16A16_FLOAT,128,128,128))return false;return ok=true;}
 // Au chargement, sur notre propre file : un exemplaire de chaque effet est simule et dessine dans une petite image que personne ne voit.
 // La premiere vraie explosion ne paie plus la preparation des programmes par le pilote, et trouve ses textures deja faites.
 bool echauffer(){if(!ok)return false;ComPtr<ID3D12CommandQueue> q;ComPtr<ID3D12CommandAllocator> al;ComPtr<ID3D12GraphicsCommandList> l;ComPtr<ID3D12Fence> fe;D3D12_COMMAND_QUEUE_DESC qd{D3D12_COMMAND_LIST_TYPE_DIRECT};
  if(FAILED(dev->CreateCommandQueue(&qd,IID_PPV_ARGS(&q)))||FAILED(dev->CreateCommandAllocator(qd.Type,IID_PPV_ARGS(&al)))||FAILED(dev->CreateCommandList(0,qd.Type,al.Get(),nullptr,IID_PPV_ARGS(&l)))||FAILED(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fe))))return false;
  q->GetTimestampFrequency(&frequence);HANDLE ev=CreateEventW(nullptr,FALSE,FALSE,nullptr);if(!ev)return false;UINT64 n=0;Tex c,p;const UINT W=192,H=112;
  bool bon_=SUCCEEDED(creer(dev.Get(),c,DXGI_FORMAT_R16G16B16A16_FLOAT,W,H,0))&&SUCCEEDED(creer(dev.Get(),p,DXGI_FORMAT_R32_FLOAT,W,H,0));
  auto part=[&]{if(FAILED(l->Close()))return false;ID3D12CommandList*ls[]={l.Get()};q->ExecuteCommandLists(1,ls);if(FAILED(q->Signal(fe.Get(),++n)))return false;fe->SetEventOnCompletion(n,ev);if(WaitForSingleObject(ev,20000)!=WAIT_OBJECT_0)return false;return SUCCEEDED(al->Reset())&&SUCCEEDED(l->Reset(al.Get(),nullptr));};
  if(bon_){D3D12_RESOURCE_BARRIER b[2]{};int i=0;for(Tex*t:{&c,&p})b[i++].Transition={t->r.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,t->s,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};l->ResourceBarrier(2,b);
   Reglages g;Camera cam;cam.pos={0,-14,3};cam.droite={1,0,0};cam.avant={0,1,0};cam.haut={0,0,1};cam.py=2;cam.px=2.f*H/W;cam.a=.1f;std::vector<Tir> ti;uint64_t id=1;
   auto met=[&](int type,int style,V o,bool touche){Tir t;t.id=id++;t.type=type;t.pos=o;t.n=1;t.impact[0]=o;t.dir={};t.sens[0]={0,0,1};t.force[0]=1;t.echelle=type==FRAPPE?.4f:.5f;t.duree=100;t.style[0]=uint8_t(style);t.touche=touche;t.air=type==TIR;ti.push_back(t);};
   for(int i=0;i<4;i++)met(FRAPPE,i,{i*4-6.f,0,0},false);for(int i=0;i<2;i++)met(BRASIER,0,{i*4-2.f,2,.5f},false);met(TIR,0,{0,-9,2},false);for(int i=0;i<4;i++)met(TIR,0,{i*1.f,-9,2},true);met(NUCLEAIRE,0,{0,9000,0},false);
   const bool sy=synchrone;synchrone=true;plafond=8000000;
   for(int k=0;k<4&&bon_;k++){for(auto&t:ti)t.age=.02f+k/30.f;if(prepare(ti,W,H,g,DXGI_FORMAT_R16G16B16A16_FLOAT))avant(l.Get(),c.r.Get(),p.r.Get(),ti,cam,g);bon_=part();}
   synchrone=sy;plafond=DEPART;for(auto&v:vol){v.id=0;v.gr={};v.neuf=true;v.demande=-1;v.simAge=0;}scene=prof=nullptr;dernier=nullptr;mesure_faite=false;image=0;pas_simules=0;montres=0;{size_t t=0;for(auto&v:vol)t+=mailles(v.tx,v.ty,v.tz);tenues=t;}}
  CloseHandle(ev);return bon_;}
 // Les textures a la taille de l'image, faites a l'avance elles aussi.
 bool tailler(UINT W,UINT H_,const Reglages&g,DXGI_FORMAT copie){UINT nlw=std::max(64u,UINT(W*g.Resolution)),nlh=std::max(64u,UINT(H_*g.Resolution));
  if(!sh[LOW].r||nlw!=lw||nlh!=lh){lw=nlw;lh=nlh;if(!tex(sh[LOW],DXGI_FORMAT_R16G16B16A16_FLOAT,lw,lh,0)||!tex(sh[LOWZ],DXGI_FORMAT_R32_FLOAT,lw,lh,0)||!tex(sh[LOIN],DXGI_FORMAT_R16G16B16A16_FLOAT,lw,lh,0))return false;}
  if(copie!=DXGI_FORMAT_UNKNOWN&&(!sh[COPIE].r||fw!=W||fh!=H_||sh[COPIE].f!=copie)){if(!tex(sh[COPIE],copie,W,H_,0))return false;}fw=W;fh=H_;return true;}
 static size_t mailles(int x,int y,int z){return size_t(x)*y*z;}
 void liberer(Vol&v){for(int i=0;i<NV;i++)jeter(v.t[i]);v.tx=v.ty=v.tz=0;v.gr={};}
 // Choisit les effets simules et dessines, et rend la memoire des autres.
 void budget(std::vector<std::pair<Vol*,const Tir*>>&liste,const Camera&cam,const Reglages&g){
  struct C{Vol*v;const Tir*t;float note;};std::vector<C> c;for(auto&[v,t]:liste)if(t->type!=NUCLEAIRE){
   float note=len(t->pos-cam.pos)+(t->type==BRASIER||t->type==TIR?0:t->age*6)-(v->gr.nx?25.f:0); // deja en cours : prioritaire
   if(dot(t->dir,t->dir)>.5f)note-=1000; // la frappe d'abord
   c.push_back({v,t,note});}
  std::sort(c.begin(),c.end(),[](const C&a,const C&b){return a.note<b.note;});
  size_t total=0;std::vector<Vol*> pris;for(auto&x:c){Grille d=x.v->gr.nx?x.v->gr:grille_de(*x.t,g);size_t n=mailles(d.nx,d.ny,d.nz);if(total+n<=plafond){total+=n;pris.push_back(x.v);}}
  // memoire pleine : un nouvel effet reprend les textures de celui qu'il remplace, sans rien creer ni detruire
  for(auto&x:c){Vol&p=*x.v;if(p.tx||std::find(pris.begin(),pris.end(),&p)==pris.end())continue;Grille d=grille_de(*x.t,g);
   for(auto&v:vol)if(&v!=&p&&v.id&&v.tx==d.nx&&v.ty==d.ny&&v.tz==d.nz&&std::find(pris.begin(),pris.end(),&v)==pris.end()&&std::any_of(c.begin(),c.end(),[&](const C&k){return k.v==&v;})){
    for(int i:DURABLES)p.t[i]=std::move(v.t[i]);p.tx=v.tx;p.ty=v.ty;p.tz=v.tz;v.tx=v.ty=v.tz=0;v.gr={};v.neuf=true;v.demande=-1;break;}}
  auto garde=[&](Vol*v){return std::find(pris.begin(),pris.end(),v)!=pris.end();};
  // les textures des emplacements libres servent de reserve tant qu'il reste de la place
  size_t repos=0;for(auto&v:vol){if(garde(&v))continue;if(v.id){if(v.tx)liberer(v);v.gr={};v.neuf=true;v.demande=-1;continue;}if(!v.tx)continue;size_t n=mailles(v.tx,v.ty,v.tz);if(total+n<=plafond&&repos+n<=(serre?REPOS/2:REPOS)){total+=n;repos+=n;}else liberer(v);}
  {size_t n=0;for(auto&v:vol)n+=mailles(v.tx,v.ty,v.tz);tenues=n;montres=int(pris.size());}
  for(size_t i=0;i<brouillons.size();){auto&b=brouillons[i];bool sert=false;for(auto&v:vol)sert|=v.tx==b.x&&v.ty==b.y&&v.tz==b.z;if(sert){i++;continue;}for(auto&t:b.t)jeter(t);brouillons.erase(brouillons.begin()+i);}
  std::erase_if(liste,[&](auto&p){return p.second->type!=NUCLEAIRE&&!garde(p.first);});}
 Brouillon*brouillon(int x,int y,int z){for(auto&b:brouillons)if(b.x==x&&b.y==y&&b.z==z)return&b;return nullptr;}
 static void fabriquer(ID3D12Device*dev,Commande&k){const auto q=DXGI_FORMAT_R16G16B16A16_FLOAT,r=DXGI_FORMAT_R16_FLOAT;auto f=[&](int i,DXGI_FORMAT ft,int d){if(SUCCEEDED(k.hr))k.hr=creer(dev,k.t[i],ft,k.x/d,k.y/d,k.z/d);};
  for(int i:{VEL,MA,MB})f(i,q,1);if(k.travail){for(int i:{ADV,CURL,FORCED,PRED})f(i,q,1);f(DIV,r,1);}f(PA,DXGI_FORMAT_R32_FLOAT,1);f(OCC,DXGI_FORMAT_R8_UNORM,8);f(LIGHT,r,2);k.finie=true;}
 // Textures d'une grille, gardees tant que la taille ne change pas. Faux : pas encore pretes, redemander a l'image suivante.
 bool allouer(Vol&v){auto&d=v.gr;if(v.t[VEL].r&&v.tx==d.nx&&v.ty==d.ny&&v.tz==d.nz)return true;
  if(!commande){if(image<refus)return false;commande=std::make_shared<Commande>();commande->x=d.nx;commande->y=d.ny;commande->z=d.nz;commande->travail=!brouillon(d.nx,d.ny,d.nz);if(synchrone)fabriquer(dev.Get(),*commande);else hors_affichage([d_=dev,k=commande]{fabriquer(d_.Get(),*k);});}
  if(!commande->finie)return false;if(FAILED(commande->hr)){commande.reset();refus=image+120;return false;} // plus de memoire : nouvel essai dans deux secondes
  if(commande->x!=d.nx||commande->y!=d.ny||commande->z!=d.nz)return false;
  if(!commande->travail&&!brouillon(d.nx,d.ny,d.nz)){hors_affichage([k=std::move(commande)]{});commande.reset();return false;} // les textures de travail ont ete rendues entre-temps
  for(int i:DURABLES){jeter(v.t[i]);v.t[i]=std::move(commande->t[i]);}
  if(!brouillon(d.nx,d.ny,d.nz)){Brouillon b;b.x=d.nx;b.y=d.ny;b.z=d.nz;for(int i=0;i<5;i++)b.t[i]=std::move(commande->t[TEMPS[i]]);brouillons.push_back(std::move(b));}
  if(!synchrone)hors_affichage([k=std::move(commande)]{});commande.reset();v.tx=d.nx;v.ty=d.ny;v.tz=d.nz;return true;}
 static DXGI_FORMAT lisible(DXGI_FORMAT f){switch(f){case DXGI_FORMAT_R16G16B16A16_TYPELESS:return DXGI_FORMAT_R16G16B16A16_FLOAT;case DXGI_FORMAT_R32G32B32A32_TYPELESS:return DXGI_FORMAT_R32G32B32A32_FLOAT;
  case DXGI_FORMAT_R32_TYPELESS:case DXGI_FORMAT_D32_FLOAT:return DXGI_FORMAT_R32_FLOAT;case DXGI_FORMAT_R32G8X24_TYPELESS:case DXGI_FORMAT_D32_FLOAT_S8X24_UINT:return DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
  case DXGI_FORMAT_R24G8_TYPELESS:case DXGI_FORMAT_D24_UNORM_S8_UINT:return DXGI_FORMAT_R24_UNORM_X8_TYPELESS;case DXGI_FORMAT_R16_TYPELESS:case DXGI_FORMAT_D16_UNORM:return DXGI_FORMAT_R16_UNORM;
  case DXGI_FORMAT_R10G10B10A2_TYPELESS:return DXGI_FORMAT_R10G10B10A2_UNORM;case DXGI_FORMAT_R8G8B8A8_TYPELESS:return DXGI_FORMAT_R8G8B8A8_UNORM;default:return f;}}
 D3D12_CPU_DESCRIPTOR_HANDLE cpu(UINT i){auto h=heap->GetCPUDescriptorHandleForHeapStart();h.ptr+=SIZE_T(ring*PAR+i)*inc;return h;}
 D3D12_GPU_DESCRIPTOR_HANDLE gpu(UINT i){auto h=heap->GetGPUDescriptorHandleForHeapStart();h.ptr+=UINT64(ring*PAR+i)*inc;return h;}
 void srv(ID3D12Resource*r,DXGI_FORMAT f,bool d3){D3D12_SHADER_RESOURCE_VIEW_DESC d{};d.Format=f;d.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  if(d3){d.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE3D;d.Texture3D.MipLevels=1;}else{d.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;d.Texture2D.MipLevels=1;}dev->CreateShaderResourceView(r,&d,cpu(pos++));}
 void lectures(ID3D12GraphicsCommandList*l,Vol&v,int mat){UINT b=pos;const auto H4=DXGI_FORMAT_R16G16B16A16_FLOAT,H1=DXGI_FORMAT_R16_FLOAT;
  srv(sh[NOISE].r.Get(),H4,true);srv(sh[CHOU].r.Get(),H4,true);
  srv(scene,scene?lisible(scene->GetDesc().Format):H4,false);srv(prof,prof?lisible(prof->GetDesc().Format):DXGI_FORMAT_R32_FLOAT,false);
  srv(sh[LOW].r.Get(),H4,false);srv(sh[LOWZ].r.Get(),DXGI_FORMAT_R32_FLOAT,false);srv(ambiante.r.Get(),DXGI_FORMAT_R32G32B32A32_FLOAT,true);
  int o[]={VEL,ADV,CURL,FORCED,DIV,PA,mat,PRED,OCC,LIGHT};DXGI_FORMAT f[]={H4,H4,H4,H4,H1,DXGI_FORMAT_R32_FLOAT,H4,H4,DXGI_FORMAT_R8_UNORM,H1};
  for(int i=0;i<10;i++)srv(v.t[o[i]].r.Get(),f[i],true);srv(carte.r.Get(),DXGI_FORMAT_R32G32B32A32_FLOAT,false);l->SetComputeRootDescriptorTable(1,gpu(b));}
 void passe(ID3D12GraphicsCommandList*l,Vol&v,Pass p,std::initializer_list<Tex*> out,UINT x,UINT y,UINT z,ID3D12Resource*ext=nullptr){
  D3D12_RESOURCE_BARRIER ba[NV+NS+3];UINT n=0;
  auto tr=[&](Tex&t){if(!t.r)return;auto s=std::find(out.begin(),out.end(),&t)!=out.end()?D3D12_RESOURCE_STATE_UNORDERED_ACCESS:D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
   if(t.s==s){if(s==D3D12_RESOURCE_STATE_UNORDERED_ACCESS){ba[n]={};ba[n].Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;ba[n++].UAV.pResource=t.r.Get();}return;}
   ba[n]={};ba[n].Transition={t.r.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,t.s,s};t.s=s;n++;};
  for(auto&t:v.t)tr(t);for(auto&t:sh)tr(t);tr(ambiante);
  if(ext){ba[n]={};ba[n].Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;ba[n++].UAV.pResource=ext;}
  if(n)l->ResourceBarrier(n,ba);UINT b=pos;D3D12_UNORDERED_ACCESS_VIEW_DESC d{};
  auto uav=[&](ID3D12Resource*r,DXGI_FORMAT f,bool d3){d={};d.Format=f;if(d3){d.ViewDimension=D3D12_UAV_DIMENSION_TEXTURE3D;d.Texture3D.WSize=UINT(-1);}else d.ViewDimension=D3D12_UAV_DIMENSION_TEXTURE2D;dev->CreateUnorderedAccessView(r,nullptr,&d,cpu(pos++));};
  if(ext)uav(ext,lisible(ext->GetDesc().Format),false);for(Tex*t:out)uav(t->r.Get(),t->f,t->d3);while(pos<b+2)uav(nullptr,DXGI_FORMAT_R16_FLOAT,false);
  l->SetComputeRootDescriptorTable(2,gpu(b));l->SetPipelineState(pso[p].Get());l->Dispatch(x,y,z);if(sonde)sonde(l,p);if(ext){D3D12_RESOURCE_BARRIER u{};u.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;u.UAV.pResource=ext;l->ResourceBarrier(1,&u);}}
 void constantes(ID3D12GraphicsCommandList*l,int slot,const Const&c){size_t o=size_t(ring)*PAS_CB+size_t(slot)*CBT;memcpy(map+o,&c,sizeof c);l->SetComputeRootConstantBufferView(0,cb->GetGPUVirtualAddress()+o);}
 // Un pas de la simulation d'une grille.
 void simule(ID3D12GraphicsCommandList*l,Vol&v,UINT iter){
  const UINT x=v.gr.nx/8,y=v.gr.ny/8,z=v.gr.nz/8;int m0=v.mPing?MB:MA,m1=v.mPing?MA:MB;auto&t=v.t;Brouillon*br=brouillon(v.tx,v.ty,v.tz);if(!br)return;for(int i=0;i<5;i++)std::swap(v.t[TEMPS[i]],br->t[i]);
  lectures(l,v,m0);if(v.neuf){passe(l,v,Clear1,{&t[PA]},x,y,z);}
  passe(l,v,Advect,{&t[ADV]},x,y,z);passe(l,v,Curl,{&t[CURL]},x,y,z);passe(l,v,Confine,{&t[FORCED]},x,y,z);passe(l,v,Diverge,{&t[DIV]},x,y,z);
  // la pression du pas precedent sert de depart : moins d'iterations pour le meme resultat
  // la pression est alors en ecriture : la table ne doit plus la presenter en lecture pendant le solveur
  for(UINT i=0;i<std::max(2u,iter*3/8);i++){passe(l,v,Rouge,{&t[PA]},x/2,y,z);passe(l,v,Noir,{&t[PA]},x/2,y,z);}
  passe(l,v,Project,{&t[VEL]},x,y,z);passe(l,v,Predict,{&t[PRED]},x,y,z);passe(l,v,Transport,{&t[m1]},x,y,z);
  lectures(l,v,m1);passe(l,v,OccFine,{&t[OCC]},x/2,y/2,z/2);passe(l,v,Light,{&t[LIGHT]},x/2,y/2,z/2);v.mPing=!v.mPing;v.neuf=false;for(int i=0;i<5;i++)std::swap(v.t[TEMPS[i]],br->t[i]);}
 Tex carte;ComPtr<ID3D12Resource> envoi[3];int tour_envoi=0;std::shared_ptr<const Relief> relief;uint64_t relief_id=0;float relief_age=-1,relief_pas=0; // hauteurs du terrain, envoyees une fois par bombe
 // Envoie la carte des hauteurs a la carte graphique. Arrivee en cours de route, elle s'applique peu a peu : le nuage ne saute pas.
 void poserRelief(ID3D12GraphicsCommandList*l,const Tir&t){if(relief_id!=t.id){relief.reset();relief_id=t.id;relief_age=-1;}
  if(!t.relief||t.relief==relief||!t.relief->pret||!t.relief->valide)return;constexpr UINT N=Relief::N,P=(N*16+255)&~255u;
  if(!carte.r&&FAILED(creer(dev.Get(),carte,DXGI_FORMAT_R32G32B32A32_FLOAT,N,N,0)))return;auto&e=envoi[tour_envoi];
  if(!e){D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_UPLOAD};D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;d.Width=UINT64(P)*N;d.Height=d.DepthOrArraySize=d.MipLevels=1;d.SampleDesc.Count=1;d.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
   if(FAILED(dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&e))))return;}
  uint8_t*m;if(FAILED(e->Map(0,nullptr,(void**)&m)))return;for(UINT y=0;y<N;y++)memcpy(m+size_t(y)*P,&t.relief->t[size_t(y)*N*4],N*16);e->Unmap(0,nullptr);
  auto vers=[&](D3D12_RESOURCE_STATES s){D3D12_RESOURCE_BARRIER b{};b.Transition={carte.r.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,carte.s,s};if(carte.s!=s)l->ResourceBarrier(1,&b);carte.s=s;};vers(D3D12_RESOURCE_STATE_COPY_DEST);
  D3D12_TEXTURE_COPY_LOCATION a{carte.r.Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX},b{e.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};b.PlacedFootprint={0,{DXGI_FORMAT_R32G32B32A32_FLOAT,N,N,1,P}};l->CopyTextureRegion(&a,0,0,0,&b,nullptr);vers(D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  tour_envoi=(tour_envoi+1)%3;if(!relief)relief_age=t.age<1?-10.f:t.age;relief=t.relief;}
 void constantesRelief(Const&c,const Tir&t){memset(&c.Bo[0],0,32);if(!relief||relief_id!=t.id)return;auto&r=*relief; // tout a zero : terrain plat
 float k=std::clamp((t.age-relief_age)/4,0.f,1.f);k=k*k*(3-2*k);
  float a[4]={r.x0-t.pos.x,r.y0-t.pos.y,1/(r.pas*Relief::N),k},b[4]={std::max(600.f,5*std::max(-r.mn,r.mx)),std::min(0.f,r.mn),std::max(0.f,r.mx),r.pas};memcpy(&c.Bo[0],a,16);memcpy((char*)&c.Bo[0]+16,b,16);}
 // Associe les explosions du jeu aux volumes ; rend les volumes visibles, du plus loin au plus proche.
 std::vector<std::pair<Vol*,const Tir*>> associer(const std::vector<Tir>&tirs,V cam,const Reglages&g){
  for(auto&v:vol){bool vu=false;for(auto&t:tirs)vu|=v.id==t.id;if(!vu)v.id=0;}
  std::vector<std::pair<Vol*,const Tir*>> r;
  for(auto&t:tirs){Vol*v=nullptr;for(auto&c:vol)if(c.id==t.id){v=&c;break;}
   if(!v){ // de preference un emplacement dont les textures ont deja la bonne taille
    if(t.type!=NUCLEAIRE){Grille d=grille_de(t,g);for(auto&c:vol)if(!c.id&&c.tx==d.nx&&c.ty==d.ny&&c.tz==d.nz){v=&c;break;}}
    if(!v)for(auto&c:vol)if(!c.id&&!c.tx){v=&c;break;}
    if(!v)for(auto&c:vol)if(!c.id){v=&c;break;}
    if(v){v->id=t.id;v->neuf=true;v->simAge=t.age;v->demande=-1;v->gr={};}}
   if(v)r.push_back({v,&t});}
  std::sort(r.begin(),r.end(),[&](auto&a,auto&b){return len(a.second->pos-cam)>len(b.second->pos-cam);});return r;}
 // les textures jetees sont detruites 32 images plus tard (la carte peut encore les lire), hors du fil d'affichage
 static void menage(std::vector<std::pair<int,ComPtr<ID3D12Resource>>>&tombe){std::vector<ComPtr<ID3D12Resource>> m;for(size_t i=0;i<tombe.size();)if(--tombe[i].first<=0){m.push_back(std::move(tombe[i].second));tombe.erase(tombe.begin()+i);}else i++;if(!m.empty())hors_affichage([m=std::move(m)]()mutable{m.clear();});}
 // Rend vrai s'il y a quelque chose a dessiner. Fait le menage des textures jetees.
 bool prepare(const std::vector<Tir>&tirs,UINT W,UINT H_,const Reglages&g,DXGI_FORMAT copie){
  menage(tombe);if(commande&&commande->finie&&++commande->age>30){hors_affichage([k=std::move(commande)]{});commande.reset();} // l'effet qui l'attendait a disparu
  // au repos : la reserve reste, sauf si la memoire video manque au jeu
  if(tirs.empty()){montres=0;repos++;if(serre&&repos>300&&tenues>0){tenues=0;for(auto&v:vol){liberer(v);v.id=0;}for(auto&b:brouillons)for(auto&t:b.t)jeter(t);brouillons.clear();mesure_faite=false;}return false;}repos=0;
  if(!tailler(W,H_,g,copie))return false;const UINT k=UINT(cran.load());ew=std::max(64u,lw*k/8);eh=std::max(64u,lh*k/8);return true;} // la partie utilisee des textures suit la finesse
 static void constantesDe(Const&c,const Tir&t,const Grille&d,V ancre,const Camera&cam,const Reglages&g){c=Const{};bool nuc=t.type==NUCLEAIRE,feu=t.type==BRASIER;
  Repere re=d.re;re.o=ancre;if(nuc)re={};
  c.Age=t.age;c.Time=std::fmod(t.age,600.f);c.Seed=float(t.id%97)*1.37f;c.Taille=t.echelle;c.Kind=t.type==TIR?2.f:feu?1.f:0.f;c.pad0=feu?(t.flaque?1.f:0.f):t.chauffe;V vent=re.vec({g.WindX,g.WindY,0});c.WindX=vent.x;c.WindY=vent.y;c.Buoyancy=g.Buoyancy;c.Vorticity=g.Vorticity;
  c.FireRadius=g.FireballRadius*t.echelle*g.PlumeScale;c.SmokeAmount=g.SmokeDensity;c.DustAmount=g.DustDensity;c.SmokeHalfLife=g.SmokeHalfLife;
  c.FireBrightness=g.FireBrightness;c.SmokeOpacity=g.SmokeOpacity;c.SmokeBrightness=g.SmokeBrightness;c.FlashPower=g.FlashPower;
  float duree=t.duree>0?t.duree:nuc?g.NukeDuration:g.PlumeDuration;c.Fade=std::clamp((duree-t.age)/(feu?6:std::max(1.f,duree*(nuc?.3f:.18f))),0.f,1.f);
  c.Center=re.loc(t.pos);c.H=d.h;if(!nuc){c.VolO=d.origine();c.GridN=V{float(d.nx),float(d.ny),float(d.nz)};}
  V dir=re.vec(t.dir);c.BombDir[0]=dir.x;c.BombDir[1]=dir.y;c.BombDir[2]=dir.z;c.BombDir[3]=dot(t.dir,t.dir)>.5f?1.f:0.f;
  c.Air=t.air?1.f:0.f;c.NImp=float(t.n);for(int i=0;i<t.n&&i<NB_BOMBES;i++){V p=re.loc(t.impact[i]);c.Imp[i][0]=p.x;c.Imp[i][1]=p.y;c.Imp[i][2]=p.z;c.Imp[i][3]=t.quand[i];}
  if(nuc){c.pad0=g.NukeFog;c.FireRadius=g.FireballRadius;Nuke n=nuke_etat(t.kt,t.age);c.Nk0[0]=n.feu;c.Nk0[1]=n.hauteur;c.Nk0[2]=n.chapeau;c.Nk0[3]=n.pied;c.Nk1[0]=n.poussiere;c.Nk1[1]=n.choc;c.Nk1[2]=n.chaleur;c.Nk1[3]=nuke_feu_max(t.kt);}
  else{static thread_local Formes F;F=Formes{};
   if(t.type==TIR){eclats(F,t);F.n[0].teinte=t.teinte;}else if(feu){gouttes(F,t);braises(F,t,g,t.echelle*2,c.Time);}else for(int i=0;i<t.n&&i<NB_BOMBES;i++)former(F,i,t,g);
   // tout passe dans le repere de la grille
   for(auto&q:F.j)if(q.r>0){q.a=re.loc(q.a);q.b=re.loc(q.b);}for(int i=0;i<F.ne;i++){F.e[i].p=re.loc(F.e[i].p);F.e[i].queue=re.vec(F.e[i].queue);}
   memcpy(c.Bo,F.n,sizeof F.n);memcpy(c.Je,F.j,sizeof F.j);memcpy(c.Et,F.e,sizeof F.e);c.NEtin=float(F.ne);
   if(t.type==TIR)for(int i=0;i<t.n&&i<NB_BOMBES;i++){Jet&q=c.Je[i*PAR_JETS];q.a=re.vec(t.sens[i]);q.r=t.force[i];q.chaleur=t.pneu?2.f:t.touche?1.f:0.f;if(t.pneu)q.b=re.loc({t.pos.x,t.pos.y,t.sol});}}
  c.CamPos=re.loc(cam.pos);c.CamRight=re.vec(cam.droite);c.CamUp=re.vec(cam.haut);c.CamFwd=re.vec(cam.avant);c.Fx=.5f*cam.px;c.Fy=.5f*cam.py;c.DepthA=cam.a;c.DepthB=cam.b;
  {V l=g.ciel.dir;c.LightDir=re.vec(l*(1/std::max(.01f,len(l))));auto met=[](float*f,V v,float w){f[0]=v.x;f[1]=v.y;f[2]=v.z;f[3]=w;};met(c.Sol,g.ciel.soleil,g.ciel.halo);met(c.Voute,g.ciel.ciel,0);if(t.eau)met(c.Pous,{.54f,.60f,.63f},1);else met(c.Pous,{.24f,.19f,.14f},0);}c.ShadowStrength=1.2f;c.Debug=g.Debug;}
 // Vehicules, personnes et ondes de choc qui bousculent la fumee de cette grille. "retard" : temps ecoule depuis la fin du pas.
 static void bousculer(Const&c,const Tir&t,const Grille&d,V ancre,const Monde&mo,float dt,float retard,const Reglages&g){
  c.Force=g.SmokeInteraction;c.NObs=c.NSouf=0;if(c.Force<=0)return;Repere re=d.re;re.o=ancre;V o=d.origine(),mi=o+V{d.nx*d.h,d.ny*d.h,d.nz*d.h}*.5f;c.SolGrille=t.air?-1e4f:re.loc(t.pos).z;
  struct P{float d;const Obstacle*o;V l;};static thread_local std::vector<P> pr;pr.clear();
  for(auto&a:mo.obstacles){V l=re.loc(a.centre),e=l-mi;float h=a.genre==HELICO?35.f:4.f,x=a.genre==HELICO?14.f:9.f;
   if(std::abs(e.x)>d.nx*d.h*.5f+x||std::abs(e.y)>d.ny*d.h*.5f+x||e.z<-d.nz*d.h*.5f-4||e.z>d.nz*d.h*.5f+h)continue;
   bool source=false; // ce qui brule ou vient d'exploser n'est pas un obstacle : c'est de la que sort la fumee
   for(int i=0;i<t.n&&i<NB_BOMBES;i++){float q=len(a.centre-t.impact[i]);if(t.type==TIR)source|=q<(a.genre==PERSONNE?.5f:a.demiLong+.6f);else if(t.type==BRASIER)source|=q<(a.genre==PERSONNE?.8f:2.2f);else source|=t.age-t.quand[i]<.7f&&q<c.FireRadius*1.3f+a.demiLong;}
   if(!source)pr.push_back({len(e),&a,l});}
  std::sort(pr.begin(),pr.end(),[](const P&a,const P&b){return a.d<b.d;});int n=0;auto met=[](float*f,V v,float w){f[0]=v.x;f[1]=v.y;f[2]=v.z;f[3]=w;};
  for(auto&p:pr){if(n>=NB_OBSTACLES)break;met(c.Obs[n*4],p.l,p.o->demiLarg);met(c.Obs[n*4+1],re.vec(p.o->droite),p.o->demiLong);met(c.Obs[n*4+2],re.vec(p.o->avant),p.o->demiHaut);met(c.Obs[n*4+3],re.vec(p.o->vitesse),float(p.o->genre));n++;}
  c.NObs=float(n);n=0;for(Souffle s:mo.souffles){if(n>=NB_SOUFFLES)break;if(s.id==t.id)continue;s.age-=retard;float part=souffle_part(s,dt);if(part<=0)continue;V l=re.loc(s.pos);if(len(l-mi)>s.portee+d.nx*d.h)continue;met(c.Souf[n],l,s.portee);c.SoufV[n][0]=s.vitesse*part*c.Force;n++;}
  c.NSouf=float(n);}
 // Partie de l'image couverte par une sphere (vide si elle est derriere la camera).
 static Zone vue(const Camera&cam,V p,float r){V d=p-cam.pos;float z=dot(d,cam.avant);if(z+r<=0)return{};if(z-r<.05f*r+.05f)return{0,0,1,1};
  float x=dot(d,cam.droite),y=dot(d,cam.haut),fx=.5f*cam.px,fy=.5f*cam.py;Zone o;auto mi=[&](float a){return std::min(a/(z-r),a/(z+r));};auto ma=[&](float a){return std::max(a/(z-r),a/(z+r));};
  o.x0=.5f+fx*mi(x-r);o.x1=.5f+fx*ma(x+r);o.y0=.5f-fy*ma(y+r);o.y1=.5f-fy*mi(y-r);o.borner();return o.vide()?Zone{}:o;}
 // La boite de la grille a l'ecran.
 static Zone vueBoite(const Camera&cam,const Repere&re,const Grille&d){Zone o;int derriere=0;V mn=d.origine();
  for(int k=0;k<8;k++){V p=re.monde({mn.x+(k&1?d.nx*d.h:0),mn.y+(k&2?d.ny*d.h:0),mn.z+(k&4?d.nz*d.h:0)})-cam.pos;float z=dot(p,cam.avant);if(z<.3f){derriere++;continue;}
   float x=.5f+.5f*cam.px*dot(p,cam.droite)/z,y=.5f-.5f*cam.py*dot(p,cam.haut)/z;o.unir({x,y,x+1e-5f,y+1e-5f});}
  if(derriere==8)return{};if(derriere)return{0,0,1,1};o.borner();return o.vide()?Zone{}:o;}
 static Zone zoneDe(const Const&c,const Tir&t,const Vol&v,const Camera&cam){const Zone tout{0,0,1,1};
  if(t.type==NUCLEAIRE){if(c.Nk1[2]>.05f||t.age<40)return tout;float haut=c.Nk0[1]+c.Nk0[2]*1.2f+100,larg=std::max(c.Nk0[2]*1.45f,c.Nk1[0]*2.65f)+60,k=std::min(t.age,600.f)*.6f;
   return vue(cam,t.pos+V{c.WindX*k*.5f,c.WindY*k*.5f,haut*.5f},std::sqrt(larg*larg*2+haut*haut*.25f)+k*2);}
  Repere re=v.gr.re;re.o=v.ancre;Zone z=vueBoite(cam,re,v.gr);
  if(t.type==TIR){if(!t.touche)for(int i=0;i<t.n;i++)if(t.age-t.quand[i]<.06f)z.unir(vue(cam,t.impact[i],3));for(int i=0;i<int(c.NEtin);i++)z.unir(vue(cam,re.monde(c.Et[i].p),.1f));return z;}
  if(t.type==BRASIER){for(int i=0;i<t.n;i++)z.unir(vue(cam,t.impact[i],10*t.echelle*2));return z;}
  for(int i=0;i<t.n;i++){float a=t.age-t.quand[i];if(c.BombDir[3]>.5f&&a<1.6f)return tout;if(a<=0)continue;float R=c.Bo[i].rayon;
   if(c.Bo[i].lueur>0||c.Bo[i].coup>.01f)z.unir(vue(cam,t.impact[i]+V{0,0,R*.8f},R*9));}
  for(int i=0;i<int(c.NEtin);i++)z.unir(vue(cam,re.monde(c.Et[i].p),.5f));return z;}
 void debut(ID3D12GraphicsCommandList*l){ring=(ring+1)%RING;pos=0;ID3D12DescriptorHeap*h[]={heap.Get()};l->SetDescriptorHeaps(1,h);l->SetComputeRootSignature(rs.Get());}
 // Les deux textures de bruit, calculees une seule fois, avant toute explosion.
 void bruits(ID3D12GraphicsCommandList*l){if(bruit||!ok)return;scene=prof=nullptr;debut(l);Const c{};constantes(l,0,c);lectures(l,vol[0],MA);
  passe(l,vol[0],Noise,{&sh[NOISE]},8,8,8);passe(l,vol[0],Chou,{&sh[CHOU]},16,16,16);bruit=true;}
 void dessine(ID3D12GraphicsCommandList*l,const std::vector<Tir>&tirs,const Camera&cam,const Reglages&g,const Monde&mo){
  dernier=nullptr;auto*sc=scene,*pr=prof;bruits(l);scene=sc;prof=pr;debut(l);auto liste=associer(tirs,cam.pos,g);budget(liste,cam,g);image++;static Const c;
  // 1. preparer les grilles et choisir celles qui avancent, les plus en retard d'abord : deux par image, davantage quand il y en a beaucoup
  struct A{Vol*v;const Tir*t;float retard;};std::vector<A> a_faire;
  for(auto&[v,t]:liste){
   if(!ambiante.r&&!tex(ambiante,DXGI_FORMAT_R32G32B32A32_FLOAT,1,1,1))return;
   if(t->type==NUCLEAIRE)continue;
   if(!v->gr.nx){if(v->demande<0)v->demande=t->age;v->gr=grille_de(*t,g);v->ancre=t->pos;if(!allouer(*v)){v->gr={};continue;}v->simAge=std::max(v->demande,t->age-.2f);} // les textures arrivent une ou deux images plus tard : on rattrape
   bool commence=false;for(int i=0;i<t->n&&i<NB_BOMBES;i++)commence|=t->age>=t->quand[i]-1/30.f;
   if(!commence){v->simAge=v->demande=t->age;continue;} // les bombes tombent encore : rien a simuler
   if(t->age-v->simAge>.4f)v->simAge=t->age-.066f;
   float retard=t->age-v->simAge;Repere re=v->gr.re;re.o=v->ancre;
   bool visible=!vueBoite(cam,re,v->gr).vide();
   if(v->neuf)a_faire.push_back({v,t,1e3f});else if(retard>=(visible?1/30.f:.1f))a_faire.push_back({v,t,visible?retard*2:retard});}
  std::sort(a_faire.begin(),a_faire.end(),[](const A&a,const A&b){return a.retard>b.retard;});
  int k=0;
  UINT nb_grands=0;for(auto&p:liste)nb_grands+=p.second->type==FRAPPE||p.second->type==BRASIER;
  const UINT quota=std::clamp((nb_grands+1)/2,2u,MAX_PAS);const float pas_max=nb_grands>8?.1f:1/15.f;UINT grands=0,petits=0;
  for(size_t n=0;n<a_faire.size();n++){auto&v=*a_faire[n].v;const Tir&t=*a_faire[n].t;if(t.type==TIR?petits++>=MAX_PETITS:grands++>=quota)continue;
   // la grille d'un feu suit ce qui brule, par mailles entieres
   V ancre=v.ancre;float sh_[3]{};if((t.type==BRASIER||t.type==TIR&&!t.touche)&&!v.neuf){V d=t.pos-v.ancre;int dx=int(std::lround(d.x/v.gr.h)),dy=int(std::lround(d.y/v.gr.h)),dz=int(std::lround(d.z/v.gr.h));ancre=v.ancre+V{dx*v.gr.h,dy*v.gr.h,dz*v.gr.h};sh_[0]=float(dx);sh_[1]=float(dy);sh_[2]=float(dz);}
   float dt=v.neuf?1/30.f:std::min(t.age-v.simAge,pas_max);Tir avance=t;avance.age=v.neuf?t.age-(synchrone?0:std::max(0.f,t.age-v.simAge)):v.simAge+dt;
   constantesDe(c,avance,v.gr,ancre,cam,g);bousculer(c,avance,v.gr,ancre,mo,dt,t.age-avance.age,g);c.Dt=dt;c.Reset=v.neuf?1.f:0.f;for(int i=0;i<3;i++)c.Shift[i]=sh_[i];
   constantes(l,k,c);simule(l,v,UINT(g.PressureIterations));v.ancre=ancre;v.simAge=avance.age;pas_simules++;k++;}
  // 2. dessiner
  bool premier=true;Zone total;
  for(auto&[v,t]:liste){bool nuc=t->type==NUCLEAIRE;if(!nuc&&(!v->gr.nx||v->neuf&&(t->type==BRASIER||t->type==TIR)))continue;
   if(nuc)poserRelief(l,*t);constantesDe(c,*t,v->gr,v->ancre,cam,g);if(nuc)constantesRelief(c,*t);Zone z=zoneDe(c,*t,*v,cam);if(z.vide()||c.Fade<=0)continue; // hors champ : rien a dessiner
   total.unir(z);
   UINT x0=UINT(z.x0*ew)&~7u,y0=UINT(z.y0*eh)&~7u,x1=std::min(ew,UINT(z.x1*ew)+1),y1=std::min(eh,UINT(z.y1*eh)+1);
   c.LowW=float(ew);c.LowH=float(eh);c.FullW=float(fw);c.FullH=float(fh);c.Image=float(image%64);c.Reset=mesure_faite?0.f:1.f;
   c.Zone[0]=float(x0);c.Zone[1]=float(y0);c.Zone[2]=float(x1);c.Zone[3]=float(y1);constantes(l,k,c);k++;int m=v->mPing?MB:MA;lectures(l,*v,m);
   if(!mesure_faite||image-mesure>=6){passe(l,*v,Ambient,{&ambiante},1,1,1);mesure=image;mesure_faite=true;} // la lumiere ambiante change lentement
   if(premier){passe(l,*v,Debut,{&sh[LOW],&sh[LOWZ]},(ew+7)/8,(eh+7)/8,1);premier=false;}
   passe(l,*v,nuc?NukeCS:t->type==BRASIER||t->type==TIR?FeuCS:BoomCS,{&sh[LOW],&sh[LOIN]},(x1-x0+7)/8,(y1-y0+7)/8,1);dernier=v;}
  if(dernier){c.Zone[0]=total.x0*ew;c.Zone[1]=total.y0*eh;c.Zone[2]=total.x1*ew;c.Zone[3]=total.y1*eh;constantes(l,NB_VOLUMES+MAX_PAS+MAX_PETITS,c);}}
 Vol*dernier=nullptr;
 // Le calque de cette image, pret a etre lu par la fumee des pneus. Vide si rien n'a ete dessine.
 Calque calque(ID3D12GraphicsCommandList*l){if(!dernier)return{};D3D12_RESOURCE_BARRIER b[2]{};UINT n=0;const auto s=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
  for(int i:{LOW,LOIN})if(sh[i].s!=s){b[n].Transition={sh[i].r.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,sh[i].s,s};sh[i].s=s;n++;}if(n)l->ResourceBarrier(n,b);return{sh[LOW].r.Get(),sh[LOIN].r.Get(),float(ew),float(eh)};}
 // Avant le DLSS : rend une copie de l'image avec l'explosion. L'image du jeu n'est pas touchee.
 ID3D12Resource* avant(ID3D12GraphicsCommandList*l,ID3D12Resource*coul,ID3D12Resource*pr,const std::vector<Tir>&tirs,const Camera&cam,const Reglages&g,const Monde&mo={}){
  scene=coul;prof=pr;dessine(l,tirs,cam,g,mo);if(!dernier)return nullptr;auto&c=sh[COPIE];lectures(l,*dernier,dernier->mPing?MB:MA);passe(l,*dernier,Compose,{&c},(fw+7)/8,(fh+7)/8,1);
  D3D12_RESOURCE_BARRIER b{};b.Transition={c.r.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,c.s,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};c.s=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;l->ResourceBarrier(1,&b);return c.r.Get();}
 // Apres le DLSS : ajoute l'explosion sur l'image de sortie.
 void apres(ID3D12GraphicsCommandList*l,ID3D12Resource*coul,ID3D12Resource*pr,ID3D12Resource*out,const std::vector<Tir>&tirs,const Camera&cam,const Reglages&g,const Monde&mo={}){
  scene=coul;prof=pr;dessine(l,tirs,cam,g,mo);if(!dernier)return;auto d=out->GetDesc();lectures(l,*dernier,dernier->mPing?MB:MA);passe(l,*dernier,ComposeOut,{},UINT(d.Width+7)/8,(d.Height+7)/8,1,out);}
};
}
