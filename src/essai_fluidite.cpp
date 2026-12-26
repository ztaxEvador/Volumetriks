// Banc de regularite : rejoue une scene de jeu chargee (champignon au loin, derapage, explosions, feux, tirs)
// et mesure CHAQUE image, cote carte graphique et cote processeur. Une moyenne ne montre pas les a-coups.
// essai_fluidite <scene> [images par seconde] ; scene : lettres parmi n(ucleaire) p(neus) e(xplosions) b(rasiers) t(irs)
#include "rendu.hpp"
#include "pneus_rendu.hpp"
#include "tir.hpp"
#include <dxgi1_6.h>
#include <d3d12sdklayers.h>
#include <cstdio>
using namespace boom;
#define HR(x) do{HRESULT h_=(x);if(FAILED(h_)){printf("ECHEC %s 0x%08X\n",#x,(unsigned)h_);return 1;}}while(0)
static double ms(){LARGE_INTEGER c,f;QueryPerformanceCounter(&c);QueryPerformanceFrequency(&f);return c.QuadPart*1000./f.QuadPart;}
int main(int ac,char**av){
 std::string sc=ac>1?av[1]:"npebt";float ips=ac>2?float(atof(av[2])):42;const int W=1120,H=630;auto a_=[&](char c){return sc.find(c)!=sc.npos;};
 ComPtr<ID3D12Debug> dbg;if(getenv("CONTROLE")&&SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&dbg))))dbg->EnableDebugLayer(); // CONTROLE=1 : couche de controle, temps sans valeur
 ComPtr<IDXGIFactory6> fa;HR(CreateDXGIFactory1(IID_PPV_ARGS(&fa)));ComPtr<IDXGIAdapter1> ad;HR(fa->EnumAdapterByGpuPreference(0,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,IID_PPV_ARGS(&ad)));
 ComPtr<ID3D12Device> dev;HR(D3D12CreateDevice(ad.Get(),D3D_FEATURE_LEVEL_12_0,IID_PPV_ARGS(&dev)));
 ComPtr<ID3D12CommandQueue> q;D3D12_COMMAND_QUEUE_DESC qd{D3D12_COMMAND_LIST_TYPE_DIRECT};HR(dev->CreateCommandQueue(&qd,IID_PPV_ARGS(&q)));
 ComPtr<ID3D12CommandAllocator> al;HR(dev->CreateCommandAllocator(qd.Type,IID_PPV_ARGS(&al)));ComPtr<ID3D12GraphicsCommandList> l;HR(dev->CreateCommandList(0,qd.Type,al.Get(),nullptr,IID_PPV_ARGS(&l)));
 ComPtr<ID3D12Fence> fe;HR(dev->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fe)));UINT64 fv=0;HANDLE ev=CreateEvent(0,0,0,0);
 auto run=[&]{l->Close();ID3D12CommandList*ls[]={l.Get()};q->ExecuteCommandLists(1,ls);q->Signal(fe.Get(),++fv);fe->SetEventOnCompletion(fv,ev);WaitForSingleObject(ev,INFINITE);al->Reset();l->Reset(al.Get(),nullptr);};
 auto mk=[&](D3D12_HEAP_TYPE ht,bool tex,UINT64 w,UINT h,DXGI_FORMAT f,D3D12_RESOURCE_STATES s){ComPtr<ID3D12Resource> r;D3D12_HEAP_PROPERTIES hp{ht};D3D12_RESOURCE_DESC d{};d.Dimension=tex?D3D12_RESOURCE_DIMENSION_TEXTURE2D:D3D12_RESOURCE_DIMENSION_BUFFER;d.Width=w;d.Height=h;d.DepthOrArraySize=d.MipLevels=1;d.Format=f;d.SampleDesc.Count=1;if(!tex)d.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;dev->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&d,s,nullptr,IID_PPV_ARGS(&r));return r;};
 const auto CF=DXGI_FORMAT_R16G16B16A16_FLOAT;auto col=mk(D3D12_HEAP_TYPE_DEFAULT,true,W,H,CF,D3D12_RESOURCE_STATE_COPY_DEST),dep=mk(D3D12_HEAP_TYPE_DEFAULT,true,W,H,DXGI_FORMAT_R32_TYPELESS,D3D12_RESOURCE_STATE_COPY_DEST);
 UINT pc=(W*8+255)&~255u,pd=(W*4+255)&~255u;auto up=mk(D3D12_HEAP_TYPE_UPLOAD,false,UINT64(pc+pd)*H+512,1,DXGI_FORMAT_UNKNOWN,D3D12_RESOURCE_STATE_GENERIC_READ),qr=mk(D3D12_HEAP_TYPE_READBACK,false,256,1,DXGI_FORMAT_UNKNOWN,D3D12_RESOURCE_STATE_COPY_DEST);
 ComPtr<ID3D12QueryHeap> qh;D3D12_QUERY_HEAP_DESC hq{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,2,0};dev->CreateQueryHeap(&hq,IID_PPV_ARGS(&qh));UINT64 fr;q->GetTimestampFrequency(&fr);
 const V base{6200,-3100,12};V p=base;Camera cam;cam.py=1/std::tan(.42f);cam.px=cam.py*H/W;{float ne=.1f,f2=200000;cam.b=-ne/(f2-ne);cam.a=ne*f2/(f2-ne);}
 {uint8_t*m;up->Map(0,nullptr,(void**)&m);for(int y=0;y<H;y++)for(int x=0;x<W;x++){auto*c=(uint16_t*)(m+size_t(y)*pc)+x*4;c[0]=c[1]=c[2]=0x3400;c[3]=0x3c00;float uy=(.5f-(y+.5f)/H)/(.5f*cam.py)-.08f,z=uy<0?3.4f/-uy:1e9f;*((float*)(m+size_t(pc)*H+size_t(y)*pd)+x)=z>9e4f?0:cam.a/z+cam.b;}
  D3D12_TEXTURE_COPY_LOCATION a{col.Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX},b{up.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};b.PlacedFootprint={0,{CF,UINT(W),UINT(H),1,pc}};l->CopyTextureRegion(&a,0,0,0,&b,nullptr);a.pResource=dep.Get();b.PlacedFootprint={UINT64(pc)*H,{DXGI_FORMAT_R32_TYPELESS,UINT(W),UINT(H),1,pd}};l->CopyTextureRegion(&a,0,0,0,&b,nullptr);
  for(auto*r:{col.Get(),dep.Get()}){D3D12_RESOURCE_BARRIER k{};k.Transition={r,0xffffffff,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};l->ResourceBarrier(1,&k);}run();}
 int maxi=0;static Moteur mo;static pneus::Moteur gomme;if(!mo.init(dev.Get())||!gomme.init(dev.Get())){printf("ECHEC init\n");return 1;}mo.bruits(l.Get());run();
 Reglages g;g.GameScale=.4f;struct M{double cpu,gpu;std::string quoi;};std::vector<M> r;armes::Armes ar;uint64_t aid=5000;float dt=1/ips;int total=int(20*ips);UINT64 pic=0;
 for(int n=0;n<total;n++){float t=n*dt,cap=t*.55f;V vit{-std::sin(cap)*13,std::cos(cap)*13,0};p=p+vit*dt;float an=cap+.62f;V avn{-std::sin(an),std::cos(an),0},dr{std::cos(an),std::sin(an),0};std::string quoi;
  cam.pos=p+avn*-8.f+dr*-5.f;cam.pos.z=base.z+3.4f;V f=p+V{0,0,.8f}-cam.pos;f.z=f.z*.3f;f=f*(1/len(f));cam.avant=f;cam.droite=cross(f,V{0,0,1});cam.droite=cam.droite*(1/len(cam.droite));cam.haut=cross(cam.droite,f);
  std::vector<Tir> tirs;auto simple=[&](uint64_t id,V o,float age,float ech,float duree){Tir a;a.id=id;a.pos=o;a.n=1;a.age=age;a.impact[0]=o;a.dir={};a.echelle=ech;a.duree=duree;return a;};
  if(a_('n')){Tir k;k.id=1;k.type=NUCLEAIRE;k.kt=1000;k.pos=base+V{-3000,3300,0};k.age=t*3;tirs.push_back(k);} // le temps du champignon est accelere
  if(a_('e'))for(int i=0;i<12;i++){float d=1.f+i*1.3f,b=t-d;int apres=0;for(int j=i+1;j<12;j++)apres+=t>=1.f+j*1.3f;if(b<0||b>14||apres>=3)continue;tirs.push_back(simple(100+i,p+vit*0.f+V{float(i*37%30)-15,float(i*23%30)-15,0},b,.4f*(i%3?.6f:1.6f),14));tirs.back().pos=tirs.back().impact[0]=base+V{float(i*37%60)-60,float(i*23%60)-20,0};if(b<dt)quoi+=" explosion";}
  if(a_('f')){static const int foule=getenv("FOULE")?atoi(getenv("FOULE")):40;for(int i=0;i<200;i++){float b=t-1-i*14.f/foule;if(b<0||b>14)continue;tirs.push_back(simple(100+i,base+V{float(i*37%70)-80,float(i*23%90)-20,0},b,.4f*(i%3?.6f:.85f),14));}} // autant d'explosions a la fois
  if(a_('b'))for(int i=0;i<2;i++)if(t>4+i*5){Tir k=simple(20+i,base+V{-20.f+12*i,10,0},t-4-i*5,.5f,1e9f);k.type=BRASIER;k.impact[0].z+=.7f;tirs.push_back(k);if(k.age<dt)quoi+=" feu";}
  if(a_('t')){ar.avancer(dt);if(std::fmod(t,5.f)<1.5f&&n%4==0){V b=p+V{0,0,1.5f};ar.tirer(b,avn,1,aid);ar.toucher(b+avn*9,avn*-1.f,1,sols::eclat_de("concrete"),aid);}for(auto&k:ar.nuages)tirs.push_back(armes::tir_de(k));}
  Monde mon;mon.souffles=souffles_de(tirs,g);pneus::Scene s;s.valide=true;s.dt=dt;s.sol=base.z;s.moi={{p.x,p.y,base.z+.75f},dr,avn,vit,.86f,2.15f,.5f};for(int k=0;k<4;k++){V w=p+dr*(k%2?.8f:-.8f)+avn*(k<2?1.35f:-1.35f);s.roue[k]={w.x,w.y,base.z+.22f};s.glisse[k]=k>1&&std::fmod(t,6.f)<4?1.f:0.f;}
  mon.obstacles.push_back(s.moi);
  if(mo.commande&&!mo.commande->finie)Sleep(DWORD(dt*1000)); // les textures se fabriquent pendant ce temps, comme en jeu ; pas de pause sinon : la carte se mettrait au ralenti
  {static const int64_t limite=getenv("LIMITE")?atoll(getenv("LIMITE")):4000;ComPtr<IDXGIAdapter3> a4;DXGI_QUERY_VIDEO_MEMORY_INFO q4{};ad.As(&a4);a4->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&q4);if(n%int(ips/2)==0)mo.marge((limite<<20)-int64_t(q4.CurrentUsage),300ll<<20);maxi=std::max(maxi,mo.montres.load());}
  double t0=ms();bool bo=!tirs.empty()&&mo.prepare(tirs,W,H,g,CF),pn=a_('p')&&gomme.prepare(s,cam,W,H,CF);l->EndQuery(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);ID3D12Resource*im=col.Get();int av0=mo.pas_simules;
  if(bo)if(auto*x=mo.avant(l.Get(),im,dep.Get(),tirs,cam,g,mon))im=x;if(pn){gomme.calque=bo?mo.calque(l.Get()):Calque{};im=gomme.avant(l.Get(),im,dep.Get(),true,col.Get());}double t1=ms();
  l->EndQuery(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);l->ResolveQueryData(qh.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,qr.Get(),0);run();UINT64*ts;qr->Map(0,nullptr,(void**)&ts);double gp=(ts[1]-ts[0])*1000./fr;qr->Unmap(0,nullptr);quoi+=" pas="+std::to_string(mo.pas_simules-av0);
  ComPtr<IDXGIAdapter3> a3;DXGI_QUERY_VIDEO_MEMORY_INFO mi{};ad.As(&a3);a3->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&mi);pic=std::max(pic,mi.CurrentUsage);r.push_back({t1-t0,gp,quoi});}
 auto stat=[&](const char*nom,auto lire){std::vector<double> v;for(auto&m:r)v.push_back(lire(m));auto o=v;std::sort(o.begin(),o.end());double med=o[o.size()/2],saut=0;int nb=0;for(size_t i=1;i<v.size();i++){saut+=std::abs(v[i]-v[i-1]);nb+=v[i]>med+2;}
  printf("%s %s : mediane %.2f ms, p99 %.2f, pire %.2f ; variation moyenne d'une image a l'autre %.2f ; %d images sur %d a plus de 2 ms au-dessus\n",sc.c_str(),nom,med,o[size_t(o.size()*.99)],o.back(),saut/v.size(),nb,int(v.size()));
  std::vector<int> id(v.size());for(size_t i=0;i<id.size();i++)id[i]=int(i);std::sort(id.begin(),id.end(),[&](int a,int b){return v[a]>v[b];});printf("   pires :");for(int i=0;i<6;i++)printf(" [%.2fs %.2f%s]",id[i]*dt,v[id[i]],r[id[i]].quoi.c_str());printf("\n");};
 stat("GPU",[](const M&m){return m.gpu;});stat("CPU",[](const M&m){return m.cpu;});printf("   memoire video au pic : %llu Mo, %d volumes au plus\n",pic>>20,maxi);for(int i=0;i<300&&travaux;i++)Sleep(10);
 ComPtr<ID3D12InfoQueue> iq;if(SUCCEEDED(dev.As(&iq))){UINT64 n=iq->GetNumStoredMessages();int e=0;for(UINT64 i=0;i<n;i++){SIZE_T z=0;iq->GetMessage(i,nullptr,&z);std::vector<char> b(z);auto*m=(D3D12_MESSAGE*)b.data();iq->GetMessage(i,m,&z);if(m->Severity<=D3D12_MESSAGE_SEVERITY_WARNING&&e++<6)printf("CONTROLE: %s\n",m->pDescription);}printf("couche de controle : %d reproche(s)\n",e);}
 return 0;}
