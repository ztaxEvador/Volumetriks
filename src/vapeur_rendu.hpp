// Condensation des avions (vapeur.hlsl) : un pas de fluide autour de l'aile, une mesure de lumiere, un dessin. Rien ne tourne quand il
// n'y a pas de vapeur. Ne change jamais l'etat des textures du jeu.
#pragma once
#include "pneus_rendu.hpp"
#include "vapeur.hpp"
#include "shaders_vapeur.h"
namespace boom::vapeur {
using pneus::F4;using Microsoft::WRL::ComPtr;
struct alignas(16) Const{F4 CamR,CamU,CamF,CamW,Pos,R,A,U,Aile,Aile2,Dim,K,Cadre,Boite,Bas,Haut,Avion,Grille,Flux,Tour,Derive,PA[POINTS],PB[POINTS],PF[POINTS],Sol,Teinte;};
struct Moteur{
 enum{BRUIT,LUM,CAL,COPIE,VA,VB,VC,ROT,DIV,PRES,LIS,NB};enum Pass{Bruit,Mesure,Recale,Transport,Rotationnel,Forces,Diverge,Rouge,Noir,Vide,Projette,Lisse,Compose,ComposeOut,NP};
 ComPtr<ID3D12Device> dev;ComPtr<ID3D12RootSignature> rs;ComPtr<ID3D12PipelineState> pso[NP];ComPtr<ID3D12Resource> t[NB],cb,relu;float recalage[4]{};int a_lire=0;bool lu=false;D3D12_RESOURCE_STATES st[NB]{};DXGI_FORMAT fmt[NB]{};
 ComPtr<ID3D12DescriptorHeap> heap;UINT inc=0,ring=0,pos=0;static constexpr UINT RING=16,PAR=512,CBT=(sizeof(Const)+255)&~255u;uint8_t*map=nullptr;std::vector<std::pair<int,ComPtr<ID3D12Resource>>> tombe;
 V soleil{-.42f,-.32f,.85f},teinte{1,.995f,.985f};Const c{};UINT fw=0,fh=0,image=0;DXGI_FORMAT copieFmt{};bool ok=false,bruit=false;double derniere=-1e9,horloge=0;std::string erreur;V vent,derive;
 bool echec(const char*w,HRESULT h){char b[160];snprintf(b,160,"%s (0x%08X)",w,(unsigned)h);erreur=b;ok=false;return false;}
 bool tex(int i,DXGI_FORMAT f,UINT w,UINT h,UINT d){D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};D3D12_RESOURCE_DESC r{};r.Dimension=d?D3D12_RESOURCE_DIMENSION_TEXTURE3D:D3D12_RESOURCE_DIMENSION_TEXTURE2D;r.Width=w;r.Height=h;r.DepthOrArraySize=UINT16(d?d:1);r.MipLevels=1;r.Format=f;r.SampleDesc.Count=1;r.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  if(t[i])tombe.push_back({32,t[i]});t[i].Reset();HRESULT hr=dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,nullptr,IID_PPV_ARGS(&t[i]));if(FAILED(hr))return echec("texture",hr);st[i]=D3D12_RESOURCE_STATE_UNORDERED_ACCESS;fmt[i]=f;return true;}
 bool init(ID3D12Device*d){dev=d;D3D12_DESCRIPTOR_RANGE ra[2]{{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,10,0,0,0},{D3D12_DESCRIPTOR_RANGE_TYPE_UAV,5,0,0,0}};D3D12_ROOT_PARAMETER rp[3]{};rp[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_CBV;for(int i=0;i<2;i++){rp[1+i].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;rp[1+i].DescriptorTable={1,&ra[i]};}
  D3D12_STATIC_SAMPLER_DESC sa[2]{};for(int i=0;i<2;i++){sa[i].Filter=D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;sa[i].AddressU=sa[i].AddressV=sa[i].AddressW=i?D3D12_TEXTURE_ADDRESS_MODE_CLAMP:D3D12_TEXTURE_ADDRESS_MODE_WRAP;sa[i].MaxLOD=D3D12_FLOAT32_MAX;sa[i].ShaderRegister=i;}D3D12_ROOT_SIGNATURE_DESC rd{3,rp,2,sa,D3D12_ROOT_SIGNATURE_FLAG_NONE};ComPtr<ID3DBlob> bl,er;
  auto ser=(PFN_D3D12_SERIALIZE_ROOT_SIGNATURE)GetProcAddress(LoadLibraryW(L"d3d12.dll"),"D3D12SerializeRootSignature");if(!ser)return echec("d3d12",0);HRESULT hr=ser(&rd,D3D_ROOT_SIGNATURE_VERSION_1,&bl,&er);if(FAILED(hr))return echec("signature",hr);
  if(FAILED(hr=dev->CreateRootSignature(0,bl->GetBufferPointer(),bl->GetBufferSize(),IID_PPV_ARGS(&rs))))return echec("signature",hr);
  struct{const void*p;size_t n;}co[NP]{{gv_Bruit,sizeof gv_Bruit},{gv_Mesure,sizeof gv_Mesure},{gv_Recale,sizeof gv_Recale},{gv_Transport,sizeof gv_Transport},{gv_Rotationnel,sizeof gv_Rotationnel},{gv_Forces,sizeof gv_Forces},{gv_Diverge,sizeof gv_Diverge},{gv_Rouge,sizeof gv_Rouge},{gv_Noir,sizeof gv_Noir},{gv_Vide,sizeof gv_Vide},{gv_Projette,sizeof gv_Projette},{gv_Lisse,sizeof gv_Lisse},{gv_Compose,sizeof gv_Compose},{gv_ComposeOut,sizeof gv_ComposeOut}};
  for(int i=0;i<NP;i++){D3D12_COMPUTE_PIPELINE_STATE_DESC pd{};pd.pRootSignature=rs.Get();pd.CS={co[i].p,co[i].n};if(FAILED(hr=dev->CreateComputePipelineState(&pd,IID_PPV_ARGS(&pso[i]))))return echec("programme",hr);}
  D3D12_DESCRIPTOR_HEAP_DESC hd{D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,RING*PAR,D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,0};if(FAILED(hr=dev->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&heap))))return echec("descripteurs",hr);inc=dev->GetDescriptorHandleIncrementSize(hd.Type);
  D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_UPLOAD};D3D12_RESOURCE_DESC r{};r.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;r.Width=size_t(RING)*CBT;r.Height=r.DepthOrArraySize=r.MipLevels=1;r.SampleDesc.Count=1;r.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  if(FAILED(hr=dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&cb))))return echec("tampon",hr);cb->Map(0,nullptr,(void**)&map);
  r.Width=256;hp.Type=D3D12_HEAP_TYPE_READBACK;if(FAILED(hr=dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&r,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&relu))))return echec("relecture",hr);
  return ok=tex(CAL,DXGI_FORMAT_R32_FLOAT,4,1,0)&&tex(BRUIT,DXGI_FORMAT_R16G16_FLOAT,64,64,64)&&tex(LUM,DXGI_FORMAT_R32_FLOAT,1,1,0)&&fluide();}
 static constexpr UINT GX=128,GY=160,GZ=48;static constexpr int ITER=7;bool neuf=true,avance=false;float t_sim=-1;double actif=-1e9; // environ 40 Mo
 bool fluide(){for(int i:{VA,VB,VC,ROT})if(!tex(i,DXGI_FORMAT_R16G16B16A16_FLOAT,GX,GY,GZ))return false;return tex(DIV,DXGI_FORMAT_R16_FLOAT,GX,GY,GZ)&&tex(PRES,DXGI_FORMAT_R32_FLOAT,GX,GY,GZ)&&tex(LIS,DXGI_FORMAT_R32_FLOAT,GX,GY,GZ);}
 V centre()const{return milieu;}V milieu{};
 // Rend vrai s'il y a de la vapeur a dessiner cette image.
 bool prepare(const Scene&s,const Camera&cam,UINT W,UINT H,DXGI_FORMAT f){boom::Moteur::menage(tombe);horloge+=s.dt;if(s.rien)return false;
  if(f!=DXGI_FORMAT_UNKNOWN&&(!t[COPIE]||fw!=W||fh!=H||copieFmt!=f)){if(!tex(COPIE,f,W,H,0))return false;copieFmt=f;}fw=W;fh=H;milieu=s.pos;
  c.Sol=F4(soleil,0);c.Teinte=F4(teinte,0);float fx=.5f*cam.px,fy=.5f*cam.py;c.CamR=F4(cam.droite,fx);c.CamU=F4(cam.haut,fy);c.CamF=F4(cam.avant,s.pas1);auto mo=[](float x){return x-64*std::floor(x/64);};c.CamW=F4(mo(cam.pos.x),mo(cam.pos.y),mo(cam.pos.z),s.temps);
  c.Bas=F4(s.bas);c.Haut=F4(s.plafond);const auto&l=s.aile;V p=s.pos-cam.pos;c.Pos=F4(p,s.force);c.R=F4(s.droite,l.envergure);c.A=F4(s.avant,l.longueur);c.U=F4(s.haut,s.gain);c.Aile={l.attaque0,l.attaque1,l.fuite0,l.fuite1};
  float va=std::max(20.f,dot(s.vitesse,s.avant));c.Aile2={l.haut0,l.haut1,std::clamp(-dot(s.vitesse,s.droite)/va,-.25f,.25f),std::clamp(-dot(s.vitesse,s.haut)/va,-.08f,.3f)}; // l'air passe au-dessus de l'avion cabre
  c.Dim={float(W),float(H),cam.a,cam.b};
  // la grille suit l'avion ; le vent simule est ralenti, sinon la vapeur traverserait la grille en quatre images
  {float h=2.32f*l.envergure/GX,vs=std::clamp(len(s.vitesse)*.25f,15.f,29.f),v=std::max(15.f,len(s.vitesse)),kv=vs/v;c.Grille=F4(-.5f*h*GX,l.attaque0+.30f*l.longueur+.6f-h*GY,(l.haut0+l.haut1)*.5f-1.25f*h*GZ/4.5f,h);
   float ci=.05f+.17f*s.force;V w{std::clamp(-dot(s.vitesse,s.droite)*kv,-.25f*vs,.25f*vs),-vs,std::clamp(-dot(s.vitesse,s.haut)*kv,-.1f*vs,.2f*vs)};w.z=std::max(w.z,ci*vs); // incidence : c'est elle qui fait porter l'aile
   float d=t_sim<0?0:s.temps-t_sim;if(d<-1)d=.016f;d=std::clamp(d,0.f,.04f);if(s.force>.004f)actif=horloge;bool vit=horloge-actif<.6;if(!vit)neuf=true;avance=vit&&(d>0||neuf);if(neuf)d=.016f;t_sim=s.temps;
   if(neuf){vent=w;derive={};}else vent=vent+(w-vent)*(1-std::exp(-d/.25f));w=vent;if(avance)derive=derive+w*d; // cumule : une petite variation de vitesse ne deplace pas tout le grain
   c.Derive=F4(derive,s.pas2);c.Flux=F4(w,d);c.Tour=F4(s.tourne*kv,neuf?1.f:0.f);if(avance)neuf=false;}
  const bool nappe=horloge-actif<.6;
  // cadres : seuls les pixels qui peuvent voir la vapeur sont calcules
  struct Rect{float x0=1e9f,y0=1e9f,x1=-1e9f,y1=-1e9f;bool plein=false;}boite,tout;
  auto voir=[&](Rect&r,V q,float marge){float z=dot(q,cam.avant);if(z<.6f){r.plein=true;return;}float x=(.5f+dot(q,cam.droite)/z*fx)*W,y=(.5f-dot(q,cam.haut)/z*fy)*H,m=marge/z*fx*W+3;r.x0=std::min(r.x0,x-m);r.y0=std::min(r.y0,y-m);r.x1=std::max(r.x1,x+m);r.y1=std::max(r.y1,y+m);};
  if(nappe)for(int i=0;i<8;i++){V g{c.Grille.x,c.Grille.y,c.Grille.z};float h=c.Grille.w;voir(boite,p+s.droite*(g.x+(i&1?h*GX:0))+s.avant*(g.y+(i&2?h*GY+3:-4.f))+s.haut*(g.z+(i&4?h*GZ:0)),.2f);}
  tout=boite;int n=0;for(int i=0;i<s.n;i++){c.PA[i]=F4(s.a[i]-cam.pos);c.PB[i]=F4(s.b[i]-cam.pos);c.PF[i]={s.age[i],s.part[i],0,0};bool u=s.part[i]>.01f||i&&s.part[i-1]>.01f||i+1<s.n&&s.part[i+1]>.01f;if(u){n=i+1;
    for(auto&q:{c.PA[i],c.PB[i]}){V w{q.x,q.y,q.z};if(dot(w,cam.avant)>.6f)voir(tout,w,3.f);else if(i&&(dot(s.a[i-1]-cam.pos,cam.avant)>.6f||dot(s.b[i-1]-cam.pos,cam.avant)>.6f)||i+1<s.n&&(dot(s.a[i+1]-cam.pos,cam.avant)>.6f||dot(s.b[i+1]-cam.pos,cam.avant)>.6f))tout.plein=true;}}}
  Rect corps;for(int i=0;i<8;i++)voir(corps,p+s.droite*(i&1?s.plafond.x:s.bas.x)+s.avant*(i&2?s.plafond.y+4:s.bas.y-7)+s.haut*(i&4?s.plafond.z:s.bas.z),0);
  auto cadre=[&](const Rect&r){return r.plein?F4(0,0,float(W),float(H)):F4(r.x0,r.y0,r.x1,r.y1);};c.Cadre=cadre(tout);c.Boite=cadre(boite);c.Avion=cadre(corps);
  if(!tout.plein&&(tout.x1<0||tout.y1<0||tout.x0>W||tout.y0>H||tout.x1<tout.x0))return false;
  c.K=F4(float(n),horloge-derniere>1?1.f:1-std::exp(-s.dt*4),float(image++%64),nappe?1.f:0.f);derniere=horloge;return true;}
 D3D12_CPU_DESCRIPTOR_HANDLE cpu(UINT i){auto h=heap->GetCPUDescriptorHandleForHeapStart();h.ptr+=SIZE_T(ring*PAR+i)*inc;return h;}
 D3D12_GPU_DESCRIPTOR_HANDLE gpu(UINT i){auto h=heap->GetGPUDescriptorHandleForHeapStart();h.ptr+=UINT64(ring*PAR+i)*inc;return h;}
 void passe(ID3D12GraphicsCommandList*l,Pass p,int sortie,ID3D12Resource*coul,ID3D12Resource*pr,ID3D12Resource*ext,UINT x,UINT y,UINT z,int vel=VA){
  D3D12_RESOURCE_BARRIER ba[NB+1];UINT n=0;for(int i=0;i<NB;i++){if(!t[i])continue;auto s=i==sortie?D3D12_RESOURCE_STATE_UNORDERED_ACCESS:D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;ba[n]={};if(st[i]==s){if(i==sortie){ba[n].Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;ba[n++].UAV.pResource=t[i].Get();}continue;}ba[n++].Transition={t[i].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,st[i],s};st[i]=s;}
  if(ext){ba[n]={};ba[n].Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;ba[n++].UAV.pResource=ext;}if(n)l->ResourceBarrier(n,ba);
  auto srv=[&](ID3D12Resource*r,DXGI_FORMAT f,bool d3){D3D12_SHADER_RESOURCE_VIEW_DESC d{};d.Format=f;d.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;if(d3){d.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE3D;d.Texture3D.MipLevels=1;}else{d.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;d.Texture2D.MipLevels=1;}dev->CreateShaderResourceView(r,&d,cpu(pos++));};
  auto li=pneus::Moteur::lisible;UINT b=pos;srv(coul,coul?li(coul->GetDesc().Format):DXGI_FORMAT_R16G16B16A16_FLOAT,false);srv(pr,pr?li(pr->GetDesc().Format):DXGI_FORMAT_R32_FLOAT,false);srv(t[BRUIT].Get(),fmt[BRUIT],true);srv(t[LUM].Get(),fmt[LUM],false);srv(t[CAL].Get(),fmt[CAL],false);for(int i:{vel,int(ROT),int(DIV),int(PRES),int(LIS)})srv(t[i].Get(),fmt[i],true);l->SetComputeRootDescriptorTable(1,gpu(b));
  b=pos;for(int k=0;k<5;k++){D3D12_UNORDERED_ACCESS_VIEW_DESC d{};ID3D12Resource*r=nullptr;d.ViewDimension=k>=2?D3D12_UAV_DIMENSION_TEXTURE3D:D3D12_UAV_DIMENSION_TEXTURE2D;d.Format=k==2?DXGI_FORMAT_R16G16_FLOAT:k==3?DXGI_FORMAT_R16G16B16A16_FLOAT:k?DXGI_FORMAT_R32_FLOAT:DXGI_FORMAT_R16G16B16A16_FLOAT;if(k>=2)d.Texture3D.WSize=UINT(-1);
   if(k==0&&ext){r=ext;d.Format=li(ext->GetDesc().Format);}else if(k==0&&sortie==COPIE){r=t[COPIE].Get();d.Format=fmt[COPIE];}else if(k==1&&(sortie==LUM||sortie==CAL))r=t[sortie].Get();else if(k==2&&sortie==BRUIT)r=t[BRUIT].Get();else if(k==3&&(sortie>=VA&&sortie<=ROT))r=t[sortie].Get();else if(k==4&&(sortie==DIV||sortie==PRES||sortie==LIS)){r=t[sortie].Get();d.Format=fmt[sortie];}dev->CreateUnorderedAccessView(r,nullptr,&d,cpu(pos++));}
  l->SetComputeRootDescriptorTable(2,gpu(b));l->SetPipelineState(pso[p].Get());l->Dispatch(x,y,z);if(ext){D3D12_RESOURCE_BARRIER u{};u.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;u.UAV.pResource=ext;l->ResourceBarrier(1,&u);}}
 void simule(ID3D12GraphicsCommandList*l){const UINT x=GX/8,y=GY/8,z=GZ/8;auto f=[&](Pass p,int o,int v,UINT q){passe(l,p,o,nullptr,nullptr,nullptr,q,y,z,v);};
  f(Transport,VB,VA,x);f(Rotationnel,ROT,VB,x);f(Forces,VC,VB,x);f(Diverge,DIV,VC,x);if(c.Tour.w>.5f)f(Vide,PRES,VC,x);for(int i=0;i<ITER;i++){f(Rouge,PRES,VC,x/2);f(Noir,PRES,VC,x/2);}f(Projette,VA,VC,x);f(Lisse,LIS,VA,x);}
 void debut(ID3D12GraphicsCommandList*l,ID3D12Resource*coul,ID3D12Resource*pr){ring=(ring+1)%RING;pos=0;memcpy(map+size_t(ring)*CBT,&c,sizeof c);ID3D12DescriptorHeap*h[]={heap.Get()};l->SetDescriptorHeaps(1,h);l->SetComputeRootSignature(rs.Get());l->SetComputeRootConstantBufferView(0,cb->GetGPUVirtualAddress()+UINT64(ring)*CBT);
  if(!bruit){passe(l,Bruit,BRUIT,nullptr,nullptr,nullptr,8,8,8);bruit=true;}if(avance)simule(l);passe(l,Mesure,LUM,coul,pr,nullptr,1,1,1);passe(l,Recale,CAL,coul,pr,nullptr,1,1,1);
  // relecture du recalage, pour le journal : demandee une fois de temps en temps, lue bien apres
  if(a_lire&&--a_lire==0){void*q=nullptr;D3D12_RANGE z{0,16};if(SUCCEEDED(relu->Map(0,&z,&q))){memcpy(recalage,q,16);D3D12_RANGE v{0,0};relu->Unmap(0,&v);lu=true;}}
  else if(!a_lire&&image%64==40){a_lire=8;D3D12_RESOURCE_BARRIER b{};b.Transition={t[CAL].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,st[CAL],D3D12_RESOURCE_STATE_COPY_SOURCE};l->ResourceBarrier(1,&b);D3D12_TEXTURE_COPY_LOCATION d{relu.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT},s{t[CAL].Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};d.PlacedFootprint={0,{DXGI_FORMAT_R32_FLOAT,4,1,1,256}};l->CopyTextureRegion(&d,0,0,0,&s,nullptr);st[CAL]=D3D12_RESOURCE_STATE_COPY_SOURCE;}}
 ID3D12Resource*avant(ID3D12GraphicsCommandList*l,ID3D12Resource*coul,ID3D12Resource*pr){debut(l,coul,pr);passe(l,Compose,COPIE,coul,pr,nullptr,(fw+7)/8,(fh+7)/8,1);
  D3D12_RESOURCE_BARRIER b{};b.Transition={t[COPIE].Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,st[COPIE],D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};st[COPIE]=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;l->ResourceBarrier(1,&b);return t[COPIE].Get();}
 void apres(ID3D12GraphicsCommandList*l,ID3D12Resource*coul,ID3D12Resource*pr,ID3D12Resource*out){debut(l,coul,pr);auto d=out->GetDesc();passe(l,ComposeOut,-1,coul,pr,out,UINT(d.Width+7)/8,(d.Height+7)/8,1);}
};
}
