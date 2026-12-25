// Ce que les pneus projettent, selon la surface : cailloux, brins d'herbe, mottes, boue, sable, neige, gomme, gouttes.
// De petits projectiles calcules ici, dessines par-dessus la fumee (pneus.hlsl, Projections). Et la poussiere propre a chaque sol.
#pragma once
#include "commun.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
namespace boom::pneus {
enum Nature:int{GOMME,N_TERRE,N_SABLE,N_HERBE,N_GRAVIER,N_BOUE,N_NEIGE,N_EAU,N_BETON,NB_NATURES};
inline Nature nature_de(const char*nom){struct P{const char*n;Nature k;};for(auto&p:{P{"terre",N_TERRE},P{"sable",N_SABLE},P{"herbe",N_HERBE},P{"gravier",N_GRAVIER},P{"boue",N_BOUE},P{"neige",N_NEIGE},P{"beton",N_BETON}})if(!strcmp(nom,p.n))return p.k;return GOMME;}
inline bool dur(int n){return n==GOMME||n==N_BETON;} // la gomme y fume
// Poussiere : teinte de repli, part de la couleur du sol mesuree, demi-vie (s), opacite. Projections : par seconde et par roue, rayon
// (m), vitesse, part du rebond, etirement (brin), duree de vie, couleur, opacite ; et la part de lumiere que ce sol renvoie.
struct Detail{V teinte;float suivi,demi_vie,opacite;float debit,r0,r1,elan,rebond,brin,vie;V grain;float alpha,albedo;};
inline constexpr Detail DETAIL[NB_NATURES]={
 {{.60f,.585f,.55f},.35f,2.6f,.60f, 0,.005f,.014f,.85f,.25f,1.6f,.7f,{.020f,.020f,.022f},1,.13f},      // route : rien que de la fumee, voile pale sur le beton
 {{.50f,.39f,.27f},.60f,5.5f,.85f, 36,.010f,.045f,1.1f,.15f,1.f,.9f,{.15f,.10f,.060f},1,.2f},          // terre : mottes
 {{.50f,.39f,.27f},.60f,2.4f,.76f, 60,.008f,.018f,1.45f,0,2.2f,.7f,{.56f,.43f,.27f},.75f,.4f},           // sable : gerbe de grains
 {{.36f,.31f,.21f},.12f,2.6f,.55f, 56,.006f,.016f,1.3f,.05f,3.2f,1.1f,{.25f,.34f,.09f},1,.1f},       // herbe : brins et un peu de terre
 {{.50f,.48f,.44f},.45f,4.2f,.75f, 34,.012f,.036f,1.3f,.45f,1.f,1.1f,{.25f,.235f,.215f},1,.25f},        // gravier : cailloux qui rebondissent
 {{.27f,.20f,.135f},.50f,1.0f,.65f, 48,.012f,.060f,1.1f,0,1.6f,.9f,{.125f,.088f,.056f},1,.1f},         // boue : paquets lourds, presque pas de poussiere
 {{.86f,.90f,.96f},.15f,3.2f,.85f, 44,.010f,.034f,1.05f,0,1.2f,.8f,{.80f,.84f,.90f},.9f,.75f},            // neige
 {{.78f,.82f,.86f},.00f,.75f,.42f, 52,.005f,.011f,1.f,0,3.0f,.45f,{.62f,.65f,.69f},.6f,.08f},
 {{.60f,.585f,.55f},.35f,2.6f,.55f, 0,.005f,.014f,.85f,.25f,1.6f,.7f,{.020f,.020f,.022f},1,.27f}}; // beton
//        // route mouillee : embruns et gouttes
inline constexpr int NB_GRAINS=128;
struct Grain{V p,v;float r=0,age=0,vie=1,brin=1;int n=0,ton=0;};
struct Grains{std::vector<Grain> g;float reste[4]{};uint32_t graine=1;
 float h(){graine=graine*1664525u+1013904223u;return float(graine>>8)/16777216.f;}
 void vider(){g.clear();}
 void avancer(float dt,float sol){for(auto&q:g){q.age+=dt;const Detail&d=DETAIL[q.n];q.v.z-=9.81f*dt;float f=std::exp(-dt*(.12f+.004f/std::max(q.r,.003f)));q.v=q.v*f;q.p=q.p+q.v*dt;
   if(q.p.z<sol+q.r&&q.v.z<0){q.p.z=sol+q.r;if(d.rebond>0&&q.v.z<-.8f)q.v={q.v.x*.6f+(h()-.5f)*.6f,q.v.y*.6f+(h()-.5f)*.6f,-q.v.z*d.rebond};else q.vie=std::min(q.vie,q.age+(d.rebond>0?.25f:.05f)),q.v={q.v.x*.4f,q.v.y*.4f,0};}}
  std::erase_if(g,[](const Grain&q){return q.age>=q.vie;});}
 // "force" : 0 a 1,5 ; "patine" : la roue tourne plus vite que la voiture n'avance
 void lancer(float dt,int roue,V contact,V avant,V droite,V vitesse,Nature n,float force,float patine){if(force<=.03f){reste[roue]=0;return;}const Detail&d=DETAIL[n];
  float vi=dot(vitesse,avant),sens=vi<-.5f?-1.f:1.f,vs=std::min(len(vitesse),30.f);reste[roue]+=d.debit*std::min(force,1.5f)*(roue>1?1.f:.6f)*dt;
  while(reste[roue]>=1){reste[roue]-=1;if(int(g.size())>=NB_GRAINS){reste[roue]=0;return;}Grain q;q.n=n;float a=h(),b=h(),c=h(),e=h();
   q.r=d.r0+(d.r1-d.r0)*a*a;q.vie=d.vie*(.6f+.8f*b);q.brin=d.brin;q.ton=int(h()*4);if(n==N_HERBE&&h()<.35f){q.n=N_TERRE;q.brin=1;q.r=.006f+.014f*a;} // avec l'herbe part un peu de terre
   q.p=contact+droite*((c-.5f)*.18f)-avant*(sens*(.08f+.15f*b));q.p.z+=.02f;
   // le pneu arrache vers l'arriere et vers le haut ; a grande vitesse, ce qui part suit encore un peu la voiture
   float arr=(1.f+5.5f*patine+.05f*vs)*(.45f+.9f*b)*d.elan,ht=(.8f+.075f*vs+2.2f*patine)*(.25f+1.25f*e*e)*d.elan;
   q.v=vitesse*(.50f-.25f*patine)-avant*(sens*arr)+droite*((c-.5f)*(1.8f+.10f*vs))+V{0,0,ht};q.p=q.p+q.v*(dt*h());g.push_back(q);}}};
// Melange, selon ce que chaque roue souleve, des poussieres des sols touches ; glisse d'un sol a l'autre en une demi-seconde.
struct Melange{V teinte=DETAIL[N_TERRE].teinte;float suivi=.6f,demi_vie=5.5f,opacite=.85f;bool pret=false;
 void vers(const std::array<int,4>&n,const std::array<float,4>&t,float dt,bool neuf){float s=0;V c{};float a=0,b=0,o=0;for(int i=0;i<4;i++){float w=t[i];if(w<=0)continue;const Detail&d=DETAIL[n[i]];s+=w;c=c+d.teinte*w;a+=d.suivi*w;b+=d.demi_vie*w;o+=d.opacite*w;}
  if(s<=.02f)return;float k=neuf||!pret?1.f:1-std::exp(-dt/.5f);pret=true;s=1/s;teinte=teinte+(c*s-teinte)*k;suivi+=(a*s-suivi)*k;demi_vie+=(b*s-demi_vie)*k;opacite+=(o*s-opacite)*k;}};
}
