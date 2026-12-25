// Ce qui bouscule la fumee : vehicules, personnes, helicopteres et souffle des explosions.
// Partage par boom.hlsl et pneus.hlsl. Tout est exprime dans le repere de la grille.
// Obs : 4 lignes par obstacle : centre, demi-largeur | droite, demi-longueur | avant, demi-hauteur | vitesse, genre
//       genre 0 vehicule, 1 personne, 2 helicoptere
// Souf : centre, portee ; SoufV.x : vitesse donnee a l'air pendant ce pas (m/s), deja multipliee par la duree
#define NOB ((int)NObs)
#ifndef SILLAGE
#define SILLAGE 1
#endif
int ObstacleEn(float3 w){[loop]for(int i=0;i<NOB;i++){int b=i*4;float3 q=w-Obs[b].xyz;if(any(abs(q)>float3(7,7,3)))continue;
  float x=abs(dot(q,Obs[b+1].xyz)),y=abs(dot(q,Obs[b+2].xyz));
  if(Obs[b+3].w>.5&&Obs[b+3].w<1.5){float2 e=float2(x/Obs[b].w,y/Obs[b+1].w);if(dot(e,e)<1&&abs(q.z)<Obs[b+2].w)return i;continue;}
  if(x<Obs[b].w*.92&&y<Obs[b+1].w*.95&&q.z>-Obs[b+2].w*.55&&q.z<Obs[b+2].w*.95)return i;}return -1;}
// combien le point est enfonce dans un obstacle : la fumee n'y reste pas
float DansObstacle(float3 w){float r=0;
 [loop]for(int i=0;i<NOB;i++){int b=i*4;float3 q=w-Obs[b].xyz;if(any(abs(q)>float3(7,7,3)))continue;
  float3 e=float3(Obs[b].w,Obs[b+1].w,Obs[b+2].w)-abs(float3(dot(q,Obs[b+1].xyz),dot(q,Obs[b+2].xyz),q.z));
  r=max(r,smoothstep(0,Obs[b+3].w>.5&&Obs[b+3].w<1.5?.10:.25,min(e.x,min(e.y,e.z))));}
 return r;}
// l'air frais entraine par ce qui passe vite dilue la fumee : il reste un sillon derriere
float Diluer(float3 w,float h){float r=0;
 [loop]for(int i=0;i<NOB;i++){int b=i*4;float genre=Obs[b+3].w;if(genre>1.5)continue;float3 q=w-Obs[b].xyz;if(any(abs(q)>float3(8,8,3)))continue;
  bool homme=genre>.5;float speed=min(length(Obs[b+3].xyz),25);if(speed<.5)continue;
  float3 o=max(abs(float3(dot(q,Obs[b+1].xyz),dot(q,Obs[b+2].xyz),q.z))-float3(Obs[b].w,Obs[b+1].w,Obs[b+2].w),0);
  r+=exp(-dot(o,o)/(homme?.06+h*h*.5:.22+h*h*.5))*speed*(homme?1.1:.28);}
 return r;}
// h : maille de la grille ; sol : altitude du sol dans la grille
float3 Bousculer(float3 w,float3 v,float dt,float h,float sol){
 [loop]for(int i=0;i<NOB;i++){int b=i*4;float3 q=w-Obs[b].xyz;float genre=Obs[b+3].w;
  if(genre>1.5){ // helicoptere : colonne d'air qui descend, puis s'etale au sol
   float R=max(Obs[b+1].w,4.5),r=length(q.xy),sous=1-q.z;if(sous<0||sous>35||r>R*4)continue;
   float hs=max(w.z-sol,0),pres=1-sous/35,k=exp(-hs/2.2),col=exp(-r*r/(R*R*.8)),anneau=exp(-pow((r-R*1.3)/(R*.9),2));
   float3 cible=float3(q.xy/max(r,.2)*9*k*max(anneau,col*.4),-7.5*col*(1-k));
   v=lerp(v,cible,max(col,anneau*k)*pres*(1-exp(-dt*5)));continue;}
  if(any(abs(q)>float3(11,11,4)))continue;
  bool homme=genre>.5;float3 right=Obs[b+1].xyz,fw=Obs[b+2].xyz,cv=Obs[b+3].xyz;float speed=min(length(cv),35.);if(speed<.15)continue;
  float x=dot(q,right),y=dot(q,fw),z=q.z;
  float3 o=max(abs(float3(x,y,z))-float3(Obs[b].w,Obs[b+1].w,Obs[b+2].w),0);
  float shell=exp(-dot(o,o)/(homme?.16+h*h:.65+h*h));
  float3 split=right*(x<0?-1:1)*speed*(homme?.45:.16)+float3(0,0,speed*.025);
  v=lerp(v,cv*.75+split,shell*(1-exp(-dt*(homme?9:6))));
  // sillage : l'air suit derriere, en tourbillonnant
  float2 cd=normalize(cv.xy+1e-4);float lg=abs(dot(cd,fw.xy))*Obs[b+1].w+abs(dot(cd,right.xy))*Obs[b].w;
  float le=dot(q.xy,cd),tr=dot(q.xy,float2(-cd.y,cd.x)),behind=max(0,-le-lg);
  float wake=le<0?exp(-behind*behind/(homme?1.6:12)-tr*tr/(homme?.35+h*h:3)-z*z/2)*min(speed,15)*SILLAGE:0;
  v+=(cv/max(speed,.1)*(homme?1.2:.45)+float3(-cd.y,cd.x,0)*sin(behind*(homme?5:2)-tr)*(homme?.9:.35)+float3(0,0,.12))*wake*dt;}
 [loop]for(int j=0;j<(int)NSouf;j++){float3 d=w-Souf[j].xyz;float l=length(d);if(l>Souf[j].w)continue;
  float k=1-l/Souf[j].w;v+=(d/max(l,.3)+float3(0,0,.25))*SoufV[j].x*k*sqrt(k);}
 return v;}
