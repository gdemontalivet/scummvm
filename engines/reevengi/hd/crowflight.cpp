/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/crowflight.h"
#include "common/util.h"
#include <cmath>
namespace Reevengi { namespace HD {
static float product(float a,float b){volatile float result=a*b;return result;}
static float heading(float value){
 const float twoPi=6.2831854820251465f;
 float result=value-product(float(int(product(value,.15915493667125702f))),twoPi);
 if(value<0)result+=twoPi;if(result>3.1415927410125732f)result-=twoPi;return result;
}
static bool valid(const CrowFlight &s,float units){return units>=0 && units<=3 && fabsf(s.speed)<10000 && fabsf(s.vertical)<10000 && fabsf(s.turn)<1000 && s.speedScale>0 && s.speedScale<100;}
static bool point(const Math::Vector3d &p){return fabsf(p.x())<100000 && fabsf(p.y())<100000 && fabsf(p.z())<100000;}
bool initializeCrowFlight(uint token,const byte random[5],CrowFlight &state){
 if(!token || token>255 || !random)return false;
 CrowFlight next;
 // 581900: token arithmetic is unsigned before the signed float conversion.
 next.targetOffset=Math::Vector3d(float(int((token/3)%3)-1)*20,float(int(token%3)-1)*20+150,float(int((token/9)%3)-1)*20);
 next.speedScale=product(float((random[0]&15)+92),.009999999776482582f);
 next.attackCooldown=random[1]%17+90;next.perchCooldown=random[2]%90+210;
 next.routeTimer=random[3]%60+150;next.flapTimer=random[4];state=next;return true;
}
bool advanceCrowTimers(CrowFlight &state,float units){
 if(!valid(state,units) || !(state.attackCooldown>=0 && state.attackCooldown<1e7f && state.perchCooldown>=0 && state.perchCooldown<1e7f && state.contactCooldown>=0 && state.contactCooldown<1e7f))return false;
 state.attackCooldown=MAX(0.f,state.attackCooldown-units);state.perchCooldown=MAX(0.f,state.perchCooldown-units);state.contactCooldown=MAX(0.f,state.contactCooldown-units);return true;
}
float crowMotionPlayback(uint flags){return flags&0x40 ? -1.f:1.f;}
uint64 crowVisibleParts(uint variant){return variant==1 || variant==2 ? uint64(1)|(uint64(1)<<variant):0;}
bool advanceCrowVertical(CrowFlight &state,Math::Vector3d &position,float targetHeight,float acceleration,float maximumSpeed,float units){
 if(!valid(state,units) || !point(position) || !(fabsf(targetHeight)<100000 && acceleration>0 && acceleration<1000 && maximumSpeed>=0 && maximumSpeed<10000))return false;
 if(!units)return true;
 const float distance=targetHeight-position.y(),previous=state.vertical;
 const float gain=product(state.speedScale,acceleration),limit=product(state.speedScale,maximumSpeed);
 float velocity=previous;
 if(distance>0){
  if(previous>limit)velocity=previous-product(product(acceleration+acceleration,state.speedScale),units);
  else if(previous<0)velocity=product(units,gain)+previous;
  else {
   const float time=previous/gain;
   const float stopping=product(previous,time)-product(product(time,time),product(gain,.5f));
   const float delta=distance<=stopping ? product(gain,-2):gain;
   velocity=product(delta,units)+previous;velocity=MIN(velocity,limit);
  }
 }else{
  if(previous < -limit)velocity=product(product(acceleration+acceleration,state.speedScale),units)+previous;
  else if(previous>0)velocity=previous-product(units,gain);
  else {
   const float time=-(previous/gain);
   const float stopping=product(product(product(gain,.5f),time)+previous,time);
   const float delta=stopping<=distance ? product(acceleration+acceleration,state.speedScale):-gain;
   velocity=product(delta,units)+previous;velocity=MAX(velocity,-limit);
  }
 }
 position.y()+=product(product(velocity+previous,units),.5f);state.vertical=velocity;return true;
}
bool advanceCrowSpeed(CrowFlight &state,Math::Vector3d &position,float pitch,float yaw,float acceleration,float targetSpeed,float units){
 if(!valid(state,units) || !point(position) || !(fabsf(pitch)<1000000 && fabsf(yaw)<1000000 && acceleration>0 && acceleration<1000 && targetSpeed>=0 && targetSpeed<10000))return false;
 if(!units)return true;
 const float previous=state.speed,target=product(state.speedScale,targetSpeed),gain=product(state.speedScale,acceleration);
 float speed=previous;if(target>previous)speed=MIN(product(units,gain)+previous,target);else if(previous>target)speed=MAX(previous-product(units,gain),target);
 const float distance=product(product(speed+previous,units),.5f),cp=cosf(pitch);
 position.x()+=product(product(sinf(yaw),cp),distance);position.y()+=product(-sinf(pitch),distance);position.z()+=product(product(cosf(yaw),cp),distance);
 state.speed=speed;return true;
}
bool advanceCrowTurn(CrowFlight &state,float &yaw,float difference,float acceleration,float maximumRate,float units){
 if(!valid(state,units) || !(fabsf(yaw)<1000000 && fabsf(difference)<1000000 && acceleration>0 && acceleration<1000 && maximumRate>0 && maximumRate<3.1415928f))return false;
 if(!units || fabsf(difference)<.01745329238474369f)return true;
 const float previous=state.turn;float rate=previous;difference=heading(difference);
 if(difference>0){
  if(rate<0)rate+=product(units,acceleration);
  else if(rate<=maximumRate){
   float delta=acceleration;
   if(difference<=1.5707963705062866f){const float time=rate/acceleration;const float stopping=product(rate,time)-product(product(time,time),product(acceleration,.5f));if(difference<stopping)delta=product(acceleration,-2);}
   rate+=product(units,delta);rate=MIN(rate,maximumRate);
  }else rate-=product(units,acceleration);
 }else{
  if(rate>0)rate-=product(units,acceleration);
  else if(rate < -maximumRate)rate+=product(units,acceleration);
  else{
   float delta=-acceleration;
   if(difference>=-1.5707963705062866f){const float time=-(rate/acceleration);const float stopping=product(product(product(acceleration,.5f),time)+rate,time);if(difference>stopping)delta=acceleration+acceleration;}
   rate+=product(units,delta);rate=MAX(rate,-maximumRate);
  }
 }
 yaw=heading(yaw+product(product(rate+previous,units),.5f));state.turn=heading(rate);return true;
}
bool advanceCrowLift(CrowLift &state,CrowFlight &flight,uint token,float units,bool complete,byte timerRandom,byte flightRandom,CrowLiftStep &step){
 if(!valid(flight,units) || !token || token>255 || state.phase>4 || !(state.delay>=0 && state.delay<1000))return false;
 CrowLiftStep result;if(!units || state.phase==4){step=result;return true;}
 CrowLift next=state;CrowFlight movement=flight;
 result.randomDraws=1;movement.contactCooldown=timerRandom%15+30;
 if(next.phase<2){
  if(!next.phase){next.delay=token*token%17+1;next.phase=1;}
  result.advancePrevious=true;next.delay-=units;
  if(next.delay<=0){next.delay=0;next.phase=2;result.requestFlap=!next.flown;}
 }else{
  result.part=1;result.motion=next.phase==2 ? 5:16;result.flags=0x10;result.blendFrames=3;
  if(complete){
   if(next.phase==2)next.phase=3;
   else{
    result.randomDraws=2;movement.speed=8;movement.vertical=product(float(flightRandom&7),.1f)+.4f;
    next.phase=4;next.flown=true;result.startedFlight=true;
   }
  }
 }
 state=next;flight=movement;step=result;return true;
}
bool advanceCrowGalleryFlight(CrowFlightControl &control,CrowFlight &flight,Math::Vector3d &position,float &yaw,const Math::Vector3d &target,float pitch,const Math::Vector3d &collision,float units,CrowFlightStep &step){
 if(!valid(flight,units) || !point(position) || !point(target) || !point(collision) || !(fabsf(yaw)<1000000 && fabsf(pitch)<1000000 && control.recovery>=0 && control.recovery<1000))return false;
 CrowFlightStep result;if(!units){step=result;return true;}
 auto next=control;auto movement=flight;auto where=position;float turn=yaw;
 if(!next.entered){next.recovery=0;next.entered=true;}
 const float dx=target.x()-where.x(),dz=target.z()-where.z();
 const float distance=product(dx,dx)+product(dz,dz);
 const float difference=heading(atan2f(dx,dz)-turn),angle=fabsf(difference);
 if(!next.recovery){
  if(angle<1.5707963705062866f && !advanceCrowTurn(movement,turn,difference,.006544984877109528f,.05235987901687622f,units))return false;
 }else if(!advanceCrowTurn(movement,turn,difference,.013089969754219055f,.15707963705062866f,units))return false;
 if(!advanceCrowVertical(movement,where,target.y(),.8f,7,units) || !advanceCrowSpeed(movement,where,pitch,turn,.4f,10,units))return false;
 if(!next.recovery){
  const float blocked=product(collision.y(),collision.y())+product(collision.x(),collision.x())+product(collision.z(),collision.z());
  if((distance>22500 || blocked>1.1920928955078125e-7f) && angle>.7853981852531433f)next.recovery=15;
 }else{
  if(angle<.1745329350233078f)next.recovery=0;
  next.recovery=MAX(0.f,next.recovery-units);result.playback=1.2999999523162842f;
 }
 control=next;flight=movement;position=where;yaw=turn;step=result;return true;
}
} }
