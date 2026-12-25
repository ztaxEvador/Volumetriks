// Nature du sol et des surfaces, d'apres le materiau que le jeu donne au point touche.
// Le jeu donne le joaat d'un nom du genre "road_tarmac_old" ou "terrain_grass_short". On retrouve le nom, puis
// on le lit : road_* ne fait jamais de poussiere, terrain_* en fait selon le mot qui suit.
//  1. nom de la table (rencontres en jeu) : reponse immediate ;
//  2. sinon on cherche le nom dans un petit vocabulaire, hors du fil du jeu ;
//  3. nom introuvable : sol dur, jamais de poussiere (mieux vaut en manquer que fumer sur la route) ;
//  4. volumetriks_sols.txt permet d'imposer la reponse : "0x1234ABCD terre" (route, beton, terre, sable, herbe, gravier, boue, neige, rien).
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <fstream>
#include <filesystem>
#include <future>
#include <chrono>
namespace boom::sols {
struct Sol{float gomme=1,terre=0;const char*nom="route";bool sable()const{return !strcmp(nom,"sable");}}; // gomme : la gomme fume dessus ; terre : poussiere soulevee
inline constexpr Sol ROUTE{1,0,"route"},BETON{1,0,"beton"},TERRE{0,1,"terre"},SABLE{0,1.15f,"sable"},HERBE{0,.45f,"herbe"},GRAVIER{.1f,.8f,"gravier"},BOUE{0,.25f,"boue"},NEIGE{0,.6f,"neige"},RIEN{0,0,"rien"};
inline constexpr uint32_t hacher(uint32_t h,const char*s){for(;*s;s++){h+=uint8_t(*s);h+=h<<10;h^=h>>6;}return h;}
inline constexpr uint32_t finir(uint32_t h){h+=h<<3;h^=h>>11;return h+(h<<15);}
inline constexpr uint32_t joaat(const char*s){return finir(hacher(0,s));}

inline constexpr const char*PREFIXES[]={"road","terrain","urban","building","construction","nature","vegetation","metal","wood","stone","rock","concrete","glass","plastic","fabric","ceramic","vehicle","prop","interior","exterior","water","beach"};
inline constexpr const char*MOTS[]={"tarmac","asphalt","concrete","cement","pavement","sidewalk","curb","kerb","gravel","dirt","soil","mud","sand","grass","turf","lawn","rock","stone","brick","cobblestone","marble","tile","metal","wood","plastic","rubber","clay",
 "limestone","coral","shell","shells","mulch","leaves","foliage","bush","bushes","hay","ground","dust","paver","paving","slab","slabs","gutter","pothole","manhole","cover","paint","painted","line","marking","marsh","swamp","water","default","generic","bridge","deck",
 "boardwalk","path","track","driveway","parking","plaster","ceramic","glass","carpet","fabric","roots","twigs","branches","bark","pebbles","weeds","litter","palm","fern","flowers","hedge","moss","rumble","strip","rail","debris","rubble","steel","aluminum","iron",
 "grate","drain","grid","leather","paper","cardboard","foam","drywall","stucco","shingle","roof","fence","mesh","corrugated","panel","tree","trunk",
 "hard","soft","wet","dry","loose","compact","packed","dusty","dirty","clean","old","new","worn","cracked","rough","smooth","deep","shallow","small","large","medium","long","short","tall","thick","thin","patchy","light","heavy","solid","hollow","dead","lush","green",
 "mixed","fine","coarse","street","highway","wild","damaged","broken","sandy","muddy","grassy","rocky","01","02"};
// Le nom qui donne ce materiau, ou une chaine vide. Quelques dizaines de millisecondes : a lancer hors du fil du jeu.
inline std::string deviner(uint32_t m){
 int np=0;for(auto*p:PREFIXES){bool fort=np++<4;uint32_t a=hacher(hacher(0,p),"_");for(auto*x:MOTS){uint32_t b=hacher(a,x);if(finir(b)==m)return std::string(p)+"_"+x;b=hacher(b,"_");
   for(auto*y:MOTS){uint32_t c=hacher(b,y);if(finir(c)==m)return std::string(p)+"_"+x+"_"+y;if(!fort)continue;c=hacher(c,"_");
    for(auto*z:MOTS)if(finir(hacher(c,z))==m)return std::string(p)+"_"+x+"_"+y+"_"+z;}}}
 return {};}
inline bool a_(const std::string&n,std::initializer_list<const char*> l){for(auto*x:l)if(n.find(x)!=n.npos)return true;return false;}
// Le nom dit la nature. "road_..." est une chaussee, meme en beton ou avec une plaque d'egout.
inline Sol lire_nom(const std::string&n){
 bool sol=n.rfind("terrain",0)==0||n.rfind("nature",0)==0||n.rfind("beach",0)==0||n.rfind("vegetation",0)==0;
 if(a_(n,{"concrete","cement","pavement","sidewalk","curb","kerb","slab"}))return BETON;
 if(a_(n,{"tarmac","asphalt","concrete","cement","pavement","sidewalk","curb","kerb","manhole","metal","paint","slab","brick","tile"}))return ROUTE;
 if(a_(n,{"gravel","pebbles"}))return GRAVIER;if(a_(n,{"mud","marsh","swamp","wet"}))return sol||a_(n,{"mud"})?BOUE:ROUTE;
 if(a_(n,{"dirt","soil","clay","dust"})&&!a_(n,{"dusty","dirty"}))return TERRE;if(a_(n,{"sand","shell"}))return SABLE;if(a_(n,{"snow"}))return NEIGE;
 if(a_(n,{"grass","turf","lawn","mulch","leaves","weeds","hay","foliage","bush"}))return HERBE;if(a_(n,{"rock","stone","coral","water"}))return ROUTE;
 return sol?TERRE:ROUTE;}
// Ce qu'une balle arrache a cette surface : teinte (lineaire), quantite de poussiere, part d'etincelles.
struct Eclat{float r=.44f,g=.42f,b=.385f,poussiere=1.f,etincelles=0;};
inline Eclat eclat_de(const std::string&n){
 if(a_(n,{"metal","steel","iron","aluminum","manhole","vehicle"}))return{.45f,.44f,.42f,.3f,1};if(a_(n,{"water"}))return{0,0,0,0,0};
 if(a_(n,{"glass"}))return{.6f,.62f,.62f,.25f,0};if(a_(n,{"tarmac","asphalt"}))return{.36f,.345f,.315f,.9f,.04f};
 if(a_(n,{"grass","turf","lawn","foliage","bush","leaves","fern","hedge","palm"}))return{.30f,.25f,.16f,.7f,0};
 if(a_(n,{"sand","shell","beach"}))return{.60f,.52f,.40f,1.35f,0};if(a_(n,{"dirt","soil","clay","terrain","mud","mulch"}))return{.40f,.32f,.235f,1.25f,0};
 if(a_(n,{"wood","tree","trunk","bark"}))return{.44f,.35f,.25f,.6f,0};if(a_(n,{"brick"}))return{.48f,.35f,.29f,1.1f,.05f};
 if(a_(n,{"plaster","drywall","stucco"}))return{.62f,.60f,.56f,1.2f,0};if(a_(n,{"rubber","plastic","fabric","carpet","leather"}))return{.25f,.24f,.23f,.25f,0};
 return{};} // beton et inconnu
struct Carnet{
 std::unordered_map<uint32_t,std::string> noms;std::unordered_map<uint32_t,Sol> imposes;std::unordered_map<uint32_t,std::future<std::string>> cherches;
 void remplir(){for(auto*n:{"road_tarmac","road_tarmac_old","road_tarmac_new","road_concrete","road_concrete_slabs","road_metal_manhole_cover","terrain_grass_short","terrain_grass_dead","terrain_grass_lush","terrain_gravel_small","terrain_mixed_gravel_grass","terrain_sand_loose","terrain_sand_compact","road_concrete_seam","road_expansion_joint"})noms[joaat(n)]=n;}
 void lire(const std::filesystem::path&p){std::ifstream f(p);std::string l;while(std::getline(f,l)){if(auto c=l.find_first_of(";#");c!=l.npos)l.resize(c);char m[32]{};unsigned h=0;if(sscanf(l.c_str()," %x %31s",&h,m)!=2)continue;
   for(const Sol&s:{ROUTE,BETON,TERRE,SABLE,HERBE,GRAVIER,BOUE,NEIGE,RIEN})if(!strcmp(s.nom,m))imposes[h]=s;}}
 // nom du materiau ; nul tant qu'il est cherche, vide s'il est introuvable
 const std::string*nom(uint32_t m){if(auto i=noms.find(m);i!=noms.end())return &i->second;auto i=cherches.find(m);
  if(i==cherches.end()){if(cherches.size()<2)cherches.emplace(m,std::async(std::launch::async,deviner,m));return nullptr;}
  if(i->second.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return nullptr;auto&n=noms[m]=i->second.get();cherches.erase(m);return &n;}
 bool inconnu(uint32_t m){if(!m||imposes.count(m))return !m;auto*n=nom(m);return n&&n->empty();}
 bool connait(uint32_t m){return imposes.count(m)||nom(m);}
 Sol sol(uint32_t m){if(!m)return ROUTE;if(auto i=imposes.find(m);i!=imposes.end())return i->second;auto*n=nom(m);return n&&!n->empty()?lire_nom(*n):ROUTE;}
 Eclat eclat(uint32_t m){if(!m)return{};auto*n=nom(m);return n&&!n->empty()?eclat_de(*n):Eclat{};}
};
}
