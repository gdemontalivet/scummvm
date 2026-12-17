/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinlegapply.h"
#include <cmath>
#include <cstring>
namespace Reevengi { namespace HD { namespace {
float flip(float f){std::uint32_t b;std::memcpy(&b,&f,4);b^=0x80000000u;std::memcpy(&f,&b,4);return f;}
CabinLegMatrix product(const CabinLegMatrix &a,const CabinLegMatrix &b){CabinLegMatrix o;for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c){const float lo=a.words[r*4]*b.words[c]+a.words[r*4+1]*b.words[4+c],hi=a.words[r*4+3]*b.words[12+c]+a.words[r*4+2]*b.words[8+c];o.words[r*4+c]=hi+lo;}return o;}
bool normalized(const CabinLegMatrix &m,CabinLegMatrix &out){out=m;for(unsigned r=0;r<3;++r){const float*p=m.words+r*4;const float length=std::sqrt((p[3]*p[3]+p[2]*p[2])+(p[0]*p[0]+p[1]*p[1]));if(!(length>1.1920928955078125e-7f)||!std::isfinite(length))return false;const float inv=1.0f/length;for(unsigned c=0;c<4;++c)out.words[r*4+c]=p[c]*inv;}return true;}
CabinLegMatrix inverseRigid(const CabinLegMatrix&m){CabinLegMatrix o;for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)o.words[r*4+c]=m.words[c*4+r];for(unsigned c=0;c<3;++c)o.words[12+c]=flip((m.words[12]*m.words[c*4]+m.words[13]*m.words[c*4+1])+m.words[14]*m.words[c*4+2]);o.words[15]=1;return o;}
// Source7C43C0: fitUp2,fitDir1. Unlike7C3D10, the normal owns rowZ.
void fitFrame(CabinLegMatrix &out,const CabinLegPoint &normal,const CabinLegPoint &forward,const CabinLegPoint &origin){
 float x=forward.y*normal.z-forward.z*normal.y,y=normal.x*forward.z-forward.x*normal.z,z=forward.x*normal.y-normal.x*forward.y;
 const float length2=(y*y+x*x)+z*z;
 if(length2>=1.1920928955078125e-7f){const float inv=1.f/std::sqrt(length2);x=x*inv;y=y*inv;z=z*inv;
  const float k=1.f/std::sqrt((normal.x*normal.x+normal.y*normal.y)+normal.z*normal.z);
  const float nx=normal.x*k,ny=normal.y*k,nz=normal.z*k;
  out.words[0]=x;out.words[1]=y;out.words[2]=z;out.words[3]=0;
  out.words[4]=ny*z-nz*y;out.words[5]=nz*x-nx*z;out.words[6]=nx*y-ny*x;out.words[7]=0;
  out.words[8]=nx;out.words[9]=ny;out.words[10]=nz;out.words[11]=0;
 }
 out.words[12]=origin.x;out.words[13]=origin.y;out.words[14]=origin.z;out.words[15]=origin.w;
}
CabinLegPoint quaternion(const CabinLegMatrix &m){
 CabinLegPoint q;float *v[]={&q.x,&q.y,&q.z};const float trace=(m.words[0]+m.words[5])+m.words[10];
 if(trace>0){const float s=std::sqrt(trace+1),k=.5f/s;q.w=s*.5f;q.x=(m.words[6]-m.words[9])*k;q.y=(m.words[8]-m.words[2])*k;q.z=(m.words[1]-m.words[4])*k;}
 else{unsigned a=m.words[0]<m.words[5]?1:0;if(m.words[a*5]<=m.words[10]&&m.words[10]!=m.words[a*5])a=2;const unsigned b=(a+1)%3,c=(b+1)%3;const float s=std::sqrt(((m.words[a*5]-m.words[b*5])-m.words[c*5])+1),k=.5f/s;
  *v[a]=s*.5f;q.w=(m.words[b*4+c]-m.words[c*4+b])*k;*v[b]=(m.words[b*4+a]+m.words[a*4+b])*k;*v[c]=(m.words[c*4+a]+m.words[a*4+c])*k;
 }return q;
}
void rotation(CabinLegMatrix &m,const CabinLegPoint&q){
 const float y2=q.y*2,z2=q.z*2,wx2=(q.w*q.x)*2,xx2=(q.x*q.x)*2;
 m.words[0]=1-(q.z*z2+q.y*y2);m.words[1]=q.x*y2+q.w*z2;m.words[2]=q.x*z2-q.w*y2;m.words[3]=0;
 m.words[4]=q.x*y2-q.w*z2;m.words[5]=1-(q.z*z2+xx2);m.words[6]=q.y*z2+wx2;m.words[7]=0;
 m.words[8]=q.x*z2+q.w*y2;m.words[9]=q.y*z2-wx2;m.words[10]=1-(q.y*y2+xx2);m.words[11]=0;
}
bool blendRegistered(const CabinLegPhysicalModel&model,const CabinLegGatheredJoint(&g)[3],const CabinLegCommittedJoint(&records)[3],unsigned node,float weight,CabinLegMatrix&out){
 const auto&bone=model.bones[g[node].physical];
 if(bone.parent < -1||bone.parent>=int(model.bones.size()))return false;
 const auto&parent=bone.parent<0?model.root:model.bones[bone.parent].world;CabinLegMatrix pn,bn;
 if(!normalized(parent,pn)||!normalized(bone.world,bn))return false;
 const auto inverse=inverseRigid(pn);auto current=product(bn,inverse);const auto target=product(records[node].world,inverse);
 const float distance2=(current.words[12]*current.words[12]+current.words[13]*current.words[13])+current.words[14]*current.words[14];
 if(node&&distance2>1.1920928955078125e-7f){const float k=1.f/std::sqrt(distance2);for(unsigned c=0;c<3;++c)current.words[12+c]=(current.words[12+c]*k)*g[node-1].length;}
 const auto a=quaternion(current),b=quaternion(target);
 float dot=(b.y*a.y+b.x*a.x)+(b.z*a.z+b.w*a.w),sign=1;
 if(dot<0){dot=flip(dot);sign=-1;}
 float from=1-weight,to=weight;
 // Original imported UCRT float acos/sin operations. The native host's
 // float libm owns these imports; internal blend/frame reductions stay f32.
 if(dot<.99999988079071044921875f){const float angle=std::acos(dot),inverseSine=1.f/std::sin(angle);from=std::sin(from*angle)*inverseSine;to=std::sin(to*angle)*inverseSine;}
 from=from*sign;const CabinLegPoint q(a.x*from+b.x*to,a.y*from+b.y*to,a.z*from+b.z*to,a.w*from+b.w*to);
 CabinLegMatrix local=current;rotation(local,q);
 for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)out.words[r*4+c]=(local.words[r*4+1]*pn.words[4+c]+local.words[r*4]*pn.words[c])+local.words[r*4+2]*pn.words[8+c];
 for(unsigned c=0;c<4;++c)out.words[12+c]=(pn.words[c]*current.words[12]+pn.words[4+c]*current.words[13])+(pn.words[8+c]*current.words[14]+pn.words[12+c]);
 for(float f:out.words)if(!std::isfinite(f))return false;
 return true;
}
bool fitFoot(CabinLegMatrix &world,CabinLegRegisteredProfile &p){
 if(p.fitDirection!=1||p.fitUp!=2||!std::isfinite(p.heelHeightB44)||!std::isfinite(p.rootScale340)||!std::isfinite(p.groundDistanceB70))return false;
 CabinLegMatrix basis=world;
 // This source quaternion prefix reduces X,Y,W,Z sequentially. The later
 // scale-aware relative-frame normalization uses a different paired sum.
 for(unsigned row=0;row<3;++row){const auto*v=world.words+row*4;const float length=std::sqrt(((v[0]*v[0]+v[1]*v[1])+v[3]*v[3])+v[2]*v[2]);if(!(length>1.1920928955078125e-7f)||!std::isfinite(length))return false;const float k=1.f/length;for(unsigned c=0;c<4;++c)basis.words[row*4+c]=v[c]*k;}
 const auto old=quaternion(basis);
 const CabinLegPoint forward(world.words[4],world.words[5],world.words[6],world.words[7]),origin(world.words[12],world.words[13],world.words[14],world.words[15]);
 fitFrame(basis,p.groundNormalB60,forward,origin);CabinLegPoint q=quaternion(basis);
 const float height=p.rootScale340*p.heelHeightB44;
 if(height<=.1f){if(!(p.solverFlagsC4&1))q=old;}
 else{const float distance=height<=p.groundDistanceB70?height:p.groundDistanceB70;const float w=(height-distance)/height;
  const bool opposite=((q.y*old.y+q.x*old.x)+(q.z*old.z+q.w*old.w))<0;
  const float x=((opposite?flip(q.x):q.x)-old.x)*w+old.x,y=((opposite?flip(q.y):q.y)-old.y)*w+old.y,z=((opposite?flip(q.z):q.z)-old.z)*w+old.z,t=((opposite?flip(q.w):q.w)-old.w)*w+old.w;
  const float square=opposite?(z*z+t*t)+(y*y+x*x):(y*y+x*x)+(z*z+t*t),k=1.f/std::sqrt(square);
  q=CabinLegPoint(k*x,k*y,k*z,k*t);p.solverFlagsC4|=8;
 }
 rotation(world,q);return true;
}
} bool applyCabinLegRegistered8F3E50(CabinLegPhysicalModel &model,
 const CabinLegGatheredJoint (&g)[3],const CabinLegCommittedJoint (&records)[3],
 CabinLegRegisteredProfile &p,unsigned node,std::uint64_t epoch,bool &applied){
 if(!p.definitionBound||p.jointCount!=3||node>=3||!std::isfinite(p.weight))return false;
 if(p.weight<=1.1920928955078125e-7f||!p.solverEnabled||!p.nodeEnabled||g[0].selector==g[1].selector||g[0].selector==g[2].selector||g[1].selector==g[2].selector){applied=false;return true;}
 if(p.weight>1||!p.useScale||p.direction>5||p.forceOrientation||p.limitCoordinate!=0)return false;
 if(!model.currentWorldBound||model.epoch!=epoch)return false;
 for(unsigned k=0;k<3;++k)if(!g[k].gathered||g[k].epoch!=epoch||g[k].physical>=model.bones.size()||g[k].last!=(k==2))return false;
 const CabinLegGatheredJoint&r=g[node];CabinLegPhysicalBone &bone=model.bones[r.physical];CabinLegMatrix next;
 if(node<2){if(p.weight==1)next=records[node].world;else if(!blendRegistered(model,g,records,node,p.weight,next))return false;const float scale[]={r.scale.x,r.scale.y,r.scale.z};const unsigned lengthAxis=p.direction%3;
  for(unsigned row=0;row<3;++row){const float factor=(row==lengthAxis?r.lengthScale:1.0f)*scale[row];for(unsigned c=0;c<4;++c)next.words[row*4+c]=factor*next.words[row*4+c];}
 }else{
  if(bone.parent < -1||bone.parent>=int(model.bones.size()))return false;
  const CabinLegMatrix &parent=bone.parent<0?model.root:model.bones[bone.parent].world;CabinLegMatrix pn,bn,current=bone.world;auto profile=p;
  if(p.fit&&(p.solverFlagsC4&4)&&!fitFoot(current,profile))return false;
  if(!normalized(parent,pn)||!normalized(current,bn))return false;
  CabinLegMatrix local=product(bn,inverseRigid(pn));
  const float distance2=(local.words[12]*local.words[12]+local.words[13]*local.words[13])+local.words[14]*local.words[14];
  if(1.1920928955078125e-7f<distance2){const float inv=1.0f/std::sqrt(distance2);for(unsigned c=0;c<3;++c)local.words[12+c]=(local.words[12+c]*inv)*g[node-1].length;}
  const float scale[]={r.scale.x,r.scale.y,r.scale.z};for(unsigned row=0;row<3;++row)for(unsigned c=0;c<4;++c)local.words[row*4+c]=scale[row]*local.words[row*4+c];
  next=product(local,pn);p=profile;
 }
 bone.world=next;applied=true;return true;
} } }
