/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinchildsweeps.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool testCabinChildBoneSweeps(const CabinChildBoneSweeps &s,bool &hit,uint &testedSegments){
 if(!s.currentAndPreviousPosesBound || !std::isfinite(s.targetHeight1118) ||
  !std::isfinite(s.targetRadius1114) || !std::isfinite(s.sourceRadius))return false;
 SourceContactCapsule target;target.start=s.targetPosition;target.end=s.targetPosition;
 volatile float height=s.targetPosition.y()+s.targetHeight1118;
 volatile float radius=s.sourceRadius+s.targetRadius1114;
 target.end.y()=height;target.radius=radius;
 const Math::Vector3d *from[6]={&s.previousA,&s.currentA,&s.previousB,&s.currentB,&s.previousA,&s.currentA};
 const Math::Vector3d *to[6]={&s.currentA,&s.previousB,&s.currentB,&s.previousA,&s.previousB,&s.currentB};
 uint tested=0;
 for(uint i=0;i<6;++i){
  SourceContactCapsule bone;bone.start=*from[i];bone.end=*to[i];bone.radius=0;
  bool contact=false;if(!sourceCapsulePairContact(target,bone,contact))return false;
  ++tested;if(contact){hit=true;testedSegments=tested;return true;}
 }
 hit=false;testedSegments=tested;return true;
}
} }
