/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinleggather.h"
#include <cmath>
#include <cstring>
namespace Reevengi { namespace HD {
namespace {
const float epsilon=1.1920928955078125e-7f;
float flip(float f){std::uint32_t b;std::memcpy(&b,&f,4);b^=0x80000000u;std::memcpy(&f,&b,4);return f;}
CabinLegMatrix product(const CabinLegMatrix &a,const CabinLegMatrix &b){CabinLegMatrix out;for(unsigned row=0;row<4;++row)for(unsigned col=0;col<4;++col){const float low=a.words[row*4]*b.words[col]+a.words[row*4+1]*b.words[4+col],high=a.words[row*4+3]*b.words[12+col]+a.words[row*4+2]*b.words[8+col];out.words[row*4+col]=high+low;}return out;}
CabinLegMatrix offsetProduct(const CabinLegMatrix &a,const CabinLegMatrix &b){return product(a,b);}
float norm4(const float *p){return std::sqrt(((p[0]*p[0]+p[1]*p[1])+p[3]*p[3])+p[2]*p[2]);}
CabinLegMatrix normalize(const CabinLegMatrix &m,CabinLegPoint &scale){CabinLegMatrix n=m;float *s[]={&scale.x,&scale.y,&scale.z};for(unsigned row=0;row<3;++row){const float *v=m.words+row*4;const float length=norm4(v);*s[row]=length;if(epsilon<=length){const float inv=1.0f/length;for(unsigned col=0;col<4;++col)n.words[row*4+col]=n.words[row*4+col]*inv;}}scale.w=0;return n;}
CabinLegMatrix inverseRigid(const CabinLegMatrix &m){CabinLegMatrix n;for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)n.words[r*4+c]=m.words[c*4+r];for(unsigned c=0;c<3;++c)n.words[12+c]=flip((m.words[13]*m.words[c*4+1]+m.words[12]*m.words[c*4])+m.words[14]*m.words[c*4+2]);n.words[15]=1;return n;}
CabinLegMatrix local(const CabinLegPhysicalBone &b,const CabinLegPoint &sc,const CabinLegPoint &p){
 const float x=b.rotation.x,y=b.rotation.y,z=b.rotation.z,w=b.rotation.w;
 const float xx=x*(x+x),yy=y*(y+y),zz=z*(z+z),xy=x*(y+y),xz=x*(z+z),yz=y*(z+z),wx=w*(x+x),wy=w*(y+y),wz=w*(z+z);
 CabinLegMatrix m;m.words[0]=sc.x*(1-(zz+yy));m.words[1]=sc.x*(xy+wz);m.words[2]=sc.x*(xz-wy);m.words[3]=sc.x*0;
 m.words[4]=sc.y*(xy-wz);m.words[5]=sc.y*(1-(zz+xx));m.words[6]=sc.y*(yz+wx);m.words[7]=sc.y*0;
 m.words[8]=sc.z*(xz+wy);m.words[9]=sc.z*(yz-wx);m.words[10]=sc.z*(1-(yy+xx));m.words[11]=sc.z*0;
 m.words[12]=p.x;m.words[13]=p.y;m.words[14]=p.z;m.words[15]=1;return m;
}
}
bool gatherCabinLegScale900A10(CabinLegPhysicalModel &model,CabinLegGatheredJoint (&records)[3],std::uint64_t epoch,CabinLegGatherFailure *failure){
 const auto refuse=[failure](CabinLegGatherFailure reason){if(failure)*failure=reason;return false;};
 if(!model.currentWorldBound)return refuse(kCabinLegGatherUnboundWorld);
 if(model.epoch!=epoch)return refuse(kCabinLegGatherStaleEpoch);
 unsigned physical[3];for(unsigned k=0;k<3;++k){if(records[k].selector>255)return refuse(kCabinLegGatherSelector);physical[k]=model.animationMap[records[k].selector];if(physical[k]==0xff||physical[k]>=model.bones.size())return refuse(kCabinLegGatherPhysical);}
 CabinLegPhysicalModel m=model;CabinLegGatheredJoint j[3]={records[0],records[1],records[2]};
 for(unsigned k=0;k<3;++k){CabinLegPhysicalBone &bone=m.bones[physical[k]];j[k].last=k==2;j[k].physical=physical[k];j[k].gathered=true;j[k].epoch=epoch;
  if(k){if(bone.parent < -1 || bone.parent>=int(m.bones.size()))return refuse(kCabinLegGatherParent);const CabinLegMatrix &parent=bone.parent<0?m.root:m.bones[bone.parent].world;CabinLegPoint inherited;const CabinLegMatrix normalized=normalize(parent,inherited);const CabinLegPoint scale(bone.parent<0?inherited.x:bone.scale.x*inherited.x,bone.parent<0?inherited.y:bone.scale.y*inherited.y,bone.parent<0?inherited.z:bone.scale.z*inherited.z,0);const CabinLegPoint position(bone.position.x*inherited.x,bone.position.y*inherited.y,bone.position.z*inherited.z,1);bone.world=product(local(bone,scale,position),normalized);}
  for(unsigned row=0;row<3;++row){const float length=norm4(bone.world.words+row*4);if(!(length>epsilon)||!std::isfinite(length))return refuse(kCabinLegGatherUnsupportedScale);}
  const float *w=bone.world.words;CabinLegPoint forward(flip(w[4]),flip(w[5]),flip(w[6]),0),up(w[8],w[9],w[10],0);CabinLegPoint origin(w[12],w[13],w[14],1);
  j[k].directionScale=std::sqrt((forward.y*forward.y+forward.x*forward.x)+forward.z*forward.z);
  const CabinLegMatrix normalized=normalize(bone.world,j[k].scale);
  if(k){const float *prev=j[k-1].frame.words;const float dot=((w[13]-prev[13])*prev[1]+(w[12]-prev[12])*prev[0])+(w[14]-prev[14])*prev[2];origin.x=prev[0]*dot+prev[12];origin.y=prev[1]*dot+prev[13];origin.z=prev[2]*dot+prev[14];}
  cabinLegAxisFrame7C3B60(j[k].frame,forward,up,origin);j[k].offset=offsetProduct(normalized,inverseRigid(j[k].frame));
 }
 for(unsigned k=0;k<2;++k){const float *a=j[k].frame.words,*b=j[k+1].frame.words;const float x=b[12]-a[12],y=b[13]-a[13],z=b[14]-a[14],w=b[15]-a[15];j[k].length=(std::sqrt((x*x+y*y)+(z*z+w*w))+j[k].lengthOffset)*j[k].lengthScale;if(!(j[k].length>epsilon)||!std::isfinite(j[k].length))return refuse(kCabinLegGatherSegment);}
 j[2].length=0;model=m;for(unsigned k=0;k<3;++k)records[k]=j[k];if(failure)*failure=kCabinLegGatherOk;return true;
}
} }
