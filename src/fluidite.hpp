// Mesure de la fluidite en jeu : duree de chaque image, et part du mod dans les images longues.
// Un bilan part dans volumetriks.log toutes les trente secondes, seulement s'il y a eu des a-coups.
#pragma once
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>
namespace boom::fluidite {
inline double ms(){static const double f=[]{LARGE_INTEGER q;QueryPerformanceFrequency(&q);return 1000./double(q.QuadPart);}();LARGE_INTEGER c;QueryPerformanceCounter(&c);return double(c.QuadPart)*f;}
inline std::atomic<int> memoire{0},memoire_max{0};
inline std::atomic<float> pic_rendu{0};
inline void rendu(double d){float v=float(d),a=pic_rendu;while(v>a&&!pic_rendu.compare_exchange_weak(a,v));} // fil d'affichage
// temps passe sur la carte graphique, par nos volumes puis par le Ray Reconstruction, avec et sans volume a l'image
struct Carte{std::mutex mx;double rr[2]{},mod=0;float rr_pire[2]{},mod_pire=0,appel_pire=0;int n[2]{},cran=8;
 void noter(float m,float r,bool avec){std::lock_guard v(mx);rr[avec]+=r;rr_pire[avec]=std::max(rr_pire[avec],r);n[avec]++;if(avec){mod+=m;mod_pire=std::max(mod_pire,m);}}
 void appel(float t,int c){std::lock_guard v(mx);appel_pire=std::max(appel_pire,t);cran=std::min(cran,c);}
 std::string dire(){std::lock_guard v(mx);if(!n[1])return{};auto moy=[](double s,int k){return k?s/k:0.;};char b[400];snprintf(b,sizeof b,"carte graphique : le mod %.1f ms d'habitude et %.1f au pire ; Ray Reconstruction %.1f ms (%.1f au pire) avec nos effets, %.1f (%.1f) sans ; appel DLSS %.1f ms au pire ; finesse au plus bas %d/8",moy(mod,n[1]),mod_pire,moy(rr[1],n[1]),rr_pire[1],moy(rr[0],n[0]),rr_pire[0],appel_pire,cran);return b;}
 void vider(){std::lock_guard v(mx);rr[0]=rr[1]=mod=0;rr_pire[0]=rr_pire[1]=mod_pire=appel_pire=0;n[0]=n[1]=0;cran=8;}};
inline Carte carte;
struct Image{float duree,jeu,rendu;const char*ou;};inline std::vector<Image> images;
struct Jeu{double precedent=0,t0=0,t_s=0;const char*nom="",*pire="";double pire_ms=0;float dernier=0;const char*dernier_ou="";
 void clore(double t){if(*nom&&t-t_s>pire_ms){pire_ms=t-t_s;pire=nom;}}
 void debut(){t0=ms();if(precedent>0&&images.size()<20000)images.push_back({float(t0-precedent),dernier,pic_rendu.exchange(0),dernier_ou});precedent=t0;nom=pire="";pire_ms=0;t_s=t0;}
 void section(const char*n){double t=ms();clore(t);nom=n;t_s=t;}
 void fin(){double t=ms();clore(t);dernier=float(t-t0);dernier_ou=pire;}};
inline Jeu jeu;
// "longue" : au moins une fois et demie la duree habituelle, et 8 ms de plus. "du mod" : il y a passe plus de 4 ms.
inline std::string resumer(const std::vector<Image>&v){if(v.size()<60)return{};std::vector<float> d;for(auto&i:v)d.push_back(i.duree);std::nth_element(d.begin(),d.begin()+d.size()/2,d.end());float med=d[d.size()/2],pire=0,pj=0,pr=0;const char*ou="";int n=0,mod=0;
 for(auto&i:v){if(i.jeu>pj){pj=i.jeu;ou=i.ou;}pr=std::max(pr,i.rendu);if(i.duree>1000||i.duree<med*1.5f||i.duree<med+8)continue;n++;pire=std::max(pire,i.duree);mod+=i.jeu+i.rendu>4;}
 if(!n)return{};char b[400];snprintf(b,sizeof b,"fluidite : %d images, %.1f ms d'habitude, %d a-coup(s) dont %.0f ms au pire ; le mod : %d de son fait, au pire %.1f ms cote jeu (%s) et %.1f ms cote image ; memoire video %d Mo sur %d",int(v.size()),med,n,pire,mod,pj,ou,pr,memoire.load(),memoire_max.load());return b;}
inline double t_bilan=0;inline int bilans=0;
inline std::string bilan(){double t=ms();if(t_bilan==0)t_bilan=t;if(t-t_bilan<30000||bilans>=80)return{};t_bilan=t;auto s=resumer(images);images.clear();if(auto c=carte.dire();!s.empty()&&!c.empty())s+="\n"+c;carte.vider();bilans+=!s.empty();return s;}
inline void vider(){images.clear();jeu={};t_bilan=0;bilans=0;}
}
