// Accidents du vehicule du joueur. Le jeu ne les annonce pas : un choc est un changement de vitesse bien plus brutal que ce
// que des pneus permettent (freiner ou tourner a fond : 1,5 g). Le point touche se deduit du sens de ce changement.
#pragma once
#include "commun.hpp"
#include <optional>
#include <vector>
namespace boom::accident {
struct Choc{V ou,sens;float force=0;int cote=0;}; // ou : au bord de la caisse ; sens : de l'obstacle vers la voiture ; force : vitesse perdue (m/s) ; cote : 1 devant, -1 derriere, 0 sur le flanc
inline constexpr float FENETRE=.13f,SEUIL=3.2f,ADHERENCE=17,REPIT=.45f; // m/s, m/s2, s
struct Caisse{V centre,droite,avant;float larg=.9f,longueur=2.2f;};
struct Detecteur{struct M{float t;V v;};std::vector<M> passe;V pos;float t=0,repit=0;V pire;float fort=0;int attente=0;
 void vider(){passe.clear();fort=0;attente=0;repit=0;}
 // une fois par image ; "excuse" : une explosion vient de pousser la voiture, ce n'est pas un accident
 std::optional<Choc> voir(float dt,const Caisse&c,V vit,bool excuse){vit.z=0;t+=dt;repit-=dt;
  if(!passe.empty()){V d=c.centre-pos;d.z=0;if(dt<=0)return std::nullopt;if(len(d)>std::max(len(vit),len(passe.back().v))*dt*1.5f+3){vider();}} // replacee ailleurs par le jeu
  pos=c.centre;passe.push_back({t,vit});while(passe.size()>2&&passe[1].t<=t-FENETRE)passe.erase(passe.begin());
  if(excuse){V v=passe.back().v;passe.assign(1,{t,v});fort=0;attente=0;return std::nullopt;}
  // la plus grande difference avec les vitesses du dernier dixieme de seconde, moins ce que les pneus expliquent
  V dv{};float net=0;for(auto&m:passe){V d=vit-m.v;float n=len(d)-ADHERENCE*(t-m.t);if(n>net){net=n;dv=d;}}
  if(repit<=0&&net>SEUIL&&net>fort+.3f){fort=net;pire=dv;attente=2;return std::nullopt;} // le choc dure deux ou trois images : on prend le plus fort
  if(fort<=0||--attente>0)return std::nullopt;
  Choc k;k.force=len(pire);k.sens=pire*(1/std::max(.01f,k.force));fort=0;attente=0;repit=REPIT;V v=passe.back().v;passe.assign(1,{t,v});
  float x=-dot(k.sens,c.droite),y=-dot(k.sens,c.avant),l=1/std::max({std::abs(x)/c.larg,std::abs(y)/c.longueur,.01f});
  k.cote=std::abs(y)/c.longueur>=std::abs(x)/c.larg?(y>0?1:-1):0;k.ou=c.centre+c.droite*(x*l)+c.avant*(y*l);return k;}};
// Radiateur creve : la vapeur jaillit, puis le circuit se vide.
struct Radiateur{float part=0,age=0,duree=1;void vider(){part=0;}
 void choc(const Choc&k,bool moteur_devant){if(k.cote!=(moteur_devant?1:-1)||k.force<7)return;float p=std::clamp((k.force-5)/11,.25f,1.f);if(p<debit())return;part=p;age=0;duree=18+45*p;}
 void avancer(float dt){if(part>0&&(age+=dt)>duree)part=0;}
 float debit()const{if(part<=0)return 0;float x=age/duree;return part*(.55f+.45f*std::exp(-age/4))*std::clamp((1-x)/.45f,0.f,1.f);}};
}
