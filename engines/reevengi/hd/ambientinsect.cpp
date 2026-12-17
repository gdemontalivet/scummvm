/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/ambientinsect.h"
#include <cmath>
namespace Reevengi { namespace HD {
static float mul(float a,float b){volatile float v=a*b;return v;}
static AmbientPoint add(const AmbientPoint&a,const AmbientPoint&b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
static AmbientPoint sub(const AmbientPoint&a,const AmbientPoint&b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
static AmbientPoint scale(const AmbientPoint&a,float v){return {mul(a.x,v),mul(a.y,v),mul(a.z,v)};}
static float dot(const AmbientPoint&a,const AmbientPoint&b){return (mul(a.x,b.x)+mul(a.y,b.y))+mul(a.z,b.z);}
static float length(const AmbientPoint&a){return std::sqrt(dot(a,a));}
static AmbientPoint normalized(const AmbientPoint&a){const float l=length(a);return l>=1.1920928955078125e-7f?scale(a,1.f/l):a;}
float ambientNormalizeHeading(float value){
 float result=value-mul(float(int(mul(value,.15915493667125702f))),6.2831854820251465f);
 if(value<0)result+=6.2831854820251465f;
 if(result>3.1415927410125732f)result-=6.2831854820251465f;
 return result;
}
static float packedSine(float value){
 const float scaled=mul(value,.31830987334251404f),base=std::floor(scaled),fraction=scaled-base;
 int whole=int(base);if(fraction>.5f||(fraction==.5f&&(whole&1)))++whole;
 const float count=float(whole);float reduced=value-mul(count,3.140625f);
 reduced-=mul(count,.0009675025939941406f);reduced-=mul(count,1.5099067240953445e-7f);
 const float precise=reduced-mul(count,5.126688136514179e-12f),square=mul(reduced,reduced);
 float result=mul(2.6079999315697933e-6f,square)-.0001981069945031777f;
 result=mul(result,square)+.008333074860274792f;result=mul(result,square)-.16666658222675323f;
 result=mul(mul(result,square),precise)+precise;return(whole&1)?-result:result;
}
void ambientPackedSinCos(float angle,float &sine,float &cosine){
 if(std::fabs(angle)<.0001220703125f){sine=angle;cosine=1.f-mul(mul(angle,angle),.5f);}
 else{sine=packedSine(angle);cosine=packedSine(std::fabs(angle)+1.5707963705062866f);}
}
void ambientTurn(AmbientControl&s,const AmbientQuaternion&q){
 const float zz=q.z+q.z,yy=q.y+q.y,xx=q.x+q.x;
 const float wx=mul(q.w,xx),x2=mul(q.x,xx),xz=mul(q.x,zz),wy=mul(q.w,yy),xy=mul(q.x,yy),wz=mul(q.w,zz);
 const float m00=1.f-(mul(q.z,zz)+mul(q.y,yy)),m01=xy-wz,m02=xz+wy;
 const float m10=xy+wz,m11=1.f-(mul(q.z,zz)+x2),m12=mul(q.y,zz)-wx;
 const float m20=xz-wy,m21=mul(q.y,zz)+wx,m22=1.f-(mul(q.y,yy)+x2);
 const auto rotate=[&](const AmbientPoint&v){return AmbientPoint{
  (mul(m01,v.y)+mul(m00,v.x))+mul(m02,v.z),
  (mul(m11,v.y)+mul(m10,v.x))+mul(m12,v.z),
  (mul(m21,v.y)+mul(m20,v.x))+mul(m22,v.z)};};
 s.forward=normalized(rotate(s.forward));s.up=normalized(rotate(s.up));s.right=normalized(rotate(s.right));
 const auto c=s.orientation;
 AmbientQuaternion n;
 n.w=((mul(q.w,c.w)-mul(c.x,q.x))-mul(q.y,c.y))-mul(q.z,c.z);
 n.x=((mul(c.x,q.w)+mul(q.x,c.w))+mul(c.z,q.y))-mul(q.z,c.y);
 n.y=((mul(c.y,q.w)+mul(q.y,c.w))+mul(q.z,c.x))-mul(c.z,q.x);
 n.z=((mul(c.z,q.w)+mul(q.z,c.w))+mul(c.y,q.x))-mul(q.y,c.x);
 const float inv=1.f/std::sqrt((mul(n.y,n.y)+mul(n.x,n.x))+(mul(n.z,n.z)+mul(n.w,n.w)));
 n.x=mul(n.x,inv);n.y=mul(n.y,inv);n.z=mul(n.z,inv);n.w=mul(n.w,inv);s.orientation=n;
}
static AmbientQuaternion fromTo(const AmbientPoint &from,const AmbientPoint &to){
 const float d=dot(from,to);
 if(d>=-.9990000128746033f){
  float w=std::sqrt((d+d)+2.f),inv=1.f/w;w=mul(w,.5f);
  return {mul(mul(from.y,to.z)-mul(from.z,to.y),inv),
          mul(mul(from.z,to.x)-mul(from.x,to.z),inv),
          mul(mul(from.x,to.y)-mul(from.y,to.x),inv),w};
 }
 AmbientPoint axis{1,0,0};
 if(std::fabs(from.x)>=.009999999776482582f){axis={0,0,1};if(std::fabs(from.y)<.009999999776482582f)axis={0,1,0};}
 AmbientPoint cross{mul(from.y,axis.z)-mul(from.z,axis.y),mul(from.z,axis.x)-mul(from.x,axis.z),mul(from.x,axis.y)-mul(from.y,axis.x)};
 const float inv=1.f/std::sqrt((mul(cross.y,cross.y)+mul(cross.x,cross.x))+mul(cross.z,cross.z));
 return {mul(cross.x,inv),mul(cross.y,inv),mul(cross.z,inv),-4.371138828673793e-8f};
}
bool ambientAlignNormal(AmbientControl&s,const AmbientPoint&before,const AmbientPoint&after){
 if(!(double(std::fabs(dot(after,before)))<.99))return false;
 const auto bisector=normalized(add(after,before));
 if(!(dot(bisector,bisector)>=1.0000001111620804e-6f))return false;
 const float xy=mul(s.forward.x,bisector.x)+mul(s.forward.y,bisector.y),d=mul(s.forward.z,bisector.z)+xy;
 AmbientPoint reflected{
  s.forward.x-mul(d+d,bisector.x),
  s.forward.y-mul(d+d,bisector.y),
  s.forward.z-mul((mul(bisector.z+bisector.z,s.forward.z)+xy)+xy,bisector.z)};
 reflected=normalized(reflected);
 const AmbientPoint cross{
  mul(after.y,reflected.z)-mul(reflected.y,after.z),
  mul(after.z,reflected.x)-mul(after.x,reflected.z),
  mul(reflected.y,after.x)-mul(after.y,reflected.x)};
 // Literal second cross order from68F4F0, not an inferred 'look rotation'.
 AmbientPoint desired{
  mul(after.z,cross.y)-mul(after.y,cross.z),
  mul(after.x,cross.z)-mul(after.z,cross.x),
  mul(after.y,cross.x)-mul(after.x,cross.y)};
 desired=normalized(desired);
 ambientTurn(s,fromTo(s.up,after));ambientTurn(s,fromTo(s.forward,desired));return true;
}
void ambientConstraintMatrix(const AmbientControl&s,float out[16]){
 const auto q=s.orientation;const float zz=q.z+q.z,yy=q.y+q.y,xx=q.x+q.x;
 const float x2=mul(q.x,xx),wx=mul(q.w,xx);
 out[0]=1.f-(mul(q.z,zz)+mul(q.y,yy));out[1]=mul(q.x,yy)+mul(q.w,zz);out[2]=mul(q.x,zz)-mul(q.w,yy);out[3]=0;
 out[4]=mul(q.x,yy)-mul(q.w,zz);out[5]=1.f-(mul(q.z,zz)+x2);out[6]=mul(q.y,zz)+wx;out[7]=0;
 out[8]=mul(q.x,zz)+mul(q.w,yy);out[9]=mul(q.y,zz)-wx;out[10]=1.f-(mul(q.y,yy)+x2);out[11]=0;
 out[12]=out[13]=out[14]=0;out[15]=1;
}
bool initializeAmbientContact(AmbientControl&s,AmbientControlHost&h){
 //6903C0 zero-Euler r11a actors: source Euler-expanded vector=(0,100,0).
 // Other Euler initializations are intentionally outside this staged binding.
 AmbientPoint point=s.position,normal=s.contactNormal;bool hit=false;
 if(!h.segment(1,add(s.position,{0,100,0}),sub(s.position,{0,100,0}),point,normal,hit))return false;
 if(hit){s.position=point;s.contactNormal=normal;}s.primary=s.phase=0;return true;
}
bool advanceAmbientContact(AmbientControl&s,float units,AmbientControlHost&h){
 const float amount=mul(s.speed,.10000000149011612f);
 const AmbientPoint movement{mul(mul(amount,s.forward.x),units),mul(mul(amount,s.forward.y),units),mul(mul(amount,s.forward.z),units)};
 if(s.freeSurface){s.position=add(s.position,movement);return true;}
 const auto above=add(s.position,scale(s.up,5.f)),below=sub(s.position,scale(s.up,5.f));
 const auto aboveMoved=add(above,movement),belowMoved=add(below,movement);
 AmbientPoint point=s.position,normal=s.contactNormal;bool hit=false;
 if(!h.segment(2,above,aboveMoved,point,normal,hit))return false;
 if(!hit&&!h.segment(2,aboveMoved,belowMoved,point,normal,hit))return false;
 if(!hit&&!h.segment(2,belowMoved,below,point,normal,hit))return false;
 if(hit){if(!ambientAlignNormal(s,s.contactNormal,normal))point=add(s.position,movement);}
 else{
  const auto v=scale(s.up,.7071067690849304f);const AmbientQuaternion q{v.x,v.y,v.z,.7071067690849304f};
  ambientTurn(s,q);ambientTurn(s,q);point=s.position;normal=s.contactNormal;
 }
 s.position=point;s.contactNormal=normal;return true;
}
static float randomScaled(AmbientControlHost&h,float scale,float base){return mul(float(h.randomWord()),scale)+base;}
static void homeTurn(AmbientControl&s,AmbientControlHost&h){
 float angle=mul(float(h.randomWord()%5+3),.09817477315664291f);
 const auto step=scale(s.right,5.f),a=sub(s.home,sub(s.position,step)),b=sub(s.home,add(s.position,step));
 if((mul(a.y,a.y)+mul(a.x,a.x))+mul(a.z,a.z)<(mul(b.y,b.y)+mul(b.x,b.x))+mul(b.z,b.z))angle=-angle;
 float sine,cosine;ambientPackedSinCos(mul(angle,.5f),sine,cosine);
 const auto axis=scale(s.up,sine);ambientTurn(s,{axis.x,axis.y,axis.z,cosine});
}
static void wanderTurn(AmbientControl&s,AmbientControlHost&h,float distanceSquared){
 if(distanceSquared>=25.f)homeTurn(s,h);
 else{float sine,cosine;ambientPackedSinCos(mul(float(h.randomWord()%63+1),.006135923322290182f),sine,cosine);const auto v=scale(s.up,sine);ambientTurn(s,{v.x,v.y,v.z,cosine});}
 s.turnWait=randomScaled(h,2.3283064365386963e-9f,10.f);
}
bool advanceAmbientModel(AmbientControl&s,float units,AmbientControlHost&h){
 if(!std::isfinite(units)||units<0||s.primary>1)return false;
 if(s.primary==0){
  switch(s.phase){
  case 0:s.speed=randomScaled(h,3.725290298461914e-9f,10);s.wait=randomScaled(h,7.450580596923828e-9f,10);s.turnWait=randomScaled(h,1.862645149230957e-9f,2);s.phase=1;[[fallthrough]];
  case 1:s.wait-=units;if(s.wait<=0)s.phase=2;if(!advanceAmbientContact(s,units,h))return false;break;
  case 2:s.wait=randomScaled(h,7.450580596923828e-9f,20);s.phase=3;break;
  case 3:s.wait-=units;if(s.wait<=0)s.phase=0;break;
  default:break;
  }
  const auto d=sub(s.home,s.position);const float dist=(mul(d.y,d.y)+mul(d.x,d.x))+mul(d.z,d.z);
  s.turnWait-=units;if(s.turnWait<=0)wanderTurn(s,h,dist);
  if(s.fleeWait<=0){bool present=false;uint32_t action=0;if(!h.playerAction(present,action))return false;
   if(present&&action==6&&dist<2500.f)s.fleeWait=mul(float(h.randomWord()),3.4788172342814505e-9f);
  }else{s.fleeWait-=units;if(s.fleeWait<=0){s.primary=1;s.phase=0;}}
 }else{
  switch(s.phase){
  case 0:s.fleeDuration=randomScaled(h,3.725290298461914e-9f,40);s.phase=1;[[fallthrough]];
  case 1:s.speed=randomScaled(h,2.0872903405688703e-9f,40);s.wait=randomScaled(h,7.653397915419191e-9f,10);s.turnWait=randomScaled(h,2.0872903405688703e-9f,10);s.phase=2;[[fallthrough]];
  case 2:s.wait-=units;if(s.wait<=0)s.phase=3;if(!advanceAmbientContact(s,units,h))return false;break;
  case 3:s.wait=randomScaled(h,1.862645149230957e-9f,2);s.phase=4;[[fallthrough]];
  case 4:s.wait-=units;if(s.wait<=0)s.phase=1;break;
  default:break;
  }
  const auto d=sub(s.home,s.position);const float dist=(mul(d.y,d.y)+mul(d.x,d.x))+mul(d.z,d.z);
  s.turnWait-=units;if(s.turnWait<=0)wanderTurn(s,h,dist);
  s.fleeDuration-=units;if(s.fleeDuration<=0){s.primary=s.phase=0;}
 }
 return true;
}
} }
