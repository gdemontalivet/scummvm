/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "playerpushanchor.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
float mul(float a,float b){volatile float v=a*b;return v;}
float add(float a,float b){volatile float v=a+b;return v;}
float sub(float a,float b){volatile float v=a-b;return v;}
float lateral(float current,float center,float radius,float units){
 if(fabsf(sub(current,center))<=1.100000023841858f)return center;
 if(add(sub(center,radius),30)<=current){if(sub(add(center,radius),30)<current)return sub(current,units);return current;}
 return add(units,current);
}
bool update(PlayerPushState&s,uint32 stage,uint32 room,float units,PlayerPushAnchorHost&h){
 PlayerPushAnchorTarget *target=nullptr;
 if(!h.resolvePushTarget(s.category,s.identity,target))return false;
 if(!target)return true;
 float firstYaw=0,secondYaw=0,sy=0,cy=0;
 if(!h.pushTargetYaw(*target,firstYaw))return false;const bool odd=originalMovableYawQuadrant(firstYaw)&1;
 const float xRadius=odd?target->box.halfZ:target->box.halfX,zRadius=odd?target->box.halfX:target->box.halfZ;
 if(!h.pushTargetYaw(*target,secondYaw)||!h.pushTargetSinCos(secondYaw,sy,cy))return false;
 float offsetX=target->box.center.x();if(stage==2&&room==15)offsetX=sub(offsetX,4);
 const float x=add(add(mul(target->box.center.z(),sy),mul(cy,offsetX)),target->position.x());
 const float z=add(sub(mul(target->box.center.z(),cy),mul(sy,offsetX)),target->position.z());
 auto proposed=s.position;
 if(s.direction==1||s.direction==3)proposed.z()=lateral(s.position.z(),z,zRadius,units);
 else if(s.direction==2||s.direction==4)proposed.x()=lateral(s.position.x(),x,xRadius,units);
 if(stage==2&&(room==15||room==2)){
  const float dz=sub(proposed.z(),s.position.z()),dx=sub(proposed.x(),s.position.x());
  if(add(mul(dz,dz),mul(dx,dx))<=1.1920928955078125e-7f)return true;
  if(!h.beginPushAnchorFilter())return false;
  bool blocked=false;
  if(!h.pushAnchorSphere(proposed,blocked)){h.endPushAnchorFilter();return false;}
  bool ready=true;
  if(!blocked){s.position.x()=proposed.x();s.position.z()=proposed.z();}
  else ready=h.pushAnchorBlocked(s);
  return h.endPushAnchorFilter()&&ready;
 }
 s.position.x()=proposed.x();s.position.z()=proposed.z();return true;
}
}
bool anchorOriginalPlayerPush(PlayerPushState&s,uint32 stage,uint32 room,float units,PlayerPushAnchorHost&h){
 if(s.refused)return false;
 if(update(s,stage,room,units,h))return true;s.refused=true;return false;
}
} }
