// Malee Coco showcase - multi-threaded SDF raymarcher (C++17, std::thread)
// v2: + Fruit Juice families (citrus / ruby / grape / orchard / tropical) with tinted juice, fruit & slice SDFs.
// v3: + Canned Fruit families (longan / lychee / rambutan / fruit cocktail / toddy palm / water chestnut / rambutan+pineapple):
//     clear syrup splashes, cylindrical can proxy, longan/rambutan(hair)/pineapple-chunk/cocktail-cube/toddy-palm/water-chestnut SDFs.
// v4: + Vegetable Juice (21 green / 22 red), Dairy milk splash (23 pasteurized bottle / 24 UHT carton), Plant-Based corn milk (25).
// Renders transparent RGBA layers: back (z<0), front (z>0) and a backdrop drop-shadow layer.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
#include <thread>
#include <atomic>
#include <random>
#include <string>
#include <algorithm>
#include <functional>

struct V{double x,y,z; V(double a=0,double b=0,double c=0):x(a),y(b),z(c){}};
static inline V operator+(V a,V b){return V(a.x+b.x,a.y+b.y,a.z+b.z);} 
static inline V operator-(V a,V b){return V(a.x-b.x,a.y-b.y,a.z-b.z);} 
static inline V operator*(V a,double s){return V(a.x*s,a.y*s,a.z*s);} 
static inline V operator*(V a,V b){return V(a.x*b.x,a.y*b.y,a.z*b.z);} 
static inline V operator/(V a,double s){return V(a.x/s,a.y/s,a.z/s);} 
static inline double dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static inline V cross(V a,V b){return V(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x);} 
static inline double len(V a){return std::sqrt(dot(a,a));}
static inline V nrm(V a){double l=len(a);return l>0?a*(1.0/l):a;}
static inline double clamp01(double x){return x<0?0:(x>1?1:x);} 
static inline double mixd(double a,double b,double t){return a+(b-a)*t;}
static inline V mixv(V a,V b,double t){return a+(b-a)*t;}
static inline double smin(double a,double b,double k){double h=clamp01(0.5+0.5*(b-a)/k);return mixd(b,a,h)-k*h*(1-h);} 
static inline V refl(V d,V n){return d-n*(2*dot(d,n));}
static inline V srgb(double r,double g,double b){return V(std::pow(r,2.2),std::pow(g,2.2),std::pow(b,2.2));}

// value noise
static inline double hash3(int x,int y,int z){uint32_t h=x*374761393u+y*668265263u+z*2147483647u; h=(h^(h>>13))*1274126177u; h^=h>>16; return (h&0xffffff)/double(0xffffff);} 
static double vnoise(V p){int ix=(int)std::floor(p.x),iy=(int)std::floor(p.y),iz=(int)std::floor(p.z);double fx=p.x-ix,fy=p.y-iy,fz=p.z-iz;
 fx=fx*fx*(3-2*fx);fy=fy*fy*(3-2*fy);fz=fz*fz*(3-2*fz);
 double a=mixd(hash3(ix,iy,iz),hash3(ix+1,iy,iz),fx),b=mixd(hash3(ix,iy+1,iz),hash3(ix+1,iy+1,iz),fx);
 double c=mixd(hash3(ix,iy,iz+1),hash3(ix+1,iy,iz+1),fx),d=mixd(hash3(ix,iy+1,iz+1),hash3(ix+1,iy+1,iz+1),fx);
 return mixd(mixd(a,b,fy),mixd(c,d,fy),fz);} 
static double fbm(V p){double s=0,a=0.5;for(int i=0;i<4;i++){s+=a*vnoise(p);p=p*2.03;a*=0.5;}return s;}

enum Kind{SPHERE,CAPSULE,COCO,RBOX,LEAF,PACK,POOL,FRUIT,DISK};
enum Mat{M_WATER,M_COCO,M_MEAT,M_ICE,M_LEAF,M_PACK,M_JUICE,M_FRUIT,M_SLICE};
static V JUICE(1,1,1); static double JOPAC=0.3; // fruit-juice tint (linear) + base opacity
static Mat LIQ=M_WATER;
static bool CANP=false; // canned fruit: pack proxy is a cylinder (radius b.x, half-height b.y) // liquid material used by splash helpers
struct M3{V r0,r1,r2;}; // rows
static M3 rotEuler(double ax,double ay,double az){double cx=cos(ax),sx=sin(ax),cy=cos(ay),sy=sin(ay),cz=cos(az),sz=sin(az);
 // R = Rz*Ry*Rx ; we store inverse (transpose) rows for world->local
 V c0(cz*cy, sz*cy, -sy);
 V c1(cz*sy*sx - sz*cx, sz*sy*sx + cz*cx, cy*sx);
 V c2(cz*sy*cx + sz*sx, sz*sy*cx - cz*sx, cy*cx);
 return M3{c0,c1,c2};}
static inline V toLocal(const M3&m,V p){return V(dot(m.r0,p),dot(m.r1,p),dot(m.r2,p));}
static inline V toWorld(const M3&m,V p){return m.r0*p.x+m.r1*p.y+m.r2*p.z;}

struct Obj{Kind k;Mat m;V c;V b;double r;double r2;M3 R;double bound;int layer; // layer: 0 back,1 front
 double seed; V col=V(1,1,1); int ft=0;};
std::vector<Obj> objs;

static double sdObj(const Obj&o,V p){
 switch(o.k){
 case SPHERE: return len(p-o.c)-o.r;
 case CAPSULE:{V pa=p-o.c,ba=o.b-o.c;double h=clamp01(dot(pa,ba)/dot(ba,ba));double rr=mixd(o.r,o.r2,h);return len(pa-ba*h)-rr;}
 case COCO:{V q=toLocal(o.R,p-o.c);double R=o.r;double l=len(q);
   double ang=std::atan2(q.z,q.x);
   double jag=0.045*R*(std::fabs(std::sin(ang*7.0+o.seed))+0.6*std::fabs(std::sin(ang*13.0+2*o.seed))-0.8);
   double cut=q.y-(0.06*R+jag);
   double shell=std::max(l-R,-(l-R*0.80));
   return std::max(shell,cut)*0.9;}
 case RBOX:{V q=toLocal(o.R,p-o.c);V d(std::fabs(q.x)-o.b.x,std::fabs(q.y)-o.b.y,std::fabs(q.z)-o.b.z);
   V mx(std::max(d.x,0.0),std::max(d.y,0.0),std::max(d.z,0.0));return len(mx)+std::min(std::max(d.x,std::max(d.y,d.z)),0.0)-o.r;}
 case LEAF:{V q=toLocal(o.R,p-o.c);double L=o.b.x,W=o.b.y,bend=o.b.z;double x=q.x;
   double y=q.y-bend*x*x/L; double xc=std::min(std::max(x,0.0),L);
   double w=W*std::pow(std::sin(M_PI*xc/L),0.7)+0.002; 
   double dz=std::fabs(q.z)-w; double dx=std::max(-x,x-L); double dy=std::fabs(y + 0.25*W*(q.z/(W+1e-6))*(q.z/(W+1e-6))*0.3)-0.012;
   double e=std::max(std::max(dz,dx),0.0);
   return (std::sqrt(e*e+std::max(dy,0.0)*std::max(dy,0.0))+std::min(std::max(std::max(dz,dx),dy),0.0))*0.6;}
 case POOL:{V q=toLocal(o.R,p-o.c);double l=len(q);double w=0.0;return std::max(l-o.r*0.81,q.y-(-0.08*o.r)+w);}
 case FRUIT:{V q=toLocal(o.R,p-o.c); V sq(q.x/o.b.x,q.y/o.b.y,q.z/o.b.z); double mb=std::min(o.b.x,std::min(o.b.y,o.b.z));
   double d=(len(sq)-o.r)*mb;
   if(o.ft==4||o.ft==8){double rr=(q.x*q.x+q.z*q.z)/(o.r*o.r*0.09); d+=0.10*o.r*std::exp(-rr)*(q.y>0?1:0.6);} // apple/tomato stem dimple
   if(o.ft==2){double ty=clamp01((q.y/o.r+1)*0.5); d=(len(V(sq.x/(0.55+0.55*ty),sq.y,sq.z/(0.55+0.55*ty)))-o.r)*mb*0.62;} // strawberry taper
   if(o.ft==5){double bmp=std::sin(q.x/o.r*22+o.seed)*std::sin(q.y/o.r*22)*std::sin(q.z/o.r*22+1.3); d-=0.022*o.r*std::fabs(bmp); d*=0.8;}
   if(o.ft==19){double rr=(q.x*q.x+q.z*q.z)/(o.r*o.r*0.035); if(q.y>0) d-=0.16*o.r*std::exp(-rr);} // water chestnut sprout tip
   if(o.ft==11){d-=0.006*o.r*fbm(q*(30.0/o.r));} // longan shell grain
   return d;}
 case DISK:{V q=toLocal(o.R,p-o.c); double dr=std::sqrt(q.x*q.x+q.z*q.z)-o.r, dy=std::fabs(q.y)-o.b.y; double rr=0.012;
   dr+=rr; dy+=rr; return std::min(std::max(dr,dy),0.0)+len(V(std::max(dr,0.0),std::max(dy,0.0),0))-rr;}
 case PACK:{if(CANP){V q=p-o.c; double dr=std::sqrt(q.x*q.x+q.z*q.z)-o.b.x, dy=std::fabs(q.y)-o.b.y; return std::min(std::max(dr,dy),0.0)+len(V(std::max(dr,0.0),std::max(dy,0.0),0))-o.r;}
   V q=p-o.c;V d(std::fabs(q.x)-o.b.x,std::fabs(q.y)-o.b.y,std::fabs(q.z)-o.b.z);V mx(std::max(d.x,0.0),std::max(d.y,0.0),std::max(d.z,0.0));return len(mx)+std::min(std::max(d.x,std::max(d.y,d.z)),0.0)-o.r;}
 }
 return 1e9;}

struct Hit{double d;int id;};
static Hit mapList(V p,const std::vector<int>&L){double dw=1e9;int wid=-1;Hit h{1e9,-1};
 for(int i:L){const Obj&o=objs[i];double d=sdObj(o,p);
  if((o.m==M_WATER||o.m==M_JUICE) && (o.k==SPHERE||o.k==CAPSULE)){ if(wid<0){dw=d;wid=i;} else {if(d<dw)wid=i; dw=smin(dw,d,0.11);} }
  else if(d<h.d){h.d=d;h.id=i;}}
 if(wid>=0){double n=(vnoise(p*7.0)-0.5)*0.012; dw+=n; if(dw<h.d){h.d=dw;h.id=wid;}}
 return h;}

static bool raySphere(V ro,V rd,V c,double r,double tmax){V oc=ro-c;double b=dot(oc,rd);double cc=dot(oc,oc)-r*r;double disc=b*b-cc;if(disc<0)return false;double s=std::sqrt(disc);double t1=-b+s;return t1>0 && -b-s<tmax;}
static void cull(V ro,V rd,double tmax,int layerMask,std::vector<int>&out,bool includePack){out.clear();for(int i=0;i<(int)objs.size();i++){const Obj&o=objs[i];if(o.k==PACK&&!includePack)continue;if(o.k!=PACK && !((layerMask>>o.layer)&1))continue;V c=o.c;double br=o.bound;if(raySphere(ro,rd,c,br,tmax))out.push_back(i);}}

static V calcN(V p,const std::vector<int>&L){double e=0.0015;
 return nrm(V(mapList(p+V(e,0,0),L).d-mapList(p-V(e,0,0),L).d, mapList(p+V(0,e,0),L).d-mapList(p-V(0,e,0),L).d, mapList(p+V(0,0,e),L).d-mapList(p-V(0,0,e),L).d));}

// studio environment: soft gradient + two big softboxes
static V env(V d){double t=0.5+0.5*d.y; V c=mixv(V(0.35,0.37,0.40),V(0.95,0.97,1.0),t);
 // key softbox upper-left-front
 double k=dot(d,nrm(V(-0.55,0.6,0.6))); if(k>0.9) c=c+V(3.2,3.1,2.9)*clamp01((k-0.9)/0.04);
 double f=dot(d,nrm(V(0.8,0.2,0.55))); if(f>0.93) c=c+V(1.2,1.35,1.5)*clamp01((f-0.93)/0.03);
 double r=dot(d,nrm(V(0.2,0.8,-0.6))); if(r>0.9) c=c+V(2.0,2.0,2.0)*clamp01((r-0.9)/0.05);
 return c;}

static const V KEY=nrm(V(-0.55,0.6,0.6)), FILL=nrm(V(0.8,0.2,0.55)), RIM=nrm(V(0.3,0.7,-0.65));

static double softShadow(V ro,V rd,int mask,double k){std::vector<int>L;cull(ro,rd,8,mask,L,false);if(L.empty())return 1;double res=1,t=0.02;for(int i=0;i<48&&t<6;i++){double h=mapList(ro+rd*t,L).d;if(h<0.001)return 0;res=std::min(res,k*h/t);t+=std::clamp(h,0.01,0.25);}return clamp01(res);} 
static double ao(V p,V n,const std::vector<int>&L){double o=0,s=1;for(int i=1;i<=5;i++){double h=0.03*i;double d=mapList(p+n*h,L).d;o+=(h-d)*s;s*=0.7;}return clamp01(1-2.2*o);} 

static V refractV(V I,V N,double eta){double c=-dot(N,I);double k=1-eta*eta*(1-c*c);if(k<0)return refl(I,N);return I*eta+N*(eta*c-std::sqrt(k));}

// shade returns rgb (linear) and alpha
static void shade(V p,V rd,int id,const std::vector<int>&L,int mask,V&col,double&alpha){
 const Obj&o=objs[id]; V n=calcN(p,L); V v=rd*-1; double ndv=clamp01(dot(n,v));
 double fres=0.04+0.96*std::pow(1-ndv,5);
 double sh=softShadow(p+n*0.01,KEY,mask,10); double oc=ao(p,n,L);
 auto lit=[&](V base,double gloss,double specAmt,double wrap){
   double dk=clamp01((dot(n,KEY)+wrap)/(1+wrap)), df=clamp01((dot(n,FILL)+wrap)/(1+wrap)), dr=std::pow(clamp01(dot(n,RIM)+0.2),2);
   V c=base*(V(1.05,1.0,0.95)*(dk*sh*1.15) + V(0.55,0.62,0.72)*(df*0.45) + V(0.42,0.45,0.5)*(0.35*oc)) + V(1,1,1)*(dr*0.35*oc);
   V h=nrm(KEY+v); double sp=std::pow(clamp01(dot(n,h)),gloss)*specAmt*sh;
   V h2=nrm(FILL+v); sp+=std::pow(clamp01(dot(n,h2)),gloss)*specAmt*0.3;
   return c+V(sp,sp,sp)+env(refl(rd,n))*(fres*specAmt*0.5);};
 alpha=1;
 switch(o.m){
 case M_WATER:{V tint=o.k==POOL?srgb(0.90,0.93,0.86):srgb(0.92,0.99,0.96); V rf=refractV(rd,n,1/1.33); V tr=env(rf)*tint*0.95;
   V rcol=env(refl(rd,n)); V h=nrm(KEY+v); double sp=std::pow(clamp01(dot(n,h)),180)*6.0; double sp2=std::pow(clamp01(dot(n,nrm(FILL+v))),120)*1.5;
   double fr2=0.08+0.92*std::pow(1-ndv,3);
   col=mixv(tr,rcol,fr2)+V(sp+sp2,sp+sp2,sp+sp2); col=col*(0.75+0.25*oc);
   alpha=clamp01((o.k==POOL?0.75:0.30)+0.65*fr2+ (sp+sp2)*0.6); break;}
 case M_ICE:{V rf=refractV(rd,n,1/1.31); V tr=env(rf)*srgb(0.86,0.94,1.0)*0.6; V q=toLocal(o.R,p-o.c);
   double frost=fbm(q*6.0+V(o.seed,0,0)); double cracks=std::pow(clamp01(1-std::fabs(vnoise(q*4.0+V(3,1,o.seed))-0.5)*12),3);
   V rcol=env(refl(rd,n)); double fr2=0.06+0.94*std::pow(1-ndv,3);
   double sp=std::pow(clamp01(dot(n,nrm(KEY+v))),220)*7.0;
   col=mixv(tr,rcol,fr2)+V(1,1,1)*(0.35*frost*frost+0.5*cracks)+V(sp,sp,sp);
   alpha=clamp01(0.30+0.55*fr2+0.35*frost*frost+0.4*cracks+sp*0.5); break;}
 case M_COCO:{V q=toLocal(o.R,p-o.c); double r=len(q)/o.r; double fib=fbm(V(std::atan2(q.z,q.x)*9.0,q.y*30.0,r*40.0));
   V base;double gloss=30,spec=0.15,wrap=0.2;
   if(r>0.965){ // green husk skin, with outer surface check
     double nz=fbm(q*5.0+V(o.seed,0,0)); base=mixv(srgb(0.30,0.58,0.16),srgb(0.50,0.72,0.22),nz); gloss=60;spec=0.5;}
   else if(r>0.86){ base=mixv(srgb(0.93,0.89,0.76),srgb(0.84,0.77,0.58),fib); wrap=0.4;}
   else if(r>0.835){ base=srgb(0.62,0.47,0.30);} 
   else { base=srgb(0.98,0.97,0.93); gloss=80;spec=0.55;wrap=0.6;}
   col=lit(base,gloss,spec,wrap); break;}
 case M_MEAT:{V q=toLocal(o.R,p-o.c); V base= (q.y>o.b.y*0.95)? srgb(0.93,0.88,0.78): srgb(0.99,0.98,0.96);
   double nz=fbm(q*14.0); base=base*(0.93+0.07*nz); col=lit(base,90,0.6,0.7); col=col+srgb(0.25,0.24,0.2)*0.12; break;}
 case M_LEAF:{V q=toLocal(o.R,p-o.c); double L=o.b.x,W=o.b.y; double u=q.x/L; double w=std::fabs(q.z)/(W+1e-6);
   V base=mixv(srgb(0.12,0.48,0.16),srgb(0.30,0.68,0.20),clamp01(0.3+0.7*u*(1-w)));
   double rib=std::exp(-std::pow(q.z/0.012,2)); double vein=std::pow(std::fabs(std::sin((q.x*1.0-std::fabs(q.z)*1.4)*55.0)),30)*(1-rib);
   base=mixv(base,srgb(0.70,0.85,0.45),rib*0.8); base=base*(1-0.18*vein);
   col=lit(base,70,0.7,0.3); break;}
 case M_JUICE:{V rf=refractV(rd,n,1/1.34); double fr2=0.07+0.93*std::pow(1-ndv,3);
   V tr=env(rf)*JUICE*0.35 + JUICE*(0.55+0.5*clamp01(dot(n,KEY)+0.3)); // absorption + subsurface glow
   V rcol=env(refl(rd,n)); double sp=std::pow(clamp01(dot(n,nrm(KEY+v))),180)*6.0+std::pow(clamp01(dot(n,nrm(FILL+v))),120)*1.4;
   col=mixv(tr,rcol,fr2*0.6)+V(sp,sp,sp); col=col*(0.8+0.2*oc);
   alpha=clamp01(JOPAC+0.35*fr2+sp*0.5); break;}
 case M_FRUIT:{V q=toLocal(o.R,p-o.c); V base=o.col; double gloss=60,spec=0.45,wrap=0.25;
   switch(o.ft){
    case 0:{double pores=fbm(q*(38.0/o.r)); base=base*(0.80+0.25*pores); gloss=55;spec=0.5;break;} // citrus peel
    case 1:{double st=fbm(V(q.x*3,q.y*9,q.z*3)/o.r+V(o.seed,0,0)); base=mixv(base,srgb(0.98,0.55,0.45),st*0.35); gloss=70;spec=0.5;break;} // pomegranate
    case 2:{double c=vnoise(V(std::atan2(q.z,q.x)*4.5,q.y/o.r*9,o.seed)); if(c>0.80) base=srgb(1.0,0.86,0.35); else base=base*(0.85+0.2*fbm(q*12.0)); if(q.y>o.r*0.82*o.b.y) base=srgb(0.2,0.55,0.15); gloss=85;spec=0.6;break;}
    case 3:{double bl=0.25+0.4*fbm(q*10.0); base=mixv(base,srgb(0.75,0.7,0.85),bl*std::pow(1-ndv,1.5)*0.6); gloss=95;spec=0.7;break;} // grape w/ bloom
    case 4:{double st=fbm(V(q.x*2,q.y*14,q.z*2)/o.r+V(o.seed,0,0)); base=mixv(base,srgb(0.98,0.85,0.25),clamp01(st-0.35)*0.9); gloss=95;spec=0.65;break;} // apple
    case 5:{double b=fbm(q*(20.0/o.r)); base=mixv(base,srgb(0.55,0.08,0.12),b*0.45); gloss=25;spec=0.22;break;} // lychee shell
    case 6:{base=base*(0.92+0.1*fbm(q*8.0)); gloss=120;spec=0.9;wrap=0.8;break;} // peeled lychee
    case 7:{double sp2=vnoise(q*(26.0/o.r)); base=mixv(base,srgb(0.85,0.75,0.9),std::pow(clamp01(sp2-0.6)*2.5,2)*0.5); gloss=40;spec=0.35;break;} // passion fruit
    case 8:{gloss=130;spec=0.85;break;} // tomato
    case 9:{gloss=150;spec=1.0;wrap=0.7;break;} // pomegranate aril
    case 10:{double bl=0.4+0.4*fbm(q*14.0); base=mixv(base,srgb(0.55,0.62,0.8),bl*0.45); gloss=50;spec=0.35;break;} // blueberry
    case 11:{double sp=fbm(q*(16.0/o.r)+V(o.seed,0,0)); double dots=std::pow(clamp01(vnoise(q*(48.0/o.r))-0.62)*2.6,2); base=base*(0.78+0.3*sp)*(1-0.35*dots); gloss=28;spec=0.22;break;} // longan shell
    case 13:{double sp=fbm(q*(10.0/o.r)+V(o.seed,0,0)); base=mixv(base,srgb(0.98,0.42,0.12),sp*0.35); base=base*(0.85+0.2*vnoise(q*(40.0/o.r))); gloss=55;spec=0.4;break;} // rambutan shell
    case 14:{double t=clamp01(dot(p-o.c,o.b-o.c)/dot(o.b-o.c,o.b-o.c)); base=mixv(o.col,srgb(0.62,0.78,0.18),std::pow(t,2.2)*0.85); gloss=60;spec=0.45;wrap=0.4;break;} // rambutan hair (red -> green tip)
    case 15:{double sc=len(o.b)+1e-6; double fib=fbm(V(q.x*26/sc,q.y*3/sc,q.z*26/sc)+V(o.seed,0,0)); base=base*(0.82+0.3*fib); gloss=120;spec=0.8;wrap=0.6;break;} // pineapple chunk
    case 16:{double sc=len(o.b)+1e-6; base=base*(0.9+0.15*fbm(q*(10/sc))); gloss=130;spec=0.85;wrap=0.7;break;} // fruit cocktail cube
    case 17:{base=base*(0.93+0.1*fbm(q*(6.0/o.r))); gloss=170;spec=1.05;wrap=0.85;break;} // toddy palm flesh (translucent jelly)
    case 18:{double sp=fbm(q*(9.0/o.r)); base=base*(0.8+0.4*sp); if(q.y>o.r*0.62) base=mixv(base,srgb(0.55,0.42,0.18),0.75); gloss=75;spec=0.55;break;} // toddy palm husk
    case 19:{double ring=std::pow(clamp01(std::fabs(std::sin(q.y/o.r*16.0+0.4*fbm(q*(5.0/o.r))))-0.9)*10,2); base=mixv(base*(0.85+0.25*fbm(q*(14.0/o.r))),srgb(0.62,0.48,0.32),ring*0.7); gloss=60;spec=0.45;break;} // water chestnut skin
    case 20:{base=base*(0.9+0.12*fbm(q*(22.0/o.r))); gloss=45;spec=0.3;wrap=0.5;break;} // peeled water chestnut
   }
   col=lit(base,gloss,spec,wrap);
   if(o.ft==9||o.ft==6){col=col+o.col*0.25; alpha=0.93;}
   if(o.ft==15||o.ft==16){col=col+o.col*0.22; alpha=0.96;}
   if(o.ft==17){col=col+o.col*0.30; alpha=0.88;}
   break;}
 case M_SLICE:{V q=toLocal(o.R,p-o.c); double rr=std::sqrt(q.x*q.x+q.z*q.z)/o.r; double face=std::fabs(dot(n,toWorld(o.R,V(0,1,0))));
   V base; double gloss=110,spec=0.7,wrap=0.5;
   if(o.ft==0){ // citrus wheel
     if(face<0.6||rr>0.94) base=o.col*0.85; else if(rr>0.86) base=srgb(0.99,0.95,0.82);
     else {double ang=std::atan2(q.z,q.x); double seg=std::fabs(std::sin(ang*5.0+o.seed)); double mem=(seg<0.06||rr<0.10)?1:0;
       double cell=fbm(V(std::cos(ang)*rr*18,std::sin(ang)*rr*18,o.seed)); base=mixv(o.col*(0.95+0.25*cell),srgb(1.0,0.96,0.85),mem); gloss=140;spec=0.9;}
   } else { // apple slice
     if(face<0.6||rr>0.96) base=srgb(0.80,0.10,0.10); else {base=srgb(0.99,0.95,0.80)*(0.92+0.1*fbm(q*20.0)); if(rr<0.22&&std::fabs(std::sin(std::atan2(q.z,q.x)*2.5))>0.85&&rr>0.1) base=srgb(0.35,0.2,0.1);} gloss=80;spec=0.5; }
   col=lit(base,gloss,spec,wrap); break;}
 default: col=V(1,0,1);
 }
}

static V aces(V x){auto f=[](double v){double a=2.51,b=0.03,c=2.43,d=0.59,e=0.14;return clamp01((v*(a*v+b))/(v*(c*v+d)+e));};return V(f(x.x),f(x.y),f(x.z));}

int W=1024,H=1024; const double CAMZ=10.0, HALF=2.5;
static void camRay(double px,double py,V&ro,V&rd){double sx=(px/W*2-1)*HALF, sy=(1-py/H*2)*HALF; ro=V(0,0,CAMZ); rd=nrm(V(sx,sy,-CAMZ));}

// ---------------- scene building ----------------
std::mt19937 rng; double rnd(double a,double b){return std::uniform_real_distribution<double>(a,b)(rng);} 
double PW,PH,PCY,PD; // pack half extents

void addSphere(V c,double r,int layer){Obj o{SPHERE,LIQ,c,V(),r,0,M3{},r+0.15,layer,0};objs.push_back(o);} 
void addCaps(V a,V b,double r1,double r2,int layer){Obj o{CAPSULE,LIQ,a,b,r1,r2,M3{},len(b-a)+std::max(r1,r2)+0.15,layer,0};o.c=a;objs.push_back(o);} 
void addCoco(V c,double R,double ax,double ay,double az,int layer){Obj o{COCO,M_COCO,c,V(),R,0,rotEuler(ax,ay,az),R*1.1,layer,rnd(0,6)};objs.push_back(o); Obj w=o; w.k=POOL; w.m=M_WATER; objs.push_back(w);} 
void addBox(Mat m,V c,V hb,double rr,double ax,double ay,double az,int layer){Obj o{RBOX,m,c,hb,rr,0,rotEuler(ax,ay,az),len(hb)+rr+0.02,layer,rnd(0,9)};objs.push_back(o);} 
void addLeaf(V base,double L,double Wd,double bend,double ax,double ay,double az,int layer){Obj o{LEAF,M_LEAF,base,V(L,Wd,bend),0,0,rotEuler(ax,ay,az),L*1.05+std::fabs(bend)+0.1,layer,0};objs.push_back(o);} 

// keep front-layer items clear of the label: allowed if outside pack x-span or below the lower 15% of the pack
bool frontOK(V c,double r){double bottom=PCY-PH; if(std::fabs(c.x)-r>PW+0.05) return true; return c.y+r < bottom+0.16*2*PH;}

void crown(double cy,double rx,double rz,int n,int layer,double hmax){ // splash crown wrapping the pack base
 for(int i=0;i<n;i++){double a=(i+rnd(-0.3,0.3))/n*2*M_PI; double z=std::sin(a)*rz; if(layer==1&&z<0.05)continue; if(layer==0&&z>-0.05)continue;
  V b(std::cos(a)*rx,cy,z); addSphere(b,rnd(0.09,0.15),layer);
  double h=rnd(0.35,1.0)*hmax; V dir=nrm(V(std::cos(a)*0.55,1.0,std::sin(a)*0.4)); V tip=b+dir*h;
  if(layer==1 && !frontOK(tip,0.06)) { tip=b+dir*(0.6*h); }
  addCaps(b,tip,0.07,0.025,layer); addSphere(tip+dir*0.06,rnd(0.035,0.06),layer);
  if(rnd(0,1)<0.7){V dp=tip+dir*rnd(0.18,0.35)+V(rnd(-0.1,0.1),0,0); if(layer==0||frontOK(dp,0.04)) addSphere(dp,rnd(0.02,0.045),layer);} }
 // pool sheet at the base
 for(int i=0;i<24;i++){double a=i/24.0*2*M_PI; double z=std::sin(a)*rz*0.8; if(layer==1&&z<0.0)continue; if(layer==0&&z>0.0)continue; addSphere(V(std::cos(a)*rx*0.85,cy-0.06,z),0.11,layer);} }

void swoosh(V p0,V p1,V p2,double r0,double r1,int n,int layer){ // quadratic bezier ribbon of metaballs
 for(int i=0;i<n;i++){double t=i/(double)(n-1); V p=p0*((1-t)*(1-t))+p1*(2*(1-t)*t)+p2*(t*t); double r=mixd(r0,r1,t)*(0.85+0.3*std::sin(t*17+rnd(0,1)));
  if(layer==1 && !frontOK(p,r)) continue; addSphere(p,r,layer);} 
 V e=p2; for(int k=0;k<6;k++){V d=e+V(rnd(-0.35,0.35),rnd(-0.1,0.4),rnd(-0.1,0.1)); if(layer==1&&!frontOK(d,0.05))continue; addSphere(d,rnd(0.02,0.06),layer);} }

void droplets(int n,int layer,double zmin,double zmax){int tries=0;while(n>0&&tries<500){tries++;V c(rnd(-1.9,1.9),rnd(-1.8,1.8),rnd(zmin,zmax));double r=rnd(0.018,0.07);
 if(layer==1&&!frontOK(c,r))continue; if(layer==0 && std::fabs(c.x)<PW*0.8 && std::fabs(c.y-PCY)<PH*0.9) continue; addSphere(c,r,layer);n--;}}

void buildScene(int sku){objs.clear(); rng.seed(1234+sku*77);
 double s = (sku%2==0)?1:-1; // mirror alternate SKUs for variety
 bool namhom=(sku==1||sku==4); bool carton=(sku>=2);
 double bottom=PCY-PH;
 // pack proxy (shadow only)
 Obj pk{PACK,M_PACK,V(0,PCY,0),V(PW*0.92,PH,PD),0.06,0,M3{},std::max(PW,PH)*1.5,2,0}; objs.push_back(pk);
 // BACK LAYER
 addCoco(V(-1.15*s,0.75,-1.1),0.78,0.55,0.0,0.45*s,0);
 addCoco(V(1.2*s,-0.95,-0.9),0.62,0.35,0.0,-0.6*s,0);
 if(carton) addCoco(V(1.35*s,1.25,-1.6),0.45,0.9,0.3,-0.3*s,0);
 swoosh(V(-1.7*s,-1.2,-0.5),V(-0.2*s,1.9,-0.9),V(1.6*s,0.45,-0.6),0.07,0.17,70,0);
 if(sku==3||sku==0) swoosh(V(1.7*s,-0.4,-0.4),V(0.3*s,-0.1,-1.0),V(-1.2*s,1.6,-0.7),0.04,0.10,50,0);
 crown(bottom+0.05,PW*1.25,0.55,16,0,0.75);
 int nl = namhom?4:2;
 for(int i=0;i<nl;i++){double a=-0.2+0.5*i; addLeaf(V(0.55*s*(i%2?-1:1),bottom+0.6+0.4*i,-1.3-0.1*i),rnd(1.5,2.1),rnd(0.17,0.24),rnd(0.12,0.3),1.25+rnd(-0.25,0.25),rnd(-0.3,0.3)+(i%2?M_PI:0),0.9+a*(i%2?-1:1),0);} 
 addBox(M_ICE,V(-1.3*s,-0.2,-0.6),V(0.17,0.17,0.17),0.04,0.5,0.7,0.2,0);
 addBox(M_MEAT,V(1.05*s,0.9,-0.5),V(0.2,0.05,0.12),0.03,0.7,0.4,0.9,0);
 droplets(26,0,-1.2,-0.2);
 // FRONT LAYER (kept clear of logo/label)
 crown(bottom+0.05,PW*1.25,0.55,16,1,0.55);
 addBox(M_ICE,V(-(PW+0.45)*s,bottom+0.35,0.7),V(0.19,0.19,0.19),0.045,0.6,0.5,0.35,1);
 addBox(M_ICE,V((PW+0.55)*s,bottom+0.15,0.9),V(0.15,0.15,0.15),0.04,0.2,0.9,-0.4,1);
 if(carton) addBox(M_ICE,V((PW+0.6)*s,0.75,0.6),V(0.13,0.13,0.13),0.035,0.9,0.2,0.6,1);
 addBox(M_MEAT,V(-(PW+0.75)*s,0.35,0.6),V(0.22,0.05,0.13),0.035,0.4,-0.5,0.6,1);
 addBox(M_MEAT,V((PW+0.35)*s,bottom-0.05,1.1),V(0.18,0.045,0.11),0.03,-0.6,0.3,-0.4,1);
 addCoco(V(-(PW+0.95)*s,bottom-0.15,0.9),0.5,0.75,0.0,0.25*s,1);
 if(namhom) addLeaf(V((PW+0.15)*s,bottom+0.05,0.9),1.25,0.16,0.25,1.2,(s>0?0.0:M_PI),0.55,1);
 swoosh(V(-1.9*s,bottom-0.1,0.5),V(0,bottom-0.25,1.2),V(1.8*s,bottom+0.25,0.6),0.05,0.09,60,1);
 droplets(22,1,0.3,1.5);
}

// ---------------- fruit juice scenes ----------------
void addFruit(int ft,V c,double r,V sc,V colr,double ax,double ay,double az,int layer){Obj o{FRUIT,M_FRUIT,c,sc,r,0,rotEuler(ax,ay,az),r*std::max(sc.x,std::max(sc.y,sc.z))*1.15+0.05,layer,rnd(0,6)};o.col=colr;o.ft=ft;objs.push_back(o);}
void addSlice(int ft,V c,double r,double th,V colr,double ax,double ay,double az,int layer){Obj o{DISK,M_SLICE,c,V(0,th,0),r,0,rotEuler(ax,ay,az),r*1.1+th,layer,rnd(0,6)};o.col=colr;o.ft=ft;objs.push_back(o);}
void cluster(int ft,V c,int n,double r,V colr,int layer,double spread){for(int i=0;i<n;i++){V p=c+V(rnd(-spread,spread),-i*r*0.55+rnd(-0.05,0.05),rnd(-spread*0.6,spread*0.6)); if(layer==1&&!frontOK(p,r))continue; addFruit(ft,p,r*rnd(0.88,1.08),V(1,1.05,1),colr,0,0,0,layer);} }
void buildFruit(int fam,int var){objs.clear(); rng.seed(9000+fam*131+var*17); double s=var?-1:1; double bottom=PCY-PH; LIQ=M_JUICE;
 Obj pk{PACK,M_PACK,V(0,PCY,0),V(PW*0.92,PH,PD),0.06,0,M3{},std::max(PW,PH)*1.5,2,0}; objs.push_back(pk);
 V orange=srgb(1.0,0.50,0.04), red=srgb(0.80,0.04,0.10), ruby=srgb(0.62,0.02,0.10), grape=srgb(0.28,0.05,0.30), blue=srgb(0.10,0.12,0.35), green=srgb(0.45,0.78,0.18), apple=srgb(0.82,0.08,0.10), pink=srgb(0.92,0.30,0.38), pearl=srgb(0.97,0.95,0.90), passion=srgb(0.36,0.10,0.30), tom=srgb(0.88,0.12,0.06);
 switch(fam){
  case 1: JUICE=srgb(1.0,0.46,0.0); JOPAC=0.82; break;
  case 2: JUICE=srgb(0.72,0.02,0.13); JOPAC=0.84; break;
  case 3: JUICE=srgb(0.40,0.03,0.32); JOPAC=0.86; break;
  case 4: JUICE=srgb(0.98,0.74,0.12); JOPAC=0.78; break;
  default: JUICE=srgb(1.0,0.78,0.83); JOPAC=0.62; break; }
 // BACK LAYER: big juice ribbons + crown + hero fruit
 swoosh(V(-1.7*s,-1.2,-0.5),V(-0.2*s,1.9,-0.9),V(1.6*s,0.45,-0.6),0.07,0.17,70,0);
 swoosh(V(1.7*s,-0.4,-0.4),V(0.3*s,-0.1,-1.0),V(-1.2*s,1.6,-0.7),0.04,0.10,50,0);
 crown(bottom+0.05,PW*1.25,0.55,16,0,0.75);
 auto leaves=[&](int n){for(int i=0;i<n;i++){double a=-0.2+0.5*i; addLeaf(V(0.55*s*(i%2?-1:1),bottom+0.9+0.45*i,-1.3-0.1*i),rnd(1.1,1.5),rnd(0.18,0.24),rnd(0.12,0.3),1.25+rnd(-0.25,0.25),rnd(-0.3,0.3)+(i%2?M_PI:0),0.9+a*(i%2?-1:1),0);} };
 switch(fam){
  case 1: addFruit(0,V(-1.2*s,0.85,-1.1),0.70,V(1,0.96,1),orange,0.3,0,0.2,0); addSlice(0,V(1.25*s,-0.75,-0.9),0.62,0.07,orange,1.2,0.3,0.5*s,0);
          addSlice(0,V(1.3*s,1.2,-1.4),0.45,0.06,srgb(1.0,0.62,0.06),0.9,0.2,-0.6*s,0); leaves(2); break;
  case 2: addFruit(1,V(-1.15*s,0.8,-1.1),0.68,V(1,0.94,1),ruby,0.2,0,0.3,0); addFruit(8,V(1.25*s,-0.85,-0.95),0.52,V(1,0.9,1),tom,0.25,0,-0.4*s,0);
          addFruit(2,V(1.3*s,1.15,-1.3),0.36,V(1,1.15,1),red,M_PI*0.9,0,0.4*s,0); for(int i=0;i<16;i++){V c(rnd(-1.8,1.8),rnd(-1.6,1.7),rnd(-1.2,-0.3)); if(std::fabs(c.x)<PW*0.9&&std::fabs(c.y-PCY)<PH)continue; addFruit(9,c,rnd(0.05,0.08),V(1,1.25,1),srgb(0.85,0.05,0.15),rnd(0,3),rnd(0,3),rnd(0,3),0);} leaves(1); break;
  case 3: cluster(3,V(-1.15*s,1.35,-1.1),11,0.21,grape,0,0.32); cluster(10,V(1.25*s,-0.6,-0.9),7,0.14,blue,0,0.28); addFruit(3,V(1.35*s,1.15,-1.3),0.24,V(1,1.08,1),grape,0,0,0,0); leaves(2); break;
  case 4: addFruit(4,V(-1.15*s,0.8,-1.1),0.68,V(1,0.9,1),apple,0.15,0,0.2*s,0); addFruit(7,V(1.25*s,-0.85,-0.9),0.48,V(1,1,1),passion,0.3,0.5,0.2,0);
          addSlice(1,V(1.3*s,1.15,-1.35),0.45,0.06,apple,1.1,0.2,-0.5*s,0); addFruit(4,V(1.45*s,0.3,-1.6),0.42,V(1,0.9,1),green,0.2,0,-0.3*s,0); leaves(2); break;
  default: addFruit(5,V(-1.1*s,0.95,-1.1),0.42,V(1,1.08,1),pink,0.3,0,0.2,0); addFruit(5,V(-1.5*s,0.3,-1.4),0.34,V(1,1.08,1),pink,0.1,0.4,0.6,0);
          addFruit(6,V(1.25*s,-0.75,-0.9),0.38,V(1,1.1,1),pearl,0,0,0,0); addCoco(V(1.3*s,1.15,-1.4),0.5,0.8,0.0,-0.4*s,0); leaves(3); break; }
 droplets(26,0,-1.2,-0.2);
 // FRONT LAYER (kept clear of logo/label)
 crown(bottom+0.05,PW*1.25,0.55,16,1,0.55);
 V fl=V(-(PW+0.75)*s,bottom+0.35,0.8), fr=V((PW+0.55)*s,bottom+0.1,1.0);
 switch(fam){
  case 1: addSlice(0,fl,0.42,0.06,orange,1.0,0.4,0.6*s,1); addFruit(0,fr,0.32,V(1,0.95,1),srgb(1.0,0.58,0.05),0,0,0,1); break;
  case 2: addFruit(2,fl,0.30,V(1,1.15,1),red,M_PI*0.85,0,-0.3*s,1); addFruit(8,fr,0.27,V(1,0.9,1),tom,0.2,0,0.3,1); for(int i=0;i<10;i++){V c(rnd(-1.9,1.9),rnd(-1.8,1.0),rnd(0.4,1.4)); if(!frontOK(c,0.08))continue; addFruit(9,c,rnd(0.05,0.075),V(1,1.25,1),srgb(0.85,0.05,0.15),rnd(0,3),rnd(0,3),rnd(0,3),1);} break;
  case 3: cluster(3,fl+V(0,0.25,0),5,0.17,grape,1,0.22); cluster(10,fr+V(0,0.15,0),4,0.11,blue,1,0.18); break;
  case 4: addSlice(1,fl,0.40,0.06,apple,1.0,0.3,0.5*s,1); addFruit(7,fr,0.28,V(1,1,1),passion,0.4,0.2,0.1,1); break;
  default: addFruit(5,fl,0.30,V(1,1.08,1),pink,0.2,0.3,0.1,1); addFruit(6,fr,0.26,V(1,1.1,1),pearl,0,0,0,1); break; }
 swoosh(V(-1.9*s,bottom-0.1,0.5),V(0,bottom-0.25,1.2),V(1.8*s,bottom+0.25,0.6),0.05,0.09,60,1);
 droplets(22,1,0.3,1.5);
}

// ---------------- canned fruit scenes ----------------
void addChunk(int ft,V c,V hb,double rr,V colr,double ax,double ay,double az,int layer){Obj o{RBOX,M_FRUIT,c,hb,rr,0,rotEuler(ax,ay,az),len(hb)+rr+0.03,layer,rnd(0,6)};o.col=colr;o.ft=ft;objs.push_back(o);}
void addRambutan(V c,double r,int layer,double ax,double ay){V red=srgb(0.80,0.06,0.06); addFruit(13,c,r,V(1,1.06,1),red,ax,ay,0,layer);
 int n=64; double ga=M_PI*(3-std::sqrt(5.0));
 for(int i=0;i<n;i++){double y=1-2*(i+0.5)/n, rr=std::sqrt(1-y*y), th=ga*i; V d(std::cos(th)*rr,y,std::sin(th)*rr);
  if(d.z<-0.35) continue; // hidden side
  V base=c+V(d.x,d.y*1.06,d.z)*(r*0.93); V tg=nrm(cross(d,V(0.3,0.9,0.2))); V tip=base+nrm(d+tg*rnd(0.35,0.7))*(r*rnd(0.32,0.46));
  Obj h{CAPSULE,M_FRUIT,base,tip,r*0.07,r*0.022,rotEuler(0,0,0),len(tip-base)+r*0.08+0.02,layer,0}; h.col=srgb(0.86,0.08,0.08); h.ft=14; objs.push_back(h);} }
void scatterPieces(int n,int layer,double zmin,double zmax,std::function<void(V,double)> put){int tries=0; while(n>0&&tries<600){tries++; V c(rnd(-2.0,2.0),rnd(-1.9,1.9),rnd(zmin,zmax)); double r=rnd(0.07,0.12);
 if(layer==1&&!frontOK(c,r)) continue; if(layer==0&&std::fabs(c.x)<PW*0.95&&std::fabs(c.y-PCY)<PH*0.95) continue; put(c,r); n--;}}
void buildCanned(int fam,int var){objs.clear(); rng.seed(17000+fam*157+var*29); double s=var?-1:1; double bottom=PCY-PH; LIQ=M_JUICE; CANP=true;
 Obj pk{PACK,M_PACK,V(0,PCY,0),V(PW*0.97,PH*0.98,PW),0.05,0,M3{},std::max(PW,PH)*1.5,2,0}; objs.push_back(pk);
 V tan=srgb(0.72,0.53,0.30), pearl=srgb(0.97,0.95,0.90), ruby=srgb(0.80,0.10,0.18), pine=srgb(1.0,0.76,0.12), cherry=srgb(0.86,0.04,0.10), peach=srgb(1.0,0.62,0.18), pear=srgb(0.97,0.92,0.70), grn=srgb(0.55,0.80,0.25), toddy=srgb(0.95,0.93,0.86), husk=srgb(0.10,0.06,0.09), wch=srgb(0.26,0.10,0.17), wfl=srgb(0.97,0.95,0.88);
 switch(fam){
  case 1: JUICE=srgb(0.98,0.68,0.22); JOPAC=0.40; break;
  case 2: JUICE=srgb(1.0,0.62,0.70); JOPAC=0.38; break;
  case 3: JUICE=srgb(1.0,0.58,0.52); JOPAC=0.38; break;
  case 7: JUICE=srgb(1.0,0.70,0.30); JOPAC=0.40; break;
  case 4: JUICE=srgb(1.0,0.70,0.34); JOPAC=0.38; break;
  case 5: JUICE=srgb(0.90,0.86,0.58); JOPAC=0.36; break;
  default: JUICE=srgb(0.78,0.70,0.94); JOPAC=0.36; break; }
 // hero anchor points (relative to the can so wide/squat cans are framed, not covered)
 double ax=PW*0.55+0.62, by=PCY+PH*0.62;
 V A(-ax*s,by,-1.25), B((PW*0.5+0.7)*s,PCY-PH*0.42,-1.0), C((PW*0.45+0.55)*s,PCY+PH+0.15,-1.55), D(-(PW*0.5+0.75)*s,PCY-PH*0.55,-1.4);
 // BACK LAYER: syrup ribbons + crown
 swoosh(V(-1.8*s,-1.3,-0.5),V(-0.2*s,PCY+PH+0.5,-0.9),V(1.7*s,0.45,-0.6),0.07,0.16,70,0);
 swoosh(V(1.8*s,-0.5,-0.4),V(0.3*s,-0.1,-1.0),V(-1.3*s,PCY+PH+0.3,-0.7),0.04,0.10,50,0);
 crown(bottom+0.05,PW*1.18,PW*0.75,18,0,0.8);
 auto leaves=[&](int n){for(int i=0;i<n;i++){double a=-0.2+0.5*i; addLeaf(V((PW*0.4+0.2)*s*(i%2?-1:1),PCY+PH*0.3+0.4*i,-1.6-0.1*i),rnd(1.1,1.5),rnd(0.18,0.24),rnd(0.12,0.3),1.25+rnd(-0.25,0.25),rnd(-0.3,0.3)+(i%2?M_PI:0),0.9+a*(i%2?-1:1),0);} };
 auto chunk=[&](V c,double r,int layer){addChunk(15,c,V(r*0.75,r*0.6,r*0.55),r*0.12,pine,rnd(-0.8,0.8),rnd(0,3),rnd(-0.8,0.8),layer);};
 auto cube=[&](V c,double r,int layer){int k=(int)rnd(0,4); V cc=k==0?peach:(k==1?pear:(k==2?pine:grn)); addChunk(16,c,V(r*0.62,r*0.62,r*0.62),r*0.14,cc,rnd(0,3),rnd(0,3),rnd(0,3),layer);};
 switch(fam){
  case 1: addFruit(11,A,0.56,V(1,0.97,1),tan,0.3,0.2,0.1,0); addFruit(6,B,0.46,V(1,1.0,1),pearl,0,0,0,0); addFruit(11,C,0.38,V(1,0.97,1),tan,0.5,0,0.3,0); cluster(11,D,3,0.30,tan,0,0.25);
          scatterPieces(5,0,-1.3,-0.4,[&](V c,double r){addFruit(6,c,r*1.15,V(1,1,1),pearl,0,0,0,0);}); leaves(2); break;
  case 2: addFruit(5,A,0.54,V(1,1.08,1),ruby,0.3,0,0.2,0); addFruit(6,B,0.46,V(1,1.1,1),pearl,0,0,0,0); addFruit(5,C,0.38,V(1,1.08,1),ruby,0.1,0.4,0.6,0); addFruit(5,D,0.34,V(1,1.08,1),ruby,0.6,0.2,0.1,0);
          scatterPieces(5,0,-1.3,-0.4,[&](V c,double r){addFruit(6,c,r*1.15,V(1,1.1,1),pearl,0,0,0,0);}); leaves(2); break;
  case 3: addRambutan(A,0.50,0,0.3,0.2); addFruit(6,B,0.46,V(1,1.1,1),pearl,0,0,0,0); addRambutan(C,0.36,0,0.1,0.4); addRambutan(D,0.32,0,0.5,0.1);
          scatterPieces(5,0,-1.3,-0.4,[&](V c,double r){addFruit(6,c,r*1.15,V(1,1.1,1),pearl,0,0,0,0);}); leaves(2); break;
  case 7: addRambutan(A,0.50,0,0.3,0.2); chunk(B,0.42,0); chunk(B+V(0.25*s,0.38,-0.2),0.30,0); addFruit(6,C,0.36,V(1,1.1,1),pearl,0,0,0,0); addRambutan(D,0.32,0,0.5,0.1);
          scatterPieces(9,0,-1.3,-0.4,[&](V c,double r){chunk(c,r*1.5,0);}); leaves(2); break;
  case 4: for(int i=0;i<5;i++) cube(A+V(rnd(-0.35,0.35),rnd(-0.35,0.35),rnd(-0.2,0.2)),0.26,0); addFruit(8,B,0.30,V(1,0.92,1),cherry,0.2,0,0.3,0); addFruit(8,B+V(0.3*s,0.35,-0.2),0.24,V(1,0.92,1),cherry,0.1,0,-0.2,0);
          addFruit(6,C,0.34,V(1,1,1),pearl,0,0,0,0); addFruit(17,D,0.36,V(1,0.8,0.9),toddy,0.3,0.4,0.2,0);
          scatterPieces(12,0,-1.3,-0.4,[&](V c,double r){cube(c,r*1.6,0);}); leaves(1); break;
  case 5: addFruit(18,A,0.56,V(1,0.95,1),husk,0.25,0,0.15,0); addFruit(17,B,0.46,V(1,0.78,0.9),toddy,0.2,0.5,0.3,0); addFruit(17,C,0.36,V(1,0.78,0.9),toddy,0.6,0.1,-0.3,0); addFruit(17,D,0.34,V(1,0.78,0.9),toddy,-0.3,0.8,0.2,0);
          scatterPieces(6,0,-1.3,-0.4,[&](V c,double r){addFruit(17,c,r*1.4,V(1,0.8,0.9),toddy,rnd(0,3),rnd(0,3),0,0);}); leaves(3); break;
  default: addFruit(19,A,0.52,V(1,0.62,1),wch,0.25,0,0.2,0); addFruit(20,B,0.44,V(1,0.66,1),wfl,0.3,0.2,-0.2,0); addFruit(19,C,0.36,V(1,0.62,1),wch,0.5,0.3,-0.3,0); addFruit(20,D,0.32,V(1,0.66,1),wfl,-0.2,0.4,0.3,0);
          scatterPieces(7,0,-1.3,-0.4,[&](V c,double r){addFruit(20,c,r*1.3,V(1,0.66,1),wfl,rnd(0,3),0,rnd(0,3),0);}); leaves(2); break; }
 droplets(24,0,-1.2,-0.2);
 // FRONT LAYER (kept clear of the label)
 crown(bottom+0.05,PW*1.18,PW*0.75,18,1,0.55);
 V fl=V(-(PW+0.55)*s,bottom+0.38,0.8), fr=V((PW+0.42)*s,bottom+0.12,1.0);
 switch(fam){
  case 1: addFruit(6,fl,0.32,V(1,1,1),pearl,0,0,0,1); addFruit(11,fr,0.30,V(1,0.97,1),tan,0.2,0.3,0,1); break;
  case 2: addFruit(6,fl,0.32,V(1,1.1,1),pearl,0,0,0,1); addFruit(5,fr,0.30,V(1,1.08,1),ruby,0.2,0.3,0.1,1); break;
  case 3: addRambutan(fl,0.29,1,0.2,0.3); addFruit(6,fr,0.28,V(1,1.1,1),pearl,0,0,0,1); break;
  case 7: addRambutan(fl,0.29,1,0.2,0.3); chunk(fr,0.30,1); chunk(fr+V(-0.42*s,-0.12,0.15),0.22,1); break;
  case 4: cube(fl,0.24,1); cube(fl+V(0.25*s,-0.25,0.2),0.2,1); addFruit(8,fr,0.22,V(1,0.92,1),cherry,0.2,0,0.3,1); cube(fr+V(-0.4*s,-0.1,0.1),0.18,1); break;
  case 5: addFruit(17,fl,0.32,V(1,0.78,0.9),toddy,0.3,0.4,0.2,1); addFruit(17,fr,0.27,V(1,0.78,0.9),toddy,-0.2,0.7,0.1,1); break;
  default: addFruit(20,fl,0.31,V(1,0.66,1),wfl,0.3,0.2,0.1,1); addFruit(19,fr,0.29,V(1,0.62,1),wch,0.2,0.4,0,1); break; }
 swoosh(V(-1.9*s,bottom-0.1,0.5),V(0,bottom-0.25,1.2),V(1.8*s,bottom+0.25,0.6),0.05,0.09,60,1);
 droplets(22,1,0.3,1.5);
}

// ---------------- vegetable / dairy / plant-based scenes ----------------
void buildExtra(int fam,int var){objs.clear(); rng.seed(31000+fam*173+var*41); double s=var?-1:1; double bottom=PCY-PH; LIQ=M_JUICE;
 Obj pk{PACK,M_PACK,V(0,PCY,0),V(PW*0.92,PH,PD),0.06,0,M3{},std::max(PW,PH)*1.5,2,0}; objs.push_back(pk);
 V green=srgb(0.28,0.62,0.16), kale=srgb(0.18,0.48,0.14), red=srgb(0.78,0.08,0.12), tom=srgb(0.88,0.12,0.06), milk=srgb(0.98,0.97,0.94), cocoa=srgb(0.42,0.22,0.10), corn=srgb(1.0,0.82,0.18), husk=srgb(0.42,0.70,0.22);
 switch(fam){
  case 21: JUICE=srgb(0.42,0.72,0.18); JOPAC=0.80; break;
  case 22: JUICE=srgb(0.78,0.10,0.16); JOPAC=0.82; break;
  case 23: JUICE=milk; JOPAC=0.90; break;
  case 24: JUICE=srgb(0.96,0.95,0.90); JOPAC=0.88; break;
  default: JUICE=srgb(1.0,0.86,0.28); JOPAC=0.84; break; }
 swoosh(V(-1.7*s,-1.2,-0.5),V(-0.2*s,1.9,-0.9),V(1.6*s,0.45,-0.6),0.07,0.17,70,0);
 swoosh(V(1.7*s,-0.4,-0.4),V(0.3*s,-0.1,-1.0),V(-1.2*s,1.6,-0.7),0.04,0.10,50,0);
 crown(bottom+0.05,PW*1.25,0.55,16,0,0.75);
 auto leaves=[&](int n){for(int i=0;i<n;i++){double a=-0.2+0.5*i; addLeaf(V(0.55*s*(i%2?-1:1),bottom+0.9+0.45*i,-1.3-0.1*i),rnd(1.1,1.5),rnd(0.18,0.24),rnd(0.12,0.3),1.25+rnd(-0.25,0.25),rnd(-0.3,0.3)+(i%2?M_PI:0),0.9+a*(i%2?-1:1),0);} };
 if(fam==21){ addFruit(4,V(-1.15*s,0.8,-1.1),0.62,V(1,0.9,1),srgb(0.78,0.12,0.10),0.15,0,0.2*s,0); addFruit(8,V(1.25*s,-0.85,-0.95),0.42,V(1,0.9,1),tom,0.25,0,-0.4*s,0); leaves(4); }
 else if(fam==22){ addFruit(8,V(-1.15*s,0.8,-1.1),0.58,V(1,0.9,1),tom,0.2,0,0.3,0); addFruit(2,V(1.3*s,1.15,-1.3),0.34,V(1,1.15,1),red,M_PI*0.9,0,0.4*s,0); for(int i=0;i<12;i++){V c(rnd(-1.8,1.8),rnd(-1.6,1.7),rnd(-1.2,-0.3)); if(std::fabs(c.x)<PW*0.9&&std::fabs(c.y-PCY)<PH)continue; addFruit(9,c,rnd(0.05,0.08),V(1,1.25,1),srgb(0.85,0.05,0.15),rnd(0,3),rnd(0,3),rnd(0,3),0);} leaves(2); }
 else if(fam==23||fam==24){ addBox(M_ICE,V(-1.3*s,-0.2,-0.6),V(0.17,0.17,0.17),0.04,0.5,0.7,0.2,0); addBox(M_MEAT,V(1.05*s,0.9,-0.5),V(0.22,0.06,0.14),0.03,0.7,0.4,0.9,0); if(fam==23) addFruit(4,V(1.25*s,-0.8,-0.9),0.28,V(1,0.9,1),cocoa,0.2,0,0.2,0); leaves(1); }
 else { addFruit(4,V(-1.15*s,0.85,-1.1),0.55,V(0.55,1.35,0.55),corn,0.2,0,0.15,0); addFruit(4,V(1.25*s,-0.8,-0.95),0.42,V(0.55,1.35,0.55),corn,0.4,0.2,-0.3*s,0); leaves(3); addFruit(8,V(1.35*s,1.15,-1.4),0.22,V(1,0.9,1),husk,0.3,0,0.2,0); }
 droplets(26,0,-1.2,-0.2);
 crown(bottom+0.05,PW*1.25,0.55,16,1,0.55);
 V fl=V(-(PW+0.75)*s,bottom+0.35,0.8), fr=V((PW+0.55)*s,bottom+0.1,1.0);
 if(fam==21){ addSlice(1,fl,0.36,0.06,srgb(0.78,0.12,0.10),1.0,0.3,0.5*s,1); addFruit(8,fr,0.26,V(1,0.9,1),tom,0.2,0,0.3,1); }
 else if(fam==22){ addFruit(8,fl,0.28,V(1,0.9,1),tom,0.2,0,-0.3*s,1); addFruit(2,fr,0.26,V(1,1.15,1),red,M_PI*0.85,0,0.3,1); }
 else if(fam==23||fam==24){ addBox(M_ICE,fl,V(0.16,0.16,0.16),0.04,0.6,0.5,0.35,1); addBox(M_MEAT,fr,V(0.18,0.045,0.11),0.03,-0.6,0.3,-0.4,1); }
 else { addFruit(4,fl,0.30,V(0.55,1.3,0.55),corn,0.3,0.2,0.1,1); addFruit(4,fr,0.24,V(0.55,1.3,0.55),corn,-0.2,0.5,0.2,1); }
 swoosh(V(-1.9*s,bottom-0.1,0.5),V(0,bottom-0.25,1.2),V(1.8*s,bottom+0.25,0.6),0.05,0.09,60,1);
 droplets(22,1,0.3,1.5);
}

int main(int argc,char**argv){
 if(argc<8){fprintf(stderr,"usage: renderer sku|variant mode(back|front|shadow) out.rgba W packAspect packHeightWorld packCenterY [family: 1-5 fruit juice | 11-17 canned fruit | 21-25 veg/dairy/plant]\n");return 1;}
 int sku=atoi(argv[1]); std::string mode=argv[2]; std::string out=argv[3]; W=H=atoi(argv[4]);
 double aspect=atof(argv[5]); double phw=atof(argv[6]); PCY=atof(argv[7]); PH=phw/2; PW=PH*aspect; PD=PW*0.8;
 int fam=argc>8?atoi(argv[8]):0; if(fam>=21) buildExtra(fam,sku); else if(fam>10) buildCanned(fam-10,sku); else if(fam>0) buildFruit(fam,sku); else buildScene(sku);
 int mask = mode=="back"?1:(mode=="front"?2:3);
 std::vector<float> img(W*H*4,0.f);
 std::atomic<int> row(0); int nt=std::max(1u,std::thread::hardware_concurrency());
 const int SS=3; // 2x2 supersampling
 auto worker=[&](){std::vector<int>L; int y; while((y=row++)<H){for(int x=0;x<W;x++){V acc(0,0,0);double aa=0;
   for(int sy=0;sy<SS;sy++)for(int sx=0;sx<SS;sx++){V ro,rd; camRay(x+(sx+0.5)/SS,y+(sy+0.5)/SS,ro,rd);
    if(mode=="shadow"){ // backdrop wall at z=-2.6, drop shadow of everything (incl. pack proxy) from key light
      double t=(ro.z+1.9)/(-rd.z); V p=ro+rd*t; V ld=nrm(V(-0.28,0.42,1.0)); std::vector<int>S; cull(p,ld,12,3,S,true); S.erase(std::remove_if(S.begin(),S.end(),[](int i){return objs[i].k==SPHERE||objs[i].k==CAPSULE;}),S.end());
      double res=1,tt=0.05; for(int i=0;i<64&&tt<9&&!S.empty();i++){double h=mapList(p+ld*tt,S).d; if(h<0.002){res=0;break;} res=std::min(res,3.5*h/tt); tt+=std::clamp(h,0.02,0.3);} 
      double a=(1-clamp01(res)); aa+=a*0.24; continue; }
    cull(ro,rd,30,mask,L,false); if(L.empty())continue; double t=0; int hit=-1; V p;
    for(int i=0;i<220&&t<25;i++){p=ro+rd*t; Hit h=mapList(p,L); if(h.d<0.0007*(1+t*0.1)){hit=h.id;break;} t+=h.d*0.9;}
    if(hit<0)continue; V c;double a; shade(p,rd,hit,L,mask,c,a); c=aces(c*1.05); acc=acc+c*a; aa+=a; }
   double n=SS*SS; float*px=&img[(y*W+x)*4];
   if(mode=="shadow"){px[0]=0.055f;px[1]=0.13f;px[2]=0.28f;px[3]=aa/n;} else { if(aa>0){V c=acc*(1.0/aa); px[0]=std::pow(c.x,1/2.2);px[1]=std::pow(c.y,1/2.2);px[2]=std::pow(c.z,1/2.2);} px[3]=aa/n; }
  }}};
 std::vector<std::thread> th; for(int i=0;i<nt;i++)th.emplace_back(worker); for(auto&t:th)t.join();
 std::vector<uint8_t> b(W*H*4); for(size_t i=0;i<b.size();i++){double v=img[i];b[i]=(uint8_t)std::lround(clamp01(v)*255);} 
 FILE*f=fopen(out.c_str(),"wb"); fwrite(b.data(),1,b.size(),f); fclose(f);
 fprintf(stderr,"sku %d %s done (%zu objects, %d threads)\n",sku,mode.c_str(),objs.size(),nt); return 0;}
