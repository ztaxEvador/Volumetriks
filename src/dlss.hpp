// Branchement dans l'appel DLSS de LMB. [REPRIS] de module.cpp (gta6-volumetric-drift-smoke) :
// Carte, camera(), proc_lmb(), table_lmb(), par_detour(), attendre(), detour(), garde().
// Adapte : dessiner() lit la liste des explosions au lieu de l'historique des vitesses de la voiture ;
// le fil d'attente est rattache (join) a l'arret du greffon.
// Cohabite avec fumee_drift.asi : chacun remplace la case avec la valeur qu'il y trouve (chaine).
#pragma once
#include "rendu.hpp"
#include "pneus_rendu.hpp"
#include "vapeur_rendu.hpp"
#include "fluidite.hpp"
#include "minhook/include/MinHook.h"
#include <dxgi1_4.h>
#include <mutex>
#include <thread>
#include <atomic>
#ifndef BOOM_ATTENTE
#define BOOM_ATTENTE 160 // quarts de seconde avant d'essayer le detour
#endif
namespace boom::dlss {
void journal(const char*f,...); // fourni par module.cpp
// etat de la voiture a une image du jeu, avec la camera de cette image
struct Paquet{pneus::Scene s;V cam;uint64_t n=0;};
struct PaquetVol{vapeur::Scene s;V cam;};
struct Etat{std::mutex mx;std::array<PaquetVol,16> vols;uint64_t nbv=0;bool avion=false;std::vector<Tir> tirs;Reglages r;Monde monde;std::array<Paquet,16> hist;uint64_t nb=0;};
inline Etat partage;                       // ecrit par le jeu, lu par le rendu
inline std::atomic<double> vu_eval{-1e9};  // dernier appel DLSS recu
inline std::atomic<bool> pret{false},casse{false},fin{false};
inline double secondes(){LARGE_INTEGER c,f;QueryPerformanceCounter(&c);QueryPerformanceFrequency(&f);return double(c.QuadPart)/double(f.QuadPart);}
using Eval=unsigned(*)(ID3D12GraphicsCommandList*,const void*,void*,void*);inline Eval vrai=nullptr;
// NVSDK_NGX_Parameter : Get(float*) suit le meme ordre que les autres Get de la table (voir u, res, ptr)
inline constexpr int IFLOAT=14;
struct Carte{void*p;template<class F>F f(int i){return ((F*)*(void***)p)[i];}
 void*res(const char*n){void*r=nullptr;return f<unsigned(*)(void*,const char*,void**)>(9)(p,n,&r)==1?r:nullptr;}void*ptr(const char*n){void*r=nullptr;return f<unsigned(*)(void*,const char*,void**)>(8)(p,n,&r)==1?r:nullptr;}
 unsigned u(const char*n){unsigned r=0;return f<unsigned(*)(void*,const char*,unsigned*)>(12)(p,n,&r)==1?r:0;}float reel(const char*n){float r=0;return f<unsigned(*)(void*,const char*,float*)>(IFLOAT)(p,n,&r)==1&&std::isfinite(r)?r:0;}
 void met(const char*n,void*r){f<void(*)(void*,const char*,void*)>(1)(p,n,r);}};
inline Moteur moteur;inline std::mutex rmx;inline std::atomic<bool> guider{true};inline std::atomic<int> etat{0};inline thread_local int prof=0;inline float mv[4][4],mc[4][4];inline double t_mat=-1e9;
inline void dis(const char*c,const char*texte){static std::mutex m;static std::unordered_map<std::string,int> d;std::lock_guard g(m);if(d[c]++)return;journal("%s",texte);}
inline bool camera(Carte k,Camera&c,UINT L_=0,UINT H_=0,bool gigue=false){double t=secondes();auto*a=(float*)k.ptr("WorldToViewMatrix"),*b=(float*)k.ptr("ViewToClipMatrix");if(a&&b){memcpy(mv,a,64);memcpy(mc,b,64);t_mat=t;}else if(t-t_mat>.15){dis("cam","pas de camera dans l'appel DLSS (Ray Reconstruction coupee ?) : pas de volumetrique");return false;}
 float w=mc[2][3];if(std::abs(std::abs(w)-1)>.01f||mc[0][0]<=0||mc[1][1]<=0)return false;if(std::abs(mc[2][0])>.5f||std::abs(mc[2][1])>.5f)return false;V r{mv[0][0],mv[1][0],mv[2][0]},u{mv[0][1],mv[1][1],mv[2][1]},f{mv[0][2],mv[1][2],mv[2][2]};if(std::abs(len(r)-1)>.02f||std::abs(len(f)-1)>.02f)return false;
 c.pos=(r*mv[3][0]+u*mv[3][1]+f*mv[3][2])*-1.f;c.droite=r;c.haut=u;c.avant=f*w;c.px=mc[0][0];c.py=mc[1][1];c.a=mc[3][2];c.b=mc[2][2]/w;
 // Le jeu decale chaque image d'une fraction de pixel ; le DLSS s'en sert pour affiner. Nos volumes suivent le meme decalage,
 // sinon leurs contours tremblent et bavent. Il est soit deja dans la matrice, soit donne a part (en pixels).
 V n=c.avant-c.droite*(w*mc[2][0]/c.px)-c.haut*(w*mc[2][1]/c.py);
 if(gigue&&L_&&H_&&std::abs(mc[2][0])*L_<.02f&&std::abs(mc[2][1])*H_<.02f){float x=k.reel("Jitter.Offset.X"),y=k.reel("Jitter.Offset.Y");if(std::abs(x)<=1&&std::abs(y)<=1)n=n-c.droite*(2*x/(L_*c.px))+c.haut*(2*y/(H_*c.py));}
 c.avant=n;return bon(c.pos)&&c.a!=0;}
inline pneus::Moteur gomme;inline std::atomic<int> etat_gomme{0}; // 0 rien, 1 en preparation, 2 pret, 3 refuse
inline vapeur::Moteur brume;inline std::atomic<int> etat_brume{0};
inline double t_img=0,t_n=0;inline uint64_t vu_n=0;
// [REPRIS] choisir() du mod de drift : le jeu prepare l'image suivante pendant que celle-ci se dessine.
// On reprend le releve dont la camera correspond, sinon la fumee se decolle des roues.
inline bool choisir(const Camera&c,pneus::Scene&s,bool&pause){std::lock_guard verrou(partage.mx);auto&nb=partage.nb;if(!nb)return false;double t=secondes();if(vu_n!=nb){vu_n=nb;t_n=t;}pause=t-t_n>.2;const Paquet*m=nullptr;float md=1e9f;
 for(uint64_t i=0;i<8&&i<nb;i++){auto&p=partage.hist[(nb-i)%16];float d=len(p.cam-c.pos);if(d<md-.002f){md=d;m=&p;}}if(!m||md>40)return false;s=m->s;
 float v=len(s.moi.vitesse);if(!pause&&v>2){V d=s.moi.vitesse*(1/v);float k=std::clamp(dot(c.pos-m->cam,d),-v*.06f,v*.06f);V o=d*k;s.moi.centre=s.moi.centre+o;for(auto&r:s.roue)r=r+o;}return true;}
// Meme choix pour la condensation des avions : a 150 m/s, une image de decalage fait 2,5 m.
inline bool choisir_vol(const Camera&c,vapeur::Scene&s){std::lock_guard verrou(partage.mx);auto nb=partage.nbv;const PaquetVol*m=nullptr;float md=1e9f;
 for(uint64_t i=0;i<8&&i<nb;i++){auto&p=partage.vols[(nb-i)%16];float d=len(p.cam-c.pos);if(d<md-.002f){md=d;m=&p;}}if(!m||md>40)return false;s=m->s;
 {uint64_t i=uint64_t(m-&partage.vols[0]);uint64_t age=(nb%16+16-i)%16;if(nb>age+2){auto&u=partage.vols[(i+15)%16].s,&w=partage.vols[(i+14)%16].s;s.pas1=std::clamp(dot(s.pos-u.pos,s.avant),0.f,8.f);s.pas2=std::clamp(dot(u.pos-w.pos,s.avant),0.f,8.f);}}
 bool fige=nb>1&&len(partage.vols[nb%16].s.pos-partage.vols[(nb-1)%16].s.pos)<.02f; // pause, mode photo : la camera bouge seule
 float v=len(s.vitesse);if(v>2&&!fige&&md<v*.06f){V d=s.vitesse*(1/v);V o=d*std::clamp(dot(c.pos-m->cam,d),-v*.06f,v*.06f);s.pos=s.pos+o;if(s.n&&s.age[0]<=0){s.a[0]=s.a[0]+o;s.b[0]=s.b[0]+o;}}return true;}
inline void noter_recalage(){static int n=0;if(!brume.lu)return;brume.lu=false;if(n++<6)journal("avion : vapeur recalee de %.2f image(s), %.2f m par image (%.0f points, de %.1f a %.1f m ; modele de %.1f a %.1f)",brume.recalage[0],brume.c.CamF.w,brume.recalage[1],brume.recalage[2],brume.recalage[3],brume.c.Bas.y,brume.c.Haut.y);}
inline bool brume_prete(){int e=etat_brume;if(e==0){etat_brume=1;ComPtr<ID3D12Device> d=moteur.dev;std::thread([d]{bool r=false;try{r=brume.init(d.Get());}catch(...){}if(r)journal("moteur de condensation pret");else journal("condensation refusee : %s",brume.erreur.c_str());etat_brume=r?2:3;}).detach();}return e==2;}
// La fumee de pneus occupe environ 110 Mo : elle n'est chargee que lorsqu'elle sert, hors du fil d'affichage.
inline bool gomme_prete(){int e=etat_gomme;if(e==0){etat_gomme=1;ComPtr<ID3D12Device> d=moteur.dev;std::thread([d]{bool r=false;try{r=gomme.init(d.Get());}catch(...){}if(r)journal("moteur de fumee de pneus pret");else journal("fumee de pneus refusee : %s",gomme.erreur.c_str());etat_gomme=r?2:3;}).detach();}return e==2;}
// Chronometre de la carte graphique : trois reperes par image, relus seize images plus tard, quand elle les a surement ecrits.
struct Chrono{static constexpr UINT N=16;ComPtr<ID3D12QueryHeap> h;ComPtr<ID3D12Resource> lu;uint64_t*p=nullptr;double ms=0;UINT k=0;bool avec[N]{};
 bool init(ID3D12Device*d,UINT64 f){if(!f)return false;D3D12_QUERY_HEAP_DESC q{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,N*4,0};D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_READBACK};D3D12_RESOURCE_DESC r{};r.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;r.Width=N*32;r.Height=r.DepthOrArraySize=r.MipLevels=1;r.SampleDesc.Count=1;r.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  if(FAILED(d->CreateQueryHeap(&q,IID_PPV_ARGS(&h)))||FAILED(d->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&lu)))||FAILED(lu->Map(0,nullptr,(void**)&p)))return false;memset(p,0,N*32);ms=1000./double(f);return true;}
 bool possible(ID3D12GraphicsCommandList*l)const{auto t=l->GetType();return ms>0&&(t==D3D12_COMMAND_LIST_TYPE_DIRECT||t==D3D12_COMMAND_LIST_TYPE_COMPUTE);}
 void debut(ID3D12GraphicsCommandList*l,float budget){k=(k+1)%N;auto*a=p+k*4;if(a[0]&&a[1]>=a[0]&&a[2]>=a[1]){float m=float((a[1]-a[0])*ms),r=float((a[2]-a[1])*ms);if(m<1000&&r<1000){fluidite::carte.noter(m,r,avec[k]);moteur.adapter(m,budget);}}memset(a,0,32);marque(l,0);}
 void marque(ID3D12GraphicsCommandList*l,UINT i){l->EndQuery(h.Get(),D3D12_QUERY_TYPE_TIMESTAMP,k*4+i);}
 void fin(ID3D12GraphicsCommandList*l,bool a){marque(l,2);avec[k]=a;l->ResolveQueryData(h.Get(),D3D12_QUERY_TYPE_TIMESTAMP,k*4,3,lu.Get(),UINT64(k)*32);}};
inline Chrono chrono;inline std::atomic<float> budget_carte{5};
inline bool dessiner(ID3D12GraphicsCommandList*l,Carte k,bool avant,ID3D12Resource*&remplace,bool&ap){
 auto*co=(ID3D12Resource*)k.res("Color"),*de=(ID3D12Resource*)k.res("Depth");if(!co||!de)return false;if(avant){vu_eval=secondes();dis("ap","premier appel DLSS recu");}
 std::vector<Tir> tirs;Reglages g;Monde monde;uint64_t nb,nbv;bool avion;{std::lock_guard v(partage.mx);nbv=partage.nbv;avion=partage.avion;tirs=partage.tirs;g=partage.r;monde=partage.monde;nb=partage.nb;}
 guider=g.DlssGuide>.5f;budget_carte=g.GpuBudget;if(casse||!g.Volumetrics)return false;ap=g.AfterDLSS>.5f;if(avant==ap)return false;
 // le moteur se prepare des le premier appel : rien ne se fige au moment de la detonation
 int e=etat.load();if(e==0){ComPtr<ID3D12Device> d;if(FAILED(l->GetDevice(IID_PPV_ARGS(&d))))return false;etat=1;std::thread([d]{bool r=false;try{double t0=secondes();r=moteur.init(d.Get());if(r&&!moteur.echauffer()){journal("echauffement impossible : la premiere explosion pourra accrocher");}if(r&&chrono.init(d.Get(),moteur.frequence))journal("effets prepares a l'avance en %.1f s, %d Mo de textures en reserve",secondes()-t0,int(moteur.tenues*OCTETS>>20));}catch(...){}if(r){journal("moteur volumetrique pret");etat=2;pret=true;}else{journal("moteur refuse : %s",moteur.erreur.c_str());casse=true;}}).detach();return false;}if(e!=2)return false;
 std::lock_guard v(rmx);if(!moteur.bruit){moteur.bruits(l);return false;}if(tirs.empty()){moteur.prepare(tirs,0,0,g,DXGI_FORMAT_UNKNOWN);
  if(!ap){static UINT aw=0,ah=0;static int stable=0;UINT w=k.u("DLSS.Render.Subrect.Dimensions.Width"),h=k.u("DLSS.Render.Subrect.Dimensions.Height");if(!w||!h){auto d=co->GetDesc();w=UINT(d.Width);h=d.Height;}if(w!=aw||h!=ah){aw=w;ah=h;stable=0;}else if(++stable==30&&w>=64&&h>=64)moteur.tailler(w,h,g,DXGI_FORMAT_R16G16B16A16_FLOAT);}}
 bool veut=nb&&(g.TireSmoke>.5f||g.DirtDust>.5f||g.EngineSmoke>.5f||g.CrashSmoke>.5f)&&gomme_prete();bool vole=(avion||nbv)&&g.JetVapor>.5f&&brume_prete()&&nbv;if(tirs.empty()&&!veut&&!vole)return false;
 UINT W=k.u("DLSS.Render.Subrect.Dimensions.Width"),H=k.u("DLSS.Render.Subrect.Dimensions.Height");auto dc=co->GetDesc(),dd=de->GetDesc();if(!W||!H){W=UINT(dc.Width);H=dc.Height;}if(W>dc.Width||H>dc.Height||W>dd.Width||H>dd.Height||dc.SampleDesc.Count>1||dd.SampleDesc.Count>1||W<64||H<64){dis("taille","tailles inattendues, pas de volumetrique");return false;}
 // la meme lumiere pour les trois moteurs ; pneus et avions partent d'une mesure de l'image, deja un peu coloree
 if(g.ciel.halo>0){const Ciel&s=g.ciel,n;auto part=[](V a,V b){auto q=[](float x,float y){return 1+.65f*(x/y-1);};return V{q(a.x,b.x),q(a.y,b.y),q(a.z,b.z)};};gomme.opt.lumiere=s.dir;gomme.opt.soleil=part(s.soleil,n.soleil);gomme.opt.ciel=part(s.ciel,n.ciel);gomme.opt.halo=s.halo;brume.soleil=s.dir;V t=part(s.soleil,n.soleil);brume.teinte={t.x,t.y*.995f,t.z*.985f};}
 Camera cam;if(!camera(k,cam,W,H,!ap&&g.DlssJitter>.5f))return false;
 const auto CF=ap?DXGI_FORMAT_UNKNOWN:DXGI_FORMAT_R16G16B16A16_FLOAT;bool boules=!tirs.empty()&&moteur.prepare(tirs,W,H,g,CF),traine=false;float dt=0;
 if(veut){pneus::Scene s;bool pause=false;if(choisir(cam,s,pause)){double t=secondes();dt=pause?0:float(std::clamp(t-t_img,0.,.05));t_img=t;s.dt=dt;
   gomme.regler(g);s.souffles=monde.souffles;traine=gomme.prepare(s,cam,W,H,CF);}}
 bool vapeur_=false;if(vole){vapeur::Scene s;vapeur_=choisir_vol(cam,s)&&brume.prepare(s,cam,W,H,CF);}
 if(!boules&&!traine&&!vapeur_)return false;
 dis("fmt","premiere image volumetrique");
 // le plus proche de la camera se dessine en dernier
 bool devant=true;if(boules&&traine){float d=len(gomme.centre()-cam.pos);for(auto&t:tirs)if(len(t.pos-cam.pos)<d)devant=false;}
 if(ap){auto*o=(ID3D12Resource*)k.res("Output");if(!o||!(o->GetDesc().Flags&D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS))return false;for(int i=0;i<2;i++){if((i==1)==devant){if(traine)gomme.apres(l,co,de,o,dt>0);}else if(boules)moteur.apres(l,co,de,o,tirs,cam,g,monde);}if(vapeur_)brume.apres(l,co,de,o);noter_recalage();return true;}
 // chaque volume se pose sur l'image rendue par le precedent
 ID3D12Resource*im=co;for(int i=0;i<2;i++){if((i==1)==devant){if(traine)im=gomme.avant(l,im,de,dt>0);}else if(boules)if(auto*r=moteur.avant(l,im,de,tirs,cam,g,monde))im=r;}
 if(vapeur_)im=brume.avant(l,im,de);noter_recalage(); // l'avion du joueur est presque toujours devant
 if(im==co)return false;remplace=im;return true;}
inline bool garde(ID3D12GraphicsCommandList*l,void*p,bool av,ID3D12Resource**r,bool*ap){__try{return dessiner(l,Carte{p},av,*r,*ap);}__except(EXCEPTION_EXECUTE_HANDLER){casse=true;return false;}}
inline unsigned detour(ID3D12GraphicsCommandList*l,const void*h,void*p,void*cb){if(prof||!l||!p||casse)return vrai(l,h,p,cb);struct G{G(){prof++;}~G(){prof--;}}g;
 ID3D12Resource*r=nullptr;bool ap=false;const bool mesure=etat==2&&chrono.possible(l);if(mesure)chrono.debut(l,budget_carte);double t0=secondes();bool d=garde(l,p,true,&r,&ap);fluidite::rendu((secondes()-t0)*1000);Carte k{p};void*anc=nullptr;bool guide=false;static constexpr const char*AVANT="DLSSD.ColorBeforeTransparency";if(d&&r){anc=k.res("Color");k.met("Color",r);
  // L'image d'origine sert de guide "avant transparence" : le Ray Reconstruction sait alors quels pixels sont de la fumee
  // ou du feu, et ne les prend plus pour du bruit (trainees, particules effacees). Le guide du jeu, s'il existe, est garde.
  if(anc&&guider&&!k.res(AVANT)){k.met(AVANT,anc);guide=true;dis("guide","Ray Reconstruction : image sans fumee donnee en guide");}}
 if(mesure)chrono.marque(l,1);const double t1=secondes();unsigned res=vrai(l,h,p,cb);if(mesure){chrono.fin(l,d);fluidite::carte.appel(float((secondes()-t1)*1000),moteur.cran);}if(guide)k.met(AVANT,nullptr);if(anc)k.met("Color",anc);
 if(!d&&ap&&res==1){bool x;garde(l,p,false,&r,&x);}if(casse)dis("casse","arret de securite : le volumetrique s'est coupe, l'explosion du jeu reste");return res;}
inline void**case_eval=nullptr;
using Proc=FARPROC(WINAPI*)(HMODULE,LPCSTR);inline Proc proc_lmb(){auto*b=(uint8_t*)GetModuleHandleW(nullptr);auto*nt=(IMAGE_NT_HEADERS*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew);auto&d=nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];if(!d.VirtualAddress)return nullptr;
 for(auto*i=(IMAGE_IMPORT_DESCRIPTOR*)(b+d.VirtualAddress);i->Name;i++){if(!i->OriginalFirstThunk)continue;auto*n=(IMAGE_THUNK_DATA*)(b+i->OriginalFirstThunk),*t=(IMAGE_THUNK_DATA*)(b+i->FirstThunk);for(;n->u1.AddressOfData;n++,t++)if(!IMAGE_SNAP_BY_ORDINAL(n->u1.Ordinal)&&!strcmp((char*)((IMAGE_IMPORT_BY_NAME*)(b+n->u1.AddressOfData))->Name,"GetProcAddress"))return (Proc)t->u1.Function;}return nullptr;}
inline void**table_lmb(HMODULE ngx){static const char*nm[]={"NVSDK_NGX_D3D12_GetCapabilityParameters","NVSDK_NGX_D3D12_AllocateParameters","NVSDK_NGX_D3D12_DestroyParameters","NVSDK_NGX_D3D12_CreateFeature","NVSDK_NGX_D3D12_EvaluateFeature","NVSDK_NGX_D3D12_ReleaseFeature"};
 auto lmb=proc_lmb();void*f[6],*g[6];for(int i=0;i<6;i++){f[i]=(void*)GetProcAddress(ngx,nm[i]);g[i]=lmb?(void*)lmb(ngx,nm[i]):f[i];}auto*b=(uint8_t*)GetModuleHandleW(nullptr);auto*nt=(IMAGE_NT_HEADERS*)(b+((IMAGE_DOS_HEADER*)b)->e_lfanew);auto*s=IMAGE_FIRST_SECTION(nt);
 for(int k=0;k<nt->FileHeader.NumberOfSections;k++){if(!(s[k].Characteristics&IMAGE_SCN_MEM_WRITE))continue;auto*a=(void**)(b+s[k].VirtualAddress);size_t n=s[k].Misc.VirtualSize/8;for(size_t i=0;i+6<=n;i++){int c=0;for(int q=0;q<6;q++)c+=a[i+q]&&(a[i+q]==f[q]||a[i+q]==g[q]);if(c<3||!a[i+4])continue;
  MEMORY_BASIC_INFORMATION m;if(!VirtualQuery(a[i+4],&m,sizeof m)||!(m.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)))continue;journal("table DLSS de LMB trouvee (%d fonctions sur 6 reconnues)",c);return a+i+4;}}return nullptr;}
inline bool par_detour(void*f){auto i0=MH_Initialize();if(i0!=MH_OK&&i0!=MH_ERROR_ALREADY_INITIALIZED)return false;auto a=MH_CreateHook(f,(void*)&detour,(void**)&vrai);auto b=a==MH_OK?MH_EnableHook(f):a;if(b==MH_OK){journal("branche sur le DLSS par detour");return true;}
 journal("detour refuse (%d)",(int)b);vrai=nullptr;return false;}
// Le lanceur peut refaire sa table en cours de partie (reglages DLSS changes) : notre branchement disparait alors sans bruit.
// On le remet, mais seulement si la case contient bien la fonction de NVIDIA : un autre mod branche apres nous nous appelle encore.
inline bool rebrancher(void**c,HMODULE ngx){void*v=*c;if(!v||v==(void*)&detour)return false;HMODULE de=nullptr;
 if(v!=(void*)vrai&&(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCWSTR)v,&de)||de!=ngx))return false;
 Eval anc=vrai;vrai=(Eval)v;if(InterlockedCompareExchangePointer(c,(void*)&detour,v)==v)return true;vrai=anc;return false;}
inline void surveiller(HMODULE m){for(int i=0,n=0;!fin;i++){Sleep(100);if(i%10||!case_eval)continue;
  if(rebrancher(case_eval,m)&&n++<5)journal("le lanceur avait remplace le branchement DLSS : remis en place");}}
inline void attendre(){for(int i=0,vu=0;i<3600&&!fin;i++){Sleep(250);HMODULE m=GetModuleHandleW(L"_nvngx.dll");if(!m)m=GetModuleHandleW(L"nvngx.dll");if(!m)continue;
  if(void**c=table_lmb(m)){vrai=(Eval)*c;case_eval=c;if(InterlockedCompareExchangePointer(c,(void*)&detour,(void*)vrai)==(void*)vrai){journal("branche sur le DLSS de LMB");surveiller(m);return;}case_eval=nullptr;}
  if(++vu==BOOM_ATTENTE){journal("table de LMB introuvable, essai par detour");if(void*f=(void*)GetProcAddress(m,"NVSDK_NGX_D3D12_EvaluateFeature"))if(par_detour(f))return;}}
 if(!fin)journal("DLSS jamais trouve : explosion du jeu seulement, sans volumetrique");}
// Memoire video du jeu entier, relevee chaque seconde : presque pleine, elle fait des arrets de plusieurs dizaines
// de millisecondes a chaque nouvelle texture. Tant qu'il en reste, les volumes peuvent s'ajouter ; ensuite les plus
// lointains et les plus anciens laissent leur place (Moteur::marge).
inline void veiller(){HMODULE m=LoadLibraryW(L"dxgi.dll");auto cr=m?(HRESULT(WINAPI*)(UINT,REFIID,void**))GetProcAddress(m,"CreateDXGIFactory2"):nullptr;ComPtr<IDXGIFactory4> fa;ComPtr<IDXGIAdapter3> ad;
 for(int i=0;!fin;i++){Sleep(100);if(i%5||etat!=2)continue;
  if(!ad){if(!cr||!fa&&FAILED(cr(0,IID_PPV_ARGS(&fa)))||FAILED(fa->EnumAdapterByLuid(moteur.dev->GetAdapterLuid(),IID_PPV_ARGS(&ad))))return;}
  DXGI_QUERY_VIDEO_MEMORY_INFO q{};if(FAILED(ad->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&q))||!q.Budget)continue;
  int64_t libre=int64_t(q.Budget)-int64_t(q.CurrentUsage);fluidite::memoire=int(q.CurrentUsage>>20);fluidite::memoire_max=int(q.Budget>>20);
  float garder;{std::lock_guard v(partage.mx);garder=partage.r.VramReserve;}bool avant=moteur.serre;moteur.marge(libre,int64_t(garder)<<20);int n=moteur.montres;static int dits=0,record=3;
  if(n>=record+3){record=n;journal("%d volumes en meme temps, %lld Mo de textures, %lld Mo de memoire video libres",n,(long long)(moteur.tenues*OCTETS>>20),(long long)(libre>>20));}
  if(moteur.serre!=avant&&dits++<12)journal(avant?"memoire video : %lld Mo libres, les volumes peuvent de nouveau s'ajouter":"memoire video presque pleine (%lld Mo libres) : les volumes les plus lointains laissent leur place",(long long)(libre>>20));}}
inline std::thread fil,veilleur;
inline void demarrer(){fin=false;casse=false;fil=std::thread(attendre);veilleur=std::thread(veiller);}
inline void arreter(){fin=true;casse=true;if(fil.joinable())fil.join();if(veilleur.joinable())veilleur.join();for(int i=0;i<500&&(etat==1||etat_gomme==1||etat_brume==1||travaux);i++)Sleep(10); // un moteur se prepare encore
 if(case_eval)InterlockedCompareExchangePointer(case_eval,(void*)vrai,(void*)&detour);else if(vrai)MH_DisableHook(MH_ALL_HOOKS);case_eval=nullptr;}
}
