// Banc d'essai du branchement DLSS : le vrai detour, sur la vraie carte graphique, avec un faux DLSS au bout.
// Verifie l'image et le guide donnes au Ray Reconstruction, leur remise en place, le decalage au sous-pixel et le rebranchement.
#include "dlss.hpp"
#include <cstdarg>
#include <map>
using namespace boom;
static std::string dit_;static std::mutex mx_;
namespace boom::dlss{void journal(const char*f,...){char b[600];va_list a;va_start(a,f);vsnprintf(b,600,f,a);va_end(a);std::lock_guard g(mx_);dit_+=b;dit_+='\n';printf("    | %s\n",b);}}
struct ID3D11Resource;using Res=unsigned;
// memes methodes, dans le meme ordre, que NVSDK_NGX_Parameter (nvsdk_ngx_params.h) : le compilateur range la table comme NVIDIA
struct Param{
 virtual void Set(const char*,unsigned long long)=0;virtual void Set(const char*,float)=0;virtual void Set(const char*,double)=0;virtual void Set(const char*,unsigned)=0;virtual void Set(const char*,int)=0;virtual void Set(const char*,ID3D11Resource*)=0;virtual void Set(const char*,ID3D12Resource*)=0;virtual void Set(const char*,void*)=0;
 virtual Res Get(const char*,unsigned long long*)const=0;virtual Res Get(const char*,float*)const=0;virtual Res Get(const char*,double*)const=0;virtual Res Get(const char*,unsigned*)const=0;virtual Res Get(const char*,int*)const=0;virtual Res Get(const char*,ID3D11Resource**)const=0;virtual Res Get(const char*,ID3D12Resource**)const=0;virtual Res Get(const char*,void**)const=0;virtual void Reset()=0;};
struct Faux:Param{std::map<std::string,void*> p;std::map<std::string,double> n;
#define N_(T) void Set(const char*k,T v)override{n[k]=double(v);} Res Get(const char*k,T*o)const override{auto i=n.find(k);if(i==n.end())return 0;*o=T(i->second);return 1;}
#define P_(T) void Set(const char*k,T v)override{p[k]=(void*)v;} Res Get(const char*k,T*o)const override{auto i=p.find(k);if(i==p.end())return 0;*o=(T)i->second;return 1;}
 N_(unsigned long long)N_(float)N_(double)N_(unsigned)N_(int)P_(ID3D11Resource*)P_(ID3D12Resource*)P_(void*)
 void Reset()override{}};
static const char*AVANT="DLSSD.ColorBeforeTransparency";static ID3D12Resource*vue_couleur,*vu_guide;static int appels_=0;
static unsigned faux_dlss(ID3D12GraphicsCommandList*,const void*,void*p,void*){appels_++;auto*f=(Faux*)(Param*)p;vue_couleur=(ID3D12Resource*)f->p["Color"];auto i=f->p.find(AVANT);vu_guide=i==f->p.end()?nullptr:(ID3D12Resource*)i->second;return 1;}
static int echecs=0;static void verifie(bool b,const char*t){printf("%s %s\n",b?"OK    ":"ECHEC ",t);echecs+=!b;}
int main(){const UINT W=1280,H=720;
 ComPtr<ID3D12Debug> dbg;if(SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&dbg))))dbg->EnableDebugLayer();ComPtr<ID3D12Device> dev;if(FAILED(D3D12CreateDevice(nullptr,D3D_FEATURE_LEVEL_12_0,IID_PPV_ARGS(&dev)))){printf("ECHEC carte\n");return 1;}
 ComPtr<ID3D12CommandQueue> q;D3D12_COMMAND_QUEUE_DESC qd{};dev->CreateCommandQueue(&qd,IID_PPV_ARGS(&q));ComPtr<ID3D12CommandAllocator> al;dev->CreateCommandAllocator(qd.Type,IID_PPV_ARGS(&al));ComPtr<ID3D12GraphicsCommandList> l;dev->CreateCommandList(0,qd.Type,al.Get(),nullptr,IID_PPV_ARGS(&l));
 ComPtr<ID3D12Fence> fe;dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fe));UINT64 fv=0;HANDLE ev=CreateEventW(0,0,0,0);
 auto run=[&]{l->Close();ID3D12CommandList*ls[]={l.Get()};q->ExecuteCommandLists(1,ls);q->Signal(fe.Get(),++fv);fe->SetEventOnCompletion(fv,ev);WaitForSingleObject(ev,INFINITE);al->Reset();l->Reset(al.Get(),nullptr);};
 auto tex=[&](DXGI_FORMAT f){ComPtr<ID3D12Resource> r;D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=W;d.Height=H;d.DepthOrArraySize=d.MipLevels=1;d.Format=f;d.SampleDesc.Count=1;dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,nullptr,IID_PPV_ARGS(&r));return r;};
 auto co=tex(DXGI_FORMAT_R16G16B16A16_FLOAT),de=tex(DXGI_FORMAT_R32_FLOAT),autre=tex(DXGI_FORMAT_R16G16B16A16_FLOAT);
 // camera en (10, 20, 5) qui regarde vers +y, un peu tournee
 const V pos{10,20,5};const float an=.3f;V r{std::cos(an),std::sin(an),0},f{-std::sin(an),std::cos(an),0},u{0,0,1};float v_[4][4]{},c_[4][4]{};
 {V ax[3]={r,u,f};for(int j=0;j<3;j++){v_[0][j]=ax[j].x;v_[1][j]=ax[j].y;v_[2][j]=ax[j].z;v_[3][j]=-dot(pos,ax[j]);}v_[3][3]=1;c_[1][1]=1.6f;c_[0][0]=1.6f*H/W;c_[2][3]=1;c_[2][2]=0;c_[3][2]=.1f;}
 Faux p;p.p["Color"]=co.Get();p.p["Depth"]=de.Get();p.p["WorldToViewMatrix"]=v_;p.p["ViewToClipMatrix"]=c_;p.n["DLSS.Render.Subrect.Dimensions.Width"]=W;p.n["DLSS.Render.Subrect.Dimensions.Height"]=H;
 dlss::Carte k{(Param*)&p};
 // ---- sous-pixel : un point du decor, dessine avec la projection decalee du jeu, doit tomber sous le rayon de son pixel
 {float jx=.37f,jy=-.21f;p.n["Jitter.Offset.X"]=jx;p.n["Jitter.Offset.Y"]=jy;Camera a,b,c;bool ok=dlss::camera(k,a,W,H,true);
  c_[2][0]=2*jx/W;c_[2][1]=-2*jy/H;ok&=dlss::camera(k,b,W,H,true);
  float pire=0;for(V P:{V{4,60,12},V{-15,48,3},V{1,90,-4}}){V e=P-pos;float x=dot(e,r),y=dot(e,u),z=dot(e,f),cx=x*c_[0][0]+z*c_[2][0],cy=y*c_[1][1]+z*c_[2][1];float ux=.5f+.5f*cx/z,uy=.5f-.5f*cy/z;
   for(auto*m:{&a,&b}){V d=m->avant+m->droite*((ux-.5f)/(.5f*m->px))+m->haut*((.5f-uy)/(.5f*m->py));V q2=pos+d*z;pire=std::max(pire,len(q2-P)/z*W);}}
  printf("  ecart au pire : %.4f pixel\n",pire);verifie(ok&&pire<.01f,"sous-pixel : volumes et decor coincident, decalage donne a part ou dans la matrice");
  c_[2][0]=c_[2][1]=0;ok=dlss::camera(k,c,W,H,false);verifie(ok&&len(c.avant-f)<1e-5f,"apres le DLSS, ou option coupee : aucun decalage");}
 // ---- le vrai detour
 dlss::vrai=faux_dlss;Tir t;t.id=1;t.type=FRAPPE;t.pos=pos+f*25+V{0,0,-3};t.n=1;t.impact[0]=t.pos;t.dir={};t.echelle=.4f;t.duree=14;t.style[0]=COLLANTE;
 auto image=[&](float age){{std::lock_guard g(dlss::partage.mx);t.age=age;dlss::partage.tirs={t};}vue_couleur=vu_guide=nullptr;unsigned x=dlss::detour(l.Get(),nullptr,(Param*)&p,nullptr);run();return x==1;};
 int essais=0;bool ok=true;for(;essais<600&&(vue_couleur==nullptr||vue_couleur==co.Get());essais++){ok&=image(.1f+essais*.002f);Sleep(5);}
 verifie(ok&&vue_couleur&&vue_couleur!=co.Get(),"le DLSS recoit l'image avec l'explosion");
 verifie(vu_guide==co.Get(),"et l'image d'origine en guide avant transparence");
 verifie(p.p["Color"]==co.Get()&&p.p[AVANT]==nullptr,"apres l'appel, les parametres du jeu sont remis comme avant");
 p.p[AVANT]=autre.Get();image(.6f);verifie(vue_couleur!=co.Get()&&vu_guide==autre.Get()&&p.p[AVANT]==autre.Get(),"un guide deja fourni par le jeu est respecte");p.p[AVANT]=nullptr;
 {std::lock_guard g(dlss::partage.mx);dlss::partage.r.DlssGuide=0;}image(.7f);verifie(vue_couleur!=co.Get()&&!vu_guide,"DlssGuide = 0 : aucun guide");
 {std::lock_guard g(dlss::partage.mx);dlss::partage.r.DlssGuide=1;}{std::lock_guard g(dlss::partage.mx);dlss::partage.tirs.clear();}vu_guide=nullptr;dlss::detour(l.Get(),nullptr,(Param*)&p,nullptr);run();verifie(vue_couleur==co.Get()&&!vu_guide,"rien a dessiner : l'appel du jeu passe intact");
 // ---- budget de la carte graphique : la finesse baisse, l'image reste, puis tout revient
 {auto regle=[](float b){std::lock_guard g(dlss::partage.mx);dlss::partage.r.GpuBudget=b;};verifie(dit_.find("effets prepares a l'avance")!=std::string::npos&&dit_.find("echauffement impossible")==std::string::npos,"effets prepares au chargement, avec leur reserve");
  bool vu=true;size_t r0=dlss::moteur.tenues;regle(.001f);for(int i=0;i<140;i++){vu&=image(.8f+i*.01f)&&vue_couleur!=co.Get();}verifie(dlss::moteur.cran==4&&vu,"budget depasse : finesse reduite de moitie, l'effet reste a l'image");
  regle(0);for(int i=0;i<3;i++)image(2.3f+i*.01f);verifie(dlss::moteur.cran==8,"budget coupe : pleine finesse");regle(5);verifie(dlss::moteur.tenues>=r0&&dlss::moteur.commande==nullptr,"aucune texture creee pendant l'explosion");
  auto s=fluidite::carte.dire();printf("    | %s\n",s.c_str());verifie(s.find("Ray Reconstruction")!=std::string::npos,"temps de la carte graphique releves");}
 verifie(!dlss::casse,"aucun arret de securite");
 // ---- rebranchement
 HMODULE k32=GetModuleHandleW(L"kernel32.dll");void*nv=(void*)GetProcAddress(k32,"GetTickCount64");void*mod=(void*)GetProcAddress(GetModuleHandleW(L"d3d12.dll"),"D3D12CreateDevice");void*caze=(void*)&dlss::detour;
 verifie(!dlss::rebrancher(&caze,k32)&&caze==(void*)&dlss::detour,"branchement en place : rien a faire");
 caze=(void*)dlss::vrai;verifie(dlss::rebrancher(&caze,k32)&&caze==(void*)&dlss::detour,"fonction d'origine remise par le lanceur : rebranche");
 caze=mod;auto anc=dlss::vrai;verifie(!dlss::rebrancher(&caze,k32)&&caze==mod&&dlss::vrai==anc,"un autre mod branche apres nous : on n'y touche pas");
 caze=nv;verifie(dlss::rebrancher(&caze,k32)&&(void*)dlss::vrai==nv,"module NVIDIA recharge ailleurs : rebranche sur la nouvelle fonction");
 dlss::vrai=faux_dlss;for(int i=0;i<300&&travaux;i++)Sleep(10);
 ComPtr<ID3D12InfoQueue> iq;int e=0;if(SUCCEEDED(dev.As(&iq)))for(UINT64 i=0;i<iq->GetNumStoredMessages();i++){SIZE_T s=0;iq->GetMessage(i,nullptr,&s);std::vector<char> b(s);auto*m=(D3D12_MESSAGE*)b.data();iq->GetMessage(i,m,&s);if(m->Severity<=D3D12_MESSAGE_SEVERITY_WARNING&&e++<5)printf("CONTROLE: %s\n",m->pDescription);}
 verifie(!e,"couche de controle D3D12 : aucun reproche");printf("%d echec(s)\n",echecs);fflush(stdout);_exit(echecs!=0);}
