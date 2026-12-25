// Fumee de pneus et poussiere du vehicule du joueur : combien chaque roue en degage.
// Glisse des roues arriere : memes regles que gta6-volumetric-drift-smoke (glisse de travers ou burnout).
// Roues : 0 avant gauche, 1 avant droite, 2 arriere gauche, 3 arriere droite.
#pragma once
#include <optional>
#include "commun.hpp"
#include "sols.hpp"
#include "pneus_grains.hpp"
namespace boom::pneus {
struct Etat{V centre,avant,vitesse;std::array<V,4> roue{};std::array<sols::Sol,4> sol{};float lacet=0,air=0,pluie=0;bool burnout=false;int motrices=2;std::array<bool,4> creve{};}; // motrices : 1 avant, 2 arriere, 3 les quatre ; air : secondes depuis que les roues ont quitte le sol
struct Sortie{std::array<float,4> glisse{},terre{},jets{};std::array<int,4> nature{};bool active()const{float s=0;for(int i=0;i<4;i++)s+=glisse[i]+terre[i];return s>.02f;}}; // jets : projections, de la nature indiquee
inline Sortie emettre(const Etat&e){Sortie s;if(e.air>.3f)return s;
 V droite{e.avant.y,-e.avant.x,0};float vit=len(e.vitesse),sec=1-.85f*std::clamp(e.pluie*2,0.f,1.f);
 for(int i=0;i<4;i++){V r=e.roue[i]-e.centre,loc=e.vitesse+V{-e.lacet*r.y,e.lacet*r.x,0};
  float cote=std::abs(dot(loc,droite)),av=std::abs(dot(loc,e.avant));bool arriere=i>1;
  // a grande vitesse, le moindre angle fait deja plusieurs m/s de travers sans que le pneu glisse
  float d=vit<3?0:std::clamp((cote-std::max(1.3f,av*.105f))/std::max(1.8f,av*.24f),0.f,1.f);d=std::max(0.f,(d-.08f)/.92f);bool patine=e.burnout&&(e.motrices&(arriere?2:1));if(patine)d=std::max(arriere?d:0.f,vit<4?1.f:.7f);
  bool brule=arriere||patine;                                      // roues qui glissent : l'arriere, ou les roues avant motrices qui patinent
  if(brule)s.glisse[i]=d*e.sol[i].gomme;                       // la gomme ne brule que sur un sol dur
  float roule=std::clamp((vit-2.5f)/16,0.f,1.f);                  // hors route : la terre vole des qu'on roule
  s.terre[i]=e.sol[i].terre*sec*(brule?std::min(1.5f,roule*(arriere?.8f:.35f)+d*.9f):std::min(.8f,roule*.35f+(e.burnout?0:d*.4f)));
  Nature n=nature_de(e.sol[i].nom);float f=brule?roule*(arriere?.8f:.35f)+d*.9f:roule*.35f+(e.burnout?0:d*.4f);
  if(!dur(n)){s.jets[i]=std::min(1.5f,f);if(n==N_TERRE&&e.pluie>.35f)n=N_BOUE;} // la terre trempee part en paquets
  else if(e.sol[i].gomme>.9f){s.jets[i]=brule?d*.8f:0;if(n==N_BETON&&brule)s.terre[i]=.20f*d*sec; // le beton rape laisse un voile pale
   float m=std::clamp(e.pluie*2.5f,0.f,1.f);if(m>.1f){n=N_EAU;s.glisse[i]*=1-.7f*m;s.jets[i]=m*std::clamp((vit-6)/20,0.f,1.f);s.terre[i]=m*std::clamp((vit-7)/22,0.f,1.f)*(arriere?.9f:.25f);}} // route mouillee : embruns
  // pneu eclate : plus de gomme a bruler, la jante ne souleve que la terre ou l'eau
  if(e.creve[i]){s.glisse[i]=0;if(dur(n)&&n!=N_EAU)s.jets[i]=s.terre[i]=0;}
  s.nature[i]=n;}
 return s;}
// Quelles roues sont motrices ? Le jeu ne le dit pas : presque a l'arret, seules les roues motrices tournent vite.
// On suit la verticale du monde vue par chaque roue ; elle ne bouge que si la roue tourne sur son essieu.
// Ce que fume un moteur abime. "sante" va de 1 (neuf) a 0 (mort), et passe sous zero quand il prend feu.
struct Panne{float debit=0,suie=0;};
inline Panne panne(float sante){if(!std::isfinite(sante))return{};if(std::abs(sante)>20)sante/=1000; // au cas ou une autre version compterait comme GTA V
 Panne p;float x=std::clamp((.55f-sante)/.40f,0.f,1.f);if(x>0)p.debit=.30f+.70f*x;p.suie=std::clamp((.36f-sante)/.30f,0.f,1.f);p.suie*=p.suie*(3-2*p.suie);return p;}
struct Motrices{std::array<V,4> prec{};std::array<bool,4> a{};float somme[2]{};int n=0,etat=0,votes[2]{};bool degres=false; // etat : 0 pas encore vu, sinon comme Etat::motrices
 void vider(){a={};somme[0]=somme[1]=0;n=0;}
 bool voir(const std::array<std::optional<V>,4>&rot){float m[2]{};bool lu[2]{}; // vrai quand une conclusion est tiree
  for(int i=0;i<4;i++){if(!rot[i]||!bon(*rot[i])){a[i]=false;continue;}V r=*rot[i];
   if(std::max({std::abs(r.x),std::abs(r.y),std::abs(r.z)})>6.5f&&!degres){degres=true;vider();return false;}
   if(degres)r=r*.01745329f;V z{-std::cos(r.x)*std::sin(r.y),std::sin(r.x),std::cos(r.x)*std::cos(r.y)};
   if(a[i]){m[i/2]=std::max(m[i/2],len(z-prec[i]));lu[i/2]=true;}prec[i]=z;a[i]=true;}
  if(!lu[0]||!lu[1])return false;somme[0]+=m[0];somme[1]+=m[1];if(++n<5)return false;
  for(int k=0;k<2;k++)votes[k]+=somme[k]>1.5f;somme[0]=somme[1]=0;n=0; // la transmission ne change pas : on vote, car une roue
  // qui fait un tour entier par image parait immobile de temps en temps
  int mx=std::max(votes[0],votes[1]);if(mx)etat=(votes[0]*4>=mx?1:0)|(votes[1]*4>=mx?2:0);if(mx>200){votes[0]/=2;votes[1]/=2;}return true;}};
}
