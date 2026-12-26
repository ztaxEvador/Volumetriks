// Banc d'essai du rendu hors du jeu : sol, immeubles, ciel synthetiques ; ecrit des images PPM et le temps GPU.
// essai_rendu [largeur hauteur [frappe|nuke [kt]]]  — memes reglages que airstrike.ini si present.
#include "rendu.hpp"
#include "soleil.hpp"
#include "tir.hpp"
#include "jeu.hpp"
#include <d3d12sdklayers.h>
#include <dxgi1_6.h>
#include <vector>
#include <cstdio>
using namespace boom;
#define HR(x) do{HRESULT h_=(x);if(FAILED(h_)){printf("ECHEC %s 0x%08X\n",#x,(unsigned)h_);return 1;}}while(0)
static uint16_t half(float f){uint32_t x;memcpy(&x,&f,4);int e=int((x>>23)&255)-112;uint32_t m=(x>>13)&1023;if(e<=0)return 0;if(e>30)return 31743;return uint16_t(((x>>16)&0x8000)|(e<<10)|m);}
static float unhalf(uint16_t h){int e=(h>>10)&31;float m=(h&1023)/1024.f;float v=e?std::ldexp(1+m,e-15):std::ldexp(m,-14);return h&0x8000?-v:v;}
static ID3D12QueryHeap*PQ;static std::vector<int> PP;static void sonde_(ID3D12GraphicsCommandList*l,int p){if(PP.size()<1023){PP.push_back(p);l->EndQuery(PQ,D3D12_QUERY_TYPE_TIMESTAMP,UINT(PP.size()));}}
static double ms_(){LARGE_INTEGER c,f;QueryPerformanceCounter(&c);QueryPerformanceFrequency(&f);return c.QuadPart*1000./f.QuadPart;}
static std::shared_ptr<const boom::Relief> relTard; // TARD=t : le relief n'arrive qu'a cet instant
int main(int ac,char**av){
 int W=ac>1?atoi(av[1]):1280,H=ac>2?atoi(av[2]):720;bool nuc=ac>3&&av[3][0]=='n',petit=ac>3&&av[3][0]=='j',feu=ac>3&&av[3][0]=='b';float kt=ac>4?float(atof(av[4])):20;
 ComPtr<ID3D12Debug1> dbg;if(!getenv("RAPIDE")&&SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&dbg))))dbg->EnableDebugLayer();
 ComPtr<IDXGIFactory6> fa;HR(CreateDXGIFactory1(IID_PPV_ARGS(&fa)));ComPtr<IDXGIAdapter1> ad;HR(fa->EnumAdapterByGpuPreference(0,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&ad)));
 ComPtr<ID3D12Device> dev;HR(D3D12CreateDevice(ad.Get(),D3D_FEATURE_LEVEL_12_0,IID_PPV_ARGS(&dev)));DXGI_ADAPTER_DESC1 d1;ad->GetDesc1(&d1);
 printf("carte %ls, couche de controle %s\n",d1.Description,dbg?"oui":"non");
 ComPtr<ID3D12CommandQueue> q;D3D12_COMMAND_QUEUE_DESC qd{D3D12_COMMAND_LIST_TYPE_DIRECT};HR(dev->CreateCommandQueue(&qd,IID_PPV_ARGS(&q)));
 ComPtr<ID3D12CommandAllocator> al;HR(dev->CreateCommandAllocator(qd.Type,IID_PPV_ARGS(&al)));ComPtr<ID3D12GraphicsCommandList> l;HR(dev->CreateCommandList(0,qd.Type,al.Get(),nullptr,IID_PPV_ARGS(&l)));
 ComPtr<ID3D12Fence> fe;HR(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fe)));UINT64 fv=0;HANDLE ev=CreateEvent(0,0,0,0);
 auto run=[&]{l->Close();ID3D12CommandList*ls[]={l.Get()};q->ExecuteCommandLists(1,ls);q->Signal(fe.Get(),++fv);fe->SetEventOnCompletion(fv,ev);WaitForSingleObject(ev,INFINITE);al->Reset();l->Reset(al.Get(),nullptr);};
 auto mk=[&](D3D12_HEAP_TYPE ht,D3D12_RESOURCE_DIMENSION dim,UINT64 w,UINT h,DXGI_FORMAT f,D3D12_RESOURCE_STATES s){ComPtr<ID3D12Resource> r;D3D12_HEAP_PROPERTIES hp{ht};D3D12_RESOURCE_DESC rd{};rd.Dimension=dim;rd.Width=w;rd.Height=h;rd.DepthOrArraySize=rd.MipLevels=1;rd.Format=f;rd.SampleDesc.Count=1;if(dim==D3D12_RESOURCE_DIMENSION_BUFFER)rd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;if(FAILED(dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&rd,s,nullptr,IID_PPV_ARGS(&r))))printf("ECHEC ressource\n");return r;};
 auto T2=D3D12_RESOURCE_DIMENSION_TEXTURE2D,BU=D3D12_RESOURCE_DIMENSION_BUFFER;const auto CF=DXGI_FORMAT_R16G16B16A16_FLOAT;
 auto col=mk(D3D12_HEAP_TYPE_DEFAULT,T2,W,H,CF,D3D12_RESOURCE_STATE_COPY_DEST);auto dep=mk(D3D12_HEAP_TYPE_DEFAULT,T2,W,H,DXGI_FORMAT_R32_TYPELESS,D3D12_RESOURCE_STATE_COPY_DEST);
 UINT pc=(W*8+255)&~255u,pd=(W*4+255)&~255u;auto up=mk(D3D12_HEAP_TYPE_UPLOAD,BU,UINT64(pc+pd)*H+512,1,DXGI_FORMAT_UNKNOWN,D3D12_RESOURCE_STATE_GENERIC_READ);auto rb=mk(D3D12_HEAP_TYPE_READBACK,BU,UINT64(pc)*H,1,DXGI_FORMAT_UNKNOWN,D3D12_RESOURCE_STATE_COPY_DEST);
 ComPtr<ID3D12QueryHeap> qh;D3D12_QUERY_HEAP_DESC hq{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,2,0};dev->CreateQueryHeap(&hq,IID_PPV_ARGS(&qh));auto qr=mk(D3D12_HEAP_TYPE_READBACK,BU,256,1,DXGI_FORMAT_UNKNOWN,D3D12_RESOURCE_STATE_COPY_DEST);UINT64 fr;q->GetTimestampFrequency(&fr);
 // RELIEF=1 : collines, crete et vallee autour du point zero (nucleaire). La carte est relevee comme en jeu : plancher et sommet par zones de 50 m.
 const bool rel=getenv("RELIEF")!=nullptr;static float echR=rel?float(atof(getenv("RELIEF"))):0;
 auto terrain=[&](float x,float y){auto bosse=[&](float a,float b,float rx,float ry,float h){float u=(x-a)/rx,v=(y-b)/ry;return h*std::exp(-u*u-v*v);};float r=std::sqrt(x*x+y*y),c=std::clamp((r-250)/500,0.f,1.f);
  return echR*c*(bosse(-1150,-700,380,520,330)+bosse(1300,250,330,900,260)+bosse(200,1700,900,350,300)-bosse(350,-1500,420,700,70)+9*std::sin(x*.006f)*std::sin(y*.0075f));};
 Moteur mo;mo.synchrone=true;if(!mo.init(dev.Get())){printf("ECHEC init %s\n",mo.erreur.c_str());return 1;}
 Reglages g=lire_reglages("volumetriks.ini");
 if(auto*h_=getenv("HEURE"))g.ciel=boom::soleil::ciel_de(boom::soleil::estimer(float(atof(h_))),boom::soleil::nuit(float(atof(h_)))); // HEURE=.27 : lever ; .5 midi ; .73 coucher
 D3D12_QUERY_HEAP_DESC hp_{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,1024,0};ID3D12QueryHeap*ph=nullptr;dev->CreateQueryHeap(&hp_,IID_PPV_ARGS(&ph));PQ=ph;
 ComPtr<ID3D12Resource> pr_;{D3D12_HEAP_PROPERTIES h_{D3D12_HEAP_TYPE_READBACK};D3D12_RESOURCE_DESC d_{};d_.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;d_.Width=8192;d_.Height=d_.DepthOrArraySize=d_.MipLevels=1;d_.SampleDesc.Count=1;d_.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;dev->CreateCommittedResource(&h_,D3D12_HEAP_FLAG_NONE,&d_,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&pr_));}
 if(getenv("PROFIL"))mo.sonde=sonde_;double PT[64]{};int PN=0;
 const V base{6200,-3100,12};std::vector<Tir> tirs(1);Tir&t0=tirs[0];t0.id=1;t0.pos=base;t0.type=nuc?NUCLEAIRE:FRAPPE;t0.kt=kt;
 if(nuc&&rel){auto R=std::make_shared<Relief>(base,kt);for(int i=0;i<R->NB;i++){V p=R->point(i)-base;float cx=std::floor(p.x/50)*50,cy=std::floor(p.y/50)*50,a=1e9f,b=-1e9f;for(int j=0;j<3;j++)for(int k=0;k<3;k++){float h=terrain(cx+25*j,cy+25*k);a=std::min(a,h);b=std::max(b,h);}
   if((i*7919)%5==0)b+=60;R->bas[i]=base.z+a;R->haut[i]=base.z+b;} /* des immeubles, a ignorer */
  double t_=ms_();R->finir(base.z,nuke_feu_max(kt));double e=0,m=0;for(int i=0;i<R->NB;i++){V p=R->point(i)-base;double d=std::abs(R->t[size_t(i)*4]-terrain(p.x,p.y));e+=d;m=std::max(m,d);}
  printf("relief : %.1f ms de calcul, ecart au vrai terrain %.1f m en moyenne, %.1f au pire ; de %.0f a %.0f m\n",ms_()-t_,e/R->NB,m,R->mn,R->mx);
  if(getenv("TARD"))relTard=R;else t0.relief=R;}
 if(!nuc){t0.n=6;for(int i=0;i<6;i++){t0.impact[i]=base+V{(i-2.5f)*14,(i-2.5f)*4,0};t0.quand[i]=1.4f+i*.2f;}V d{.67f,.2f,-.714f};t0.dir=d*(1/len(d));}
 if(petit){t0.n=2;t0.impact[0]=base;t0.quand[0]=0;t0.impact[1]=base+V{9,4,0};t0.quand[1]=.35f;if(getenv("SEUL"))t0.n=1;if(getenv("AIR")){t0.air=true;t0.n=1;t0.pos.z+=18;t0.impact[0].z+=18;}t0.dir={};t0.echelle=g.GameScale;t0.duree=g.GameDuration;if(getenv("TAILLE"))t0.echelle*=float(atof(getenv("TAILLE")));}
 if(!nuc&&!petit&&!feu)t0.echelle=g.StrikeScale;if(!nuc&&!petit&&!feu&&getenv("FLOT")){t0.eau=true;t0.style.fill(boom::EAU);}
 if(petit){uint8_t s=uint8_t(ac>4?atoi(av[4]):0);t0.style={s,s};if(getenv("FLOT")||s==boom::EAU)t0.eau=true;if(s==boom::ACCIDENT){t0.n=1;t0.sens[0]={-.8f,-.6f,0};t0.feu[0]=getenv("TERRE")?1.f:0.f;t0.duree=7;t0.force[0]=getenv("CHOC")?float(atof(getenv("CHOC"))):10;t0.force[1]=.8f;t0.sens[1]=getenv("ROULE")?V{4,3,0}:V{};t0.echelle=.4f*std::clamp(.20f+.010f*t0.force[0],.24f,.36f);t0.teinte=getenv("TERRE")?V{.34f,.30f,.26f}:V{.35f,.345f,.34f};}if(s==boom::CAPOT){t0.air=true;t0.n=1;t0.impact[0]=base+V{0,0,1};t0.pos=t0.impact[0];}}
 if(feu){t0.type=BRASIER;t0.n=2;t0.pos=base;t0.impact[0]=base+V{0,0,.8f};t0.impact[1]=base+V{3.6f,2,.6f};t0.dir={};t0.echelle=g.FireScale;t0.duree=1e9f;if(getenv("FLAQUE")){boom::jeu::Flaque q;boom::jeu::etaler(q,base,7,[&](float,float){return base.z;});t0.flaque=true;t0.pos=q.pos;t0.n=q.n;t0.impact=q.point;t0.quand=q.quand;t0.echelle=q.taille;}}
 if(getenv("TOUT")){ // charge maximale : la frappe, trois explosions et deux feux
  for(int i=0;i<3;i++){Tir a;a.id=10+i;a.pos=base+V{-30.f+30*i,-30,0};a.n=1;a.impact[0]=a.pos;a.quand[0]=0;a.dir={};a.echelle=g.GameScale;a.duree=g.GameDuration;tirs.push_back(a);}
  for(int i=0;i<2;i++){Tir a;a.id=20+i;a.type=BRASIER;a.pos=base+V{-12.f+24*i,-45,0};a.n=1;a.impact[0]=a.pos+V{0,0,.7f};a.dir={};a.echelle=g.FireScale;a.duree=1e9f;tirs.push_back(a);}}
 // camera : a 190 m pour la frappe, a 11 km pour le nucleaire (mise a l'echelle avec la puissance)
 float loin=ac>5?float(atof(av[5])):11000*std::pow(kt/20,.22f);
 Camera cam;cam.pos=base+(nuc?V{-loin*.3f,-loin,loin*.09f}:feu?V{-5,-21,5}:petit?V{-18,-62,14}:V{-50,-175,38});if(auto*k=getenv("PRES"))cam.pos=base+(cam.pos-base)*float(atof(k)); // PRES=0.4 : camera plus proche
 if(auto*h_=getenv("HAUT"))cam.pos.z=base.z+float(atof(h_)); // HAUT=600 : altitude de la camera
 V vise=base+(nuc?V{0,0,ac>5?std::min(loin*.8f,3200.f):loin*.36f}:V{0,0,getenv("VISEZ")?float(atof(getenv("VISEZ"))):feu?4.5f:petit?9.f:26.f});V f=vise-cam.pos;f=f*(1/len(f));cam.avant=f;
 V r{f.y,-f.x,0};cam.droite=r*(1/len(r));cam.haut={cam.droite.y*f.z-cam.droite.z*f.y,cam.droite.z*f.x-cam.droite.x*f.z,cam.droite.x*f.y-cam.droite.y*f.x};
 // vue depuis un pont : hauteur de camera au-dessus de l'eau, et eau situee "ecart" metres sous la base de l'explosion
 float ecart=ac>7?float(atof(av[7])):0;if(ac>6){cam.pos=base+V{0,-loin,float(atof(av[6]))-ecart};f={0,1,.06f};f=f*(1/len(f));cam.avant=f;r={f.y,-f.x,0};cam.droite=r*(1/len(r));cam.haut={cam.droite.y*f.z-cam.droite.z*f.y,cam.droite.z*f.x-cam.droite.x*f.z,cam.droite.x*f.y-cam.droite.y*f.x};}
 cam.py=1/std::tan(nuc?(ac>5?.75f:.55f):.42f);cam.px=cam.py*H/W;float ne=.1f,fa2=200000;cam.b=-ne/(fa2-ne);cam.a=ne*fa2/(fa2-ne);
 bool arme=ac>3&&av[3][0]=='t';boom::armes::Armes ar;uint64_t aid=50;float t_coup=0;const V bouche=base+V{26.5f,25,1.5f}; // "tir" : rafale contre un mur ; SOL=1 vers le sol ; COUPS=n
 if(arme){cam.pos=base+V{26.6f,22.2f,2.0f};V f=base+V{28.3f,25,1.45f}-cam.pos;f=f*(1/len(f));cam.avant=f;V r{f.y,-f.x,0};cam.droite=r*(1/len(r));cam.haut={cam.droite.y*f.z-cam.droite.z*f.y,cam.droite.z*f.x-cam.droite.x*f.z,cam.droite.x*f.y-cam.droite.y*f.x};}
 if(arme&&getenv("JEU")){cam.pos=bouche+V{-3.6f,-.55f,.25f};V f{1,.06f,-.05f};f=f*(1/len(f));cam.avant=f;V r{f.y,-f.x,0};cam.droite=r*(1/len(r));cam.haut={cam.droite.y*f.z-cam.droite.z*f.y,cam.droite.z*f.x-cam.droite.x*f.z,cam.droite.x*f.y-cam.droite.y*f.x};} // JEU=1 : camera a l'epaule du tireur, comme en jeu
 if(arme&&getenv("BALAYE")){cam.pos=bouche+V{3.2f,.6f,.5f};V f{-1,-.05f,-.22f};f=f*(1/len(f));cam.avant=f;V r{f.y,-f.x,0};cam.droite=r*(1/len(r));cam.haut={cam.droite.y*f.z-cam.droite.z*f.y,cam.droite.z*f.x-cam.droite.x*f.z,cam.droite.x*f.y-cam.droite.y*f.x};} // BALAYE=1 (avec SOL) : balles eparpillees au sol
 // VOITURE=1 (accident) : comme en jeu, la voiture du joueur contre un mur, camera de conduite derriere elle ; la carrosserie cache et arrete la poussiere. COTE=1 : vue de trois quarts
 const bool auto_=petit&&getenv("VOITURE");if(auto_){t0.sens[0]={0,-1,0};t0.force[1]=.80f;cam.pos=base+(getenv("COTE")?V{-6.5f,-5.5f,2.2f}:V{.5f,-8.6f,2.5f});V f=base+(getenv("COTE")?V{0,-.6f,.9f}:V{0,2,.9f})-cam.pos;f=f*(1/len(f));cam.avant=f;V r{f.y,-f.x,0};cam.droite=r*(1/len(r));cam.haut={cam.droite.y*f.z-cam.droite.z*f.y,cam.droite.z*f.x-cam.droite.x*f.z,cam.droite.x*f.y-cam.droite.y*f.x};}
 // decor : sol quadrille et quelques immeubles
 uint8_t*um;up->Map(0,nullptr,(void**)&um);
 struct Boite{V c,d;};std::vector<Boite> bt={{base+V{-45,10,9},{7,7,9}},{base+V{38,25,14},{8,8,14}},{base+V{22,-40,5},{9,6,5}},{base+V{-20,55,20},{6,6,20}}};if(auto_){bt.push_back({base+V{0,-2.25f,.60f},{.95f,2.2f,.34f}});bt.push_back({base+V{0,-2.6f,1.15f},{.80f,1.1f,.25f}});bt.push_back({base+V{0,.45f,.5f},{5,.25f,.5f}});}
 for(int y=0;y<H;y++){auto*c_=(uint16_t*)(um+size_t(y)*pc);auto*z_=(float*)(um+size_t(pc)*H+size_t(y)*pd);for(int x=0;x<W;x++){float ux=((x+.5f)/W-.5f)/(.5f*cam.px),uy=(.5f-(y+.5f)/H)/(.5f*cam.py);V rd=cam.avant+cam.droite*ux+cam.haut*uy;
   float z=1e9f;V c{.30f,.45f,.75f};c=c*(1-.4f*std::clamp(rd.z*2,0.f,1.f))+V{.3f,.3f,.3f}*(1-std::clamp(rd.z*6,0.f,1.f));
   if(rd.z<0){float t=(base.z-ecart-cam.pos.z)/rd.z;if(t<90000){z=t;V w=cam.pos+rd*t;float pas=nuc?250.f:30.f;bool route=std::fmod(std::abs(w.x-base.x),pas)<pas*.12f||std::fmod(std::abs(w.y-base.y),pas)<pas*.12f;float k=route&&t<pas*60?.09f:.16f;c={k,k*1.02f,k*.9f};}}
   if(nuc&&rel){z=1e9f;V c0{.30f,.45f,.75f};c=c0*(1-.4f*std::clamp(rd.z*2,0.f,1.f))+V{.3f,.3f,.3f}*(1-std::clamp(rd.z*6,0.f,1.f)); // sol en relief, eclaire comme le nuage
    float a=0,b=0;bool vu=false;for(int i=0;i<900;i++){V w=cam.pos-base+rd*b;float d=w.z-terrain(w.x,w.y);if(d<0){vu=true;break;}a=b;b+=std::max(d*.55f,2+b*.0015f);if(b>60000||rd.z>0&&w.z>400*echR+50)break;}
    if(vu){for(int i=0;i<14;i++){float m=(a+b)*.5f;V w=cam.pos-base+rd*m;(w.z<terrain(w.x,w.y)?b:a)=m;}z=b;V w=cam.pos-base+rd*b;float e=6;V n{terrain(w.x-e,w.y)-terrain(w.x+e,w.y),terrain(w.x,w.y-e)-terrain(w.x,w.y+e),2*e};n=n*(1/len(n));V l{-.4f,-.3f,.85f};float k=.015f+.20f*std::pow(std::max(dot(n,l*(1/len(l))),0.f),4.f);
     bool q=std::fmod(std::abs(w.x),250.f)<20||std::fmod(std::abs(w.y),250.f)<20;if(q&&b<9000)k*=.75f;{float h=std::clamp(w.z/250,0.f,1.f);c={k*(.85f+.5f*h),k*(1.08f-.1f*h),k*(.6f+.1f*h)};}}}
   else for(auto&b:bt){V o=cam.pos-b.c;float lo=0,hi=1e9f;int face=0;float ov[3]={o.x,o.y,o.z},rv[3]={rd.x,rd.y,rd.z},dv[3]={b.d.x,b.d.y,b.d.z};for(int i=0;i<3;i++){float t1=(-dv[i]-ov[i])/rv[i],t2=(dv[i]-ov[i])/rv[i];if(t1>t2)std::swap(t1,t2);if(t1>lo){lo=t1;face=i;}hi=std::min(hi,t2);}
     if(lo<hi&&lo>0&&lo<z){z=lo;float k=face==2?.45f:face==0?.28f:.20f;c={k,k*.96f,k*.9f};}}
   if(getenv("OMBRE")&&z<14)c=c*.22f; // OMBRE=1 : tout pres, le decor est a l'ombre
   static const float expo=getenv("EXPO")?float(atof(getenv("EXPO"))):1;c=c*expo; // EXPO=2000 : jeu dont l'image n'est pas ramenee entre 0 et 1
   c_[x*4]=half(c.x);c_[x*4+1]=half(c.y);c_[x*4+2]=half(c.z);c_[x*4+3]=half(1);z_[x]=z>1e8f?0.f:cam.a/z+cam.b;}}
 {D3D12_TEXTURE_COPY_LOCATION a{col.Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX},b{up.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};b.PlacedFootprint={0,{CF,(UINT)W,(UINT)H,1,pc}};l->CopyTextureRegion(&a,0,0,0,&b,nullptr);
  a.pResource=dep.Get();b.PlacedFootprint={UINT64(pc)*H,{DXGI_FORMAT_R32_TYPELESS,(UINT)W,(UINT)H,1,pd}};l->CopyTextureRegion(&a,0,0,0,&b,nullptr);
  D3D12_RESOURCE_BARRIER ba[2]{};ID3D12Resource*rs_[2]={col.Get(),dep.Get()};for(int i=0;i<2;i++)ba[i].Transition={rs_[i],D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};l->ResourceBarrier(2,ba);run();}
 if(getenv("DOS")){cam.avant=cam.avant*-1.f;cam.droite=cam.droite*-1.f;} // dos tourne : rien ne doit etre dessine
 auto sortie=getenv("APRES")?[&]{ComPtr<ID3D12Resource> r;D3D12_HEAP_PROPERTIES hp{D3D12_HEAP_TYPE_DEFAULT};D3D12_RESOURCE_DESC d=col->GetDesc();d.Width=W*3/2;d.Height=H*3/2;d.Flags=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,nullptr,IID_PPV_ARGS(&r));return r;}():nullptr;int dessinees=0;
 const float dt=1/(getenv("IPS")?float(atof(getenv("IPS"))):nuc?15.f:60.f);const float vs[]={.9f,1.55f,1.9f,2.5f,3.3f,6,14,28},vn[]={.15f,.8f,2.5f,8,20,45,90,240};const float vj[]={.08f,.3f,.6f,1.2f,2.2f,4,7,11},vb[]={1,2,3,4,6,8,11,15},vt[]={.05f,.12f,.4f,.9f,1.15f,1.6f,2.4f,3.6f},*vues=arme?vt:nuc?vn:feu?vb:petit?vj:vs;static float vl[8];if(auto*e_=getenv("VUES")){int k=0;for(char*p_=e_;k<8;k++){vl[k]=std::strtof(p_,&p_);if(*p_)p_++;}vues=vl;} /* VUES=3.5,3.8,... : huit instants */int iv=0;double som=0,mx=0;int nb=0;float age=0;
 for(int n=0;iv<8;n++){
  if(nuc)age=vues[iv]+(n%4)*dt;else age=n*dt;if(arme&&tirs.empty())tirs.resize(1);for(size_t i=1;i<tirs.size();i++)tirs[i].age=age;tirs[0].age=age+(getenv("DEPUIS")?float(atof(getenv("DEPUIS"))):0);bool img=nuc?n%4==3:age+1e-4f>=vues[iv];
  if(relTard&&age>=atof(getenv("TARD")))tirs[0].relief=relTard;
  if(getenv("BOUGE")&&feu){float x=age*2.5f-6;tirs[0].pos=base+V{x,0,0};tirs[0].impact[0]=base+V{x,0,.8f};tirs[0].n=1;} // un vehicule en feu qui roule
  if(getenv("RAFALE")){ // une explosion du jeu toutes les 0,4 s (3 gardees), 2 feux, et la frappe
   tirs.resize(1);int k=int(age/.4f);for(int i=std::max(0,k-(atoi(getenv("RAFALE"))>2?atoi(getenv("RAFALE"))-1:2));i<=k;i++){Tir a;a.id=100+i;a.pos=base+V{float((i*37)%50)-25,float((i*23)%40)-40,0};a.n=1;a.age=age-i*.4f;a.impact[0]=a.pos;a.quand[0]=0;a.dir={};a.echelle=g.GameScale;a.duree=g.GameDuration;tirs.push_back(a);}
   for(int i=0;i<2;i++){Tir a;a.id=20+i;a.type=BRASIER;a.pos=base+V{-12.f+24*i,-45,0};a.n=1;a.age=age;a.impact[0]=a.pos+V{0,0,.7f};a.dir={};a.echelle=g.FireScale;a.duree=1e9f;tirs.push_back(a);}}
  // obstacles : une voiture traverse a 14 m/s et quelqu'un court (OBST), helicoptere en vol stationnaire (HELICO)
  if(arme){ar.avancer(dt);static int coups=0;int maxi=getenv("COUPS")?atoi(getenv("COUPS")):10;V b2=bouche+V{0,getenv("BOUGE")?age*.8f:0.f,0};if(auto*c_=ar.canon())c_->pos=b2;
   if(coups<maxi&&age>=t_coup){t_coup=age+.1f;uint32_t h=coups++;V d{1,(boom::hasard(h,1,2)-.5f)*.12f,(boom::hasard(h,3,2)-.5f)*.12f};bool so=getenv("SOL")!=nullptr;if(so)d.z-=.6f;d=d*(1/len(d));if(getenv("BALAYE")){d=V{-1,-.7f+.2f*((h*3)%8),-.33f};d=d*(1/len(d));}float k=so?(b2.z-base.z)/-d.z:3.5f/d.x;
    const char*m=getenv("MATIERE")?getenv("MATIERE"):so?"terrain_dirt":"concrete";float pu=getenv("PUISSANCE")?float(atof(getenv("PUISSANCE"))):1;if(getenv("PNEU")){ar.eclater(base+V{29.7f,25,.36f},{-1,0,0},base.z,pu,{.46f,.45f,.43f},aid);continue;}ar.tirer(b2,d,pu,aid);ar.toucher(b2+d*k,so?V{0,0,1}:V{-1,0,0},pu,boom::sols::eclat_de(m),aid);}
   tirs.clear();for(auto&n:ar.nuages)tirs.push_back(boom::armes::tir_de(n));}
  Monde monde;monde.souffles=souffles_de(tirs,g);if(auto*o_=getenv("OBST")){float dep=float(atof(o_));Obstacle v;v.avant={1,0,0};v.droite={0,-1,0};v.vitesse={14,0,0};v.centre=base+V{(age-dep)*14,0,.75f};v.demiLarg=.95f;v.demiLong=2.3f;v.demiHaut=.7f;monde.obstacles.push_back(v);
   Obstacle h=v;h.genre=PERSONNE;h.demiLarg=.26f;h.demiLong=.24f;h.demiHaut=.9f;h.vitesse={5,0,0};h.centre=base+V{(age-dep)*5-2,-3.5f,.9f};monde.obstacles.push_back(h);}
  if(auto_){Obstacle v;v.avant={0,1,0};v.droite={1,0,0};v.centre=base+V{0,-2.25f,.72f};v.demiLarg=.95f;v.demiLong=2.2f;v.demiHaut=.7f;monde.obstacles.push_back(v);}
  if(getenv("HELICO")){Obstacle h;h.genre=HELICO;h.demiLarg=1.4f;h.demiLong=5.5f;h.demiHaut=1.5f;h.centre=base+V{0,0,16};monde.obstacles.push_back(h);}
  if(getenv("PLAFOND"))mo.plafond=size_t(atoll(getenv("PLAFOND")));
  if(!mo.prepare(tirs,W,H,g,sortie?DXGI_FORMAT_UNKNOWN:CF))continue;
  l->EndQuery(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);PP.clear();if(mo.sonde)l->EndQuery(PQ,D3D12_QUERY_TYPE_TIMESTAMP,0);LARGE_INTEGER q0,q1,qf;QueryPerformanceFrequency(&qf);QueryPerformanceCounter(&q0);ID3D12Resource*re=nullptr;if(sortie)mo.apres(l.Get(),col.Get(),dep.Get(),sortie.Get(),tirs,cam,g,monde);else re=mo.avant(l.Get(),col.Get(),dep.Get(),tirs,cam,g,monde);dessinees+=mo.dernier!=nullptr;QueryPerformanceCounter(&q1);{static double pire=0;static UINT64 pic=0;static int lents=0;double c_=(q1.QuadPart-q0.QuadPart)*1000./qf.QuadPart;if(n>2){pire=std::max(pire,c_);lents+=c_>4;}ComPtr<IDXGIAdapter3> a3;DXGI_QUERY_VIDEO_MEMORY_INFO mi{};if(SUCCEEDED(ad.As(&a3))){a3->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&mi);pic=std::max(pic,mi.CurrentUsage);}if(getenv("RAFALE")&&age>10.9f){static bool dit=false;if(!dit)printf("memoire video au pic %llu Mo ; preparation cote processeur au pire %.1f ms, %d images a plus de 4 ms\n",pic>>20,pire,lents);dit=true;}}l->EndQuery(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);l->ResolveQueryData(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,qr.Get(),0);
  if(img&&re){D3D12_RESOURCE_BARRIER b{};b.Transition={re,0xffffffff,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,D3D12_RESOURCE_STATE_COPY_SOURCE};l->ResourceBarrier(1,&b);D3D12_TEXTURE_COPY_LOCATION a{rb.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT},s{re,D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};a.PlacedFootprint={0,{CF,(UINT)W,(UINT)H,1,pc}};l->CopyTextureRegion(&a,0,0,0,&s,nullptr);std::swap(b.Transition.StateBefore,b.Transition.StateAfter);l->ResourceBarrier(1,&b);}
  if(mo.sonde)l->ResolveQueryData(PQ,D3D12_QUERY_TYPE_TIMESTAMP,0,UINT(PP.size()+1),pr_.Get(),0);
  run();if(mo.sonde){UINT64*t_;pr_->Map(0,nullptr,(void**)&t_);for(size_t i=0;i<PP.size();i++)PT[PP[i]]+=(t_[i+1]-t_[i])*1000./fr;pr_->Unmap(0,nullptr);PN++;}UINT64*ts;qr->Map(0,nullptr,(void**)&ts);double ms=(ts[1]-ts[0])*1000./fr;qr->Unmap(0,nullptr);if(n>2){som+=ms;nb++;mx=std::max(mx,ms);}
  if(img){uint16_t*p;rb->Map(0,nullptr,(void**)&p);char nom[64];snprintf(nom,64,"out/%s%s_%d.ppm",getenv("NOM")?getenv("NOM"):"",arme?"tir":nuc?"nuke":feu?"feu":petit?"jeu":"frappe",iv);std::ofstream o(nom,std::ios::binary);o<<"P6\n"<<W<<" "<<H<<"\n255\n";std::vector<uint8_t> li(W*3);bool nan=false;
   for(int y=0;y<H;y++){auto*s=(uint16_t*)((uint8_t*)p+size_t(y)*pc);for(int x=0;x<W;x++)for(int k=0;k<3;k++){uint16_t h=s[x*4+k];if((h&0x7c00)==0x7c00)nan=true;static const float expo=getenv("EXPO")?float(atof(getenv("EXPO"))):1;float v=unhalf(h)/expo*1.1f;v=v/(1+v*.45f);li[x*3+k]=uint8_t(255*std::pow(std::clamp(v,0.f,1.f),1/2.2f));}o.write((char*)li.data(),li.size());}rb->Unmap(0,nullptr);printf("image %d : t=%.2f s%s\n",iv,age,nan?" VALEUR INVALIDE":"");iv++;}}
 if(mo.sonde){const char*N_[]={"Noise","Chou","Ambient","Debut","Advect","Curl","Confine","Diverge","Clear1","Rouge","Noir","Project","Predict","Transport","OccFine","Light","BoomCS","NukeCS","FeuCS","Compose","ComposeOut"};for(int i=2;i<21;i++)if(PT[i]/PN>.005)printf("%s %.3f  ",N_[i],PT[i]/PN);printf("\n");}
 printf("images dessinees : %d\n",dessinees);
 if(nb)printf("%s %dx%d : GPU %.2f ms en moyenne, %.2f au pire\n",nuc?"nucleaire":"frappe",W,H,som/nb,mx);
 ComPtr<ID3D12InfoQueue> iq;if(SUCCEEDED(dev.As(&iq))){UINT64 n=iq->GetNumStoredMessages();int e=0;for(UINT64 i=0;i<n;i++){SIZE_T sz=0;iq->GetMessage(i,nullptr,&sz);std::vector<char> b(sz);auto*m=(D3D12_MESSAGE*)b.data();iq->GetMessage(i,m,&sz);if(m->Severity<=D3D12_MESSAGE_SEVERITY_WARNING){if(e++<8)printf("CONTROLE: %s\n",m->pDescription);}}printf("couche de controle : %d reproche(s)\n",e);}
}
