/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/beeflight.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool flightParameters(float scale,float accelerationFactor,float maximumFactor,float step,float &acceleration,float &maximum){
 if(!std::isfinite(scale) || scale<=0 || !std::isfinite(accelerationFactor) || accelerationFactor<=0 || !std::isfinite(maximumFactor) || maximumFactor<0 || !std::isfinite(step) || step<0)return false;
 acceleration=scale*accelerationFactor;maximum=scale*maximumFactor;
 return std::isfinite(acceleration) && acceleration>0 && std::isfinite(maximum);
}
bool advanceBeeFlightSteering(BeeFlightSteeringState &state,float angle,float scale,float accelerationFactor,float maximumFactor,float step){
 float a,m;if(!std::isfinite(state.turnRate) || !std::isfinite(state.yaw) || !std::isfinite(angle) || !flightParameters(scale,accelerationFactor,maximumFactor,step,a,m))return false;
 auto next=state;next.yawRequested=false;const float old=state.turnRate;float speed;
 if(angle>0){
  if(old>m)speed=old-(a+a)*step;
  else if(old<0)speed=step*a+old;
  else {
   const float t=old/a;const float forward=old*t;const float square=t*t;const float half=a*.5f;const float stopping=forward-square*half;
   if(angle<=stopping)a=a*-2.f;
   speed=a*step+old;if(speed>m)speed=m;
   next.yaw=(speed+old)*step*.5f+state.yaw;next.yawRequested=true;
  }
 }else {
  m=-m;
  if(old<m)speed=(a+a)*step+old;
  else if(old>0)speed=old-step*a;
  else {
   const float t=-(old/a);float stopping=a*.5f;stopping=stopping*t;stopping=stopping+old;stopping=stopping*t;
   if(stopping<=angle)a=a+a;else a=-a;
   speed=a*step+old;if(speed<m)speed=m;
   next.yaw=(speed+old)*step*.5f+state.yaw;next.yawRequested=true;
  }
 }
 if(!std::isfinite(speed) || !std::isfinite(next.yaw))return false;next.turnRate=speed;state=next;return true;
}
bool advanceBeeFlightHeight(BeeFlightHeightState &state,float height,float target,float scale,float accelerationFactor,float maximumFactor,float step){
 float a,m;if(!std::isfinite(state.velocity) || !std::isfinite(state.previousVelocity) || !std::isfinite(height) || !std::isfinite(target) || !flightParameters(scale,accelerationFactor,maximumFactor,step,a,m))return false;
 auto next=state;const float old=state.velocity;next.previousVelocity=old;float speed;
 if(target>height){
  if(old>m)speed=old-(a+a)*step;
  else if(old<0)speed=step*a+old;
  else {
   const float t=old/a;const float forward=old*t;const float square=t*t;const float half=a*.5f;float stopping=forward-square*half;stopping=stopping+height;
   if(target<=stopping)a=a*-2.f;
   speed=a*step+old;if(speed>m)speed=m;
  }
 }else {
  m=-m;
  if(old<m)speed=(a+a)*step+old;
  else if(old>0)speed=old-step*a;
  else {
   const float t=-(old/a);float stopping=a*.5f;stopping=stopping*t;stopping=stopping+old;stopping=stopping*t;stopping=stopping+height;
   if(stopping<=target)a=a+a;else a=-a;
   speed=a*step+old;if(speed<m)speed=m;
  }
 }
 if(!std::isfinite(speed))return false;next.velocity=speed;state=next;return true;
}
bool synchronizeBeeFlightMotion(float frame0,float frame1,float rate,BeeFlightMotionOwner &owner){
 if(!std::isfinite(frame0) || !std::isfinite(frame1) || !std::isfinite(rate) || fabsf(frame0)>1000000000000.f || fabsf(frame1)>1000000000000.f)return false;
 const uint first=uint(uint64(int64(frame0))),second=uint(uint64(int64(frame1)));
 const float weighted=fabsf(rate)*974.0282592773438f;const uint weight=uint(weighted<255.f ? weighted:255.f);
 const auto request=[&](BeeFlightMotionOperation operation,uint a=0,uint b=0,uint c=0,uint d=0,uint e=0,uint f=0){BeeFlightMotionRequest r;r.operation=operation;r.a=a;r.b=b;r.c=c;r.d=d;r.e=e;r.f=f;return owner.request(r);};
 uint motion;if(!owner.currentMotion(0,motion))return false;
 if(motion!=3){if(!request(kBeeFlightAuxiliary,14,1,0) || !request(kBeeFlightPrimary,3,first,1,second))return false;}
 if(rate<=0){
  if(!owner.currentMotion(1,motion))return false;
  if(motion!=4)return request(kBeeFlightAuxiliary,14,1,0) && request(kBeeFlightBlend,3,4,first,1,second,weight);
 }
 if(rate>=0){
  if(!owner.currentMotion(1,motion))return false;
  if(motion!=5)return request(kBeeFlightAuxiliary,14,1,0) && request(kBeeFlightBlend,3,5,first,1,second,weight);
 }
 return request(kBeeFlightWeight,weight) && request(kBeeFlightSecondaryComplete) && request(kBeeFlightPrimaryComplete);
}
} }
