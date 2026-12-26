// Fumee de pneus et poussiere de terre. [REPRIS] de gta6-volumetric-drift-smoke (fumee.hlsl), lui-meme
// un portage de DriftVolume / Volumetric Drift Smoke : maille fine de 12,5 cm autour de la voiture et trainee
// de 160 m dans le monde. Ajouts de Volumetriks : la terre (4e canal), la couleur du sol, les personnes, les
// helicopteres et le souffle des explosions (obstacles.hlsli), un solveur de pression rouge/noir plus rapide.
#define NX 128
#define NY 128
#define NZ 64
static const float H=.125;                 // maille fine : 12,5 cm, volume 16 x 16 x 8 m
static const float3 N=float3(NX,NY,NZ), EXT=float3(16,16,8);
#define TX 320
#define TZ 20
static const float TH=.5;                  // trainee : 50 cm, 160 x 160 x 10 m
static const float3 TN=float3(TX,TX,TZ);

cbuffer C:register(b0){
 float4 P[14];          // 0 part de sable,-,-,- 1 centre,sol 2 droite,demi-larg 3 avant,demi-long 4 vitesse,demi-haut 5 cam 6 camdroite,fx 7 camhaut,fy 8 camavant 10-13 roues,emission
 float4 PrevWheel[4]; float4 WheelAct;
 float3 VolO; float SimDelta; float3 VolPrev; float SimYaw;
 float3 TrailO; float Time; float3 TrailPrev; float AmbK;
 float3 BMin; float NObs; float3 BMax; float Reset;
 float2 LowSize,FullSize; float2 DepthAB; float PrevValid,Debug;
 float3 LightDir; float SurfaceSoftness;
 float EmissionRate,SourceWidth,SourceLength,MaturationSeconds;
 float MovingEmission,SourcePulse,WheelSwirl,WheelRadius;
 float WheelSwirlWidth,WheelWake,Buoyancy,HeatLifetime;
 float UpperStart,UpperTransition,UpperLift,LowerTurbulence;
 float UpperTurbulence,TurbulenceScale,MotionSpeed,Vorticity;
 float LowerHalfLife,UpperHalfLife,AirDrag,WindX;
 float WindY,TrafficStrength,SmokeOpacity,SmokeBrightness;
 float ShadowStrength,BillowContrast,UpperErosion,DetailScale;
 float DetailStrength,FarStepScale,RenderDistance,FineRaySteps;
 float3 SmokeTint; float TintSuivi; float BurnJet,AmbGain,Young,Image; float4 Roule; float4 Caisse;
 float4 Terre;       // terre soulevee par chaque roue
 float4 TeinteTerre; // couleur de repli, part de la couleur du sol mesuree
 float AvecTerre,NSouf,TerreDemiVie,TerreOpacite;
 float4 Obs[48]; float4 Souf[4]; float4 SoufV[4];
 float4 Gx,Gcadre,Gteinte[9],Gr[256]; float4 Mot[4]; float4 Jour,Voute; float4 Boule; /* calque des explosions : present, partie utilisee */ /* fumee du moteur : 0 source, debit ; 1 source precedente, demi-largeur ; 2 couleur, opacite ; 3 hauteur du capot, sens (1 : moteur a l'avant), active, demi-vie */ // projections : nombre, ombre au sol ; cadre dans l'image ; couleurs ; position-rayon, trait-nature // Caisse : demi-largeur, demi-longueur, protection. Roule : sens et vitesse visibles des pneus arriere, force
};
Texture3D<float4> SVel:register(t0); Texture3D<float4> SAdv:register(t1); Texture3D<float4> SCurl:register(t2);
Texture3D<float4> SForced:register(t3); Texture3D<float> SDiv:register(t4); Texture3D<float> SPres:register(t5);
Texture3D<float4> SMat:register(t6); Texture3D<float4> SPred:register(t7); Texture3D<float4> STrail:register(t8);
Texture3D<float> SOcc:register(t9); Texture3D<float> SOccF:register(t10); Texture3D<float> SLight:register(t11);
Texture3D<float4> SNoise:register(t12); Texture2D<float4> SScene:register(t13); Texture2D<float> SDepth:register(t14);
Texture2D<float4> SLow:register(t15); Texture2D<float> SLowZ:register(t16); Texture3D<float4> SAmb:register(t17);
RWTexture3D<float4> U4:register(u0); RWTexture3D<float> U1:register(u0); RWTexture2D<float4> U2:register(u0);
RWTexture2D<float> UZ:register(u1); RWTexture3D<float2> UD:register(u1); RWTexture3D<float> US:register(u1);
Texture2D<float4> SBoule:register(t21);Texture2D<float4> SLoin:register(t22); // explosions, feux et tirs de cette image : couleur, distance et etalement
Texture3D<float2> STerre:register(t18); // terre et fumee de moteur de la trainee
Texture3D<float> SSuie:register(t19); Texture3D<float> SSuieP:register(t20); // fumee de moteur : maille fine, et son etat predit
#define MOTEUR (Mot[3].z>.5)
SamplerState L:register(s0); SamplerState W:register(s1);

#define SOL P[1].w
#define SABLE P[0].x                       // sol sous les roues : 1 = sable, lourd, qui retombe et garde la couleur de la plage
float Hash3(float3 p){p=frac(p*.1031);p+=dot(p,p.yzx+33.33);return frac((p.x+p.y)*p.z);}
[numthreads(8,8,8)]void Noise(uint3 id:SV_DispatchThreadID){float3 c=id;U4[id]=float4(Hash3(c),Hash3(c+float3(17,59,11)),Hash3(c+float3(43,7,31)),Hash3(c+float3(71,19,5)));}
float4 Noise4(float3 p){float3 c=floor(p),f=p-c;f=f*f*(3-2*f);return SNoise.SampleLevel(W,(c+f+.5)/64,0);}
#include "obstacles.hlsli"
float3 WorldCell(float3 c){return VolO+(c+.5)*H;}
float4 F4(Texture3D<float4> t,int3 c){return t.Load(int4(c,0));}         // hors bornes : 0
float F1(Texture3D<float> t,int3 c){return t.Load(int4(c,0));}
float4 Grid(Texture3D<float4> t,float3 c){ // c en cellules, centre = entier
 if(any(c<0)||any(c>N-1))return 0;return t.SampleLevel(L,(c+.5)/N,0);}
float4 TrailSample(float3 w,float3 o){float3 c=(w-o)/TH;if(any(c<.5)||any(c>TN-.5))return 0;return STrail.SampleLevel(L,c/TN,0);}
float FineWeight(float3 w,float3 o){float3 d=min(w-o,o+EXT-w);return smoothstep(.5,2.5,min(d.x,min(d.y,d.z*3)));}
float TerreLoin(float3 w,float3 o){if(AvecTerre<.5)return 0;float3 c=(w-o)/TH;if(any(c<.5)||any(c>TN-.5))return 0;return STerre.SampleLevel(L,c/TN,0).x;}
float SuieLoin(float3 w,float3 o){if(!MOTEUR)return 0;float3 c=(w-o)/TH;if(any(c<.5)||any(c>TN-.5))return 0;return STerre.SampleLevel(L,c/TN,0).y;}
float SuiePres(float3 c){if(!MOTEUR||any(c<0)||any(c>N-1))return 0;return SSuie.SampleLevel(L,(c+.5)/N,0);}
float UpperPlume(float3 w){return smoothstep(UpperStart,UpperStart+max(.5,UpperTransition),w.z-SOL);}
float SmokeDecay(float3 w){return .69314718/max(.3,lerp(LowerHalfLife,UpperHalfLife,UpperPlume(w)));}
float GlisseLat(int k){return dot(P[4].xyz+cross(float3(0,0,SimYaw),P[10+k].xyz-P[1].xyz),P[2].xyz);} // + = la roue part vers la droite
bool Solid(float3 c){
 float3 w=WorldCell(c),q=w-P[1].xyz;if(w.z<SOL+.03)return true;if(TrafficStrength>0&&ObstacleEn(w)>=0)return true;
 if(abs(dot(q,P[2].xyz))<Caisse.x&&abs(dot(q,P[3].xyz))<P[3].w&&w.z>SOL+.26&&w.z<P[1].z+P[4].w){
  if(MOTEUR&&Mot[0].w>.004&&w.z>Mot[3].x&&dot(w-Mot[0].xyz,P[3].xyz)*Mot[3].y>-.35)return false; // au-dessus du capot, c'est l'air libre
  for(int k=0;k<4;k++){if(k<2&&P[10+k].w<=.004)continue;float3 r=w-P[10+k].xyz-float3(0,0,.11);float a=dot(r,P[3].xyz);if(a*a+r.z*r.z<.21)return false;}   // passage de roue ouvert
  return true;}
 return false;
}
float3 WallVel(float3 c){float3 w=WorldCell(c);if(w.z<SOL+.03)return 0;int a=TrafficStrength>0?ObstacleEn(w):-1;if(a>=0)return Obs[a*4+3].xyz;return P[4].xyz+cross(float3(0,0,SimYaw),w-P[1].xyz);}
// ------------------------------------------------------------------ simulation fine
[numthreads(8,8,8)]void Advect(uint3 id:SV_DispatchThreadID){
 float3 c=id,w=WorldCell(c);if(Solid(c)){U4[id]=float4(WallVel(c),0);return;}
 float dt=SimDelta;float3 prev=(w-VolPrev)/H-.5,v=0;float4 m=0;float su=0;
 if(Reset<.5){
  v=Grid(SVel,prev).xyz;v=Grid(SVel,prev-v*dt/H).xyz;
  v=lerp(TrailSample(w,TrailPrev).yzw,v,FineWeight(w,VolPrev));m=Grid(SMat,prev);su=SuiePres(prev);}
 float upper=UpperPlume(w);v*=exp(-.15*AirDrag*dt);v.xy+=float2(WindX,WindY)*(1-exp(-dt*.15*AirDrag));
 float rise=smoothstep(.15,.85,w.z-SOL);v.z+=(m.y*Buoyancy*lerp(.45,1,rise)-m.x*.025-min(m.w,2)*lerp(.22,.6,SABLE))*dt;
 float3 q=w-P[1].xyz,o=max(float3(abs(dot(q,P[2].xyz))-Caisse.x,abs(dot(q,P[3].xyz))-P[3].w,abs(q.z)-P[4].w),0);
 v=lerp(v,WallVel(c),exp(-dot(o,o)/.10)*min(1,dt*.7));
 float3 axle=P[2].xyz,fw=P[3].xyz;float speed=dot(P[4].xyz,fw),dir=speed<-.5?-1:1;
 for(int k=0;k<4;k++){if(k<2&&P[10+k].w<=0)continue; // deux tourbillons de pneu + tourbillons contraires qui pelent la fumee
  float4 e=P[10+k];float side=(k&1)?1:-1;float3 r=w-(e.xyz+axle*(side*.035)+float3(0,0,.12));
  float axis=dot(r,axle);float3 rad=r-axle*axis;float act=saturate(max(e.w,WheelAct[k])*1.5);
  float R=max(.2,WheelRadius),wd=max(.12,WheelSwirlWidth);if(act<=0||any(abs(r)>3*(R+wd)))continue;
  float env=exp(-dot(rad,rad)/(R*R)-axis*axis/(wd*wd));
  float om=-clamp(speed/.34+dir*max(e.w,WheelAct[k])*14,-26,26);
  v+=(cross(axle,rad)*om-v)*env*(1-exp(-dt*7*WheelSwirl))*act;
  // la gomme qui patine jette la fumee vers l'arriere, surtout voiture presque arretee
  float3 jt=r+fw*dir*.35+float3(0,0,.12);float jet=exp(-dot(jt,jt)/.16)*act*(1-smoothstep(3,12,abs(speed)));
  v+=(fw*(-dir*BurnJet)+axle*(side*BurnJet*.22)+float3(0,0,BurnJet*.16)-v)*jet*(1-exp(-dt*14));
  float along=dot(r,fw)*dir,behind=(1-smoothstep(-.6,.15,along))*exp(-along*along/1.6);
  float3 wr=axis*axle+float3(0,0,r.z-.15);float wake=behind*exp(-dot(wr,wr)/(.8*R*R));
  v+=cross(fw*dir,wr)*(-side)*wake*act*WheelWake*dt*5*(1+min(abs(speed),20)*.12);}
 if(AvecTerre>.5)for(int j=0;j<4;j++){ // la terre : arrachee par la roue, jetee en arriere et vers le haut, elle s'ouvre en gerbe
  float a=Terre[j];if(a<=.01)continue;float3 r=w-P[10+j].xyz;if(any(abs(r)>2.2))continue;
  float ax=dot(r,axle),al=dot(r,fw)*dir+.55,patine=WheelAct[j],vs=min(abs(speed),25);
  float env=exp(-ax*ax/.16-al*al/.42-pow(r.z-.12,2)/.14)*a;
  float3 jet=P[4].xyz*(.42-.25*patine)-fw*dir*(1.0+6*patine)+axle*(ax*5.0)+float3(0,0,(1.5+.13*vs+2.6*patine)*lerp(1,.92,SABLE));
  jet+=(Noise4(w*2.3+float3(j*7.3,Time*5,Time*3)).xyz-.5)*float3(6,6,5)*(.5+vs*.07);
  v=lerp(v,jet,env*(1-exp(-dt*16)));}
 if(AvecTerre>.5&&m.w>.002){ // derriere la voiture, l'air aspire remplit le vide en bouillonnant et souleve la poussiere
  float al=-dot(q,fw)*dir-P[3].w,ax=dot(q,axle),hz=w.z-SOL,vs=min(abs(speed),25);
  if(al>-.6&&al<9&&abs(ax)<2.6&&hz<3.2){float k=smoothstep(-.6,.4,al)*exp(-max(al,0)*max(al,0)/22-ax*ax/2.2-hz*hz/3.2);
   float4 a1=Noise4(w*.95+float3(0,0,-Time*2.1)),a2=Noise4(w*2.1+float3(Time*2.7,0,5));
   v+=((a1.xyz-.5)*float3(1,1,.9)*2+(a2.xyz-.5)+float3(0,0,.16)+axle*(ax*.10))*k*vs*4.2*dt;}}
 if(MOTEUR){v.z+=min(su,1.5)*1.5*dt*exp(-max(w.z-SOL-2.5,0)*.35); // la fumee chaude du moteur monte d'elle-meme
  if(Mot[0].w>.004){float3 r=w-Mot[0].xyz;float ax=dot(r,axle),al=dot(r,fw);
   float env=exp(-al*al/.09-pow(max(abs(ax)-Mot[1].w,0),2)/.03-pow(r.z-.10,2)/.035)*Mot[0].w; // elle fuse par les joints du capot, par bouffees
   if(env>.004){float4 g=Noise4(float3(ax*2.6,al*2.6,Time*1.9));float3 jet=P[4].xyz*.80+axle*(ax*.9+(g.x-.5)*1.6)+fw*((g.y-.5)*1.3)+float3(0,0,.75+1.7*g.z*Mot[0].w);v=lerp(v,jet,env*(1-exp(-dt*12)));}}}
 float t=Time*MotionSpeed;float3 n=w/max(.4,TurbulenceScale);
 float3 ed=float3(sin(n.y*2.1+t)*cos(n.z*1.7),sin(n.z*2.2-t*.7)*cos(n.x*1.6),sin(n.x*1.9+t*.5)*cos(n.y*2));
 ed+=float3(sin(n.y*3.4-t*.6)*cos(n.z*2.3),sin(n.z*3.1+t*.5)*cos(n.x*2.8),sin(n.x*3.2-t*.4)*cos(n.y*2.6))*upper*.35;
 v+=ed*min(m.x+.25*m.z+m.w*2.2+su*1.3,1.6)*dt*lerp(LowerTurbulence,UpperTurbulence,upper);
 if(TrafficStrength>0)v=lerp(v,Bousculer(w,v,dt,H,SOL),min(TrafficStrength,1));
 U4[id]=float4(v*min(1,30/max(length(v),.001)),0);
}
[numthreads(8,8,8)]void Curl(uint3 id:SV_DispatchThreadID){int3 c=id;
 float3 dx=F4(SAdv,c+int3(1,0,0)).xyz-F4(SAdv,c-int3(1,0,0)).xyz,dy=F4(SAdv,c+int3(0,1,0)).xyz-F4(SAdv,c-int3(0,1,0)).xyz,dz=F4(SAdv,c+int3(0,0,1)).xyz-F4(SAdv,c-int3(0,0,1)).xyz;
 float3 r=float3(dy.z-dz.y,dz.x-dx.z,dx.y-dy.x)/(2*H);U4[id]=float4(r,length(r));
}
[numthreads(8,8,8)]void Confine(uint3 id:SV_DispatchThreadID){int3 c=id;
 float3 g=float3(F4(SCurl,c+int3(1,0,0)).w-F4(SCurl,c-int3(1,0,0)).w,F4(SCurl,c+int3(0,1,0)).w-F4(SCurl,c-int3(0,1,0)).w,F4(SCurl,c+int3(0,0,1)).w-F4(SCurl,c-int3(0,0,1)).w);
 float3 f=cross(g/max(length(g),.0001),F4(SCurl,c).xyz)*lerp(.65,1.15,UpperPlume(WorldCell(c)))*Vorticity;
 float3 v=F4(SAdv,c).xyz;if(!Solid(c))v+=f*min(1,12/max(length(f),.001))*SimDelta;U4[id]=float4(v,Solid(c)?1:0);
}
[numthreads(8,8,8)]void Diverge(uint3 id:SV_DispatchThreadID){int3 c=id;
 if(F4(SForced,c).w>.5){U1[id]=0;return;}
 float d=F4(SForced,c+int3(1,0,0)).x-F4(SForced,c-int3(1,0,0)).x+F4(SForced,c+int3(0,1,0)).y-F4(SForced,c-int3(0,1,0)).y+F4(SForced,c+int3(0,0,1)).z-F4(SForced,c-int3(0,0,1)).z;
 U1[id]=d/(2*H);
}
[numthreads(8,8,8)]void Clear1(uint3 id:SV_DispatchThreadID){U1[id]=0;}
float NP(int3 c,int3 n){return F4(SForced,n).w>.5?F1(SPres,c):F1(SPres,n);}
float UP(float ici,int3 n){return F4(SForced,n).w>.5?ici:U1[n];} // hors grille : lecture nulle (bord ouvert)
void Relaxer(uint3 id,uint couleur){int3 c=int3(id.x*2+((id.y+id.z+couleur)&1),id.y,id.z);
 if(F4(SForced,c).w>.5){U1[c]=0;return;}
 float p=U1[c];float s=UP(p,c+int3(1,0,0))+UP(p,c-int3(1,0,0))+UP(p,c+int3(0,1,0))+UP(p,c-int3(0,1,0))+UP(p,c+int3(0,0,1))+UP(p,c-int3(0,0,1));
 U1[c]=lerp(p,(s-H*H*F1(SDiv,c))/6,1.7);}
[numthreads(8,8,8)]void Rouge(uint3 id:SV_DispatchThreadID){Relaxer(id,0);}
[numthreads(8,8,8)]void Noir(uint3 id:SV_DispatchThreadID){Relaxer(id,1);}
[numthreads(8,8,8)]void Project(uint3 id:SV_DispatchThreadID){int3 c=id;
 float4 f=F4(SForced,c);if(f.w>.5){U4[id]=float4(WallVel(c),0);return;}
 float3 g=float3(NP(c,c+int3(1,0,0))-NP(c,c-int3(1,0,0)),NP(c,c+int3(0,1,0))-NP(c,c-int3(0,1,0)),NP(c,c+int3(0,0,1))-NP(c,c-int3(0,0,1)))/(2*H);
 U4[id]=float4(f.xyz-g,0);
}
[numthreads(8,8,8)]void Predict(uint3 id:SV_DispatchThreadID){float3 c=id;
 if(Reset>.5||Solid(c)){U4[id]=0;US[id]=0;return;}
 float3 from=WorldCell(c)-F4(SVel,id).xyz*SimDelta;float4 fine=Grid(SMat,(from-VolPrev)/H-.5);
 U4[id]=lerp(float4(TrailSample(from,TrailPrev).x,0,0,TerreLoin(from,TrailPrev)),fine,FineWeight(from,VolPrev));
 US[id]=lerp(SuieLoin(from,TrailPrev),SuiePres((from-VolPrev)/H-.5),FineWeight(from,VolPrev));
}
[numthreads(8,8,8)]void Transport(uint3 id:SV_DispatchThreadID){
 float3 c=id,w=WorldCell(c);if(Solid(c)){U4[id]=0;US[id]=0;return;}
 float3 v=F4(SVel,id).xyz;float dt=SimDelta;float4 m=0;
 if(Reset<.5){
  float3 old=(w-VolPrev)/H-.5;float4 fwd=F4(SPred,id),back=Grid(SPred,c+v*dt/H);
  m=fwd+.5*(Grid(SMat,old)-back);
  float3 up=floor(old-v*dt/H);float4 lo=1e8,hi=0;
  for(int z=0;z<2;z++)for(int y=0;y<2;y++)for(int x=0;x<2;x++){float4 q=F4(SMat,int3(up)+int3(x,y,z));lo=min(lo,q);hi=max(hi,q);}
  m=clamp(m,lo,hi);m=lerp(fwd,m,FineWeight(w-v*dt,VolPrev));}
 m*=exp(-dt*float4(SmokeDecay(w),(1+UpperPlume(w)*.8)/max(.5,HeatLifetime),SmokeDecay(w),.693/max(.5,TerreDemiVie)));
 float dev=m.z*(1-exp(-dt/max(.1,MaturationSeconds)));m.x+=dev;m.z-=dev;
 for(int k=0;k<4;k++){float4 e=P[10+k];if(e.w<=0)continue;float side=(k&1)?1:-1;
  float gl=GlisseLat(k),lat=clamp(-gl/4.,-1.,1.);float3 off=P[2].xyz*(side*.045*(1-abs(lat))+lat*.16)-P[3].xyz*.08-float3(0,0,.10),s1=e.xyz+off,s0=PrevValid>.5?PrevWheel[k].xyz+off:s1;
  float dist=length(s1-s0);if(dist>2.5){s0=s1;dist=0;}
  if(any(w<min(s0,s1)-.75)||any(w>max(s0,s1)+.75))continue;
  int seg=min(10,max(1,int(ceil(dist/.12))));float fp=0;float wd=clamp(SourceWidth,.5,1.8),ln=clamp(SourceLength,.5,2);
  for(int s=0;s<seg;s++){float3 ct=lerp(s0,s1,(s+.5)/seg);
   for(int i=0;i<8;i++){float3 d=w+(float3(i&1,(i>>1)&1,i>>2)-.5)*H*.5-ct;float ax=dot(d,P[2].xyz),al=dot(d,P[3].xyz);
    fp+=exp(-ax*ax/(.009*wd*wd)-al*al/(.026*ln*ln)-d.z*d.z/.012);}}
  fp/=wd*ln*seg;
  float pulse=length(P[4].xyz)>2?MovingEmission*(1+SourcePulse*sin(Time*42+k*2.1)):1;
  m.xyz+=fp*.125*e.w*dt*pulse*EmissionRate*float3(1.5,12,320);
  float3 rq=w-e.xyz-float3(0,0,.11);float rx=dot(rq,P[2].xyz)*side-.12,ry=dot(rq,P[3].xyz),rr=length(float2(ry,rq.z))-.34;
  m.x+=exp(-rr*rr/.010-rx*rx/.016)*saturate((-gl*side-.6)/3.)*e.w*dt*pulse*EmissionRate*Roule.z*2.2;}
 if(AvecTerre>.5){float vs=min(length(P[4].xyz),25);[loop]for(int j=0;j<4;j++){float a=Terre[j];if(a<=.01)continue;
  float3 s1=P[10+j].xyz-P[3].xyz*.22-float3(0,0,.12),s0=PrevValid>.5?PrevWheel[j].xyz-P[3].xyz*.22-float3(0,0,.12):s1;if(length(s1-s0)>2.5)s0=s1;
  if(any(w<min(s0,s1)-1)||any(w>max(s0,s1)+1))continue;
  float3 ab=s1-s0,pa=w-s0;float h=saturate(dot(pa,ab)/max(dot(ab,ab),1e-5));float3 d=pa-ab*h;float ax=dot(d,P[2].xyz),al=dot(d,P[3].xyz);
  float fp=exp(-ax*ax/.060-al*al/.11-d.z*d.z/.055);if(fp<.003)continue;
  // le sol n'est pas homogene : mottes, bosses et plaques seches donnent des bouffees
  float4 g=Noise4(w*3.1+float3(0,0,Time*6)+j*5.7),gr=Noise4(float3(P[10+j].xy*.55,j*3.1));
  m.w+=fp*a*dt*lerp(16,85,vs/25)*(.25+1.5*smoothstep(.28,.72,g.x))*(.45+1.1*gr.x);}}
 float su=0;
 if(MOTEUR){if(Reset<.5){float3 old=(w-VolPrev)/H-.5;float fwd=F1(SSuieP,id),back=0;{float3 q=c+v*dt/H;if(all(q>=0)&&all(q<=N-1))back=SSuieP.SampleLevel(L,(q+.5)/N,0);}
   su=fwd+.5*(SuiePres(old)-back);float3 up=floor(old-v*dt/H);float lo=1e8,hi=0;
   for(int z=0;z<2;z++)for(int y=0;y<2;y++)for(int x=0;x<2;x++){float q=F1(SSuie,int3(up)+int3(x,y,z));lo=min(lo,q);hi=max(hi,q);}
   su=lerp(fwd,clamp(su,lo,hi),FineWeight(w-v*dt,VolPrev))*exp(-dt*.693/max(.5,Mot[3].w));}
  if(Mot[0].w>.004){float3 s1=Mot[0].xyz,s0=PrevValid>.5?Mot[1].xyz:s1;float dist=length(s1-s0);if(dist>2.5){s0=s1;dist=0;}float la=Mot[1].w+.3;
   // en roulant, l'air rabat la fumee sur le pare-brise : elle le remonte et quitte la voiture au bord du toit
   float vf=dot(P[4].xyz,P[3].xyz),file=Mot[3].y>0?saturate((vf-2.5)/6):0,haut=max(P[1].z+P[4].w+.20-Mot[0].z,.2);la+=file*1.1;
   if(all(w>min(s0,s1)-la-.2)&&all(w<max(s0,s1)+la+.2)){int seg=min(10,max(1,int(ceil(dist/.12))));if(file>0)seg=12;float fp=0;
    for(int s=0;s<seg;s++){float u=frac((s+.5)*.618034)*file;float3 d=w-lerp(s0,s1,(s+.5)/seg)-float3(0,0,haut*smoothstep(0,.75,u))+P[3].xyz*(1.05*u);float ax=dot(d,P[2].xyz),al=dot(d,P[3].xyz),ho=max(abs(ax)-Mot[1].w,0);
     float4 g=Noise4(float3(ax*3.4,Time*1.7,3.7)); // plusieurs fuites, qui se deplacent et respirent
     fp+=exp(-ho*ho/.02-al*al/.022-d.z*d.z/.012)*smoothstep(.30,.72,g.x)*(.5+g.y);}
    fp*=1+file*min(vf,30)*.16;su+=fp/seg*Mot[0].w*dt*26;m.y+=fp/seg*Mot[0].w*dt*9;}}}
 if(TrafficStrength>0){float de=exp(-dt*TrafficStrength*(8*DansObstacle(w)+Diluer(w,H)));m*=de;su*=de;}U4[id]=clamp(m,0,float4(6,2,12,6));US[id]=clamp(su,0,5);
}
// ------------------------------------------------------------------ trainee monde
[numthreads(8,8,4)]void TrailStep(uint3 id:SV_DispatchThreadID){
 float3 w=TrailO+(float3(id)+.5)*TH;float dt=SimDelta;float4 f=0;float te=0,su=0;
 if(any(w<BMin-2)||any(w>BMax+2)){U4[id]=0;UD[id]=0;return;}
 if(Reset<.5){float3 v=TrailSample(w,TrailPrev).yzw;f=TrailSample(w-v*dt,TrailPrev);te=TerreLoin(w-v*dt,TrailPrev)*exp(-dt*.693/max(.5,TerreDemiVie*1.3));su=SuieLoin(w-v*dt,TrailPrev)*exp(-dt*.693/max(.5,Mot[3].w));
  f.x*=exp(-dt*SmokeDecay(w));f.yzw*=exp(-dt*.18*AirDrag);
  float3 e=min(w-TrailO,TrailO+TN*TH-w);{float bo=1-dt*2*(1-smoothstep(4,14,min(e.x,e.y)));f.x*=bo;te*=bo;su*=bo;}
  if(f.x+te+su>.00005){float t=Time*MotionSpeed;float3 ph=w*float3(.72,.68,.86)/max(.4,TurbulenceScale)+float3(-.30*t,.40*t,.25*t),ss=sin(ph),cc=cos(ph);
   float3 cu=float3(ss.y*cc.z,ss.z*cc.x,ss.x*cc.y);float up=UpperPlume(w);
   float3 p2=w*float3(1.7,1.6,1.35)/max(.4,TurbulenceScale)+float3(.65*t,-.45*t,.6*t),sf=sin(p2),cf=cos(p2);
   cu+=float3(sf.y*cf.z,sf.z*cf.x,sf.x*cf.y)*(.25+up*.6);
   f.yzw+=(cu*(.70*lerp(LowerTurbulence,UpperTurbulence,up)*saturate((f.x+te+su)*20))+float3(0,0,(.16+.16*saturate(f.x*4))*UpperLift*lerp(1,.55,up)*(f.x+te*.12+su*3)/max(f.x+te+su,.0001)))*dt;
   f.yz+=float2(WindX,WindY)*(1-exp(-dt*.18*AirDrag));
   if(TrafficStrength>0){f.yzw=lerp(f.yzw,Bousculer(w,f.yzw,dt,TH*.5,SOL),min(TrafficStrength,1));float de=exp(-dt*TrafficStrength*(8*DansObstacle(w)+Diluer(w,TH)));f.x*=de;te*=de;su*=de;}f.yzw*=min(1,7/max(length(f.yzw),.001));}}
 float wt=FineWeight(w,VolO);
 if(wt>0){float mass=0,mt=0,ms=0;float3 mo=0;
  for(int i=0;i<8;i++){float3 p=(w+(float3(i&1,(i>>1)&1,i>>2)-.5)*.25-VolO)/H-.5;float4 g=Grid(SMat,p);float d=min(g.x,4),q=min(g.w,4),u=min(SuiePres(p),4);mass+=d;mt+=q;ms+=u;mo+=Grid(SVel,p).xyz*(d+q+u);}
  float3 v=mo/max(mass+mt+ms,.0001);v*=min(1,4/max(length(v),.0001));f=lerp(f,float4(mass/8,v),wt);te=lerp(te,mt/8,wt);su=lerp(su,ms/8,wt);}
 U4[id]=f.x+te+su<.00005?0:f;UD[id]=float2(te<.00005?0:te,su<.00005?0:su);
}
[numthreads(4,4,3)]void OccTrail(uint3 id:SV_DispatchThreadID){ // blocs de 4 m, avec marge
 int3 b=id*8;float3 w=TrailO+float3(b)*TH;if(any(w>BMax+2)||any(w+4<BMin-2)){U1[id]=0;return;}
 float m=0;// une lecture filtree couvre 8 mailles : 125 lectures au lieu de 1000
 [loop]for(int z=0;z<5&&m<.00013;z++)[loop]for(int y=0;y<5;y++)[loop]for(int x=0;x<5;x++){float3 u=(float3(b)+float3(x,y,z)*2)/TN;m=max(m,STrail.SampleLevel(L,u,0).x+(AvecTerre>.5?STerre.SampleLevel(L,u,0).x:0)+(MOTEUR?STerre.SampleLevel(L,u,0).y:0));}
 U1[id]=m>=.00013?1:0;
}
[numthreads(4,4,4)]void OccFine(uint3 id:SV_DispatchThreadID){ // blocs de 1 m
 int3 b=id*8;float m=0;[loop]for(int z=0;z<5&&m<.00013;z++)[loop]for(int y=0;y<5;y++)[loop]for(int x=0;x<5;x++){float4 q=SMat.SampleLevel(L,(float3(b)+float3(x,y,z)*2)/N,0);m=max(m,q.x+q.w+(MOTEUR?SSuie.SampleLevel(L,(float3(b)+float3(x,y,z)*2)/N,0):0));}
 float3 w=VolO+float3(id);if(m<.00013&&(any(id.xy<3)||any(id.xy>12)||id.z<1||id.z>6)){ // bord : la trainee peut apparaitre
  for(int i=0;i<8;i++)m=max(m,F1(SOcc,int3((w+float3(i&1,(i>>1)&1,i>>2)*.999-TrailO)/4)));}
 U1[id]=m>=.00013?1:0;
}
// ------------------------------------------------------------------ densite, lumiere
// Matiere : fumee formee + un peu de fumee naissante, pour qu'elle s'epaississe au lieu d'apparaitre.
float3 Matiere(float3 w){ // x fumee, y terre, z moteur
 float wt=FineWeight(w,VolO);float3 far=wt<.999?float3(TrailSample(w,TrailO).x,TerreLoin(w,TrailO),SuieLoin(w,TrailO)):0;if(wt<=0)return far;
 float4 m=SMat.SampleLevel(L,(w-VolO)/EXT,0);return lerp(far,float3(min(m.x+m.z*Young,4),min(m.w,4),MOTEUR?min(SSuie.SampleLevel(L,(w-VolO)/EXT,0),4):0),wt);
}
float BaseDensity(float3 w){float3 m=Matiere(w);return m.x+m.y*TerreOpacite+m.z*Mot[2].w;}
float3 FlowAt(float3 w){float wt=FineWeight(w,VolO);float3 v=0;if(wt<.999)v=TrailSample(w,TrailO).yzw;
 if(wt>0)v=lerp(v,SVel.SampleLevel(L,(w-VolO)/EXT,0).xyz,wt);return v*min(1,5/max(length(v),.001));}
float Coeur(float b){return 1-exp(-b*2.1);}                 // epaisseur douce : jamais un mur
float Fil(float x){return 1-abs(2*x-1);}                     // filaments plutot que boules
// Une couche de volutes a quatre echelles. Les coordonnees sont tordues par l'echelle du dessus.
float Volutes(float3 w,float foot,float mince){
 float s=DetailScale;float4 a=Noise4(w*float3(.62,.62,.78)*s);float3 k=(a.yzw-.5);
 float4 b=Noise4(w*1.55*s+k*1.9);k+=(b.yzw-.5)*.5;
 float n=a.x*.34+b.x*.30,p=.64;float f1=1-smoothstep(.10,.30,foot*s),f2=1-smoothstep(.05,.13,foot*s);
 float c=.5,d=.5;if(f1>.01){float4 q=Noise4(w*3.7*s+k*2.6);c=lerp(.5,lerp(q.x,Fil(q.y),.45),f1*DetailStrength);k+=(q.yzw-.5)*.35;}
 if(f2>.01)d=lerp(.5,Fil(Noise4(w*8.6*s+k*3.4).x),f2*DetailStrength);
 return n+.18+(c-.5)*.52+(d-.5)*.30;
}
// Fumee qui roule avec le pneu : un anneau epais contre le flanc exterieur, dont les rubans tournent
// avec la gomme et s'enroulent aussi sur eux-memes. Il ne depasse pas du passage de roue.
float Rouleau(float3 w,float foot,out float cr,out float creuse){cr=1;creuse=1;float r0=0;if(Roule.z<=0)return 0;
 for(int k=0;k<4;k++){float e=P[10+k].w;if(e<.004)continue;float3 q=w-P[10+k].xyz-float3(0,0,.11);if(dot(q,q)>.45)continue;
  float o=(k&1)?1:-1,gl=GlisseLat(k),cote=saturate((-gl*o-.6)/3.); // 1 = ce flanc est du cote ou la fumee reste
  float bande=.45*(1-saturate((abs(gl)-.6)/3.));                                                           // burnout droit : seulement la bande
  if(cote<.02&&bande<.02)continue;
  float x=dot(q,P[2].xyz)*o,y=dot(q,P[3].xyz)*Roule.x,z=q.z,r=length(float2(y,z));      // x : vers l'exterieur
  float2 t=float2((r-.315)/.115,(x-(.12+.05*cote))/(x<.12?.08:.10+.05*cote));float irr=Noise4(float3(x*3+k*5.1,float2(y,z)*4.2+float2(Time*1.3,Time*.7))).x;float d=length(t)*lerp(.72,1.45,irr);  // contour irregulier, jamais un anneau parfait
  float env=(1-smoothstep(.35,1.12,d))*cote*(.35+.65*saturate(.55-.6*z/max(r,.05)));   // surtout en bas, cote sortie
  env=max(env,(.35*cote+bande)*smoothstep(.31,.36,r)*(1-smoothstep(.40,.50,r))*(1-smoothstep(.10,.18,abs(x))));   // et sur la bande de roulement
  env*=1-smoothstep(.40,.49,r)*smoothstep(-.20,-.08,z);if(env<.004)continue;                        // l'aile reste nette
  float th=atan2(z,y),po=atan2(t.y,t.x),lr=log(max(r,.12)/.33);
  float4 h=Noise4(float3(x*4+k*7.3,float2(y,z)*3.4+float2(0,Time*.9)));
  float ph=th+Roule.w-lr*1.6+(h.x-.5)*1.5;float2 g=float2(cos(ph),sin(ph));
  float4 fi=Noise4(float3(x*8+h.y*2,g*2.1+k*3.1+lr*3)),fn=Noise4(float3(x*15+h.z*3,g*4.6+lr*7+k));
  float ru=.5+.5*sin(ph*3+po+(fi.x-.5)*3.0);ru=ru*.48+fi.y*.28+Fil(fn.x)*.24;float pl=smoothstep(.26,.80,ru);
  float f=saturate(e*1.6),ar=.30+.70*smoothstep(-.9,.6,-y/max(r,.05)+.2);
  float bombe=.62+.30*saturate(.5+.5*z/max(r,.05))+.22*saturate(t.y);                                // relief : dessus et bord exterieur clairs
  cr=lerp(cr,bombe*(.66+.44*pl),env*f);creuse*=lerp(1,.5+.7*pl,env*f*min(1,Roule.z));
  r0+=env*ar*(.08+.92*pl)*sqrt(f)*1.15*Roule.z;}
 return r0;}
// 1 = libre, 0 = contre la carrosserie : la fumee glisse autour des toles au lieu de les traverser.
float HorsCaisse(float3 w){float3 q=w-P[1].xyz;float x=abs(dot(q,P[2].xyz))-Caisse.x,y=abs(dot(q,P[3].xyz))-Caisse.y,z=w.z-SOL;
 if(x>.36||y>.1||z<.20||z>1.1)return 1;
 float k=smoothstep(.20,.34,z)*(1-smoothstep(.78,1.08,z))*(1-smoothstep(.03,.34,x))*(1-smoothstep(-.18,.08,y));
 for(int i=0;i<4;i++){if(i<2&&P[10+i].w<=.004)continue;float3 r=w-P[10+i].xyz-float3(0,0,.11);k*=smoothstep(.39,.50,length(float2(dot(r,P[3].xyz),r.z)));}
 return 1-k*Caisse.z;}
float Density(float3 w,float foot,out float dl,out float terre,out float suie){dl=1;terre=0;suie=0;float cr,cz,ro=Rouleau(w,foot,cr,cz);
 float3 ma=Matiere(w);ma.y*=TerreOpacite;ma.z*=MOTEUR?Mot[2].w:0;terre=ma.y/max(ma.x+ma.y+ma.z,1e-5);suie=ma.z/max(ma.x+ma.y+ma.z,1e-5);float base=max(0,ma.x+ma.y+ma.z-.0015);if(base<=0){dl=cr;return ro;}
 float up=UpperPlume(w),co=Coeur(base);
 // le bruit est entraine par l'air : deux couches decalees dans le temps, fondues l'une dans l'autre
 float3 v=FlowAt(w);const float T=1.1;float ta=Time*MotionSpeed/T,a=frac(ta),b=frac(ta+.5);float wa=1-abs(2*a-1);
 float3 oa=floor(ta)*float3(3.7,1.9,5.3),ob=floor(ta+.5)*float3(3.7,1.9,5.3)+float3(11.3,7.1,2.9);
 float n=0;if(wa>.04)n+=wa*Volutes(w-v*((a-.5)*T)+oa,foot,co);if(wa<.96)n+=(1-wa)*Volutes(w-v*((b-.5)*T)+ob,foot,co);
 n=(n-.5)/max(.45,sqrt(wa*wa+(1-wa)*(1-wa)))*.80+.5;    // contraste constant pendant le fondu
 float lo=lerp(.44,lerp(.27,.20,terre),smoothstep(0,.6,co))+up*UpperErosion*(1-terre)-.02*terre,ba=lerp(.29,.33,terre)/max(.25,BillowContrast);
 float m=saturate((n-lo)/ba);m=m*m*(3-2*m)*.65+m*.35;if(m<=0){dl=cr;return ro;}
 dl=lerp(1,clamp(.60+(n-.5)*2.6,.08,1.15),.74*ShadowStrength);        // creux un peu plus sombres, cretes claires
 dl*=cr;return co*(.6+.4*co)*m*1.55*cz*lerp(HorsCaisse(w),1,suie)+ro;
}
[numthreads(8,8,8)]void Light(uint3 id:SV_DispatchThreadID){ // demi-resolution : epaisseur traversee vers la lumiere
 float3 w=VolO+(float3(id)+.5)*H*2;if(BaseDensity(w)<.0005&&w.z>SOL+.6){U1[id]=1;return;} // pres du sol on la calcule partout : elle sert a l'ombre portee
 float s=0;for(int j=1;j<=6;j++){float c=Coeur(BaseDensity(w+LightDir*(j*.3-.1)));s+=c*(.6+.4*c)*.3;}U1[id]=exp(-s*1.7*ShadowStrength);
}
float LightAt(float3 w){float wt=FineWeight(w,VolO),fine=1;if(wt>0)fine=SLight.SampleLevel(L,(w-VolO)/EXT,0);if(wt>.999)return fine;
 float a=Coeur(TrailSample(w+LightDir*.7,TrailO).x+SuieLoin(w+LightDir*.7,TrailO)*Mot[2].w),b=Coeur(TrailSample(w+LightDir*1.7,TrailO).x+SuieLoin(w+LightDir*1.7,TrailO)*Mot[2].w);return lerp(exp(-(a*(.6+.4*a)*.9+b*(.6+.4*b)*1.1)*1.7*ShadowStrength),fine,wt);}
// La lumiere rebondit beaucoup dans une fumee claire : trois diffusions de plus en plus douces.
// La terre absorbe davantage : ombres plus franches, moins de rebonds.
float3 Eclaire(float3 p,float dl,float te){float t=max(LightAt(p),1e-4);float d=lerp(t*.52+pow(t,.38)*.20+pow(t,.13)*.05,t*.78+pow(t,.38)*.20+.02,te);dl=lerp(dl,1+(dl-1)*1.7,te);
 float ciel=lerp(.58,1.05,saturate((p.z-SOL)/2.2));return float3(1,.985,.96)*Jour.rgb*(d*dl)+float3(.235,.245,.26)*Voute.rgb*ciel*lerp(1,dl,.5);}
// ------------------------------------------------------------------ image
float SceneZ(float2 uv){int2 p=clamp(int2(uv*FullSize),0,int2(FullSize)-1);float r=SDepth.Load(int3(p,0))-DepthAB.y;
 float z=DepthAB.x/(abs(r)<1e-9?1e-9:r);return z<=0||z>100000?100000:z;}
float3 RayDir(float2 uv){return P[8].xyz+P[6].xyz*((uv.x-.5)/P[6].w)+P[7].xyz*((.5-uv.y)/P[7].w);} // profondeur 1
// Lumiere de la scene mesuree sur les surfaces proches de la fumee, stable dans le temps.
[numthreads(1,1,1)]void Ambient(uint3 id:SV_DispatchThreadID){
 float3 a=0,g=0,so=0;float sl=0;float s=0,ns=0;float3 at=P[1].xyz;
 [loop]for(int y=0;y<14;y++)[loop]for(int x=0;x<24;x++){float2 uv=(float2(x,y)+.5+.8*float2(frac(Image*.618),frac(Image*.382))-.4)/float2(24,14); // points decales a chaque mesure
  float z=SceneZ(uv);if(z>400)continue;float3 w=P[5].xyz+RayDir(uv)*z,d=w-at;float wt=exp(-dot(d,d)/450)+.004;
  float3 c=clamp(SScene.Load(int3(uv*FullSize,0)).rgb,0,60000);if(any(isnan(c)))c=0;a+=c*wt;g+=log(c+1e-5)*wt;s+=wt;
  if(abs(w.z-SOL)<.45&&dot(d,d)<140){float3 q=w-P[1].xyz;if(abs(dot(q,P[2].xyz))>Caisse.x+.25||abs(dot(q,P[3].xyz))>Caisse.y+.25){so+=log(c+1e-4);ns++;}}}
 float3 r=0;if(s>0)r=lerp(exp(g/s),min(a/s,exp(g/s)*4),.45);
 float lu=dot(r,float3(.2126,.7152,.0722));r=lerp(lu.xxx,r,TintSuivi);
 float4 o=U4[id];U4[id]=float4(o.w<.5?r:lerp(o.rgb,r,AmbK),1);
 // couleur du sol autour de la voiture : la poussiere en est faite
 int3 k=int3(1,0,0);float4 os=U4[k];if(ns>6){float3 q=exp(so/ns);sl=dot(q,float3(.2126,.7152,.0722));q/=max(dot(q,float3(.2126,.7152,.0722)),1e-5);q=clamp(q,.35,1.9);U4[k]=float4(os.w<.5?q:lerp(os.rgb,q,AmbK*.35),1);
  k.x=2;float4 ol=U4[k];U4[k]=float4(os.w<.5?sl:lerp(ol.r,sl,AmbK*.35),0,0,1);} // sa luminosite, dans l'unite de l'image
}
// Le calque des explosions a cet endroit. "ou" : debut, et inverse de l'epaisseur ; Part = ce qui en est deja traverse a la distance t.
float4 Boum(float2 uv,out float2 ou){ou=float2(1e6,1);if(Boule.x<.5)return 0;float2 g=uv*Boule.yz-.5,b=floor(g),f=g-b;float4 v=0;float3 z=0;
 for(int i=0;i<4;i++){int2 o=int2(i&1,i>>1);float2 k=lerp(1-f,f,float2(o));float w=k.x*k.y;int3 q=int3(clamp(int2(b)+o,0,int2(Boule.yz)-1),0);float4 c=SBoule.Load(q);v+=c*w;if(dot(c,1)>0){w*=c.a+1e-4;z+=float3(SLoin.Load(q).xy,1)*w;}}
 if(z.z<=0)return 0;z.xy/=z.z;float e=max(1.73*z.y,.15);ou=float2(z.x-e,.5/e);return v;}
float Part(float2 ou,float t){return saturate((t-ou.x)*ou.y);}
float4 March(float2 uv,float surfZ,float jit){
 float3 cam=P[5].xyz,rd=RayDir(uv);float il=1/length(rd);float3 ray=rd*il;
 float3 sr=float3(abs(ray.x)<1e-5?1e-5:ray.x,abs(ray.y)<1e-5?1e-5:ray.y,abs(ray.z)<1e-5?1e-5:ray.z);
 float3 a=(BMin-cam)/sr,b=(BMax-cam)/sr,mn=min(a,b),mx=max(a,b);
 float en=max(0,max(mn.x,max(mn.y,mn.z))),surf=surfZ/il,ex=min(min(RenderDistance,surf),min(mx.x,min(mx.y,mx.z)));
 if(ex<=en)return 0;
 a=(VolO-cam)/sr;b=(VolO+EXT-cam)/sr;mn=min(a,b);mx=max(a,b);
 float fe=max(en,max(mn.x,max(mn.y,mn.z))),fx=min(ex,min(mx.x,min(mx.y,mx.z)));
 float2 ou;float4 bo=Boum(uv,ou);float vu=0,reste=0; // reste : ce que la fumee laisse voir de l'explosion, selon ce qui est devant
 float fs=16/max(24,FineRaySteps),tr=1,travel=en;float3 col=0;float3 amb=SAmb.Load(int4(0,0,0,0)).rgb*AmbGain*SmokeBrightness*.72;
 // sur un sol clair (beton, sable, neige) la moyenne de l'image monte sans qu'il fasse plus jour : on s'en tient a ce que ce sol renvoie
 {float4 ls=SAmb.Load(int4(2,0,0,0));float la=dot(amb,float3(.2126,.7152,.0722)),li=ls.r/max(Gx.z,.05)*1.05*SmokeBrightness;if(ls.w>.5&&la>li)amb*=lerp(1,li/la,smoothstep(.15,.25,Gx.z));}
  float4 so=SAmb.Load(int4(1,0,0,0));float3 poudre=TeinteTerre.rgb;if(so.w>.5)poudre=lerp(poudre,so.rgb*dot(poudre,float3(.2126,.7152,.0722)),TeinteTerre.w);
 // le sable en l'air est eclaire comme le sable au sol : sans cela, une plage claire donne une fumee blanche
 if(so.w>.5&&SABLE>0){float3 q=lerp(so.rgb,so.rgb*float3(1.36,.95,.56),.55);q/=max(dot(q,float3(.2126,.7152,.0722)),1e-4); /* une plage pale parait blanche : on force l'ocre */poudre=lerp(poudre,q*SAmb.Load(int4(2,0,0,0)).r*1.3/max(amb,1e-5),SABLE);}
 [loop]for(int i=0;i<420&&travel<ex;i++){
  bool fine=travel>=fe&&travel<fx;float3 pr=cam+ray*(travel+.0005);
  float bs=fine?1:4;float3 o=fine?VolO:TrailO;int3 bl=int3(floor((pr-o)/bs));
  float oc=fine?F1(SOccF,bl):F1(SOcc,bl);
  if(oc<.5){float3 face=o+(float3(bl)+float3(ray.x>=0,ray.y>=0,ray.z>=0))*bs,nx=(face-pr)/sr;
   float j=max(.002,min(nx.x,min(nx.y,nx.z))+.001);if(!fine&&travel<fe)j=min(j,fe-travel+.0002);travel+=j;continue;}
  float fsz=lerp(.17,.5,smoothstep(20,80,travel))*clamp(FarStepScale,.6,2),st=fine?fs:fsz,ds=min(ex-travel,st);
  if(fine)for(int k=0;k<4;k++){float3 r=pr-P[10+k].xyz-float3(0,0,.11);if(P[10+k].w>.004&&dot(r,r)<.5)ds=min(ds,.045);} // pas fin pres du pneu
  if(!fine&&travel<fe)ds=min(ds,fe-travel+.0002);
  float3 p=cam+ray*(travel+jit*ds);travel+=ds;float dl,te,su,foot=max(st*.85,travel/(P[7].w*LowSize.y));
  float d=Density(p,foot,dl,te,su)*(1-smoothstep(RenderDistance-8,RenderDistance,travel))*saturate((surf-(travel-(1-jit)*ds))/max(.03,SurfaceSoftness));
  if(d<.00001)continue;
  float noir=su*saturate(1.25-Mot[2].y*1.4); // plus elle est noire, moins la lumiere y rebondit
  float3 il3=Eclaire(p,dl,max(te,noir))*amb*lerp(lerp(SmokeTint*lerp(float3(.95,.985,1.04),float3(1.01,1,.985),saturate(d*3)),Mot[2].rgb,su),poudre,max(te,SABLE*step(.02,te))); // fine, la fumee de gomme est bleutee ; epaisse, blanche
 
  float al=1-exp(-d*SmokeOpacity*ds*4.2),pa=Part(ou,travel-(1-jit)*ds);reste+=tr*max(pa-vu,0);vu=max(vu,pa);col+=tr*al*il3*(1-bo.a*pa);tr*=1-al;if(tr<.012){tr=0;break;}}
 // l'explosion est deja dans l'image, et l'assemblage la cachera comme le decor : on rend ce qui est devant la fumee
 reste+=tr*(1-vu);return float4(col+bo.rgb*max(reste-tr,0),1-tr);
}
[numthreads(8,8,1)]void MarchCS(uint3 id:SV_DispatchThreadID){if(any(float2(id.xy)>=LowSize))return;
 float2 uv=(float2(id.xy)+.5)/LowSize;float z=SceneZ(uv);UZ[id.xy]=z;
 float2 q=float2(id.xy)+5.588238*fmod(Image,64);U2[id.xy]=March(uv,z,frac(52.9829189*frac(dot(q,float2(.06711056,.00583715)))));} // decalage par pixel : plus de tranches visibles
float4 Upsample(float2 uv){ // 9 points, doux, sans deborder sur les objets proches ou lointains
 float ref=SceneZ(uv);float2 g=uv*LowSize-.5;int2 b=int2(floor(g+.5));float4 v=0;float t=0;int2 mxp=int2(LowSize)-1;float dz[9];float nr=1e9;int k=0;
 for(k=0;k<9;k++){dz[k]=abs(SLowZ.Load(int3(clamp(b+int2(k%3-1,k/3-1),0,mxp),0))-ref);nr=min(nr,dz[k]);}
 for(k=0;k<9;k++){int2 q=b+int2(k%3-1,k/3-1);float2 e=float2(q)-g;float w=exp(-dot(e,e)*1.25)*exp(-min(40,(dz[k]-nr)/max(ref*.015,.05)));v+=SLow.Load(int3(clamp(q,0,mxp),0))*w;t+=w;}
 return v/max(t,1e-6);
}
// Ce que les pneus projettent : petits traits opaques, eclaires comme le sol qui les entoure.
float3 Projections(float2 uv,float3 s,float voile,float ab,float2 ou){if(Gx.x<.5||any(uv<Gcadre.xy)||any(uv>Gcadre.zw))return s;
 float3 rd=RayDir(uv);float il=1/length(rd);float3 ray=rd*il;float surf=SceneZ(uv)/il;float px=1/(P[7].w*FullSize.y);
 float4 ls=SAmb.Load(int4(2,0,0,0));float lum=ls.w>.5?ls.r/Gx.z:dot(SAmb.Load(int4(0,0,0,0)).rgb,float3(.2126,.7152,.0722))*AmbGain*.5;
 [loop]for(int j=0;j<(int)Gx.x;j++){float3 q=Gr[j*2].xyz-P[5].xyz,pv=Gr[j*2+1].xyz;float tq=dot(q,ray);if(tq<=0||tq>surf+.03)continue;
  float3 e=q-ray*tq;float r=Gr[j*2].w,rp=max(r,tq*px*.62),lim=length(pv)+rp;if(dot(e,e)>lim*lim)continue;
  float3 pe=pv-ray*dot(pv,ray);float k=saturate(-dot(e,pe)/max(dot(pe,pe),1e-7)),d=length(e+pe*k);float code=Gr[j*2+1].w;int nt=int(code);int n=nt>>2;float ton=.65+.23*(nt&3);
  float3 c0=e+pe*k;float hx=dot(c0,P[6].xyz),hz=dot(c0,P[7].xyz);if(r>tq*px*1.4&&n!=3&&n!=7){float an=atan2(hz,hx);rp*=.74+.17*sin(an*3+j*2.3)+.10*sin(an*5+j*4.1)+.06*sin(an*8+j);} // une motte est anguleuse, pas ronde
  float al=(1-smoothstep(rp*.55,rp,d))*sqrt(saturate(r/rp*1.1))*saturate(frac(code)*1.06)*Gteinte[n].w*voile*(1-ab*Part(ou,tq));if(al<=0)continue;
  float3 c=Gteinte[n].rgb*ton*lum*(.55+.75*saturate(.5+.55*hz/rp));s=lerp(s,c,al);}
 return s;}
// La fumee fait de l'ombre sur la route.
float OmbrePortee(float2 uv){float z=SceneZ(uv);if(z>60||Gx.y<=0)return 1;float3 w=P[5].xyz+RayDir(uv)*z;if(abs(w.z-SOL)>.35)return 1;w.z=max(w.z,SOL+.13);float wt=FineWeight(w,VolO);if(wt<=0)return 1;
 return 1-Gx.y*wt*(1-SLight.SampleLevel(L,(w-VolO)/EXT,0));}
float3 Mix(float3 s,float4 v,float2 uv){
 if(Debug>.5){if(uv.x<.08&&uv.y<.08)return SAmb.Load(int4(0,0,0,0)).rgb*AmbGain;}
 float2 ou;float ab=Boum(uv,ou).a;s*=lerp(OmbrePortee(uv),1,saturate(ab)); // l'ombre est au sol, pas sur la fumee de l'explosion
 return Projections(uv,s*(1-v.a)+v.rgb,1-.5*v.a,ab,ou);}
[numthreads(8,8,1)]void Compose(uint3 id:SV_DispatchThreadID){if(any(float2(id.xy)>=FullSize))return;   // avant le DLSS : copie
 float2 uv=(float2(id.xy)+.5)/FullSize;float4 s=SScene.Load(int3(id.xy,0));U2[id.xy]=float4(Mix(s.rgb,Upsample(uv),uv),s.a);}
[numthreads(8,8,1)]void ComposeOut(uint3 id:SV_DispatchThreadID){uint w,h;U2.GetDimensions(w,h);if(id.x>=w||id.y>=h)return; // apres : sur place
 float2 uv=(float2(id.xy)+.5)/float2(w,h);float4 v=Upsample(uv);float4 s=U2[id.xy];U2[id.xy]=float4(Mix(s.rgb,v,uv),s.a);}
