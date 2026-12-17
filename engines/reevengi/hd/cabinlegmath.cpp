/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinlegmath.h"
#include <cmath>
#include <cstring>
namespace Reevengi { namespace HD {
static float negative(float f){std::uint32_t w;std::memcpy(&w,&f,4);w^=0x80000000u;std::memcpy(&f,&w,4);return f;}
static float clipCos(float f){f=f<1.0f?f:1.0f;return f>-1.0f?f:-1.0f;}
void cabinLegTriangle8F9820(float firstLength,float secondLength,
 const CabinLegPoint &d,bool reverse,CabinLegTriangle &out){
 const float distance2=(d.x*d.x+d.y*d.y)+d.z*d.z;
 const float distance=std::sqrt(distance2);
 if(distance>=firstLength+secondLength)out.flags|=2;
 const float first2=firstLength*firstLength,second2=secondLength*secondLength;
 const float a=clipCos(((first2+distance2)-second2)/((distance+distance)*firstLength));
 const float b=clipCos(((second2+first2)-distance2)/((secondLength+secondLength)*firstLength));
 const float sa=std::sqrt(1.0f-a*a),sb=std::sqrt(1.0f-b*b);
 CabinLegMatrix root,mid;root.words[0]=root.words[5]=a;root.words[1]=reverse?negative(sa):sa;root.words[4]=reverse?sa:negative(sa);root.words[10]=root.words[15]=1;
 mid.words[0]=mid.words[5]=negative(b);mid.words[1]=reverse?sb:negative(sb);mid.words[4]=reverse?negative(sb):sb;mid.words[10]=mid.words[15]=1;mid.words[12]=firstLength;
 out.first=root;out.second=mid;
}
static void origin(CabinLegMatrix &m,const CabinLegPoint &p){m.words[12]=p.x;m.words[13]=p.y;m.words[14]=p.z;m.words[15]=p.w;}
void cabinLegUpFrame7C3D10(CabinLegMatrix &m,const CabinLegPoint &f,const CabinLegPoint &u,const CabinLegPoint &p){
 float x=u.y*f.z-u.z*f.y,y=f.x*u.z-u.x*f.z,z=u.x*f.y-f.x*u.y;
 float l=(y*y+x*x)+z*z;
 if(1.1920928955078125e-7f<=l){
  l=std::sqrt(l);if(1.1920928955078125e-7f<=l){l=1.0f/l;y=y*l;z=z*l;x=x*l;}
  float fx=f.x,fy=f.y,fz=f.z;l=std::sqrt((fx*fx+fy*fy)+fz*fz);
  if(1.1920928955078125e-7f<=l){l=1.0f/l;fy=fy*l;fz=fz*l;fx=fx*l;}
  m.words[0]=fx;m.words[1]=fy;m.words[2]=fz;m.words[3]=0;
  m.words[4]=x;m.words[5]=y;m.words[6]=z;m.words[7]=0;
  m.words[8]=fy*z-fz*y;m.words[9]=fz*x-z*fx;m.words[10]=y*fx-fy*x;m.words[11]=0;
 }
 origin(m,p);
}
void cabinLegAxisFrame7C3B60(CabinLegMatrix &m,const CabinLegPoint &f,const CabinLegPoint &u,const CabinLegPoint &p){
 float x=u.z*f.y-u.y*f.z,y=u.x*f.z-f.x*u.z,z=f.x*u.y-u.x*f.y;
 float l=(y*y+x*x)+z*z;
 if(1.1920928955078125e-7f<=l){
  l=std::sqrt(l);if(1.1920928955078125e-7f<=l){l=1.0f/l;y=y*l;z=z*l;x=x*l;}
  float fx=f.x,fy=f.y,fz=f.z;l=std::sqrt((fx*fx+fy*fy)+fz*fz);
  if(1.1920928955078125e-7f<=l){l=1.0f/l;fy=fy*l;fz=fz*l;fx=fx*l;}
  m.words[0]=fx;m.words[1]=fy;m.words[2]=fz;m.words[3]=0;
  m.words[4]=fz*y-fy*z;m.words[5]=z*fx-fz*x;m.words[6]=fy*x-y*fx;m.words[7]=0;
  m.words[8]=x;m.words[9]=y;m.words[10]=z;m.words[11]=0;
 }
 origin(m,p);
}
} }
namespace Reevengi { namespace HD {
bool cabinLegLimitNoHistory8FFA30(CabinLegMatrix &m,const CabinLegMatrix &r,
 float minimum,float maximum,CabinLegPackedXYOwner *owner,bool &changed){
 if(!owner)return false;
 const float x=(r.words[1]*m.words[1]+r.words[0]*m.words[0])+r.words[2]*m.words[2];
 const float y=(r.words[5]*m.words[1]+r.words[4]*m.words[0])+r.words[6]*m.words[2];
 const float z=(r.words[9]*m.words[1]+r.words[8]*m.words[0])+r.words[10]*m.words[2];
 const float length=std::sqrt(x*x+y*y),inverse=1.0f/length;
 const float nx=x*inverse,ny=inverse*y;
 float t[4];if(!owner->packedXY(minimum*0.01745329238474369f,maximum*0.01745329238474369f,t))return false;
 const float sinMin=t[0],cosMin=t[1],sinMax=t[2],cosMax=t[3];
 const float dot=cosMin*cosMax+sinMin*sinMax;
 float middleCos,middleSin;
 if(dot>0.9998999834060669f){
  // Source LAHF/TEST44/JP returns for ordered UNEQUAL limits here.
  // Equal limits retain the fixed direction and may clamp.
  if(!(minimum==maximum)){changed=false;return true;}
  middleCos=cosMin;middleSin=sinMin;
 }else if(dot < -0.9998999834060669f){middleCos=sinMax;middleSin=negative(cosMax);}
 else{
  middleCos=cosMin+cosMax;middleSin=sinMin+sinMax;
  const float k=1.0f/std::sqrt(middleCos*middleCos+middleSin*middleSin);
  middleSin=k*middleSin;middleCos=k*middleCos;
  if(!(cosMin*sinMax-sinMin*cosMax>0)){middleCos=negative(middleCos);middleSin=negative(middleSin);}
 }
 const float boundary=cosMin*middleCos+sinMin*middleSin;
 const float projected=nx*middleCos+ny*middleSin;
 if(!(boundary>projected)){changed=false;return true;}
 float cx=cosMin,sy=sinMin;
 if(!(nx*cosMin+ny*sinMin>nx*cosMax+ny*sinMax)){cx=cosMax;sy=sinMax;}
 const float norm=std::sqrt(sy*sy+cx*cx);
 if(1.1920928955078125e-7f<=norm){const float inv=1.0f/norm;sy=sy*inv;cx=cx*inv;}
 const float sx=cx*length,scaledY=sy*length,scaledZ=0.0f*length+z;
 const CabinLegPoint forward((r.words[4]*scaledY+r.words[0]*sx)+r.words[8]*scaledZ,
  (r.words[5]*scaledY+r.words[1]*sx)+r.words[9]*scaledZ,
  (r.words[6]*scaledY+r.words[2]*sx)+r.words[10]*scaledZ,0);
 const CabinLegPoint up(m.words[8],m.words[9],m.words[10],m.words[11]),p(m.words[12],m.words[13],m.words[14],m.words[15]);
 cabinLegUpFrame7C3D10(m,forward,up,p);changed=true;return true;
}
} }
namespace Reevengi { namespace HD {
void cabinLegJointFrame7C4210(CabinLegMatrix &m,const CabinLegPoint &f,const CabinLegPoint &u,const CabinLegPoint &p){
 float x=u.z*f.y-u.y*f.z,y=u.x*f.z-f.x*u.z,z=f.x*u.y-u.x*f.y;
 float l=(y*y+x*x)+z*z;
 if(1.1920928955078125e-7f<=l){
  l=std::sqrt(l);if(1.1920928955078125e-7f<=l){l=1.0f/l;y=y*l;z=z*l;x=x*l;}
  float fx=f.x,fy=f.y,fz=f.z;l=std::sqrt((fx*fx+fy*fy)+fz*fz);
  if(1.1920928955078125e-7f<=l){l=1.0f/l;fy=fy*l;fz=fz*l;fx=fx*l;}
  m.words[0]=fz*y-fy*z;m.words[1]=z*fx-fz*x;m.words[2]=fy*x-y*fx;m.words[3]=0;
  m.words[4]=x;m.words[5]=y;m.words[6]=z;m.words[7]=0;
  m.words[8]=fx;m.words[9]=fy;m.words[10]=fz;m.words[11]=0;
 }
 origin(m,p);
}
static CabinLegMatrix pairedProduct(const CabinLegMatrix &a,const CabinLegMatrix &b){
 CabinLegMatrix out;
 for(unsigned row=0;row<4;++row)for(unsigned col=0;col<4;++col){
  const float low=a.words[row*4]*b.words[col]+a.words[row*4+1]*b.words[4+col];
  const float high=a.words[row*4+3]*b.words[12+col]+a.words[row*4+2]*b.words[8+col];
  out.words[row*4+col]=high+low;
 }
 return out;
}
bool cabinLegThreeJoint8F9820(CabinLegThreeJoint &state,const CabinLegPoint &delta,
 const CabinLegMatrix &frame,CabinLegPackedXYOwner *owner){
 if(state.behaviorMode!=0||state.jointLimitMode!=1)return false;
 if(state.limitsEnabled&&!owner)return false;
 CabinLegThreeJoint s=state;CabinLegTriangle triangle;triangle.flags=s.flags;
 cabinLegTriangle8F9820(s.firstLength,s.secondLength,delta,s.reverseSecond,triangle);
 s.flags=triangle.flags;s.firstRelative=triangle.first;s.secondRelative=triangle.second;
 s.firstWorld=pairedProduct(s.firstRelative,frame);
 if(!s.limitsEnabled){s.secondWorld=pairedProduct(s.secondRelative,s.firstWorld);state=s;return true;}
 if(!cabinLegLimitNoHistory8FFA30(s.firstWorld,s.firstOriginal,s.firstMinimum,s.firstMaximum,owner,s.firstLimitChanged))return false;
 s.secondWorld=pairedProduct(s.secondRelative,s.firstWorld);
 float minimum=s.secondMinimum,maximum=s.secondMaximum;
 if(!s.reverseSecond){if(0<=maximum)maximum=0;}
 else if(minimum<=0)minimum=0;
 if(s.firstLimitChanged||s.effectorLimitChanged){
  const float x=(delta.x+s.firstWorld.words[12])-s.secondWorld.words[12];
  const float y=(s.firstWorld.words[13]+delta.y)-s.secondWorld.words[13];
  const float z=(s.firstWorld.words[14]+delta.z)-s.secondWorld.words[14];
  const float inverse=1.0f/std::sqrt((y*y+x*x)+z*z);
  const CabinLegPoint axis(s.firstWorld.words[8],s.firstWorld.words[9],s.firstWorld.words[10],s.firstWorld.words[11]);
  const CabinLegPoint target(inverse*x,inverse*y,inverse*z,0);
  // Original multiplies each already-scaled axis term in this order.
  const float dot=(axis.y*target.y+axis.x*target.x)+axis.z*target.z;
  if(0.9999998807907104f<=std::fabs(dot)){state=s;return true;}
  const CabinLegPoint p(s.secondWorld.words[12],s.secondWorld.words[13],s.secondWorld.words[14],s.secondWorld.words[15]);
  cabinLegJointFrame7C4210(s.secondWorld,axis,target,p);
 }
 if(!cabinLegLimitNoHistory8FFA30(s.secondWorld,s.firstWorld,minimum,maximum,owner,s.secondLimitChanged))return false;
 state=s;return true;
}
} }
