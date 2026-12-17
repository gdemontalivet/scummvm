/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/cabinboneworld.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
CabinLegMatrix local(const CabinLegPhysicalBone&b,const CabinLegPoint&s,const CabinLegPoint&p){
 const float x=b.rotation.x,y=b.rotation.y,z=b.rotation.z,w=b.rotation.w,xx=x*(x+x),yy=y*(y+y),zz=z*(z+z),xy=x*(y+y),xz=x*(z+z),yz=y*(z+z),wx=w*(x+x),wy=w*(y+y),wz=w*(z+z);
 CabinLegMatrix m;m.words[0]=(1-(zz+yy))*s.x;m.words[1]=(xy+wz)*s.x;m.words[2]=(xz-wy)*s.x;m.words[3]=s.x*0;
 m.words[4]=(xy-wz)*s.y;m.words[5]=(1-(zz+xx))*s.y;m.words[6]=(yz+wx)*s.y;m.words[7]=s.y*0;
 m.words[8]=(xz+wy)*s.z;m.words[9]=(yz-wx)*s.z;m.words[10]=(1-(yy+xx))*s.z;m.words[11]=s.z*0;
 m.words[12]=p.x;m.words[13]=p.y;m.words[14]=p.z;m.words[15]=1;return m;
}
CabinLegMatrix product4(const CabinLegMatrix&a,const CabinLegMatrix&b){CabinLegMatrix o;for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c){const float low=a.words[r*4]*b.words[c]+a.words[r*4+1]*b.words[4+c],high=a.words[r*4+3]*b.words[12+c]+a.words[r*4+2]*b.words[8+c];o.words[r*4+c]=high+low;}return o;}
}
CabinBoneWorldMode selectCabinBoneWorld7C92E0(std::uint32_t flags,std::uint32_t&actorFlags){
 if(flags&0x8000000)return kBoneWorldNone;
 if(flags&0x4000000)return kBoneWorld7C5650;
 if(!(flags&0x40))return kBoneWorld7C5100;
 actorFlags|=0x40;if(flags&0x100000)return kBoneWorld7C5100;
 return flags&0x4000?kBoneWorld7C5AA0:kBoneWorld7C6840;
}
bool updateCabinBoneWorld(CabinLegPhysicalModel&m,unsigned physical,CabinBoneWorldMode mode,const CabinLegPoint&actorScale,std::uint64_t epoch){
 if(!m.currentWorldBound||m.epoch!=epoch||physical>=m.bones.size())return false;
 if(mode==kBoneWorldNone)return true;
 auto&bone=m.bones[physical];if(bone.parent < -1||bone.parent>=int(m.bones.size()))return false;
 CabinLegMatrix parent=bone.parent<0?m.root:m.bones[bone.parent].world;
 CabinLegPoint scale=mode==kBoneWorld7C5650?CabinLegPoint(1,1,1,0):bone.scale,position=bone.position;
 if((mode==kBoneWorld7C5AA0||mode==kBoneWorld7C6840)&&bone.parent>=0){
  float lengths[3];for(unsigned row=0;row<3;++row){auto*p=parent.words+row*4;const float length=std::sqrt((p[3]*p[3]+p[2]*p[2])+(p[1]*p[1]+p[0]*p[0]));lengths[row]=length;if(!std::isfinite(length))return false;if(length>1.1920928955078125e-7f){const float k=1.f/length;for(unsigned c=0;c<4;++c)p[c]=p[c]*k;}}
  scale.x=(mode==kBoneWorld7C5AA0?actorScale.x:lengths[0])*bone.scale.x;scale.y=(mode==kBoneWorld7C5AA0?actorScale.y:lengths[1])*bone.scale.y;scale.z=(mode==kBoneWorld7C5AA0?actorScale.z:lengths[2])*bone.scale.z;
  position.x=lengths[0]*position.x;position.y=lengths[1]*position.y;position.z=lengths[2]*position.z;
 }
 const auto matrix=local(bone,scale,position);CabinLegMatrix next;
 if(mode==kBoneWorld7C5650){for(unsigned r=0;r<3;++r)for(unsigned c=0;c<4;++c)next.words[r*4+c]=(matrix.words[r*4]*parent.words[c]+matrix.words[r*4+1]*parent.words[4+c])+matrix.words[r*4+2]*parent.words[8+c];
  for(unsigned c=0;c<4;++c)next.words[12+c]=(position.x*parent.words[c]+position.y*parent.words[4+c])+(position.z*parent.words[8+c]+parent.words[12+c]);
 }else next=product4(matrix,parent);
 for(float f:next.words)if(!std::isfinite(f))return false;bone.world=next;return true;
}
} }
