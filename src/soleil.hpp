// D'ou vient la lumiere. Le jeu calcule lui-meme la direction de sa lumiere principale (soleil le jour, lune la nuit) et la
// garde en memoire ; aucune fonction ne la donne aux mods. On la lit donc directement, en lecture seule, apres avoir verifie
// que c'est exactement la version du jeu connue. Sinon, elle est estimee d'apres l'heure du ciel (0,25 lever, 0,75 coucher).
#pragma once
#include "commun.hpp"
#include <windows.h>
#include <atomic>
#include <cstring>
#include <optional>
namespace boom::soleil {
inline constexpr DWORD VERSION=0x6AF783D4,TAILLE=184995840;    // GTA VI 1.0.2.1
inline constexpr size_t FONCTION=0x5339370,LUMIERE=0x8617F90;  // la petite fonction du jeu qui rend cette direction, et la direction elle-meme
inline std::atomic<const float*> ou{nullptr};inline std::atomic<int> etat{0}; // 0 pas cherche, 1 en cours, 2 trouve, 3 autre version

inline bool lisible(const void*p,size_t n){MEMORY_BASIC_INFORMATION m;return VirtualQuery(p,&m,sizeof m)&&m.State==MEM_COMMIT&&!(m.Protect&(PAGE_NOACCESS|PAGE_GUARD))&&m.Protect!=PAGE_EXECUTE&&(const char*)p+n<=(const char*)m.BaseAddress+m.RegionSize;}
// "base" est-elle l'image du jeu connue ? Rend l'adresse de la direction, ou nul.
inline const float*examiner(const uint8_t*b){if(!lisible(b,4096))return nullptr;auto*d=(const IMAGE_DOS_HEADER*)b;if(d->e_magic!=IMAGE_DOS_SIGNATURE||d->e_lfanew<=0||d->e_lfanew>3000)return nullptr;
 auto*n=(const IMAGE_NT_HEADERS*)(b+d->e_lfanew);if(n->Signature!=IMAGE_NT_SIGNATURE||n->FileHeader.TimeDateStamp!=VERSION||n->OptionalHeader.SizeOfImage!=TAILLE)return nullptr;
 // vmovaps xmm0,[direction] ; vmovaps [rcx],xmm0 ; ret
 const uint8_t*f=b+FONCTION;if(!lisible(f,13)||memcmp(f,"\xC5\xF8\x28\x05",4)||memcmp(f+8,"\xC5\xF8\x29\x01\xC3",5))return nullptr;int32_t e;memcpy(&e,f+4,4);
 const uint8_t*v=f+8+e;return v==b+LUMIERE&&lisible(v,16)?(const float*)v:nullptr;}
// Parcourt la memoire du programme, une fois, hors du fil du jeu.
inline void chercher(){etat=1;const float*r=nullptr;MEMORY_BASIC_INFORMATION m;const uint8_t*p=nullptr;
 while(!r&&VirtualQuery(p,&m,sizeof m)){if(m.State==MEM_COMMIT&&m.BaseAddress==m.AllocationBase)r=examiner((const uint8_t*)m.BaseAddress);auto*q=(const uint8_t*)m.BaseAddress+m.RegionSize;if(q<=p)break;p=q;}
 ou=r;etat=r?2:3;}
// Une direction lue n'est acceptee que si elle en est une ; elle pointe vers la lumiere, donc jamais nettement sous l'horizon.
inline std::optional<V> valider(V d){if(!bon(d)||std::abs(len(d)-1)>.05f)return std::nullopt;if(d.z<-.02f)d=d*-1;return d;}
inline std::optional<V> lire(){const float*p=ou;if(!p)return std::nullopt;return valider({p[0],p[1],p[2]});}

inline bool nuit(float heure){return heure<=.25f||heure>=.75f;}
// Repli : le soleil se leve a l'est (+x), passe au sud et se couche a l'ouest ; la nuit, la lune fait le meme chemin.
inline V estimer(float heure){float a=(heure-.25f)*6.2831853f;if(nuit(heure))a+=a<0?3.1415927f:-3.1415927f;V d{std::cos(a),-.35f,std::max(0.f,std::sin(a))};return d*(1/len(d));}

inline V entre(V a,V b,float x){return a+(b-a)*x;}
// Couleurs : blanche en haut du ciel, orangee pres de l'horizon ou l'air traverse est plus epais, froide sous la lune.
inline Ciel ciel_de(V d,bool lune){Ciel c;d.z=std::max(d.z,.07f);c.dir=d*(1/len(d));float x=std::clamp((c.dir.z-.05f)/.40f,0.f,1.f);x=x*x*(3-2*x);
 if(lune){c.soleil={.86f,.98f,1.20f};c.ciel={.50f,.70f,1.10f};}else{c.soleil=entre({1.40f,.87f,.52f},{1.18f,1.f,.80f},x);c.ciel=entre({.64f,.64f,.90f},{.55f,.72f,1.05f},x);}c.halo=1;return c;}
// Passage en douceur d'une lumiere a l'autre (nuage de temps qui saute, lever, coucher).
inline void suivre(Ciel&c,const Ciel&but,float dt){float k=1-std::exp(-dt*1.6f);V d=entre(c.dir,but.dir,k);float l=len(d);c.dir=l>.05f?d*(1/l):but.dir;if(c.dir.z<.07f)c.dir=ciel_de(c.dir,false).dir;
 c.soleil=entre(c.soleil,but.soleil,k);c.ciel=entre(c.ciel,but.ciel,k);c.halo+=(but.halo-c.halo)*k;}
}
