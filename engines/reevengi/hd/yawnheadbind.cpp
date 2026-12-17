/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawnheadbind.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool sourceYawnHeadMatrixYaw(const Math::Matrix4 &world,float &yaw) {
 const float x=world(0,2),pole=world(1,2),z=world(2,2);
 if(!std::isfinite(pole))return false;
 float result=0;
 if(pole>-1.f && pole<1.f) {
  if(!std::isfinite(x) || !std::isfinite(z))return false;
  //6C41F0 rounds FPATAN(-matrix20,matrix28) before negating its result.
  const float angle=float(std::atan2(double(-x),double(z)));
  result=-angle;
 }
 yaw=result;return true;
}
static float headRelativeYaw(float parent,float current) {
 // Actual656FD0(parent,current,PI): one wrap and bounded signed delta.
 const float pi=3.1415927410125732f,twoPi=6.2831854820251465f;
 float delta=current-parent;
 if(delta<0)delta+=twoPi;
 if(delta<pi)return MIN(delta,pi);
 delta-=twoPi;return MAX(delta,-pi);
}
bool bindYawnHead(YawnDamageState &damage,YawnFrontState &front,uint head,YawnHeadBindHost &host) {
 if(head>48 || damage.headBone>48)return false;
 auto next=front;
 if(!head) {
  float yaw=0;if(!host.headBindPhysicalHeading(yaw) || !std::isfinite(yaw))return false;
  for(uint id=16;id<49;++id)next.angles[id]=0;
  next.heading=yaw;
 } else {
  if(damage.headBone<head) {
   for(uint id=damage.headBone;id<=head;++id) {
    YawnHeadBindNode node;bool present=false;
    if(!host.headBindNode(byte(id),node,present))return false;
    if(!present)continue;
    float current=0,parent=0;
    if(!sourceYawnHeadMatrixYaw(node.world,current))return false;
    if(node.parentPresent) {
     if(!sourceYawnHeadMatrixYaw(node.parentWorld,parent))return false;
    } else if(!host.headBindPhysicalHeading(parent) || !std::isfinite(parent))return false;
    next.angles[id]=headRelativeYaw(parent,current);
   }
  }
  // Source re-reads the selected map/node/parent even after capturing it above.
  YawnHeadBindNode node;bool present=false;
  if(!host.headBindNode(byte(head),node,present))return false;
  if(present && node.parentPresent) {
   const auto point=node.world.getPosition(),parent=node.parentWorld.getPosition();
   const float x=parent.x()-point.x(),z=parent.z()-point.z();
   if(!std::isfinite(x) || !std::isfinite(z))return false;
   const float yaw=float(std::atan2(double(x),double(z)));
   if(!std::isnan(yaw))next.heading=yaw;
  }
 }
 front=next;damage.headBone=head;return true;
}
} }
