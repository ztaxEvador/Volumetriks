// Volumetriks : explosions et feux par simulation de fluide, champignon nucleaire dessine directement (nuke.hlsli).
// [REPRIS] de gta6-volumetric-drift-smoke : Curl, Confine, Diverge, Jacobi, Project, MacCormack, Upsample, Compose.
#define PAR 8
struct Bombe{float4 a,b,c;};  // a rayon, duree du feu, chaleur, montee | b poussiere, anneau, lueur, eclair | c teinte, onde visible
struct Jet{float4 a,b,c;};    // a tete, rayon | b queue, 1/duree | c chaleur, debit, part de terre
struct Etin{float4 a,b;};
cbuffer C:register(b0){
 float3 VolO; float H;
 float3 Center; float Age;
 float Dt,Reset,Time,Seed;
 float2 Wind; float Buoyancy,Vorticity;
 float FireRadius,Fade,Kind,Taille;
 float SmokeAmount,DustAmount,SmokeHalfLife,pad0;
 float FireBrightness,SmokeOpacity,SmokeBrightness,FlashPower;
 float3 CamPos; float DepthA;
 float3 CamRight; float Fx;
 float3 CamUp; float Fy;
 float3 CamFwd; float DepthB;
 float2 LowSize,FullSize;
 float3 LightDir; float ShadowStrength;
 float Image,Debug,NImp,NEtin;
 float4 Zone;
 float4 BombDir;
 float3 GridN; float Air;
 float4 Shift;                    // deplacement de la grille depuis le pas precedent, en mailles
 float4 Nk0; float4 Nk1;
 float4 Imp[8];
 Bombe Bo[8]; Jet Je[8*PAR]; Etin Et[96];
 float NObs,NSouf,Force,SolGrille;  // ce qui bouscule la fumee (obstacles.hlsli)
 float4 Obs[48]; float4 Souf[4]; float4 SoufV[4];
 float4 Sol;                      // couleur de la lumiere directe ; w : eclat des bords a contre-jour
 float4 Voute;                    // couleur du ciel
 float4 Pous;                     // couleur de la poussiere, ou des embruns ; w : a la surface de l'eau
};
Texture3D<float4> SNoise:register(t0); Texture3D<float4> SChou:register(t1);
Texture2D<float4> SScene:register(t2); Texture2D<float> SDepth:register(t3);
Texture2D<float4> SLow:register(t4); Texture2D<float> SLowZ:register(t5); Texture3D<float4> SAmb:register(t6);
Texture3D<float4> SVel:register(t7); Texture3D<float4> SAdv:register(t8); Texture3D<float4> SCurl:register(t9);
Texture3D<float4> SForced:register(t10); Texture3D<float> SDiv:register(t11); Texture3D<float> SPres:register(t12);
Texture3D<float4> SMat:register(t13); Texture3D<float4> SPred:register(t14); Texture3D<float> SOcc:register(t15); Texture3D<float> SLight:register(t16);
RWTexture3D<float4> U4:register(u0); RWTexture3D<float> U1:register(u0); RWTexture2D<float4> U2:register(u0); RWTexture2D<float> UZ:register(u1);RWTexture2D<float4> ULoin:register(u1);
SamplerState L:register(s0); SamplerState W:register(s1);
float3 WorldCell(float3 c){return VolO+(c+.5)*H;}
float4 F4(Texture3D<float4> t,int3 c){return t.Load(int4(c,0));}
float F1(Texture3D<float> t,int3 c){return t.Load(int4(c,0));}
float Hash3(float3 p){p=frac(p*.1031);p+=dot(p,p.yzx+33.33);return frac((p.x+p.y)*p.z);}
float3 H33(float3 p){return float3(Hash3(p),Hash3(p+float3(17,59,11)),Hash3(p+float3(43,7,31)));}
float4 Noise4(float3 p){float3 c=floor(p),f=p-c;f=f*f*(3-2*f);return SNoise.SampleLevel(W,(c+f+.5)/64,0);}
float N3(float3 p){return Noise4(p).x;}
// ------------------------------------------------------------------ bruits calcules une seule fois
[numthreads(8,8,8)]void Noise(uint3 id:SV_DispatchThreadID){float3 c=id;U4[id]=float4(Hash3(c),Hash3(c+float3(17,59,11)),Hash3(c+float3(43,7,31)),Hash3(c+float3(71,19,5)));}
// Bosses arrondies separees par des creux nets (bruit de Worley inverse), raccordable sur les bords.
float Bosse(float3 p,float f,float g){p*=f;float3 c=floor(p),r=p-c;float d=9;
 [loop]for(int z=-1;z<=1;z++)[loop]for(int y=-1;y<=1;y++)[loop]for(int x=-1;x<=1;x++){float3 o=float3(x,y,z),q=fmod(c+o+f,f);float3 e=o+H33(q+g)-r;d=min(d,dot(e,e));}
 return saturate(1.12-1.05*sqrt(d));}
[numthreads(8,8,8)]void Chou(uint3 id:SV_DispatchThreadID){float3 p=(float3(id)+.5)/128;
 float a=Bosse(p,4,3),b=Bosse(p,8,41),c=Bosse(p,16,97),d=Bosse(p,32,151),e=Bosse(p,5,211),f=Bosse(p,10,307);
 U4[id]=float4(a*.62+b*.27+c*.11,b*.5+c*.32+d*.18,e*.62+f*.38,c*.6+d*.4);}
// ------------------------------------------------------------------ image : outils
float SceneZ(float2 uv){int2 p=clamp(int2(uv*FullSize),0,int2(FullSize)-1);float raw=SDepth.Load(int3(p,0));if(raw<=0)return 100000;float r=raw-DepthB;   // profondeur nulle : le ciel, infini
 float z=DepthA/(abs(r)<1e-9?1e-9:r);return z<=0||z>100000?100000:z;}
float3 RayDir(float2 uv){return CamFwd+CamRight*((uv.x-.5)/Fx)+CamUp*((.5-uv.y)/Fy);}
[numthreads(1,1,1)]void Ambient(uint3 id:SV_DispatchThreadID){
 float3 a=0,g=0;float s=0;
 [loop]for(int y=0;y<18;y++)[loop]for(int x=0;x<32;x++){float2 uv=(float2(x,y)+.5+.5*float2(frac(Image*.618),frac(Image*.382))-.25)/float2(32,18);
  float z=SceneZ(uv);if(z>3000)continue;float3 w=CamPos+RayDir(uv)*z,d=w-Center;float wt=exp(-dot(d,d)/20000)+.02;
  float3 c=clamp(SScene.Load(int3(uv*FullSize,0)).rgb,0,60000);if(any(isnan(c)))c=0;a+=c*wt;g+=log(c+1e-5)*wt;s+=wt;}
 float3 r=.18;if(s>0)r=lerp(exp(g/s),min(a/s,exp(g/s)*4),.45);
 float lu=dot(r,float3(.2126,.7152,.0722));r=lerp(lu.xxx,r,.3);
 // la premiere mesure est prise avant que le feu n'eclaire la scene, puis suit doucement
 float4 o=U4[id];U4[id]=float4(Reset>.5?r:lerp(o.rgb,r,.1),1);
}
// Vide l'image basse definition et y range la profondeur, une fois pour tous les volumes.
[numthreads(8,8,1)]void Debut(uint3 id:SV_DispatchThreadID){U2[id.xy]=0;UZ[id.xy]=SceneZ((float2(id.xy)+.5)/LowSize);}
float Grain(uint2 p){float2 q=float2(p)+5.588238*fmod(Image,64);return frac(52.9829189*frac(dot(q,float2(.06711056,.00583715))));}
// Ou se trouve la matiere le long du rayon : distance moyenne et etalement, ponderes par ce que chaque pas cache. La fumee des
// pneus s'en sert (pneus.hlsl, Boum) pour passer devant, derriere ou au travers.
static float Zw=0,Zm=0,Zq=0;void Loin(float t,float w){Zw+=w;Zm+=w*t;Zq+=w*t*t;}
void Poser(uint2 p,float4 n){float4 o=U2[p],q=ULoin[p];
 float2 z=Zw>1e-4?float2(Zm/Zw,sqrt(max(Zq/Zw-(Zm/Zw)*(Zm/Zw),0))):float2(length(Center-CamPos),.2),v=q.xy; // une lueur seule est au centre de l'effet
 // les volumes arrivent du plus loin au plus proche, mais leurs nuages se melangent : l'ordre se juge a chaque pixel
 float d=o.a>0?saturate(.5+(v.x-z.x)/(2*1.73*(v.y+z.y)+.2)):1;
 U2[p]=float4(n.rgb*(1-(1-d)*o.a)+o.rgb*(1-d*n.a),n.a+o.a*(1-n.a));
 float a=max(n.a,1e-4),b=o.a>0?o.a:0,s=a+b,m=(a*z.x+b*v.x)/s;ULoin[p]=float4(min(float2(m,sqrt(max((a*(z.y*z.y+(z.x-m)*(z.x-m))+b*(v.y*v.y+(v.x-m)*(v.x-m)))/s,0))),60000),0,0);}
float3 Lumiere(float3 amb){return amb*8.5*SmokeBrightness*.72;}
// chaleur -> couleur : rouge sombre, orange, jaune, presque blanc
float3 Braise(float t){return float3(1,.115,.008)*smoothstep(.10,.75,t)*.8+float3(.55,.30,.02)*smoothstep(.5,1.25,t)+float3(.5,.55,.22)*smoothstep(1.05,1.9,t)+float3(.5,.7,.9)*smoothstep(1.8,2.8,t);}
// etincelles, eclats et braises : de petits traits
void Traits(float3 ray,float surf,float lum,inout float3 col,float tr){
 [loop]for(int j=0;j<(int)NEtin;j++){float3 q0=Et[j].a.xyz-CamPos,pv=Et[j].b.xyz;float tq=dot(q0,ray);if(tq<=0||tq>surf)continue;
  float3 e0=q0-ray*tq;float rp=max(Et[j].a.w,tq/(Fy*LowSize.y)*.55),lim=length(pv)+rp;if(dot(e0,e0)>lim*lim)continue;
  float3 pe=pv-ray*dot(pv,ray);float s=saturate(-dot(e0,pe)/max(dot(pe,pe),1e-5));float d=length(e0+pe*s);
  float al=(1-smoothstep(rp*.4,rp,d))*saturate(Et[j].a.w/rp+.15)*(1-s*.7),ch=Et[j].b.w;if(al<=0)continue;
  if(ch<=-3){float g=.10+.30*(-3-ch);al=min(1,al*1.3);col=lerp(col,g*lum*(Sol.rgb*.9+Voute.rgb*.5),al*min(1,tr*1.3));continue;} // morceau de carrosserie
  if(ch<0){bool am=ch<=-1;float e=am?-1-ch:-ch;al=min(1,al*1.5);col+=tr*al*lum*(am?float3(1.5,.55,.08):float3(1,1.06,1.1)*Sol.rgb)*(.9+9*e*e);continue;} // verre : le soleil s'y reflete
  col+=tr*al*lum*(ch>0?float3(1,.42,.09)*ch*26:Pous.w>.5?Pous.rgb*3.2:float3(.05,.043,.036));if(ch<=0)col*=1-al*.5;}
}
// ------------------------------------------------------------------ simulation de fluide
// Matiere : x = suie, y = chaleur, z = poussiere, w = combustible. Grille alignee sur un repere local (metres).
#define NB ((int)NImp)
#define SILLAGE 2.5
#include "obstacles.hlsli"
// impact de balle : la surface touchee (sol, mur) arrete la poussiere, qui s'etale dessus
// pneu eclate : le sol l'arrete, et la carrosserie au-dessus de l'essieu
bool Pneu(){return Kind>1.5&&Je[0].c.x>1.5;}
bool Paroi(float3 w){if(Pneu())return w.z<Je[0].b.z-H*.4||w.z>Imp[0].z&&dot(w-Imp[0].xyz,Je[0].a.xyz)<-.20;return Kind>1.5&&Je[0].c.x>.5&&dot(w-Imp[0].xyz,Je[0].a.xyz)<-H*.7;}
bool Solid(float3 c){float3 w=WorldCell(c);return Paroi(w)||Air<.5&&w.z<Center.z-H||Force>0&&ObstacleEn(w)>=0;}
float3 VitSolide(float3 c){if(Force<=0)return 0;int a=ObstacleEn(WorldCell(c));return a>=0?Obs[a*4+3].xyz:0;}
bool Vapeur(){return Kind<.5&&Bo[0].c.w<-.5;} // capot arrache : de la vapeur, pas une explosion
bool Gerbe(){return Kind<.5&&Bo[0].c.w<-2.5;} // eau projetee : elle retombe
bool Poudre(){return Kind<.5&&Bo[0].c.w<-1.5&&Bo[0].c.w>-2.5;} // accident : poussiere et poudre, sans feu
// Accident : l'air et la poussiere pris entre la tole et l'obstacle s'echappent par les deux coins de la caisse, le long des flancs,
// et par-dessus le capot : c'est ce que voit le conducteur, a qui la voiture cache le point touche. "dir" : vers ou l'air part.
float Froisse(float3 w,out float3 dir){float2 S=Bo[1].a.xy,T=float2(-S.y,S.x);float la=Bo[1].a.z,f=min(Bo[1].a.w,18),terre=Bo[1].b.x,fort=Bo[1].b.y;float3 d=w-Imp[0].xyz;float al=dot(d.xy,S),x=dot(d.xy,T)/la,hz=d.z;
 float4 n=Noise4(float3(x*1.9,hz*2.1,al*1.7)+Seed),k=Noise4(w/.24+Seed*3);x+=(n.x-.5)*.35;al+=(k.y-.5)*.25;float ax=abs(x),dehors=smoothstep(.85,1.25,ax);
 dir=float3(T*(x*(1.0+.24*f)*(.45+1.1*n.y))+S*(dehors*(.6+.20*f)*(.3+1.4*n.z))+Bo[1].b.zw*.4,(1.1+.20*f)*(.35+1.3*n.w)*(1-.45*dehors))+(k.xyz-.5)*(1+.22*f);
 float coin=exp(-pow((ax-1.42)/.40,2)-pow((al-.12)/.55,2)-pow((hz-.45)/.46,2))*(.45+.75*fort);
 float tole=(1-smoothstep(1.0,1.4,ax))*exp(-pow((al+.16)/.24,2)-pow((hz-.68)/.36,2))*(.40+.80*fort),sol=(1-smoothstep(1.3,1.9,ax))*exp(-pow((al+.05)/.50,2)-hz*hz/.035)*(.40+.5*fort+1.2*terre);
 return (coin+tole+sol)*smoothstep(.28,.66,k.x*.55+n.w*.5);}
float PartChoc(){float a=Age-Imp[0].w;return a>0&&a<.36?1-a/.36:0;}
#define HAUT (1-Air) // decalages vers le haut propres aux explosions au sol
float4 Grid(Texture3D<float4> t,float3 c){if(any(c<-.5)||any(c>GridN-.5))return 0;return t.SampleLevel(L,(c+.5)/GridN,0);}
float Bord(float3 c){float3 e=min(c,GridN-1-c);return saturate(min(e.x,min(e.y,GridN.z-1-c.z))/7.);} // bords ouverts
// armes a feu : part du coup i qui tombe dans ce pas, et profil de sa source (axe, distance a l'axe)
float Part(int i){float a=Age-Imp[i].w;return saturate((min(a,.05)-max(a-Dt,0))/.05);}
float Souffle_(int i,float3 w,out float al,out float ra){float3 d=w-Imp[i].xyz,n=Je[i*PAR].a.xyz;float f=Je[i*PAR].a.w;al=dot(d,n);ra=length(d-n*al);
 if(Je[i*PAR].c.x>.5){ // gerbe : un cone mince et dechiquete, haut des le depart (une boule de poussiere monterait en champignon)
  float g=Noise4(float3(al*3.1,i*3.7,Imp[i].w*19)).x;float3 u=d-n*al;float2 ec=(Noise4(float3(al*1.9+i*5.3,Imp[i].w*11,.4)).yz-.5)*.34*max(al,0);u-=cross(n,float3(ec,.31*ec.x));
  float r=.055+(.03+.15*g)*max(al,0),ht=(.50+.55*Noise4(float3(i*7.7,Imp[i].w*5,.1)).z)*sqrt(f);ra=length(u);return (1-smoothstep(r*.35,r*1.2,ra))*(1-smoothstep(ht*.15,ht,al))*step(-.08,al);}
 float r=.035+.11*max(al,0);return (1-smoothstep(r*.5,r*1.25,ra))*smoothstep(-.05,0,al)*(1-smoothstep(.22*f,.55*f,al));}
// Source du pneu eclate : un anneau dechiquete a la place de la gomme, plus fort du cote de la dechirure. "dir" : vers ou l'air part.
float Creve(float3 w,out float3 dir){float3 n=Je[0].a.xyz,d=w-Imp[0].xyz;float T=Je[0].a.w,al=dot(d,n);float3 r=d-n*al;float lr=length(r);r/=max(lr,.01);
 float t=Imp[0].w*7+Seed*5;float3 fente=cross(n,float3(0,0,1))*cos(t)*.8+float3(0,0,-.55);float cote=saturate(.45+.75*dot(r,fente)); // elle est plutot en bas, la ou le pneu s'ecrase
 float b=Noise4(d/.13+Seed).x-.5,b2=Noise4(d/.30+Seed*2).y;float jet=smoothstep(.42,.64,Noise4(r*3.4+n*Seed+al*.8).z);dir=n*(1.5+10*b2*jet)+r*(2.0+19*cote*jet)+(Noise4(d/.16+Seed*3).xyz-.5)*6;dir*=sqrt(T)*1.5;
 return (1-smoothstep(.07*T,.23*T,length(float2(lr-.29*T,al-.07*T))+b*.20*T))*(.25+cote);}
float PartPneu(){float a=Age-Imp[0].w;return saturate((min(a,.09)-max(a-Dt,0))/max(Dt,.001))*step(0,a);} // l'air s'echappe en moins d'un dixieme de seconde
// flaque de molotov : foyers plats, et le cocktail qui eclate au debut
bool Flaque(){return Kind>.5&&Kind<1.5&&pad0>.5;}
float Plat(float dz,float s){return Flaque()?1-smoothstep(s*.10,s*.34,abs(dz-s*.06)):-1;}
float Eclate(float3 w,float s,out float3 d){d=w-Center-float3(0,0,s*.5);float3 q=d;q.z*=1.35;return Age<.30?1-smoothstep(s*1.0,s*1.9,length(q)+(Noise4(d/(s*.55)+Seed).x-.5)*s*1.3):0;}
// bruit vectoriel pour la turbulence et les irregularites d'emission
float3 Turb(float3 w,float ech){float4 a=Noise4(w/ech+float3(Seed,-Time*1.3,Time*.7)),b=Noise4(w/(ech*.43)+float3(Time*2.1,Seed*3,-Time));return a.xyz-.5+(b.xyz-.5)*.6;}
[numthreads(8,8,8)]void Advect(uint3 id:SV_DispatchThreadID){
 float3 c=id,w=WorldCell(c);if(Solid(c)){U4[id]=float4(VitSolide(c),0);return;}
 float dt=Dt;float3 v=0;float4 m=0;
 if(Reset<.5){float3 c0=c+Shift.xyz;v=Grid(SVel,c0).xyz;v=Grid(SVel,c0-v*dt/H).xyz;m=Grid(SMat,c0-v*dt/H);}
 float hz=w.z-Center.z;
 if(Kind<.5){
  v*=exp(-1.7*dt);
  v.xy+=(Wind-v.xy)*(1-exp(-dt*.35))*saturate(hz/(FireRadius*3)+m.x*.5);
  float monte=0;[loop]for(int i=0;i<NB;i++){float a=Age-Imp[i].w;if(a>0)monte=max(monte,Bo[i].a.w);}
  v.z+=(min(m.y,2)*FireRadius*2.3*monte*(1-.65*Air)-m.x*.3-m.z*2.6)*Buoyancy*dt;if(Vapeur())v.z+=(Gerbe()?-15*saturate(m.x*5)*saturate(Age*2.2-.5):min(m.x,1.5)*(Poudre()?.5f:3.2f))*Buoyancy*dt;if(Gerbe())v+=Turb(w,FireRadius*.32)*FireRadius*16*saturate(m.x*3)*dt;
  v+=Turb(w,FireRadius*.55)*FireRadius*9*saturate(m.y*1.4+m.w)*dt;if(Poudre()){v+=(Turb(w,.34)*13+Turb(w,.95)*9)*saturate((m.x+m.z)*2)*exp(-Age*.8)*dt;float p=PartChoc();if(p>0){float3 t;float e=Froisse(w,t);v=lerp(v,t,saturate(e*2.5)*p*(1-exp(-dt*40)));}}
  [loop]for(int i=0;i<NB;i++){float a=Age-Imp[i].w;if(a<0||a>1.2)continue;
   float R=Bo[i].a.x;float3 o=Imp[i].xyz;
   if(a<.16&&!Poudre()){ // souffle : chasse l'air vers l'exterieur, de travers selon le bruit
    float3 d=w-(o+float3(0,0,R*.45*HAUT));float l=length(d),Rn=R*(.8+1.1*(Noise4(d/(R*.42)+i*7.1+Seed).x-.5));
    float e=1-smoothstep(Rn*.6,Rn*1.15,l);
    v=lerp(v,d/max(l,.01)*R*3.2*(1+1.8*(Noise4(d/(R*.3)+i*3.3).y-.5))+float3(0,0,R*.9*Bo[i].a.w*HAUT),e*(1-exp(-dt*30)));}
   // jets de debris : entrainent l'air sur leur passage
   [loop]for(int j=0;j<PAR;j++){Jet q=Je[i*PAR+j];if(q.a.w<=0)continue;float3 pa=w-q.b.xyz,ba=q.a.xyz-q.b.xyz;float h=saturate(dot(pa,ba)/max(dot(ba,ba),1e-4));
    float e=1-length(pa-ba*h)/q.a.w;if(e>0)v=lerp(v,ba*q.b.w,saturate(e*2)*.8);}
   // anneau de poussiere au ras du sol
   if(a<.3&&Bo[i].b.x>0&&Air<.5){float2 r=w.xy-o.xy;float l=length(r);float e=exp(-pow((l-R*(.7+a*5))/(R*.3),2))*(1-smoothstep(R*.12,R*.45,hz));
    v.xy=lerp(v.xy,r/max(l,.01)*R*4.2*Bo[i].b.y,e*(1-exp(-dt*14)));}}
 }else if(Kind>1.5){ // arme a feu : souffle du canon, gerbe des impacts
  v*=exp(-(Pneu()?1.9:Je[0].c.x>.5?3.2:1.5)*dt);v.xy+=(Wind*.4-v.xy)*(1-exp(-dt*.5))*saturate(m.x+m.z);
  v.z+=(m.y*5+m.x*.55-m.z*.8)*Buoyancy*dt;v+=Turb(w,.30)*15*saturate(m.x*1.6+m.z)*dt;
  if(Pneu()){float p=PartPneu();if(p>0){float3 t;float e=Creve(w,t);v=lerp(v,t,saturate(e*1.5)*p);}
   // l'air qui frappe la route file au ras du sol et y souleve une nappe
   float a=Age-Imp[0].w,T=Je[0].a.w,hz=w.z-Je[0].b.z;if(a>.01&&a<.30){float2 r2=w.xy-Imp[0].xy;float l=length(r2),r=T*(.22+3.4*a);v.xy=lerp(v.xy,r2/max(l,.05)*3.6*sqrt(T)*(1-a/.30)*(.4+1.2*Noise4(float3(r2/max(l,.05)*2.2,Seed)).x),exp(-pow((l-r)/(.22*T),2))*(1-smoothstep(.06,.24,hz))*(1-exp(-dt*22)));}}else
  [loop]for(int i=0;i<NB;i++){float p=Part(i);if(p<=0)continue;float al,ra,e=Souffle_(i,w,al,ra);float3 n=Je[i*PAR].a.xyz;float f=Je[i*PAR].a.w;
   float3 t=Je[i*PAR].c.x>.5?(n*(1.0+.4*max(al,0))+(w-Imp[i].xyz-n*al)*1.5+(Noise4(w/.22+i*9.1+Imp[i].w*17).xyz-.5)*3.2):n*8*sqrt(f)*exp(-max(al,0)*1.8)*(.35+1.3*Noise4(w/.09+i*4.3+Imp[i].w*23).z);
   v=lerp(v,t,saturate(e*p*1.4));}
  if(pad0>.02){float l=length(w-Center);v.z+=pad0*3*dt*exp(-l*l/.006);}
 }else{
  float s=Taille*2;
  v*=exp(-.25*dt);
  v.xy+=(Wind*.9-v.xy)*(1-exp(-dt*.45))*saturate((hz-s)/(s*2));
  v.z+=(min(m.y,1.6)*11*s-m.x*.15+m.x*.9*saturate(1-v.z/(3*s)))*Buoyancy*dt;
  v+=Turb(w,s*.75)*s*(17*saturate(m.y*2+m.w)+3.5*saturate(m.x))*dt;
  [loop]for(int i=0;i<NB;i++){float vie=saturate((Age-Imp[i].w)/(pad0>.5?.35:1.5));if(vie<=0)continue;float3 d=w-Imp[i].xyz;
   float e=(1-smoothstep(s*.45,s*.95,length(d.xy)))*(1-smoothstep(s*.25,s*.6,abs(d.z-s*.1)));
   if(pad0>.5)e*=.6;v=lerp(v,float3(-d.xy*.9,2.6*sqrt(s)*vie),e*(1-exp(-dt*9)));}
  if(Flaque()){float3 d;float e=Eclate(w,s,d);if(e>0)v=lerp(v,float3(d.xy*9,3.2+d.z*4)*(.5+Noise4(d/(s*.4)).y),e*(1-exp(-dt*22)));}}
 if(Force>0)v=lerp(v,Bousculer(w,v,dt,H,SolGrille),min(Force,1));
 v*=Bord(c)*.12+.88;
 U4[id]=float4(v*min(1,60/max(length(v),.001)),0);
}
[numthreads(8,8,8)]void Curl(uint3 id:SV_DispatchThreadID){int3 c=id;
 float3 dx=F4(SAdv,c+int3(1,0,0)).xyz-F4(SAdv,c-int3(1,0,0)).xyz,dy=F4(SAdv,c+int3(0,1,0)).xyz-F4(SAdv,c-int3(0,1,0)).xyz,dz=F4(SAdv,c+int3(0,0,1)).xyz-F4(SAdv,c-int3(0,0,1)).xyz;
 float3 r=float3(dy.z-dz.y,dz.x-dx.z,dx.y-dy.x)/(2*H);U4[id]=float4(r,length(r));
}
[numthreads(8,8,8)]void Confine(uint3 id:SV_DispatchThreadID){int3 c=id;
 float3 g=float3(F4(SCurl,c+int3(1,0,0)).w-F4(SCurl,c-int3(1,0,0)).w,F4(SCurl,c+int3(0,1,0)).w-F4(SCurl,c-int3(0,1,0)).w,F4(SCurl,c+int3(0,0,1)).w-F4(SCurl,c-int3(0,0,1)).w);
 float3 f=cross(g/max(length(g),.0001),F4(SCurl,c).xyz)*H*Vorticity*(Kind<.5?5:7);
 float3 v=F4(SAdv,c).xyz;if(!Solid(c))v+=f*min(1,60/max(length(f),.001))*Dt;U4[id]=float4(v,Solid(c)?1:0);
}
// Ce qui brule dilate les gaz : c'est ce qui fait gonfler et bourgeonner la boule de feu.
float Dilatation(float3 c){
 float4 m=Reset>.5?0:F4(SMat,int3(c+Shift.xyz));float s=m.w*saturate(m.y*3)*(Kind<.5?3:1.2);
 if(Kind>1.5){float3 w=WorldCell(c);float al,ra;s=0;if(Pneu()){float3 t;return Creve(w,t)*PartPneu()*9;}[loop]for(int i=0;i<NB;i++){float p=Part(i);if(p>0)s+=Souffle_(i,w,al,ra)*p*(Je[i*PAR].c.x>.5?.6:5);}return s;} // les gaz se detendent
 if(Kind<.5){float3 w=WorldCell(c);[loop]for(int i=0;i<NB;i++){float a=Age-Imp[i].w;if(a<0||a>.14||Poudre())continue;float R=Bo[i].a.x;float l=length(w-Imp[i].xyz-float3(0,0,R*.5*HAUT));s+=(1-smoothstep(R*.4,R,l))*7;}}
 return s;}
[numthreads(8,8,8)]void Diverge(uint3 id:SV_DispatchThreadID){int3 c=id;
 if(F4(SForced,c).w>.5){U1[id]=0;return;}
 float d=F4(SForced,c+int3(1,0,0)).x-F4(SForced,c-int3(1,0,0)).x+F4(SForced,c+int3(0,1,0)).y-F4(SForced,c-int3(0,1,0)).y+F4(SForced,c+int3(0,0,1)).z-F4(SForced,c-int3(0,0,1)).z;
 U1[id]=d/(2*H)-Dilatation(id);
}
[numthreads(8,8,8)]void Clear1(uint3 id:SV_DispatchThreadID){U1[id]=0;}
// pression : sol impermeable, bords ouverts (nulle au-dehors)
float NP(int3 c,int3 n){return F4(SForced,n).w>.5?F1(SPres,c):F1(SPres,n);}
// Gauss-Seidel rouge/noir sur-relaxe, sur place : converge environ trois fois plus vite que Jacobi.
float UP(float ici,int3 n){return F4(SForced,n).w>.5?ici:U1[n];} // hors grille : lecture nulle (bord ouvert)
void Relaxer(uint3 id,uint couleur){int3 c=int3(id.x*2+((id.y+id.z+couleur)&1),id.y,id.z);
 if(F4(SForced,c).w>.5){U1[c]=0;return;}
 float p=U1[c];float s=UP(p,c+int3(1,0,0))+UP(p,c-int3(1,0,0))+UP(p,c+int3(0,1,0))+UP(p,c-int3(0,1,0))+UP(p,c+int3(0,0,1))+UP(p,c-int3(0,0,1));
 U1[c]=lerp(p,(s-H*H*F1(SDiv,c))/6,1.7);}
[numthreads(8,8,8)]void Rouge(uint3 id:SV_DispatchThreadID){Relaxer(id,0);}
[numthreads(8,8,8)]void Noir(uint3 id:SV_DispatchThreadID){Relaxer(id,1);}
[numthreads(8,8,8)]void Project(uint3 id:SV_DispatchThreadID){int3 c=id;
 float4 f=F4(SForced,c);if(f.w>.5){U4[id]=float4(VitSolide(c),0);return;}
 float3 g=float3(NP(c,c+int3(1,0,0))-NP(c,c-int3(1,0,0)),NP(c,c+int3(0,1,0))-NP(c,c-int3(0,1,0)),NP(c,c+int3(0,0,1))-NP(c,c-int3(0,0,1)))/(2*H);
 U4[id]=float4(f.xyz-g,0);
}
[numthreads(8,8,8)]void Predict(uint3 id:SV_DispatchThreadID){float3 c=id;
 if(Reset>.5||Solid(c)){U4[id]=0;return;}
 U4[id]=Grid(SMat,c+Shift.xyz-F4(SVel,id).xyz*Dt/H);
}
// Transport MacCormack de la matiere, puis combustion, refroidissement et sources.
[numthreads(8,8,8)]void Transport(uint3 id:SV_DispatchThreadID){
 float3 c=id,w=WorldCell(c);if(Solid(c)){U4[id]=0;return;}
 float3 v=F4(SVel,id).xyz;float dt=Dt;float4 m=0;
 if(Reset<.5){
  float4 fwd=F4(SPred,id),back=Grid(SPred,c+v*dt/H);
  m=fwd+.5*(Grid(SMat,c+Shift.xyz)-back);
  float3 up=floor(c+Shift.xyz-v*dt/H);float4 lo=1e8,hi=0;
  for(int z=0;z<2;z++)for(int y=0;y<2;y++)for(int x=0;x<2;x++){float4 q=F4(SMat,int3(up)+int3(x,y,z));lo=min(lo,q);hi=max(hi,q);}
  m=clamp(m,lo,hi);if(Kind>1.5)m=lerp(m,fwd,.75);} // la fumee de tir s'etale davantage
 float hz=w.z-Center.z;
 if(Kind<.5){
  float feu=1;[loop]for(int i=0;i<NB;i++){float a=Age-Imp[i].w;if(a>0)feu=Bo[i].a.y;}
  float brule=m.w*saturate(m.y*3)*saturate(dt*3.6/feu);
  m.w-=brule;m.y+=brule*1.5;m.x+=brule*.9*SmokeAmount;
  m.y-=dt*(m.y*m.y*1.15+m.y*.35)/feu;
  float fin=1+3*(1-Fade);
  if(Vapeur())m.x*=exp(-dt*(Gerbe()?.62f:Poudre()?.40f:.75f));m.x*=exp(-dt*fin*.693/max(1,SmokeHalfLife));m.z*=exp(-dt*fin*.693/max(1,SmokeHalfLife*.22));
  if(Poudre()){float p=PartChoc();if(p>0){float3 t;float e=Froisse(w,t)*p*dt*19,te=.10+.85*Bo[1].b.x;m.x+=e*(1-te)*SmokeAmount;m.z+=e*te*DustAmount;}}
  [loop]for(int i=0;i<NB;i++){float a=Age-Imp[i].w;if(a<0||a>1.2)continue;
   float R=Bo[i].a.x;float3 o=Imp[i].xyz;
   if(a<.12&&!Poudre()){ // charge : boule irreguliere de combustible incandescent
    float3 d=w-(o+float3(0,0,R*.5*HAUT));float4 n=Noise4(d/(R*.36)+i*11.7+Seed),n2=Noise4(d/(R*.16)+i*5.1);
    float Rn=R*(.72+1.0*(n.x-.5)+.5*(n2.x-.5));float e=1-smoothstep(Rn*.75,Rn,length(d));
    float grain=smoothstep(.3,.72,n.y*.65+n2.y*.35);
    m.w=max(m.w,e*(.25+1.6*grain)*(Poudre()||Gerbe()?0.f:Vapeur()?.10f:1.f));m.y=max(m.y,e*(.55+1.9*(1-grain))*Bo[i].a.z);m.x=max(m.x,e*smoothstep(.55,.85,n.z)*1.3*SmokeAmount);}
   [loop]for(int j=0;j<PAR;j++){Jet q=Je[i*PAR+j];if(q.a.w<=0)continue;float3 pa=w-q.b.xyz,ba=q.a.xyz-q.b.xyz;float h=saturate(dot(pa,ba)/max(dot(ba,ba),1e-4));
    float e=1-length(pa-ba*h)/q.a.w;if(e>0){float f=e*q.c.y*dt*26;m.x+=f*(1-q.c.z)*SmokeAmount;m.z+=f*q.c.z*DustAmount;m.y=max(m.y,q.c.x*saturate(e*2));}}
   if(a<.45&&Air<.5){float2 r=w.xy-o.xy;float l=length(r);float e=exp(-pow((l-R*(.7+a*4))/(R*.32),2))*(1-smoothstep(R*.08,R*.3,hz));
    float g=smoothstep(.42,.75,Noise4(w/(R*.2)+i*3.7).x);m.z+=e*g*dt*9*Bo[i].b.x*DustAmount;}}
 }else if(Kind>1.5){
  m.y*=exp(-dt*9);m.x*=exp(-dt*(.9+m.y*.5+2*(1-Fade)));m.z*=exp(-dt*(1.5+2*(1-Fade)));m.w=0;if(Pneu())m.xz*=exp(-dt*.9);
  if(Pneu()){float p=PartPneu();if(p>0){float3 t;float e=Creve(w,t)*p,n=Noise4(w/.09+Seed*2).x*.6+Noise4(w/.21+Seed).y*.7;n=smoothstep(.45,1.0,n);m.z+=e*dt*(1+26*n)*DustAmount;m.x+=e*dt*(1+34*n)*SmokeAmount;}
   // la poussiere de la route, soulevee autour de la roue
   float a=Age-Imp[0].w,T=Je[0].a.w,l=length(w.xy-Imp[0].xy),hz=w.z-Je[0].b.z;if(a>.01&&a<.30){float r=T*(.22+a*3.4);float2 u=(w.xy-Imp[0].xy)/max(l,.05);m.z+=exp(-pow((l-r)/(.15*T),2))*(1-smoothstep(.05,.17,hz))*smoothstep(.40,.72,Noise4(w/.12+Seed*4).z)*(.35+1.3*Noise4(float3(u*2.2,Seed)).x)*(1-a/.30)*dt*13*DustAmount;}}else
  [loop]for(int i=0;i<NB;i++){float p=Part(i);if(p<=0)continue;float al,ra,e=Souffle_(i,w,al,ra)*p;if(e<=0)continue;float f=Je[i*PAR].a.w,n=Noise4(w/.07+i*5.7+Imp[i].w*13).x*.6+Noise4(w/.17+i*2.3+Imp[i].w*7).y*.7;
   if(Je[i*PAR].c.x>.5)m.z+=e*f*(.45+3.2*n*n)*(1.25-.8*saturate(al))*DustAmount;else{m.x+=e*(.35+1.2*n)*min(f,1.6)*.95*SmokeAmount;m.y=max(m.y,e*(1-smoothstep(.05,.3,al)));}}
  if(pad0>.02){float l=length(w-Center);m.x+=pad0*dt*3*exp(-l*l/.0025)*SmokeAmount;} // le canon chaud fume encore
 }else{
  float s=Taille*2;
  float brule=m.w*saturate(dt*5);
  m.w-=brule;m.y+=brule*.9;m.x+=brule*(pad0>.5?.26:.40)*SmokeAmount;
  m.y-=dt*(m.y*m.y*2.4+m.y*.9)*(pad0>.5?.72:1);
  m.x*=exp(-dt*(.06+.5*(1-Fade)));m.z=0;
  [loop]for(int i=0;i<NB;i++){float vie=saturate((Age-Imp[i].w)/(pad0>.5?.35:1.5));if(vie<=0)continue;float3 d=w-Imp[i].xyz;
   float pl=Plat(d.z,s),e=(1-smoothstep(s*.55,s*1.05,length(d.xy)))*(pl>=0?pl:1-smoothstep(s*.2,s*.55,abs(d.z-s*.1)));if(e<=0)continue;
   float n=Noise4(float3(d.xy/(s*.34),d.z/(s*.4)-Time*2.4)+i*9.3+Seed).x*.65+Noise4(float3(d.xy/(s*.16),-Time*4.1)+i).y*.35;
   float g=smoothstep(.34,.62,n)*e*vie;
   m.w=max(m.w,g*1.15);m.y=max(m.y,g*1.05);}
  if(Flaque()){float3 d;float e=Eclate(w,s,d);if(e>0){float n=smoothstep(.25,.7,Noise4(d/(s*.3)+Seed*3).z);m.w=max(m.w,e*n*1.6);m.y=max(m.y,e*(.6+.9*n));}}}
 if(Force>0){float k=exp(-dt*Force*Diluer(w,H));m.x*=k;m.z*=k;}
 m*=lerp(1,Bord(c),saturate(dt*8));
 U4[id]=clamp(m,0,float4(4,3,4,3));
}
[numthreads(2,2,2)]void OccFine(uint3 id:SV_DispatchThreadID){ // blocs de 8 mailles
 // chaque lecture filtree couvre 2x2x2 mailles (de -1 a 8 autour du bloc)
 float3 b=id*8;float m=0;[loop]for(int z=0;z<5&&m<.00075;z++)[loop]for(int y=0;y<5;y++)[loop]for(int x=0;x<5;x++){float4 q=SMat.SampleLevel(L,(b+2*float3(x,y,z))/GridN,0);m=max(m,max(max(q.x,q.z),q.y*.2));}
 U1[id]=m>=.00075?1:0;
}
float4 Matter(float3 w){float3 t=(w-VolO)/(GridN*H);if(any(t<0)||any(t>1))return 0;return SMat.SampleLevel(L,t,0);}
[numthreads(8,8,8)]void Light(uint3 id:SV_DispatchThreadID){
 float3 w=VolO+(float3(id)+.5)*H*2;float s=0;
 [loop]for(int j=1;j<=9;j++){float4 m=Matter(w+LightDir*(j*j*.33+.5)*H);s+=(m.x+m.z)*(j*.66-.16)*H;}
 U1[id]=exp(-s*(Kind<.5?5/max(FireRadius,1):Kind>1.5?2.6:1.5/(Taille*2))*ShadowStrength);
}
// ------------------------------------------------------------------ image : matiere simulee + detail fin
// Le detail (bosses et creux) est entraine par la vitesse simulee : deux couches decalees dans le temps.
float Detail(float3 w,float3 v,float ech,float foot){
 float T=Kind<.5?1.1:.55,ta=Time/T,a=frac(ta),b=frac(ta+.5),wa=1-abs(2*a-1),n=0;
 [loop]for(int k=0;k<2;k++){float wk=k?1-wa:wa;if(wk<.12)continue;float f=k?b:a;
  float3 q=(w-v*((f-.5)*T))/ech+floor(ta+(k?.5:0))*float3(.37,.61,.23)+k*.5+Seed*.13;
  float4 x=SChou.SampleLevel(W,q,0);float nn=x.x*.62+x.z*.38;
  if(foot<ech*.03)nn=nn*.72+SChou.SampleLevel(W,q*2.9+.31,0).y*.28;n+=wk*nn;}
 n=(n-.5)/max(.6,sqrt(wa*wa+(1-wa)*(1-wa)))+.5;return n;}
float3 Flux(float3 w){float3 v=SVel.SampleLevel(L,(w-VolO)/(GridN*H),0).xyz;return v*min(1,(Kind<.5?FireRadius*1.6:3.5)/max(length(v),.001));}
float Ombre(float3 p){return SLight.SampleLevel(L,(p-VolO)/(GridN*H),0);}
// Parcourt la grille ; renvoie la couleur et le reste de transparence.
void Traverse(float3 ray,float surf,float jit,float3 light,float lum,out float3 col,out float tr){
 col=0;tr=1;
 float3 sr=float3(abs(ray.x)<1e-5?1e-5:ray.x,abs(ray.y)<1e-5?1e-5:ray.y,abs(ray.z)<1e-5?1e-5:ray.z);
 float3 a=(VolO-CamPos)/sr,b=(VolO+GridN*H-CamPos)/sr,mn=min(a,b),mx=max(a,b);
 float travel=max(0,max(mn.x,max(mn.y,mn.z))),ex=min(surf,min(mx.x,min(mx.y,mx.z)));
 float pixel=1/(Fy*LowSize.y);bool feu=Kind>.5;float s=Taille*2,contre=2.2*pow(saturate(dot(ray,LightDir)),6);
 [loop]for(int i=0;i<360&&travel<ex;i++){
  float3 pr=CamPos+ray*(travel+.001);float bs=8*H;int3 bl=int3(floor((pr-VolO)/bs));
  if(F1(SOcc,bl)<.5){float3 face=VolO+(float3(bl)+float3(ray.x>=0,ray.y>=0,ray.z>=0))*bs,nx=(face-pr)/sr;travel+=max(.01,min(nx.x,min(nx.y,nx.z))+.01);continue;}
  float st=max((feu?.8:.95)*H,travel*pixel*1.3),ds=min(ex-travel,st);float3 p=CamPos+ray*(travel+jit*ds);travel+=ds;
  // petite torsion : casse la regularite des mailles
  float4 tw=Noise4(p/(H*3.2)+float3(0,0,-Time*(feu?3:.6)));float3 pw=p+(tw.xyz-.5)*H*(feu?1.6:1.3);
  float4 m=Matter(pw);if(m.x+m.z<.012&&m.y<.1)continue;
  float prox=saturate((surf-travel+ds)/(2*H));
  float3 v=Flux(p);float n=Detail(p,v,H*(feu?20:26),travel*pixel);
  float matiere=m.x+m.z,co=1-exp(-matiere*(feu?1.1:2.0));
  float d=smoothstep(.0,.22,co+(n-.52)*(feu?1.15f:Gerbe()?1.9f:1.f)-.14)*saturate(co*6);if(Poudre())d=co*(.22+1.0*smoothstep(.26,.80,n+(co-.3)*.25)); // voile fin, sans bord dur
  float dust=saturate(m.z/max(matiere,.001));
  float te=m.y*(.30+1.65*saturate(1.12-n*1.4))+(n<.5?.0:-.06);
  float3 src=0;float al=0;
  if(d>.002){
   float sg=d*(feu?3.0/s*saturate(1.25-m.y*.9):(Gerbe()?3.0f:Poudre()?4.6f:Vapeur()?3.6f:11.f)/max(FireRadius,.5))*SmokeOpacity*(1-.55*dust);
   al=1-exp(-sg*ds*prox);
   float o=Ombre(p);float creux=saturate((n-.3)*2.2);o=max(o,.2*sqrt(o));
   float3 alb=feu?float3(.03,.028,.026):lerp(lerp(Bo[0].c.rgb,float3(.05,.045,.042),saturate(m.x*.35)*(Poudre()||Gerbe()?0.f:1.f)),Pous.rgb,dust);
   float bord=1+Sol.w*contre*exp(-d*1.6);   // a contre-jour, les bords minces s'allument
   float3 lit=alb*light*(Sol.rgb*(feu?2:1.6)*o*(.4+.8*creux)*bord+Voute.rgb*.42*(.35+.65*creux));
   float halo=Matter(p+float3(0,0,-H*5)).y; // le feu eclaire la fumee au-dessus de lui
   lit+=float3(1,.3,.05)*lum*FireBrightness*halo*(feu?1.6:2.6)*(1.1-creux);
   src=lit;}
  // flammes et incandescence
  float3 em=0;float af=0;
  if(te>.12){
   if(feu){float k=smoothstep(.18,.55,te+(n-.5)*.9);em=Braise(.28+te*.82)*lum*19*FireBrightness*k;af=1-exp(-k*3.0/s*ds*prox);}
   else{em=Braise(te*1.25-.22)*lum*(11+9*saturate(te-1.0))*FireBrightness;af=1-exp(-smoothstep(.12,.6,te)*d*16/max(FireRadius,.5)*ds*prox);}}
  if(feu){Loin(travel-ds*.5,tr*max(al,af*.5));col+=tr*(al*src*(1-af*.6)+af*em);tr*=1-max(al,af*.5);}
  else{float a2=max(al,af*.8);if(a2>0){Loin(travel-ds*.5,tr*a2);col+=tr*a2*lerp(src,em,saturate(af/max(al+af*.35,.001)));tr*=1-a2;}}
  if(tr<.02){tr=0;break;}}
}
float4 MarchBoom(float2 uv,float surfZ,float jit){
 float3 rd=RayDir(uv);float il=1/length(rd);float3 ray=rd*il;float surf=surfZ/il;
 float3 amb=SAmb.Load(int4(0,0,0,0)).rgb;float lum=max(dot(amb,float3(.2126,.7152,.0722)),.15);
 float3 sceneC=surf<20000?SScene.SampleLevel(L,uv,0).rgb:0,hit=CamPos+ray*surf;float pixel=1/(Fy*LowSize.y);
 float3 col;float tr;Traverse(ray,surf,jit,Lumiere(amb),lum,col,tr);
 float3 lueur=0;
 [loop]for(int j=0;j<NB;j++){float a=Age-Imp[j].w;float3 o=Imp[j].xyz;float R=Bo[j].a.x,lu=Bo[j].b.z,coup=Bo[j].b.w;
  // bombe qui arrive : point incandescent et trainee
  if(BombDir.w>.5&&a<1.6){float3 tete=o-BombDir.xyz*(250*max(-a,0));float3 ab=-BombDir.xyz*(a<0?90:90*saturate(1-a)),ao=CamPos-tete;float aa=max(dot(ab,ab),1e-3),b1=dot(ray,ab),c1=dot(ray,ao),e1=dot(ab,ao);
   float s=saturate((e1-b1*c1)/max(aa-b1*b1,1e-3)),t=max(0,b1*s-c1);if(t<surf){float d=length(CamPos+ray*t-(tete+ab*s)),fp=t*pixel,wd=max(.45+s*2.2,fp*.8),al=exp(-d*d/(wd*wd))*(1-s)*(a<0?.8:.8*saturate(1-a/1.6))*min(1,1.4/wd+.45);
    Loin(t,tr*al);col+=tr*al*lum*1.6*float3(.85,.85,.87);tr*=1-al;
    if(a<0){float r=max(.7,fp);float3 q=tete-CamPos;float tq=dot(q,ray);if(tq>0&&tq<surf){float dq=length(q-ray*tq);col+=float3(1,.6,.25)*lum*30*exp(-dq*dq/(r*r));}}}}
  if(a<=0)continue;
  // ecume a la surface de l'eau, qui s'etale puis se defait
  if(Pous.w>.5&&Air<.5&&tr>.01&&ray.z<-1e-4){float3 q=CamPos+ray*min((o.z-CamPos.z)/ray.z,surf)-o;float rq=length(q.xy),Rc=R*(.9+1.7*(1-exp(-a*.8)));if(rq<Rc*1.3&&abs(q.z)<1.4){
    float2 u=q.xy/R;float n=Noise4(float3(u*2.3+a*.10,j*3.1+Seed)).x*.55+Noise4(float3(u*6.1-a*.16,j+a*.12)).y*.30+Noise4(float3(u*15,a*.3)).z*.15,b=1-smoothstep(Rc*.45,Rc*1.2,rq),e=b*exp(-a*.16);
    float al=smoothstep(.62-.50*e,.80-.36*e,n)*saturate(b*3)*saturate(a*7)*(.25+.65*e);Loin(min((o.z-CamPos.z)/ray.z,surf),tr*al);col+=tr*al*Lumiere(amb)*(Sol.rgb*.75+Voute.rgb*.30)*Pous.rgb*.95;tr*=1-al;}}
  if(Air<.5&&surf<20000&&tr>.01){float3 q=hit-o;float rq=length(q.xy),Rc=R*1.1;if(Pous.w<.5&&Bo[j].c.w>-1.5&&rq<Rc*1.5&&abs(q.z)<2.5){
    float n=Noise4(float3(q.xy*3/Rc,j*3.1+Seed)).x*.6+Noise4(float3(q.xy*11/Rc,j)).y*.4;
    float al=(1-smoothstep(Rc*.2,Rc*(.4+1.05*n),rq))*(1-smoothstep(1.2,2.5,abs(q.z)))*.62*saturate(a*8);
    Loin(surf,tr*al);col+=tr*al*(sceneC*.16+float3(1,.24,.03)*exp(-a*.6)*smoothstep(.6,.8,n)*(1-smoothstep(0,Rc*.8,rq))*lum*6);tr*=1-al;}
   float3 v=hit-(o+float3(0,0,R*.8));float d2=dot(v,v)/(81*R*R),f=saturate(1-d2);f*=f;
   lueur+=tr*sceneC*float3(1,.52,.2)*f*(4.2*lu+14*coup*FlashPower)*R*R/(dot(v,v)*.45+R*R)*FireBrightness;}
  // onde de choc : une coquille d'air comprime, claire sur son bord, qui file vers l'exterieur
  float on=Bo[j].c.w;if(on>0&&a<.24){float Re=R*.7+75*a,ep=R*.10+3.2*a,k=1-a/.24;float3 oc=o+float3(0,0,R*.4*HAUT)-CamPos;float tc=dot(oc,ray),d2=max(dot(oc,oc)-tc*tc,0),x2=Re*Re-d2;
   if(x2>0){float de=sqrt(x2),di=sqrt(max((Re-ep)*(Re-ep)-d2,0)),ch=0;ch+=saturate((surf-(tc-de))/max(de-di,.01))*step(0,tc-di);ch+=saturate((surf-(tc+di))/max(de-di,.01))*step(0,tc+de);
    float al=(1-exp(-ch*(de-di)/ep*.22))*on*k*.9;Loin(clamp(tc,0,surf),tr*al);col+=tr*al*lum*float3(1.25,1.3,1.4);tr*=1-al;}}
  if(lu>0||coup>.01){float3 oc=o+float3(0,0,R)-CamPos;float tc=clamp(dot(oc,ray),0,surf+R);oc-=ray*tc;float d2=dot(oc,oc)/(R*R),bord=saturate(1-d2/64);
   lueur+=float3(1,.42,.11)*lum*FireBrightness*lu*bord*bord*(.45*exp(-d2*.55)+.12*exp(-d2*.09));
   lueur+=float3(1,.80,.52)*lum*FlashPower*coup*bord*(30*exp(-d2*1.6)+3*exp(-d2*.10));}}
 Traits(ray,surf,lum,col,saturate(tr+.12));
 return float4((col+lueur)*Fade,(1-tr)*Fade);
}
float4 MarchFeu(float2 uv,float surfZ,float jit){
 float3 rd=RayDir(uv);float il=1/length(rd);float3 ray=rd*il;float surf=surfZ/il,s=Taille*2;
 float3 amb=SAmb.Load(int4(0,0,0,0)).rgb;float lum=max(dot(amb,float3(.2126,.7152,.0722)),.15);
 float3 col;float tr;Traverse(ray,surf,jit,Lumiere(amb),lum,col,tr);
 [loop]for(int i=0;i<NB;i++){float vie=saturate((Age-Imp[i].w)/(pad0>.5?.3:2))*(pad0>.5?2.1/NB:1);if(vie<=0)continue;float3 o=Imp[i].xyz+float3(0,0,.7*s);
  float vac=(.68+.34*Noise4(float3(Time*6.5,i*5.3,Seed)).x+.22*(Noise4(float3(Time*17,i,3)).x-.5))*vie*FireBrightness;
  if(surf<400&&tr>.01){float3 q=CamPos+ray*surf-o;float d2=dot(q,q)/(s*s),f=saturate(1-d2/100);if(f>0)col+=tr*SScene.SampleLevel(L,uv,0).rgb*float3(1,.42,.12)*3.6*f*f/(1+d2*.55)*vac;}
  float3 v=o-CamPos;float tm=dot(v,ray);if(tm>0&&tm<surf+1){v-=ray*tm;float d2=dot(v,v)/(s*s),f=saturate(1-d2/36);col+=float3(1,.36,.07)*lum*.36*exp(-d2*.32)*f*vac;}}
 Traits(ray,surf,lum,col,saturate(tr+.1));
 return float4(col*Fade,(1-tr)*Fade);
}
// Lumiere du sol autour des impacts, rapportee a celle de l'image : a l'ombre, la poussiere est a l'ombre aussi.
float Eclairage(float lum){bool canon=Je[0].c.x<.5,pneu=Pneu();float s=0,n=0;
 [loop]for(int i=0;i<NB;i++){float3 no=pneu?float3(0,0,1):Je[i*PAR].a.xyz,u=normalize(cross(no,abs(no.z)>.8?float3(1,0,0):float3(0,0,1))),v=cross(no,u);
  [loop]for(int k=0;k<4;k++){float t=k*1.571+i*.7;float3 w=(pneu?float3(Imp[0].xy+Je[0].a.xy*.75,Je[0].b.z):Imp[i].xyz)+(u*cos(t)+v*sin(t))*.45+no*.02-CamPos;float z=dot(w,CamFwd);if(z<.2)continue;
   float2 uv=float2(.5+dot(w,CamRight)/z*Fx,.5-dot(w,CamUp)/z*Fy);if(any(uv<.01)||any(uv>.99)||!canon&&SceneZ(uv)<z-.35)continue; // hors de l'image, ou cache par le tireur
   s+=min(dot(SScene.SampleLevel(L,uv,0).rgb,float3(.2126,.7152,.0722)),lum*3);n+=1;}}
 return n>0?clamp(pow(max(s/n/lum,0)*1.4,.75)*(canon?1:1.25),.12,canon?.9:1.2):.6;}
// fumee de tir : fine et claire au canon, plus dense et de la couleur du mur aux impacts
float4 MarchTir(float2 uv,float surfZ,float jit){
 float3 rd=RayDir(uv);float il=1/length(rd);float3 ray=rd*il;float surf=surfZ/il;
 float3 amb=SAmb.Load(int4(0,0,0,0)).rgb;float lum=max(dot(amb,float3(.2126,.7152,.0722)),.15);float loc=Eclairage(lum);float3 light=Lumiere(amb)*loc,col=0;float tr=1;
 float eclair=0;int der=0;if(Je[0].c.x<.5)[loop]for(int i=0;i<NB;i++){float a=Age-Imp[i].w;if(a>=0&&a<.055&&1-a/.055>eclair){eclair=1-a/.055;der=i;}}
 float3 sr=float3(abs(ray.x)<1e-5?1e-5:ray.x,abs(ray.y)<1e-5?1e-5:ray.y,abs(ray.z)<1e-5?1e-5:ray.z);
 float3 a=(VolO-CamPos)/sr,b=(VolO+GridN*H-CamPos)/sr,mn=min(a,b),mx=max(a,b);
 float travel=max(0,max(mn.x,max(mn.y,mn.z))),ex=min(surf,min(mx.x,min(mx.y,mx.z))),pixel=1/(Fy*LowSize.y);
 [loop]for(int k=0;k<200&&travel<ex;k++){
  float3 pr=CamPos+ray*(travel+.0005);float bs=8*H;int3 bl=int3(floor((pr-VolO)/bs));
  if(F1(SOcc,bl)<.5){float3 face=VolO+(float3(bl)+float3(ray.x>=0,ray.y>=0,ray.z>=0))*bs,nx=(face-pr)/sr;travel+=max(.002,min(nx.x,min(nx.y,nx.z))+.002);continue;}
  float st=max(H*.9,travel*pixel*1.3),ds=min(ex-travel,st);float3 p=CamPos+ray*(travel+jit*ds);travel+=ds;
  float4 tw=Noise4(p/(H*3)+float3(0,0,-Time));float4 m=Matter(p+(tw.xyz-.5)*H*1.4);float q=m.x+m.z;if(q<.006)continue;
  float n=Detail(p,Flux(p),H*13,travel*pixel),co=1-exp(-q*1.5),du=saturate(m.z/q);
  float d=co*lerp(.18+1.25*smoothstep(.30,.74,n+(co-.35)*.22),.42+.80*smoothstep(.22,.82,n+(co-.3)*.3),du);if(d<.002)continue;
  float al=1-exp(-d*lerp(3.6,4.4,du)*SmokeOpacity*ds*saturate((surf-travel+ds)/(1.5*H)));
  float o=Ombre(p),cr=saturate((n-.3)*2.2);o=max(o,.25*sqrt(o));float3 alb=lerp(float3(.46,.46,.47),Bo[0].c.rgb,du);
  
  float3 lit=alb*light*(Sol.rgb*1.6*o*(.5+.7*cr)+Voute.rgb*.5*(.4+.6*cr))*lerp(1,.86,du);
  if(eclair>0){float3 e=p-Imp[der].xyz;lit+=float3(1,.55,.2)*lum*eclair*2.2*FireBrightness/(1+dot(e,e)*14);}
  Loin(travel-ds*.5,tr*al);col+=tr*al*lit;tr*=1-al;if(tr<.02)break;}
 if(eclair>0){float3 o=Imp[der].xyz,n=Je[der*PAR].a.xyz;float f=Je[der*PAR].a.w; // gaz incandescents, dans l'axe
  float al_=frac(Imp[der].w*47.13+Seed),be=frac(Imp[der].w*91.7);float3 co_=normalize(cross(n,float3(0,0,1))+1e-4),su=cross(co_,n);
  // une langue dans l'axe et deux courtes sur les cotes, differentes a chaque coup
  [loop]for(int j=0;j<3;j++){float an=be*3.1+(j-1)*(2.3+al_);float3 ab=j?normalize(n*(j>1?.35:.9)+co_*cos(an)+su*sin(an))*(j>1?.05+.05*be:.06+.07*al_)*sqrt(f):n*(.24+.18*al_)*f;float3 ao=CamPos-o-n*.015;float aa=dot(ab,ab),b1=dot(ray,ab),c1=dot(ray,ao),e1=dot(ab,ao);float s=saturate((e1-b1*c1)/max(aa-b1*b1,1e-4)),t=max(0,b1*s-c1);
  if(t<surf+.05){float3 q=CamPos+ray*t;float bru=.6+.8*Noise4(q/.05+Imp[der].w*31).x,r=(j?.014+.018*s:.026+.062*s*(1-s*.8))*sqrt(f)*bru+t*pixel*.4,x=length(q-(o+ab*s))/r;
   col+=lum*eclair*FireBrightness*(float3(1,.62,.24)*16*exp(-x*x*1.6)+float3(1,.45,.12)*.45*exp(-x*.55))*(j?.38:1);}}
  if(surf<60){float3 q=CamPos+ray*surf-o;col+=tr*SScene.SampleLevel(L,uv,0).rgb*float3(1,.6,.28)*eclair*2.6*f/(1+dot(q,q)*.8)*pow(saturate(1-dot(q,q)/30),2);}}
 Traits(ray,surf,lum*lerp(1,loc,.6),col,saturate(tr+.12));return float4(col*Fade,(1-tr)*Fade);
}
[numthreads(8,8,1)]void BoomCS(uint3 id:SV_DispatchThreadID){uint2 c=id.xy+uint2(Zone.xy);if(any(float2(c)>=LowSize))return;
 Poser(c,MarchBoom((float2(c)+.5)/LowSize,SLowZ.Load(int3(c,0)),Grain(c)));}
[numthreads(8,8,1)]void FeuCS(uint3 id:SV_DispatchThreadID){uint2 c=id.xy+uint2(Zone.xy);if(any(float2(c)>=LowSize))return;
 float2 uv=(float2(c)+.5)/LowSize;float z=SLowZ.Load(int3(c,0));Poser(c,Kind>1.5?MarchTir(uv,z,Grain(c)):MarchFeu(uv,z,Grain(c)));}
// ------------------------------------------------------------------ nucleaire, a l'echelle reelle
#include "nuke.hlsli"
// ------------------------------------------------------------------ image finale
float4 Upsample(float2 uv){
 float2 g=uv*LowSize-.5;if(any(g<Zone.xy-1)||any(g>Zone.zw+1))return 0;
 float ref=SceneZ(uv);int2 b=int2(floor(g+.5));float4 v=0;float t=0;int2 mxp=int2(LowSize)-1;float dz[9];float nr=1e9;int k=0;
 for(k=0;k<9;k++){dz[k]=abs(SLowZ.Load(int3(clamp(b+int2(k%3-1,k/3-1),0,mxp),0))-ref);nr=min(nr,dz[k]);}
 for(k=0;k<9;k++){int2 q=b+int2(k%3-1,k/3-1);float2 e=float2(q)-g;float w=exp(-dot(e,e)*1.6)*exp(-min(40,(dz[k]-nr)/max(ref*.015,.05)));v+=SLow.Load(int3(clamp(q,0,mxp),0))*w;t+=w;}
 return v/max(t,1e-6);
}
float3 Mix(float3 s,float4 v,float2 uv){
 if(Debug>.5&&uv.x<.08&&uv.y<.08)return SAmb.Load(int4(0,0,0,0)).rgb*8.5;
 return s*(1-v.a)+v.rgb;}
[numthreads(8,8,1)]void Compose(uint3 id:SV_DispatchThreadID){if(any(float2(id.xy)>=FullSize))return;
 float2 uv=(float2(id.xy)+.5)/FullSize;float4 s=SScene.Load(int3(id.xy,0));U2[id.xy]=float4(Mix(s.rgb,Upsample(uv),uv),s.a);}
[numthreads(8,8,1)]void ComposeOut(uint3 id:SV_DispatchThreadID){uint w,h;U2.GetDimensions(w,h);if(id.x>=w||id.y>=h)return;
 float2 uv=(float2(id.xy)+.5)/float2(w,h);float4 v=Upsample(uv);if(v.a<1e-5&&dot(v.rgb,1)<1e-5&&Debug<.5)return;float4 s=U2[id.xy];U2[id.xy]=float4(Mix(s.rgb,v,uv),s.a);}
