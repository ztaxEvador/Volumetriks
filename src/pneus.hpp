// Fumee de pneus et poussiere du vehicule du joueur : combien chaque roue en degage.
// Glisse des roues arriere : memes regles que gta6-volumetric-drift-smoke (glisse de travers ou burnout).
// Roues : 0 avant gauche, 1 avant droite, 2 arriere gauche, 3 arriere droite.
#pragma once
#include "commun.hpp"
#include "sols.hpp"
#include "pneus_grains.hpp"
namespace boom::pneus {
struct Etat{V centre,avant,vitesse;std::array<V,4> roue{};std::array<sols::Sol,4> sol{};float lacet=0,air=0,pluie=0;bool burnout=false;}; // air : secondes depuis que les roues ont quitte le sol
struct Sortie{std::array<float,4> glisse{},terre{},jets{};std::array<int,4> nature{};bool active()const{float s=0;for(int i=0;i<4;i++)s+=glisse[i]+terre[i];return s>.02f;}}; // jets : projections, de la nature indiquee
inline Sortie emettre(const Etat&e){Sortie s;if(e.air>.3f)return s;
 V droite{e.avant.y,-e.avant.x,0};float vit=len(e.vitesse),sec=1-.85f*std::clamp(e.pluie*2,0.f,1.f);
 for(int i=0;i<4;i++){V r=e.roue[i]-e.centre,loc=e.vitesse+V{-e.lacet*r.y,e.lacet*r.x,0};
  float cote=std::abs(dot(loc,droite)),av=std::abs(dot(loc,e.avant));bool arriere=i>1;
  // a grande vitesse, le moindre angle fait deja plusieurs m/s de travers sans que le pneu glisse
  float d=vit<3?0:std::clamp((cote-std::max(1.3f,av*.105f))/std::max(1.8f,av*.24f),0.f,1.f);d=std::max(0.f,(d-.08f)/.92f);if(e.burnout&&arriere)d=std::max(d,vit<4?1.f:.7f);
  if(arriere)s.glisse[i]=d*e.sol[i].gomme;                       // la gomme ne brule que sur un sol dur
  float roule=std::clamp((vit-2.5f)/16,0.f,1.f);                  // hors route : la terre vole des qu'on roule
  s.terre[i]=e.sol[i].terre*sec*(arriere?std::min(1.5f,roule*.8f+d*.9f):std::min(.8f,roule*.35f+(e.burnout?0:d*.4f)));
  Nature n=nature_de(e.sol[i].nom);float f=arriere?roule*.8f+d*.9f:roule*.35f+(e.burnout?0:d*.4f);
  if(!dur(n)){s.jets[i]=std::min(1.5f,f);if(n==N_TERRE&&e.pluie>.35f)n=N_BOUE;} // la terre trempee part en paquets
  else if(e.sol[i].gomme>.9f){s.jets[i]=arriere?d*.8f:0;if(n==N_BETON&&arriere)s.terre[i]=.20f*d*sec; // le beton rape laisse un voile pale
   float m=std::clamp(e.pluie*2.5f,0.f,1.f);if(m>.1f){n=N_EAU;s.glisse[i]*=1-.7f*m;s.jets[i]=m*std::clamp((vit-6)/20,0.f,1.f);s.terre[i]=m*std::clamp((vit-7)/22,0.f,1.f)*(arriere?.9f:.25f);}} // route mouillee : embruns
  s.nature[i]=n;}
 return s;}
}
