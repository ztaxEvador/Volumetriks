// Armes a feu : la fumee au canon et la poussiere arrachee par les balles, dans de petits volumes de fluide.
// Un volume suit le canon ; les impacts voisins partagent le leur (deux zones d'impact au plus).
#pragma once
#include "commun.hpp"
#include "sols.hpp"
#include <vector>
namespace boom::armes {
inline constexpr int ZONES=5,ZONES_TOUT=8;inline constexpr float RAYON_ZONE=.95f,HORS_SOL=.95f,VIE_CANON=3.5f,VIE_IMPACT=3.2f;
struct Nuage{uint64_t id=0;V pos;float age=0,dernier=0,chauffe=0;int total=0;bool impact=false,pneu=false;float sol=0,fin=-1; // fin : age ou un nuage remplace aura fini de s'estomper

 std::array<V,NB_BOMBES> ou{},sens{};std::array<float,NB_BOMBES> quand{},force{},feu{};V teinte{.3f,.28f,.25f};
 int nombre()const{return std::min(total,NB_BOMBES);}
 void coup(V p,V d,float f,float e){int i=total++%NB_BOMBES;ou[i]=p;sens[i]=d;quand[i]=age;force[i]=f;feu[i]=e;dernier=age;}
 bool fini()const{return fin>=0?age>fin:age-dernier>(impact?VIE_IMPACT:VIE_CANON);}};
struct Armes{std::vector<Nuage> nuages;
 void avancer(float dt){for(auto&n:nuages){n.age+=dt;n.chauffe*=std::exp(-dt*.9f);}std::erase_if(nuages,[](const Nuage&n){return n.fini();});}
 Nuage*canon(){for(auto&n:nuages)if(!n.impact)return &n;return nullptr;}
 void tirer(V bouche,V sens,float puissance,uint64_t&id){auto*n=canon();if(n&&len(n->pos-bouche)>4){n->total=0;n->id=id++;n->age=n->dernier=0;} // change d'endroit : volume neuf
  if(!n){Nuage a;a.id=id++;nuages.push_back(a);n=&nuages.back();}n->pos=bouche;n->coup(bouche,sens,puissance,1);n->chauffe=std::min(1.f,n->chauffe+.16f*puissance);}
// Une place pour un volume de plus : au besoin, celui qui a presque fini de s'estomper s'en va.
 void place(){size_t impacts=0,pire=0;float reste=1e9f;for(size_t i=0;i<nuages.size();i++)if(nuages[i].impact){impacts++;float q=nuages[i].fin>=0?nuages[i].fin-nuages[i].age:nuages[i].pneu?1e7f-nuages[i].age:1e8f;if(q<reste){reste=q;pire=i;}}
  if(impacts>=size_t(ZONES_TOUT))nuages.erase(nuages.begin()+pire);}
 // Pneu qui eclate en p : l'air comprime chasse gomme et poussiere vers "dehors" (axe de la roue) et tout autour d'elle. "taille" : 1 pour une voiture.
 void eclater(V p,V dehors,float sol,float taille,V teinte,uint64_t&id){place();nuages.push_back({});auto&z=nuages.back();z.id=id++;z.impact=z.pneu=true;z.sol=sol;z.pos=p+dehors*.55f+V{0,0,.45f};z.teinte=teinte;z.coup(p,dehors,taille,0);}
 void toucher(V p,V normale,float puissance,const sols::Eclat&e,uint64_t&id){if(e.poussiere<=0)return;Nuage*z=nullptr;int nb=0;Nuage*vieux=nullptr;
  // meme zone : proche, et sur la meme surface (elle sert de paroi a la poussiere)
  for(auto&n:nuages)if(n.impact&&!n.pneu&&n.fin<0){nb++;if(!z&&len(n.pos-(p+normale*HORS_SOL))<RAYON_ZONE&&dot(n.sens[0],normale)>.85f&&std::abs(dot(p-n.ou[0],n.sens[0]))<.12f)z=&n;if(!vieux||n.dernier-n.age<vieux->dernier-vieux->age)vieux=&n;}
  if(!z){if(nb>=ZONES)vieux->fin=vieux->age+1; // le plus ancien s'estompe, il ne disparait pas d'un coup
   place();nuages.push_back({});z=&nuages.back();z->id=id++;z->impact=true;z->pos=p+normale*HORS_SOL;z->teinte={e.r,e.g,e.b};}
  z->teinte=z->teinte*.6f+V{e.r,e.g,e.b}*.4f;z->coup(p,normale,puissance*e.poussiere,e.etincelles);}
};
inline Tir tir_de(const Nuage&n){Tir t;t.id=n.id;t.pos=n.pos;t.age=n.age;t.type=TIR;t.dir={};t.air=true;t.echelle=.5f;t.n=n.nombre();t.impact=n.ou;t.quand=n.quand;t.sens=n.sens;t.force=n.force;t.feu=n.feu;t.teinte=n.teinte;t.chauffe=n.chauffe;t.touche=n.impact;t.pneu=n.pneu;t.sol=n.sol;
 t.duree=n.fin>=0?n.fin:n.dernier+(n.impact?VIE_IMPACT:VIE_CANON);return t;}
}
