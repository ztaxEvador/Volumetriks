// Relief autour du point zero d'une bombe nucleaire : hauteurs prises dans la carte du jeu (lisible sans charger le terrain),
// puis, pour chaque point, ce que la nappe de poussiere doit en savoir. Aucune dependance au jeu ni a la carte graphique.
#pragma once
#include "commun.hpp"
#include <atomic>
#include <memory>
#include <vector>
namespace boom{
struct Relief{static constexpr int N=96;
 float pas=0,x0=0,y0=0,mn=0,mx=0;int fait=0;      // fait : points deja releves
 std::vector<float> bas,haut;                      // plancher et sommet de la zone (toits, arbres) donnes par le jeu
 std::vector<float> t;                             // par point : hauteur / point zero, part de l'onde qui arrive, retard du front (m), 0
 std::atomic<bool> pret{false};bool valide=false;
 static constexpr int NB=N*N;
 Relief(V centre,float W){float R=1.15f*(nuke_feu_max(W)+1.25f*nuke_severe(W));pas=2*R/N;x0=centre.x-R;y0=centre.y-R;bas.resize(NB);haut.resize(NB);}
 V point(int i)const{return{x0+(i%N+.5f)*pas,y0+(i/N+.5f)*pas,0};}
 float lire(const std::vector<float>&g,float x,float y)const{x=std::clamp(x,0.f,N-1.001f);y=std::clamp(y,0.f,N-1.001f);int a=int(x),b=int(y);float u=x-a,v=y-b;auto q=[&](int i,int j){return g[size_t(j)*N+i];};
  return (q(a,b)*(1-u)+q(a+1,b)*u)*(1-v)+(q(a,b+1)*(1-u)+q(a+1,b+1)*u)*v;}
 // z : altitude exacte du point zero ; feu : rayon de la boule de feu
 void finir(float z,float feu){std::vector<float> s(NB),g(NB);int bons=0;const float c=(N-1)*.5f;
  for(int i=0;i<NB;i++){bool ok=std::isfinite(bas[i])&&bas[i]>-300&&bas[i]<3000;bons+=ok;s[i]=ok?std::max(bas[i],0.f):0.f;} // hors de la carte, ou sous l'eau : niveau de la mer
  valide=bons>NB/50;t.assign(size_t(NB)*4,0.f);if(!valide){mn=mx=0;pret=true;return;}
  // le plancher est le point bas de sa zone : sur une pente, le sol moyen est plus haut. La pente borne la correction, sinon les immeubles compteraient.
  for(int y=0;y<N;y++)for(int x=0;x<N;x++){auto q=[&](int i,int j){return s[size_t(std::clamp(j,0,N-1))*N+std::clamp(i,0,N-1)];};int i=y*N+x;
   float pente=.25f*(std::abs(q(x+1,y)-q(x-1,y))+std::abs(q(x,y+1)-q(x,y-1))),h=std::isfinite(haut[i])?std::max(haut[i]-s[i],0.f):0.f;g[i]=s[i]+.5f*std::min(h,pente);}
  for(int y=0;y<N;y++)for(int x=0;x<N;x++){float a=0,w=0;for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++){int u=x+i,v=y+j;if(u<0||v<0||u>=N||v>=N)continue;float k=float((2-std::abs(i))*(2-std::abs(j)));a+=k*g[size_t(v)*N+u];w+=k;}s[size_t(y)*N+x]=a/w-z;}
  float e=std::clamp(-lire(s,c,c),-30.f,30.f);mn=1e9f;mx=-1e9f; // au centre, l'altitude mesuree fait foi
  for(int i=0;i<NB;i++){float dx=i%N-c,dy=i/N-c;s[i]+=e*std::exp(-(dx*dx+dy*dy)/12);mn=std::min(mn,s[i]);mx=std::max(mx,s[i]);}
  const float hb=std::max(feu*.7f,60.f)+std::max(lire(s,c,c),0.f);
  for(int i=0;i<NB;i++){float dx=i%N-c,dy=i/N-c,r=std::sqrt(dx*dx+dy*dy);int m=std::max(1,int(r));float av=lire(s,c,c),monte=0,but=s[i]+15,cache=0;
   for(int k=1;k<=m;k++){float f=float(k)/m,h=lire(s,c+dx*f,c+dy*f),d=h-av;monte+=d>0?d*2.5f:d*.5f;av=h;if(k<m)cache=std::max(cache,h-(hb+(but-hb)*f));}
   float R=r*pas;t[size_t(i)*4]=s[i];t[size_t(i)*4+1]=std::clamp(1-cache/(35+.03f*R),.12f,1.f);t[size_t(i)*4+2]=std::clamp(monte,-.05f*R,.6f*R);}
  pret=true;}
};}
