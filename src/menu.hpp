// Tout ce qui se dessine a l'ecran : eclair, message, menu F3 et choix de la langue.
// Appele dans la fonction d'affichage de VISE : aucune fonction du jeu ici.
#pragma once
#include <vise.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#include <memory>
#include <windows.h>
#include "images_menu.hpp"
namespace boom::ecran {

inline constexpr int NB_OPTIONS=12,NB_REGLAGES=NB_OPTIONS+3; // reglages : les options, retirer les effets, langue, retour
enum Page{ACCUEIL,REGLAGES,ATOMIK};
struct Vue{int langue=0,ligne=0,type=0,bombes=6;float kt=20;float depuis=1;int page=0,ligne_opt=0;bool opt[NB_OPTIONS]{};int ligne_atomik=0,touche=0x76,touche_menu=0x72,choix=-1;}; // choix >= 0 : premier lancement, choix de la langue

// ---------------------------------------------------------------- pinceau
struct P{const vise_draw_api_v1*d;float u,a; // a : opacite globale (apparition)
 bool px()const{return d->size>=offsetof(vise_draw_api_v1,measure_text_px)+sizeof(void*)&&d->draw_text_px&&d->measure_text_px;}
 bool deg()const{return d->size>=offsetof(vise_draw_api_v1,destroy_canvas)+sizeof(void*)&&d->draw_rect_gradient;}
 void rect(float x,float y,float w,float h,float r,float g,float b,float o,float rond=0)const{if(d->draw_rect)d->draw_rect(d->ctx,x,y,w,h,r,g,b,o*a,rond*u);}
 void contour(float x,float y,float w,float h,float r,float g,float b,float o,float rond,float ep)const{if(d->draw_rect_outline)d->draw_rect_outline(d->ctx,x,y,w,h,r,g,b,o*a,rond*u,ep*u);}
 void ligne(float x1,float y1,float x2,float y2,float r,float g,float b,float o,float ep)const{if(d->draw_line)d->draw_line(d->ctx,x1,y1,x2,y2,r,g,b,o*a,ep*u);}
 void degrade(float x,float y,float w,float h,float r0,float g0,float b0,float a0,float r1,float g1,float b1,float a1,bool vertical)const{
  if(deg())d->draw_rect_gradient(d->ctx,x,y,w,h,r0,g0,b0,a0*a,r1,g1,b1,a1*a,vertical?VISE_GRADIENT_VERTICAL:0);else rect(x,y,w,h,(r0+r1)/2,(g0+g1)/2,(b0+b1)/2,(a0+a1)/2);}
 // taille en pixels a 1080p ; graisse 0, 1 ou 2
 void texte(float x,float y,const char*t,float taille,int graisse,float r,float g,float b,float o=1,int al=VISE_TEXT_ALIGN_LEFT)const{
  vise_str_view_t s{t,strlen(t)};
  if(px())d->draw_text_px(d->ctx,x,y,s,taille*u,graisse,r,g,b,o*a,al);else if(d->draw_text)d->draw_text(d->ctx,x,y,s,taille*u/17,r,g,b,o*a,al);}
 float largeur(const char*t,float taille,int graisse)const{float w=0,h=0;vise_str_view_t s{t,strlen(t)};
  if(px())d->measure_text_px(d->ctx,s,taille*u,graisse,&w,&h);else if(d->measure_text){d->measure_text(d->ctx,s,taille*u/17,&w,&h);}
  return w>0?w:float(strlen(t))*taille*u*.5f;}
};

// ---------------------------------------------------------------- eclair
struct Eclair{double t0;float force;bool nucleaire;};
inline std::mutex mx_eclairs;inline std::vector<Eclair> eclairs;
inline void eclairer(double t,float force,bool nucleaire){if(force<=.02f)return;std::lock_guard g(mx_eclairs);eclairs.push_back({t,force,nucleaire});}
inline void eteindre(){std::lock_guard g(mx_eclairs);eclairs.clear();}
// opacite du voile blanc : une explosion nucleaire donne un double eclair (pic, creux, long second pic)
inline float profil(float t,bool nuc){if(t<0)return 0;if(!nuc)return std::exp(-t*13);
 if(t<.09f)return 1;if(t<.2f)return .5f;if(t<1.3f)return 1;return std::exp(-(t-1.3f)/1.25f);}

inline void dessiner_eclairs(const P&p,double maintenant){
 float W=p.d->viewport_width,H=p.d->viewport_height;std::lock_guard g(mx_eclairs);
 std::erase_if(eclairs,[&](const Eclair&e){return maintenant-e.t0>(e.nucleaire?14:1);});
 for(auto&e:eclairs){float t=float(maintenant-e.t0);
  if(!e.nucleaire){float o=profil(t,false)*e.force*.4f;if(o>.005f)p.rect(0,0,W,H,1,.86f,.62f,o);continue;}
  float chaud=std::clamp((t-1.3f)/2.4f,0.f,1.f),o=std::min(1.f,profil(t,true)*e.force*1.15f);
  if(o>.005f)p.rect(0,0,W,H,1,.99f-.22f*chaud,.95f-.48f*chaud,o);
  // l'oeil ebloui : l'image reste assombrie et les bords chauds, puis tout revient
  float k=std::clamp((t-2.2f)/1.2f,0.f,1.f)*std::clamp((13-t)/8,0.f,1.f)*e.force;
  if(k>.01f){p.rect(0,0,W,H,.05f,.02f,0,.22f*k);
   p.degrade(0,0,W,H*.3f,0,0,0,.45f*k,0,0,0,0,true);p.degrade(0,H*.7f,W,H*.3f,0,0,0,0,0,0,0,.45f*k,true);
   p.degrade(0,0,W*.22f,H,.25f,.08f,0,.4f*k,.25f,.08f,0,0,false);p.degrade(W*.78f,0,W*.22f,H,.25f,.08f,0,0,.25f,.08f,0,.4f*k,false);}}
}

// ---------------------------------------------------------------- message
inline void dessiner_message(const P&p,const char*m,bool alerte){
 float W=p.d->viewport_width,H=p.d->viewport_height,u=p.u;float w=p.largeur(m,24,1)+64*u,x=(W-w)*.5f,y=H*.13f;
 p.rect(x,y,w,50*u,.04f,.045f,.06f,.86f,12);p.rect(x+10*u,y+10*u,5*u,30*u,1,alerte?.25f:.68f,alerte?.18f:.2f,1,3);
 p.texte(W*.5f+6*u,y+12*u,m,24,1,1,alerte?.8f:.96f,alerte?.74f:.92f,1,VISE_TEXT_ALIGN_CENTER);}

// ---------------------------------------------------------------- menu F3
// D'apres la maquette docs/maquette_menu.webp : panneau de 202 x 277 unites, bandeau bleu, cases a bord blanc.
struct Coul{int r,g,b;};
inline constexpr Coul NOIR{26,26,26},BLANC{255,255,255},BLEU{0,126,179},BLEU_CLAIR{15,155,217},GRIS{165,168,172},ORANGE{255,127,39};
enum Dessin{CHAMP,GRIBOU,PERSO};
inline constexpr float PL=202,PH=277; // taille de la maquette
struct Feuille{ // ce qui sait dessiner le menu ; toutes les mesures sont en unites de la maquette
 virtual ~Feuille()=default;virtual void rect(float x,float y,float w,float h,Coul c)=0;virtual void image(Dessin d,float x,float y,float w,float h)=0;
 virtual void texte(float x,float y,const std::string&t,float taille,bool gras,Coul c,int al)=0; // x : bord ou centre selon al ; y : milieu de la ligne
 void cadre(float x,float y,float w,float h,float e,Coul c){rect(x,y,w,e,c);rect(x,y+h-e,w,e,c);rect(x,y,e,h,c);rect(x+w-e,y,e,h,c);}};

// Sans images dans VISE : memes cases, police de VISE, champignon en blocs.
struct FeuilleSimple:Feuille{const P&p;float X,Y,k;FeuilleSimple(const P&p_,float x,float y,float k_):p(p_),X(x),Y(y),k(k_){}
 void rect(float x,float y,float w,float h,Coul c)override{p.rect(X+x*k,Y+y*k,w*k,h*k,c.r/255.f,c.g/255.f,c.b/255.f,1);}
 void image(Dessin d,float x,float y,float w,float h)override{if(d==PERSO)return;if(d==GRIBOU){cadre(x+w*.25f,y+h*.25f,w*.5f,h*.5f,2,GRIS);cadre(x+w*.38f,y+h*.38f,w*.24f,h*.24f,2,GRIS);return;}
  rect(x+w*.38f,y+h*.45f,w*.3f,h*.35f,GRIS);rect(x+w*.2f,y+h*.75f,w*.6f,h*.25f,GRIS);rect(x+w*.1f,y+h*.16f,w*.8f,h*.32f,ORANGE);rect(x+w*.3f,y+h*.05f,w*.35f,h*.5f,ORANGE);}
 void texte(float x,float y,const std::string&t,float taille,bool gras,Coul c,int al)override{p.texte(X+x*k,Y+(y-taille*.62f)*k,t.c_str(),taille*k/p.u,gras?2:1,c.r/255.f,c.g/255.f,c.b/255.f,1,al);}};

// Le menu est peint une fois dans une image (police a empattements, dessins de la maquette), puis affiche telle quelle.
struct FeuilleImage:Feuille{int W,H;float k;HDC dc=nullptr;HBITMAP bm=nullptr;HGDIOBJ vieux=nullptr;uint8_t*px=nullptr;
 FeuilleImage(int w,int h,float k_):W(w),H(h),k(k_){BITMAPINFO bi{};bi.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB,0,0,0,0,0};dc=CreateCompatibleDC(nullptr);if(!dc)return;void*v=nullptr;bm=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&v,nullptr,0);if(bm){px=(uint8_t*)v;vieux=SelectObject(dc,bm);SetBkMode(dc,TRANSPARENT);}}
 ~FeuilleImage(){if(vieux)SelectObject(dc,vieux);if(bm)DeleteObject(bm);if(dc)DeleteDC(dc);}
 int e(float v)const{return int(std::lround(v*k));}
 void rect(float x,float y,float w,float h,Coul c)override{RECT q{e(x),e(y),std::max(e(x+w),e(x)+1),std::max(e(y+h),e(y)+1)};HBRUSH b=CreateSolidBrush(RGB(c.r,c.g,c.b));FillRect(dc,&q,b);DeleteObject(b);}
 void texte(float x,float y,const std::string&t,float taille,bool gras,Coul c,int al)override{std::wstring w(t.size()+1,0);w.resize(std::max(0,MultiByteToWideChar(CP_UTF8,0,t.data(),int(t.size()),w.data(),int(w.size()))));
  HFONT f=CreateFontW(-std::max(6,e(taille)),0,0,0,gras?700:400,0,0,0,DEFAULT_CHARSET,OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,ANTIALIASED_QUALITY,VARIABLE_PITCH|FF_ROMAN,L"Cambria");HGDIOBJ a=SelectObject(dc,f);SetTextColor(dc,RGB(c.r,c.g,c.b));
  TEXTMETRICW m{};GetTextMetricsW(dc,&m);SetTextAlign(dc,TA_BASELINE|(al==VISE_TEXT_ALIGN_CENTER?TA_CENTER:al==VISE_TEXT_ALIGN_RIGHT?TA_RIGHT:TA_LEFT));TextOutW(dc,e(x),e(y)+int(e(taille)*.33f+.5f),w.data(),int(w.size()));SelectObject(dc,a);DeleteObject(f);}
 // dessins gardes en grand (RGBA, couleur deja multipliee par l'opacite), reduits par moyenne : contours nets a toutes les tailles
 struct Image{int w=0,h=0;std::vector<float> v;};
 static const Image&source(Dessin d){static Image t[3];Image&i=t[d];if(i.w)return i;auto pose=[&](size_t n,float r,float g,float b,float a){i.v[n*4]=r*a;i.v[n*4+1]=g*a;i.v[n*4+2]=b*a;i.v[n*4+3]=a;};
  auto cree=[&](int w,int h){i.w=w;i.h=h;i.v.assign(size_t(w)*h*4,0);};size_t n=0;
  if(d==CHAMP){cree(CHAMPIGNON_L,CHAMPIGNON_H);static constexpr Coul T[5]={{},ORANGE,{127,127,127},{205,98,28},{96,96,96}};for(size_t q=0;q+1<sizeof CHAMPIGNON;q+=2)for(int z=0;z<CHAMPIGNON[q];z++,n++){Coul c=T[CHAMPIGNON[q+1]];pose(n,float(c.r),float(c.g),float(c.b),CHAMPIGNON[q+1]?1.f:0.f);}}
  else if(d==GRIBOU){cree(GRIBOUILLIS_L,GRIBOUILLIS_H);for(size_t q=0;q+1<sizeof GRIBOUILLIS;q+=2)for(int z=0;z<GRIBOUILLIS[q];z++,n++)pose(n,165,165,165,GRIBOUILLIS[q+1]/255.f);}
  else{cree(PERSONNAGE_L,PERSONNAGE_H);for(;n<size_t(i.w)*i.h;n++)pose(n,PERSONNAGE[n*4],PERSONNAGE[n*4+1],PERSONNAGE[n*4+2],PERSONNAGE[n*4+3]/255.f);}
  return i;}
 void image(Dessin d,float x,float y,float w,float h)override{GdiFlush();const Image&s=source(d);float z=std::min(w*k/s.w,h*k/s.h);int dw=int(s.w*z),dh=int(s.h*z),ox=e(x)+int((w*k-dw)/2),oy=e(y)+int(h*k)-dh;if(z<=0)return; // cale en bas, centre
  for(int j=0;j<dh;j++)for(int i=0;i<dw;i++){int X=ox+i,Y=oy+j;if(X<0||Y<0||X>=W||Y>=H)continue;float x0=i/z,x1=std::min<float>((i+1)/z,float(s.w)),y0=j/z,y1=std::min<float>((j+1)/z,float(s.h)),c[4]{},n=0;
   for(int b=int(y0);b<y1&&b<s.h;b++)for(int a=int(x0);a<x1&&a<s.w;a++){float g=(std::min<float>(x1,a+1.f)-std::max<float>(x0,float(a)))*(std::min<float>(y1,b+1.f)-std::max<float>(y0,float(b)));for(int q=0;q<4;q++)c[q]+=s.v[(size_t(b)*s.w+a)*4+q]*g;n+=g;}
   if(n<=0)continue;uint8_t*o=px+(size_t(Y)*W+X)*4;float a=c[3]/n;for(int q=0;q<3;q++)o[q]=uint8_t(std::clamp(o[q]*(1-a)+c[2-q]/n,0.f,255.f));}}
 void finir(){GdiFlush();for(size_t i=0;i<size_t(W)*H;i++){std::swap(px[i*4],px[i*4+2]);px[i*4+3]=255;}} // BGRX -> RGBA opaque
};

inline std::string nom_touche(int vk){char b[16];if(vk>=0x70&&vk<=0x7B)snprintf(b,16,"F%d",vk-0x6F);else if((vk>='0'&&vk<='9')||(vk>='A'&&vk<='Z'))snprintf(b,16,"%c",vk);else snprintf(b,16,"[%d]",vk);return b;}

inline void peindre_menu(Feuille&f,const Vue&v){
 bool en=v.langue==1;auto T=[en](const char*fr,const char*an){return std::string(en?an:fr);};const int G=VISE_TEXT_ALIGN_LEFT,C=VISE_TEXT_ALIGN_CENTER,D=VISE_TEXT_ALIGN_RIGHT;const float E=2.6f; // trait blanc
 f.rect(0,0,PL,PH,NOIR);f.rect(8,7,185,53,BLEU);f.cadre(8,7,185,53,3,BLEU_CLAIR);f.image(PERSO,12,11,62,39);f.texte(129,34,"Volumetriks",19,false,BLANC,C);
 auto kt=[&]{char b[32];if(v.kt>=1000)snprintf(b,32,"%g Mt",v.kt/1000);else snprintf(b,32,"%g kt",v.kt);return std::string(b);};
 auto bombes=[&]{char b[32];snprintf(b,32,v.bombes>1?(en?"%d bombs":"%d bombes"):(en?"%d bomb":"%d bombe"),v.bombes);return std::string(b);};
 const float x0=8,L=185,y0=66,B=269; // la grille

 if(v.choix>=0){ // premier lancement
  f.texte(PL/2,82,"Choisissez votre langue",11.5f,false,BLANC,C);f.texte(PL/2,97,"Choose your language",11.5f,false,BLANC,C);
  const char*nom[2]={"Français","English"},*code[2]={"FR","EN"};
  for(int i=0;i<2;i++){float y=113+i*60;if(v.choix==i)f.rect(x0,y,L,60+E,BLEU);f.texte(x0+30,y+31,code[i],20,true,BLANC,C);f.texte(x0+123,y+31,nom[i],19,false,BLANC,C);f.cadre(x0,y,L,60+E,E,BLANC);}
  f.rect(x0+59,113,E,120+E,BLANC);f.texte(PL/2,252,"ENTRÉE / ENTER",9.5f,false,GRIS,C);return;}

 if(v.page==REGLAGES){
  static const char*FR[NB_REGLAGES]={"Explosions volumétriques","Fumée des feux","Fumée de pneus","Poussière de terre","Objets et passants projetés","Sons du mod","Secousse de la caméra","Éclair des explosions","Fumée interactive","Fumée et impacts des tirs","Vapeur du chasseur","Fumée moteur et accidents","Retirer les effets en cours","Langue","Retour"};
  static const char*AN[NB_REGLAGES]={"Volumetric explosions","Fire smoke","Tire smoke","Dirt dust","Thrown objects and people","Mod sounds","Camera shake","Explosion flash","Interactive smoke","Gunshot smoke and impacts","Fighter jet vapour","Engine and crash smoke","Clear active effects","Language","Back"};
  float h=(B-y0-E)/NB_REGLAGES;
  for(int i=0;i<NB_REGLAGES;i++){float y=y0+i*h;if(v.ligne_opt==i)f.rect(x0,y,L,h+1,BLEU);bool seul=i==NB_OPTIONS||i==NB_REGLAGES-1;float m=y+(h+E)/2;
   if(seul)f.texte(x0+L/2,m,en?AN[i]:FR[i],9.2f,true,BLANC,C);else f.texte(x0+7,m,en?AN[i]:FR[i],9.2f,false,BLANC,G);
   if(i<NB_OPTIONS)f.texte(x0+163,m,v.opt[i]?T("OUI","ON"):T("NON","OFF"),9.2f,true,v.opt[i]?ORANGE:v.ligne_opt==i?BLANC:GRIS,C);
   if(i==NB_OPTIONS+1)f.texte(x0+163,m,en?"English":"Français",9.2f,true,BLANC,C);}
  for(int i=0;i<=NB_REGLAGES;i++)f.rect(x0,y0+i*h,L,i==0||i==NB_REGLAGES?E:1.3f,BLANC);
  f.rect(x0,y0,E,B-y0,BLANC);f.rect(x0+L-E,y0,E,B-y0,BLANC);f.rect(x0+139,y0,1.6f,NB_OPTIONS*h,BLANC);f.rect(x0+139,y0+(NB_OPTIONS+1)*h,1.6f,h,BLANC);return;}

 if(v.page==ATOMIK){ // les deux bombes : a gauche le dessin et le nom, a droite la puissance
  const float ym=(76+B)/2.f-E/2,xm=x0+83;
  for(int i=0;i<2;i++){bool sel=v.ligne_atomik==i,arme=v.type==(i==0?1:0);float y=i?ym:76,h=ym-76,n=y+h-20;
   if(sel){f.rect(x0,n,xm-x0,20+E,BLEU);f.rect(xm,y,x0+L-xm,h+E,BLEU);}
   if(i==0)f.image(CHAMP,x0+8,y+7,xm-x0-14,n-y-7);else for(int j=0;j<3;j++)f.image(CHAMP,x0+6+j*25.5f,n-32,23,32);
   f.texte((x0+xm+E)/2,n+11.3f,i?"Kaboom strike":"Kaboom",10.4f,true,BLANC,C);
   float cx=(xm+E+x0+L-E)/2;f.texte(cx,y+32,i?bombes():kt(),i?14.5f:20.f,false,BLANC,C);
   f.texte(xm+11,y+32,"<",15,true,sel?BLANC:GRIS,C);f.texte(x0+L-10,y+32,">",15,true,sel?BLANC:GRIS,C);
   if(arme)f.texte(cx,y+55,T("ARMÉ","ARMED"),10.5f,true,ORANGE,C);
   if(sel)f.texte(cx,y+77,arme?T("ENTRÉE : tirer","ENTER: fire"):T("ENTRÉE : armer","ENTER: arm"),9.5f,false,BLANC,C);
   f.rect(x0,n,xm-x0,E,BLANC);}
  f.cadre(x0,76,L,B-76,E,BLANC);f.rect(x0,ym,L,E,BLANC);f.rect(xm,76,E,B-76,BLANC);return;}

 // accueil
 const char*nom[2]={"Atomik","Setting"};const float yl[3]={66,111,162};
 for(int i=0;i<2;i++){float h=yl[i+1]-yl[i];if(v.ligne==i)f.rect(x0+59,yl[i],L-59,h,BLEU);if(i==0)f.image(CHAMP,x0+E,yl[0]+E+1,59-E,h-E-1);else f.image(GRIBOU,x0+E+3,yl[1]+E+2,53-E,h-E-4);
  f.texte(x0+123,yl[i]+h/2+1,nom[i],19,false,BLANC,C);}
 f.cadre(x0,y0,L,B-y0,E,BLANC);f.rect(x0,yl[1],L,E,BLANC);f.rect(x0,yl[2],L,E,BLANC);f.rect(x0+59,y0,E,yl[2]-y0,BLANC);
 f.texte(PL/2,184,v.type==1?"Kaboom  -  "+kt():"Kaboom strike  -  "+bombes(),12,true,ORANGE,C);
 f.texte(PL/2,203,nom_touche(v.touche)+T(" : tirer sur le waypoint",": fire at waypoint"),10.5f,false,BLANC,C);
 f.texte(PL/2,235,T("HAUT / BAS : choisir     ENTRÉE : ouvrir","UP / DOWN: select     ENTER: open"),8.5f,false,GRIS,C);
 f.texte(PL/2,249,T("RETOUR : page précédente     ","BACKSPACE: previous page     ")+nom_touche(v.touche_menu)+T(" : fermer",": close"),8.5f,false,GRIS,C);
}

// L'image du menu n'est repeinte que lorsqu'il change.
struct Tableau{uint32_t id=0;int w=0,h=0;bool refuse=false;std::string cle;int echec=0,rates=0,etat=0;}; // echec : ce que VISE renvoie quand l'image n'existe pas ; etat : 1 image, 2 dessin simple
inline Tableau tableau;
inline void dessiner_menu(const P&base,const Vue&v){
 P p=base;float t=std::clamp(v.depuis/.18f,0.f,1.f);p.a=t*t*(3-2*t);float W=p.d->viewport_width,H=p.d->viewport_height;
 float k=std::min(2.75f*p.u,W*.9f/PL);int w=int(PL*k),h=int(PH*k);float x=std::floor((W-w)*.5f),y=std::floor((H-h)*.5f+(1-p.a)*18*p.u);
 p.rect(0,0,W,H,0,0,0,v.choix>=0?.45f:.25f);
 auto*d=p.d;auto&q=tableau;bool images=!q.refuse&&d->size>=offsetof(vise_draw_api_v1,destroy_canvas)+sizeof(void*)&&d->create_canvas&&d->update_canvas&&d->draw_canvas&&w>0&&h>0;
 if(images){
  if(q.id&&(q.w!=w||q.h!=h)){if(d->destroy_canvas)d->destroy_canvas(d->ctx,q.id);q.id=0;}
  if(!q.id){q.echec=d->draw_canvas(d->ctx,0xFFFFFFF0u,0,0,1,1,1,1,1,0);q.id=d->create_canvas(d->ctx,uint32_t(w),uint32_t(h));q.w=w;q.h=h;q.cle.clear();if(!q.id)q.refuse=true;}
  auto bon=[&](int32_t c){return q.echec?c==0:c!=0;}; // 0 ou 1 en cas de succes : la documentation ne le dit pas
  if(q.id){char b[200];int n=snprintf(b,200,"%d %d %d %d %g %d %d %d %d %d %d ",v.langue,v.ligne,v.type,v.bombes,v.kt,v.page,v.ligne_opt,v.ligne_atomik,v.touche,v.touche_menu,v.choix);for(int i=0;i<NB_OPTIONS;i++)b[n++]=v.opt[i]?'1':'0';std::string cle(b,n);
   if(cle!=q.cle){FeuilleImage f(w,h,k);if(!f.px)q.refuse=true;else{peindre_menu(f,v);f.finir();if(bon(d->update_canvas(d->ctx,q.id,f.px,size_t(w)*h*4,uint32_t(w)*4))){q.cle=cle;q.rates=0;}else if(++q.rates>10)q.refuse=true;}}
   if(!q.refuse&&q.cle==cle&&bon(d->draw_canvas(d->ctx,q.id,x,y,float(w),float(h),1,1,1,p.a))){q.etat=1;return;}}}
 q.etat=2;
 FeuilleSimple f(p,x,y,k);peindre_menu(f,v);}
}
