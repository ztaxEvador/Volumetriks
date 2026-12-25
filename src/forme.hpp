// Ce que le processeur donne a la simulation de fluide (boom.hlsl) a partir de l'age : les reglages de
// chaque variante, les jets de debris qui entrainent fumee et poussiere, et les etincelles.
#pragma once
#include "commun.hpp"
namespace boom {
inline constexpr int PAR_JETS=8,NB_JETS=NB_BOMBES*PAR_JETS,NB_ETINCELLES=96;
struct Bombe{float rayon=1,duree_feu=1,chaleur=1,montee=1; float poussiere=0,anneau=1,lueur=0,coup=0; V teinte;float opacite=1;};
struct Jet{V a;float r=0;V b;float inv=0;float chaleur=0,debit=0,terre=0,libre=0;}; // tete, queue ; rayon nul = eteint
struct Etincelle{V p;float r=0;V queue;float chaud=0;};
struct Formes{Bombe n[NB_BOMBES];Jet j[NB_JETS];Etincelle e[NB_ETINCELLES];int ne=0;};

struct Style{float rayon,duree_feu,chaleur,montee;int jets;float jet,jet_chaud,terre,poussiere,anneau;V teinte;};
inline constexpr Style STYLE[NB_STYLES]={
 //  rayon  feu  chaleur montee jets vitesse chaud terre poussiere anneau  teinte de la fumee
 {1.00f,1.00f,1.00f,1.9f,5,1.00f,1.3f,.35f, .8f,1.00f,{.135f,.118f,.105f}},  // classique
 {1.05f,1.55f,1.20f,1.5f,4, .85f,1.9f,.00f, .3f,.75f,{.036f,.033f,.031f}},  // carburant
 { .78f, .55f, .80f,1.0f,8,1.55f, .5f,1.0f,1.3f,.90f,{.250f,.200f,.150f}},  // gerbe de terre
 { .90f, .75f,1.00f, .7f,6,1.15f, .8f,.60f,1.8f,1.45f,{.190f,.165f,.140f}}, // souffle rasant
 { .80f, .95f,1.10f,1.4f,8,1.25f,2.0f,.20f, .7f,.90f,{.095f,.085f,.078f}},  // grappe
 { .92f,1.35f,1.15f,3.0f,3, .80f,1.2f,.30f, .8f,1.00f,{.105f,.092f,.083f}}}; // champignon

inline float hasard(uint32_t a,uint32_t b,uint32_t c){uint32_t h=a*2654435761u^b*2246822519u^c*3266489917u;h^=h>>15;h*=2246822519u;h^=h>>13;h*=3266489917u;h^=h>>16;return float(h>>8)/16777216.f;}
inline float marche(float a,float b,float x){x=std::clamp((x-a)/(b-a),0.f,1.f);return x*x*(3-2*x);}
inline V balistique(V v,float t,float frein,float g){float u=(1-std::exp(-frein*t))/frein;return V{v.x*u,v.y*u,v.z*u-.5f*g*t*t/(1+.5f*frein*t)};}
inline float rayon_bombe(const Tir&t,const Reglages&g,int i){return g.FireballRadius*t.echelle*g.PlumeScale*STYLE[std::min<int>(t.style[i],NB_STYLES-1)].rayon;}

inline void former(Formes&F,int i,const Tir&t,const Reglages&g){
 const Style&S=STYLE[std::min<int>(t.style[i],NB_STYLES-1)];Bombe&N=F.n[i];uint32_t id=uint32_t(t.id*16+i);
 float R=rayon_bombe(t,g,i);N.rayon=R;N.duree_feu=S.duree_feu;N.chaleur=S.chaleur;N.montee=S.montee/1.9f;N.poussiere=S.poussiere;N.anneau=S.anneau;N.teinte=S.teinte;
 float a=t.age-t.quand[i];if(a<=0)return;
 N.lueur=S.chaleur*std::exp(-a*1.5f/S.duree_feu)*(1+.12f*std::sin(a*31+i)*std::sin(a*17));if(N.lueur<.02f)N.lueur=0;N.coup=std::exp(-a*20);
 float vj=(9+2.6f*R)*S.jet;
 // jets de debris : des sources balistiques que le fluide entraine ensuite
 for(int j=0;j<S.jets&&j<PAR_JETS;j++){float h1=hasard(id,j,11),h2=hasard(id,j,12),h3=hasard(id,j,13);
  float th=6.2832f*(j+.7f*h1)/S.jets+hasard(id,98,0)*6.283f,el=t.air?2.6f*h2-1.3f:S.terre>.9f?.85f+.65f*h2:S.montee<.8f?.15f+.55f*h2:.3f+1.f*h2,v=vj*(.8f+.6f*h3);
  V d{std::cos(th)*std::cos(el)*v,std::sin(th)*std::cos(el)*v,std::sin(el)*v};float dure=S.terre>.9f?.6f:.45f;if(a>dure)continue;
  float avant=std::max(0.f,a-.07f);V tete=balistique(d,a,1.1f,9.8f),queue=balistique(d,avant,1.1f,9.8f);if(!t.air){tete.z=std::max(tete.z,0.f);queue.z=std::max(queue.z,0.f);}
  Jet&q=F.j[i*PAR_JETS+j];q.a=t.impact[i]+tete;q.b=t.impact[i]+queue;q.r=R*(.12f+.11f*h1);q.inv=1/std::max(.001f,a-avant);
  q.debit=1-marche(.3f,1.f,a/dure);q.chaleur=S.jet_chaud*std::exp(-a*5);q.terre=t.air?0:std::max(.2f,S.terre);} // en l'air : pas de terre
 // etincelles et eclats
 if(a<3){int ne=NB_ETINCELLES/std::max(4,t.n);for(int j=0;j<ne&&F.ne<NB_ETINCELLES;j++){float h1=hasard(id,j,21),h2=hasard(id,j,22),h3=hasard(id,j,23),h4=hasard(id,j,24);
   float vit=vj*(.5f+1.5f*h3),el=t.air?2.6f*h2-1.3f:.15f+1.3f*h2,th=6.2832f*h1;V d{std::cos(th)*std::cos(el)*vit,std::sin(th)*std::cos(el)*vit,std::sin(el)*vit};
   V p=balistique(d,a,.7f,9.8f);if(!t.air&&p.z<0)continue;V q=balistique(d,std::max(0.f,a-.045f),.7f,9.8f);bool chaude=h4<.72f;float c=chaude?std::exp(-a*(1+1.4f*h3)):0;if(chaude&&c<.05f)continue;
   F.e[F.ne++]={t.impact[i]+p,chaude?.022f+.03f*h1:R*(.008f+.02f*h1*h1),q-p,c};}}
}

// Eclats arraches par une balle : grains sombres, ou etincelles sur le metal.
inline void eclats(Formes&F,const Tir&t){if(!t.touche)return;for(int i=0;i<t.n;i++){float a=t.age-t.quand[i];if(a<0||a>.8f)continue;uint32_t id=uint32_t(t.id*64+uint32_t(t.quand[i]*97));
 V n=t.sens[i],u=std::abs(n.z)>.8f?V{1,0,0}:V{0,0,1};u=cross(n,u);u=u*(1/std::max(.01f,len(u)));V w=cross(n,u);int nb=t.feu[i]>.5f?11:6;
 for(int j=0;j<nb&&F.ne<NB_ETINCELLES;j++){float h1=hasard(id,j,41),h2=hasard(id,j,42),h3=hasard(id,j,43),h4=hasard(id,j,44);bool chaud=h4<t.feu[i];float th=6.2832f*h1,ou=.2f+1.7f*h2*h2,v=(chaud?6.5f:2.6f)*(.25f+1.1f*h3*h3);
  V d=(n+(u*std::cos(th)+w*std::sin(th))*ou)*v;V p=balistique(d,a,1.4f,9.8f),q=balistique(d,std::max(0.f,a-.02f),1.4f,9.8f);float c=chaud?std::exp(-a*(5+4*h3)):0;if(chaud&&c<.06f)continue;
  F.e[F.ne++]={t.impact[i]+p,chaud?.004f:.004f+.007f*h1*h1,q-p,c};}}}

// Braises d'un feu : elles montent en tournant puis s'eteignent.
inline void braises(Formes&F,const Tir&t,const Reglages&g,float s,float temps){
 for(int i=0;i<t.n;i++){float vie=std::clamp((t.age-t.quand[i])/2,0.f,1.f);for(int j=0;j<16&&F.ne<NB_ETINCELLES;j++){uint32_t id=uint32_t(t.id*16+i);float h1=hasard(id,j,31),h2=hasard(id,j,32),h3=hasard(id,j,33);
  float c=temps*(.30f+.35f*h1)+h2,k=c-std::floor(c);h3=hasard(id,j+64*(uint32_t(c)&1023),34);
  auto ou=[&](float x){float w=x*x*1.4f;return V{std::sin(c*5+j)*x*.55f+(h3-.5f)*1.5f+g.WindX*w,std::cos(c*4+j*2.3f)*x*.55f+(h2-.5f)*1.5f+g.WindY*w,.3f+x*(3+4*h1)}*s;};
  V p=ou(k),q=ou(std::max(0.f,k-.012f));F.e[F.ne++]={t.impact[i]+p,.014f*s*(1.2f-k),q-p,vie*(1-k)*(1-k)*.8f};}}
}
}
