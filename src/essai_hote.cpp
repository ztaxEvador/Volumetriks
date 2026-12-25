// Banc d'essai du cote jeu : un faux hote VISE charge volumetriks.asi et repond aux fonctions du jeu.
// Verifie waypoint absent/present, delai, altitude de secours, explosions, recharge, maximum, arret.
#include "commun.hpp"
#include "forme.hpp"
#include "jeu.hpp"
#include "accident.hpp"
#include "forme.hpp"
#include "pneus_grains.hpp"
#include "soleil.hpp"
#include "commun.hpp"
#include "pneus.hpp"
#include "tir.hpp"
#include "vague.hpp"
#include "fluidite.hpp"
#include <vise.hpp>
#include <vise_game.hpp>
#include <windows.h>
#include <cstdio>
#include <string>
#include <vector>
#include <unordered_map>
#include <filesystem>
#include <fstream>
// voiture du joueur : au volant ou non, materiau sous les roues, reponse "sur une route"
static uint32_t creves200=0;static bool balle_voiture=false;static bool mer_=false;static float mer_z=0,heure_=.5f;static uint64_t veh_=9;static bool patine_av=false,patine_ar=false;static float sante_=1;static int creve_=-1,interdits=0;static float cap_cam=0;static boom::V tir_vers{};static bool au_volant=false,chaussee=true;static uint32_t materiau=0;static float vitesse=0;static int sondes=0,mauvais_args=0;static uint32_t os_demandes=0;static bool tire=false,sans_os=false;static const char*groupe="group_rifle";
namespace nat=vise::natives;using boom::souffle_portee;using boom::souffle_vitesse;
static int lus_relief=0,hors_relief=0;static bool sans_carte=false;
static bool waypoint=false,terrain=true;static int genre_demande=0,chutes=0,reveils=0,pg[4],loin[4];static float vmax[4];static bool avec_joueur=false,refuse=false;static int vjoueur=0,densites=0,rotations=0,hud=0;static std::vector<uint64_t> au_sol;static float densite=-1;static int explosions=0,poussees=0,echecs=0;static float z_explosion=0,z_dern=0;
static vise_tick_fn tick;static vise_key_fn touche;static std::unordered_map<std::string,uint64_t> noms;static std::unordered_map<uint64_t,std::string> par_hash;
struct Active{float x,y,z;int type=-1;};static std::vector<Active> actives;static int effaces=0,invisibles=0;static std::vector<uint64_t> feux;
static bool sol_plat=false;static int nb_feux=0;static uint64_t capot_=0;static uint64_t MODELE=0x6C0088BE0B1440A1ull;static uint64_t arme_id=11;static boom::V impact_reel{};static bool coule_=false;static int eteints=0;static bool avion_=false,vise_=false;static boom::V av_pos{100,-800,500};static float av_cab=0,av_v=130,echelle_impact=1,sonde_v[6]{};static int au_canon=0;
// foule : beaucoup d'entites autour du joueur ; appels et projections comptes image par image
static int foule=0,appels=0,pire_appels=0,vagues[4],par_image=0,pire_par_image=0;static std::unordered_map<uint64_t,int> partis;static std::vector<std::pair<uint64_t,int>> ordre;static int no_image=0;
static uint64_t f32(float f){uint32_t u;memcpy(&u,&f,4);return u;}
static void vec(vise_native_ctx_v1*c,float x,float y,float z){c->returns[0]=f32(x)|(f32(y)<<32);c->returns[1]=f32(z);c->return_count=2;}
static std::string tout;
static bool dit(const char*t){return tout.find(t)!=std::string::npos;}
static void VISE_CALL journal(void*,vise_log_level_t,vise_str_view_t m){tout.append(m.data,m.len);tout+='\n';printf("    | %.*s\n",(int)m.len,m.data);}
static vise_status_t VISE_CALL reg_tick(void*,vise_tick_fn f,void*,vise_handle_t*h){tick=f;*h={1,1};return VISE_OK;}
static vise_status_t VISE_CALL un_tick(void*,vise_handle_t){tick=nullptr;return VISE_OK;}
static vise_status_t VISE_CALL capacite(void*,vise_str_view_t n,int32_t*o){std::string s(n.data,n.len);*o=s=="natives"||s=="keyboard"||s=="overlay_draw";return VISE_OK;}
static vise_status_t VISE_CALL reg_key(void*,vise_key_fn f,void*,vise_handle_t*h){touche=f;*h={2,1};return VISE_OK;}
static vise_status_t VISE_CALL un_key(void*,vise_handle_t){touche=nullptr;return VISE_OK;}
static vise_status_t VISE_CALL resoudre(void*,vise_str_view_t n,uint64_t*h){std::string s(n.data,n.len);auto&v=noms[s];if(!v){v=0x1000+noms.size();par_hash[v]=s;}*h=v;return VISE_OK;}
static vise_status_t VISE_CALL natif(void*,uint64_t h,vise_native_ctx_v1*c){
 appels++;c->return_count=0;std::string n=par_hash.count(h)?par_hash[h]:"";auto un=[&](uint64_t v){c->returns[0]=v;c->return_count=1;};
 if(h==nat::FIRE::IS_EXPLOSION_IN_SPHERE){float v[4];uint32_t u=(uint32_t)c->args[1];memcpy(v,&u,4);u=(uint32_t)(c->args[1]>>32);memcpy(v+1,&u,4);u=(uint32_t)c->args[2];memcpy(v+2,&u,4);u=(uint32_t)c->args[3];memcpy(v+3,&u,4);
  bool oui=false;for(auto&a:actives)oui|=(a.type<0||int(uint32_t(c->args[0]))<0||a.type==int(uint32_t(c->args[0])))&&std::hypot(a.x-v[0],a.y-v[1],a.z-v[2])<=v[3];un(oui);}
 else if(avion_&&n=="VEHICLE::IS_THIS_MODEL_A_PLANE")un(c->args[0]==MODELE);
 else if(avion_&&n=="ENTITY::GET_ENTITY_MODEL"&&c->args[0]==9)un(MODELE);
 else if(avion_&&n=="MISC::GET_MODEL_DIMENSIONS"&&c->args[0]==MODELE){float*p=(float*)(uintptr_t)c->args[1];p[0]=-5;p[1]=-7.5f;p[2]=-1.5f;p=(float*)(uintptr_t)c->args[2];p[0]=5;p[1]=7.5f;p[2]=2.5f;}
 else if(avion_&&n=="ENTITY::GET_ENTITY_COORDS"&&c->args[0]==9)vec(c,av_pos.x,av_pos.y,av_pos.z);
 else if(avion_&&n=="ENTITY::GET_ENTITY_SPEED_VECTOR"&&c->args[0]==9)vec(c,0,av_v*std::cos(av_cab),av_v*std::sin(av_cab));
 else if(avion_&&n=="ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS"&&c->args[0]==9){float v[3];uint32_t u=(uint32_t)c->args[2];memcpy(v,&u,4);u=(uint32_t)(c->args[2]>>32);memcpy(v+1,&u,4);u=(uint32_t)c->args[3];memcpy(v+2,&u,4);float C=std::cos(av_cab),S_=std::sin(av_cab);vec(c,av_pos.x+v[0],av_pos.y+v[1]*C-v[2]*S_,av_pos.z+v[1]*S_+v[2]*C);}
 else if(avion_&&h==nat::SHAPETEST::GET_SHAPE_TEST_RESULT_INCLUDING_MATERIAL&&sonde_v[0]!=0){float X=sonde_v[0]-av_pos.x,Y=sonde_v[1]-av_pos.y,s_=std::abs(X)/5;bool la=Y<2-3*s_&&Y>-2.5f; // aile en fleche : attaque 2 a -1, fuite -2.5, haut .3
  *(int32_t*)(uintptr_t)c->args[1]=la;float*p=(float*)(uintptr_t)c->args[2];p[0]=sonde_v[0];p[1]=sonde_v[1];p[2]=av_pos.z+.3f;p=(float*)(uintptr_t)c->args[3];p[0]=p[1]=0;p[2]=1;*(uint32_t*)(uintptr_t)c->args[4]=1;uint32_t*e=(uint32_t*)(uintptr_t)c->args[5];memset(e,0,16);uint64_t id=9,un_=1;memcpy(e,&id,8);memcpy(e+2,&un_,8);un(2);}
 else if(n=="GRAPHICS::SET_PARTICLE_FX_BULLET_IMPACT_SCALE"){uint32_t u=(uint32_t)c->args[0];memcpy(&echelle_impact,&u,4);}
 else if(n=="ENTITY::GET_ENTITY_SUBMERGED_LEVEL")un(f32(c->args[0]==200&&coule_?1.f:0.f));
 else if(n=="FIRE::STOP_ENTITY_FIRE"){if(c->arg_count!=4)mauvais_args++;eteints++;}
 else if(n=="FIRE::GET_NUMBER_OF_FIRES_IN_RANGE"){if(c->arg_count!=3)interdits++;un(nb_feux);}
 else if(n=="VEHICLE::IS_VEHICLE_DOOR_DAMAGED"){if(c->arg_count!=3||(uint32_t)c->args[2]!=4)interdits++;un(c->args[0]==capot_);}
 else if(n=="PLAYER::IS_PLAYER_FREE_AIMING")un(vise_);
 else if(n=="MISC::HAS_BULLET_IMPACTED_IN_AREA"){if(c->arg_count!=5)mauvais_args++;un(impact_reel.x!=0);}
 else if(n=="PED::IS_PED_IN_ANY_VEHICLE")un(au_volant&&c->args[0]==7);
 else if(n=="PED::IS_PED_SHOOTING")un(tire);
 else if(n=="ENTITY::GET_ENTITY_COORDS"&&c->args[0]==12)vec(c,1508,-799.6f,42.5f);
 else if(n=="ENTITY::GET_ENTITY_MODEL")un(c->args[0]==12?912:veh_>=20&&c->args[0]==veh_?77+veh_:0);
 else if(n=="MISC::GET_MODEL_DIMENSIONS"&&c->args[0]==912){float*p=(float*)(uintptr_t)c->args[1];p[0]=-.05f;p[1]=-.02f;p[2]=-.10f;p=(float*)(uintptr_t)c->args[2];p[0]=.75f;p[1]=.02f;p[2]=.10f;}
 else if(n=="ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS"){float v[3];uint32_t u=(uint32_t)c->args[2];memcpy(v,&u,4);u=(uint32_t)(c->args[2]>>32);memcpy(v+1,&u,4);u=(uint32_t)c->args[3];memcpy(v+2,&u,4);vec(c,1508-v[1],-799.6f+v[0],42.5f+v[2]);} // canon le long de l'axe x du modele, tourne vers +y
 else if(n=="WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX"){c->returns[0]=arme_id;c->returns[1]=arme_id?1:0;c->return_count=2;}
 else if(n=="WEAPON::IS_PED_ARMED"){if(c->arg_count!=3)mauvais_args++;un(arme_id!=0);}
 else if(n=="WEAPON::GET_CURRENT_PED_WEAPON"){if(c->arg_count!=5)mauvais_args++;*(uint32_t*)(uintptr_t)c->args[2]=1234;un(1);}
 else if(n=="WEAPON::GET_WEAPONTYPE_GROUP")un(vise::game::joaat32(groupe));
 else if(n=="ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE"&&c->args[0]==11)vec(c,1508.6f,-800,43.4f);
 else if(n=="CAMERA::GET_FINAL_RENDERED_CAM_COORD")vec(c,1508,-803,44);
 else if(n=="CAMERA::GET_FINAL_RENDERED_CAM_ROT")vec(c,-.0873f,0,cap_cam);
 else if(n=="PED::GET_VEHICLE_PED_IS_USING"){c->returns[0]=veh_;c->returns[1]=1;c->return_count=2;}
 else if(veh_>=20&&n=="ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME"&&c->args[0]==veh_){int r=-1,i=0;for(const char*o:{"wheel_lf","wheel_rf","wheel_lr","wheel_rr","engine"}){if((uint32_t)c->args[2]==vise::game::joaat32(o))r=40+i;i++;}un(uint64_t(uint32_t(r)));}
 else if(n=="VEHICLE::IS_VEHICLE_WHEEL_DESTROYED")interdits++; // attend une adresse : figerait le vrai jeu
 else if(n=="ENTITY::_GET_WORLD_ROTATION_OF_ENTITY_BONE"){if(c->arg_count!=5||(uint32_t)c->args[3]!=0||(uint32_t)c->args[4]!=2)interdits++;int i=int(uint32_t(c->args[2]))-40;bool tourne=i>=0&&i<4&&(i<2?patine_av:patine_ar);vec(c,tourne?float(std::rand()%360-180):3.f,0,90);} // degres
 else if(n=="VEHICLE::IS_VEHICLE_IN_BURNOUT")un(patine_av||patine_ar);
 else if(n=="VEHICLE::IS_VEHICLE_TYRE_BURST"){if(c->arg_count!=4||(uint32_t)c->args[2]>7)interdits++;un(c->args[0]==veh_&&int(uint32_t(c->args[2]))==creve_||c->args[0]==200&&(creves200>>(c->args[2]==6?0:c->args[2]==7?4:uint32_t(c->args[2]))&1));}
 else if(n=="VEHICLE::_IS_VEHICLE_ANY_TYRE_BURST"){if(c->arg_count!=2)interdits++;un(0);} // comme le vrai jeu : non, meme avec un pneu creve par une balle
 else if(balle_voiture&&n=="ENTITY::IS_ENTITY_A_VEHICLE")un(c->args[0]==200);
 else if(n=="VEHICLE::GET_VEHICLE_ENGINE_HEALTH"){if(c->arg_count!=2)interdits++;un(f32(c->args[0]==veh_?sante_:1.f));}
 else if(n=="ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME"){for(const char*o:{"wheel_lf","wheel_rf","wheel_lr","wheel_rr"})if((uint32_t)c->args[2]==vise::game::joaat32(o))os_demandes++;un(sans_os&&c->args[0]==arme_id?uint64_t(uint32_t(-1)):4);}
 else if(n=="ENTITY::GET_ENTITY_FORWARD_VECTOR")vec(c,0,1,0);
 else if(n=="ENTITY::GET_ENTITY_SPEED_VECTOR")vec(c,0,c->args[0]==9?vitesse:0,0);
 else if(n=="VEHICLE::IS_VEHICLE_ON_ALL_WHEELS")un(1);
 else if(h==nat::SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE){if(c->arg_count!=8)mauvais_args++;un(77);float v[6];for(int i=0;i<2;i++){uint32_t u=(uint32_t)c->args[i*2];memcpy(v+i*3,&u,4);u=(uint32_t)(c->args[i*2]>>32);memcpy(v+i*3+1,&u,4);u=(uint32_t)c->args[i*2+1];memcpy(v+i*3+2,&u,4);}memcpy(sonde_v,v,24);boom::V d{v[3]-v[0],v[4]-v[1],v[5]-v[2]};if(boom::len(d)>100)tir_vers=d*(1/boom::len(d));}
 else if(h==nat::SHAPETEST::GET_SHAPE_TEST_RESULT_INCLUDING_MATERIAL){sondes++;if(c->arg_count!=6||c->args[0]!=77)mauvais_args++;*(int32_t*)(uintptr_t)c->args[1]=materiau!=0;{float*p=(float*)(uintptr_t)c->args[2];p[0]=1508;p[1]=-780;p[2]=42;p=(float*)(uintptr_t)c->args[3];p[0]=0;p[1]=-1;p[2]=0;}*(uint32_t*)(uintptr_t)c->args[4]=materiau;if(balle_voiture){auto*q=(uint64_t*)(uintptr_t)c->args[5];q[0]=200;q[1]=1;}un(2);}
 else if(mer_&&h==nat::SHAPETEST::GET_SHAPE_TEST_RESULT){*(int32_t*)(uintptr_t)c->args[1]=0;un(2);}
 else if(sol_plat&&h==nat::SHAPETEST::GET_SHAPE_TEST_RESULT){*(int32_t*)(uintptr_t)c->args[1]=1;float*p=(float*)(uintptr_t)c->args[2];p[0]=sonde_v[0];p[1]=sonde_v[1];p[2]=42;p=(float*)(uintptr_t)c->args[3];p[0]=p[1]=0;p[2]=1;un(2);}
 else if(h==nat::PATH::IS_POINT_ON_ROAD){if(c->arg_count!=4||c->args[2]!=9)mauvais_args++;un(chaussee);}
 else if(n=="GRAPHICS::REMOVE_PARTICLE_FX_IN_RANGE"){effaces++;float v[3];uint32_t u=(uint32_t)c->args[0];memcpy(v,&u,4);u=(uint32_t)(c->args[0]>>32);memcpy(v+1,&u,4);u=(uint32_t)c->args[1];memcpy(v+2,&u,4);if(std::hypot(v[0]-1508,v[1]+798.85f,v[2]-42.56f)<.02f)au_canon++;}
 else if(n=="FIRE::IS_ENTITY_ON_FIRE")un(std::find(feux.begin(),feux.end(),c->args[0])!=feux.end());
 else if(h==nat::MAP::IS_WAYPOINT_ACTIVE)un(waypoint);
 else if(h==nat::MAP::_GET_WAYPOINT_COORDS)vec(c,1500,-800,0);
 else if(h==nat::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD){if(terrain)*(float*)(uintptr_t)c->args[2]=42.f;un(terrain);}
 else if(n=="CLOCK::_GET_SKY_TIME_OF_DAY"){if(c->arg_count!=0)interdits++;un(f32(heure_));}
 else if(h==nat::WATER::GET_WATER_HEIGHT_NO_WAVES||h==nat::WATER::GET_WATER_HEIGHT){if(c->arg_count!=3)interdits++;if(mer_)*(float*)(uintptr_t)c->args[2]=mer_z+(h==nat::WATER::GET_WATER_HEIGHT?.3f:0);un(mer_);}
 else if(h==nat::PATH::GET_APPROX_FLOOR_FOR_POINT){float x,y;uint32_t u=(uint32_t)c->args[0];memcpy(&x,&u,4);u=c->arg_count>1?(uint32_t)c->args[1]:(uint32_t)(c->args[0]>>32);memcpy(&y,&u,4);lus_relief++;if(std::hypot(x-1500,y+800)>9000)hors_relief++;un(f32(sans_carte&&std::hypot(x-1500,y+800)>1||std::hypot(x-1500,y+800)>1500?NAN:x>2300?212.f:12.f));} // un plateau de 200 m a l'est ; au-dela de 1500 m, hors de la carte
 else if(h==nat::PATH::GET_APPROX_HEIGHT_FOR_POINT)un(f32(20));
 else if(h==nat::FIRE::ADD_EXPLOSION){explosions++;{uint32_t u=(uint32_t)c->args[1];memcpy(&z_dern,&u,4);}if(explosions==1){uint32_t u=(uint32_t)c->args[1];memcpy(&z_explosion,&u,4);}}
 else if(n=="PLAYER::PLAYER_PED_ID"){c->returns[0]=7;c->returns[1]=1;c->return_count=2;}
 else if(n=="ENTITY::GET_ENTITY_COORDS"){if(c->args[0]==7){if(avec_joueur)vec(c,1508,-800,42);else vec(c,1400,-800,30);}else if(foule&&c->args[0]>=1000){int i=int(c->args[0]%1000);vec(c,1400+float(i%20)*20-200,-800+float(i/20)*20-200,42);}else if(c->args[0]%10==2)vec(c,1800,-800,42);else vec(c,1510,-800,42);}
 else if(n=="ENTITY::_GET_ENTITIES_NEAR_POINT"){genre_demande=(int)c->args[4];un(3);}
 else if(n=="ITEMSETS::CREATE_ITEMSET")un(5);
 else if(n=="ITEMSETS::GET_ITEMSET_SIZE")un(foule?foule:3);
 else if(n=="ITEMSETS::GET_INDEXED_ITEM_IN_ITEMSET")un(genre_demande*(foule?1000:100)+c->args[0]);
 else if(n=="MISC::_GET_VEHICLE_FROM_INDEXED_ITEM"||n=="MISC::_GET_PED_FROM_INDEXED_ITEM"||n=="MISC::_GET_OBJECT_FROM_INDEXED_ITEM"){c->returns[0]=avec_joueur&&c->args[0]==100?7:c->args[0];c->returns[1]=1;c->return_count=2;}
 else if(h==nat::PED::_REQUEST_RAGDOLL_FOR_PED){chutes++;bool non=refuse&&c->args[0]==7;if(!non)au_sol.push_back(c->args[0]);un(!non);}
 else if(h==nat::PED::IS_PED_RAGDOLL)un(std::find(au_sol.begin(),au_sol.end(),c->args[0])!=au_sol.end());
 else if(n=="ENTITY::SET_ENTITY_ANGULAR_VELOCITY")rotations++;
 else if(n.find("_DENSITY_MULTIPLIER_THIS_FRAME")!=std::string::npos){densites++;uint32_t u=(uint32_t)c->args[0];memcpy(&densite,&u,4);}
 else if(n=="PHYSICS::ACTIVATE_PHYSICS")reveils++;
 else if(n=="ENTITY::DOES_ENTITY_EXIST")un(1);
 else if(n=="ENTITY::GET_ENTITY_VELOCITY")vec(c,0,0,0);
 else if(n=="ENTITY::SET_ENTITY_VELOCITY"){poussees++;if(foule&&!partis[c->args[0]]++){ordre.push_back({c->args[0],no_image});par_image++;}if(c->args[0]==7)vjoueur++;int g=(int)(c->args[0]/100),i=(int)(c->args[0]%100);if(g>=1&&g<=3){pg[g]++;if(i==2)loin[g]++;
   float x,y,z;uint32_t u=(uint32_t)c->args[2];memcpy(&x,&u,4);u=(uint32_t)(c->args[2]>>32);memcpy(&y,&u,4);u=(uint32_t)c->args[3];memcpy(&z,&u,4);vmax[g]=std::max(vmax[g],std::sqrt(x*x+y*y+z*z));}}
 return VISE_OK;}
static vise_hud_fn dessin;static std::string dessins;
static vise_status_t VISE_CALL reg_hud(void*,vise_hud_fn f,void*,vise_handle_t*h){dessin=f;*h={3,1};return VISE_OK;}
static vise_status_t VISE_CALL un_hud(void*,vise_handle_t){dessin=nullptr;return VISE_OK;}
static void note(const char*f,...){char b[600];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);dessins+=b;dessins+='\n';}
static void VISE_CALL d_rect(void*,float x,float y,float w,float h,float r,float g,float b,float a,float k){note("R;%g;%g;%g;%g;%g;%g;%g;%g;%g",x,y,w,h,r,g,b,a,k);}
static void VISE_CALL d_contour(void*,float x,float y,float w,float h,float r,float g,float b,float a,float k,float e){note("O;%g;%g;%g;%g;%g;%g;%g;%g;%g;%g",x,y,w,h,r,g,b,a,k,e);}
static void VISE_CALL d_ligne(void*,float x,float y,float w,float h,float r,float g,float b,float a,float e){note("L;%g;%g;%g;%g;%g;%g;%g;%g;%g",x,y,w,h,r,g,b,a,e);}
static void VISE_CALL d_texte(void*,float x,float y,vise_str_view_t t,float s,int32_t p,float r,float g,float b,float a,int32_t al){note("T;%g;%g;%g;%d;%g;%g;%g;%g;%d;%.*s",x,y,s,p,r,g,b,a,al,(int)t.len,t.data);}
static void VISE_CALL d_vieux(void*c,float x,float y,vise_str_view_t t,float s,float r,float g,float b,float a,int32_t al){d_texte(c,x,y,t,s*17,0,r,g,b,a,al);}
static void VISE_CALL d_mesure(void*,vise_str_view_t t,float s,int32_t p,float*w,float*h){int n=0;for(size_t i=0;i<t.len;i++)if((t.data[i]&0xC0)!=0x80)n++;*w=n*s*(p==2?.56f:.51f);*h=s;}
static void VISE_CALL d_degrade(void*,float x,float y,float w,float h,float r,float g,float b,float a,float R,float G,float B,float A,int32_t v){note("G;%g;%g;%g;%g;%g;%g;%g;%g;%g;%g;%g;%g;%d",x,y,w,h,r,g,b,a,R,G,B,A,v);}
static std::filesystem::path ou_dessins;
static void image_hud(const char*nom){if(!dessin)return;vise_draw_api_v1 d{};d.size=sizeof d;d.viewport_width=1280;d.viewport_height=720;d.draw_rect=d_rect;d.draw_rect_outline=d_contour;d.draw_line=d_ligne;d.draw_text=d_vieux;d.draw_text_px=d_texte;d.measure_text_px=d_mesure;d.draw_rect_gradient=d_degrade;
 dessins.clear();dessin(nullptr,&d);hud++;if(nom){std::ofstream o(ou_dessins/nom,std::ios::binary);o<<dessins;}}
// VISE avec images : convention=1 (vrai/faux) ou 0 (0 = succes, sinon une erreur), 2 = tout echoue
static int convention=1,cv_w=0,cv_h=0,cv_maj=0,cv_dessins=0;static std::vector<uint8_t> cv;
static int32_t cv_rend(bool ok){return convention==1?ok:ok&&convention==0?0:1;}
static uint32_t VISE_CALL cv_cree(void*,uint32_t w,uint32_t h){cv_w=w;cv_h=h;return 5;}
static int32_t VISE_CALL cv_change(void*,uint32_t id,const uint8_t*p,size_t n,uint32_t pas){bool ok=id==5&&n==size_t(cv_w)*cv_h*4&&pas==uint32_t(cv_w)*4;if(ok){cv.assign(p,p+n);cv_maj++;}return cv_rend(ok);}
static int32_t VISE_CALL cv_dessine(void*,uint32_t id,float,float,float,float,float,float,float,float){if(id==5)cv_dessins++;return cv_rend(id==5);}
static void VISE_CALL cv_detruit(void*,uint32_t){cv_w=0;}
static void menu_image(const char*nom,float W=1920,float H=1080){vise_draw_api_v1 d{};d.size=sizeof d;d.viewport_width=W;d.viewport_height=H;d.draw_rect=d_rect;d.draw_rect_outline=d_contour;d.draw_line=d_ligne;d.draw_text=d_vieux;d.draw_text_px=d_texte;d.measure_text_px=d_mesure;d.draw_rect_gradient=d_degrade;d.create_canvas=cv_cree;d.update_canvas=cv_change;d.draw_canvas=cv_dessine;d.destroy_canvas=cv_detruit;
 dessins.clear();dessin(nullptr,&d);if(!nom)return;std::ofstream o(ou_dessins/nom,std::ios::binary);o<<"P6\n"<<cv_w<<" "<<cv_h<<"\n255\n";for(size_t i=0;i<cv.size();i+=4)o.write((char*)&cv[i],3);}
static bool voit(const char*t){return dessins.find(t)!=std::string::npos;}
static void avance(float s){for(int i=0;i<int(s*30+.5f);i++){appels=par_image=0;no_image++;tick(nullptr,1/30.);pire_appels=std::max(pire_appels,appels);pire_par_image=std::max(pire_par_image,par_image);}}
static void frappe_touche(uint32_t vk){touche(nullptr,vk,1,0);touche(nullptr,vk,0,0);}
static void appui(){frappe_touche(0x76);avance(.1f);}
static void verifie(bool ok,const char*quoi){printf("%s %s\n",ok?"OK    ":"ECHEC ",quoi);if(!ok)echecs++;}
int main(int ac,char**av){
 std::filesystem::path asi=std::filesystem::absolute(ac>1?av[1]:"out/volumetriks.asi");
 {std::ofstream o(asi.parent_path()/"volumetriks.ini");o<<"Key=F7\nMenuKey=F3\nDelay=2\nCooldown=10\nNukeCooldown=10\nGroundWait=3\nPlumeDuration=30\nNukeDuration=40\nBombs=6\nSecondaryRings=1\nSoundVolume=0\nRemoveGameFx=2\nRemoveFireFx=2\nRemoveGunFx=2\nRemoveTireFx=2\n";}
 std::error_code ec;std::filesystem::copy(asi.parent_path().parent_path().parent_path()/"dist"/"volumetriks_sounds",asi.parent_path()/"volumetriks_sounds",std::filesystem::copy_options::recursive|std::filesystem::copy_options::overwrite_existing,ec);
 vise_host_api_v1 a{};a.size=sizeof a;a.abi_major=VISE_ABI_MAJOR;a.abi_minor=VISE_ABI_MINOR;a.log=journal;a.register_tick=reg_tick;a.unregister_tick=un_tick;a.query_capability=capacite;
 a.register_hud=reg_hud;a.unregister_hud=un_hud;ou_dessins=asi.parent_path();std::filesystem::remove(ou_dessins/"volumetriks_langue.txt");{std::ofstream o(ou_dessins/"volumetriks_options.txt");o<<"explosions 0\n";}a.invoke_native=natif;a.resolve_native_name=resoudre;a.register_key=reg_key;a.unregister_key=un_key;
 HMODULE m=LoadLibraryW(asi.c_str());if(!m){printf("chargement impossible %lu\n",GetLastError());return 1;}
 auto init=(vise_plugin_entry_fn)GetProcAddress(m,"vise_plugin_init");auto stop=(vise_plugin_shutdown_fn)GetProcAddress(m,"vise_plugin_shutdown");
 if(!init||!stop){printf("exports manquants\n");return 1;}vise_plugin_info_v1 info{};
 verifie(init(&a,&info)==VISE_OK&&tick&&touche,"chargement, tick et touche enregistres");
 for(int i=0;i<600&&!dit("sons");i++)Sleep(50);
 verifie(dit("sons : 19 fichiers charges sur 19"),"les 19 sons sont decodes et XAudio2 demarre");
 avance(3.5f);Sleep(400);image_hud("langue.txt");menu_image("m_langue.ppm");image_hud(nullptr);verifie(voit("Choose your language"),"premier lancement : le choix de la langue s'affiche");
 frappe_touche(VK_RIGHT);frappe_touche(VK_RETURN);image_hud(nullptr);
 {std::ifstream i(ou_dessins/"volumetriks_langue.txt");std::string l;i>>l;verifie(l=="en"&&!voit("Choose your language"),"anglais choisi et memorise");}
 // explosions coupees lors d'une partie precedente : rappel, puis Entree (et elle seule) les rallume
 {auto opt=[]{std::ifstream i(ou_dessins/"volumetriks_options.txt");std::string n;int v=-1;i>>n>>v;return n=="explosions"?v:-1;};
  avance(9);image_hud(nullptr);verifie(voit("explosions are off")&&voit("F3 > Setting"),"explosions coupees : rappel a l'ecran au lancement");
  frappe_touche(0x72);frappe_touche('2');frappe_touche(VK_RIGHT);frappe_touche(VK_LEFT);frappe_touche(VK_RIGHT);verifie(opt()==0,"reglages : les fleches ne changent plus une option");
  frappe_touche(VK_RETURN);verifie(opt()==1&&dit("option \"explosions\" allumee"),"reglages : Entree change l'option, note au journal");
  image_hud(nullptr);bool avant_=voit("Volumetric explosions");frappe_touche(VK_F4);image_hud(nullptr);verifie(avant_&&!voit("Volumetric explosions"),"F4 ferme le menu du mod");frappe_touche(VK_RETURN);verifie(opt()==1,"menu ferme : Entree ne change rien");}
 frappe_touche(0x72);Sleep(250);image_hud("menu_en.txt");verifie(voit("Atomik")&&voit("Setting")&&voit("F7: fire at waypoint")&&voit("Kaboom strike  -  6 bombs"),"menu : accueil en anglais");
 frappe_touche('2');for(int i=0;i<2;i++)frappe_touche(VK_UP);frappe_touche(VK_RIGHT);image_hud("menu_fr.txt");verifie(voit("Retirer les effets en cours")&&voit("Fumée de pneus")&&voit("Poussière de terre")&&voit("Fumée interactive"),"reglages : la ligne Langue repasse en francais");
 for(int i=0;i<4;i++)frappe_touche(VK_DOWN);frappe_touche(VK_RETURN);image_hud(nullptr);verifie(voit("NON")&&voit("Vapeur du chasseur"),"reglages : la fumee de pneus s'eteint");
 {int m=cv_maj;menu_image("m_reglages.ppm");menu_image(nullptr);verifie(cv_maj==m+1&&!voit("Fumée"),"menu en image : peint une seule fois tant que rien ne change");
  frappe_touche(VK_RETURN);frappe_touche(VK_BACK);menu_image("m_accueil.ppm");verifie(cv_maj==m+2&&cv_w==555&&cv.size()==size_t(cv_w)*cv_h*4,"menu en image : repeint quand il change");
  convention=0;menu_image(nullptr,2560,1440);verifie(!voit("Atomik")&&cv_w==740,"menu en image : l'autre convention de reponse est comprise");
  convention=1;frappe_touche('1');frappe_touche('1');frappe_touche(VK_RIGHT);frappe_touche(VK_LEFT);menu_image("m_atomik.ppm");image_hud("atomik_fr.txt");verifie(voit("20 kt")&&voit("6 bombes")&&voit("ENTRÉE : tirer")&&voit("ARMÉ"),"page Atomik : les deux bombes et leur puissance");
  frappe_touche('2');image_hud(nullptr);verifie(voit("ENTRÉE : armer"),"page Atomik : l'autre bombe est a armer");frappe_touche(VK_RETURN);menu_image("m_atomik2.ppm");frappe_touche(VK_BACK);image_hud(nullptr);verifie(voit("tirer sur le waypoint"),"retour a l'accueil");frappe_touche(0x72);}
 appui();avance(4);verifie(explosions==0,"sans waypoint : aucune explosion");
 waypoint=true;appui();avance(1);verifie(explosions==0,"delai respecte avant le largage");verifie(dit("son : airraid_siren_2.wav"),"sirene a la demande de frappe");verifie(densites==0,"circulation normale avant l'impact");
 avance(1.5f);verifie(explosions==0,"les bombes tombent avant d'exploser");
 avance(4);verifie(explosions==6+6*2,"frappe : 6 bombes et leurs 2 eclats chacune");verifie(std::abs(z_explosion-42.5f)<.01f,"altitude du sol utilisee");verifie(densites>0&&densite==0,"circulation a 0 des l'impact");verifie(dit("son : moab.mp3")&&dit("son : ex")&&dit("son : explosion_big"),"sons des impacts joues");verifie(pg[1]&&pg[2]&&pg[3],"souffle : pietons, vehicules et objets projetes");verifie(chutes>0&&reveils>0,"pietons mis au sol, objets reveilles");
 verifie(!loin[1]&&!loin[2]&&!loin[3],"frappe : rien n'est projete a 300 m");verifie(vmax[2]>20&&vmax[2]<vmax[3],"les objets volent plus fort que les vehicules");
 int avant=explosions;appui();avance(3);verifie(explosions==avant,"recharge : second appui ignore");
 avance(8);terrain=false;appui();avance(3);verifie(explosions==avant,"terrain absent : attente");avance(6);verifie(explosions>avant,"terrain absent : largage a l'altitude de secours");verifie(std::abs(z_dern-12.5f)<.01f,"altitude prise sur la carte, pas sur le joueur");
 terrain=true;avance(2);verifie(dit("altitude corrigee de +30.0"),"terrain charge ensuite : altitude corrigee");
 terrain=true;avance(2);avant=explosions;appui();avance(5);verifie(explosions>avant,"troisieme frappe pendant que les autres fument : acceptee");
 avance(40);
 // menu F3 : la fleche bas puis Entree choisit le nucleaire, sans tirer
 avant=explosions;frappe_touche(0x72);frappe_touche('1');frappe_touche(VK_UP);frappe_touche(VK_RETURN);frappe_touche(0x72);avance(4);verifie(explosions==avant,"menu F3 : choisir un type ne tire pas");
 for(int i=0;i<4;i++)pg[i]=loin[i]=0;
 appui();avance(1.95f);verifie(explosions==avant+1,"nucleaire : une detonation centrale d'abord");verifie(dit("son : nuclear_siren.wav")&&dit("son : nuke_init.mp3")&&!dit("son : abomb_big.mp3"),"nucleaire : sirene et eclair, le grondement n'est pas encore arrive");
 avance(3);Sleep(150);/* fil de calcul */verifie(dit("relief : 9216 points")&&dit("terrain de -")&&lus_relief>=9216&&!hors_relief,"nucleaire : relief releve autour du point zero");verifie(explosions==avant+1+30+1,"nucleaire : 30 explosions en anneaux et le front sur le joueur");
 appui();avance(1);verifie(explosions==avant+32,"un seul nucleaire a la fois");
 verifie(dit("son : abomb_big.mp3")&&dit("son : blast_wave.mp3"),"nucleaire : explosion entendue apres la distance");
 avance(8);verifie(loin[1]>=3&&loin[2]>=3&&loin[3]>=3,"nucleaire : projette aussi a 300 m");verifie(dit("onde nucleaire passee : 4 pieton(s), 3 vehicule(s), 3 objet(s)"),"nucleaire : chaque entite emportee une seule fois, le joueur aussi");
 avance(37);frappe_touche(0x72);frappe_touche('1');frappe_touche('2');frappe_touche(VK_LEFT);frappe_touche(VK_LEFT);frappe_touche(VK_RETURN);
 avant=explosions;avance(8);verifie(explosions==avant+4+4*2,"menu F3 : 4 bombes puis tir depuis le menu");
 verifie(souffle_portee(35,8)==70&&souffle_vitesse(20,35,22)<souffle_vitesse(20,70,22),"plus de puissance : plus loin et plus fort");
 // le personnage : jamais pousse tant qu'il n'est pas en chute
 verifie(rotations>0,"vehicules et objets partent en tournoyant");
 frappe_touche(VK_DOWN);avance(2);tout.clear();frappe_touche(0x72);frappe_touche('2');for(int i=0;i<3;i++)frappe_touche(VK_UP);frappe_touche(VK_RETURN);avance(.2f);verifie(dit("effets retires"),"reglages : retirer les effets");avance(12);
 avec_joueur=true;refuse=true;au_sol.clear();vjoueur=0;frappe_touche(0x72);frappe_touche('1');frappe_touche('2');frappe_touche(VK_RIGHT);frappe_touche(0x72);appui();avance(7);
 verifie(vjoueur==0&&dit("la chute n'a pas pris"),"chute refusee : le personnage n'est pas projete raide");
 avance(12);refuse=false;au_sol.clear();appui();avance(7);verifie(vjoueur>0&&dit("personnage en chute"),"en chute : le personnage est projete");
 image_hud("flash.txt");
 densites=0;avance(70);densites=0;avance(2);verifie(densites==0,"la circulation revient ensuite");
 // explosions du jeu : une voiture qui saute a 45 m du joueur, puis une grenade ailleurs
 auto compte=[](){size_t n=0,i=0;while((i=tout.find("explosion du jeu en (",i))!=std::string::npos){n++;i++;}return n;};
 verifie(compte()==0,"les explosions du mod ne sont pas prises pour celles du jeu");
 avec_joueur=false;avance(40);tout.clear();effaces=0;actives={{1440,-780,31}};avance(2);
 float x=0,y=0,z=0;{size_t i=tout.find("explosion du jeu en (");if(i!=std::string::npos)sscanf(tout.c_str()+i,"explosion du jeu en (%f, %f, %f)",&x,&y,&z);}
 verifie(compte()==1&&std::hypot(x-1440,y+780,z-31)<6,"explosion du jeu reperee au bon endroit, une seule fois");
 verifie(effaces>0,"particules d'origine retirees");
 actives.push_back({1350,-850,30});avance(2);verifie(compte()==2,"seconde explosion reperee pendant que la premiere dure");
 actives.clear();avance(5);actives={{1440,-780,31}};avance(2);verifie(compte()==3,"meme endroit plus tard : de nouveau reperee");
 actives={{1900,-800,30}};avance(2);verifie(compte()==3,"explosion hors de portee ignoree");
 {int c0=int(compte());effaces=0;for(int t:{2,3,8,10,57,13,48}){actives={{1440,-780,31,t}};avance(2);}verifie(int(compte())==c0&&effaces==0,"molotov, borne d'incendie, moteur, fumigene : pas d'explosion ajoutee");
  verifie(dit("type 57 (moteur de voiture)")&&dit("type 10 (borne d'incendie)"),"ces evenements sont nommes dans le journal");
  actives={{1440,-780,31,2}};avance(2);actives.push_back({1441,-779,31,5});avance(1);verifie(int(compte())==c0+1&&dit("taille 0.85 (types 20)"),"une voiture qui explose dans les flammes d'une molotov est bien vue");
  actives={{1440,-780,31,2}};avance(5);actives.push_back({1441,-779,31,38});avance(1);verifie(int(compte())==c0+2,"puis une roquette au meme endroit aussi");actives.clear();avance(20);actives={{1440,-780,31}};avance(2);actives.clear();avance(5);
  // molotov : flaque posee au sol, qui suit les feux du jeu
  sol_plat=true;c0=int(compte());tout.clear();interdits=0;effaces=0;nb_feux=0;actives={{1420,-790,42.2f,2}};avance(1);nb_feux=5;avance(3);
  verifie(dit("flaque de feu volumetrique, 8 foyers")&&dit("le jeu compte 5 feu(x)")&&!dit("explosion du jeu en"),"molotov : flaque de feu, sans explosion");verifie(effaces>60,"flammes d'origine retirees tant que ca brule");
  verifie(!interdits,"molotov : le jeu recoit exactement les valeurs attendues");
  actives.push_back({1440,-780,42,2});avance(1);actives.push_back({1430,-770,42,2});avance(1);actives.push_back({1410,-770,42,2});avance(1);verifie(!dit("recentes, feu du jeu garde"),"quatre molotov a la fois : aucune refusee");{int k=0;size_t i=0;while((i=tout.find("flaque de feu volumetrique",i))!=std::string::npos){k++;i++;}verifie(k==4,"molotov suivantes reperees pendant que les autres brulent");}
  actives.clear();nb_feux=0;avance(4);verifie(dit("molotov : eteinte apres"),"plus de feu dans le jeu : la flaque s'eteint");avance(8);effaces=0;avance(1);verifie(!effaces,"puis plus rien n'est retire");
  sol_plat=false;tout.clear();avance(1);actives={{1420,-790,42.2f,2}};avance(1);verifie(dit("pas de sol dessous, feu du jeu garde"),"molotov sans sol dessous : feu du jeu garde");actives.clear();avance(3);
  // rafale : 30 explosions encore actives a la fois, a 9 m les unes des autres au plus pres
  tout.clear();actives.clear();for(int i=0;i<30;i++){actives.push_back({1385.f+(i%6)*11,-835.f+(i/6)*9,31,5});avance(.15f);}avance(1.2f);{int k=0;size_t i=0;while((i=tout.find("explosion du jeu en",i))!=std::string::npos){k++;i++;}printf("  rafale : %d reperees sur 30\n",k);verifie(k==30,"rafale de 30 explosions : toutes reperees, chacune une fois");}actives.clear();avance(18);
  // armes : chacune son effet
  tout.clear();actives={{1440,-780,31,0}};avance(1);verifie(dit("variante grenade"),"grenade : son effet");actives={{1400,-840,31,1}};avance(1);verifie(dit("variante bombe collante"),"bombe collante : son effet");
  tout.clear();actives={{1380,-740,31,0},{1381,-740,31,5}};avance(1);verifie(!dit("variante grenade")&&dit("explosion du jeu en"),"grenade sous une voiture qui saute : effet de la voiture");actives.clear();avance(16);
  // capot : seulement quand il passe d'intact a abime
  avec_joueur=true;tout.clear();interdits=0;avance(4);verifie(!dit("capot arrache"),"capots intacts : rien");capot_=200;avance(3);{size_t i=tout.find("capot arrache");verifie(i!=std::string::npos&&tout.find("capot arrache",i+1)==std::string::npos,"capot arrache : un jet de vapeur, une seule fois");}
  verifie(!interdits,"capot : le jeu recoit exactement les valeurs attendues");capot_=0;avec_joueur=false;avance(12);for(int i=0;i<3;i++){actives={{1440,-780,31}};avance(2);actives.clear();avance(5);}}
 // variantes : plusieurs differentes au fil des explosions
 {int vus=0;for(const char*s:{"classique","carburant","gerbe de terre","souffle rasant","grappe","champignon"})vus+=dit((std::string("variante ")+s).c_str());verifie(vus>=2,"les explosions du jeu changent de variante");}
 // un vehicule prend feu pres du joueur
 actives.clear();avec_joueur=true;avance(2);verifie(!dit("feu repere"),"rien ne brule : pas de fumee");
 effaces=0;feux={200};avance(2);verifie(dit("feu repere : 1 objet(s) en feu"),"objet en feu repere");verifie(effaces>10,"particules du feu retirees tant que ca brule");{mauvais_args=0;coule_=true;avance(1);verifie(dit("feu eteint par l'eau")&&eteints>0&&!mauvais_args,"objet en feu coule : le feu s'eteint");tout.clear();avance(4);verifie(!dit("feu repere"),"sous l'eau : le feu ne reprend pas");coule_=false;avance(2);verifie(dit("feu repere"),"objet encore en feu sorti de l'eau : la fumee revient");}
 feux.clear();avance(8);effaces=0;avance(2);verifie(effaces==0,"feu eteint : plus rien n'est retire");
  // fumee de pneus : le materiau sous les roues decide, pas le trace des routes
 {using namespace boom::pneus;using namespace boom::sols;auto j=[](const char*t){return vise::game::joaat32(t);};
  tout.clear();au_volant=true;vitesse=15;auto attendre=[&](uint32_t m){materiau=m;avance(.3f);Sleep(300);avance(1);};
  attendre(0x3147D27C);verifie(os_demandes==4,"les quatre roues sont demandees par leur nom");verifie(dit("0x3147D27C = road_tarmac_old, traite comme route"),"bitume de la video reconnu");
  attendre(0x1DEA481B);verifie(dit("terrain_grass_lush, traite comme herbe"),"herbe reconnue");attendre(joaat("terrain_dirt_dry"));verifie(dit("terrain_dirt_dry, traite comme terre"),"terre jamais rencontree : nom retrouve en jeu");
  attendre(0xABCD1234);verifie(dit("0xABCD1234 inconnu, traite comme route"),"sol inconnu : jamais de poussiere");
  attendre(joaat("terrain_sand_loose"));verifie(dit("terrain_sand_loose, traite comme sable"),"sable reconnu");chaussee=false;attendre(0x259403B4);verifie(dit("0x259403B4 inconnu, traite comme sable"),"sol inconnu au milieu de la plage : sable");chaussee=true;attendre(0x58F8DA94);verifie(dit("0x58F8DA94 inconnu, traite comme sable"),"sol inconnu sur une piste de la plage : sable");avance(11);verifie(dit("sable 100 %, sols sable sable sable sable"),"les quatre roues sur le sable");avance(55);tout.clear();avance(15);verifie(!dit("pneus :"),"sol inconnu longtemps apres le sable : route");tout.clear();attendre(joaat("terrain_sand_loose"));attendre(0);verifie(dit("dernier sol connu garde (sable)"),"plage : sans materiau, le sable reste du sable");verifie(dit("ne donne pas de materiau")&&sondes>50&&!mauvais_args,"sans materiau : les fonctions du jeu recoivent le bon nombre de valeurs");effaces=0;avance(.5f);verifie(effaces>=4*10,"au volant : particules du jeu retirees autour des roues");vitesse=0;avance(.1f);effaces=0;avance(.5f);verifie(effaces==0,"a l'arret : rien n'est retire autour des roues");vitesse=15;au_volant=false;avance(1);
  // quelles roues fument : traction, propulsion, pneu eclate
  {tout.clear();au_volant=true;chaussee=true;materiau=joaat("road_tarmac_old");vitesse=0;veh_=20;patine_av=true;avance(14);verifie(dit("roues motrices : avant"),"traction : reconnue aux roues qui tournent");verifie(dit("gomme avant 1.00 1.00 arriere 0.00 0.00"),"traction : la fumee sort des roues avant seulement");
   tout.clear();creve_=0;avance(12);verifie(dit("pneus eclates : 0 -> avant 1 0, arriere 0 0"),"pneu avant gauche eclate : vu");verifie(dit("gomme avant 0.00 1.00 arriere 0.00 0.00"),"pneu eclate : il ne fume plus, l'autre continue");
   tout.clear();creve_=-1;veh_=21;patine_av=false;patine_ar=true;avance(14);verifie(dit("roues motrices : arriere")&&dit("gomme avant 0.00 0.00 arriere 1.00 1.00"),"propulsion : la fumee sort des roues arriere");
   tout.clear();creve_=5;avance(12);verifie(dit("gomme avant 0.00 0.00 arriere 1.00 0.00"),"pneu arriere droit eclate : il ne fume plus");
   tout.clear();creve_=-1;avance(1);verifie(dit("pneus eclates : aucun"),"pneu repare : vu");veh_=22;patine_av=true;avance(14);verifie(dit("roues motrices : les quatre")&&dit("gomme avant 1.00 1.00 arriere 1.00 1.00"),"quatre roues motrices : elles fument toutes");
   tout.clear();veh_=20;patine_ar=false;avance(1);verifie(!dit("roues motrices"),"modele deja vu : ses roues motrices sont retenues");verifie(!interdits,"roues : le jeu recoit exactement les valeurs attendues");patine_av=false;veh_=9;au_volant=false;avance(22);tout.clear();}
  // pneus qui eclatent
  {bool av=avec_joueur;avec_joueur=true;tout.clear();interdits=0;auto nb=[]{int n=0;size_t i=0;while((i=tout.find("pneu eclate :",i))!=std::string::npos){n++;i++;}return n;};
   avance(4);verifie(nb()==0,"pneus intacts : rien");creves200=2;avance(2);verifie(nb()==1&&dit("roue 1"),"pneu creve : un eclatement, une seule fois");creves200=2|17;avance(2);verifie(nb()==3&&dit("roue 4")&&dit("roue 0")&&!dit("roue 6"),"deux autres pneus : un eclatement chacun, pas de doublon");
   creves200=0;avance(2);creves200=2;avance(2);verifie(nb()==4,"pneu change puis creve : de nouveau");verifie(!interdits,"pneus : le jeu recoit les valeurs attendues");
   avec_joueur=false;avance(20);tout.clear();avec_joueur=true;avance(4);verifie(nb()==0,"voiture deja crevee quand on arrive : rien");creves200=0;avance(2);avec_joueur=av;}
  // explosions dans l'eau
  {bool av=avec_joueur;avec_joueur=false;tout.clear();interdits=0;actives.clear();avance(35);tout.clear();mer_=true;mer_z=32;
   actives={{1440,-780,31,0}};avance(1);verifie(dit("variante gerbe d'eau, dans l'eau"),"grenade sous l'eau : gerbe");
   actives.clear();avance(4);tout.clear();actives={{1440,-780,31.8f,5}};avance(1);verifie(dit("dans l'eau")&&!dit("gerbe d'eau"),"voiture a flot : boule de feu, pas de gerbe");
   actives.clear();avance(4);tout.clear();mer_z=45;actives={{1440,-780,31,5}};avance(1);verifie(dit("variante gerbe d'eau"),"voiture coulee : gerbe");
   actives.clear();avance(4);tout.clear();mer_z=20;actives={{1440,-780,31,0}};avance(1);verifie(dit("en l'air")&&!dit("dans l'eau"),"au-dessus de la mer, loin de l'eau : en l'air");
   actives.clear();avance(20);tout.clear();mer_z=44;appui();avance(8);verifie(dit("frappe dans l'eau"),"frappe aerienne en mer : colonnes d'eau");
   mer_=false;avance(20);tout.clear();appui();avance(8);verifie(dit("detonation")&&!dit("frappe dans l'eau"),"frappe a terre : inchangee");verifie(!interdits,"eau et heure : bons arguments");avance(40);avec_joueur=av;}
  // lumiere
  {using namespace boom;using namespace boom::soleil;V a=estimer(.27f),m=estimer(.5f),s=estimer(.73f),l=estimer(0.f);verifie(a.x>.8f&&a.z<.2f&&m.z>.9f&&m.y<0&&s.x<-.8f&&s.z<.2f&&l.z>.9f,"soleil estime : est le matin, haut a midi, ouest le soir");
   Ciel mi=ciel_de(m,false),so=ciel_de(s,false),nu=ciel_de(l,true);verifie(so.soleil.z<mi.soleil.z*.7f&&nu.soleil.z>nu.soleil.x&&std::abs(len(so.dir)-1)<.001f,"couleurs : orangee le soir, froide sous la lune");
   Ciel c=mi;for(int i=0;i<300;i++)suivre(c,so,1/30.f);verifie(len(c.dir-so.dir)<.01f,"passage en douceur");verifie(!valider({0,0,0})&&!valider({3,0,0})&&!valider({NAN,0,1})&&valider({0,.6f,-.8f})->z>0,"direction invalide refusee");
   heure_=.9f;tout.clear();avance(1);verifie(dit("lumiere : lune"),"la nuit : lune");heure_=.5f;
   chercher();verifie(etat==3&&!lire(),"autre programme : rien n'est lu");
   if(auto*im=getenv("IMAGE_JEU")){HMODULE h=LoadLibraryExA(im,nullptr,DONT_RESOLVE_DLL_REFERENCES);DWORD anc;float*v=(float*)((uint8_t*)h+LUMIERE);verifie(h&&VirtualProtect(v,16,PAGE_READWRITE,&anc),"image du jeu chargee");
    double t0=double(GetTickCount64());chercher();v[0]=.6f;v[1]=0;v[2]=.8f;auto d=lire();verifie(etat==2&&d&&std::abs(d->x-.6f)<1e-5f&&std::abs(d->z-.8f)<1e-5f,"direction lue dans la vraie image du jeu");printf("  recherche : %.0f ms\n",double(GetTickCount64())-t0);FreeLibrary(h);}}
  // ce que montrent les accidents et les pneus : ni boule de feu, ni particule noire
  {using namespace boom;Reglages g;auto formes=[&](float force,float age){Tir t;t.id=5;t.n=1;t.style[0]=ACCIDENT;t.sens[0]={0,-1,0};t.sens[1]={};t.force[0]=force;t.force[1]=.8f;t.echelle=.12f;t.duree=7;t.age=age;t.dir={};static Formes F;F=Formes{};former(F,0,t,g);return F;};
   auto compte=[](const Formes&F,auto q){int n=0;for(int i=0;i<F.ne;i++)n+=q(F.e[i]);return n;};auto feu=[](const Etincelle&e){return e.chaud>0;};auto noir=[](const Etincelle&e){return e.chaud==0;};
   auto petit=formes(4.5f,.12f),gros=formes(14,.12f),apres=formes(14,3),fini=formes(14,7.1f);
   verifie(!compte(petit,feu)&&petit.ne>5,"petit accrochage : du verre, aucune etincelle");verifie(compte(gros,feu)>8&&gros.ne>50,"gros choc : etincelles et beaucoup de debris");
   verifie(!compte(petit,noir)&&!compte(gros,noir),"accident : aucune particule noire");verifie(gros.n[0].lueur==0&&gros.n[0].coup==0&&gros.n[0].poussiere==0&&gros.n[0].anneau==0,"accident : ni eclair, ni boule, ni anneau");
   bool sol=true;for(int i=0;i<apres.ne;i++)sol&=apres.e[i].p.z>=0&&apres.e[i].p.z<.03f;verifie(apres.ne>30&&!compte(apres,feu)&&sol,"trois secondes plus tard : le verre est par terre");verifie(fini.ne==0,"puis il disparait");
   Tir p;p.touche=p.pneu=true;p.n=1;p.force[0]=1;p.age=.1f;p.type=TIR;Formes F;eclats(F,p);verifie(F.ne==0,"pneu qui eclate : aucun morceau noir");
   using namespace boom::pneus;Grains gr;for(int k=0;k<60;k++)for(int r=0;r<4;r++){gr.lancer(1/60.f,r,{},{0,1,0},{1,0,0},{0,9,0},GOMME,1,1);gr.lancer(1/60.f,r,{},{0,1,0},{1,0,0},{0,9,0},N_BETON,1,1);}verifie(gr.g.empty(),"derapage sur la route ou le beton : aucune miette noire");}
  // accidents : la detection seule, a 30 puis 60 images par seconde
  {using namespace boom;using namespace boom::accident;for(float ips:{30.f,60.f}){float dt=1/ips;auto jouer=[&](auto vit,float duree,bool excuse=false,float saut=0){Detecteur d;std::vector<Choc> r;V p{100,200,5};float t=0;for(;t<duree;t+=dt){V v=vit(t);p=p+v*dt;if(saut>0&&t>1&&t<1+dt)p.x+=saut;if(auto k=d.voir(dt,{p,{1,0,0},{0,1,0},.9f,2.2f},v,excuse))r.push_back(*k);}return r;};
    auto mur=jouer([](float t){return V{0,t<1?20.f:t<1.07f?20-(t-1)*310:-1.7f,0};},3);verifie(mur.size()==1&&mur[0].cote==1&&mur[0].force>19&&mur[0].force<24&&mur[0].sens.y<-.99f,"mur de face a 72 km/h : un seul choc, devant");
    verifie(std::abs(mur.empty()?0:mur[0].ou.x-100)<.1f,"mur de face : point touche au milieu du pare-chocs");
    auto flanc=jouer([](float t){return V{t<1?0.f:6.f*std::exp(-(t-1)*2),15,0};},3);verifie(flanc.size()==1&&flanc[0].cote==0&&flanc[0].sens.x>.99f,"percute par la gauche : choc sur le flanc");
    auto arr=jouer([](float t){return V{0,t<1?3.f:11.f,0};},3);verifie(arr.size()==1&&arr[0].cote==-1,"percute par l'arriere : choc derriere");
    verifie(jouer([](float t){return V{0,std::max(0.f,40-t*15),0};},4).empty(),"freinage a fond : pas un accident");
    verifie(jouer([](float t){return V{30*std::sin(t*.5f),30*std::cos(t*.5f),0};},6).empty(),"virage a fond : pas un accident");
    verifie(jouer([](float t){return V{0,20,t<1?-9.f:0.f};},3).empty(),"retomber d'un saut : pas un accident");
    verifie(jouer([](float t){return V{0,t<1?20.f:0.f,0};},3,false,300).empty(),"voiture replacee ailleurs par le jeu : pas un accident");
    verifie(jouer([](float t){return V{t<1?0.f:12.f,0,0};},3,true).empty(),"poussee par une explosion : pas un accident");}
   Radiateur r;r.choc({{},{0,-1,0},20,1},true);float d0=r.debit();for(int i=0;i<200;i++)r.avancer(.1f);float d1=r.debit();for(int i=0;i<600;i++)r.avancer(.1f);verifie(d0>.9f&&d1>.3f&&d1<d0&&r.debit()==0,"radiateur : fort jet, puis il se vide");
   r={};r.choc({{},{0,1,0},20,-1},true);verifie(r.debit()==0,"choc arriere, moteur devant : radiateur intact");}
  // puis dans le jeu simule
  {tout.clear();interdits=0;au_volant=true;veh_=9;vitesse=0;avance(3);vitesse=16;avance(4);tout.clear();vitesse=0;avance(1);verifie(dit("accident : 58 km/h perdus, touche devant"),"accident en jeu : nuage au point de choc");
   size_t i=tout.find("accident :");verifie(i!=std::string::npos&&tout.find("accident :",i+1)==std::string::npos&&dit("radiateur"),"accident : un seul nuage, radiateur creve");verifie(!interdits,"accident : aucune valeur inattendue donnee au jeu");au_volant=false;avance(70);}
  // moteur abime
  {tout.clear();au_volant=true;vitesse=0;veh_=23;avance(3);verifie(dit("moteur : sante 1.00, fumee 0 %"),"moteur neuf : pas de fumee");
   tout.clear();sante_=.45f;effaces=0;avance(3);verifie(dit("moteur : sante 0.45, fumee")&&!dit("fumee 0 %")&&dit("noirceur 0 %")&&dit("sortie engine"),"moteur touche : vapeur claire");
   tout.clear();sante_=.05f;avance(2);verifie(dit("fumee 100 %")&&dit("noirceur 100"),"moteur presque mort : fumee noire");au_volant=false;tout.clear();sante_=.2f;avance(2);verifie(dit("moteur : sante 0.20"),"a pied : la voiture quittee continue de fumer");
   sante_=1;veh_=9;avance(24);tout.clear();verifie(!interdits,"moteur : le jeu recoit exactement les valeurs attendues");}
  {using boom::pneus::panne;verifie(panne(1).debit==0&&panne(.6f).debit==0&&panne(.5f).debit>.3f&&panne(.5f).suie==0&&panne(0).debit==1&&panne(0).suie==1&&panne(1000).debit==0&&panne(NAN).debit==0,"moteur : vapeur puis fumee noire selon les degats");}
  // avion
  {veh_=23;au_volant=true;avance(.3f);veh_=9;tout.clear();avion_=true;auto voler=[&](float s_,float w){for(int i=0;i<int(s_*30+.5f);i++){av_cab+=w/30;av_pos=av_pos+boom::V{0,std::cos(av_cab),std::sin(av_cab)}*(av_v/30);avance(1/30.f);}};
   voler(3,0);verifie(dit("aile mesuree sur le modele")&&dit("bord d'attaque 0.")&&dit("hauteur 0.3 a 0.3"),"avion : l'aile est mesuree sur le modele");voler(8,0);verifie(dit("condensation 0 %"),"avion en palier : pas de condensation");
   tout.clear();voler(1.5f,.42f);voler(9,0);verifie(dit("condensation 100 %")||dit("condensation 9"),"avion cabre : condensation");verifie(!dit("accident :"),"avion en virage serre : pas un accident");tout.clear();av_v=30;voler(10,.42f);verifie(!dit("condensation 1"),"avion lent : pas de condensation");av_v=130;au_volant=false;avance(3);tout.clear();MODELE=913;au_volant=true;voler(12,.42f);verifie(dit("pas un avion de chasse")&&!dit("condensation 1")&&!dit("condensation 9"),"avion civil : pas de condensation");au_volant=false;avion_=false;avance(3);}
  // tirs
  tout.clear();effaces=0;materiau=joaat("concrete");tire=true;avance(1);tire=false;verifie(dit("arme : canon gun_muzzle")&&dit("famille group_rifle"),"arme reconnue");verifie(dit("premier tir : canon a"),"tir repere");
 verifie(effaces>10,"particules du tir retirees");
  {bool droit=true;for(float a:{0.f,1.5708f,3.1416f,-2.f}){cap_cam=a;avance(1);tir_vers={};tire=true;avance(.3f);tire=false;droit&=boom::len(tir_vers-boom::V{-std::sin(a)*.9962f,std::cos(a)*.9962f,-.0872f})<.01f;}cap_cam=0;verifie(droit,"tir : la balle suit la visee dans toutes les directions, vers le sol aussi");}
  verifie(dit("impact : balle non confirmee"),"impact : une balle non confirmee par le jeu est notee");
  {arme_id=0;avance(12);verifie(echelle_impact==1,"arme rangee : les impacts du jeu gardent leur taille");arme_id=21;avance(.04f);verifie(echelle_impact<.02f,"nouvelle arme en main, sans viser : la bouffee du jeu est deja reduite");
   avance(30);verifie(echelle_impact<.02f,"arme gardee en main sans tirer : elle le reste");arme_id=0;avance(.5f);verifie(echelle_impact<.02f,"pendant l'echange d'arme : toujours reduite");arme_id=22;avance(.04f);verifie(echelle_impact<.02f,"arme suivante : reduite avant la premiere balle");
   vise_=true;avance(.1f);verifie(echelle_impact<.02f,"en joue : la bouffee du jeu est reduite avant le tir");mauvais_args=0;impact_reel={1508,-780,42};effaces=0;
   tire=true;avance(.1f);tire=false;avance(.4f);verifie(!mauvais_args,"impact : le jeu recoit le bon nombre de valeurs");vise_=false;impact_reel={};arme_id=0;avance(12);verifie(echelle_impact==1,"apres le tir : taille des impacts rendue au jeu");arme_id=11;}
  {avance(4);tout.clear();balle_voiture=true;tire=true;avance(.05f);creves200=2;avance(.08f);tire=false;verifie(dit("pneu eclate : roue 1")&&dit("sous une balle"),"balle dans un pneu : eclatement en moins d'un dixieme de seconde");balle_voiture=false;creves200=0;avance(2);}
  {avance(8);tout.clear();arme_id=12;sans_os=true;tire=true;avance(.5f);tire=false;verifie(dit("0.80 x 0.04 x 0.20 m, canon calcule d'apres le modele"),"arme sans os : dimensions du modele utilisees");verifie(au_canon>0,"arme sans os : fumee au bout du canon, au centimetre");
   avance(8);arme_id=13;groupe="group_thrown";tout.clear();effaces=0;tire=true;avance(.5f);tire=false;verifie(dit("famille group_thrown")&&effaces==0,"grenade : pas de fumee de canon");arme_id=11;sans_os=false;groupe="group_rifle";}
  avance(3);effaces=0;avance(1);verifie(effaces==0,"apres le tir : plus rien n'est retire");
  {using namespace boom::armes;Armes a;uint64_t id=1;auto ec=eclat_de("concrete");for(int i=0;i<20;i++){a.avancer(.1f);a.tirer({0,0,1},{1,0,0},1,id);a.toucher({9,i*.02f,1},{-1,0,0},1,ec,id);}
   verifie(a.nuages.size()==2&&a.canon()->nombre()==8,"rafale au meme endroit : un volume au canon, un a l'impact");a.nuages.clear();bool garde=true;for(int i=0;i<30;i++){a.avancer(.1f);a.toucher({9,3.f*i+3,1},{-1,0,0},1,ec,id);garde&=a.nuages.size()<=8&&int(a.nuages.size())>=std::min(i+1,5);}verifie(garde,"impacts eparpilles : cinq zones vivantes, huit au plus");
   a.nuages.clear();a.toucher({0,0,0},{0,0,1},1,ec,id);a.toucher({.3f,0,.02f},{0,0,1},1,ec,id);bool une=a.nuages.size()==1;a.toucher({.4f,0,.3f},{-1,0,0},1,ec,id);verifie(une&&a.nuages.size()==2,"impacts : un mur et le sol n'ont pas le meme nuage");
   for(int i=0;i<75;i++)a.avancer(.1f);verifie(a.nuages.empty(),"la fumee des tirs finit par disparaitre");}
  verifie(deviner(0x1DEA481B)=="terrain_grass_lush"&&deviner(joaat("road_asphalt_wet"))=="road_asphalt_wet"&&deviner(0x12345678).empty(),"nom d'un materiau retrouve a partir de son code");
  verifie(lire_nom("road_concrete_slabs").terre==0&&lire_nom("road_tarmac_dusty").terre==0&&lire_nom("terrain_mixed_gravel_grass").terre>.5f&&lire_nom("terrain_dirt_dry").terre==1&&lire_nom("terrain_sand_loose").terre>1&&lire_nom("terrain_concrete").terre==0,"nature lue dans le nom : jamais de poussiere sur une route");
  Etat e;e.avant={0,1,0};e.vitesse={0,20,0};e.roue={boom::V{-.8f,1.3f,0},boom::V{.8f,1.3f,0},boom::V{-.8f,-1.3f,0},boom::V{.8f,-1.3f,0}};
  verifie(!emettre(e).active(),"tout droit sur la route : rien");e.vitesse={4,45,0};verifie(!emettre(e).active(),"160 km/h dans une grande courbe : rien");e.vitesse={9,9,0};auto q=emettre(e);verifie(q.glisse[2]>.9f&&q.glisse[0]==0&&q.terre[2]==0,"glissade sur la route : gomme aux roues arriere seulement");
  e.sol.fill(TERRE);q=emettre(e);verifie(q.glisse[2]==0&&q.terre[2]>1&&q.terre[0]>0,"glissade sur la terre : poussiere, pas de gomme");e.vitesse={0,20,0};q=emettre(e);verifie(q.terre[3]>.6f&&q.terre[0]<q.terre[3],"tout droit sur la terre : poussiere, plus a l'arriere");
  e.sol[2]=ROUTE;q=emettre(e);verifie(q.terre[2]==0&&q.terre[3]>.6f,"une roue sur le bitume, l'autre sur le bas-cote");e.sol[2]=TERRE;e.pluie=1;verifie(emettre(e).terre[3]<.15f,"sous la pluie : presque plus de poussiere");e.pluie=0;e.air=1;verifie(!emettre(e).active(),"en l'air : rien");
  e.air=0;e.sol.fill(ROUTE);e.vitesse={};e.burnout=true;verifie(emettre(e).glisse[3]==1,"burnout sur place : fumee pleine");
  {e.motrices=1;q=emettre(e);bool av=q.glisse[0]==1&&q.glisse[2]==0&&q.jets[0]>.5f&&q.jets[2]==0;e.vitesse={9,9,0};e.burnout=false;q=emettre(e);verifie(av&&q.glisse[2]>.9f&&q.glisse[0]==0,"traction : patinage a l'avant, derapage a l'arriere");e.motrices=2;
   e.creve={true,true,true,true};q=emettre(e);bool rien=!q.active()&&q.jets[2]==0;e.sol.fill(BETON);rien&=!emettre(e).active();e.sol.fill(TERRE);q=emettre(e);verifie(rien&&q.glisse[2]==0&&q.terre[2]>0,"jantes nues : rien sur le dur, la terre vole encore");e.creve={};e.sol.fill(ROUTE);e.vitesse={};e.burnout=true;
   Motrices mo;auto lire=[&](float av_,float ar_,bool deg){std::array<std::optional<boom::V>,4> r;float u=deg?57.29578f:1;for(int i=0;i<4;i++)r[i]=boom::V{std::remainder(i<2?av_:ar_,6.2831853f)*u,.02f*u,1.57f*u};return mo.voir(r);};
   bool ok_=true;for(bool deg:{false,true}){mo={};for(int i=0;i<12;i++)lire(i*1.1f,.05f*i,deg);ok_&=mo.etat==1;mo={};for(int i=0;i<12;i++)lire(0,i*2.7f,deg);ok_&=mo.etat==2;for(int i=0;i<12;i++)lire(.1f*i,.1f*i,deg);ok_&=mo.etat==2;mo={};for(int i=0;i<60;i++)lire(i*(i/10%2?1.3f:.02f),i*1.7f,deg);ok_&=mo.etat==3;}verifie(ok_,"roues motrices : radians ou degres, une roue qui roule doucement ne compte pas");}
  { // ce que les pneus projettent, selon la surface
   e.burnout=false;e.pluie=0;e.vitesse={9,9,0};e.sol.fill(BETON);auto b=emettre(e);verifie(b.nature[2]==N_BETON&&b.glisse[2]>.5f&&b.terre[2]>0&&b.terre[2]<.3f,"beton : gomme et voile pale");
   e.sol.fill(ROUTE);b=emettre(e);verifie(b.nature[2]==GOMME&&b.terre[2]==0&&b.jets[2]>.3f&&b.jets[0]==0,"bitume : miettes de gomme a l'arriere seulement");
   const Sol so[]={TERRE,SABLE,HERBE,GRAVIER,BOUE,NEIGE};const int na[]={N_TERRE,N_SABLE,N_HERBE,N_GRAVIER,N_BOUE,N_NEIGE};bool bien=true;for(int i=0;i<6;i++){e.sol.fill(so[i]);b=emettre(e);bien&=b.nature[2]==na[i]&&b.jets[2]>.5f&&b.glisse[2]<.11f;}verifie(bien,"chaque sol meuble a ses projections, sans fumee de gomme");
   e.sol.fill(TERRE);e.pluie=1;b=emettre(e);verifie(b.nature[2]==N_BOUE,"terre sous la pluie : boue");
   e.sol.fill(ROUTE);e.vitesse={0,30,0};b=emettre(e);verifie(b.nature[3]==N_EAU&&b.jets[3]>.5f&&b.terre[3]>.5f&&b.glisse[3]==0,"route mouillee, tout droit : embruns");e.pluie=0;b=emettre(e);verifie(!b.active()&&b.jets[3]==0,"route seche, tout droit : rien");
   e.vitesse={};e.sol.fill(GRAVIER);b=emettre(e);verifie(b.jets[2]==0,"a l'arret : rien ne part");
   verifie(!strcmp(lire_nom("road_concrete_slabs").nom,"beton")&&!strcmp(lire_nom("road_tarmac").nom,"route"),"beton et bitume distingues");
   Grains gr;boom::V av{0,1,0},dr{1,0,0},vi{0,14,0};int mx=0;bool sous=false,fini=true,arr=true;for(int n=0;n<600;n++){float dt=n%7?.02f:.05f;gr.avancer(dt,5);size_t a=gr.g.size();for(int k=0;k<4;k++)gr.lancer(dt,k,{0,0,5.02f},av,dr,vi,Nature(n/75%NB_NATURES),1.5f,1);
    for(size_t i=a;i<gr.g.size();i++)arr&=gr.g[i].v.y<vi.y&&gr.g[i].v.z>=0;for(auto&q:gr.g){sous|=q.p.z<4.9f;fini&=boom::bon(q.p)&&boom::bon(q.v);}mx=std::max(mx,int(gr.g.size()));}
   verifie(mx>30&&mx<=NB_GRAINS&&!sous&&fini&&arr,"projections : bornees, au-dessus du sol, vers l'arriere");for(int n=0;n<200;n++)gr.avancer(.02f,5);verifie(gr.g.empty(),"projections : toutes retombees");}
  boom::Souffle o;float t=0;for(int i=1;i<20;i++){o.age=i/30.f;t+=boom::souffle_part(o,1/30.f);}verifie(std::abs(t-1)<.01f,"onde d'explosion : recue une fois en tout, quel que soit le pas");}
  // front nucleaire : contact, ordre, retardataires
 {using namespace boom::jeu;using V=boom::V;const float tol=1.6f;auto vu=[&](auto sol,V p){return appui_de(sol,p,tol);}; // ce qui porte une explosion
  auto plat=[](float,float){return 10.f;};auto a=vu(plat,{0,0,10.8f});verifie(!a.air&&std::abs(a.z-10)<.01f,"altitude : au sol, l'effet se pose sur la surface");
  verifie(vu(plat,{0,0,13}).air&&std::abs(vu(plat,{0,0,13}).hauteur-3)<.01f,"altitude : a 3 m du sol, c'est en l'air");
  verifie(vu([](float x,float y){return std::hypot(x,y)<.3f?14.f:10.f;},{0,0,14}).air,"altitude : en haut d'un poteau, c'est en l'air");
  verifie(vu([](float x,float y){return std::hypot(x,y)<1.2f?14.f:10.f;},{0,0,14}).air,"altitude : sur un petit panneau, c'est en l'air");
  verifie(vu([](float x,float){return x>0?30.f:10.f;},{0,0,20}).air,"altitude : contre une facade, c'est en l'air");
  a=vu([](float x,float){return x>-.1f?30.f:10.f;},{0,0,30.3f});verifie(!a.air&&a.z==30,"altitude : au bord d'un toit, c'est le toit qui porte");
  a=vu([](float x,float){return 10+x;},{0,0,10.4f});verifie(!a.air&&std::abs(a.z-10)<1,"altitude : sur une pente raide, c'est au sol");
  verifie(!vu([](float,float){return INFINITY;},{0,0,50}).air,"altitude : le jeu ne repond pas, on suppose le sol");
  verifie(vu([](float,float){return NAN;},{0,0,500}).air,"altitude : rien dessous, c'est en l'air");
  std::vector<Foyer> f;uint64_t n=1;ajouter(f,{0,0,10},14,3,8,n);verifie(ajouter(f,{1,0,14},14,3,8,n)&&!ajouter(f,{1,0,10.5f},14,3,8,n),"altitude : deux sols differents, deux volumes");
  float pire=0;int cher=0;for(int i=0;i<300;i++){V v{boom::hasard(i,1,5)*3.4f-1.7f,boom::hasard(i,2,5)*3.4f-1.7f,boom::hasard(i,3,5)*3.4f-1.7f},q{99,99,99};int e=120;affiner([&](V c,float r){return len(c-v)<=r;},{0,0,0},3.5f,e,q);pire=std::max(pire,len(q-v));cher=std::max(cher,120-e);}
  printf("position : erreur %.2f m au pire, %d questions\n",pire,cher);verifie(pire<.45f,"altitude : explosion situee a moins de 45 cm");}
 {using namespace boom::vague;Vague v;std::vector<boom::V> ou(6);for(int i=0;i<6;i++){ou[i]={300.f+i*100,0,0};v.ajouter(i+1,0,i%2?2:3);}verifie(!v.ajouter(1,0,3),"onde : une entite n'est surveillee qu'une fois");
  std::vector<std::pair<int,float>> t;int releves=0;auto pos=[&](const Cible&c)->std::optional<boom::V>{releves++;return ou[c.lo-1];};auto coup=[&](const Cible&c,float){t.push_back({int(c.lo),0});return true;};bool juste=true;
  for(int i=0;i<120;i++){float a=i/40.f,front=340*a;ou[5].x+=20/40.f;size_t avant_=t.size();v.avancer(a,front,{},60,16,pos,coup);for(size_t k=avant_;k<t.size();k++){float d=ou[t[k].first-1].x-CORPS;juste&=front>=d&&front-340/40.f<=d+1;}}
  bool rang=t.size()==6;for(size_t i=1;i<t.size();i++)rang&=t[i].first>t[i-1].first; // les plus proches du point zero d'abord
  verifie(rang&&juste,"onde : chaque objet part a l'image ou le front le touche, meme s'il roule");verifie(releves<250,"onde : positions relues seulement a l'approche du front");
  v.ajouter(50,0,3,1000);ou.resize(50);ou[49]={200,0,0};v.avancer(3,1020,{},60,16,pos,coup);verifie(t.size()==6&&v.tard==1,"onde : un objet apparu apres son passage ne bouge pas");
  Vague w;for(int i=0;i<200;i++)w.ajouter(i+1,1,3);auto tous=[](const Cible&)->std::optional<boom::V>{return boom::V{100,0,0};};auto oui=[](const Cible&,float){return true;};int n=0,k=0,pire=0;for(;k<40&&n<200;k++){int c=w.avancer(1+k/40.f,110,{},60,16,tous,oui);pire=std::max(pire,c);n+=c;}verifie(n==200&&pire<=16&&k==13,"onde : 200 objets touches d'un coup, 16 par image au plus");}
 {std::vector<boom::fluidite::Image> im(1000,{23,.5f,.3f,"feux"});im[10].duree=60;im[20]={55,9,.2f,"pneus"};auto t=boom::fluidite::resumer(im);verifie(t.find("2 a-coup(s) dont 60 ms")!=t.npos&&t.find("1 de son fait")!=t.npos&&t.find("(pneus)")!=t.npos,"fluidite : a-coups comptes et attribues");im.assign(1000,{23,1,1,""});verifie(boom::fluidite::resumer(im).empty(),"fluidite : rien a signaler, rien d'ecrit");}
 // foule de 400 entites par genre et bombe nucleaire a 100 m : travail par image borne
 {tout.clear();au_volant=false;avec_joueur=false;au_sol.clear();avance(45);tout.clear();foule=400;pire_appels=0;avance(3);printf("  au repos, foule de 1200 : %d appels au pire\n",pire_appels);verifie(pire_appels<1000,"foule au repos : le recensement est etale");
  frappe_touche(0x72);Sleep(20);frappe_touche('1');frappe_touche('1');frappe_touche(VK_RETURN);frappe_touche(0x72);if(!dit("frappe"))appui();partis.clear();ordre.clear();pire_par_image=pire_appels=0;avance(9);std::string bilan_=tout.substr(tout.find("onde nucleaire passee")==tout.npos?0:tout.find("onde nucleaire passee"),110);
  printf("  %d entites parties, %d par image au plus, %d appels au pire\n",int(partis.size()),pire_par_image,pire_appels);verifie(dit("onde nucleaire passee")&&partis.size()>=200&&[]{int g[4]{};for(auto&p:partis)if(p.first>=1000)g[p.first/1000]++;return g[1]>40&&g[2]>40&&g[3]>40;}(),"foule : le front projette pietons, vehicules et objets");verifie(pire_par_image<=17,"foule : jamais plus de 16 envols par image");verifie(pire_appels<1500,"foule : appels au jeu bornes pendant le passage du front");foule=0;
  avance(45);sans_carte=true;tout.clear();int ex=explosions;appui();avance(5);Sleep(150);verifie(explosions>ex&&dit("terrain suppose plat"),"carte des hauteurs muette : la bombe part quand meme, terrain suppose plat");sans_carte=false;}
 stop(&a);verifie(!tick&&!touche,"arret : tout est desenregistre");
 printf("%d echec(s)\n",echecs);return echecs!=0;}
