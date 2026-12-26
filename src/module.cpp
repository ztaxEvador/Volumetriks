// Volumetriks : explosions volumetriques, frappe aerienne ou explosion nucleaire au waypoint, menu F3. Greffon VISE (.asi).
//  - cote jeu (ce fichier) : touche / menu pause, waypoint, altitude, explosions natives, souffle
//  - cote image (dlss.hpp, rendu.hpp, boom.hlsl) : simulation et dessin dans l'appel DLSS
#include <algorithm>
#include <vise.hpp>
#include <vise_game.hpp>
#include "dlss.hpp"
#include "son.hpp"
#include "menu.hpp"
#include "pneus.hpp"
#include "tir.hpp"
#include "jeu.hpp"
#include "vague.hpp"
#include "accident.hpp"
#include "soleil.hpp"
#include "fluidite.hpp"
#include <deque>
#include <map>
#include <condition_variable>
#include <cstdarg>
using namespace boom;
namespace {
HMODULE moi_dll;std::filesystem::path dossier;vise::Host hote(nullptr);
vise_handle_t h_tick{},h_touche{},h_hud{},h_pause{};
std::atomic<bool> demande{false},annule{false};
std::atomic<int> touche{0x76},touche_menu{0x72},touche_annule{0};
// menu F3 : ecrit par le fil de la fenetre, lu par le jeu et l'affichage
std::atomic<bool> menu_ouvert{false};std::atomic<int> page{0},ligne_opt{0},ligne{0},ligne_atomik{0},type_tir{FRAPPE},bombes{6},puissance{2};
inline constexpr float KT[]={1,5,20,100,1000};inline constexpr int NB_KT=5;
std::atomic<float> kt_libre{0};                  // valeur "Yield" du .ini quand elle n'est pas dans la liste
// langue : -1 pas encore choisie, 0 francais, 1 anglais
std::atomic<int> langue{-1},choix_langue{0};std::atomic<bool> choix_ouvert{false},langue_changee{false};
std::atomic<double> t_menu{0},t_choix{0};
const char*T(const char*fr,const char*an){return langue==1?an:fr;}
Reglages conf;
std::mutex msg_mx;std::string msg;double msg_fin=0;bool msg_alerte=false;
}
namespace boom::dlss {
// Ouvrir et ecrire un fichier peut prendre plusieurs millisecondes (antivirus) : un fil a part s'en charge.
struct Plume{std::mutex m;std::condition_variable cv;std::deque<std::string> file;std::thread fil;bool fin=false,ouverte=false;
 void ecrire(std::deque<std::string>&l){static bool neuf=true;std::ofstream o(dossier/L"volumetriks.log",neuf?std::ios::trunc:std::ios::app);neuf=false;for(auto&x:l)o<<x;l.clear();}
 void demarrer(){fin=false;ouverte=true;fil=std::thread([this]{std::unique_lock g(m);for(;;){cv.wait(g,[&]{return fin||!file.empty();});std::deque<std::string> l;l.swap(file);bool f=fin;g.unlock();if(!l.empty())ecrire(l);if(f)return;g.lock();}});}
 void arreter(){{std::lock_guard g(m);fin=true;ouverte=false;}cv.notify_all();if(fil.joinable())fil.join();}
 void ajouter(std::string x){std::lock_guard g(m);if(ouverte){file.push_back(std::move(x));cv.notify_one();}else{std::deque<std::string> l{std::move(x)};ecrire(l);}}} plume;
void journal(const char*f,...){char b[1000];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);
 SYSTEMTIME t;GetLocalTime(&t);char h[32];snprintf(h,32,"%02d:%02d:%02d ",t.wHour,t.wMinute,t.wSecond);plume.ajouter(std::string(h)+b+"\n");
 if(hote)hote.log(VISE_LOG_INFO,std::string("[volumetriks] ")+b);}
}
namespace {
using boom::dlss::journal;using boom::dlss::secondes;
namespace nat=vise::natives;using Ent=vise::NativeHandle;
vise::Vec3 v3(V a){return{a.x,a.y,a.z};}V vv(vise::Vec3 a){return{a.x,a.y,a.z};}
void annonce(bool alerte,double duree,const char*f,...){char b[200];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);
 std::lock_guard g(msg_mx);msg=b;msg_alerte=alerte;msg_fin=secondes()+duree;}
vise::game::NativeInvoker inv(){return vise::game::NativeInvoker(hote);}
// [REPRIS] resolution par nom, comme dans module.cpp du depot
uint64_t nom(const char*n){static std::unordered_map<const char*,uint64_t> noms;auto i=noms.find(n);if(i!=noms.end())return i->second; // cle : adresse du texte constant, sans copie
 uint64_t h=0;const vise_host_api_v1*a=hote.get();
 if(a->resolve_native_name(a->ctx,{n,strlen(n)},&h)!=VISE_OK){h=0;journal("fonction du jeu introuvable : %s",n);}noms[n]=h;return h;}
template<class R,class...A> std::optional<R> appel(const char*n,const A&...a){uint64_t h=nom(n);if(!h)return std::nullopt;return inv().try_call<R>(h,a...);}
template<class...A> void fais(const char*n,const A&...a){if(uint64_t h=nom(n))inv().invoke_void(h,a...);}

struct Secondaire{V pos;float quand;};
// genre : 1 pieton, 2 vehicule, 3 objet. "essais" : images passees a attendre la chute ; "reste" : images ou la vitesse est maintenue
struct Pousse{Ent e;int genre;float quand;V dv;bool soi=false;int essais=0,reste=0;bool accepte=false;V cible{},rotation{},sens{};float vent=0;bool partie=false;}; // vent : secondes pendant lesquelles l'air qui suit le front continue de pousser
struct Frappe{uint64_t id=0;V pos;float attente=0,age=0;bool sautee=false,secousse=false;std::vector<Secondaire> secondaires;std::vector<Pousse> pousses;
 int type=FRAPPE;float kt=20;int nb=0,touchees=0;std::array<V,NB_BOMBES> impact{};std::array<float,NB_BOMBES> quand{};V axe{1,0,0};std::array<uint8_t,NB_BOMBES> style{};
 std::shared_ptr<vague::Vague> onde;float t_onde=0;int genre_onde=0,rang_onde=0,tours_onde=0,projetes=0,apres_onde=0,refus_onde=0;bool onde_finie=false;
 bool estime=false,eau=false;float t_sol=0;
 std::shared_ptr<boom::Relief> releve;std::shared_ptr<const boom::Relief> relief;float t_relief=0;int images_relief=0;double ms_relief=0;}; // releve : carte des hauteurs en cours de lecture          // altitude tiree de la carte, a corriger quand le terrain sera la   
std::vector<Frappe> frappes;uint64_t prochain=1;double t_conf=0;float horloge=0,dernier_tir=-1e9f,recharge=0;
// sons en attente : joues quand le bruit atteint le joueur
struct Bruit{float quand,volume;const char*nom;bool fin_sirene;};
float trafic_fin=0; // circulation reduite jusqu'a cet instant
std::vector<Bruit> bruits;
// explosions du jeu
std::vector<jeu::Brasier> brasiers;uint32_t graine=0x9E3779B9u;int style_precedent=-1;
std::vector<jeu::Connue> connues;std::vector<jeu::Foyer> foyers;float t_scan=0;bool par_types=false,types_verifies=false;
struct Effacer{V pos;float fin;float rayon=12;};std::vector<Effacer> a_effacer;
std::optional<std::pair<V,int>> temoin; // premiere explosion du mod : sert a verifier la question posee au jeu
void sonner(const char*nom,float volume,int tag=audio::EFFET){if(conf.Sounds<.5f)return;if(audio::jouer(nom,volume*conf.SoundVolume,tag))journal("son : %s",nom);}
float kt_choisi(){float libre=kt_libre;return libre>0?libre:KT[std::clamp(int(puissance),0,NB_KT-1)];}

// ---- interrupteurs du menu : -1 = comme dans le .ini, 0 = eteint, 1 = allume
std::array<std::atomic<int>,ecran::NB_OPTIONS> choix_opt;Reglages conf_ini;std::atomic<bool> opt_changees{false};
const char*NOM_OPT[ecran::NB_OPTIONS]={"explosions","feux","pneus","poussiere","projections","sons","secousse","flash","interaction","tirs","vapeur","moteur"};
std::array<float*,2> champs(Reglages&r,int i){switch(i){case 0:return{&r.GameExplosions,nullptr};case 1:return{&r.FireSmoke,nullptr};case 2:return{&r.TireSmoke,nullptr};case 3:return{&r.DirtDust,nullptr};
 case 4:return{&r.ThrowObjects,&r.ThrowPeds};case 5:return{&r.Sounds,nullptr};case 6:return{&r.CameraShake,nullptr};case 7:return{&r.FlashPower,nullptr};case 8:return{&r.SmokeInteraction,nullptr};case 9:return{&r.GunSmoke,nullptr};case 10:return{&r.JetVapor,nullptr};default:return{&r.EngineSmoke,&r.CrashSmoke};}}
void appliquer_options(){for(int i=0;i<ecran::NB_OPTIONS;i++){auto a=champs(conf,i),d=champs(conf_ini,i);int c=choix_opt[i];
  for(int k=0;k<2;k++)if(a[k])*a[k]=c<0?*d[k]:c?(*d[k]>0?*d[k]:1.f):0.f;}}
bool option_active(int i){Reglages r=conf;return *champs(r,i)[0]>(i<6?.5f:0.f);}
void lire_options(){for(auto&c:choix_opt)c=-1;std::ifstream f(dossier/L"volumetriks_options.txt");std::string n;int v;while(f>>n>>v)for(int i=0;i<ecran::NB_OPTIONS;i++)if(n==NOM_OPT[i])choix_opt[i]=v!=0;}
void basculer(int i){choix_opt[i]=option_active(i)?0:1;std::ofstream o(dossier/L"volumetriks_options.txt",std::ios::trunc);
 for(int k=0;k<ecran::NB_OPTIONS;k++)if(choix_opt[k]>=0)o<<NOM_OPT[k]<<" "<<choix_opt[k].load()<<"\n";opt_changees=true;appliquer_options();journal("menu : option \"%s\" %s",NOM_OPT[i],choix_opt[i]?"allumee":"coupee");}

void lire_conf(){static std::filesystem::file_time_type vu{};static bool prem=true;std::error_code e;auto p=dossier/L"volumetriks.ini";auto t=std::filesystem::last_write_time(p,e);
 if(!prem&&(e||t==vu))return;prem=false;if(!e)vu=t;conf=lire_reglages(p);conf_ini=conf;appliquer_options();touche=int(conf.Key);touche_menu=int(conf.MenuKey);touche_annule=int(conf.CancelKey);
 type_tir=int(conf.DefaultType+.5f);bombes=int(conf.Bombs);kt_libre=conf.Yield;for(int i=0;i<NB_KT;i++)if(std::abs(conf.Yield-KT[i])<.01f){puissance=i;kt_libre=0;}
 journal(e?"volumetriks.ini absent : reglages par defaut":"reglages lus");}

std::optional<V> joueur(){auto ped=appel<Ent>("PLAYER::PLAYER_PED_ID");if(!ped||!ped->valid())return std::nullopt;auto p=appel<vise::Vec3>("ENTITY::GET_ENTITY_COORDS",*ped,true);
 if(!p||!bon(vv(*p)))return std::nullopt;return vv(*p);}

void demander(){
 int type=type_tir;
 if(int(frappes.size())>=jeu::NB_FRAPPES){journal("refuse : deja %d explosion(s) en cours",(int)frappes.size());annonce(true,3,T("Volumetriks : %d explosion(s) déjà en cours","Volumetriks: %d explosion(s) already active"),(int)frappes.size());return;}
 if(type==NUCLEAIRE)for(auto&f:frappes)if(f.type==NUCLEAIRE){annonce(true,3,T("Volumetriks : un champignon nucléaire est déjà en cours","Volumetriks: a mushroom cloud is already active"));return;}
 if(horloge-dernier_tir<recharge){float r=recharge-(horloge-dernier_tir);annonce(true,2,T("Volumetriks : recharge, encore %.0f s","Volumetriks: reloading, %.0f s left"),std::ceil(r));return;}
 vise::game::World monde(inv());
 std::optional<vise::Vec3> w;if(monde.is_waypoint_active())w=monde.waypoint_coords();
 if(!w||!std::isfinite(w->x)||!std::isfinite(w->y)||(std::abs(w->x)<.01f&&std::abs(w->y)<.01f)){
  journal("aucun waypoint sur la carte : rien n'est declenche");annonce(true,5,T("Volumetriks : aucun waypoint. Placez-en un sur la carte.","Volumetriks: no waypoint. Set one on the map."));return;}
 Frappe f;f.id=prochain++;f.pos={w->x,w->y,0};f.type=type;f.kt=kt_choisi();f.nb=bombes;
 dernier_tir=horloge;recharge=type==NUCLEAIRE?conf.NukeCooldown:conf.Cooldown;frappes.push_back(f);
 journal("frappe %llu demandee en (%.1f, %.1f) : %s",(unsigned long long)f.id,w->x,w->y,type==NUCLEAIRE?"nucleaire":"frappe aerienne");
 sonner(type==NUCLEAIRE?"nuclear_siren.wav":"airraid_siren_2.wav",.45f,audio::SIRENE);}

// Altitude du sol : sonde depuis le haut ; l'eau l'emporte si elle est plus haute.
std::optional<float> sol(V p){vise::game::World monde(inv());std::optional<float> z=monde.get_ground_z({p.x,p.y,1500.f});
 float eau=0;auto ok=inv().try_call<bool>(nat::WATER::GET_WATER_HEIGHT_NO_WAVES,vise::Vec3{p.x,p.y,z.value_or(0)+2},&eau);
 if(ok&&*ok&&std::isfinite(eau)&&(!z||eau>*z))z=eau;if(z&&(!std::isfinite(*z)||*z<-500||*z>3000))return std::nullopt;return z;}

// Le point est-il pose sur l'eau (et non sur un pont, une digue ou une flaque) ? "z" vient de sol().
bool sur_l_eau(V p){float eau=0;auto ok=inv().try_call<bool>(nat::WATER::GET_WATER_HEIGHT_NO_WAVES,v3(p+V{0,0,2}),&eau);if(!ok||!*ok||!std::isfinite(eau)||std::abs(eau-p.z)>.3f)return false;
 vise::game::World monde(inv());auto r=monde.raycast(v3(p+V{0,0,1}),v3(p-V{0,0,.6f}),1|16);return !r||!r->hit;}

// Altitude d'un point lointain, d'apres la carte de hauteurs du jeu (disponible sans charger le terrain).
// "plancher" = le bas de la zone, "sommet" = le haut (toits, arbres, cretes). Jamais l'altitude du joueur.
float sol_carte(V p){vise::game::Pathfind carte(inv());float bas=carte.approx_floor_for_point(p.x,p.y),haut=carte.approx_height_for_point(p.x,p.y);
 float eau=0;V q{p.x,p.y,std::isfinite(bas)?bas+2:2};auto ok=inv().try_call<bool>(nat::WATER::GET_WATER_HEIGHT_NO_WAVES,v3(q),&eau);
 float mer=ok&&*ok&&std::isfinite(eau)?eau:0;
 float z=std::isfinite(bas)&&bas>-150&&bas<2000?std::max(bas,mer):mer;
 journal("altitude d'apres la carte : %.1f m (plancher %.1f, sommet %.1f, eau %.1f)",z,bas,haut,mer);return z;}

// Des que le terrain du waypoint est charge, l'altitude estimee est remplacee par la vraie.
void recaler(Frappe&f){if(!f.estime||f.age<f.t_sol)return;f.t_sol=f.age+1;
 auto z=sol(f.pos);if(!z)return;float ecart=*z-f.pos.z;f.pos.z=*z;for(int i=0;i<f.nb&&f.type==FRAPPE;i++)f.impact[i].z+=ecart;f.estime=false;
 if(f.relief&&f.relief->pret){auto n=std::make_shared<boom::Relief>(f.pos,f.kt);n->bas=f.relief->bas;n->haut=f.relief->haut;n->fait=n->NB;f.releve=n;}
 journal("terrain charge : altitude corrigee de %+.1f m",ecart);}

// Relief autour du point zero : lu dans la carte du jeu, un peu a chaque image, des la demande (la bombe met quelques secondes a arriver).
// Le calcul final se fait hors du fil du jeu. Repris si l'altitude du point zero est corrigee ensuite.
void relever(Frappe&f){if(f.type!=NUCLEAIRE||conf.Volumetrics<=.5f||f.relief&&!f.releve)return;
 if(!f.releve)f.releve=std::make_shared<boom::Relief>(f.pos,f.kt);auto&r=*f.releve;
 if(r.fait<boom::Relief::NB){vise::game::Pathfind carte(inv());double t0=boom::dlss::secondes(),t=t0;f.images_relief++;
  for(int lot=0;lot<16&&r.fait<boom::Relief::NB&&t-t0<.0006;lot++){for(int k=0;k<16&&r.fait<boom::Relief::NB;k++){int i=r.fait++;V p=r.point(i);r.bas[i]=carte.approx_floor_for_point(p.x,p.y);r.haut[i]=carte.approx_height_for_point(p.x,p.y);}t=boom::dlss::secondes();}
  f.ms_relief+=(t-t0)*1000;return;}
 if(!f.sautee)return; // l'altitude exacte du point zero n'est connue qu'a la detonation
 auto p=f.releve;f.releve=nullptr;f.relief=p;float z=f.pos.z,feu=boom::nuke_feu_max(f.kt);
 boom::hors_affichage([p,z,feu,n=f.images_relief,ms=f.ms_relief]{p->finir(z,feu);
  if(p->valide)journal("relief : %d points tous les %.0f m, lus en %.1f ms sur %d images ; terrain de %+.0f a %+.0f m autour du point zero",p->NB,p->pas,ms,n,p->mn,p->mx);else journal("relief : la carte des hauteurs ne repond pas ici, terrain suppose plat");});}

// [ADAPTE] de lister() : ramasser pietons (1), vehicules (2) ou objets (3) proches par ITEMSETS
struct Proche{Ent e;int genre;V pos{};};
// "debut" : reprend la ou le tour precedent s'est arrete, par lots, quand il y a beaucoup d'entites (0 : tout a ete vu).
void ramasser(std::vector<Proche>&r,int genre,V p,float rayon,int*debut=nullptr,int lot=1024){static const char*const conv[]={"","MISC::_GET_PED_FROM_INDEXED_ITEM","MISC::_GET_VEHICLE_FROM_INDEXED_ITEM","MISC::_GET_OBJECT_FROM_INDEXED_ITEM"};
 auto set=appel<int32_t>("ITEMSETS::CREATE_ITEMSET",true);if(!set)return;appel<int32_t>("ENTITY::_GET_ENTITIES_NEAR_POINT",v3(p),rayon,*set,genre);
 int n=appel<int32_t>("ITEMSETS::GET_ITEMSET_SIZE",*set).value_or(0),i=debut?*debut:0,fin=std::min(n,i+lot);if(debut)*debut=fin<n?fin:0;
 for(;i<fin;i++){auto it=appel<int32_t>("ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET",i,*set);if(!it)continue;auto e=appel<Ent>(conv[genre],*it);if(e&&e->valid())r.push_back({*e,genre});}
 fais("ITEMSETS::DESTROY_ITEMSET",*set);}
bool genre_voulu(int g){return !((g==1&&conf.ThrowPeds<.5f)||(g==3&&conf.ThrowObjects<.5f));}
std::vector<Proche> proches(V p,float rayon){std::vector<Proche> r;for(int g=1;g<=3;g++)if(genre_voulu(g))ramasser(r,g,p,rayon);return r;}
// Un seul recensement de ce qui entoure le joueur, partage par les feux et la fumee interactive, etale sur
// plusieurs images : un genre par image, puis trente positions par image.
struct Recensement{std::vector<Proche> liste,cours;V centre;int genre=0;size_t rang=0;float quand=0;uint32_t numero=0;
 void avancer(V moi,float rayon){
  if(genre==0){if(horloge<quand)return;quand=horloge+.45f;centre=moi;cours.clear();rang=0;genre=1;}
  if(genre<=3){ramasser(cours,genre++,centre,rayon);return;}
  for(int k=0;k<30&&rang<cours.size();k++,rang++){auto p=appel<vise::Vec3>("ENTITY::GET_ENTITY_COORDS",cours[rang].e,true);cours[rang].pos=p&&bon(vv(*p))?vv(*p):V{1e9f,0,0};}
  if(rang>=cours.size()){liste.swap(cours);numero++;genre=0;}}
 void vider(){*this={};}} autour;

static const char*const STYLES[NB_STYLES]={"classique","carburant","gerbe de terre","souffle rasant","grappe","champignon","grenade","bombe collante","capot","accident","gerbe d'eau"};
uint8_t style_au_hasard(){return conf.RandomEffects>.5f?jeu::tirer_style(graine,style_precedent):0;}
bool remplacer(){return conf.RemoveGameFx>1.5f||(conf.RemoveGameFx>.5f&&conf.Volumetrics>.5f&&boom::dlss::pret);}
void exploser(V p,int type,float puissance,bool son,float secousse){if(puissance<=0)return;
 if(conf.Sounds>.5f&&conf.GameSounds<.5f&&audio::pret())son=false;   // les sons du mod remplacent ceux du jeu
 connues.push_back({p,horloge});if(!types_verifies&&!temoin)temoin={p,type};
 vise::game::Fire feu(inv());feu.add_explosion(v3(p),static_cast<vise::game::ExplosionTag>(type),puissance,son,remplacer(),secousse);}

bool explosion_ici(int type,V c,float r){return inv().try_call<bool>(nat::FIRE::IS_EXPLOSION_IN_SPHERE,int32_t(type),v3(c),r).value_or(false);}
bool molotov=false,volatil=false; // le jeu signale un cocktail Molotov a portee
std::vector<int> actifs; // detonations en cours autour du joueur ; les recherches ne portent que sur elles
bool explosion_dans(V c,float r){for(int t:actifs)if(explosion_ici(t,c,r))return true;return false;}
// Quels types detonent en ce moment ? Une seule question quand rien ne se passe.
void types_actifs(V moi){actifs.clear();molotov=volatil=false;const float r=conf.GameRange*1.733f;if(!par_types&&!explosion_ici(-1,moi,r))return;
 for(int t:jeu::DETONATIONS)if(explosion_ici(t,moi,r))actifs.push_back(t);
 molotov=explosion_ici(2,moi,r);volatil=explosion_ici(3,moi,r);
 static uint64_t dits=0;static float quand=0;if(!actifs.empty()||horloge<quand)return;quand=horloge+2;
 for(int t=0;t<64;t++)if(!jeu::detone(t)&&t!=2&&t!=3&&!(dits>>t&1)&&explosion_ici(t,moi,r)){dits|=1ull<<t;journal("explosion de type %d (%s) : pas une vraie explosion, laissee au jeu",t,jeu::nom_anodin(t));}}

// ---- molotov : le feu du jeu reste (il brule et blesse), ses flammes sont remplacees par une flaque volumetrique
std::vector<jeu::Flaque> flaques;std::vector<jeu::Connue> connues_feu;
bool flaques_voulues(){return conf.Molotov>.5f&&conf.FireSmoke>.5f&&conf.Volumetrics>.5f;}
std::optional<int> feux_autour(V p,float r){auto n=appel<int32_t>("FIRE::GET_NUMBER_OF_FIRES_IN_RANGE",v3(p),r);if(!n||*n<0||*n>10000)return std::nullopt;return *n;}
void nouvelle_molotov(V moi){
 auto question=[](V c,float r){return molotov&&explosion_ici(2,c,r)||volatil&&explosion_ici(3,c,r);};
 std::erase_if(connues_feu,[&](const jeu::Connue&k){return horloge-k.depuis>1.5f&&(horloge-k.depuis>40||!question(k.pos,2.5f));});
 if(!molotov&&!volatil||!flaques_voulues())return;
 int essais=160;V p;if(!jeu::chercher(question,moi,std::min(conf.GameRange,60.f),connues_feu,essais,p,3.5f))return;
 {int reste=100;V q;if(jeu::affiner(question,p,3.5f,reste,q))p=q;}connues_feu.push_back({p,horloge});
 if(int(flaques.size())>=jeu::NB_FLAQUES){size_t v=0;for(size_t i=1;i<flaques.size();i++)if(flaques[i].age>flaques[v].age)v=i;if(flaques[v].age<4){journal("molotov : deja %d flaques recentes, feu du jeu garde",jeu::NB_FLAQUES);return;}flaques.erase(flaques.begin()+v);}
 float eau=0;auto ok=inv().try_call<bool>(nat::WATER::GET_WATER_HEIGHT_NO_WAVES,v3(p+V{0,0,2}),&eau);if(ok&&*ok&&std::isfinite(eau)&&eau>p.z+.2f)return;
 vise::game::World monde(inv());jeu::Flaque f;
 if(!jeu::etaler(f,p,uint32_t(prochain*7+1),[&](float x,float y)->float{auto r=monde.raycast({x,y,p.z+.7f},{x,y,p.z-2.5f},1|16);return !r||!r->hit?NAN:r->coords.z;})){journal("molotov en (%.1f, %.1f, %.1f) : pas de sol dessous, feu du jeu garde",p.x,p.y,p.z);return;}
 f.id=prochain++;journal("molotov en (%.1f, %.1f, %.1f) : flaque de feu volumetrique, %d foyers",f.pos.x,f.pos.y,f.pos.z,f.n);flaques.push_back(f);}
void bruler_flaques(float dt){
 if(!flaques_voulues()){flaques.clear();return;}
 bool retirer=conf.RemoveFireFx>1.5f||(conf.RemoveFireFx>.5f&&boom::dlss::pret);
 for(auto&f:flaques){f.age+=dt;if(f.n&&f.age>=f.t_feu){f.t_feu=f.age+.5f;auto n=feux_autour(f.pos,3.5f);int k=n.value_or(-1);
   if(k>0&&f.feux<=0)journal("molotov : le jeu compte %d feu(x) dans la flaque",k);if(k>0)f.feux=k;
   f.sans_feu=k>0?0:f.sans_feu+.5f;
   // le jeu dit quand ca s'eteint ; s'il ne compte jamais de feu ici, duree fixe
   if(f.feux>0?f.sans_feu>=1&&f.age>3||f.age>45:f.age>12){journal("molotov : eteinte apres %.0f s",f.age);f.n=0;f.fin=f.age+6;}}
  if(f.n&&retirer)fais("GRAPHICS::REMOVE_PARTICLE_FX_IN_RANGE",v3(f.pos),3.2f);}
 std::erase_if(flaques,[](const jeu::Flaque&f){return f.age>f.fin;});}

void reperer(){
 if(conf.GameExplosions<.5f&&!flaques_voulues())return;
 // le jeu accepte-t-il "tous types" ? On le verifie une fois sur une explosion dont on connait le type.
 if(temoin&&horloge>t_scan){auto[p,type]=*temoin;temoin.reset();bool tous=explosion_ici(-1,p,8),seul=explosion_ici(type,p,8);
  if(tous||seul){types_verifies=true;par_types=!tous;}journal("detection des explosions du jeu : tous types %s, type %d %s",tous?"oui":"non",type,seul?"oui":"non");}
 if(horloge<t_scan)return;t_scan=horloge+(par_types?.25f:.1f);
 auto moi=joueur();if(!moi)return;types_actifs(*moi);nouvelle_molotov(*moi);
 std::erase_if(connues,[](const jeu::Connue&k){return horloge-k.depuis>1.5f&&(horloge-k.depuis>30||!explosion_dans(k.pos,6));});
 // pendant une rafale : liste bornee, et moins de questions si chacune en coute 64
 if(connues.size()>96)connues.erase(connues.begin(),connues.end()-96);
 if(actifs.empty()||conf.GameExplosions<.5f)return;V p;static int tour=0;tour=(tour+3)&7;
 int essais=std::clamp(160+int(connues.size())*25,160,std::max(160,700/int(actifs.size()))); // beaucoup d'explosions connues a contourner
 auto question=[](V c,float r){return explosion_dans(c,r);};
 if(!jeu::chercher(question,*moi,conf.GameRange,connues,essais,p,jeu::VOISINE,tour))return;
 {int reste=120;V q;if(jeu::affiner(question,p,3.5f,reste,q))p=q;}
 connues.push_back({p,horloge});
 // ce qui a explose : le jeu est interroge type par type
 uint64_t types=0;for(int t:actifs)if(explosion_ici(t,p,5))types|=1ull<<t;
 bool eau_ici=false;float taille=jeu::taille_de(types);int propre=conf.SpecialEffects>.5f?jeu::style_propre(types):-1;uint8_t style=propre>=0?uint8_t(propre):style_au_hasard();
 // sur quoi : decor et objets fixes seulement (vehicules et pietons ne portent pas)
 vise::game::World monde(inv());jeu::Appui ap;const float tol=1.2f+.6f*taille;
 {auto h=monde.raycast(v3(p+V{0,0,.2f}),v3(p+V{0,0,3}),1|16);float haut=h&&h->hit?std::clamp(h->coords.z-.15f,p.z+.2f,p.z+3.f):p.z+3; // sous un plafond, partir de dessous
  ap=jeu::appui_de([&](float x,float y)->float{auto r=monde.raycast({x,y,haut},{x,y,p.z-25},1|16);return !r?INFINITY:r->hit?r->coords.z:NAN;},p,tol);
  // au-dessus de l'eau, ou dedans : l'effet part de la surface, sauf si un fond ou une route separe les deux (tunnel)
  float eau=0;auto ok=inv().try_call<bool>(nat::WATER::GET_WATER_HEIGHT_NO_WAVES,v3(p+V{0,0,2}),&eau);
  if(ok&&*ok&&std::isfinite(eau)&&eau>p.z-tol&&eau<p.z+15&&(ap.air||eau>ap.z)){auto r=monde.raycast({p.x,p.y,std::max(eau,p.z)+.1f},{p.x,p.y,std::min(eau,p.z)},1);if(!r||!r->hit){
    // assez d'eau pour une gerbe : sinon, le fond explose comme un sol
    if(conf.WaterBlast>.5f&&(ap.air||eau-ap.z>.35f)){eau_ici=true;float vague=0;auto v=inv().try_call<bool>(nat::WATER::GET_WATER_HEIGHT,v3(p+V{0,0,2}),&vague);if(v&&*v&&std::isfinite(vague)&&std::abs(vague-eau)<4)eau=vague;}
    ap={false,eau,p.z-eau};}}}
 // une voiture ou un bateau brule meme a flot ; le reste, ou ce qui a deja coule, souleve une colonne d'eau, plus faible si c'est profond
 if(eau_ici){float fond=-ap.hauteur;if(taille<.85f||fond>1.2f){style=EAU;taille=std::max(taille,.4f)*1.15f*std::clamp(1-(fond-4)/20,.35f,1.f);}else if(style==2)style=0;}
 const bool air=ap.air;const V lieu=p;if(!air)p.z=ap.z; // au sol, l'anneau de poussiere et la fumee partent de la surface
 if(air&&style==2)style=0; // pas de gerbe de terre loin du sol
 if(jeu::ajouter(foyers,p,conf.GameDuration,jeu::NB_FOYERS,20*conf.GameScale,prochain,style,air,taille)){foyers.back().eau=eau_ici;journal("explosion du jeu en (%.1f, %.1f, %.1f) : volume ajoute, variante %s%s, a %.1f m de ce qu'il y a dessous, taille %.2f (types %llx)",lieu.x,lieu.y,lieu.z,STYLES[style],air?", en l'air":eau_ici?", dans l'eau":", au sol",ap.hauteur,taille,(unsigned long long)types);}
 if(remplacer())a_effacer.push_back({p,horloge+1.5f});}

// Ce qui brule pres du joueur recoit une colonne de fumee volumetrique a la place de ses particules.
bool en_feu(const Proche&q){if(appel<bool>("FIRE::IS_ENTITY_ON_FIRE",q.e).value_or(false))return true;
 return q.genre==2&&appel<bool>("VEHICLE::IS_VEHICLE_ON_FIRE",q.e).value_or(false);}
// Sous l'eau : le jeu garde parfois un objet "en feu" apres qu'il a coule. La hauteur d'eau seule ne suffit pas (tunnels
// sous la mer) : l'objet doit aussi etre mouille.
bool noye(Ent e,V p){float n=appel<float>("ENTITY::GET_ENTITY_SUBMERGED_LEVEL",e).value_or(0);if(std::isfinite(n)&&n>=.6f&&n<=1.01f)return true;
 if(!appel<bool>("ENTITY::IS_ENTITY_IN_WATER",e).value_or(false))return false;float eau=0;auto ok=inv().try_call<bool>(nat::WATER::GET_WATER_HEIGHT_NO_WAVES,v3(p+V{0,0,2}),&eau);return ok&&*ok&&std::isfinite(eau)&&eau>p.z+.4f;}
std::optional<V> place(Ent e){auto p=appel<vise::Vec3>("ENTITY::GET_ENTITY_COORDS",e,true);if(!p||!bon(vv(*p)))return std::nullopt;return vv(*p);}
// ---- ce qui bouscule la fumee : vehicules, personnes, helicopteres. [REPRIS] gabarit() et mesure() du mod de drift
struct Gabarit{V lo{-.95f,-2.3f,-.6f},hi{.95f,2.3f,.8f};bool roues=true,helico=false;};
const Gabarit&gabarit(uint64_t modele){static std::unordered_map<uint64_t,Gabarit> m;auto i=m.find(modele);if(i!=m.end())return i->second;if(m.size()>400)m.clear();
 Gabarit g;vise::game::AlignedVec3 a,b;fais("MISC::GET_MODEL_DIMENSIONS",modele,&a,&b);V x=vv(a.to_vec3()),y=vv(b.to_vec3());if(bon(x)&&bon(y)&&y.x-x.x>.4f&&y.x-x.x<25&&y.y-x.y>1&&y.y-x.y<40){g.lo=x;g.hi=y;}
 g.helico=appel<bool>("VEHICLE::IS_THIS_MODEL_A_HELI",modele).value_or(false);
 if(g.helico||appel<bool>("VEHICLE::IS_THIS_MODEL_A_BOAT",modele).value_or(false)||appel<bool>("VEHICLE::IS_THIS_MODEL_A_TRAIN",modele).value_or(false))g.roues=false;return m[modele]=g;}
bool mesure(Ent e,int genre,Obstacle&v,Gabarit&g){auto p=appel<vise::Vec3>("ENTITY::GET_ENTITY_COORDS",e,true),f=appel<vise::Vec3>("ENTITY::GET_ENTITY_FORWARD_VECTOR",e),s=appel<vise::Vec3>("ENTITY::GET_ENTITY_SPEED_VECTOR",e,false);
 if(!p||!f||!s)return false;V a=vv(*p),b=vv(*f),c=vv(*s);if(!bon(a)||!bon(b)||!bon(c)||len(c)>150)return false;float l=std::sqrt(b.x*b.x+b.y*b.y);if(l<.25f){if(genre!=1)return false;b={0,1,0};l=1;}
 v.avant={b.x/l,b.y/l,0};v.droite={v.avant.y,-v.avant.x,0};v.vitesse=c;
 if(genre==1){v.genre=PERSONNE;v.demiLarg=.27f;v.demiLong=.24f;v.demiHaut=.9f;v.centre=a;return true;}
 g=gabarit(appel<uint64_t>("ENTITY::GET_ENTITY_MODEL",e).value_or(0));v.genre=VEHICULE;
 if(g.helico&&!appel<bool>("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS",e).value_or(true))v.genre=HELICO; // pose au sol, il ne souffle pas
 v.demiLarg=std::clamp((g.hi.x-g.lo.x)*.5f*.86f,.3f,1.6f);v.demiLong=std::clamp((g.hi.y-g.lo.y)*.5f*.95f,.6f,6.f);v.demiHaut=std::clamp((g.hi.z-g.lo.z)*.5f*.72f,.35f,1.8f);
 V m=(g.lo+g.hi)*.5f;v.centre=a+v.droite*m.x+v.avant*m.y+V{0,0,m.z};return true;}
Ent vehicule{};bool en_voiture=false;uint32_t vu_entourage=0;float fumee_pneus_fin=-1;std::vector<Proche> entourage;Monde monde_jeu;
boom::armes::Armes fusils;
// centres de toutes les fumees visibles : on ne regarde que ce qui passe pres d'elles
std::vector<V> centres_fumee(){std::vector<V> c;for(auto&f:foyers)c.push_back(f.pos);for(auto&b:brasiers)c.push_back(b.centre);for(auto&n:fusils.nuages)c.push_back(n.pos);for(auto&f:frappes)if(f.sautee&&f.type==FRAPPE)c.push_back(f.pos);return c;}
void observer(){
 monde_jeu.obstacles.clear();if(conf.SmokeInteraction<=0||conf.Volumetrics<.5f)return;
 auto fumees=centres_fumee();auto moi=joueur();if(!moi)return;if(horloge<fumee_pneus_fin)fumees.push_back(*moi);if(fumees.empty()){entourage.clear();vu_entourage=0;return;}
 if(autour.numero!=vu_entourage){vu_entourage=autour.numero;struct Q{float d;const Proche*p;};static std::vector<Q> tri;tri.clear();
  for(auto&q:autour.liste){if(q.genre==3)continue;float d=1e9f;for(auto&c:fumees)d=std::min(d,len(q.pos-c));if(d<45)tri.push_back({d,&q});}
  std::sort(tri.begin(),tri.end(),[](const Q&a,const Q&b){return a.d<b.d;});entourage.clear();
  for(auto&q:tri){if(entourage.size()>=18)break;if(q.p->genre==1&&appel<bool>("PED::IS_PED_IN_ANY_VEHICLE",q.p->e,false,false,false).value_or(false))continue;entourage.push_back(*q.p);}}
 for(auto&q:entourage){Obstacle o;Gabarit g;if(!mesure(q.e,q.genre,o,g))continue;o.moi=en_voiture&&q.e==vehicule;monde_jeu.obstacles.push_back(o);}
 static size_t dit=0;if(!dit&&!monde_jeu.obstacles.empty()){dit=1;int n[3]{};for(auto&o:monde_jeu.obstacles)n[o.genre]++;journal("fumee interactive : %d vehicule(s), %d personne(s), %d helicoptere(s) autour",n[0],n[1],n[2]);}}

// ---- nature du sol sous chaque roue : le jeu donne le materiau touche par un rayon
boom::sols::Carnet carnet;
std::optional<uint32_t> materiau(V p,Ent sauf){
 auto r=inv().try_call<int32_t>(nat::SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE,v3(p+V{0,0,.7f}),v3(p-V{0,0,1.1f}),int32_t(1),sauf,int32_t(4));
 if(!r||!*r)return std::nullopt;int32_t touche_=0;vise::game::AlignedVec3 c{},n{};alignas(16) std::array<uint32_t,4> m{};alignas(16) std::array<Ent,2> e{};
 auto s=inv().try_call<int32_t>(nat::SHAPETEST::GET_SHAPE_TEST_RESULT_INCLUDING_MATERIAL,*r,&touche_,&c,&n,m.data(),e.data());
 if(!s||*s!=2||!touche_)return std::nullopt;return m[0];}
// note une fois chaque materiau rencontre, avec le nom retrouve
void noter_materiau(uint32_t m,const char*quoi,const char*classe){static std::unordered_map<uint32_t,bool> dits;auto*n=carnet.nom(m);if(!n||dits.size()>300||dits[m])return;dits[m]=true;
 journal(n->empty()?"%s : materiau 0x%08X inconnu, traite comme %s":"%s : materiau 0x%08X = %s, traite comme %s",quoi,m,n->empty()?classe:n->c_str(),classe);}
V meuble_pos{};boom::sols::Sol meuble{};float meuble_t=-1e9f; // dernier sable reconnu : ou, quand
// connu : ce qu'on savait de cette roue, garde quand le jeu ne repond pas (sinon la plage passerait pour une route)
boom::sols::Sol sol_sous(V p,Ent v,const boom::sols::Sol&connu){auto m=materiau(p,v);static bool dit=false;if(!m){if(!dit){dit=true;journal("sol : le jeu ne donne pas de materiau ici, dernier sol connu garde (%s)",connu.nom);}return connu;}
 if(*m&&!carnet.connait(*m))return connu; // nom encore cherche
 auto s=carnet.sol(*m);
 // nom introuvable tout pres d'un sable reconnu : c'est du sable (la plage melange plusieurs materiaux). Sur le trace
 // d'une route ou d'une piste, seulement a moins de 25 m du dernier sol reconnu ; ailleurs, de proche en proche
 if(carnet.inconnu(*m)){float l=len(p-meuble_pos);if(horloge-meuble_t<60&&l<60){bool piste=inv().try_call<bool>(nat::PATH::IS_POINT_ON_ROAD,v3(p),v).value_or(false);if(!piste||l<25)s=meuble;if(!piste){meuble_pos=p;meuble_t=horloge;}}}
 else if(s.sable()){meuble=s;meuble_pos=p;meuble_t=horloge;}
 noter_materiau(*m,"sol",s.nom);return s;}

// ---- armes a feu : fumee au canon et poussiere des impacts
Ent arme_vue{};int os_canon=-1;bool lancee=false;std::vector<V> bouts;bool tirait=false;float t_tir=-1,puissance_arme=1;bool sans_balle=false;V bouche{};
struct Touche{V pos,normale;uint32_t materiau=0;Ent entite{};};
std::optional<Touche> balle(V de,V a,Ent sauf){
 auto r=inv().try_call<int32_t>(nat::SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE,v3(de),v3(a),int32_t(-1),sauf,int32_t(4));if(!r||!*r)return std::nullopt;
 int32_t t=0;vise::game::AlignedVec3 c{},n{};alignas(16) std::array<uint32_t,4> m{};alignas(16) std::array<Ent,2> e{};
 auto s=inv().try_call<int32_t>(nat::SHAPETEST::GET_SHAPE_TEST_RESULT_INCLUDING_MATERIAL,*r,&t,&c,&n,m.data(),e.data());if(!s||*s!=2||!t)return std::nullopt;
 Touche o{vv(c.to_vec3()),vv(n.to_vec3()),m[0],e[0]};if(!bon(o.pos)||!bon(o.normale)||len(o.normale)<.3f)return std::nullopt;o.normale=o.normale*(1/len(o.normale));return o;}
void changer_arme(Ent a,Ent ped){arme_vue=a;os_canon=-1;const char*trouve="aucun";
 for(const char*o:{"gun_muzzle","gun_vfx_muzzle","vfx_muzzle","gun_barrels","gun_flash","muzzle"}){int b=appel<int32_t>("ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME",a,int32_t(vise::game::joaat32(o))).value_or(-1);if(b>=0){os_canon=b;trouve=o;break;}}
 // la famille de l'arme regle la quantite de fumee
 alignas(16) std::array<uint32_t,4> h{};appel<bool>("WEAPON::GET_CURRENT_PED_WEAPON",ped,h.data(),int32_t(0),true);uint32_t f=h[0]?appel<uint32_t>("WEAPON::GET_WEAPONTYPE_GROUP",h[0]).value_or(0):0;
 struct F{const char*n;float p;};const char*fam="inconnue";puissance_arme=1;sans_balle=false;
 for(auto&g:{F{"group_pistol",.75f},F{"group_smg",.8f},F{"group_rifle",1},F{"group_mg",1.2f},F{"group_shotgun",1.6f},F{"group_sniper",1.5f},F{"group_heavy",1.8f},F{"group_launcher",1.8f},F{"group_thrown",0}})if(f==vise::game::joaat32(g.n)){puissance_arme=g.p;fam=g.n;sans_balle=g.p>1.7f;}
 // Les armes de GTA VI n'ont pas d'os au bout du canon sous les noms connus : on prend les extremites du modele, et on
 // garde a chaque tir celle qui pointe vers la cible. Le canon est dans le haut de l'arme.
 lancee=f==vise::game::joaat32("group_thrown");bouts.clear();V lo{},hi{};{vise::game::AlignedVec3 x,y;auto m=appel<uint64_t>("ENTITY::GET_ENTITY_MODEL",a).value_or(0);if(m)fais("MISC::GET_MODEL_DIMENSIONS",m,&x,&y);lo=vv(x.to_vec3());hi=vv(y.to_vec3());}
 V t=hi-lo;if(bon(lo)&&bon(hi)&&t.x>0&&t.y>0&&t.z>0&&std::max({t.x,t.y,t.z})>.08f&&std::max({t.x,t.y,t.z})<2.5f){V c=(lo+hi)*.5f;float h=lo.z+t.z*.8f;bouts={{hi.x,c.y,h},{lo.x,c.y,h},{c.x,hi.y,h},{c.x,lo.y,h}};}
 journal("arme : modele de %.2f x %.2f x %.2f m, canon %s",t.x,t.y,t.z,os_canon>=0?"donne par un os":bouts.empty()?"estime depuis la main":"calcule d'apres le modele");
 journal("arme : canon %s (os %d), famille %s (0x%08X, 0x%08X)",trouve,os_canon,fam,h[0],f);}
void effacer_la(V p,float rayon,float duree){for(auto&e:a_effacer)if(e.rayon==rayon&&len(e.pos-p)<rayon*.4f){e.fin=horloge+duree;return;}if(a_effacer.size()<24)a_effacer.push_back({p,horloge+duree,rayon});}
// GET_PED_LAST_WEAPON_IMPACT_COORD ne repond jamais dans cette version du jeu : la poussiere part du point vise, des
// l'image du tir. Pour les premiers tirs, on demande au jeu si une balle a bien touche la, et on le note au journal.
struct Controle{V p;int images=0;};std::vector<Controle> a_controler;int controles=0;
void controler_impacts(){for(size_t i=0;i<a_controler.size();){auto&c=a_controler[i];bool la=appel<bool>("MISC::HAS_BULLET_IMPACTED_IN_AREA",v3(c.p),1.f,false,false).value_or(false);
  if(!la&&++c.images<8){i++;continue;}
  if(la)journal("impact : le jeu confirme une balle a moins de 1 m du point calcule (%d image(s) apres le tir)",c.images);else journal("impact : balle non confirmee par le jeu pres du point calcule");a_controler.erase(a_controler.begin()+i);}}
std::optional<Touche> voiture_touchee; // derniere voiture atteinte par une balle : ses pneus sont regardes tout de suite
void poussiere_de(const Touche&t,float pu){
 if(t.entite.valid()&&appel<bool>("ENTITY::IS_ENTITY_A_PED",t.entite).value_or(false))return; // pas de poussiere sur quelqu'un
 boom::sols::Eclat e=carnet.eclat(t.materiau);if(t.entite.valid()&&appel<bool>("ENTITY::IS_ENTITY_A_VEHICLE",t.entite).value_or(false)){e=boom::sols::eclat_de("vehicle");voiture_touchee=t;}else if(t.materiau)noter_materiau(t.materiau,"impact",carnet.sol(t.materiau).nom);
 fusils.toucher(t.pos,t.normale,pu,e,prochain);}
// Effets d'origine des armes, remplaces par un effet qui n'existe pas (meme moyen que pour les pneus). Noms de GTA V :
// ceux que GTA VI ne connait pas sont sans effet. REMOVE_PARTICLE_FX_IN_RANGE, plus bas, complete.
const char*TIRS_VANILLA[]={"muz_pistol","muz_smg","muz_assault_rifle","muz_shotgun","muz_mg","muz_machine_gun","muz_minigun","muz_sniper","muz_rifle","muz_rpg","muz_pistol_silencer","muz_assault_rifle_silencer","muz_smoking_barrel","muz_smoking_barrel_shotgun","muz_smoking_barrel_rocket",
 "bul_dirt","bul_concrete","bul_brick","bul_stone","bul_tarmac","bul_gravel","bul_grass","bul_sand_loose","bul_sand_compact","bul_mud","bul_paving_slab","bul_plaster_dry","bul_metal","bul_carmetal","bul_metal_hollow","bul_wood_splinter","bul_leaves","bul_hay","bul_ceramic","bul_rubber_dust"};
bool tirs_vanilla=false;float t_tirs_vanilla=0;
void tirs_du_jeu(){bool enlever=conf.Volumetrics>.5f&&conf.GunSmoke>.5f&&(conf.RemoveGunFx>1.5f||conf.RemoveGunFx>.5f&&boom::dlss::pret);if(enlever==tirs_vanilla&&!(enlever&&horloge>t_tirs_vanilla))return;t_tirs_vanilla=horloge+20;
 for(auto n:TIRS_VANILLA){int32_t h=int32_t(vise::game::joaat32(n));fais("GRAPHICS::RESET_PARTICLE_FX_OVERRIDE",h);if(enlever)fais("GRAPHICS::SET_PARTICLE_FX_OVERRIDE",h,int32_t(vise::game::joaat32("volumetriks_aucun_effet")));}
 tirs_vanilla=enlever;}
// La bouffee du jeu aux impacts : reduite a presque rien avant le tir, elle ne se montre jamais. L'effacer apres coup la
// laissait clignoter une image ou deux. Ce reglage vaut pour toutes les balles : seulement quand le joueur a une arme en main
// (et trois secondes apres). Attendre qu'il vise ou tire laissait passer la premiere balle tiree sans viser.
bool impacts_reduits=false;
void reduire_impacts(bool oui){if(oui)fais("GRAPHICS::SET_PARTICLE_FX_BULLET_IMPACT_SCALE",.01f);else if(impacts_reduits)fais("GRAPHICS::SET_PARTICLE_FX_BULLET_IMPACT_SCALE",1.f);impacts_reduits=oui;}
Ent arme_tenue{};float t_arme=-1e9f;bool premiere_balle=true;
bool arme_en_main(){auto ped=appel<Ent>("PLAYER::PLAYER_PED_ID");if(ped&&ped->valid()){auto a=appel<Ent>("WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX",*ped,int32_t(0));bool la=a&&a->valid();
  if(la&&!(*a==arme_tenue)){arme_tenue=*a;premiere_balle=true;t_tirs_vanilla=0;} // nouvelle arme : ses effets viennent peut-etre d'etre charges, on les remplace de nouveau
  if(la||appel<bool>("WEAPON::IS_PED_ARMED",*ped,int32_t(6)).value_or(false))t_arme=horloge;}
 return horloge-t_arme<3;}
bool vise_ou_tire(){if(t_tir>=0&&horloge-t_tir<2)return true;auto j=appel<int32_t>("PLAYER::PLAYER_ID");return j&&appel<bool>("PLAYER::IS_PLAYER_FREE_AIMING",*j).value_or(false);}
void tirs_armes(float dt){
 bool armee=conf.Volumetrics>.5f&&conf.GunSmoke>.5f&&arme_en_main();tirs_du_jeu();reduire_impacts(tirs_vanilla&&(armee||vise_ou_tire()));controler_impacts();
 fusils.avancer(dt);if(conf.Volumetrics<.5f||conf.GunSmoke<.5f){std::erase_if(fusils.nuages,[](auto&n){return !n.pneu||conf.Volumetrics<.5f;});a_controler.clear();return;}
 auto ped=appel<Ent>("PLAYER::PLAYER_PED_ID");if(!ped||!ped->valid())return;bool tire=appel<bool>("PED::IS_PED_SHOOTING",*ped).value_or(false);
 bool suivre=fusils.canon()&&fusils.canon()->age-fusils.canon()->dernier<2.5f;if(!tire&&!suivre){tirait=false;return;}
 // une arme de poing, pas un coup de poing ni un lance-pierre : le jeu doit donner un objet arme
 auto a=appel<Ent>("WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX",*ped,int32_t(0));if(!a||!a->valid()){tirait=false;return;}if(!(*a==arme_vue))changer_arme(*a,*ped);if(lancee){tirait=false;return;} // une grenade ne fume pas dans la main
 auto cp=appel<vise::Vec3>("CAMERA::GET_FINAL_RENDERED_CAM_COORD"),cr=appel<vise::Vec3>("CAMERA::GET_FINAL_RENDERED_CAM_ROT",int32_t(2));if(!cp||!cr||!bon(vv(*cp))||!bon(vv(*cr)))return;
 V cam=vv(*cp),vise_=vv(vise::game::rot_rad_to_forward(*cr)); // GTA VI donne ses rotations de camera en radians
 std::optional<V> b;if(os_canon>=0)if(auto w=appel<vise::Vec3>("ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE",*a,os_canon);w&&bon(vv(*w)))b=vv(*w);
 auto corps=appel<vise::Vec3>("ENTITY::GET_ENTITY_COORDS",*ped,true);if(!corps||!bon(vv(*corps)))return;
 if(!b&&!bouts.empty())if(auto o=appel<vise::Vec3>("ENTITY::GET_ENTITY_COORDS",*a,true);o&&bon(vv(*o))){float mieux=.03f; // le bout le plus avance vers la cible
  for(auto&k:bouts)if(auto w=appel<vise::Vec3>("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS",*a,v3(k));w&&bon(vv(*w))){float d=dot(vv(*w)-vv(*o),vise_);if(d>mieux&&d<2.5f){mieux=d;b=vv(*w);}}}
 if(b&&len(*b-vv(*corps))>3)b.reset();if(!b){auto w=appel<vise::Vec3>("ENTITY::GET_ENTITY_COORDS",*a,true);if(w&&bon(vv(*w))&&len(vv(*w)-vv(*corps))<3)b=vv(*w)+vise_*.35f;else b=vv(*corps)+vise_*.7f+V{0,0,.5f};}
 bouche=*b;if(auto*c=fusils.canon())c->pos=bouche; // la fumee du canon chaud suit l'arme
 // le jeu dit "tire" pendant plusieurs images : un coup au front, puis au plus un tous les dixiemes de seconde
 bool coup=tire&&(!tirait&&horloge-t_tir>.045f||horloge-t_tir>.095f);tirait=tire;if(!coup)return;t_tir=horloge;
 float pu=puissance_arme*conf.GunAmount;const bool retirer=conf.RemoveGunFx>1.5f||conf.RemoveGunFx>.5f&&boom::dlss::pret;
 // la balle part vers le reticule : rayon de la camera, a partir de la hauteur du tireur
 V de=cam+vise_*std::max(0.f,dot(bouche-cam,vise_)-.2f);Ent sauf=en_voiture?vehicule:*ped;V sens=vise_;static uint32_t graine_tir=1;int plombs=puissance_arme==1.6f?3:1;
 if(!sans_balle)for(int i=0;i<plombs;i++){V d=vise_;if(plombs>1){graine_tir++;d=d+V{hasard(graine_tir,i,1)-.5f,hasard(graine_tir,i,2)-.5f,hasard(graine_tir,i,3)-.5f}*.05f;d=d*(1/len(d));}
  auto t=balle(de,de+d*120,sauf);{static int vus=0;if(!i&&vus<6){vus++;journal("tir : cap %.0f, pente %.0f degres, %s",std::atan2(-vise_.x,vise_.y)*57.3f,std::asin(std::clamp(vise_.z,-1.f,1.f))*57.3f,t?"impact trouve":"aucun impact a moins de 120 m");}}if(t&&!i){V k=t->pos-bouche;if(len(k)>.8f)sens=k*(1/len(k));}
  if(t&&retirer&&premiere_balle)effacer_la(t->pos,.9f,.4f); // par securite, juste apres un changement d'arme
  if(t){poussiere_de(*t,std::min(pu,1.6f)*(plombs>1?.6f:1.f));if(plombs==1&&controles<4&&len(t->pos-de)<60){controles++;a_controler.push_back({t->pos});}}}
 premiere_balle=false;fusils.tirer(bouche,sens,pu,prochain);if(retirer)effacer_la(bouche,1.f,.5f);
 static bool dit=false;if(!dit){dit=true;journal("premier tir : canon a %.2f m du personnage et %.2f m de la camera, %d volume(s)",len(bouche-vv(*corps)),len(bouche-cam),int(fusils.nuages.size()));}}

// ---- fumee de pneus et poussiere du vehicule du joueur
std::array<int,4> os{-1,-1,-1,-1};std::array<boom::sols::Sol,4> sols_roues{};V avant_prec{};float lacet=0,t_vanilla=0,en_l_air=0,pluie=0,t_meteo=0;bool pneus_vanilla=false,dans_eau=false;int roue_vue=0;
boom::pneus::Motrices motrices;std::map<uint32_t,boom::pneus::Motrices> motrices_de;uint32_t modele_v=0;std::array<bool,4> creves{};float t_creve=0;bool roue_milieu=false,creve_perdu=false; // motrices_de : retenu par modele
// Pneus eclates. (IS_VEHICLE_WHEEL_DESTROYED ne prend pas un numero de roue mais une adresse ou ecrire : l'appeler avec un numero fige le jeu.)
// Numeros du jeu : 0 et 1 devant, 2 et 3 au milieu, 4 et 5 derriere, 6 et 7 pour les deux-roues.
void etat_pneus(){if(horloge<t_creve)return;t_creve=horloge+.25f;std::array<bool,4> c{};bool moto=os[1]<0&&os[0]>=0;std::string l;
 for(int k=0;k<8;k++){bool e=appel<bool>("VEHICLE::IS_VEHICLE_TYRE_BURST",vehicule,int32_t(k),false).value_or(false);if(!e)continue;
  l+=" "+std::to_string(k);int r=k<2?k:k<4?(roue_milieu?-1:k):k<6?k-2:moto?(k-6)*2:-1;if(r>=0)c[r]=true;}
 if(moto){c[1]=c[0];c[3]=c[2];}bool perdu=l.empty()&&appel<bool>("VEHICLE::_IS_VEHICLE_ANY_TYRE_BURST",vehicule).value_or(false);
 if(c!=creves||perdu!=creve_perdu)journal("pneus eclates :%s -> avant %d %d, arriere %d %d",perdu?" quelque part, sans dire lequel":l.empty()?" aucun":l.c_str(),c[0],c[1],c[2],c[3]);creves=c;creve_perdu=perdu;}
// Presque a l'arret : quelles roues tournent ?
void roues_motrices(float vit,float dt){if(dt<=0)return;if(vit>1.2f||os[0]<0||os[2]<0){motrices.vider();return;}std::array<std::optional<V>,4> r;
 for(int i=0;i<4;i++)if(os[i]>=0)if(auto q=appel<vise::Vec3>("ENTITY::_GET_WORLD_ROTATION_OF_ENTITY_BONE",vehicule,os[i],false,int32_t(2)))r[i]=vv(*q);
 int av=motrices.etat;if(!motrices.voir(r)||!motrices.etat)return;if(modele_v)motrices_de[modele_v]=motrices;if(motrices.etat!=av){journal("roues motrices : %s",motrices.etat==1?"avant":motrices.etat==2?"arriere":"les quatre");}}
boom::pneus::Scene derniere;bool a_derniere=false;float dt_image=0;
const char*VANILLA[]={"wheel_burnout_hard","wheel_burnout_hard_bike","wheel_burnout_hard_open","wheel_burnout_hard_open_lrg","wheel_fric_generic_hard","wheel_fric_generic_hard_dusty",
 // variantes probables des memes noms : sans effet si le jeu ne les connait pas
 "wheel_fric_generic_hard_wet","wheel_fric_generic_soft","wheel_fric_generic_soft_dusty","wheel_fric_generic_loose","wheel_fric_hard","wheel_fric_hard_dusty","wheel_burnout_soft","wheel_burnout_generic_hard","wheel_burnout_hard_dusty","wheel_burnout_hard_wet"};
// remplace la fumee de pneus du jeu par un effet qui n'existe pas, tant que la notre fonctionne
void fumee_du_jeu(){bool enlever=conf.RemoveTireFx>1.5f||conf.TireSmoke>.5f&&conf.RemoveTireFx>.5f&&conf.Volumetrics>.5f&&boom::dlss::pret&&boom::dlss::etat_gomme==2; // jamais sans remplacante
 if(enlever==pneus_vanilla&&!(enlever&&horloge>t_vanilla))return;t_vanilla=horloge+4;
 for(auto n:VANILLA){int32_t h=int32_t(vise::game::joaat32(n));fais("GRAPHICS::RESET_PARTICLE_FX_OVERRIDE",h);if(enlever)fais("GRAPHICS::SET_PARTICLE_FX_OVERRIDE",h,int32_t(vise::game::joaat32("volumetriks_aucun_effet")));}
 pneus_vanilla=enlever;}
// ---- accidents : nuage au point touche, puis vapeur si le radiateur est creve
boom::accident::Detecteur chocs;boom::accident::Radiateur radiateur;bool vole=false; // un avion encaisse 9 g en virage : pas un accident
void accident(float dt,const Obstacle&m,const Gabarit&g,float sol,bool moteur_devant){
 bool pousse=false;for(auto&f:foyers)pousse|=detonation(f.style[0])&&f.age<.7f&&len(f.pos-m.centre)<22;for(auto&f:frappes)pousse|=f.sautee&&f.age<(f.type==NUCLEAIRE?30:4)&&len(f.pos-m.centre)<(f.type==NUCLEAIRE?6000:110);
 radiateur.avancer(dt);auto k=chocs.voir(dt,{m.centre,m.droite,m.avant,std::max(m.demiLarg,.3f),std::max(m.demiLong,.6f)},m.vitesse,pousse);if(!k||conf.CrashSmoke<.5f)return;
 if(moteur_devant||g.hi.y>1.5f)radiateur.choc(*k,moteur_devant);
 // sur la terre, le choc souleve la terre ; sur la route, de la poudre grise et peu de poussiere
 int r=k->cote>=0?0:2;float terre=std::clamp(std::max(sols_roues[r].terre,sols_roues[r+1].terre),0.f,1.f);V t=V{.35f,.345f,.34f}*(1-terre*.6f)+V{.27f,.21f,.15f}*(terre*.6f);
 V p=k->ou;p.z=sol;float taille=std::clamp(.20f+.010f*k->force,.24f,.36f)*conf.CrashAmount/conf.GameScale*.4f;jeu::ajouter(foyers,p,16,jeu::NB_FOYERS,0,prochain,ACCIDENT,false,taille);auto&f=foyers.back();f.fin=7;f.rebond=k->sens;f.choc=k->force*std::sqrt(conf.CrashAmount);f.vitesse=m.vitesse;f.largeur=k->cote?std::clamp(m.demiLarg*.85f,.25f,1.1f):std::clamp(m.demiLong*.35f,.3f,.9f);f.poudre=terre;f.teinte=t;fumee_pneus_fin=std::max(fumee_pneus_fin,horloge+20);
 static int dits=0;if(dits++<60)journal("accident : %.0f km/h perdus, touche %s, sol %s, radiateur %.0f %%",k->force*3.6f,k->cote>0?"devant":k->cote<0?"derriere":"sur le flanc",sols_roues[r].nom,radiateur.debit()*100);}
// ---- moteur abime : d'ou sort la fumee, et combien
int os_moteur=-1;const char*nom_moteur="";float t_moteur=0,t_capot=0,sante_dite=9,mort_depuis=-1;std::optional<float> haut_capot;boom::pneus::Panne en_panne;
std::vector<Ent> autres_voitures;size_t rang_voiture=0;uint32_t voitures_vues=0;std::optional<std::pair<Ent,float>> trouvee;
float sante_moteur(Ent e){float h=appel<float>("VEHICLE::GET_VEHICLE_ENGINE_HEALTH",e).value_or(1);return std::isfinite(h)?h:1;}
bool fume_moteur(){return (conf.EngineSmoke>.5f||conf.CrashSmoke>.5f)&&conf.Volumetrics>.5f;}
bool moteur_interdit=false; // en feu ou sous l'eau
void nouveau_moteur(){vole=appel<bool>("VEHICLE::IS_THIS_MODEL_A_PLANE",appel<uint64_t>("ENTITY::GET_ENTITY_MODEL",vehicule).value_or(0)).value_or(false);os_moteur=-1;nom_moteur="aucun";for(const char*o:{"engine","overheat","overheat_2"}){int b=appel<int32_t>("ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME",vehicule,int32_t(vise::game::joaat32(o))).value_or(-1);if(b>=0){os_moteur=b;nom_moteur=o;break;}}
 chocs.vider();radiateur.vider();t_moteur=t_capot=0;haut_capot.reset();en_panne={};sante_dite=9;mort_depuis=-1;}
void moteur(boom::pneus::Scene&s,const Gabarit&g,V base){if(!fume_moteur())return;const Obstacle&m=s.moi;V p=base+m.avant*(g.hi.y*.62f)+V{0,0,(g.lo.z+g.hi.z)*.5f+.1f};
 if(os_moteur>=0)if(auto w=appel<vise::Vec3>("ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE",vehicule,os_moteur);w&&bon(vv(*w))&&len(vv(*w)-m.centre)<8)p=vv(*w);
 if(horloge>=t_moteur){t_moteur=horloge+.25f;float h=sante_moteur(vehicule);en_panne=conf.EngineSmoke>.5f?boom::pneus::panne(h):boom::pneus::Panne{};moteur_interdit=false;
  if(en_panne.debit>0||radiateur.part>0){if(h<=0){if(mort_depuis<0)mort_depuis=horloge;}else mort_depuis=-1;
   if(mort_depuis>=0)en_panne.debit*=std::clamp(1-(horloge-mort_depuis-60)/30,0.f,1.f); // une epave finit par refroidir
   if((conf.FireSmoke>.5f&&en_feu({vehicule,2})||noye(vehicule,p))){en_panne.debit=0;moteur_interdit=true;}} // en feu, la colonne du feu suffit ; sous l'eau, rien
  if(std::abs(h-sante_dite)>.08f){sante_dite=h;journal("moteur : sante %.2f, fumee %.0f %%, noirceur %.0f %%, sortie %s",h,en_panne.debit*100,en_panne.suie*100,nom_moteur);}}
 const float debit=moteur_interdit?0:std::max(en_panne.debit,radiateur.debit());if(debit<=0)return;
 if(horloge>=t_capot){t_capot=horloge+3;auto t=balle(p+V{0,0,2.5f},p-V{0,0,.5f},Ent{});if(t&&t->entite==vehicule){bool prem=!haut_capot;haut_capot=std::clamp(t->pos.z-p.z,-.3f,1.3f);if(prem)journal("moteur : capot a %.2f m au-dessus de %s",*haut_capot,nom_moteur);}}
 s.ou_moteur=p+V{0,0,haut_capot.value_or(.25f)+.04f};s.capot=s.ou_moteur.z-.08f;s.sens=dot(p-m.centre,m.avant)>=-.15f?1.f:-1.f;s.large=std::clamp(m.demiLarg*.58f,.08f,.75f);s.moteur=debit*conf.EngineAmount;s.suie=en_panne.suie;fumee_pneus_fin=std::max(fumee_pneus_fin,horloge+20);
 if(conf.RemoveEngineFx>.5f&&boom::dlss::etat_gomme==2)for(int k=0;k<(len(m.vitesse)>6?3:1);k++)fais("GRAPHICS::REMOVE_PARTICLE_FX_IN_RANGE",v3(s.ou_moteur-m.vitesse*(dt_image*k)),1.3f);}
// A pied : la voiture qu'on vient de quitter, sinon la plus proche dont le moteur fume. Quelques-unes sont examinees par image.
std::optional<Ent> voiture_en_panne(V moi){if(!fume_moteur())return std::nullopt;
 if(vehicule.valid()){auto p=place(vehicule);if(p&&len(*p-moi)<60&&appel<bool>("ENTITY::DOES_ENTITY_EXIST",vehicule).value_or(false)&&(radiateur.part>0||conf.EngineSmoke>.5f&&boom::pneus::panne(sante_moteur(vehicule)).debit>0))return vehicule;}
 if(a_derniere&&horloge<fumee_pneus_fin)return std::nullopt; // la fumee deja en l'air finit d'abord
 if(rang_voiture>=autres_voitures.size()){if(trouvee){auto e=trouvee->first;trouvee.reset();return e;}if(voitures_vues==autour.numero)return std::nullopt;voitures_vues=autour.numero;autres_voitures.clear();rang_voiture=0;for(auto&q:autour.liste)if(q.genre==2&&len(q.pos-moi)<40)autres_voitures.push_back(q.e);}
 for(int k=0;k<4&&rang_voiture<autres_voitures.size();k++){Ent e=autres_voitures[rang_voiture++];if(boom::pneus::panne(sante_moteur(e)).debit<=0)continue;auto p=place(e);if(!p)continue;float d=len(*p-moi);if(!trouvee||d<trouvee->second)trouvee={e,d};}
 return std::nullopt;}
void pneus(float dt){dt_image=dt;
 fumee_du_jeu();en_voiture=false;boom::pneus::Scene s;s.dt=dt;bool ok=false;
 if(conf.Volumetrics<.5f||(conf.TireSmoke<.5f&&conf.DirtDust<.5f&&conf.EngineSmoke<.5f&&conf.CrashSmoke<.5f)){std::lock_guard g(boom::dlss::partage.mx);boom::dlss::partage.nb=0;a_derniere=false;return;}
 auto ped=appel<Ent>("PLAYER::PLAYER_PED_ID");std::optional<Ent> v;
 if(ped&&ped->valid()&&appel<bool>("PED::IS_PED_IN_ANY_VEHICLE",*ped,false,false,false).value_or(false))v=appel<Ent>("PED::GET_VEHICLE_PED_IS_USING",*ped,false);
 bool conduit=v&&v->valid();if(!conduit&&ped&&ped->valid()&&fume_moteur())if(auto moi=place(*ped))v=voiture_en_panne(*moi);
 Gabarit g;
 if(v&&v->valid()){
  if(!(*v==vehicule)){vehicule=*v;sols_roues={};avant_prec={};lacet=0;en_l_air=0;const char*o[]={"wheel_lf","wheel_rf","wheel_lr","wheel_rr"};
   for(int i=0;i<4;i++)os[i]=appel<int32_t>("ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME",vehicule,int32_t(vise::game::joaat32(o[i]))).value_or(-1);journal("vehicule : roues %d %d %d %d",os[0],os[1],os[2],os[3]);
   roue_milieu=appel<int32_t>("ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME",vehicule,int32_t(vise::game::joaat32("wheel_lm1"))).value_or(-1)>=0;creves={};creve_perdu=false;t_creve=0;
   modele_v=appel<uint32_t>("ENTITY::GET_ENTITY_MODEL",vehicule).value_or(0);bool dg=motrices.degres;motrices={};motrices.degres=dg;if(auto q=motrices_de.find(modele_v);q!=motrices_de.end()){motrices=q->second;motrices.vider();}nouveau_moteur();}
  en_voiture=conduit;ok=mesure(vehicule,2,s.moi,g)&&g.roues;}
 if(ok){Obstacle&m=s.moi;V base=m.centre-V{0,0,(g.hi.z+g.lo.z)*.5f};float bas=base.z+g.lo.z;bool reel=false;std::array<bool,4> double_{};
  for(int i=0;i<4;i++){int b=os[i];if(b<0&&i%2){b=os[i-1];double_[i]=b>=0;} // deux-roues : une seule roue par essieu
   std::optional<vise::Vec3> w;if(b>=0)w=appel<vise::Vec3>("ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE",vehicule,b);
   if(w&&bon(vv(*w))&&len(vv(*w)-m.centre)<12){s.roue[i]=vv(*w);reel|=i>1;}else{s.roue[i]=base+m.droite*((i%2?1:-1)*(m.demiLarg-.08f))+m.avant*((i<2?g.hi.y:g.lo.y)*.62f);s.roue[i].z=bas+.33f;}}
  s.sol=reel?std::min(s.roue[2].z,s.roue[3].z)-.33f:bas;for(auto&q:s.roue)q.z=std::max(q.z-.33f,s.sol-.1f)+.22f;
  if(dt>0&&len(avant_prec)>.5f)lacet+=(std::clamp(cross(avant_prec,m.avant).z/dt,-5.f,5.f)-lacet)*std::min(1.f,dt*15);avant_prec=m.avant;
  boom::pneus::Etat e;e.centre=m.centre;e.avant=m.avant;e.vitesse=m.vitesse;e.roue=s.roue;e.lacet=lacet;e.burnout=appel<bool>("VEHICLE::IS_VEHICLE_IN_BURNOUT",vehicule).value_or(false);
  roues_motrices(len(m.vitesse),dt);etat_pneus();e.creve=creves;
  e.motrices=motrices.etat?motrices.etat:motrices.a[0]&&motrices.a[2]&&(motrices.n<5&&motrices.somme[0]+motrices.somme[1]>.3f)?0:2; // le temps de voir (moins de 0,2 s), rien ne fume
  en_l_air=appel<bool>("VEHICLE::IS_VEHICLE_ON_ALL_WHEELS",vehicule).value_or(true)?0:en_l_air+dt;e.air=en_l_air;
  // une roue sondee par image : chacune l'est toutes les quatre images
  if(len(m.vitesse)>1||e.burnout){roue_vue=(roue_vue+1)%4;sols_roues[roue_vue]=sol_sous(s.roue[roue_vue]+V{0,0,.11f},vehicule,sols_roues[roue_vue]);}
  {float a=0,b=0;for(auto&q:sols_roues){a+=q.sable()?q.terre:0;b+=q.terre;}s.sable=b>0?a/b:0;}
  if(horloge>t_meteo){t_meteo=horloge+.5f;pluie=appel<float>("MISC::GET_RAIN_LEVEL").value_or(0);if(!std::isfinite(pluie))pluie=0;
   float eau=0;auto o=inv().try_call<bool>(nat::WATER::GET_WATER_HEIGHT_NO_WAVES,v3(m.centre),&eau);dans_eau=o&&*o&&std::isfinite(eau)&&eau>s.sol+.05f;}
  e.sol=sols_roues;e.pluie=pluie;auto sortie=conduit?boom::pneus::emettre(e):boom::pneus::Sortie{};{bool devant=true;if(os_moteur>=0)if(auto w=appel<vise::Vec3>("ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE",vehicule,os_moteur);w&&bon(vv(*w)))devant=dot(vv(*w)-m.centre,m.avant)>=-.15f;if(conduit&&!vole)accident(dt,m,g,s.sol,devant);else{chocs.vider();radiateur.avancer(dt);}}moteur(s,g,base);
  // quel que soit leur nom, les particules du jeu sont retirees autour de chaque roue et juste derriere, a chaque image
  if(pneus_vanilla&&!dans_eau&&(len(m.vitesse)>1||e.burnout))for(int i=0;i<4;i++)if(!double_[i])for(int k=0;k<(len(m.vitesse)>6?3:1);k++)fais("GRAPHICS::REMOVE_PARTICLE_FX_IN_RANGE",v3(s.roue[i]-m.vitesse*(dt*k)+V{0,0,.15f}),1.1f);
  if(!dans_eau)for(int i=0;i<4;i++)if(!double_[i]){if(conf.TireSmoke>.5f)s.glisse[i]=sortie.glisse[i];if(conf.DirtDust>.5f)s.terre[i]=sortie.terre[i]*conf.DustAmount;}
  s.nature=sortie.nature;if(!dans_eau)for(int i=0;i<4;i++)if(!double_[i])s.jets[i]=boom::pneus::dur(sortie.nature[i])?(conf.TireSmoke>.5f?sortie.jets[i]:0):(conf.DirtDust>.5f?sortie.jets[i]*std::min(conf.DustAmount,1.5f):0);
  float total=0;for(int i=0;i<4;i++)total+=s.glisse[i]+s.terre[i]+s.jets[i];if(total>.02f){fumee_pneus_fin=horloge+20;static float prochain_bilan=0;if(horloge>prochain_bilan){prochain_bilan=horloge+10;
   journal("pneus : gomme avant %.2f %.2f arriere %.2f %.2f, poussiere %.2f %.2f %.2f %.2f, sable %.0f %%, sols %s %s %s %s",s.glisse[0],s.glisse[1],s.glisse[2],s.glisse[3],s.terre[0],s.terre[1],s.terre[2],s.terre[3],s.sable*100,sols_roues[0].nom,sols_roues[1].nom,sols_roues[2].nom,sols_roues[3].nom);}}
  s.valide=true;derniere=s;a_derniere=true;}
 else if(a_derniere){s=derniere;s.dt=dt;s.glisse={};s.terre={};s.jets={};s.moteur=0;s.moi.vitesse={};s.autres.clear();if(horloge>fumee_pneus_fin)a_derniere=false;}
 else return;
 // les autres voitures qui derapent
 if(pneus_vanilla)for(auto&o:monde_jeu.obstacles)if(!o.moi&&o.genre==VEHICULE&&std::abs(dot(o.vitesse,o.droite))>1.5f)for(int i=0;i<4;i++)fais("GRAPHICS::REMOVE_PARTICLE_FX_IN_RANGE",v3(o.centre+o.droite*(i%2?o.demiLarg:-o.demiLarg)+o.avant*((i<2?.65f:-.65f)*o.demiLong)-V{0,0,o.demiHaut}),1.1f);
 for(auto&o:monde_jeu.obstacles)if(!o.moi&&!(ok&&o.genre!=PERSONNE&&len(o.centre-s.moi.centre)<.5f))s.autres.push_back(o);
 boom::dlss::Paquet p;p.s=std::move(s);auto cam=appel<vise::Vec3>("CAMERA::GET_FINAL_RENDERED_CAM_COORD");p.cam=cam?vv(*cam):V{};
 auto&pa=boom::dlss::partage;std::lock_guard k(pa.mx);p.n=++pa.nb;pa.hist[pa.nb%16]=std::move(p);}

// ---- condensation de l'avion de chasse du joueur : le P-996 LAZER est le seul du jeu
inline constexpr uint64_t CHASSEUR=vise::game::model_hash64("lazer");static_assert(CHASSEUR==0x6C0088BE0B1440A1ull);
boom::vapeur::Vol vol;boom::vapeur::Aile aile;Ent avion_vu{};bool est_avion=false;std::unordered_map<uint64_t,boom::vapeur::Aile> ailes;
uint64_t modele_avion=0;int sonde_aile=-1;std::vector<std::pair<float,float>> touches_aile[2];float g_max=0,force_max=0,v_max=0,t_vol=0;V vol_pos,vol_vit;std::array<V,3> vol_axes{V{1,0,0},V{0,1,0},V{0,0,1}};
// La forme de l'aile, une fois par modele : deux rangees de sondes verticales, quatre sondes par image.
inline constexpr int SONDES=30;inline constexpr float A_EMPLANTURE=.40f,A_BOUT=.80f;
void sonder_aile(){if(sonde_aile<0)return;float l=aile.longueur,pas=l*1.7f/SONDES;
 for(int k=0;k<4&&sonde_aile<2*SONDES;k++,sonde_aile++){int r=sonde_aile/SONDES;float x=(r?A_BOUT:A_EMPLANTURE)*aile.envergure,y=l*.8f-(sonde_aile%SONDES+.5f)*pas;V c=vol_pos+vol_axes[0]*x+vol_axes[1]*y;
  auto t=balle(c+vol_axes[2]*4.f,c-vol_axes[2]*3.f,Ent{});if(t&&t->entite==avion_vu)touches_aile[r].push_back({y,dot(t->pos-vol_pos,vol_axes[2])});}
 if(sonde_aile<2*SONDES)return;sonde_aile=-1;bool ok=boom::vapeur::ajuster(aile,boom::vapeur::bord_de(touches_aile[0],pas),A_EMPLANTURE,boom::vapeur::bord_de(touches_aile[1],pas),A_BOUT);
 if(ailes.size()>60)ailes.clear();ailes[modele_avion]=aile;journal("avion : aile %s (%d et %d touches), demi-envergure %.1f m, bord d'attaque %.1f a %.1f, bord de fuite %.1f a %.1f, hauteur %.1f a %.1f",ok?"mesuree sur le modele":"estimee d'apres la taille",int(touches_aile[0].size()),int(touches_aile[1].size()),aile.envergure,aile.attaque0,aile.attaque1,aile.fuite0,aile.fuite1,aile.haut0,aile.haut1);}
void avion(float dt){
 bool actif=conf.Volumetrics>.5f&&conf.JetVapor>.5f,dedans=false,monte=false;
 if(actif){auto ped=appel<Ent>("PLAYER::PLAYER_PED_ID");if(ped&&ped->valid()&&appel<bool>("PED::IS_PED_IN_ANY_VEHICLE",*ped,false,false,false).value_or(false))if(auto v=appel<Ent>("PED::GET_VEHICLE_PED_IS_USING",*ped,false);v&&v->valid()){monte=true;
   if(!(*v==avion_vu)){avion_vu=*v;vol.oublier();sonde_aile=-1;modele_avion=appel<uint64_t>("ENTITY::GET_ENTITY_MODEL",*v).value_or(0);est_avion=modele_avion==CHASSEUR;if(!est_avion&&modele_avion&&appel<bool>("VEHICLE::IS_THIS_MODEL_A_PLANE",modele_avion).value_or(false))journal("avion : modele %016llX, pas un avion de chasse, sans condensation",(unsigned long long)modele_avion);
    if(est_avion){auto i=ailes.find(modele_avion);if(i!=ailes.end())aile=i->second;else{auto&g=gabarit(modele_avion);aile=boom::vapeur::aile_de(g.lo,g.hi);sonde_aile=0;for(auto&t:touches_aile)t.clear();}}}
   if(est_avion){auto o=appel<vise::Vec3>("ENTITY::GET_ENTITY_COORDS",*v,true),s=appel<vise::Vec3>("ENTITY::GET_ENTITY_SPEED_VECTOR",*v,false);
    std::array<V,3> ax;bool bien=o&&s&&bon(vv(*o))&&bon(vv(*s))&&len(vv(*s))<700;
    for(int i=0;i<3&&bien;i++){V d{i==0?10.f:0,i==1?10.f:0,i==2?10.f:0};auto w=appel<vise::Vec3>("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS",*v,v3(d));bien=w&&bon(vv(*w));if(bien){ax[i]=(vv(*w)-vv(*o))*.1f;float l=len(ax[i]);bien=std::abs(l-1)<.05f;ax[i]=ax[i]*(1/std::max(l,.01f));}}
    if(bien){dedans=true;vol_pos=vv(*o);vol_vit=vv(*s);vol_axes=ax;sonder_aile();vol.avancer(dt,vol_pos,ax[0],ax[1],ax[2],vol_vit,aile);
     g_max=std::max(g_max,vol.g);force_max=std::max(force_max,vol.force);v_max=std::max(v_max,len(vol_vit));if((t_vol+=dt)>10){if(v_max>30)journal("avion : %.1f g au plus, %.0f m/s, condensation %.0f %%",g_max,v_max,force_max*100);t_vol=g_max=force_max=v_max=0;}}}}
  if(!monte)avion_vu={};}
 if(!actif)vol.vider();else if(!dedans)vol.sans_avion(dt);
 auto&pa=boom::dlss::partage;if(!vol.visible()){std::lock_guard k(pa.mx);pa.avion=dedans;pa.nbv=0;return;}
 auto s=vol.scene(dt,vol_pos,vol_axes[0],vol_axes[1],vol_axes[2],dedans?vol_vit:V{},aile,conf.JetVaporAmount);if(!dedans)s.force=0;{auto&g=gabarit(modele_avion);s.bas=g.lo;s.plafond=g.hi;}auto cam=appel<vise::Vec3>("CAMERA::GET_FINAL_RENDERED_CAM_COORD");
 std::lock_guard k(pa.mx);pa.avion=dedans;pa.nbv++;auto&q=pa.vols[pa.nbv%16];q.s=s;q.cam=cam?vv(*cam):V{};}

void eteindre_feu(Ent e,V p){fais("FIRE::STOP_ENTITY_FIRE",e,false,false);effacer_la(p,3.5f,1.5f);} // le feu du jeu et ses particules aussi
void brasier(float dt){
 if(conf.FireSmoke<.5f){brasiers.clear();return;}
 for(auto&b:brasiers)b.age+=dt;
 std::erase_if(brasiers,[](const jeu::Brasier&b){return b.age>b.fin;});
 // les positions suivent a chaque image (une voiture en feu peut rouler)
 for(auto&b:brasiers)for(auto&f:b.flammes){Ent e{};e.lo=f.cle;e.hi=f.cle_haut;if(auto p=place(e))f.pos=*p;}
 static uint32_t ronde=0;ronde++;uint32_t rang_f=0; // sous l'eau ? une flamme sur quatre par image
 for(auto&b:brasiers){size_t n=b.flammes.size();std::erase_if(b.flammes,[&](const jeu::Flamme&f){if((rang_f+++ronde)%4)return false;Ent e{};e.lo=f.cle;e.hi=f.cle_haut;if(!noye(e,f.pos))return false;eteindre_feu(e,f.pos);return true;});
  if(n&&b.flammes.empty()){b.fin=b.age+1.2f;journal("feu eteint par l'eau");}} // la fumee deja sortie se dissipe vite
 // la grille de fumee suit ses flammes
 for(auto&b:brasiers)if(!b.flammes.empty()){V s{};for(auto&f:b.flammes)s=s+f.pos;b.centre=s*(1.f/b.flammes.size())+V{0,0,-.5f};}
 // le balayage est etale : a chaque nouveau recensement, 20 objets examines par image au plus
 static std::vector<Proche> file;static std::vector<jeu::Flamme> vues;static size_t rang=0;static V centre;static bool encours=false;static uint32_t vu=0;
 if(!encours){if(vu==autour.numero)return;vu=autour.numero;centre=autour.centre;file.clear();for(auto&q:autour.liste)if(len(q.pos-centre)<conf.FireRange)file.push_back(q);vues.clear();rang=0;encours=true;}
 for(int k=0;k<20&&rang<file.size();k++,rang++){auto&q=file[rang];if(!en_feu(q))continue;auto p=place(q.e);if(p&&noye(q.e,*p)){eteindre_feu(q.e,*p);continue;}if(p)vues.push_back({q.e.lo,q.e.hi,*p,0});}
 if(rang<file.size())return;encours=false;const V*moi=&centre;
 std::sort(vues.begin(),vues.end(),[&](const jeu::Flamme&a,const jeu::Flamme&b){return len(a.pos-*moi)<len(b.pos-*moi);});
 size_t avant=brasiers.size();jeu::regrouper(brasiers,vues,jeu::NB_BRASIERS,prochain);
 if(brasiers.size()>avant)journal("feu repere : %d objet(s) en feu, fumee volumetrique",(int)vues.size());}
// ---- capot : le jeu ne previent pas quand il saute. On regarde l'etat de celui de chaque voiture proche (porte numero 4),
// quelques-unes par image ; l'effet part quand il passe d'intact a abime.
void capots(float){static std::vector<Proche> file;static size_t rang=0;static uint32_t vu=0;struct Etat{bool abime=false;float vu=0;};static std::map<std::pair<uint64_t,uint64_t>,Etat> etats;
 if(conf.HoodPop<.5f||conf.GameExplosions<.5f||conf.Volumetrics<.5f){etats.clear();return;}
 if(rang>=file.size()){if(vu==autour.numero)return;vu=autour.numero;rang=0;file.clear();for(auto&q:autour.liste)if(q.genre==2&&len(q.pos-autour.centre)<45)file.push_back(q);std::erase_if(etats,[](auto&e){return horloge-e.second.vu>8;});}
 for(int k=0;k<5&&rang<file.size();k++,rang++){Ent e=file[rang].e;if(!appel<bool>("ENTITY::DOES_ENTITY_EXIST",e).value_or(false))continue;
  auto d=appel<bool>("VEHICLE::IS_VEHICLE_DOOR_DAMAGED",e,int32_t(4));if(!d)continue;auto[i,neuf]=etats.try_emplace({e.lo,e.hi});bool avant=neuf?*d:i->second.abime;i->second={*d,horloge};if(!*d||avant)continue; // deja abime quand on l'a vu : rien
  auto c=place(e);if(!c)continue;bool saute=false;for(auto&f:foyers)saute|=detonation(f.style[0])&&f.age<2.5f&&len(f.pos-*c)<9;if(saute||noye(e,*c))continue; // emporte par une explosion
  V p=*c;int b=-1;for(const char*o:{"engine","bonnet"})if((b=appel<int32_t>("ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME",e,int32_t(vise::game::joaat32(o))).value_or(-1))>=0)break;
  if(b>=0){if(auto w=appel<vise::Vec3>("ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE",e,b);w&&bon(vv(*w))&&len(vv(*w)-*c)<8)p=vv(*w);}
  else{auto&g=gabarit(appel<uint64_t>("ENTITY::GET_ENTITY_MODEL",e).value_or(0));if(auto a=appel<vise::Vec3>("ENTITY::GET_ENTITY_FORWARD_VECTOR",e);a&&bon(vv(*a)))p=*c+vv(*a)*(g.hi.y*.65f);}
  p.z+=.35f;float sante=std::clamp(sante_moteur(e),0.f,1.f),taille=.26f+.12f*(1-sante); // plus le moteur est abime, plus ca crache
  jeu::ajouter(foyers,p,10,jeu::NB_FOYERS,0,prochain,CAPOT,true,taille);journal("capot arrache en (%.1f, %.1f, %.1f) : jet de vapeur, moteur a %.0f %%",p.x,p.y,p.z,sante*100);}}

// ---- pneu qui eclate : la aussi, le jeu ne previent pas. On demande l'etat de chaque roue : _IS_VEHICLE_ANY_TYRE_BURST,
// malgre son nom, lit autre chose que la vie du pneu et repond non apres une balle. La voiture sur laquelle on tire et celle du joueur sont regardees a chaque image, les autres a tour de role.
bool pneu_creve(const Proche&q,const std::optional<V>&balle_ici){struct Etat{uint32_t roues=0;float vu=0;};static std::map<std::pair<uint64_t,uint64_t>,Etat> etats;static float menage=0;
 if(horloge>menage){menage=horloge+3;std::erase_if(etats,[](auto&e){return horloge-e.second.vu>8;});}
 Ent e=q.e;uint32_t r=0;for(int k=0;k<6;k++)if( // 6 et 7 redisent 0 et 4
  appel<bool>("VEHICLE::IS_VEHICLE_TYRE_BURST",e,int32_t(k),false).value_or(false))r|=1u<<k;
 auto[i,neuf]=etats.try_emplace({e.lo,e.hi});uint32_t avant=neuf?0:i->second.roues;i->second={r,horloge};uint32_t creves_=r&~avant;if(!creves_||neuf&&!balle_ici)return false; // deja crevee quand on l'a vue : rien
 auto c=place(e);auto a=appel<vise::Vec3>("ENTITY::GET_ENTITY_FORWARD_VECTOR",e);if(!c||!a||!bon(vv(*a))||noye(e,*c))return false;
 for(auto&f:foyers)if(detonation(f.style[0])&&f.age<2.5f&&len(f.pos-*c)<10)return false;for(auto&f:frappes)if(f.sautee&&f.age<(f.type==NUCLEAIRE?30:4)&&len(f.pos-*c)<(f.type==NUCLEAIRE?6000:110))return false; // une explosion couvre tout
 V av=vv(*a);av.z=0;float l=len(av);if(l<.2f)return false;av=av*(1/l);const V dr{av.y,-av.x,0};auto&g=gabarit(appel<uint64_t>("ENTITY::GET_ENTITY_MODEL",e).value_or(0));bool fait=false;
 static constexpr const char*OS[6]={"wheel_lf","wheel_rf","wheel_lm1","wheel_rm1","wheel_lr","wheel_rr"};
 for(int k=0;k<6;k++){if(!(creves_>>k&1))continue;std::optional<V> p;int b=appel<int32_t>("ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME",e,int32_t(vise::game::joaat32(OS[k]))).value_or(-1);
  if(b>=0)if(auto w=appel<vise::Vec3>("ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE",e,b);w&&bon(vv(*w))&&len(vv(*w)-*c)<12)p=vv(*w);
  if(!p)p=*c+dr*((k&1?1.f:-1.f)*g.hi.x*.85f)+av*(k<2?g.hi.y*.62f:k<4?0.f:g.lo.y*.62f)+V{0,0,g.lo.z+.33f};
  if(neuf&&len(*p-*balle_ici)>.9f)continue; // premiere fois qu'on voit cette voiture : seulement la roue que la balle vient de toucher
  float cote=dot(*p-*c,dr);V dehors=dr*(cote<0?-1.f:1.f);if(std::abs(cote)<.25f&&balle_ici&&dot(*balle_ici-*p,dr)*(cote<0?-1:1)<0)dehors=dehors*-1; // moto : du cote de la balle
  auto s=balle(*p+dehors*.35f,*p+dehors*.35f-V{0,0,1.3f},e);float sol=s?s->pos.z:p->z-.35f,rayon=std::clamp(p->z-sol,.22f,.62f);if(s&&p->z-s->pos.z>.9f)sol=p->z-1.2f; // roue en l'air
  V t=V{.47f,.465f,.455f};if(s){auto q_=carnet.eclat(s->materiau);if(q_.poussiere>0)t=t*.6f+V{q_.r,q_.g,q_.b}*.4f;}
  fusils.eclater(*p+dehors*.16f,dehors,sol,std::clamp(rayon/.34f,.7f,1.7f),t,prochain);fait=true;fumee_pneus_fin=std::max(fumee_pneus_fin,horloge+4);
  if(conf.RemoveTireFx>1.5f||conf.RemoveTireFx>.5f&&boom::dlss::pret)effacer_la(*p,1.1f,.35f);
  static int dits=0;if(dits++<60)journal("pneu eclate : roue %d (%s), rayon %.2f m, a %.1f m%s",k,b>=0?OS[k]:"place estimee",rayon,joueur()?len(*joueur()-*p):0.f,balle_ici?", sous une balle":"");}
 return fait;}
void eclatements(){static std::vector<Proche> file;static size_t rang=0;static uint32_t vu=0;static Touche visee;static float visee_fin=-1;
 if(voiture_touchee){visee=*voiture_touchee;visee_fin=horloge+.5f;voiture_touchee.reset();
  static int dits=0;if(dits++<6){std::string l;for(int k=0;k<6;k++)if(appel<bool>("VEHICLE::IS_VEHICLE_TYRE_BURST",visee.entite,int32_t(k),false).value_or(false))l+=" "+std::to_string(k);journal("balle sur une voiture : pneus creves%s",l.empty()?" aucun":l.c_str());}}
 if(conf.TireBurst<.5f||conf.TireSmoke<.5f||conf.Volumetrics<.5f)return;
 if(horloge<visee_fin&&appel<bool>("ENTITY::DOES_ENTITY_EXIST",visee.entite).value_or(false))pneu_creve({visee.entite,2},visee.pos);
 if(en_voiture&&vehicule.valid())pneu_creve({vehicule,2},{});
 if(rang>=file.size()){if(vu==autour.numero)return;vu=autour.numero;rang=0;file.clear();for(auto&q:autour.liste)if(q.genre==2&&len(q.pos-autour.centre)<70)file.push_back(q);}
 for(int k=0;k<4&&rang<file.size();k++,rang++)if(appel<bool>("ENTITY::DOES_ENTITY_EXIST",file[rang].e).value_or(false))pneu_creve(file[rang],{});}

void effacer_feux(){if(!(conf.RemoveFireFx>1.5f||(conf.RemoveFireFx>.5f&&conf.Volumetrics>.5f&&boom::dlss::pret)))return;
 for(auto&b:brasiers)for(auto&f:b.flammes)fais("GRAPHICS::REMOVE_PARTICLE_FX_IN_RANGE",v3(f.pos),3.5f);}

// les particules d'origine sont retirees pendant un instant, le temps qu'elles apparaissent toutes
void effacer_effets(){for(auto&e:a_effacer)fais("GRAPHICS::REMOVE_PARTICLE_FX_IN_RANGE",v3(e.pos),e.rayon);
 std::erase_if(a_effacer,[](const Effacer&e){return horloge>e.fin;});}

void secouer(float a,int ms){if(a<=.02f)return;vise::game::Camera cam(inv());cam.shake_gameplay(vise::game::joaat32("LARGE_EXPLOSION_SHAKE"),a);
 inv().invoke_void(nat::PAD::SET_CONTROL_SHAKE,int32_t(0),int32_t(ms*std::min(a,1.f)),int32_t(220));}
// Le son d'une explosion en "source" : retarde par la distance, attenue au-dela de "reference".
void entendre(V source,const char*nom,float reference,float volume,bool fin_sirene){
 auto moi=joueur();float d=moi?len(*moi-source):0;
 bruits.push_back({horloge+(conf.SoundDelay>.5f?d/343.f:0),volume*std::clamp(2*reference/(reference+d),.1f,1.f),nom,fin_sirene});}
void jouer_attendus(){audio::entretien();
 std::erase_if(bruits,[](const Bruit&b){if(horloge<b.quand)return false;if(b.fin_sirene)audio::couper(audio::SIRENE);sonner(b.nom,b.volume);return true;});}

// Peut-on projeter cette entite ? Ni ce qui est attache, ni le joueur quand il est epargne, ni un passager (le vehicule l'emporte).
struct Epargne{std::optional<Ent> moi;std::optional<V> ici;bool oui=false;};
Epargne epargne_de(const Frappe&f){return{appel<Ent>("PLAYER::PLAYER_PED_ID"),joueur(),conf.ThrowPlayer<.5f||(f.type==NUCLEAIRE&&conf.NukeDamage<.5f)};}
bool projetable(const Epargne&g,Ent e,int genre,V p){bool soi=g.moi&&e==*g.moi;if(g.oui&&(soi||g.ici&&len(p-*g.ici)<4))return false; // le vehicule dans lequel se trouve le joueur
 if(!soi&&appel<bool>("ENTITY::IS_ENTITY_ATTACHED",e).value_or(false))return false;
 return !(genre==1&&appel<bool>("PED::IS_PED_IN_ANY_VEHICLE",e,false,false,false).value_or(false));}
// Prepare l'envol d'une entite situee en p : plus fort pres du centre et pour ce qui est leger.
bool projeter(Frappe&f,const Epargne&g,Ent e,int genre,V p,V centre,float portee,float force,float quand,bool vent){
 V d=p-centre;float l=len(d),masse=genre==3?1.2f:1.f;
 if(genre==2){V t{1.9f,4.6f,1.4f};auto&b=gabarit(appel<uint64_t>("ENTITY::GET_ENTITY_MODEL",e).value_or(0));if(b.hi.y>b.lo.y)t=b.hi-b.lo;masse=.8f*std::clamp(std::cbrt(12.f/std::max(1.f,t.x*t.y*t.z)),.45f,1.25f);} // un autobus part moins loin qu'une citadine
 float v=souffle_vitesse(l,portee,force)*masse;if(v<1)return false;
 V h{d.x,d.y,0};float lh=len(h);h=lh>.5f?h*(1/lh):V{1,0,0};V dir{h.x,h.y,.4f+.9f*(1-l/portee)*(1-l/portee)};dir=dir*(1/len(dir));
 Pousse q{e,genre,quand,dir*v};q.soi=g.moi&&e==*g.moi;q.sens=h;if(vent)q.vent=.7f;
 // culbute : autour d'un axe horizontal perpendiculaire a la fuite, avec un peu de hasard
 float z=float((e.lo*2654435761u>>8)%1000)/1000.f-.5f,k=conf.SpinStrength*std::min(v/8.f,7.f);
 q.rotation=V{-h.y+z*.8f,h.x-z*.6f,z*1.4f}*k;f.pousses.push_back(q);return true;}
// Souffle d'une bombe : tout ce qui se trouve a moins de "portee" est projete, l'onde se propageant a 220 m/s.
void souffle(Frappe&f,V centre,float portee,float force,float quand){
 if(force<=0||portee<=0||conf.MaxThrown<1)return;auto g=epargne_de(f);int lances=0,compte[4]{};
 for(auto&q:proches(centre,portee)){if(lances>=int(conf.MaxThrown))break;
  auto c=appel<vise::Vec3>("ENTITY::GET_ENTITY_COORDS",q.e,true);if(!c||!bon(vv(*c)))continue;V p=vv(*c);float l=len(p-centre);if(l>portee||!projetable(g,q.e,q.genre,p))continue;
  if(projeter(f,g,q.e,q.genre,p,centre,portee,force,quand+l/220.f,false)){lances++;compte[q.genre]++;}}
 if(lances)journal("souffle %.0f m : %d pieton(s), %d vehicule(s), %d objet(s) projetes",portee,compte[1],compte[2],compte[3]);}
// Mise au sol d'un pieton. Style : 0 reaction a une explosion, 1 corps mou, 2 "script".
bool mettre_au_sol(Ent e){vise::game::Ragdoll chute(inv());(void)vise::game::Ped::set_can_ragdoll(inv(),e,true);
 vise::game::RagdollParams p{};p.min_time_ms=2500;p.max_time_ms=7000;
 int style=int(conf.RagdollStyle+.5f);p.type_hash=style==2?vise::game::Ragdoll::kTypeScript:style==1?vise::game::Ragdoll::kTypeRelax:vise::game::Ragdoll::kTypeExplosion;
 if(chute.request(e,p))return true;p.type_hash=vise::game::Ragdoll::kTypeRelax;return chute.request(e,p);}

// Applique les poussees arrivees a echeance. Un pieton n'est pousse qu'une fois vraiment en chute :
// donner une vitesse a un personnage debout le fait partir raide, bras en croix.
void pousser(Frappe&f){
 vise::game::Ragdoll chute(inv());
 int departs=16,souffles=24; // par image au plus : reveiller cent objets d'un coup fige le jeu
 for(auto&p:f.pousses){if(p.quand<0||f.age<p.quand)continue;if(!p.partie&&!p.soi){if(departs<=0)continue;departs--;}
  if(p.partie&&p.reste<=0&&souffles--<=0)continue; // son tour viendra : ne rien demander au jeu d'ici la
  if(!appel<bool>("ENTITY::DOES_ENTITY_EXIST",p.e).value_or(false)){p.quand=-1;continue;}
  if(p.reste>0){fais("ENTITY::SET_ENTITY_VELOCITY",p.e,v3(p.cible));if(!--p.reste){if(p.vent>0)p.quand=f.age+.1f;else p.quand=-1;}continue;}
  if(p.partie){ // derriere le front, le vent retient ce qui ralentit
   p.vent-=.1f;p.quand=p.vent>0?f.age+.1f:-1;auto v=appel<vise::Vec3>("ENTITY::GET_ENTITY_VELOCITY",p.e,-1);if(!v||!bon(vv(*v)))continue;
   float a=dot(vv(*v),p.sens),vise_=std::hypot(p.cible.x,p.cible.y)*.75f;if(a<vise_)fais("ENTITY::SET_ENTITY_VELOCITY",p.e,v3(vv(*v)+p.sens*std::min(vise_-a,6.f)));continue;}
  if(p.genre==1&&!chute.is_ragdoll(p.e)){
   if(p.essais%6==0)p.accepte=mettre_au_sol(p.e)||p.accepte;
   if(++p.essais<18)continue;
   if(p.soi||!p.accepte){if(p.soi)journal("personnage : la chute n'a pas pris (demande %s), pas de projection",p.accepte?"acceptee":"refusee");p.quand=-1;continue;}}
  if(p.soi)journal("personnage en chute : projete a %.0f m/s",len(p.dv));
  auto v=appel<vise::Vec3>("ENTITY::GET_ENTITY_VELOCITY",p.e,-1);V nv=(v&&bon(vv(*v))?vv(*v):V{})+p.dv;float n=len(nv);if(n>120)nv=nv*(120/n);
  if(p.genre==3){fais("ENTITY::FREEZE_ENTITY_POSITION",p.e,false);fais("PHYSICS::ACTIVATE_PHYSICS",p.e);} // reveiller l'objet
  fais("ENTITY::SET_ENTITY_VELOCITY",p.e,v3(nv));
  if(p.genre!=1&&conf.SpinStrength>0)fais("ENTITY::SET_ENTITY_ANGULAR_VELOCITY",p.e,v3(p.rotation));
  p.cible=nv;p.reste=2;p.partie=true;} // maintenue deux images : un objet qui se reveille ignore parfois la premiere
 std::erase_if(f.pousses,[](const Pousse&p){return p.quand<0;});}

// Circulation coupee a partir de l'impact, puis retour progressif sur les dix dernieres secondes.
void trafic(){float reste=trafic_fin-horloge;if(reste<=0||conf.TrafficDensity>=1)return;
 float m=conf.TrafficDensity+(1-conf.TrafficDensity)*std::clamp(1-reste/10.f,0.f,1.f);
 for(const char*n:{"VEHICLE::SET_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME","VEHICLE::SET_RANDOM_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME",
                   "VEHICLE::SET_PARKED_VEHICLE_DENSITY_MULTIPLIER_THIS_FRAME","PED::SET_PED_DENSITY_MULTIPLIER_THIS_FRAME","PED::SET_SCENARIO_PED_DENSITY_MULTIPLIER_THIS_FRAME"})fais(n,m);}

void anneaux_de(Frappe&f,V centre,float rayon,int n,float depart,float vitesse){for(int i=0;i<n;i++){float th=6.2831853f*(i+.37f)/n;V p=centre+V{std::cos(th)*rayon,std::sin(th)*rayon,0};
  f.secondaires.push_back({p,depart+rayon/std::max(20.f,vitesse)+.03f*(i%3)});}}

// La frappe : des bombes en ligne, dans l'axe joueur -> cible. "age" part du largage.
void larguer(Frappe&f,std::optional<V> moi){
 V axe{1,0,0};if(moi){V d=f.pos-*moi;d.z=0;if(len(d)>2)axe=d*(1/len(d));}f.axe=axe;V cote{-axe.y,axe.x,0};
 for(int i=0;i<f.nb;i++){V p=f.pos+axe*((i-(f.nb-1)*.5f)*conf.BombSpacing)+cote*(f.nb>1?3.5f*std::sin(i*2.4f):0);
  auto z=sol(p);p.z=z&&std::abs(*z-f.pos.z)<40?*z:f.pos.z;f.impact[i]=p;f.quand[i]=conf.FallTime+i*conf.BombInterval;f.style[i]=style_au_hasard();}
 // au large, chaque bombe souleve une colonne d'eau (une frappe partage un volume : tout dans l'eau, ou rien)
 if(conf.WaterBlast>.5f){int n=0;for(int i=0;i<f.nb;i++)n+=sur_l_eau(f.impact[i]);f.eau=n*2>f.nb;if(f.eau){for(int i=0;i<f.nb;i++)f.style[i]=EAU;journal("frappe dans l'eau : %d bombe(s) sur %d",n,f.nb);}}
 annonce(true,2,T("Volumetriks : bombes larguées","Volumetriks: bombs away"));}

void impacter(Frappe&f,int i){
 V p=f.impact[i];
 trafic_fin=std::max(trafic_fin,horloge+conf.TrafficSeconds);
 {auto moi=joueur();float d=moi?len(*moi-p):0;ecran::eclairer(secondes(),std::clamp(1-d/400,0.f,1.f)*std::min(conf.FlashPower,1.5f),false);}
 {static const char*const LOURDES[]={"ex1.mp3","explosion_big_2.mp3","explosion_big_4.mp3","ex2.mp3","explosion_big_3.mp3","explosion_big_6.mp3","explosion_big.mp3","explosion_big_7.mp3","explosion_big_5.mp3"};
  entendre(p,LOURDES[(f.id*4+i)%9],150,.8f,i==0);if(i==0)entendre(p,"moab.mp3",220,.9f,false);}
 exploser(p+V{0,0,.5f},int(conf.ExplosionType),conf.Power,true,conf.CameraShake);
 int n=int(conf.SecondaryRings)*2;if(conf.ExplosionRadius>1&&n>0)anneaux_de(f,p,std::min(conf.ExplosionRadius,30.f)*.45f,n,f.age,conf.ShockSpeed);
 float portee=souffle_portee(conf.ImpulseRadius,conf.Power);souffle(f,p,portee,conf.ImpulseStrength*std::cbrt(conf.Power),f.age+.05f);}

void detoner_nucleaire(Frappe&f){
 trafic_fin=std::max(trafic_fin,horloge+conf.TrafficSeconds);
 journal("nucleaire %.0f kt : boule de feu %.0f m, destructions lourdes %.0f m, sommet %.0f m",f.kt,nuke_feu_max(f.kt),nuke_severe(f.kt),nuke_sommet(f.kt));
 {auto moi=joueur();float d=moi?len(*moi-f.pos):0,ref=3*nuke_severe(f.kt);ecran::eclairer(secondes(),std::clamp(2*ref/(ref+d),0.f,1.f)*std::min(conf.FlashPower,1.5f),true);}
 exploser(f.pos+V{0,0,.5f},int(conf.ExplosionType),conf.Power*2,true,conf.CameraShake*2);
 // le jeu ne peut pas faire exploser des kilometres : des anneaux suivent le front pres du point zero
 sonner("nuke_init.mp3",.6f);
 {auto moi=joueur();float d=moi?len(*moi-f.pos):0,ref=nuke_severe(f.kt),quand=horloge+(conf.SoundDelay>.5f?nuke_arrivee(f.kt,d):0),vol=std::clamp(2*ref/(ref+d),.25f,1.f);
  const char*grand=f.kt<10?"abomb.mp3":f.kt<100?"abomb_big.mp3":f.kt<500?"tsar.mp3":"fusionbomb_hb.mp3";
  bruits.push_back({quand,vol,grand,true});bruits.push_back({quand,vol*.8f,"blast_wave.mp3",false});
  if(f.kt<500)bruits.push_back({quand+4,vol*.7f,"nukerumbling.mp3",false});}
 // inutile (et couteux) loin du joueur : le terrain n'y est pas charge
 if(auto moi=joueur();moi&&len(*moi-f.pos)<900){anneaux_de(f,f.pos,60,8,0,340);anneaux_de(f,f.pos,150,10,0,340);anneaux_de(f,f.pos,280,12,0,340);}}

// Le front nucleaire : chaque objet autour du joueur part a l'instant ou l'onde le touche (vague.hpp).
void balayer(Frappe&f,std::optional<V> moi){
 if(f.onde_finie||!moi)return;float force=conf.ImpulseStrength*1.5f*std::cbrt(conf.Power),portee=souffle_portee(nuke_severe(f.kt),conf.Power),d=len(*moi-f.pos),front=nuke_choc(f.kt,f.age),R=conf.NukeThrowRange;
 if(force<=0||conf.MaxThrown<1){f.onde_finie=true;return;}
 if(d-R>portee||front>std::min(portee,d+R)+vague::OUBLI&&(!f.onde||f.projetes>=int(conf.MaxThrown)||++f.apres_onde>25&&(f.apres_onde>240||f.tours_onde&&!f.onde->restantes()))){f.onde_finie=true;if(f.onde)journal("onde nucleaire passee : %d pieton(s), %d vehicule(s), %d objet(s) touches et projetes sur %d surveilles ; %d attaches, passagers ou hors de portee, %d disparus (%d objets), %d apparus trop tard, %d non traites",f.onde->touches[1],f.onde->touches[2],f.onde->touches[3],int(f.onde->cibles.size()),f.refus_onde,f.onde->absents[1]+f.onde->absents[2]+f.onde->absents[3],f.onde->absents[3],f.onde->tard,f.onde->restantes());f.onde.reset();return;}
 if(front<d-R-1200)return; // elle arrive dans plus de trois secondes
 if(!f.onde){f.onde=std::make_shared<vague::Vague>();journal("onde nucleaire : a %.0f m du joueur, objets surveilles dans un rayon de %.0f m",d-front,R);}
 // recensement : un genre par image, recommence tant que l'onde passe (vehicules et decor apparaissent en route)
 int releves=120;if(f.genre_onde){releves=40;static std::vector<Proche> r;r.clear();int g=f.genre_onde;if(genre_voulu(g))ramasser(r,g,*moi,R,&f.rang_onde,150);
  // ce que trouve le premier tour etait la a la detonation : il part meme si le front, tres rapide au debut, l'a deja depasse
  for(auto&q:r)f.onde->ajouter(q.e.lo,q.e.hi,g,f.tours_onde?front:0);if(!f.rang_onde&&!(f.genre_onde=(g+1)%4))f.tours_onde++;}
 else if(f.age>=f.t_onde){f.t_onde=f.age+1.5f;f.genre_onde=1;if(auto p=appel<Ent>("PLAYER::PLAYER_PED_ID");p&&p->valid())f.onde->ajouter(p->lo,p->hi,1);}
 std::optional<Epargne> g;int reste=int(conf.MaxThrown)-f.projetes;if(reste<=0)return;
 f.projetes+=f.onde->avancer(f.age,front,f.pos,releves,std::min(reste,16),
  [](const vague::Cible&c)->std::optional<V>{Ent e{};e.lo=c.lo;e.hi=c.hi;if(!appel<bool>("ENTITY::DOES_ENTITY_EXIST",e).value_or(false))return std::nullopt;return place(e);},
  [&](const vague::Cible&c,float){Ent e{};e.lo=c.lo;e.hi=c.hi;if(!g)g=epargne_de(f);
   bool ok=projetable(*g,e,c.genre,c.pos)&&projeter(f,*g,e,c.genre,c.pos,f.pos,portee,force,f.age,len(c.pos-*moi)<300);f.refus_onde+=!ok;return ok;});} // loin, le vent qui suit ne se voit pas

// L'onde de choc nucleaire atteint le joueur.
void front_sur_joueur(Frappe&f,V moi){
 float d=len(moi-f.pos),lourd=nuke_severe(f.kt);float force=std::clamp(lourd/std::max(d,1.f),0.f,2.f);
 secouer(conf.CameraShake*std::min(2.f,force*1.2f),2500);
 if(d<lourd&&conf.NukeDamage>.5f){journal("le front atteint le joueur a %.0f m du point zero : degats",d);
  exploser(moi+V{1.5f,0,0},int(conf.ExplosionType),conf.Power*2,true,conf.CameraShake);}
 else journal("le front atteint le joueur a %.0f m du point zero",d);}

void detoner(Frappe&f,std::optional<V> moi){
 f.sautee=true;f.age=0;
 journal("frappe %llu : detonation en (%.1f, %.1f, %.1f)",(unsigned long long)f.id,f.pos.x,f.pos.y,f.pos.z);
 if(f.type==NUCLEAIRE)detoner_nucleaire(f);else larguer(f,moi);
}

void avancer(Frappe&f,float dt,std::optional<V> moi){
 relever(f);
 if(!f.sautee){
  f.attente+=dt;fais("STREAMING::REQUEST_COLLISION_AT_COORD",v3({f.pos.x,f.pos.y,f.pos.z}));
  float reste=conf.Delay-f.attente;if(reste>0){annonce(f.type==NUCLEAIRE,.3,f.type==NUCLEAIRE?T("ALERTE NUCLÉAIRE : impact dans %.1f s","NUCLEAR ALERT: impact in %.1f s"):T("Volumetriks : avion en approche, %.1f s","Volumetriks: aircraft inbound, %.1f s"),reste);(void)sol(f.pos);return;}
  auto z=sol(f.pos);
  if(!z&&f.attente<conf.Delay+conf.GroundWait){annonce(false,.3,T("Volumetriks : chargement du terrain...","Volumetriks: loading terrain..."));return;}
  if(z)f.pos.z=*z;else{journal("terrain non charge au waypoint");f.pos.z=sol_carte(f.pos);f.estime=true;}
  if(conf.MoveStreamingFocus>.5f)fais("STREAMING::CLEAR_FOCUS");
  detoner(f,moi);return;}
 f.age+=dt;recaler(f);
 while(f.type==FRAPPE&&f.touchees<f.nb&&f.age>=f.quand[f.touchees])impacter(f,f.touchees++);
 for(size_t i=0;i<f.secondaires.size();i++){auto&s=f.secondaires[i];if(s.quand<0||f.age<s.quand)continue;s.quand=-1;auto z=sol(s.pos);V p=s.pos;p.z=(z&&std::abs(*z-f.pos.z)<40?*z:f.pos.z)+.5f;exploser(p,int(conf.SecondaryType),conf.Power*.7f,true,conf.CameraShake*.4f);}
 if(f.type==NUCLEAIRE)balayer(f,moi);
 // secousse quand le front atteint le joueur
 if(!f.secousse&&moi){float d=len(*moi-f.pos);
  if(f.type==NUCLEAIRE){if(f.age>=nuke_arrivee(f.kt,d)){f.secousse=true;front_sur_joueur(f,*moi);}}
  else if(f.age>=conf.FallTime+d/340){f.secousse=true;secouer(conf.CameraShake*std::clamp(1-d/600.f,0.f,1.f),700);}}
 pousser(f);
}

// ---------------------------------------------------------------- menu F3
void choisir_langue(int l){langue=l;choix_ouvert=false;langue_changee=true;
 std::ofstream o(dossier/L"volumetriks_langue.txt",std::ios::trunc);o<<(l==1?"en":"fr")<<"\n";}
void lire_langue(){std::ifstream i(dossier/L"volumetriks_langue.txt");if(!i)i.open(dossier/L"airstrike_langue.txt");std::string s;i>>s;langue=s=="en"?1:s=="fr"?0:-1;}

void appuyer(int vk){
 if(choix_ouvert){
  if(vk==VK_LEFT||vk=='1')choix_langue=0;else if(vk==VK_RIGHT||vk=='2')choix_langue=1;else if(vk==VK_UP||vk==VK_DOWN)choix_langue=1-choix_langue;
  else if(vk==VK_RETURN){choisir_langue(choix_langue);annonce(false,4,T("Langue : français. F3 ouvre le menu.","Language: English. F3 opens the menu."));}
  else if(vk==VK_BACK||vk==VK_ESCAPE){choix_ouvert=false;langue=0;} // redemande au prochain lancement
  return;}
 if(vk==VK_F4&&vk!=touche_menu&&vk!=touche&&vk!=touche_annule&&menu_ouvert){menu_ouvert=false;return;} // F4 ouvre le menu de Kerosene : deux menus ouverts se partageraient les touches
 if(vk==touche_menu){menu_ouvert=!menu_ouvert;page=0;t_menu=secondes();return;}
 if(menu_ouvert){const bool haut=vk==VK_UP,bas=vk==VK_DOWN,entree=vk==VK_RETURN,retour=vk==VK_BACK||vk==VK_ESCAPE;const int sens=vk==VK_RIGHT?1:vk==VK_LEFT?-1:0;
  if(page==ecran::ACCUEIL){int l=ligne;
   if(haut||bas)ligne=1-l;else if(vk=='1'||vk=='2'){ligne=vk-'1';l=ligne;}
   if(entree||vk=='1'||vk=='2'){if(l==0){page=ecran::ATOMIK;ligne_atomik=type_tir==NUCLEAIRE?0:1;}else{page=ecran::REGLAGES;ligne_opt=0;}}
   else if(retour)menu_ouvert=false;}
  else if(page==ecran::ATOMIK){int l=ligne_atomik;const int type=l==0?NUCLEAIRE:FRAPPE;
   if(haut||bas)ligne_atomik=1-l;else if(vk=='1'||vk=='2')ligne_atomik=vk-'1';
   else if(sens&&l==0){type_tir=NUCLEAIRE;kt_libre=0;puissance=std::clamp(puissance+sens,0,NB_KT-1);}
   else if(sens){type_tir=FRAPPE;bombes=std::clamp(bombes+sens,1,NB_BOMBES);}
   else if(entree){if(type_tir==type){menu_ouvert=false;demande=true;}else type_tir=type;} // une premiere fois : armer ; une seconde : tirer
   else if(retour)page=ecran::ACCUEIL;}
  else{int l=ligne_opt,n=ecran::NB_REGLAGES;
   if(haut)ligne_opt=(l+n-1)%n;else if(bas)ligne_opt=(l+1)%n;
   else if(l<ecran::NB_OPTIONS&&entree)basculer(l); // pas les fleches : trop facile d'eteindre sans le voir, d'autres menus s'en servent aussi
   else if(l==ecran::NB_OPTIONS&&entree){menu_ouvert=false;annule=true;}
   else if(l==ecran::NB_OPTIONS+1&&(sens||entree))choisir_langue(langue==1?0:1);
   else if(retour||(entree&&l==n-1))page=ecran::ACCUEIL;}
  if(vk!=touche)return;}
 if(vk==touche)demande=true;else if(touche_annule&&vk==touche_annule)annule=true;}

int32_t VISE_CALL sur_menu(void*,vise_handle_t);
// entree du menu pause, dans la langue choisie
void entree_pause(){vise::Host a=hote;if(!a.has_pause_menu())return;if(h_pause.id)(void)a.unregister_pause_entry(h_pause);h_pause={};
 if(a.register_pause_entry(T("Volumetriks : tirer sur le waypoint","Volumetriks: fire at waypoint"),sur_menu,nullptr,nullptr,&h_pause)!=VISE_OK)h_pause={};}

// D'ou vient la lumiere : lue dans le jeu, ou estimee d'apres l'heure du ciel. La direction change lentement : quatre fois par seconde suffit.
Ciel ciel;
void lumiere(float dt){if(conf.RealSun<.5f){ciel=Ciel{};return;}
 if(!boom::soleil::etat&&horloge>2){boom::soleil::etat=1;boom::hors_affichage([]{boom::soleil::chercher();journal(boom::soleil::etat==2?"lumiere : direction du soleil lue dans le jeu":"lumiere : version du jeu inconnue, soleil estime d'apres l'heure");});}
 static Ciel but;static float t_lu=-1,t_dit=-1e9f;static bool pret=false,lune_dite=false;if(horloge>=t_lu){t_lu=horloge+.25f;
  auto h=appel<float>("CLOCK::_GET_SKY_TIME_OF_DAY");if(!h||!std::isfinite(*h)||*h<0||*h>1)return;const bool lune=boom::soleil::nuit(*h);auto d=boom::soleil::lire();const bool lu=d.has_value();if(!d)d=boom::soleil::estimer(*h);
  but=boom::soleil::ciel_de(*d,lune);if(!pret){pret=true;ciel=but;}
  if(horloge-t_dit>120||lune!=lune_dite){t_dit=horloge;lune_dite=lune;journal("lumiere : %s a %.0f degres de haut, cap %.0f, heure du ciel %.3f (%s)",lune?"lune":"soleil",std::asin(std::clamp(d->z,-1.f,1.f))*57.3f,std::fmod(std::atan2(d->x,d->y)*57.3f+360,360.f),*h,lu?"lu":"estime");}}
 if(pret)boom::soleil::suivre(ciel,but,dt);}

void image_jeu(float dt){
 horloge+=dt;double t=secondes();if(t>t_conf){t_conf=t+1;lire_conf();}
 // premier lancement : demander la langue, quelques secondes apres le debut du jeu
 static bool demandee=false;if(!demandee&&horloge>3){demandee=true;if(langue<0){if(h_hud.id){choix_ouvert=true;t_choix=t;menu_ouvert=false;journal("choix de la langue affiche");}else langue=0;}}
 if(langue_changee.exchange(false))entree_pause();
 // explosions coupees depuis le menu lors d'une partie precedente : le rappeler une fois, une fois en jeu
 static float present=0;static bool rappele=false;if(!rappele&&langue>=0&&!choix_ouvert){if(joueur())present+=dt;if(present>8){rappele=true;
  if(choix_opt[0]==0){journal("rappel : les explosions volumetriques sont coupees dans le menu");annonce(true,12,T("Volumetriks : explosions coupées. %s > Setting pour les rallumer.","Volumetriks: explosions are off. %s > Setting to turn them on."),ecran::nom_touche(touche_menu).c_str());}}}
 bool menu=false;{int32_t o=0;const vise_host_api_v1*a=hote.get();if(a->is_menu_open&&a->is_menu_open(a->ctx,&o)==VISE_OK)menu=o!=0;}
 // sans capacite "keyboard", on lit la touche soi-meme (front montant, fenetre active seulement)
 if(!h_touche.id){static bool avant[256]{};DWORD pid=0;GetWindowThreadProcessId(GetForegroundWindow(),&pid);bool devant=pid==GetCurrentProcessId();
  for(int k:{int(touche),int(touche_menu),int(touche_annule),VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_RETURN,VK_BACK,VK_ESCAPE,VK_F4}){if(k<=0||k>255)continue;bool bas=devant&&(GetAsyncKeyState(k)&0x8000);if(bas&&!avant[k]&&!menu)appuyer(k);avant[k]=bas;}}
 if(annule.exchange(false)){bruits.clear();audio::couper();ecran::eteindre();trafic_fin=0;foyers.clear();brasiers.clear();flaques.clear();fusils.nuages.clear();vol.vider();a_effacer.clear();if(!frappes.empty()){if(conf.MoveStreamingFocus>.5f)fais("STREAMING::CLEAR_FOCUS");frappes.clear();journal("explosions annulees et effets retires");annonce(false,3,T("Volumetriks : effets retirés","Volumetriks: effects cleared"));}}
 if(demande.exchange(false)&&conf.Enabled>.5f)demander();
 auto&m=fluidite::jeu;m.section("sons");jouer_attendus();trafic();m.section("explosions du jeu");reperer();effacer_effets();
 m.section("recensement");if((conf.FireSmoke>.5f||conf.HoodPop>.5f||conf.TireBurst>.5f||conf.SmokeInteraction>0)&&conf.Volumetrics>.5f)if(auto ici=joueur())autour.avancer(*ici,std::max(70.f,conf.FireSmoke>.5f?conf.FireRange:0.f));
 m.section("feux");brasier(dt);bruler_flaques(dt);capots(dt);effacer_feux();m.section("obstacles");observer();m.section("pneus");pneus(dt);m.section("avion");avion(dt);m.section("tirs");tirs_armes(dt);eclatements();m.section("frappes");
 for(auto&f:foyers)f.age+=dt;std::erase_if(foyers,[](const jeu::Foyer&f){return f.age>f.fin;});
 if(!frappes.empty()){auto moi=joueur();for(auto&f:frappes){
   if(!f.sautee&&conf.MoveStreamingFocus>.5f)inv().invoke_void(nat::STREAMING::SET_FOCUS_POS_AND_VEL,v3(f.pos),vise::Vec3{0,0,0});
   avancer(f,dt,moi);}
  std::erase_if(frappes,[](const Frappe&f){return f.sautee&&f.age>(f.type==NUCLEAIRE?conf.NukeDuration:conf.PlumeDuration);});}
 m.section("partage");lumiere(dt);std::lock_guard g(boom::dlss::partage.mx);boom::dlss::partage.r=conf;boom::dlss::partage.r.ciel=ciel;auto&tirs=boom::dlss::partage.tirs;tirs.clear();
 if(conf.Volumetrics>.5f)for(auto&f:frappes)if(f.sautee){Tir t;t.id=f.id;t.pos=f.pos;t.age=f.age;t.type=f.type;t.kt=f.kt;t.relief=f.relief;
  if(f.type==FRAPPE){t.n=f.nb;t.impact=f.impact;t.quand=f.quand;t.style=f.style;t.eau=f.eau;t.echelle=conf.StrikeScale;V d=f.axe*.7f+V{0,0,-.714f};t.dir=d*(1/len(d));}tirs.push_back(t);}
 for(auto&n:fusils.nuages)tirs.push_back(boom::armes::tir_de(n));
 if(conf.Volumetrics>.5f)for(auto&f:foyers){Tir t;t.id=f.id;t.pos=f.pos;t.age=f.age;t.type=FRAPPE;t.n=f.n;t.impact=f.impact;t.quand=f.quand;t.style=f.style;t.dir={};t.air=f.air;t.echelle=conf.GameScale*f.taille;t.duree=f.fin;t.sens[0]=f.rebond;t.feu[0]=f.poudre;if(f.style[0]==ACCIDENT){t.sens[1]=f.vitesse;t.force[0]=f.choc;t.force[1]=f.largeur;}t.teinte=f.teinte;t.eau=f.eau;tirs.push_back(t);}
 if(conf.Volumetrics>.5f)for(auto&b:brasiers){Tir t;t.id=b.id;t.pos=b.centre;t.age=b.age;t.type=BRASIER;t.dir={};t.echelle=conf.FireScale;t.duree=b.fin;
  for(auto&f:b.flammes){t.impact[t.n]=f.pos;t.quand[t.n]=f.depuis;t.n++;}tirs.push_back(t);}
 if(conf.Volumetrics>.5f)for(auto&f:flaques){Tir t;t.id=f.id;t.pos=f.pos;t.age=f.age;t.type=BRASIER;t.flaque=true;t.dir={};t.echelle=f.taille;t.duree=f.fin;t.n=f.n;t.impact=f.point;t.quand=f.quand;tirs.push_back(t);}
 monde_jeu.souffles=souffles_de(tirs,conf);boom::dlss::partage.monde=monde_jeu;
}
void VISE_CALL tick(void*,double dt){if(!hote.has_natives()||!(dt>0))return;static bool dit=false;fluidite::jeu.debut();try{image_jeu(float(std::min(dt,.1)));}catch(...){if(!dit)journal("erreur cote jeu");dit=true;}
 fluidite::jeu.fin();if(auto s=fluidite::bilan();!s.empty())journal("%s",s.c_str());}
// Fil de la fenetre : aucune fonction du jeu ici, on note seulement l'appui.
void VISE_CALL sur_touche(void*,uint32_t vk,int32_t bas,uint32_t mod){if(!bas||(mod&VISE_KEY_MOD_REPEAT))return;int m=0;{const vise_host_api_v1*a=hote.get();int32_t o=0;if(a&&a->is_menu_open&&a->is_menu_open(a->ctx,&o)==VISE_OK)m=o;}if(m)return;
 appuyer(int(vk));}
int32_t VISE_CALL sur_menu(void*,vise_handle_t){demande=true;annonce(false,3,T("Volumetriks : ordre enregistré, reprenez le jeu","Volumetriks: order received, resume the game"));return 1;}
void VISE_CALL dessin_hud(void*,const vise_draw_api_v1*d){if(!d||!d->draw_rect)return;
 ecran::P p{d,d->viewport_height/1080,1};double t=secondes();
 ecran::dessiner_eclairs(p,t);
 std::string m;bool al=false;{std::lock_guard g(msg_mx);if(t<=msg_fin){m=msg;al=msg_alerte;}}
 if(!m.empty())ecran::dessiner_message(p,m.c_str(),al);
 if(choix_ouvert){ecran::Vue vue;vue.depuis=float(t-t_choix);vue.choix=choix_langue;ecran::dessiner_menu(p,vue);}
 else if(menu_ouvert){ecran::Vue vue{langue==1?1:0,ligne,type_tir,bombes,kt_choisi(),float(t-t_menu)};vue.page=page;vue.ligne_opt=ligne_opt;vue.ligne_atomik=ligne_atomik;vue.touche=touche;vue.touche_menu=touche_menu;
   for(int i=0;i<ecran::NB_OPTIONS;i++)vue.opt[i]=option_active(i);ecran::dessiner_menu(p,vue);}
 static int etat=0;if(ecran::tableau.etat!=etat){etat=ecran::tableau.etat;journal(etat==1?"menu : affiche en image":"menu : VISE refuse l'image, dessin simple");}}
}
BOOL WINAPI DllMain(HMODULE h,DWORD r,LPVOID){if(r==DLL_PROCESS_ATTACH){moi_dll=h;DisableThreadLibraryCalls(h);}return TRUE;}
VISE_PLUGIN_ENTRY(const vise_host_api_v1*host,vise_plugin_info_v1*info){
 vise::Host a(host);if(auto s=a.check();s!=VISE_OK)return s;if(hote)return VISE_ERR_ALREADY_REGISTERED;if(auto s=vise::fill_info(info,"volumetriks","6.0.2","volumetriks");s!=VISE_OK)return s;
 wchar_t b[1024];GetModuleFileNameW(moi_dll,b,1024);dossier=std::filesystem::path(b).parent_path();hote=a;graine^=uint32_t(GetTickCount64())*2654435761u;if(!graine)graine=1;
 if(auto s=a.register_tick(tick,nullptr,&h_tick);s!=VISE_OK){hote=vise::Host(nullptr);return s;}
 boom::dlss::plume.demarrer();journal("Volumetriks 6.0.2 charge");lire_options();lire_conf();
 carnet.remplir();carnet.lire(dossier/L"volumetriks_sols.txt");
 h_touche={};if(a.has_keyboard()&&a.register_key(sur_touche,nullptr,&h_touche)!=VISE_OK)h_touche={};
 h_hud={};if(a.has_overlay_draw()&&a.register_hud(dessin_hud,nullptr,&h_hud)!=VISE_OK)h_hud={};
 if(!h_hud.id)journal("pas d'affichage a l'ecran : les messages vont dans la console VISE et volumetriks.log");
 lire_langue();h_pause={};entree_pause();
 audio::demarrer(dossier/L"volumetriks_sounds",journal);
 boom::dlss::demarrer();return VISE_OK;}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*host){if(hote.get()!=host)return;
 if(h_pause.id)(void)hote.unregister_pause_entry(h_pause);if(h_touche.id)(void)hote.unregister_key(h_touche);if(h_hud.id)(void)hote.unregister_hud(h_hud);(void)hote.unregister_tick(h_tick);
 {std::lock_guard g(boom::dlss::partage.mx);boom::dlss::partage.tirs.clear();boom::dlss::partage.nb=0;boom::dlss::partage.nbv=0;boom::dlss::partage.monde={};}
 boom::dlss::arreter();autour.vider();fluidite::vider();entourage.clear();monde_jeu={};a_derniere=false;vehicule={};vol.vider();avion_vu={};fusils.nuages.clear();a_controler.clear();arme_vue={};arme_tenue={};t_arme=-1e9f;carnet.cherches.clear();audio::arreter();bruits.clear();frappes.clear();foyers.clear();brasiers.clear();connues.clear();a_effacer.clear();temoin.reset();menu_ouvert=false;choix_ouvert=false;ecran::eteindre();trafic_fin=0;dernier_tir=-1e9f;h_pause={};h_touche={};h_hud={};hote=vise::Host(nullptr);boom::dlss::plume.arreter();}
