// Explosions du jeu (voitures, grenades, bidons...) : les reperer et leur donner un volume.
// Le jeu ne signale pas ses explosions aux mods : on lui demande "y a-t-il une explosion dans cette sphere ?"
// et on resserre la sphere jusqu'a trouver l'endroit. La logique ne depend que de cette question.
#pragma once
#include "commun.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <vector>
namespace boom::jeu {

// une explosion deja prise en compte : ignoree tant que le jeu la dit encore active
struct Connue{V pos;float depuis=0;};
// un volume : les explosions voisines partagent le meme (8 impacts au plus)
struct Foyer{uint64_t id=0;V pos;float age=0,fin=0;int n=0;std::array<V,NB_BOMBES> impact{};std::array<float,NB_BOMBES> quand{};std::array<uint8_t,NB_BOMBES> style{};bool air=false;float taille=1;};

inline constexpr float FIN=2.f,VOISINE=10.f;

// Cherche UNE explosion inconnue dans le cube (centre, demi-cote). "essais" limite le nombre de questions.
template<class Q> bool chercher(const Q&presente,V c,float demi,const std::vector<Connue>&connues,int&essais,V&trouve){
 float rayon=demi*1.733f;                       // la sphere qui couvre le cube
 if(rayon<=VOISINE+2)for(auto&k:connues)if(len(c-k.pos)<VOISINE)return false;
 if(--essais<0||!presente(c,rayon))return false;
 if(demi<=FIN){trouve=c;return true;}
 float d=demi*.5f;for(int i=0;i<8;i++){V e{c.x+(i&1?d:-d),c.y+(i&2?d:-d),c.z+(i&4?d:-d)};if(chercher(presente,e,d,connues,essais,trouve))return true;}
 return false;}

// La recherche s'arrete a deux metres pres : on resserre jusqu'a une vingtaine de centimetres, sinon l'altitude ne veut rien dire.
template<class Q> bool affiner(const Q&presente,V c,float demi,int&essais,V&trouve){
 if(--essais<0||!presente(c,demi*1.7321f))return false;if(demi<=.25f){trouve=c;return true;}
 float d=demi*.5f;for(int i=0;i<8;i++){V e{c.x+(i&1?d:-d),c.y+(i&2?d:-d),c.z+(i&4?d:-d)};if(affiner(presente,e,d,essais,trouve))return true;}
 return false;}

// Ce qui porte l'explosion : la surface autour du point, ou rien (poteau, panneau, facade, vehicule en vol).
// "surface(x, y)" : altitude de la premiere surface sous le point, NAN s'il n'y en a pas, INFINITY si le jeu ne repond pas.
struct Appui{bool air=false;float z=0,hauteur=0;}; // hauteur : au-dessus de ce qu'il y a dessous
template<class S> Appui appui_de(S surface,V p,float tol){
 float g[8],r[5];int inconnus=0;auto lire=[&](float x,float y){float z=surface(x,y);if(z==INFINITY){inconnus++;return NAN;}return z;};
 for(int i=0;i<8;i++){float a=.7854f*i;g[i]=lire(p.x+2.3f*std::cos(a),p.y+2.3f*std::sin(a));}
 for(int i=0;i<4;i++){float a=.7854f+1.5708f*i;r[i]=lire(p.x+.9f*std::cos(a),p.y+.9f*std::sin(a));}r[4]=lire(p.x,p.y);
 if(inconnus>6)return{false,p.z,0};
 std::vector<float> bons,tous;auto pres=[&](float z){return std::isfinite(z)&&std::abs(p.z-z)<=tol;};
 int large=0,serre=0,pentes=0;for(float z:g){if(std::isfinite(z))tous.push_back(z);if(pres(z)){large++;bons.push_back(z);}}for(float z:r){if(std::isfinite(z))tous.push_back(z);if(pres(z)){serre++;bons.push_back(z);}}
 // sur une pente, deux sondes opposees sont trop haute et trop basse, mais leur moyenne est juste
 for(int i=0;i<4;i++){float m=(g[i]+g[i+4])*.5f;if(pres(m)&&std::abs(g[i]-g[i+4])<5){pentes++;bons.push_back(m);}}
 auto milieu=[](std::vector<float>&v){std::sort(v.begin(),v.end());return v[v.size()/2];};
 if(!bons.empty()&&(pentes>=3||large>=4&&serre>=3)){float z=milieu(bons);return{false,z,p.z-z};} // au bord d'un toit, la moitie des sondes porte
 return{true,p.z,tous.empty()?99.f:p.z-milieu(tous)};}

// Taille d'une explosion d'apres ce que le jeu dit avoir explose (un bit par type d'explosion, vise::game::ExplosionTag).
// Plusieurs types a la fois (roquette sur une voiture) : le plus gros l'emporte.
inline float taille_de(uint64_t types){
 struct T{int type;float taille;};static constexpr T TABLE[]={
  {39,2.f},{17,1.8f},{6,1.6f},{7,1.6f},{56,1.4f},{45,1.3f},{26,1.f},{11,1.f},{22,1.f},{4,1.f},          // citerne, train, avion, pompe, helico, camion...
  {5,.85f},{61,.85f},{40,.8f},{43,.8f},{58,.7f},                                                          // voiture, obus
  {38,.6f},{1,.6f},{29,.6f},{54,.6f},{55,.65f},{25,.6f},{27,.6f},{31,.6f},                                // roquette, bombe collante, dynamite
  {35,.55f},{42,.55f},{57,.55f},{15,.55f},{36,.55f},{28,.5f},                                             // moto, moteur, bouteille
  {0,.45f},{44,.45f},{41,.4f},{2,.4f},{3,.4f},                                                            // grenade, bidon, molotov
  {12,.25f},{19,.25f},{32,.25f},{16,.25f},{46,.25f},{47,.25f},{48,.25f},{10,.25f},{63,.25f},{8,.25f},{52,.25f},{13,.25f},{14,.25f},{53,.25f},{21,.3f},{37,.25f}};
 if(std::popcount(types)>8)return .7f; // le jeu dit oui a tout : sa reponse ne renseigne pas
 float m=0;for(auto&t:TABLE)if(types>>t.type&1)m=std::max(m,t.taille);return m>0?m:.7f;}

// variante au hasard, jamais deux fois la meme de suite
inline uint8_t tirer_style(uint32_t&graine,int&precedent){graine^=graine<<13;graine^=graine>>17;graine^=graine<<5;
 int s=precedent<0?int(graine%NB_STYLES):(precedent+1+int(graine%(NB_STYLES-1)))%NB_STYLES;precedent=s;return uint8_t(s);}

// Ajoute une explosion : au volume voisin s'il est jeune et a de la place, sinon dans un nouveau.
inline bool ajouter(std::vector<Foyer>&foyers,V p,float duree,int maximum,float rayon,uint64_t&prochain,uint8_t style=0,bool air=false,float taille=1){
 for(auto&f:foyers)if(f.n<NB_BOMBES&&f.age<4&&f.air==air&&std::abs(f.taille-taille)<.3f&&len(p-f.pos)<(air?rayon*.5f:rayon)*taille&&(air||std::abs(p.z-f.pos.z)<1.6f)){f.impact[f.n]=p;f.quand[f.n]=f.age;f.style[f.n]=style;f.n++;f.fin=f.age+duree*std::clamp(taille,.5f,1.3f);return false;}
 if(int(foyers.size())>=maximum){size_t v=0;for(size_t i=1;i<foyers.size();i++)if(foyers[i].age>foyers[v].age)v=i;foyers.erase(foyers.begin()+v);}
 Foyer f;f.id=prochain++;f.pos=p;f.fin=duree*std::clamp(taille,.5f,1.3f);f.taille=taille;f.n=1;f.impact[0]=p;f.quand[0]=0;f.style[0]=style;f.air=air;foyers.push_back(f);return true;}

// ---- brasiers : ce qui brule pres du joueur, regroupe par volume de fumee
inline constexpr int PAR_BRASIER=4;
struct Flamme{uint64_t cle=0,cle_haut=0;V pos;float depuis=0;};                 // une entite en feu
struct Brasier{uint64_t id=0;V centre;float age=0,fin=1e9f;std::vector<Flamme> flammes;};

// "vues" : les entites en feu trouvees au dernier balayage, les plus proches d'abord.
inline void regrouper(std::vector<Brasier>&brasiers,const std::vector<Flamme>&vues,int maximum,uint64_t&prochain){
 auto meme=[](const Flamme&a,const Flamme&b){return a.cle==b.cle&&a.cle_haut==b.cle_haut;};
 std::vector<bool> prise(vues.size(),false);
 for(auto&b:brasiers){ // suivre les flammes connues tant qu'elles restent dans le volume
  std::erase_if(b.flammes,[&](Flamme&f){for(size_t i=0;i<vues.size();i++)if(!prise[i]&&meme(f,vues[i])){V d=vues[i].pos-b.centre;if(len(d)>6)return true;f.pos=vues[i].pos;prise[i]=true;return false;}return true;});}
 for(size_t i=0;i<vues.size();i++){if(prise[i])continue;Flamme f=vues[i];Brasier*hote=nullptr;
  for(auto&b:brasiers)if(int(b.flammes.size())<PAR_BRASIER&&len(f.pos-b.centre)<5){hote=&b;break;}
  if(!hote){if(int(brasiers.size())>=maximum)continue;Brasier b;b.id=prochain++;b.centre=f.pos+V{0,0,-.5f};brasiers.push_back(b);hote=&brasiers.back();}
  f.depuis=hote->age;hote->flammes.push_back(f);}
 for(auto&b:brasiers){if(b.flammes.empty()){if(b.fin>1e8f)b.fin=b.age+6;}else b.fin=1e9f;}}
}
