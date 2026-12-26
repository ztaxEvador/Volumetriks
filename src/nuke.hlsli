// Champignon nucleaire dessine directement (pas de simulation) : trois volumes, chapeau, pied, nappe de poussiere, bossus comme
// un chou-fleur. Les bosses suivent un mouvement calcule : le chapeau s'enroule sur lui-meme, le pied monte, la nappe s'etale.
// Dimensions : lois d'echelle de commun.hpp. Nk0 : feu, altitude du chapeau, son rayon, rayon du pied ; Nk1 : nappe, onde, chaleur, feu maximal.
#define T_ Age
#define Brume pad0 // dose de brouillard (NukeFog)
Texture2D<float4> SRel:register(t17);
// Relief : les volumes sont poses sur le sol. Leur hauteur se compte depuis le terrain, de moins en moins en montant.
// RA : coin de la carte, 1/taille, dosage (0 : terrain plat) ; RB : hauteur ou le relief ne compte plus, plus bas, plus haut, maille.
#define RA Bo[0].a
#define RB Bo[0].b
float4 Rel(float2 p){if(RA.w<=0)return float4(0,1,0,0);float4 t=SRel.SampleLevel(L,(p-RA.xy)*RA.z,0);return float4(t.x*RA.w,lerp(1,t.y,RA.w),t.z*RA.w,0);} // hauteur, part de l'onde, retard du front
float Jupe(){return 80+Nk1.x*.05;} // sous la base, les volumes continuent : le sol reel est parfois plus bas, la profondeur de l'image coupe
float2 Axe(float z){return Wind*min(T_,600)*.5*saturate(z/max(Nk0.y,1));} // le vent couche la colonne
// ---- bosses : couches de plus en plus fines, tant qu'elles se voient (foot : taille d'un pixel)
float Bosses(float3 x,float ech,float foot,int oct){float s=0,w=0,a=1,f=1/ech;
 [loop]for(int i=0;i<oct;i++){float k=i?a*saturate((.13-foot*f)/.07):a;if(k<=0)break;float4 t=SChou.SampleLevel(W,x*f+i*float3(.31,.17,.43)+Seed*.13,0);s+=k*(t.x*.62+t.z*.38);w+=k;a*=.46;f*=2.83;}
 return s/w;}
// Deux exemplaires decales dans le temps, fondus l'un dans l'autre : le mouvement ne s'etire jamais. La duree s'allonge avec l'age.
void Phase(int k,out float f,out float w,out float3 dec){float ta=4.4*log(1+T_/7),t=ta+k*.5;f=frac(t)-.5;w=saturate((1-abs(2*f)-.07)/.86);dec=floor(t)*float3(.37,.61,.23)+k*.5;}
float Normer(float n){float f,w;float3 d;Phase(0,f,w,d);return (n-.5)/max(.66,sqrt(w*w+(1-w)*(1-w)))+.5;}
float DureePhase(){return 1.6*(1+T_/7);}
float SMin(float a,float b,float k){float h=saturate(.5+.5*(b-a)/k);return lerp(b,a,h)-k*h*(1-h);}
// ---- chapeau : boule de feu ronde, puis dome aplati sur un anneau qui tourne
float Ouvert(){return 1-exp(-max(T_-1.5,0)/22);}
float SdfChapeau(float3 e){float cr=Nk0.z,o=Ouvert(),r=length(e.xy);float bas=1+.22*(Noise4(e/(cr*.95)+Seed).x-.5)*2;cr*=bas;
 float3 ra=float3(cr.xx*lerp(.98,.98,o),cr*lerp(.95,e.z>0?.54:.36,o)),q=e/ra;float k0=length(q),dome=k0*(k0-1)/max(length(q/ra),1e-6);
 float tore=length(float2(r-cr*lerp(.3,.80,o),(e.z+cr*.17*o)*1.08))-cr*lerp(.55,.37,o);return SMin(dome,tore,cr*.16);}
float BossesChapeau(float3 e,float foot,int oct){float cr=Nk0.z,R0=cr*lerp(.3,.80,Ouvert()),r=length(e.xy);float2 u=e.xy/max(r,.001),m=float2(r-R0,e.z+cr*.15);
 float lm=length(m)/(cr*.5),tour=1.5/(1+lm*lm)*saturate(r/(cr*.4)),n=0;
 [loop]for(int k=0;k<2;k++){float f,w;float3 d;Phase(k,f,w,d);if(w<=0)continue;float an=-f*tour;float2 cs=float2(cos(an),sin(an)),mr=float2(m.x*cs.x-m.y*cs.y,m.x*cs.y+m.y*cs.x);
  n+=w*Bosses(float3(u*(R0+mr.x),mr.y)+d*cr*1.5,cr*1.5,foot,oct);}
 return Normer(n);}
// ---- pied : colonne aspiree par le chapeau, evasee en bas et en haut, un peu sinueuse
float PiedR(float z){float s=Nk0.w,zn=saturate(z/max(Nk0.y,1));return s*(.52+lerp(1.0,.45,saturate((T_-30)/60))*exp(-max(z,0)/(s*1.0))+.42*(Noise4(float3(z/(s*1.7)-T_*.02,Seed,6)).x-.5)+.85*smoothstep(.62,1,zn));}
float2 AxePied(float z){float s=Nk0.w;return Axe(z)+(Noise4(float3(Seed,z/(s*3.2)-T_*.012,3)).xy-.5)*s*1.5*saturate(z/(s*2))*(1-smoothstep(.8,1,z/max(Nk0.y,1)));}
float SdfPied(float3 q){float2 a=q.xy-AxePied(q.z);return max(length(a)-PiedR(q.z),max(q.z-Nk0.y,-q.z-Jupe()));}
float BossesPied(float3 q,float foot,int oct){float s=Nk0.w,E=s*2.9,vit=min(Nk0.y/(T_+4),75)*.75;q.xy-=AxePied(q.z);float n=0;
 [loop]for(int k=0;k<2;k++){float f,w;float3 d;Phase(k,f,w,d);if(w<=0)continue;float3 x=q;x.z-=f*DureePhase()*vit*exp(-dot(q.xy,q.xy)/(s*s*2));float an=f*.5;x.xy=float2(x.x*cos(an)-x.y*sin(an),x.x*sin(an)+x.y*cos(an));n+=w*Bosses(x*float3(1,1,.72)+d*E,E,foot,oct);}
 return Normer(n);}
// ---- nappe : bourrelet pousse par l'onde, voile plus fin derriere lui, poussiere aspiree vers le pied
float HautNappe(){return 30+Nk1.x*.045;}
float SdfNappe(float3 q,out float mur){float r=length(q.xy);float2 u=q.xy/max(r,.001);float4 T=Rel(q.xy);r+=T.z;
 float R=Nk1.x*(.82+.34*(Noise4(float3(u*2.6,Seed)).x-.5)+.20*(Noise4(float3(u*8,Seed+4)).y-.5)),h=HautNappe();mur=smoothstep(.52,.86,r/max(R,1));
 float s=Nk0.w,front=smoothstep(R*.55,R*.88,r)*sqrt(saturate((R-r)/(R*.10)));
 float ha=h*(.30+1.55*front*(.45+.55*T.y)+1.5*(Noise4(float3(q.xy/(Nk1.x*.13+30),Seed+T_*.02)).x-.45)*front)*lerp(.35,1,T.y)+s*.8*exp(-pow(r/(s*1.9+1),2))*saturate(T_/6);
 return max(r-R,max(q.z-ha,-q.z-Jupe()));}
float BossesNappe(float3 q,float foot,int oct){float r=length(q.xy);float2 u=q.xy/max(r,.001);float E=Nk1.x*.36+70,vit=min(Nk1.x/(T_+1.5),90)*.6,n=0;
 [loop]for(int k=0;k<2;k++){float f,w;float3 d;Phase(k,f,w,d);if(w<=0)continue;float3 x=q;x.xy-=u*f*DureePhase()*vit*saturate(.55+.7*q.z/HautNappe());n+=w*Bosses(x*float3(1,1,1.25)+d*E,E,foot,oct);}
 return Normer(n);}
// Densite des trois volumes ; n : bosses du plus dense ; vide : distance sure jusqu'a la matiere (0 : dedans)
float NukeDens(float3 q,float foot,int oct,out float3 part,out float n,out float vide){
 part=0;n=.5;float cr=Nk0.z,sr=Nk0.w,best=0;float mur;float3 e=q-float3(Axe(Nk0.y),Nk0.y);
 float A=cr*.62,a=sr*1.30,E=Nk1.x*.05+25;float dc=SdfChapeau(e),dp=SdfPied(q),dn=SdfNappe(q,mur);vide=min(dc-A*.42,min(dp-a*.42,dn-E*1.15));if(vide>0)return 0;vide=1e9;
 [branch]if(dc<A*.42){float b=0,d=0;bool loin=false;if(oct>2&&dc>-A*.1){d=dc-(BossesChapeau(e,foot,1)-.55)*A;loin=d>A*.24;}if(loin)d-=A*.16;else{b=BossesChapeau(e,foot,oct);d=dc-(b-.55)*A;}vide=min(vide,d);float w=cr*.022+foot;part.x=smoothstep(w,-w,d);if(part.x>best){best=part.x;n=b;}}
 [branch]if(dp<a*.42){float b=0,d=0,k=a*lerp(.35,1,saturate(q.z/(sr*.8)));bool loin=false;if(oct>2&&dp>-a*.1){d=dp-(BossesPied(q,foot,1)-.55)*k;loin=d>a*.24;}if(loin)d-=a*.16;else{b=BossesPied(q,foot,oct);d=dp-(b-.55)*k;}vide=min(vide,d);float w=sr*.05+foot;part.y=smoothstep(w,-w*1.6,d)*(1-part.x)*saturate((T_-1.2)/4)*lerp(1,.55,saturate((T_-100)/200));if(part.y>best){best=part.y;n=b;}}
 [branch]if(dn<E*1.15){float b=BossesNappe(q,foot,mur<.05?min(oct,2):min(oct,4)),use=saturate((T_-25)/170),d=dn-(b-.55-.24*use)*E*2.8*lerp(.3,1,saturate(q.z/HautNappe()*1.5));vide=min(vide,d);float w=E*.16+foot,pr=exp(-pow(length(q.xy)/(sr*2.4),2));
  part.z=smoothstep(w,-w*2,d)*saturate(T_*1.5)*lerp(1,.55,use)*lerp(lerp(1,lerp(.02,.30*lerp(1,.35,saturate((T_-30)/60)),pr),sqrt(smoothstep(2,22,T_))),1,mur);if(part.z>best){best=part.z;n=b;}}
 vide=max(vide,0)*.55;return best;}
float3 NukeExt(float3 part){return part*float3(17/max(Nk0.z,60),9/max(Nk0.w,40),3.6/(30+Nk1.x*.05))*SmokeOpacity;}
float3 Incandescence(float t){ // chaleur -> lumiere : rouge sombre, orange, jaune, blanc
 return float3(1,.13,.012)*smoothstep(.08,.6,t)*.6+float3(.6,.35,.03)*smoothstep(.45,1.3,t)+float3(.6,.75,.55)*smoothstep(1.2,2.4,t)+float3(1.5,1.5,1.6)*smoothstep(2.2,3.4,t);}
// soleil : quatre sondes de plus en plus longues, puis le chapeau entier pour ce qui est dessous
float Soleil(float3 q,float ech,float foot){float s=0,x=0;float3 p;float n,v;
 [loop]for(int j=0;j<3;j++){float pas=ech*.10*exp2(j*1.5);x+=pas;float d=NukeDens(q+LightDir*(x-pas*.5),max(foot,ech*.012*(j+1)),j?1:2,p,n,v);if(d>.002)s+=dot(NukeExt(p),1)*pas;if(s>5)break;}
 float hc=Nk0.y-Nk0.z*.2;if(q.z<hc){float3 c=q+LightDir*((hc-q.z)/max(LightDir.z,.1))-float3(Axe(Nk0.y),0);s+=2.2*(1-smoothstep(Nk0.z*.55,Nk0.z*1.25,length(c.xy)))*smoothstep(0,Nk0.z*.5,hc-q.z)*saturate((T_-4)/10);}
 if(RA.w>0&&q.z<RB.z)s+=2*smoothstep(0,60,Rel(q.xy+LightDir.xy*250).x-q.z-LightDir.z*250-Rel(q.xy).x);
 return exp(-s*.55*ShadowStrength);}
// Brouillard : poussiere fine soulevee par le souffle, en suspension tout autour, bien plus loin et plus haut que la nappe. Il suit le
// front de l'onde et le relief, glisse avec le vent et derive en bancs. "tm" : distance du champignon, qui partage le brouillard entre
// ce qui est devant lui (F1, T1) et ce qui est derriere (F2, T2).
float RBrume(){return min(Nk1.y,Nk1.x*2.6);}
void Brouillard(float3 cam,float3 ray,float surf,float tm,float jit,float3 ciel,float lum,float3 feuC,out float3 F1,out float T1,out float3 F2,out float T2){
 F1=F2=0;T1=T2=1;float R=RBrume(),dose=Brume*smoothstep(.8,10,T_)*lerp(1,.55,smoothstep(120,500,T_));if(dose<.01)return;
 float H=55+Nk1.x*.045,z0=min(RB.y*RA.w,0),z1=max(RB.z*RA.w,0)+H*5;float2 v=Wind*min(T_,600)*.25,c=cam.xy-v;
 float a=max(dot(ray.xy,ray.xy),1e-8),b=dot(c,ray.xy),D=b*b-a*(dot(c,c)-R*R);if(D<=0)return;D=sqrt(D);
 float iz=1/(abs(ray.z)<1e-5?1e-5:ray.z),za=(z0-Jupe()-cam.z)*iz,zb=(z1-cam.z)*iz,ta=max(0,max((-b-D)/a,min(za,zb))),tb=min(surf,min((-b+D)/a,max(za,zb)));if(tb<=ta)return;
 float hc=Nk0.y-Nk0.z*.2,cr=Nk0.z,avant_=ta;const int N=16;
 [loop]for(int i=0;i<N;i++){float u1=(i+1.)/N,fin=ta+(tb-ta)*u1*u1,ds=fin-avant_,t=avant_+ds*jit;float3 q=cam+ray*t;float2 g=q.xy-v;
  float z=max(q.z-Rel(q.xy).x,0),bord=length(g)/R;
  float n=Noise4(float3(g/(H*7)+Seed,T_*.012)).x*.65+Noise4(float3(g/(H*2.3),z/(H*2)-T_*.02+Seed)).y*.35;
  float h=H*(.40+.95*n)*lerp(1,.5,smoothstep(.4,1,bord)),d=exp(-z/h)*(.35+1.3*smoothstep(.3,.72,n))*(1-smoothstep(.25,1,bord+.45*(n-.5)+.35*(Noise4(float3(g/(R*.45),Seed+7)).z-.5)));
  float al=1-exp(-d*dose*ds/420);
  if(al>1e-4){float2 o=q.xy+LightDir.xy*((hc-q.z)/max(LightDir.z,.1))-Axe(Nk0.y);float ombre=1-.75*(1-smoothstep(cr*.55,cr*1.25,length(o)))*saturate((T_-4)/10);
   float3 w=q-feuC;float fw=saturate(dot(ray,LightDir));
   float3 lit=float3(.62,.55,.45)*ciel*(Voute.rgb*.36+Sol.rgb*float3(1.017,1,.975)*ombre*(.55+.7*fw*fw*fw*fw))+float3(1,.45,.14)*Nk1.z*lum*14*Nk1.w*Nk1.w/(dot(w,w)+Nk1.w*Nk1.w*2)*FireBrightness;
   float k=saturate((tm-avant_)/max(ds,1e-3)),a1=al*k,a2=al*(1-k);F1+=T1*a1*lit;T1*=1-a1;F2+=T2*a2*lit;T2*=1-a2;}
  avant_=fin;}}
float4 MarchNuke(float2 uv,float surfZ,float jit){
 float3 rd=RayDir(uv);float il=1/length(rd);float3 ray=rd*il;float surf=surfZ>=99000?1e6:surfZ/il;
 float3 amb=SAmb.Load(int4(0,0,0,0)).rgb;float lum=max(dot(amb,float3(.2126,.7152,.0722)),.15);
 float Rf=Nk1.w,hc=Nk0.y,cr=Nk0.z,sr0=Nk0.w,chaud=Nk1.z;float3 cam=CamPos-Center;
 float Rmax=max(cr*1.6,Nk1.x*1.08)+60+length(Axe(hc)),top=hc+cr*1.2+100+max(RB.z*RA.w,0);
 float3 sr=float3(abs(ray.x)<1e-6?1e-6:ray.x,abs(ray.y)<1e-6?1e-6:ray.y,abs(ray.z)<1e-6?1e-6:ray.z);
 float3 a=(float3(-Rmax,-Rmax,-Jupe()+min(RB.y*RA.w,0))-cam)/sr,b=(float3(Rmax,Rmax,top)-cam)/sr,mn=min(a,b),mx=max(a,b);
 float travel=max(0,max(mn.x,max(mn.y,mn.z))),ex=min(surf,min(mx.x,min(mx.y,mx.z)));
 float tr=1,om=1,vu_=-1e9;float3 col=0;float3 ciel=amb*8.5*SmokeBrightness*.72;float3 feuC=float3(Axe(hc),max(hc,Rf*.5));
 [loop]for(int i=0;i<220&&travel<ex;i++){
  float foot=travel/(Fy*LowSize.y),ds=0;float3 p=cam+ray*travel;float3 q=p;
  if(RA.w>0){float T=Rel(p.xy).x;q.z-=T*(1-smoothstep(0,RB.x,q.z-T));}
  float3 part;float n,vide;float dens=NukeDens(q,foot,5,part,n,vide);
  float ech=part.x>=max(part.y,part.z)&&part.x>0?cr:part.y>=part.z&&part.y>0?sr0*1.6:part.z>0?HautNappe()*2.4:min(cr,min(sr0*1.6,HautNappe()*2.4));
  float fin=max(ech*.040,foot*1.25);
  if(dens<.002){travel+=max(vide*(RA.w>0?.8:.95),fin)*(1+.25*(jit-.5));vu_=-1e9;continue;}
  fin*=lerp(3.2,1,saturate(dens*2.5))*lerp(1.8,1,tr);ds=min(ex-travel,fin*(i<1?jit:1));travel+=ds;
  float3 ext=NukeExt(part);float st=ext.x+ext.y+ext.z,calme=saturate((T_-15)/45),pres=saturate((travel-ds*.5)/(Rf*lerp(.12,1.1,calme)+30));st*=lerp(lerp(.15,.03,calme),1,pres*pres); // la camera n'est jamais collee a un mur
  float al=1-exp(-st*ds);if(al<.0008)continue;
  float3 w=part/max(part.x+part.y+part.z,.001);if(travel-vu_>ech*lerp(.25,.10,tr)){om=Soleil(q,ech,foot);vu_=travel;}
  float creux=saturate((n-.26)*2.1),relief=lerp(.16+1.25*creux*creux,.42+.92*creux,saturate(om*2.5));                                          // le fond des plis est sombre
  float blanc=smoothstep(18,120,T_);float ec=max(om,.25*sqrt(sqrt(max(om,1e-4))));
  float3 albedo=w.x*lerp(float3(.42,.25,.17),float3(.74,.70,.65),blanc*(.55+.45*smoothstep(-.5,.5,(q.z-hc)/cr)))+w.y*lerp(float3(.36,.27,.19),float3(.56,.48,.40),blanc*saturate(q.z/hc))+w.z*float3(.60,.49,.35);
  float sol=.45+.55*saturate(q.z/(cr+200)),dessous=w.x*saturate(-(q.z-hc)/(cr*.6));
  float3 lit=albedo*ciel*(Voute.rgb*.34*sol*(.55+.6*creux)*(1-.25*dessous)+Sol.rgb*float3(1.017,1,.975)*1.30*ec*(.6+.5*creux))*relief*1.12;
  float3 vers=q-feuC;
  if(chaud>.03&&w.x>.01){float nn=saturate(1.12-n),coeur=saturate(1-length(vers)/(cr*1.15));float t=chaud*(.03+2.9*nn*nn*nn+.42*coeur)*lerp(1,1.4,saturate(1-T_));
   float3 em=Incandescence(t)*lum*30*FireBrightness;lit=lit*lerp(1,.3,saturate(t))+em*w.x;}                 // le feu brille au fond des plis
  if(chaud>.03&&w.y>.01){float haut_=smoothstep(hc-cr*1.5,hc-cr*.25,q.z),nn=saturate(1.15-n);float t=chaud*haut_*(.12+1.7*nn*nn);lit=lit*lerp(1,.4,saturate(t))+Incandescence(t)*lum*24*FireBrightness*w.y;} // le haut du pied est pris dans le feu
  lit+=albedo*float3(1,.5,.18)*chaud*lum*5*Rf*Rf/(dot(vers,vers)+Rf*Rf*2)*(.5+creux);
  Loin(travel-ds*.5,tr*al);col+=tr*al*lit;tr*=1-al;if(tr<.025){tr=0;break;}}
 // condensation de Wilson : dome blanc porte par l'onde de choc
 if(T_>.7&&T_<9){float R=Nk1.y;float bb=dot(cam,ray),cc=dot(cam,cam)-R*R,D=bb*bb-cc;
  if(D>0){float sq=sqrt(D),k=0;for(int j=0;j<2;j++){float t=-bb+(j?sq:-sq);if(t<=0||t>surf)continue;float3 n=(cam+ray*t)/R;if(n.z<0)continue;
    k+=(pow(1-abs(dot(n,ray)),3)+.05)*(1-smoothstep(.35,.95,n.z))*(.6+.8*Noise4(n*9).x);}
   float al=saturate(k*.5*smoothstep(.7,1.6,T_)*(1-smoothstep(3.5,9,T_)));col+=tr*al*ciel*1.25;tr*=1-al*.8;}}
 // perspective aerienne : au loin le nuage prend la teinte de l'air
 {float loin=(1-exp(-length(feuC-cam)/45000))*.55;col=lerp(col,amb*float3(2.0,2.6,3.7)*(1-tr),loin);}
 // brouillard devant et derriere le champignon
 {float3 F1,F2;float T1,T2;Brouillard(cam,ray,surf,Zw>1e-4?Zm/Zw:surf,frac(jit+.37),ciel,lum,feuC,F1,T1,F2,T2);float cache=(1-T1)+T1*tr*(1-T2);
  if(cache>1e-4){Loin(min(surf,max(length(feuC.xy-cam.xy)*.6,60)),cache);col=F1+T1*(col+tr*F2);tr*=T1*T2;}}
 // sol vitrifie autour du point zero
 if(surf<60000&&T_>.4){float3 q=cam+ray*surf;float rq=length(q.xy),R=Rf*1.7;if(rq<R*1.5&&abs(q.z-Rel(q.xy).x)<Jupe()){
   float n=Noise4(float3(q.xy/(R*.14),Seed)).x*.65+Noise4(float3(q.xy/(R*.035),Seed)).y*.35;
   float al=(1-smoothstep(R*.4,R*(.6+.9*n),rq))*.85*saturate((T_-.4)/2);
   float3 noir=SScene.SampleLevel(L,uv,0).rgb*.13+float3(1,.28,.03)*lum*9*exp(-T_/25)*smoothstep(.6,.82,n);
   Loin(surf,tr*al);col+=tr*al*noir;tr*=1-al;}}
 // halo de la boule de feu
 {float3 vf_=feuC-cam;float t_=max(0,dot(vf_,ray));float d_=length(vf_-ray*t_);if(t_<surf+Rf&&chaud>.05)
   col+=float3(1,.5,.16)*lum*min(chaud,2)*(.9*exp(-d_*d_/(Rf*Rf*3))+.22*exp(-d_*d_/(Rf*Rf*22)))*FireBrightness*Fade;}
 col*=Fade;tr=1-(1-tr)*Fade;
 // eclair thermique : l'ecran blanchit, le decor s'embrase
 float3 vf=feuC-cam;float dist=length(vf);
 if(surf<60000){float3 q=cam+ray*surf-feuC;col+=tr*SScene.SampleLevel(L,uv,0).rgb*float3(1,.62,.3)*min(14,chaud*Rf*Rf*9/(dot(q,q)+Rf*Rf))*FlashPower;}
 // double eclair : pic, creux, puis un second pic plus long
 float pulse=T_<.09?1.7:T_<.2?.4:T_<1.3?lerp(.8,1.25,saturate((T_-.2)/.5)):1.25*exp(-(T_-1.3)*1.5)+.13*exp(-(T_-1.3)*.35);
 float flash=FlashPower*pulse*saturate(Rf*30/dist);
 if(flash>.002)col+=float3(1,.95,.86)*lum*flash*(14+60*pow(saturate(dot(ray,vf/dist)),12));
 return float4(col,1-tr);}
[numthreads(8,8,1)]void NukeCS(uint3 id:SV_DispatchThreadID){uint2 c=id.xy+uint2(Zone.xy);if(any(float2(c)>=LowSize))return;
 Poser(c,MarchNuke((float2(c)+.5)/LowSize,SLowZ.Load(int3(c,0)),Grain(c)));}
