// Le front de l'explosion nucleaire, vu par les objets : chacun est projete a l'instant ou l'onde le touche.
// Les objets autour du joueur sont recenses avant l'arrivee du front ; leur position n'est relue que lorsque
// l'onde en est proche, puis on teste le contact. Tout est etale : ni gros balayage, ni envol general en une image.
// La logique ne depend pas du jeu : "ou" donne la position d'une entite, "toucher" la projette.
#pragma once
#include "commun.hpp"
#include <unordered_set>
#include <optional>
namespace boom::vague {
struct Cible{uint64_t lo=0,hi=0;int genre=3;V pos;float vue=-1,front=0;bool finie=false;}; // vue : age de l'explosion au dernier releve ; front : rayon de l'onde quand l'objet a ete decouvert
inline constexpr float CORPS=1.5f;      // demi-taille moyenne : le contact a lieu avant que l'onde atteigne le centre
inline constexpr float OUBLI=150.f;     // un objet decouvert aussi loin derriere le front n'etait sans doute pas la a son passage
struct Vague{
 std::vector<Cible> cibles;std::unordered_set<uint64_t> connues;size_t rang=0;int touches[4]{},absents[4]{},tard=0;
 static uint64_t cle(uint64_t lo,uint64_t hi){return lo*0x9E3779B97F4A7C15ull^(hi+0x7F4A7C15ull);}
 bool ajouter(uint64_t lo,uint64_t hi,int genre,float front=0){if(!connues.insert(cle(lo,hi)).second)return false;Cible c;c.lo=lo;c.hi=hi;c.genre=genre;c.front=front;cibles.push_back(c);return true;}
 // de combien un objet a pu bouger depuis son dernier releve
 static float jeu_de(const Cible&c,float age){return c.genre==3?4.f:8+60*(age-c.vue);}
 // front : rayon de l'onde a cet instant. "releves" et "coups" bornent le travail de cette image ; le reste passe a la suivante.
 template<class Ou,class Toucher> int avancer(float age,float front,V centre,int releves,int coups,Ou ou,Toucher toucher){
  int n=0;size_t total=cibles.size();const size_t PAS=7919; // grand pas premier : genres et endroits melanges quand le travail est borne
  for(size_t k=0;k<total&&coups>0;k++){auto&c=cibles[(rang+k*PAS)%total];if(c.finie)continue;
   if(c.vue>=0&&front<len(c.pos-centre)-CORPS-jeu_de(c,age))continue;       // l'onde est encore loin
   if(releves--<=0){rang=(rang+k*PAS)%total;return n;}                           // on reprendra ici
   std::optional<V> p=ou(c);if(!p){c.finie=true;absents[c.genre]++;continue;}c.pos=*p;c.vue=age;
   float d=len(c.pos-centre)-CORPS;if(front<d)continue;                      // pas encore touche
   c.finie=true;if(c.front-d>OUBLI){tard++;continue;}
   if(toucher(c,d+CORPS)){touches[c.genre]++;coups--;n++;}}
  return n;}
 int restantes()const{int n=0;for(auto&c:cibles)n+=!c.finie;return n;}
};
}
