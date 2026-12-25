// Condensation des avions : quand et combien. L'air se detend au-dessus de l'aile quand l'avion tire sur le manche ;
// tout part donc du facteur de charge (en g) et de la vitesse, tires de ce que l'avion fait vraiment.
#pragma once
#include "commun.hpp"
#include <vector>
namespace boom::vapeur {
inline constexpr int POINTS=48;inline constexpr float VIE=1.7f;
// l'aile dans le repere du modele, en metres : bords d'attaque et de fuite (vers l'avant), hauteur ; emplanture et bout
struct Aile{float envergure=5,longueur=7.5f,attaque0=1.2f,attaque1=-1.5f,fuite0=-2.7f,fuite1=-2.4f,haut0=0,haut1=0;}; // envergure, longueur : moities
inline Aile aile_de(V lo,V hi){Aile a;V c=(lo+hi)*.5f;a.envergure=std::clamp((hi.x-lo.x)*.5f,1.5f,40.f);a.longueur=std::clamp((hi.y-lo.y)*.5f,2.f,45.f);float l=a.longueur;
 a.attaque0=c.y+.16f*l;a.attaque1=c.y-.20f*l;a.fuite0=c.y-.36f*l;a.fuite1=c.y-.32f*l;a.haut0=a.haut1=c.z;return a;}
// Le jeu ne laisse sonder que son enveloppe de collision, gonflee vers l'avant (apex, missiles) ; le bord de fuite est juste.
// Sur le P-996 la corde reelle fait environ 58 % de la corde sondee.
inline constexpr float CORDE=.58f;
// Rang de touches (y du devant vers l'arriere) sous une ligne de sondes : la premiere portion continue est l'aile.
struct Bord{bool ok=false;float attaque=0,fuite=0,haut=0;};
inline Bord bord_de(const std::vector<std::pair<float,float>>&touches,float pas){Bord b;size_t i=0;while(i<touches.size()){size_t j=i;float z=touches[i].second;while(j+1<touches.size()&&touches[j].first-touches[j+1].first<pas*1.5f){j++;z+=touches[j].second;}
  if(j>i){b={true,touches[i].first+pas*.5f,touches[j].first-pas*.5f,z/float(j-i+1)};return b;}i=j+1;}return b;}
// deux lignes de sondes, a s0 et s1 de la demi-envergure, donnent l'aile entiere
inline bool ajuster(Aile&a,Bord x,float s0,Bord y,float s1){if(!x.ok||!y.ok||x.attaque-x.fuite>a.longueur*1.3f||y.attaque-y.fuite>a.longueur||std::abs(x.haut-y.haut)>a.envergure*.5f)return false;
 auto l=[&](float p,float q,float s){return p+(q-p)*(s-s0)/(s1-s0);};a.attaque0=l(x.attaque,y.attaque,0);a.attaque1=l(x.attaque,y.attaque,1);a.fuite0=l(x.fuite,y.fuite,0);a.fuite1=std::min(l(x.fuite,y.fuite,1),a.attaque1-.4f);a.attaque0=a.fuite0+(a.attaque0-a.fuite0)*CORDE;a.attaque1=a.fuite1+std::max(.4f,(a.attaque1-a.fuite1)*CORDE);a.haut0=l(x.haut,y.haut,0);a.haut1=l(x.haut,y.haut,1);return true;}
struct Scene{bool rien=true;V tourne;float pas1=0,pas2=0; /* chemin des deux dernieres images, vers l'avant */ V bas{-5,-7,-1},plafond{5,7,2.5f};V pos,droite{1,0,0},avant{0,1,0},haut{0,0,1},vitesse;Aile aile;float force=0,gain=1,dt=0,temps=0;int n=0;std::array<V,POINTS> a{},b{};std::array<float,POINTS> age{},part{};};
inline float monte(float x,float a,float b){x=std::clamp((x-a)/(b-a),0.f,1.f);return x*x*(3-2*x);}
struct Vol{
 V vit_prec,av_prec,dr_prec,tourne;bool suivi=false;float s_ac=0,s_nez=0,s_dt=0;float g=1,force=0,bouts=0,temps=0,depuis=0;std::vector<V> a,b;std::vector<float> age,part;
 void oublier(){suivi=false;g=1;s_ac=s_nez=s_dt=0;}
 void vider(){*this={};}
 void vieillir(float dt){temps=std::fmod(temps+dt,900.f);for(auto&x:age)x+=dt;while(!age.empty()&&age.back()>VIE){age.pop_back();part.pop_back();a.pop_back();b.pop_back();}}
 static V bout(V pos,V d,V v,V h,const Aile&l,float cote){return pos+d*(cote*l.envergure*.98f)+v*((l.attaque1+l.fuite1)*.5f)+h*l.haut1;}
 // une image avec l'avion
 void avancer(float dt,V pos,V droite,V avant,V haut,V vitesse,const Aile&l){if(dt<=0)return;vieillir(dt);float v=len(vitesse);
  if(!suivi||len(vitesse-vit_prec)>60){suivi=true;vit_prec=vitesse;av_prec=avant;dr_prec=droite;tourne={};s_ac=s_nez=s_dt=0;a.clear();b.clear();age.clear();part.clear();}
  // sommes glissantes : la duree d'une image est mesuree a peu pres, une division image par image donnerait des pointes
  {float e=std::exp(-dt/.13f);s_ac=s_ac*e+dot(vitesse-vit_prec,haut);s_nez=s_nez*e+dot(avant-av_prec,haut)*v;s_dt=s_dt*e+dt;}V da=(avant-av_prec)*(1/dt),dd=(droite-dr_prec)*(1/dt);dr_prec=droite; // rotation dans le repere de l'avion : tangage, roulis, lacet
  {V w{dot(da,haut),-dot(dd,haut),-dot(da,droite)};float l=len(w);if(l>4)w=w*(4/l);tourne=tourne+(w-tourne)*(1-std::exp(-dt/.18f));}vit_prec=vitesse;av_prec=avant; // le nez tourne un peu avant la trajectoire
  float n=std::max(s_ac,.75f*s_nez)/std::max(s_dt,.03f);n=std::clamp(n,-150.f,250.f)/9.81f+haut.z;g+=(n-g)*(1-std::exp(-dt/.09f));
  float fv=monte(g,2.4f,6.f)*monte(v,45,80),bv=monte(g,1.7f,3.8f)*monte(v,40,70);
  force+=(fv-force)*(1-std::exp(-dt/(fv>force?.16f:.50f)));bouts+=(bv-bouts)*(1-std::exp(-dt/(bv>bouts?.12f:.40f)));if(force<.004f&&fv<=0)force=0;if(bouts<.004f&&bv<=0)bouts=0;
  V g_=bout(pos,droite,avant,haut,l,-1),d_=bout(pos,droite,avant,haut,l,1);depuis+=dt;
  if(age.empty()||depuis>1/30.f){depuis=0;a.insert(a.begin(),g_);b.insert(b.begin(),d_);age.insert(age.begin(),0.f);part.insert(part.begin(),bouts);if(int(age.size())>POINTS){a.pop_back();b.pop_back();age.pop_back();part.pop_back();}}
  else{a[0]=g_;b[0]=d_;age[0]=0;part[0]=bouts;}}
 void sans_avion(float dt){vieillir(dt);suivi=false;force=bouts=0;}
 bool visible()const{if(force>.004f)return true;for(float p:part)if(p>.01f)return true;return false;}
 Scene scene(float dt,V pos,V droite,V avant,V haut,V vitesse,const Aile&l,float gain)const{Scene s;s.rien=!visible();s.tourne=tourne;s.pos=pos;s.droite=droite;s.avant=avant;s.haut=haut;s.vitesse=vitesse;s.aile=l;s.force=force;s.gain=gain;s.dt=dt;s.temps=temps;
  s.n=int(std::min(age.size(),size_t(POINTS)));for(int i=0;i<s.n;i++){s.a[i]=a[i];s.b[i]=b[i];s.age[i]=age[i];s.part[i]=part[i];}return s;}};
}
