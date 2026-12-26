// Types communs au jeu et au rendu : vecteurs, reglages (.ini), explosion active.
#pragma once
#include <memory>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cctype>
#include <string>
#include <fstream>
#include <filesystem>
#include <unordered_map>
#include <algorithm>
#include <array>
#include <vector>
namespace boom {
// [REPRIS] de rendu.hpp
struct V{float x=0,y=0,z=0;};
inline V operator+(V a,V b){return{a.x+b.x,a.y+b.y,a.z+b.z};} inline V operator-(V a,V b){return{a.x-b.x,a.y-b.y,a.z-b.z};}
inline V operator*(V a,float s){return{a.x*s,a.y*s,a.z*s};} inline float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
inline float len(V a){return std::sqrt(dot(a,a));}
inline V cross(V a,V b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline bool bon(V a){return std::isfinite(a.x)&&std::isfinite(a.y)&&std::isfinite(a.z);}

struct Camera{V pos,droite,haut,avant;float px=1,py=1;float a=0,b=0;}; // z=a/(prof-b)
// ---- ce qui bouscule la fumee
inline constexpr int NB_OBSTACLES=12,NB_SOUFFLES=4;
enum GenreObstacle{VEHICULE=0,PERSONNE=1,HELICO=2};
struct Obstacle{V centre,droite{1,0,0},avant{0,1,0},vitesse;float demiLarg=.95f,demiLong=2.3f,demiHaut=.55f;int genre=VEHICULE;bool moi=false;}; // moi : le vehicule du joueur
struct Souffle{uint64_t id=0;V pos;float portee=15,vitesse=14,age=0;}; // onde d'une explosion ; age en secondes a la fin du pas
inline float souffle_part(const Souffle&s,float dt){const float D=.12f;return std::max(0.f,std::min(s.age,D)-std::max(s.age-dt,0.f))/D;} // part de l'onde recue pendant les dt dernieres secondes
enum TypeTir{FRAPPE=0,NUCLEAIRE=1,BRASIER=2,TIR=3}; // brasier : fumee continue sur ce qui brule
inline constexpr int NB_HASARD=6,NB_STYLES=11,GRENADE=6,COLLANTE=7,CAPOT=8,ACCIDENT=9,EAU=10; // les six premieres sont tirees au hasard, les autres ont leur cause
inline bool detonation(int style){return style<CAPOT||style==EAU;} // les autres ne poussent rien
inline constexpr int NB_BOMBES=8;
// lumiere du moment : direction vers sa source, couleur directe et couleur du ciel, eclat des bords a contre-jour (soleil.hpp)
struct Ciel{V dir{-.4f,-.3f,.85f},soleil{1.18f,1.f,.80f},ciel{.55f,.72f,1.05f};float halo=0;};
struct Relief; // relief.hpp
struct Tir{uint64_t id=0;V pos;float age=0;std::shared_ptr<const Relief> relief; // une explosion en cours, au sol, age en secondes de jeu
 int type=FRAPPE;float kt=20;
 int n=0;std::array<V,NB_BOMBES> impact{};std::array<float,NB_BOMBES> quand{};V dir{.7f,0,-.71f};
 float echelle=1,duree=0;std::array<uint8_t,NB_BOMBES> style{};bool air=false;
 std::array<V,NB_BOMBES> sens{};std::array<float,NB_BOMBES> force{},feu{};V teinte;float chauffe=0;bool flaque=false; /* brasier etale au sol : cocktail Molotov */bool eau=false; /* a la surface de l'eau */bool pneu=false;float sol=0; /* pneu eclate, hauteur du sol */ /* accident : sens[0] de l'obstacle vers la voiture, sens[1] vitesse restante, force[0] vitesse perdue (m/s), force[1] demi-largeur du contact, feu[0] part de terre */bool touche=false; /* arme a feu : tir.hpp */}; // air : explosion loin du sol // style : variante de chaque explosion // explosions du jeu : volume reduit, duree propre, pas de bombe qui tombe (dir nul) // frappe : impacts et trajectoire des bombes

// ---- lois d'echelle de l'explosion nucleaire (ordres de grandeur publics, Glasstone & Dolan), W en kilotonnes
struct Nuke{float feu=0,hauteur=0,chapeau=0,pied=0,poussiere=0,choc=0,chaleur=0;};
inline float nuke_feu_max(float W){return 70*std::pow(W,.4f);}             // rayon de la boule de feu (20 kt : 230 m)
inline float nuke_chapeau_max(float W){return 780*std::pow(W,.35f);}       // rayon final du chapeau (20 kt : 2,2 km)
inline float nuke_sommet(float W){return 6500*std::pow(W,.18f);}           // altitude finale du sommet (20 kt : 11 km)
inline float nuke_severe(float W){return 700*std::cbrt(W);}                // destructions lourdes (20 kt : 1,9 km)
inline float nuke_choc(float W,float t){return 340*t+1.5f*nuke_feu_max(W)*(1-std::exp(-2*t));}
inline float nuke_arrivee(float W,float d){float a=0,b=d/340+.01f;for(int i=0;i<30;i++){float m=(a+b)*.5f;(nuke_choc(W,m)<d?a:b)=m;}return b;}
inline Nuke nuke_etat(float W,float t){Nuke n;float Rf=nuke_feu_max(W),tf=.35f*std::pow(W,.4f),apres=std::max(0.f,t-1);
 n.feu=Rf*(1-std::exp(-4*(t+.03f)/std::max(.1f,tf)));
 float monte=1-std::exp(-apres/70),gonfle=1-std::exp(-apres/90),cap=nuke_chapeau_max(W);
 n.chapeau=n.feu+(cap-Rf)*gonfle;
 n.hauteur=n.feu*.7f+(nuke_sommet(W)-cap*.55f-Rf*.7f)*monte;
 n.pied=std::max(.4f*n.chapeau*std::clamp(std::pow(20/W,.25f),.45f,1.f),n.feu*.55f); // les gros champignons ont un pied plus fin
 n.choc=nuke_choc(W,t);
 n.poussiere=std::min(n.choc,n.feu+1.25f*nuke_severe(W)*(1-std::exp(-t/10)));
 float k=std::pow(W/20,.25f);
 n.chaleur=2.4f*std::exp(-t/(1.6f*k))+1.1f*std::exp(-t/(16*k));
 return n;}

// ---- souffle : portee et vitesse donnee aux objets selon la puissance (loi en racine cubique)
inline float souffle_portee(float base,float puissance){return base*std::cbrt(std::max(0.f,puissance));}
// vitesse (m/s) a la distance d : "force" a mi-portee environ, jusqu'a 3 fois plus pres du centre, 0 au bord
inline float souffle_vitesse(float d,float portee,float force){if(portee<=0||d>=portee)return 0;float x=d/portee;
 return force*std::min(3.f,.5f/std::max(x,.001f))*(1-x*x);}
struct Reglages{ // memes noms que dans airstrike.ini
 // commandes
 float RagdollStyle=0,SpinStrength=1,TrafficDensity=0,TrafficSeconds=60;
 float Sounds=1,SoundVolume=.8f,SoundDelay=1,GameSounds=0;
 float ThrowPeds=1,ThrowObjects=1,ThrowPlayer=1,MaxThrown=2000,NukeThrowRange=3000;
 float GameExplosions=1,GameRange=150,GameScale=.4f,StrikeScale=.7f,GameDuration=14,RemoveGameFx=1;
 float RandomEffects=1,SpecialEffects=1,Molotov=1,HoodPop=1,FireSmoke=1,FireRange=60,FireScale=.5f,RemoveFireFx=1;
 float Enabled=1,Key=0x76,MenuKey=0x72,CancelKey=0,Delay=3,Cooldown=15,DefaultType=0;
 // frappe aerienne
 float Bombs=6,BombSpacing=14,BombInterval=.2f,FallTime=1.4f;
 // explosion nucleaire
 float Yield=20,NukeDuration=360,NukeDamage=1,NukeCooldown=60;
 // explosion du jeu
 float Power=1,ExplosionRadius=18,ExplosionType=39,SecondaryType=26,SecondaryRings=2,CameraShake=1,
 ImpulseStrength=30,ImpulseRadius=35,GroundWait=4,MoveStreamingFocus=0;
 // fumee et feu
 float TireSmoke=1,DirtDust=1,TireAmount=1,DustAmount=1,RemoveTireFx=1,SmokeInteraction=1;
 float GunSmoke=1,GunAmount=1,RemoveGunFx=1;
 float JetVapor=1,JetVaporAmount=1;
 float TireBurst=1,RealSun=1,WaterBlast=1,CrashSmoke=1,CrashAmount=1,EngineSmoke=1,EngineAmount=1,RemoveEngineFx=1;
 float Volumetrics=1,SmokeDensity=1,DustDensity=1,PlumeScale=1,FireballRadius=9,PlumeDuration=35,SmokeHalfLife=22,
 ShockRadius=28,ShockSpeed=140,Buoyancy=1,Vorticity=1,WindX=2,WindY=.5f,FireBrightness=1,FlashPower=1,NukeFog=1,SmokeOpacity=1,SmokeBrightness=1,
 Resolution=.67f,PressureIterations=16,AfterDLSS=0,VramReserve=300,GpuBudget=5,DlssGuide=1,DlssJitter=1,Debug=0;
 Ciel ciel; // pas un reglage : mis a jour a chaque image
};

// Lecture tolerante (meme principe que lire_conf du depot) : cle = nombre ; commentaire apres ; ou #
inline Reglages lire_reglages(const std::filesystem::path&p){
 std::unordered_map<std::string,float> v;std::ifstream f(p);std::string l;
 while(std::getline(f,l)){auto c=l.find_first_of(";#");if(c!=l.npos)l.resize(c);auto q=l.find('=');if(q==l.npos)continue;auto k=l.substr(0,q);
  k.erase(std::remove_if(k.begin(),k.end(),[](unsigned char x){return std::isspace(x)||x>=0x80;}),k.end());
  auto s=l.substr(q+1);s.erase(std::remove_if(s.begin(),s.end(),[](unsigned char x){return std::isspace(x);}),s.end());if(s.empty())continue;
  // touches : F1..F24, une lettre, ou un code (0x76)
  if(k=="Key"||k=="CancelKey"||k=="MenuKey"){if((s[0]=='F'||s[0]=='f')&&s.size()>1){int n=std::atoi(s.c_str()+1);if(n>=1&&n<=24)v[k]=float(0x6F+n);continue;}
   if(s.size()==1&&std::isalpha((unsigned char)s[0])){v[k]=float(std::toupper((unsigned char)s[0]));continue;}}
  char*fin;float x=std::strtof(s.c_str(),&fin);if(fin!=s.c_str()&&std::isfinite(x))v[k]=x;}
 Reglages r;auto g=[&](const char*k,float&d,float lo,float hi){auto i=v.find(k);if(i!=v.end())d=std::clamp(i->second,lo,hi);};
#define G(x,lo,hi) g(#x,r.x,lo,hi)
 G(GameExplosions,0,1);G(GameRange,30,300);G(GameScale,.2f,1.5f);G(StrikeScale,.4f,1.5f);G(GameDuration,4,60);G(RemoveGameFx,0,2);
 G(RandomEffects,0,1);G(SpecialEffects,0,1);G(Molotov,0,1);G(HoodPop,0,1);G(DlssGuide,0,1);G(DlssJitter,0,1);G(FireSmoke,0,1);G(FireRange,15,150);G(FireScale,.3f,1);G(RemoveFireFx,0,2);
 G(Enabled,0,1);G(Key,0,255);G(MenuKey,0,255);G(CancelKey,0,255);G(DefaultType,0,1);
 G(Bombs,1,8);G(BombSpacing,6,14);G(BombInterval,.08f,1);G(FallTime,.4f,4);G(Yield,.1f,1000);G(NukeDuration,30,900);G(NukeDamage,0,1);G(NukeCooldown,5,900);G(Delay,0,60);G(Cooldown,2,600);
 G(Power,0,10);G(ExplosionRadius,0,60);G(ExplosionType,0,63);G(SecondaryType,0,63);G(SecondaryRings,0,3);G(CameraShake,0,5);
 G(ImpulseStrength,0,80);G(ImpulseRadius,0,80);G(Sounds,0,1);G(RagdollStyle,0,2);G(SpinStrength,0,3);G(TrafficDensity,0,1);G(TrafficSeconds,0,600);G(SoundVolume,0,1);G(SoundDelay,0,1);G(GameSounds,0,1);G(ThrowPeds,0,1);G(ThrowObjects,0,1);G(ThrowPlayer,0,1);G(MaxThrown,0,3000);G(NukeThrowRange,100,8000);G(GroundWait,0,30);G(MoveStreamingFocus,0,1);
 G(TireSmoke,0,1);G(DirtDust,0,1);G(TireAmount,.2f,3);G(DustAmount,.2f,3);G(SmokeInteraction,0,2);G(RemoveTireFx,0,2);G(GunSmoke,0,1);G(GunAmount,.2f,3);G(RemoveGunFx,0,2);G(JetVapor,0,1);G(TireBurst,0,1);G(RealSun,0,1);G(WaterBlast,0,1);G(CrashSmoke,0,1);G(CrashAmount,.2f,2);G(EngineSmoke,0,1);G(EngineAmount,.2f,2);G(RemoveEngineFx,0,1);G(JetVaporAmount,.2f,3);G(Volumetrics,0,1);G(SmokeDensity,0,4);G(DustDensity,0,4);G(PlumeScale,.4f,2.5f);G(FireballRadius,4,16);G(PlumeDuration,8,180);G(SmokeHalfLife,3,120);
 G(ShockRadius,10,45);G(ShockSpeed,20,340);G(Buoyancy,0,3);G(Vorticity,0,3);G(WindX,-10,10);G(WindY,-10,10);G(FireBrightness,0,8);G(FlashPower,0,4);G(NukeFog,0,3);G(SmokeOpacity,.1f,4);G(SmokeBrightness,.1f,4);
 G(Resolution,.25f,1);G(PressureIterations,4,60);G(AfterDLSS,0,1);G(VramReserve,100,3000);G(GpuBudget,0,30);G(Debug,0,1);
#undef G
 return r;}
// ce qui entoure la fumee a un instant donne
struct Monde{std::vector<Obstacle> obstacles;std::vector<Souffle> souffles;};
// les ondes des explosions en cours, pour bousculer la fumee des autres
inline std::vector<Souffle> souffles_de(const std::vector<Tir>&tirs,const Reglages&g){std::vector<Souffle> r;
 for(auto&t:tirs)if(t.type==FRAPPE&&detonation(t.style[0]))for(int i=0;i<t.n&&i<NB_BOMBES;i++){float a=t.age-t.quand[i],R=g.FireballRadius*t.echelle;if(a>=0&&a<.5f)r.push_back({t.id,t.impact[i],R*6,10+R*1.6f,a});}
 std::sort(r.begin(),r.end(),[](const Souffle&a,const Souffle&b){return a.age<b.age;});return r;}
}
