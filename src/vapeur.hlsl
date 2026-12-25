// Condensation d'un avion qui tire sur le manche. Une vraie simulation de fluide, dans une grille accrochee a l'avion : l'air
// arrive de face, contourne l'aile, s'enroule en tourbillons a l'apex et au bout ; la vapeur nait dans la depression au-dessus de
// l'aile, suit l'air et s'evapore, moins vite au coeur des tourbillons. Les longues trainees restent des portions analytiques.
#define NX 128
#define NY 160
#define NZ 48
static const int3 N=int3(NX,NY,NZ);
#define NPT 48
cbuffer C:register(b0){
 float4 CamR,CamU,CamF;     // axes de la camera ; w : focales, puis chemin de l'avion pendant la derniere image. Toutes les positions sont relatives a la camera
 float4 CamW;               // position du monde, modulo la periode du bruit ; w : temps
 float4 Pos;                // avion ; w : force de la nappe
 float4 R,A,U;              // droite, avant, haut ; w : demi-envergure, demi-longueur, gain
 float4 Aile;               // bord d'attaque a l'emplanture et en bout, bord de fuite a l'emplanture et en bout (m, vers l'avant)
 float4 Aile2;              // hauteur a l'emplanture et en bout, derive du souffle (x, z) par metre vers l'arriere
 float4 Dim;                // largeur, hauteur, profondeur
 float4 K;                  // points, vitesse de la mesure, image, -
 float4 Cadre,Boite;        // pixels concernes : tout, et la nappe seule
 float4 Bas,Haut;           // boite du modele, dans le repere de l'avion
 float4 Avion;              // pixels ou chercher l'avion pour le recalage
 float4 Grille;             // coin de la grille dans le repere de l'avion, taille d'une maille
 float4 Flux;               // vent relatif, pas de temps
 float4 Tour;               // rotation de l'avion ramenee a la vitesse du vent simule ; w : remise a zero
 float4 Derive;             // chemin de l'air depuis le debut de la vapeur ; w : chemin de l'avant-derniere image
 float4 PA[NPT],PB[NPT],PF[NPT]; // trainees gauche et droite ; PF : age, force
};
Texture2D<float4> SScene:register(t0);Texture2D<float> SProf:register(t1);Texture3D<float2> SBruit:register(t2);Texture2D<float> SLum:register(t3);Texture2D<float> SCal:register(t4);Texture3D<float4> SVel:register(t5),SRot:register(t6);Texture3D<float> SDiv:register(t7),SPres:register(t8),SLis:register(t9);
RWTexture2D<float4> U0:register(u0);RWTexture2D<float> UL:register(u1);RWTexture3D<float2> UB:register(u2);RWTexture3D<float4> UV:register(u3);RWTexture3D<float> UF:register(u4);
SamplerState W:register(s0),B:register(s1);
// ---- bruit qui se repete, calcule une fois
float Ha(int3 p,int n){p=((p%n)+n)%n;uint h=uint(p.x)*374761393u+uint(p.y)*668265263u+uint(p.z)*2147483647u+uint(n)*97u;h=(h^(h>>13))*1274126177u;h^=h>>16;return float(h&0xffffff)/16777215.;}
float Va(float3 u,int n){float3 p=u*n;int3 i=int3(floor(p));float3 f=p-i;f=f*f*f*(f*(f*6-15)+10);float r=0;for(int k=0;k<8;k++){int3 o=int3(k&1,(k>>1)&1,k>>2);float3 w=lerp(1-f,f,float3(o));r+=Ha(i+o,n)*w.x*w.y*w.z;}return r;}
[numthreads(8,8,8)]void Bruit(uint3 id:SV_DispatchThreadID){float3 u=(float3(id)+.5)/64;
 float a=Va(u,5)*.5+Va(u+.37,10)*.28+Va(u+.71,20)*.15+Va(u+.13,32)*.07,b=1-abs(2*Va(u+.53,8)-1)*.65-abs(2*Va(u+.29,16)-1)*.35;UB[id]=float2(saturate((a-.5)*2.1+.5),b);}
// ---- lumiere : le blanc de la scene, mesure sur l'image et lisse dans le temps
[numthreads(1,1,1)]void Mesure(uint3 id:SV_DispatchThreadID){float g=0,n=0,m=0;int x,y;
 [loop]for(y=0;y<18;y++)[loop]for(x=0;x<32;x++){float3 c=SScene.Load(int3((float2(x,y)+.5)/float2(32,18)*Dim.xy,0)).rgb;float l=dot(c,float3(.2126,.7152,.0722));if(isnan(l)||isinf(l))continue;g+=log(max(l,1e-6));n++;}
 g=exp(g/max(n,1));[loop]for(y=0;y<18;y++)[loop]for(x=0;x<32;x++){float3 c=SScene.Load(int3((float2(x,y)+.5)/float2(32,18)*Dim.xy,0)).rgb;float l=dot(c,float3(.2126,.7152,.0722));if(isnan(l)||isinf(l))continue;l=min(l,g*6);m+=l*l*l*l;}
 m=pow(m/max(n,1),.25);float v=clamp(m*1.2,g*2,g*3.4);int2 o=0;float a=UL[o];UL[o]=(isnan(a)||a<=0||K.y>=1)?v:lerp(a,v,K.y);}
// CAL garde un nombre d'images de retard et non des metres : la cadence varie, le retard en images non.
float Metres(float k){return -(min(k,1)*CamF.w+clamp(k-1,0,2)*Derive.w);}
float Retard(float m){float a=max(CamF.w,.05),b=max(Derive.w,.05);m=-m;return m<a?m/a:1+(m-a)/b;}
// ---- recalage : a 100 m/s, une image d'ecart entre le jeu et le dessin fait 2 m. On cherche les bouts de l'avion dans la
// profondeur de l'image et on glisse la vapeur le long du fuselage pour qu'ils tombent sur ceux du modele.
groupshared int gMin,gMax;groupshared uint gN;
[numthreads(16,9,1)]void Recale(uint3 id:SV_DispatchThreadID,uint gi:SV_GroupIndex){
 if(gi==0){gMin=100000;gMax=-100000;gN=0;}GroupMemoryBarrierWithGroupSync();
 float2 a=clamp(Avion.xy,0,Dim.xy-1),b=clamp(Avion.zw,1,Dim.xy);
 [loop]for(int j=0;j<12;j++)[loop]for(int i=0;i<12;i++){float2 px=a+(b-a)*(float2(id.x*12+i,id.y*12+j)+.5)/float2(192,108);int2 q=int2(px);float r=SProf.Load(int3(q,0))-Dim.w,z=Dim.z/(abs(r)<1e-9?1e-9:r);if(z<=0||z>2000)continue;
  float2 uv=(float2(q)+.5)/Dim.xy;float3 w=(CamF.xyz+CamR.xyz*((uv.x-.5)/CamR.w)+CamU.xyz*((.5-uv.y)/CamU.w))*z-Pos.xyz,l=float3(dot(w,R.xyz),dot(w,A.xyz),dot(w,U.xyz));
  if(l.x<Bas.x-.4||l.x>Haut.x+.4||l.z<Bas.z-.4||l.z>Haut.z+.4||l.y<Bas.y-7||l.y>Haut.y+4)continue;int y=int(round(l.y*200));InterlockedMin(gMin,y);InterlockedMax(gMax,y);InterlockedAdd(gN,1);}
 GroupMemoryBarrierWithGroupSync();if(gi!=0)return;
 float lo=gMin/200.,hi=gMax/200.,av=UL[int2(0,0)],d=isnan(av)||K.y>=1?0:av;
 if(gN>25){float3 c=-Pos.xyz;float cy=dot(c,A.xyz)/max(length(c),.1),arr=lo-Bas.y,ava=hi-Haut.y; // de cote, les deux bouts se voient ; de l'arriere ou de l'avant, un seul
  float v=lerp((arr+ava)*.5,cy<0?arr:ava,smoothstep(.55,.85,abs(cy)));v=clamp(v,-6,4);
  if(CamF.w>.35&&Derive.w>.35){float k=clamp(Retard(v),-.5,3);d=K.y>=1?k:d+clamp(k-d,-.35,.35)*.12;}} // une mesure aberrante (aile coupee par le bord, tir) ne deplace presque rien
 UL[int2(0,0)]=d;UL[int2(1,0)]=float(gN);UL[int2(2,0)]=lo;UL[int2(3,0)]=hi;}
// ---- fluide. Repere de l'avion : x droite, y avant, z haut, en metres. SVel.xyz : ecart au vent relatif, w : vapeur
float3 Lieu(float3 i){return Grille.xyz+(i+.5)*Grille.w;}
float3 Vent(float3 p){return Flux.xyz-cross(Tour.xyz,p);}
struct Coupe{float s,le,te,c,a,z0;};
Coupe Aile_(float3 p){Coupe k;k.s=abs(p.x)/R.w;float s=min(k.s,1.05);k.le=lerp(Aile.x,Aile.y,s);k.te=lerp(Aile.z,Aile.w,s);k.c=max(.5,k.le-k.te);k.a=k.le-p.y;k.z0=lerp(Aile2.x,Aile2.y,s);return k;}
float4 Lire(float3 p){return SVel.SampleLevel(B,(p-Grille.xyz)/(Grille.w*float3(N)),0);}
bool Dedans(float3 p){float3 u=(p-Grille.xyz)/(Grille.w*float3(N));return all(u>0)&&all(u<1);}
[numthreads(8,8,8)]void Transport(uint3 id:SV_DispatchThreadID){float3 p=Lieu(id);if(Tour.w>.5){UV[id]=0;return;}float dt=Flux.w;
 float3 m=p-(Vent(p)+Lire(p).xyz)*dt*.5,q=p-(Vent(m)+Lire(m).xyz)*dt;float4 v=Dedans(q)?Lire(q):0;v.xyz*=exp(-dt*.8);UV[id]=v;}
float3 Vi(int3 i){return any(i<0)||any(i>=N)?0:SVel.Load(int4(i,0)).xyz;}
[numthreads(8,8,8)]void Rotationnel(uint3 id:SV_DispatchThreadID){int3 i=id;float3 a=Vi(i+int3(1,0,0)),b=Vi(i-int3(1,0,0)),c=Vi(i+int3(0,1,0)),d=Vi(i-int3(0,1,0)),e=Vi(i+int3(0,0,1)),f=Vi(i-int3(0,0,1));
 float3 w=float3((c.z-d.z)-(e.y-f.y),(e.x-f.x)-(a.z-b.z),(a.y-b.y)-(c.x-d.x))*.5/Grille.w;UV[id]=float4(w,length(w));}
float Ro(int3 i){return SRot.Load(int4(clamp(i,0,N-1),0)).w;}
// un tourbillon force autour d'un axe (cx,cz) : l'air monte a l'exterieur et revient par-dessus
float3 Enroule(float3 p,float cx,float cz,float rc,float force){float sg=p.x<0?-1:1;float2 d=float2(abs(p.x)-cx,p.z-cz);float q=dot(d,d);return float3(-d.y*sg,0,d.x)*(force/(q+rc*rc))*exp(-q/(rc*rc*9));}
[numthreads(8,8,8)]void Forces(uint3 id:SV_DispatchThreadID){int3 i=id;float3 p=Lieu(i);float4 v=SVel.Load(int4(i,0));float dt=Flux.w,F=Pos.w,t=CamW.w,h=Grille.w;float4 w=SRot.Load(int4(i,0));
 // confinement : rend aux petits tourbillons ce que la grille leur prend
 float3 g=float3(Ro(i+int3(1,0,0))-Ro(i-int3(1,0,0)),Ro(i+int3(0,1,0))-Ro(i-int3(0,1,0)),Ro(i+int3(0,0,1))-Ro(i-int3(0,0,1)));float gl=length(g);if(gl>1e-3)v.xyz+=clamp(cross(g/gl,w.xyz)*h*7*dt,-3,3);
 Coupe k=Aile_(p);float haut=p.z-k.z0,uz=k.s<1.03;
 // evaporation : lente au coeur des tourbillons, ou la pression reste basse
 v.w*=exp(-dt/(lerp(.045,.14,F)*(1+saturate((w.w-12)/45)*2.2)));
 float2 e2=p.xy-Derive.xy; // les bouffees partent avec l'air : pas de stries d'un pas a l'autre
 float3 n3=float3(SBruit.SampleLevel(W,float3(e2/3.1,t*.5),0).x,SBruit.SampleLevel(W,float3(e2.yx/3.3+.4,t*.5),0).x,SBruit.SampleLevel(W,float3(e2/2.7+.7,t*.6),0).x)*2-1;
 if(uz&&k.a>-.2&&k.a<k.c+.3){float bord=smoothstep(-.2,.5,k.a);
  // decollement au-dessus de l'aile : l'air s'y agite
  float pres=exp(-pow((haut-.35)/.55,2));v.xyz+=n3*pres*bord*F*dt*230;
  // source : la depression, plus forte juste derriere le bord d'attaque, qui bat le long de l'aile
  float T=(.16+.11*max(0,k.a))*(.55+.65*F)*lerp(1.15,.7,k.s),c=(haut-.35*T)/T,bat=SBruit.SampleLevel(W,float3(p.x*.14,t*.6,.3+sign(p.x)*.2),0).x,gr=SBruit.SampleLevel(W,float3(e2/3.4,t*.5),0).x;
  float e=smoothstep(0,.3*k.c,k.a)*(1-smoothstep(.75*k.c,1.0*k.c,k.a))*exp(-c*c*1.5)*smoothstep(.10,.24,k.s)*(1-smoothstep(.9,1.02,k.s));
  v.w=max(v.w,saturate(e*(.35+.75*F)*(.25+1.0*bat)*saturate(gr*1.8-.08)*1.4));}
 // tourbillon de bout d'aile, puis d'apex quand le virage est serre
 {float a1=Aile.y-p.y;if(a1>0&&a1<Aile.y-Aile.w+1.2){float3 c=Enroule(p,R.w*.97,Aile2.y+.12,.28,15*F);v.xyz+=c*saturate(dt*22);
   float2 d=float2(abs(p.x)-R.w*.97,p.z-Aile2.y-.12);v.w=max(v.w,F*.75*exp(-dot(d,d)/.04));}}
 float ap=smoothstep(.40,.9,F);if(ap>0){float af=Aile.x+.24*A.w-p.y,fin=Aile.x-Aile.z+.24*A.w;if(af>0&&af<fin){float cx=.17*R.w+.04*af,cz=Aile2.x+.30+.05*af,rc=.16+.05*af;v.xyz+=Enroule(p,cx,cz,rc,17*ap*min(1,af))*saturate(dt*22);
   float2 d=float2(abs(p.x)-cx,p.z-cz);v.w=max(v.w,ap*.6*smoothstep(0,.9,af)*(1-smoothstep(fin*.6,fin,af))*(.4+.8*n3.x*.5+.4)*exp(-dot(d,d)/(rc*rc*.9)));}}
 // l'aile et le fuselage : l'air ne les traverse pas
 float3 bg=Vent(p);if(uz&&k.a>0&&p.y>k.te&&abs(haut)<h*1.3){v.z=lerp(v.z,-bg.z,.95);v.w*=.9;}
 {float2 e=float2(p.x/(.095*R.w+.12),(p.z-Aile2.x)/.62);if(dot(e,e)<1&&p.y>Bas.y&&p.y<Haut.y-1){v.xz=lerp(v.xz,-bg.xz,.9);v.w*=.3;}}
 v.xyz=clamp(v.xyz,-30,30);if(any(isnan(v)))v=0;UV[id]=v;}
[numthreads(8,8,8)]void Diverge(uint3 id:SV_DispatchThreadID){int3 i=id;UF[id]=(Vi(i+int3(1,0,0)).x-Vi(i-int3(1,0,0)).x+Vi(i+int3(0,1,0)).y-Vi(i-int3(0,1,0)).y+Vi(i+int3(0,0,1)).z-Vi(i-int3(0,0,1)).z)*.5*Grille.w;}
float Pu(int3 i){return any(i<0)||any(i>=N)?0:UF[i];}
void Relaxe(uint3 id,int c){int3 i=int3(id.x*2+((id.y+id.z+c)&1),id.yz);if(i.x>=NX)return;float n=Pu(i+int3(1,0,0))+Pu(i-int3(1,0,0))+Pu(i+int3(0,1,0))+Pu(i-int3(0,1,0))+Pu(i+int3(0,0,1))+Pu(i-int3(0,0,1));UF[i]=lerp(UF[i],(n-SDiv.Load(int4(i,0)))/6,1.55);}
[numthreads(8,8,8)]void Rouge(uint3 id:SV_DispatchThreadID){Relaxe(id,0);}
[numthreads(8,8,8)]void Noir(uint3 id:SV_DispatchThreadID){Relaxe(id,1);}
[numthreads(8,8,8)]void Vide(uint3 id:SV_DispatchThreadID){UF[id]=0;}
float Pl(int3 i){return any(i<0)||any(i>=N)?0:SPres.Load(int4(i,0));}
[numthreads(8,8,8)]void Projette(uint3 id:SV_DispatchThreadID){int3 i=id;float4 v=SVel.Load(int4(i,0));v.xyz-=float3(Pl(i+int3(1,0,0))-Pl(i-int3(1,0,0)),Pl(i+int3(0,1,0))-Pl(i-int3(0,1,0)),Pl(i+int3(0,0,1))-Pl(i-int3(0,0,1)))*.5/Grille.w;
 float3 b=min(float3(i),float3(N-1-i));v.w*=saturate(min(b.x,min(b.y,b.z))/7);UV[id]=v;} // la vapeur s'efface avant le bord de la grille
// ---- vapeur vue de pres : le fluide donne la forme, un bruit emporte par l'air donne le grain
// Le dessin lit une moyenne sur un dixieme de seconde : brute, une bouffee avancerait de sa propre taille a chaque image et scintillerait
[numthreads(8,8,8)]void Lisse(uint3 id:SV_DispatchThreadID){float a=UF[id],b=SVel.Load(int4(id,0)).w;UF[id]=Tour.w>.5||isnan(a)?b:lerp(a,b,1-exp(-Flux.w/.11));}
float Nappe(float3 p,bool fin){if(!Dedans(p))return 0;float v=SLis.SampleLevel(B,(p-Grille.xyz)/(Grille.w*float3(N)),0);if(v<.012)return 0;if(!fin)return v;
 float3 q=p-Derive.xyz*.30;float n=SBruit.SampleLevel(W,q*float3(1,.6,1)/2.3,0).x*.65+SBruit.SampleLevel(W,(p-Derive.xyz*.16)*float3(1,.7,1)/.95+.4,0).y*.35;
 return saturate((v*1.6-(1-n)*.40)*1.5);}
float SceneZ(int2 p){float r=SProf.Load(int3(p,0))-Dim.w;float z=Dim.z/(abs(r)<1e-9?1e-9:r);return z<=0||z>100000?100000:z;}
// lumiere non nulle seulement la ou il y a de la vapeur ; rend couleur et opacite
float4 Vapeur(float2 uv,float2 px){if(any(px<Cadre.xy)||any(px>Cadre.zw))return 0;
 float3 D=CamF.xyz+CamR.xyz*((uv.x-.5)/CamR.w)+CamU.xyz*((.5-uv.y)/CamU.w);float zs=SceneZ(clamp(int2(uv*Dim.xy),0,int2(Dim.xy)-1));float lum=SLum.Load(int3(0,0,0)),cal=Metres(SCal.Load(int3(0,0,0)));
 float tr=1,li=0;
 if(K.w>.5&&all(px>=Boite.xy)&&all(px<=Boite.zw)){
  float3 o=float3(dot(-Pos.xyz,R.xyz),dot(-Pos.xyz,A.xyz)-cal,dot(-Pos.xyz,U.xyz)),d=float3(dot(D,R.xyz),dot(D,A.xyz),dot(D,U.xyz));
  float3 lo=Grille.xyz,hi=Grille.xyz+Grille.w*float3(N);
  d+=1e-5*(1-2*step(d,0));float3 a=(lo-o)/d,b=(hi-o)/d,m=min(a,b),M=max(a,b);float t0=max(max(m.x,m.y),max(m.z,.3)),t1=min(min(M.x,M.y),min(M.z,zs));
  if(t1>t0){float L=length(d);int n=int(clamp((t1-t0)*L/.16,12,72));float pas=(t1-t0)/n,g=frac(52.9829189*frac(dot(floor(px)+5.588238*K.z,float2(.06711056,.00583715))));
   float3 sol=float3(dot(float3(-.42,-.32,.85),R.xyz),dot(float3(-.42,-.32,.85),A.xyz),dot(float3(-.42,-.32,.85),U.xyz));
   [loop]for(int i=0;i<n&&tr>.03;i++){float t=t0+(i+g)*pas;float3 p=o+d*t;float e=Nappe(p,true);if(e<.004)continue;
    float om=Nappe(p+sol*.3,false)+Nappe(p+sol*.8,false);float ab=1-exp(-e*1.9*U.w*pas*L);li+=tr*ab*(.62+.50*exp(-om*1.1));tr*=1-ab;}}}
 // trainees : la plus dense des portions croisees par le rayon, sans pas a pas
 int np=int(K.x);float mx=0;if(np>1){float dd=dot(D,D);
  [loop]for(int k=0;k<2;k++)[loop]for(int i=0;i<np-1;i++){float2 f0=PF[i].xy,f1=PF[i+1].xy;if(max(f0.y,f1.y)<.01)continue;
   float3 a=(k?PB[i].xyz:PA[i].xyz)+A.xyz*cal,b=(k?PB[i+1].xyz:PA[i+1].xyz)+A.xyz*cal,v=b-a;float vv=max(dot(v,v),1e-6),vd=dot(v,D),av=dot(a,v),aD=dot(a,D);
   float den=vv*dd-vd*vd,u=den>1e-6*vv*dd?saturate((vd*aD-av*dd)/den):0;float3 c=a+v*u;float t=max(.4,dot(c,D)/dd);u=saturate(dot(D*t-a,v)/vv);c=a+v*u;t=dot(c,D)/dd;if(t<.4||t>zs+.15)continue;
   float age=lerp(f0.x,f1.x,u),r=.045+.20*age,pix=t/(CamR.w*Dim.x)*.75,re=max(r,pix);float3 e=D*t-c;float q=dot(e,e)/(re*re);if(q>6)continue;
   float3 w=c+CamW.xyz;float n=SBruit.SampleLevel(W,w/8,0).x;
   mx=max(mx,lerp(f0.y,f1.y,u)*exp(-q)*r/re*pow(saturate(1-age/1.7),1.4)*lerp(1,saturate(-.35+2.2*n),saturate(age*3))*smoothstep(0,.02,age+.006));}}
 if(mx>0){float ab=1-exp(-mx*1.25*U.w);li+=tr*ab*.98;tr*=1-ab;}
 return float4(float3(1,.995,.985)*li*lum,1-tr);}
[numthreads(8,8,1)]void Compose(uint3 id:SV_DispatchThreadID){if(any(float2(id.xy)>=Dim.xy))return;float4 s=SScene.Load(int3(id.xy,0));float2 p=float2(id.xy)+.5;float4 v=Vapeur(p/Dim.xy,p);U0[id.xy]=float4(s.rgb*(1-v.a)+v.rgb,s.a);}
[numthreads(8,8,1)]void ComposeOut(uint3 id:SV_DispatchThreadID){uint w,h;U0.GetDimensions(w,h);if(id.x>=w||id.y>=h)return;float2 uv=(float2(id.xy)+.5)/float2(w,h);float4 v=Vapeur(uv,uv*Dim.xy);if(v.a<1e-4)return;float4 s=U0[id.xy];U0[id.xy]=float4(s.rgb*(1-v.a)+v.rgb,s.a);}
