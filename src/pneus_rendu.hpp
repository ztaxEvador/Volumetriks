// Moteur de la fumee de pneus et de la poussiere. [REPRIS] de gta6-volumetric-drift-smoke (rendu.hpp) :
// maille fine autour de la voiture + trainee dans le monde. N'enregistre que des calculs dans la liste recue
// et ne change jamais l'etat des textures du jeu.
#pragma once
#include <windows.h>
#include <d3d12.h>
#include <wrl/client.h>
#include <vector>
#include <cstring>
#include "shaders_pneus.h"
#include "commun.hpp"
#include "rendu.hpp"
#include "pneus_grains.hpp"
namespace boom::pneus {
using Microsoft::WRL::ComPtr;
struct F4{float x=0,y=0,z=0,w=0;F4()=default;F4(float a,float b,float c,float d):x(a),y(b),z(c),w(d){}F4(V v,float d=0):x(v.x),y(v.y),z(v.z),w(d){}};
struct Matiere{ // memes noms que dans la version Cyberpunk
 float EmissionRate=2.5f,SourceWidth=.85f,SourceLength=.85f,MaturationSeconds=.40f,MovingEmission=1.25f,SourcePulse=.18f,WheelSwirl=1.4f,WheelRadius=.38f,
 WheelSwirlWidth=.3f,WheelWake=1,Buoyancy=1.1f,HeatLifetime=2,UpperStart=.8f,UpperTransition=1.6f,UpperLift=.4f,LowerTurbulence=.85f,
 UpperTurbulence=1.35f,TurbulenceScale=1,MotionSpeed=1,Vorticity=1,LowerHalfLife=4.8f,UpperHalfLife=1.6f,AirDrag=1,WindX=0,
 WindY=0,TrafficStrength=1,SmokeOpacity=1.25f,SmokeBrightness=1,ShadowStrength=1.2f,BillowContrast=1,UpperErosion=.06f,DetailScale=1.05f,
 DetailStrength=1,FarStepScale=1,RenderDistance=80,FineRaySteps=100;};
struct alignas(16) Const{
 F4 P[14],PrevWheel[4],WheelAct;
 V VolO;float SimDelta;V VolPrev;float SimYaw;V TrailO;float Time;V TrailPrev;float AmbK;V BMin;float NObs;V BMax;float Reset;
 float LowW,LowH,FullW,FullH,DepthA,DepthB,PrevValid,Debug;V LightDir;float SurfaceSoftness;Matiere R;V Tint;float TintSuivi;float BurnJet,AmbGain,Young=.05f,Image=0;F4 Roule,Caisse,Terre,TeinteTerre;float AvecTerre,NSouf,TerreDemiVie,TerreOpacite;F4 Obs[NB_OBSTACLES*4],Souf[NB_SOUFFLES],SoufV[NB_SOUFFLES];F4 Gx,Gcadre,Gteinte[NB_NATURES],Gr[NB_GRAINS*2];F4 Mot[4];F4 Jour,Voute,Boule;};
static_assert(sizeof(Matiere)==36*4);
struct Scene{ // ce que le jeu fournit pour une image
 bool valide=false;float dt=0;Obstacle moi;float sol=0;std::array<V,4> roue{};std::array<float,4> glisse{},terre{},jets{};std::array<int,4> nature{};float sable=0;std::vector<Obstacle> autres;std::vector<Souffle> souffles;
 float moteur=0,suie=0,capot=0,sens=1,large=.5f;V ou_moteur{};}; // moteur abime : debit, noirceur, hauteur du capot, 1 devant ou -1 derriere, demi-largeur, et l'endroit d'ou sort la fumee
struct Options{float resolution=.667f,chauffe=1.3f,courbe=1.25f,veille=20,teinte=.3f,douceur=.16f,jet=6.5f,gain=8.5f,montee=.55f,naissante=.05f,roulement=1,caisse=1;bool debug=false;V lumiere{-.4f,-.3f,.85f};V soleil{1,1,1},ciel{1,1,1};float halo=0;V couleur{1,1,1};V teinte_terre{.50f,.39f,.27f};float force=1,ombre=.55f;};
struct Moteur{
 enum{VEL,ADV,CURL,FORCED,DIV,PRES,MA,MB,PRED,TA,TB,DA,DB,SA,SB,SP,OCC,OCCF,LIGHT,NOISE,LOW,LOWZ,AMB,COPIE,NB};
 enum Pass{Advect,Curl,Confine,Diverge,Clear1,Rouge,Noir,Project,Predict,Transport,TrailStep,OccTrail,OccFine,Noise,Light,Ambient,MarchCS,Compose,ComposeOut,NP};
 ComPtr<ID3D12Device> dev;ComPtr<ID3D12RootSignature> rs;ComPtr<ID3D12PipelineState> pso[NP];
 ComPtr<ID3D12Resource> t[NB];D3D12_RESOURCE_STATES st[NB]{};DXGI_FORMAT fmt[NB]{};
 ComPtr<ID3D12DescriptorHeap> heap,froid;UINT inc=0;static constexpr UINT RING=16,PAR=1024,CBT=(sizeof(Const)+255)&~255u;UINT ring=0,pos=0;
 ComPtr<ID3D12Resource> cb;uint8_t* map=nullptr;std::vector<std::pair<int,ComPtr<ID3D12Resource>>> tombe;
 UINT fw=0,fh=0,lw=0,lh=0;DXGI_FORMAT copieFmt{};bool ok=false,bruit=false,mPing=false,tPing=false,reset=true;std::string erreur;
 Matiere reg;Options opt;Const c{};double temps=0,dernier=-1e9;V vo{},to{};V avantPrec{0,1,0};std::array<float,4> chaleur{},lisse{},terre{};float sable=0;double derniere_terre=-1e9;uint32_t image=0;float phase=0,fuite=0,noirceur=0;double derniere_fuite=-1e9;V motPrec{};std::array<V,4> rouePrec{};bool precOk=false;
 Grains grains;Melange melange;float albedo=.13f;struct Pt{V p;double t;};std::vector<Pt> piste;UINT iter=7;ID3D12Resource*scene=nullptr,*prof=nullptr,*sortie=nullptr;
 Calque calque; // les explosions de cette image, dessinees juste avant : la fumee passe devant, derriere ou au travers selon la distance
 void(*sonde)(ID3D12GraphicsCommandList*,int)=nullptr; // banc d'essai : appele apres chaque passe
 bool echec(const char*w,HRESULT h){char b[160];snprintf(b,160,"%s (0x%08X)",w,(unsigned)h);erreur=b;ok=false;return false;}
 bool tex(int i,DXGI_FORMAT f,UINT w,UINT h,UINT d){D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};D3D12_RESOURCE_DESC r{};
  r.Dimension=d?D3D12_RESOURCE_DIMENSION_TEXTURE3D:D3D12_RESOURCE_DIMENSION_TEXTURE2D;r.Width=w;r.Height=h;r.DepthOrArraySize=UINT16(d?d:1);r.MipLevels=1;r.Format=f;r.SampleDesc.Count=1;r.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  if(t[i])tombe.push_back({32,t[i]});t[i].Reset();HRESULT hr=dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,nullptr,IID_PPV_ARGS(&t[i]));
  if(FAILED(hr))return echec("texture",hr);st[i]=D3D12_RESOURCE_STATE_UNORDERED_ACCESS;fmt[i]=f;return true;}
 bool init(ID3D12Device*d){dev=d;
  D3D12_DESCRIPTOR_RANGE ra[2]{{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,23,0,0,0},{D3D12_DESCRIPTOR_RANGE_TYPE_UAV,2,0,0,0}};D3D12_ROOT_PARAMETER rp[3]{};
  rp[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_CBV;for(int i=0;i<2;i++){rp[1+i].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;rp[1+i].DescriptorTable={1,&ra[i]};}
  D3D12_STATIC_SAMPLER_DESC sa[2]{};for(int i=0;i<2;i++){sa[i].Filter=D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;sa[i].AddressU=sa[i].AddressV=sa[i].AddressW=i?D3D12_TEXTURE_ADDRESS_MODE_WRAP:D3D12_TEXTURE_ADDRESS_MODE_CLAMP;sa[i].MaxLOD=D3D12_FLOAT32_MAX;sa[i].ShaderRegister=i;}
  D3D12_ROOT_SIGNATURE_DESC rd{3,rp,2,sa,D3D12_ROOT_SIGNATURE_FLAG_NONE};ComPtr<ID3DBlob> bl,er;
  auto ser=(PFN_D3D12_SERIALIZE_ROOT_SIGNATURE)GetProcAddress(LoadLibraryW(L"d3d12.dll"),"D3D12SerializeRootSignature");if(!ser)return echec("d3d12",0);
  HRESULT hr=ser(&rd,D3D_ROOT_SIGNATURE_VERSION_1,&bl,&er);if(FAILED(hr))return echec("signature",hr);
  if(FAILED(hr=dev->CreateRootSignature(0,bl->GetBufferPointer(),bl->GetBufferSize(),IID_PPV_ARGS(&rs))))return echec("signature",hr);
  struct{const void*p;size_t n;}co[NP]{
#define B(x) {gp_##x,sizeof(gp_##x)}
  B(Advect),B(Curl),B(Confine),B(Diverge),B(Clear1),B(Rouge),B(Noir),B(Project),B(Predict),B(Transport),B(TrailStep),B(OccTrail),B(OccFine),B(Noise),B(Light),B(Ambient),B(MarchCS),B(Compose),B(ComposeOut)};
#undef B
  for(int i=0;i<NP;i++){D3D12_COMPUTE_PIPELINE_STATE_DESC pd{};pd.pRootSignature=rs.Get();pd.CS={co[i].p,co[i].n};if(FAILED(hr=dev->CreateComputePipelineState(&pd,IID_PPV_ARGS(&pso[i]))))return echec("programme",hr);}
  D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,RING*PAR,D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,0};
  if(FAILED(hr=dev->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap))))return echec("descripteurs",hr);inc=dev->GetDescriptorHandleIncrementSize(hd.Type);
  D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_UPLOAD};D3D12_RESOURCE_DESC r{};r.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;r.Width=size_t(RING)*CBT;r.Height=r.DepthOrArraySize=r.MipLevels=1;r.SampleDesc.Count=1;r.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  if(FAILED(hr=dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&cb))))return echec("tampon",hr);cb->Map(0,nullptr,(void**)&map);
  auto q=DXGI_FORMAT_R16G16B16A16_FLOAT,s=DXGI_FORMAT_R16_FLOAT;
  for(int i:{VEL,ADV,CURL,FORCED,MA,MB,PRED})if(!tex(i,q,128,128,64))return false;if(!tex(DIV,s,128,128,64)||!tex(PRES,DXGI_FORMAT_R32_FLOAT,128,128,64))return false;
  for(int i:{TA,TB})if(!tex(i,q,320,320,20))return false;for(int i:{DA,DB})if(!tex(i,DXGI_FORMAT_R16G16_FLOAT,320,320,20))return false;for(int i:{SA,SB,SP})if(!tex(i,s,128,128,64))return false;
  if(!tex(OCC,DXGI_FORMAT_R8_UNORM,40,40,3)||!tex(OCCF,DXGI_FORMAT_R8_UNORM,16,16,8)||!tex(LIGHT,s,64,64,32)||!tex(NOISE,q,64,64,64)||!tex(AMB,DXGI_FORMAT_R32G32B32A32_FLOAT,3,1,1))return false;
  bruit=false;reset=true;return ok=true;}
 static DXGI_FORMAT lisible(DXGI_FORMAT f){switch(f){case DXGI_FORMAT_R16G16B16A16_TYPELESS:return DXGI_FORMAT_R16G16B16A16_FLOAT;case DXGI_FORMAT_R32G32B32A32_TYPELESS:return DXGI_FORMAT_R32G32B32A32_FLOAT;
  case DXGI_FORMAT_R32_TYPELESS:case DXGI_FORMAT_D32_FLOAT:return DXGI_FORMAT_R32_FLOAT;case DXGI_FORMAT_R32G8X24_TYPELESS:case DXGI_FORMAT_D32_FLOAT_S8X24_UINT:return DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
  case DXGI_FORMAT_R24G8_TYPELESS:case DXGI_FORMAT_D24_UNORM_S8_UINT:return DXGI_FORMAT_R24_UNORM_X8_TYPELESS;case DXGI_FORMAT_R16_TYPELESS:case DXGI_FORMAT_D16_UNORM:return DXGI_FORMAT_R16_UNORM;
  case DXGI_FORMAT_R10G10B10A2_TYPELESS:return DXGI_FORMAT_R10G10B10A2_UNORM;case DXGI_FORMAT_R8G8B8A8_TYPELESS:return DXGI_FORMAT_R8G8B8A8_UNORM;default:return f;}}
 D3D12_CPU_DESCRIPTOR_HANDLE cpu(UINT i){auto h=heap->GetCPUDescriptorHandleForHeapStart();h.ptr+=SIZE_T(ring*PAR+i)*inc;return h;}
 D3D12_GPU_DESCRIPTOR_HANDLE gpu(UINT i){auto h=heap->GetGPUDescriptorHandleForHeapStart();h.ptr+=UINT64(ring*PAR+i)*inc;return h;}
 void srv(ID3D12Resource*r,DXGI_FORMAT f,bool d3){D3D12_SHADER_RESOURCE_VIEW_DESC d{};d.Format=f;d.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
  if(d3){d.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE3D;d.Texture3D.MipLevels=1;}else{d.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;d.Texture2D.MipLevels=1;}dev->CreateShaderResourceView(r,&d,cpu(pos++));}
 int M(bool prec){return (mPing!=prec)?MB:MA;} int T(bool prec){return (tPing!=prec)?TB:TA;}
 void lectures(ID3D12GraphicsCommandList*l,int mat,int trail){UINT b=pos;
  int o[]={VEL,ADV,CURL,FORCED,DIV,PRES,mat,PRED,trail,OCC,OCCF,LIGHT,NOISE};for(int i:o)srv(t[i].Get(),fmt[i],true);
  srv(scene,scene?lisible(scene->GetDesc().Format):DXGI_FORMAT_R16G16B16A16_FLOAT,false);srv(prof,prof?lisible(prof->GetDesc().Format):DXGI_FORMAT_R32_FLOAT,false);
  srv(t[LOW].Get(),fmt[LOW],false);srv(t[LOWZ].Get(),fmt[LOWZ],false);srv(t[AMB].Get(),fmt[AMB],true);srv(t[trail==TA?DA:DB].Get(),fmt[DA],true);srv(t[mat==MA?SA:SB].Get(),fmt[SA],true);srv(t[SP].Get(),fmt[SP],true);srv(calque.coul,DXGI_FORMAT_R16G16B16A16_FLOAT,false);srv(calque.loin,DXGI_FORMAT_R16G16B16A16_FLOAT,false);l->SetComputeRootDescriptorTable(1,gpu(b));}
 void passe(ID3D12GraphicsCommandList*l,Pass p,std::initializer_list<int> out,UINT x,UINT y,UINT z,ID3D12Resource*ext=nullptr){
  D3D12_RESOURCE_BARRIER ba[NB+1];UINT n=0;auto tr=[&](int i,D3D12_RESOURCE_STATES s){if(!t[i])return;if(st[i]==s){if(s==D3D12_RESOURCE_STATE_UNORDERED_ACCESS){ba[n]={};ba[n].Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;ba[n++].UAV.pResource=t[i].Get();}return;}
   ba[n]={};ba[n].Transition={t[i].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,st[i],s};st[i]=s;n++;};
  for(int i=0;i<NB;i++)tr(i,std::find(out.begin(),out.end(),i)!=out.end()?D3D12_RESOURCE_STATE_UNORDERED_ACCESS:D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
  if(ext){ba[n]={};ba[n].Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;ba[n++].UAV.pResource=ext;}
  if(n)l->ResourceBarrier(n,ba);UINT b=pos;D3D12_UNORDERED_ACCESS_VIEW_DESC d{};
  auto uav=[&](ID3D12Resource*r,DXGI_FORMAT f,int prof3){d={};d.Format=f;if(prof3){d.ViewDimension=D3D12_UAV_DIMENSION_TEXTURE3D;d.Texture3D.WSize=UINT(-1);}else d.ViewDimension=D3D12_UAV_DIMENSION_TEXTURE2D;dev->CreateUnorderedAccessView(r,nullptr,&d,cpu(pos++));};
  if(ext)uav(ext,lisible(ext->GetDesc().Format),0);for(int i:out)uav(t[i].Get(),fmt[i],t[i]->GetDesc().Dimension==D3D12_RESOURCE_DIMENSION_TEXTURE3D);while(pos<b+2)uav(nullptr,DXGI_FORMAT_R16_FLOAT,0);
  l->SetComputeRootDescriptorTable(2,gpu(b));l->SetPipelineState(pso[p].Get());l->Dispatch(x,y,z);if(sonde)sonde(l,p);if(ext){D3D12_RESOURCE_BARRIER u{};u.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;u.UAV.pResource=ext;l->ResourceBarrier(1,&u);}}
 static float snap(float v,float p){return std::floor(v/p)*p;}
 V centre()const{return{c.P[1].x,c.P[1].y,c.P[1].z};}
 // reglages du .ini de Volumetriks
 void regler(const Reglages&g){static const Matiere base;reg.EmissionRate=base.EmissionRate*g.TireAmount;reg.SmokeOpacity=base.SmokeOpacity*g.SmokeOpacity;reg.SmokeBrightness=base.SmokeBrightness*g.SmokeBrightness;
  reg.WindX=g.WindX*.5f;reg.WindY=g.WindY*.5f;opt.force=g.SmokeInteraction;opt.resolution=g.Resolution*.95f;opt.debug=g.Debug>.5f;}
 // Rend vrai s'il y a de la fumee a dessiner cette image.
 bool prepare(const Scene&s,const Camera&cam,UINT W,UINT H_,DXGI_FORMAT f){
  boom::Moteur::menage(tombe);
  float dt=std::clamp(s.dt,0.f,.05f);temps+=dt;bool emet=false;std::array<float,4> em{};
  for(int k=0;k<4;k++){float g=s.valide?std::clamp(s.glisse[k],0.f,1.f):0;
   if(g>.02f)chaleur[k]=std::min(1.f,chaleur[k]+dt*(.45f+.55f*g)/std::clamp(opt.chauffe,.2f,5.f));else chaleur[k]=std::max(0.f,chaleur[k]-dt*.8f);
   float q=std::clamp((chaleur[k]-.05f)/.95f,0.f,1.f);q=q*q*(3-2*q);float vise=g>.02f?g*std::pow(q,opt.courbe):0;
   lisse[k]+=(vise-lisse[k])*(1-std::exp(-dt/std::max(.02f,vise>lisse[k]?opt.montee:opt.montee*.6f)));if(lisse[k]<.004f&&vise<=0)lisse[k]=0; // monte et retombe en douceur
   em[k]=lisse[k];emet|=em[k]>.01f||g>.1f;}
  float tm=0;for(int k=0;k<4;k++){float g=s.valide?std::clamp(s.terre[k],0.f,3.f):0;terre[k]+=(g-terre[k])*(1-std::exp(-dt/(g>terre[k]?.18f:.30f)));if(terre[k]<.01f&&g<=0)terre[k]=0;tm=std::max(tm,terre[k]);}
  if(s.valide&&tm>.02f)sable+=(std::clamp(s.sable,0.f,1.f)-sable)*(temps-derniere_terre>2?1.f:1-std::exp(-dt/.5f));
  melange.vers(s.nature,terre,dt,temps-derniere_terre>2);if(tm>.02f){emet=true;derniere_terre=temps;}if(s.valide)for(float j:s.jets)emet|=j>.05f;
  {float g=s.valide?std::clamp(s.moteur,0.f,1.5f):0;fuite+=(g-fuite)*(1-std::exp(-dt/(g>fuite?.8f:.5f)));if(fuite<.004f&&g<=0)fuite=0; // la fumee du moteur
   if(g>0)noirceur+=(std::clamp(s.suie,0.f,1.f)-noirceur)*(temps-derniere_fuite>5?1.f:1-std::exp(-dt/2.f));if(fuite>.004f){emet=true;derniere_fuite=temps;}}
  if(emet){if(temps-dernier>opt.veille){reset=true;piste.clear();}dernier=temps;}
  if(temps-dernier>opt.veille){reset=true;return false;}
  UINT nlw=std::max(64u,UINT(W*opt.resolution)),nlh=std::max(64u,UINT(H_*opt.resolution));
  if(!t[LOW]||nlw!=lw||nlh!=lh){lw=nlw;lh=nlh;if(!tex(LOW,DXGI_FORMAT_R16G16B16A16_FLOAT,lw,lh,0)||!tex(LOWZ,DXGI_FORMAT_R32_FLOAT,lw,lh,0))return false;}
  if(f!=DXGI_FORMAT_UNKNOWN&&(!t[COPIE]||fw!=W||fh!=H_||copieFmt!=f)){if(!tex(COPIE,f,W,H_,0))return false;copieFmt=f;}fw=W;fh=H_;
  const Obstacle&m=s.moi;V no{snap(m.centre.x-8,.125f),snap(m.centre.y-8,.125f),snap(s.sol-.5f,.125f)};if((!s.valide||s.dt<=0)&&!reset)no=vo;
  V nt{snap(m.centre.x-80,.5f),snap(m.centre.y-80,.5f),snap(s.sol-1.5f,.5f)};if((!s.valide||s.dt<=0)&&!reset)nt=to;
  if(!reset&&len(no-vo)>12)reset=true; // teleportation
  if(reset){piste.clear();precOk=false;grains.vider();}
  c.VolPrev=reset?no:vo;vo=c.VolO=no;c.TrailPrev=reset?nt:to;to=c.TrailO=nt;
  if(emet&&(piste.empty()||temps-piste.back().t>.2))piste.push_back({m.centre,temps});
  while(!piste.empty()&&temps-piste.front().t>opt.veille)piste.erase(piste.begin());
  V lo{m.centre.x-8,m.centre.y-8,to.z},hi{m.centre.x+8,m.centre.y+8,to.z+10};for(auto&p:piste){lo.x=std::min(lo.x,p.p.x-12);lo.y=std::min(lo.y,p.p.y-12);hi.x=std::max(hi.x,p.p.x+12);hi.y=std::max(hi.y,p.p.y+12);}
  c.BMin={std::max(lo.x,to.x+.5f),std::max(lo.y,to.y+.5f),lo.z};c.BMax={std::min(hi.x,to.x+159.5f),std::min(hi.y,to.y+159.5f),hi.z};
  c.P[0]=F4(sable,0,0,0);c.P[1]=F4(m.centre,s.sol);c.P[2]=F4(m.droite,m.demiLarg);c.P[3]=F4(m.avant,m.demiLong);c.P[4]=F4(m.vitesse,m.demiHaut);
  c.P[5]=F4(cam.pos);c.P[6]=F4(cam.droite,.5f*cam.px);c.P[7]=F4(cam.haut,.5f*cam.py);c.P[8]=F4(cam.avant);c.DepthA=cam.a;c.DepthB=cam.b;
  for(int k=0;k<4;k++){c.P[10+k]=F4(s.roue[k],em[k]);c.PrevWheel[k]=F4(rouePrec[k]);rouePrec[k]=s.roue[k];}
  {V src=s.ou_moteur;float k=noirceur;c.Mot[0]=F4(src,s.valide?fuite:0);c.Mot[1]=F4(motPrec,s.large);motPrec=src; // vapeur claire au debut, fumee d'huile noire a la fin
   c.Mot[2]=F4(.80f+(.085f-.80f)*k,.82f+(.080f-.82f)*k,.85f+(.078f-.85f)*k,.75f+.75f*k);c.Mot[3]=F4(s.capot,s.sens,temps-derniere_fuite<opt.veille?1.f:0.f,2.6f+2.2f*k);}
  c.WheelAct=F4(s.glisse[0],s.glisse[1],s.glisse[2],s.glisse[3]);c.PrevValid=precOk?1.f:0.f;precOk=s.valide;
  c.SimDelta=std::max(dt,.001f);c.SimYaw=reset||dt<=0?0:std::clamp(cross(avantPrec,m.avant).z/dt,-4.f,4.f);avantPrec=m.avant;
  c.Time=float(std::fmod(temps,4000.));c.AmbK=1-std::exp(-dt*12);c.Reset=reset?1.f:0.f;UINT n=0;
  std::vector<const Obstacle*> pr;for(auto&a:s.autres)if(a.centre.x>lo.x-8&&a.centre.x<hi.x+8&&a.centre.y>lo.y-8&&a.centre.y<hi.y+8)pr.push_back(&a);
  std::sort(pr.begin(),pr.end(),[&](auto x,auto y){return len(x->centre-m.centre)<len(y->centre-m.centre);}); // les plus proches d'abord
  for(auto pa:pr){if(n>=NB_OBSTACLES)break;const Obstacle&a=*pa;c.Obs[n*4]=F4(a.centre,a.demiLarg);c.Obs[n*4+1]=F4(a.droite,a.demiLong);c.Obs[n*4+2]=F4(a.avant,a.demiHaut);c.Obs[n*4+3]=F4(a.vitesse,float(a.genre));n++;}
  c.NObs=float(n);n=0;for(auto&f:s.souffles){if(n>=NB_SOUFFLES)break;float part=souffle_part(f,dt);if(part<=0)continue;c.Souf[n]=F4(f.pos,f.portee);c.SoufV[n]=F4(f.vitesse*part,0,0,0);n++;}c.NSouf=float(n);
  c.R.TrafficStrength=reg.TrafficStrength*opt.force;c.LowW=float(lw);c.LowH=float(lh);c.FullW=float(W);c.FullH=float(H_);c.Debug=opt.debug?1.f:0.f;float il=1/std::max(.01f,len(opt.lumiere));c.LightDir=opt.lumiere*il;c.Jour=F4(opt.soleil,opt.halo);c.Voute=F4(opt.ciel,0);
  c.SurfaceSoftness=opt.douceur;float force_=c.R.TrafficStrength;c.R=reg;c.R.TrafficStrength=force_;c.Terre=F4(terre[0],terre[1],terre[2],terre[3]);c.TeinteTerre=F4(melange.teinte,melange.suivi);c.AvecTerre=temps-derniere_terre<opt.veille?1.f:0.f;c.TerreDemiVie=melange.demi_vie;c.TerreOpacite=melange.opacite;c.Tint=opt.couleur;c.TintSuivi=opt.teinte;c.BurnJet=opt.jet;c.AmbGain=opt.gain;c.Young=opt.naissante;{float lx=0;for(int k=2;k<4;k++)lx=std::max(lx,std::abs(dot(s.roue[k]-m.centre,m.droite)));
   c.Caisse=F4(std::clamp(lx+.15f,m.demiLarg*.85f,m.demiLarg*1.16f),m.demiLong/.95f,std::clamp(opt.caisse,0.f,1.f),0);} // les pneus affleurent la carrosserie
  {float vi=dot(m.vitesse,m.avant),se=vi<-.5f?-1.f:1.f;phase=std::fmod(phase+dt*(7.f+std::min(std::abs(vi)*.35f,6.f)),6.2831853f);c.Roule={se,0,opt.roulement,phase};}c.Image=float(image++%64);projeter(s,cam,dt,W,H_);return true;}
 // les projectiles : un pas, puis leur place dans l'image pour ne dessiner que la
 void projeter(const Scene&s,const Camera&cam,float dt,UINT W,UINT H_){grains.avancer(dt,s.sol);
  if(s.valide&&dt>0)for(int k=0;k<4;k++){V co=s.roue[k];co.z=s.sol+.02f;grains.lancer(dt,k,co,s.moi.avant,s.moi.droite,s.moi.vitesse,Nature(s.nature[k]),s.jets[k],k>1||s.jets[k]>.76f||s.glisse[k]>0?std::clamp(s.glisse[k]+(s.jets[k]-.6f)*.8f,0.f,1.f):0);}
  for(int i=0;i<NB_NATURES;i++)c.Gteinte[i]=F4(DETAIL[i].grain,DETAIL[i].alpha);float x0=9,y0=9,x1=-9,y1=-9,fx=.5f*cam.px,fy=.5f*cam.py;int n=0;
  for(auto&q:grains.g){V d=q.p-cam.pos;float z=dot(d,cam.avant);if(z<.4f||z>70)continue;float u=.5f+dot(d,cam.droite)/z*fx,v=.5f-dot(d,cam.haut)/z*fy;if(u<-.1f||u>1.1f||v<-.1f||v>1.1f)continue;
   V tr=q.v*(q.brin>1.5f?.011f:.007f);if(q.n==N_HERBE){float l=len(tr);float a=q.age*17+q.r*900;V b{std::cos(a),std::sin(a)*.6f,std::sin(a*1.3f)};tr=b*(.035f+2.5f*q.r)+tr*.3f;(void)l;} // un brin tournoie
   float m=(len(tr)+q.r)/z*std::max(fx,fy)+4.f/H_;x0=std::min(x0,u-m);x1=std::max(x1,u+m);y0=std::min(y0,v-m);y1=std::max(y1,v+m);
   float fin=std::clamp((q.vie-q.age)/.12f,0.f,1.f);c.Gr[n*2]=F4(q.p,q.n==N_HERBE?.009f:q.r);c.Gr[n*2+1]=F4(tr,float(q.n*4+q.ton)+.95f*fin);n++;}
  {float a=0;for(int k=0;k<4;k++)a+=DETAIL[s.nature[k]].albedo*.25f;albedo+=(a-albedo)*(1-std::exp(-dt/.5f));}c.Gx=F4(float(n),opt.ombre,albedo,0);c.Gcadre=F4(x0,y0,x1,y1);(void)W;}
 void debut(ID3D12GraphicsCommandList*l){c.Boule=F4(calque.coul?1.f:0.f,calque.w,calque.h,0);ring=(ring+1)%RING;pos=0;memcpy(map+size_t(ring)*CBT,&c,sizeof c);ID3D12DescriptorHeap*h[]={heap.Get()};l->SetDescriptorHeaps(1,h);l->SetComputeRootSignature(rs.Get());l->SetComputeRootConstantBufferView(0,cb->GetGPUVirtualAddress()+UINT64(ring)*CBT);}
 void simule(ID3D12GraphicsCommandList*l,bool avance){
  const UINT x=16,y=16,z=8;if(!bruit){lectures(l,M(false),T(false));passe(l,Noise,{NOISE},8,8,8);bruit=true;}
  if(!avance)return;int m0=M(false),m1=M(true),t0=T(false),t1=T(true);
  lectures(l,m0,t0);passe(l,Advect,{ADV},x,y,z);passe(l,Curl,{CURL},x,y,z);passe(l,Confine,{FORCED},x,y,z);passe(l,Diverge,{DIV},x,y,z);
  // la pression du pas precedent sert de depart, sauf apres une remise a zero
  if(c.Reset>.5f)passe(l,Clear1,{PRES},x,y,z);
  for(UINT i=0;i<iter;i++){passe(l,Rouge,{PRES},x/2,y,z);passe(l,Noir,{PRES},x/2,y,z);}
  passe(l,Project,{VEL},x,y,z);passe(l,Predict,{PRED,SP},x,y,z);passe(l,Transport,{m1,m1==MA?SA:SB},x,y,z);
  lectures(l,m1,t0);passe(l,TrailStep,{t1,t1==TA?DA:DB},40,40,5);lectures(l,m1,t1);passe(l,OccTrail,{OCC},10,10,1);passe(l,OccFine,{OCCF},4,4,2);passe(l,Light,{LIGHT},8,8,4);
  mPing=!mPing;tPing=!tPing;reset=false;}
 void eclaire(ID3D12GraphicsCommandList*l){lectures(l,M(false),T(false));if(image%4==1||c.Reset>.5f)passe(l,Ambient,{AMB},1,1,1);passe(l,MarchCS,{LOW,LOWZ},(lw+7)/8,(lh+7)/8,1);}
 // "mesure" : l'image sans les explosions, pour que leur eclair ne fausse pas la lumiere de la fumee.
 // Avant le DLSS : rend une copie de l'image avec la fumee. L'image du jeu n'est pas touchee.
 ID3D12Resource* avant(ID3D12GraphicsCommandList*l,ID3D12Resource*coul,ID3D12Resource*pr,bool avance,ID3D12Resource*mesure=nullptr){scene=mesure?mesure:coul;prof=pr;debut(l);simule(l,avance);eclaire(l);if(scene!=coul){scene=coul;lectures(l,M(false),T(false));}passe(l,Compose,{COPIE},(fw+7)/8,(fh+7)/8,1);
  D3D12_RESOURCE_BARRIER b{};b.Transition={t[COPIE].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,st[COPIE],D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};st[COPIE]=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;l->ResourceBarrier(1,&b);return t[COPIE].Get();}
 // Apres le DLSS : ajoute la fumee sur l'image de sortie.
 void apres(ID3D12GraphicsCommandList*l,ID3D12Resource*coul,ID3D12Resource*pr,ID3D12Resource*out,bool avance){scene=coul;prof=pr;debut(l);simule(l,avance);eclaire(l);auto d=out->GetDesc();passe(l,ComposeOut,{},UINT(d.Width+7)/8,(d.Height+7)/8,1,out);}
};
}
