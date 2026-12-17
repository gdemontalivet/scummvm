/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/bee.h"
#include "engines/reevengi/hd/beeflight.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool finitePoint(const Math::Vector3d &p){return std::isfinite(p.x()) && std::isfinite(p.y()) && std::isfinite(p.z());}
static bool validBee(const BeeState &s){
 const float values[]={s.frameStep,s.timer1684,s.timer1688,s.verticalPrevious,s.forwardPrevious,s.verticalVelocity,s.forwardVelocity,s.previousTurnRate,s.turnRate,s.speedScale,s.f16b0,s.heightOffset,s.primaryFrame1018,s.secondaryFrame1048,s.w13e0};
 for(float x:values)if(!std::isfinite(x))return false;
 return s.frameStep>=0 && finitePoint(s.position) && finitePoint(s.angles) && finitePoint(s.scale) && finitePoint(s.targetOffset) && finitePoint(s.target) && finitePoint(s.initialPosition);
}
bool beeCall(BeeState &s,BeeOwner &owner,BeeOperation operation,uint32 a,uint32 b,uint32 c,uint32 d,uint32 e,uint32 f){BeeCall call;call.operation=operation;call.a=a;call.b=b;call.c=c;call.d=d;call.e=e;call.f=f;BeeReply reply;return owner.call(s,call,reply);}
void setBeeAction(BeeState &s,uint32 primary,uint32 action,uint32 phase,uint32 subphase){s.primary=primary;s.action=action;s.phase=phase;s.subphase=subphase;}
bool beeReadAngles(BeeState &s,BeeOwner &owner,Math::Vector3d &angles){BeeCall call;call.operation=kBeeReadAngles;BeeReply reply;if(!owner.call(s,call,reply) || !finitePoint(reply.p))return false;angles=reply.p;return true;}
bool beeSetYaw(BeeState &s,BeeOwner &owner,float yaw){if(!std::isfinite(yaw))return false;BeeCall call;call.operation=kBeeSetYaw;call.x=yaw;BeeReply reply;if(!owner.call(s,call,reply))return false;s.angles.y()=yaw;return true;}
static bool queryBits(BeeState &s,BeeOwner &owner,uint32 bits,bool set){if(!beeCall(s,owner,set ? kBeeQuerySet:kBeeQueryClear,bits))return false;s.queryFlags=set ? s.queryFlags|bits:s.queryFlags&bits;return true;}
bool beeSteer(BeeState &s,BeeOwner &owner,float angle,float acceleration,float maximum){
 BeeFlightSteeringState next;next.turnRate=s.turnRate;
 if(!advanceBeeFlightSteering(next,angle,s.speedScale,acceleration,maximum,s.frameStep))return false;
 s.turnRate=next.turnRate;
 if(next.yawRequested){Math::Vector3d angles;if(!beeReadAngles(s,owner,angles) || !beeSetYaw(s,owner,next.yaw+angles.y()))return false;}
 return true;
}
bool beeHeight(BeeState &s,float target,float acceleration,float maximum){BeeFlightHeightState v;v.previousVelocity=s.verticalPrevious;v.velocity=s.verticalVelocity;if(!advanceBeeFlightHeight(v,s.position.y(),target,s.speedScale,acceleration,maximum,s.frameStep))return false;s.verticalPrevious=v.previousVelocity;s.verticalVelocity=v.velocity;return true;}
class BeeMotionAdapter:public BeeFlightMotionOwner {
 BeeState &_s;BeeOwner &_owner;
 public:BeeMotionAdapter(BeeState &s,BeeOwner &o):_s(s),_owner(o){}
 bool currentMotion(uint slot,uint &motion)override{BeeCall call;call.operation=kBeeMotionId;call.a=slot;BeeReply reply;if(!_owner.call(_s,call,reply))return false;motion=reply.a;return true;}
 bool request(const BeeFlightMotionRequest &r)override{
  BeeOperation operation;
  switch(r.operation){case kBeeFlightAuxiliary:operation=kBeeAssignAuxiliary;break;case kBeeFlightPrimary:operation=kBeeAssignPrimary;break;case kBeeFlightBlend:operation=kBeeAssignBlend;break;case kBeeFlightWeight:operation=kBeeBlendWeight;_s.blendWeight100c=byte(r.a);break;case kBeeFlightSecondaryComplete:operation=kBeeSecondaryFinished;break;case kBeeFlightPrimaryComplete:operation=kBeePrimaryFinished;break;default:return false;}
  return beeCall(_s,_owner,operation,r.a,r.b,r.c,r.d,r.e,r.f);
 }
};
bool beeFlightMotion(BeeState &s,BeeOwner &owner){BeeMotionAdapter adapter(s,owner);return synchronizeBeeFlightMotion(s.primaryFrame1018,s.secondaryFrame1048,s.turnRate,adapter);}
static bool sinCos(BeeState &s,BeeOwner &owner,float yaw,float &sine,float &cosine){BeeCall call;call.operation=kBeeSinCos;call.x=yaw;BeeReply reply;if(!owner.call(s,call,reply) || !std::isfinite(reply.x) || !std::isfinite(reply.y))return false;sine=reply.x;cosine=reply.y;return true;}
bool beeIntegrateFlight(BeeState &s,BeeOwner &owner){
 Math::Vector3d angles;float sine,cosine;if(!beeReadAngles(s,owner,angles) || !sinCos(s,owner,angles.y(),sine,cosine))return false;
 const float vertical=(s.verticalVelocity+s.verticalPrevious)*s.frameStep*.5f;
 const float forward=(s.forwardPrevious+s.forwardVelocity)*s.frameStep*.5f;
 // Preserve source zero-products and left-to-right sums, including world-up.
 s.position.x()=sine*forward+0.f*vertical+s.position.x();
 s.position.y()=forward*0.f+1.f*vertical+s.position.y();
 s.position.z()=cosine*forward+0.f*vertical+s.position.z();
 return finitePoint(s.position);
}
static bool resource(BeeState &s,BeeOwner &o,BeeOperation operation,const char *path,uint a=0){BeeCall call;call.operation=operation;call.text=path;call.a=a;BeeReply reply;return o.call(s,call,reply);}
bool beeContactNotification(BeeState &state,BeeOwner &owner){
 BeeState s=state;
 if(s.flags15a8&1){
  BeeCall call;call.operation=kBeeQueryTest;call.a=1;BeeReply reply;if(!owner.call(s,call,reply))return false;
  if(reply.a){
   if(s.primary==1 && s.action==1)setBeeAction(s,1,0,0,0);
   if(s.primary==1 && s.action==6)setBeeAction(s,1,5,0,0);
   if(s.w1494!=0xffffffff && !beeCall(s,owner,kBeeReleaseEffect,0x1490))return false;
   s.flags1444&=~1U;
  }
 }
 s.flags15a8=0;state=s;return true;
}
bool constructBee(BeeState &state,BeeOwner &owner){
 BeeState s=state;if(!beeCall(s,owner,kBeeBaseConstruct))return false;
 s.w1690=0;s.verticalPrevious=s.forwardPrevious=s.verticalVelocity=s.forwardVelocity=s.previousTurnRate=s.turnRate=s.speedScale=s.f16b0=s.heightOffset=0;
 s.flags1680=s.b1681=s.seed1682=s.b1683=0;s.timer1684=s.timer1688=0;s.w168c=0;
 s.targetOffset=Math::Vector3d();s.w16cc=0;s.target=Math::Vector3d();s.w16dc=0;s.w16ec=0;s.b16f0=0;s.w16f4=0;
 state=s;return true;
}
bool initializeBee(BeeState &state,BeeOwner &owner){
 if(!validBee(state))return false;BeeState s=state;
 if(!resource(s,owner,kBeeModelLoad,"model\\em\\em03\\em03") || !resource(s,owner,kBeeMotionLoad,"motion\\em\\em03\\em03_000") || !beeCall(s,owner,kBeeSequenceBind,0xcee4d0) || !resource(s,owner,kBeeSequenceResource,"motseq\\em\\em03\\em03_000") || !beeCall(s,owner,kBeeParts))return false;
 BeeCall body;body.operation=kBeeBodyInitialize;body.p=Math::Vector3d();body.q=Math::Vector3d(25,0,25);body.x=20;body.a=1;body.b=5;body.c=0;BeeReply reply;
 if(!owner.call(s,body,reply) || !queryBits(s,owner,0xffffffef,false) || !queryBits(s,owner,0x8000,true))return false;
 s.flags13b0=0;if(!beeCall(s,owner,kBeePartDefinitions))return false;
 const byte seed=s.seed1568;s.seed1682=seed;
 s.heightOffset=float(int(seed&1)*2-1)*10.f+80.f;
 s.targetOffset.x()=float(int((seed&2)!=0)*2-1)*20.f;
 s.targetOffset.y()=float(int((seed&4)!=0)*2-1)*10.f+60.f;
 s.targetOffset.z()=float(int((seed&8)!=0)*2-1)*20.f;
 BeeCall random;random.operation=kBeeRandomByte;
 if(!owner.call(s,random,reply))return false;s.speedScale=float((reply.a&15)+92)*.009999999776482582f;
 if(!owner.call(s,random,reply))return false;s.timer1688=float(((reply.a&7)+30)*uint(seed));
 s.initialPosition=s.position;s.w16ec=0;
 if(!beeCall(s,owner,kBeeAssignPrimary,0,0,1,0))return false;
 uint primary=1,action=0;bool assign=true;
 switch(s.setting){
 case 0:break;
 case 1:case 2:{BeeCall health;health.operation=kBeeHealth;health.a=400;health.b=800;health.x=1.7999999523162842f;if(!owner.call(s,health,reply))return false;if(s.setting==1){if(!queryBits(s,owner,0xfffffff3,false))return false;primary=4;}break;}
 case 3:action=3;break;
 case 5:s.flags13b0|=0x80000000; // fall through
 case 4:action=4;break;
 case 6:case 7:case 8:
  if(!queryBits(s,owner,0xfffffffd,false) || !queryBits(s,owner,0xfffffffb,false) || !queryBits(s,owner,0xfffffff7,false))return false;
  s.flags13b0|=0x80000000;action=8;break;
 case 9:
  if(!queryBits(s,owner,0xfffffff3,false))return false;s.flags1444|=0x100;s.flags13b0=0x80000000;primary=3;action=3;break;
 default:assign=false;break;
 }
 if(assign)setBeeAction(s,primary,action,0,0);
 if(!resource(s,owner,kBeeEffectResource,"effect\\prov\\em\\em03") || !validBee(s))return false;
 state=s;return true;
}
static void forwardSpeed(BeeState &s,float multiplier){
 const float target=s.speedScale*multiplier;const float old=s.forwardVelocity;s.forwardPrevious=old;
 if(target<old){const float next=old-s.speedScale*s.frameStep;s.forwardVelocity=next<target ? target:next;}
 else if(target>old){const float next=s.speedScale*s.frameStep+old;s.forwardVelocity=next>target ? target:next;}
}
static bool idle(BeeState &s,BeeOwner &owner){
 BeeCall call;call.operation=kBeePlayer;BeeReply player;if(!owner.call(s,call,player))return false;if(!player.present)return true;
 if(!queryBits(s,owner,12,true))return false;
 call=BeeCall();call.operation=kBeePrediction;call.p=player.p;BeeReply reply;if(!owner.call(s,call,reply))return false;
 s.target=reply.p+s.targetOffset;s.w16dc=0;
 Math::Vector3d angles;if(!beeReadAngles(s,owner,angles))return false;
 call=BeeCall();call.operation=kBeeBoundedHeading;call.p=s.position;call.q=s.target;call.x=angles.y();call.y=3.1415927410125732f;
 if(!owner.call(s,call,reply) || !std::isfinite(reply.x))return false;const float angle=reply.x;
 const uint phase=s.phase;
 if(!phase){
  s.turnRate=0;setBeeAction(s,1,0,1,0);call=BeeCall();call.operation=kBeeMotionId;call.a=0;if(!owner.call(s,call,reply))return false;
  if(reply.a!=16){s.verticalPrevious=s.verticalVelocity=4.800000190734863f;s.forwardPrevious=s.forwardVelocity=12;if(!beeReadAngles(s,owner,angles) || !beeSetYaw(s,owner,angles.y()+3.1415927410125732f))return false;}
 }else if(phase==1 || phase==2){
  if(!s.subphase){s.subphase=1;s.timer1684=phase==1 ? float(uint(s.seed1682)%5+16):15.f;}
  s.timer1684-=s.frameStep;if(s.timer1684<=0){s.timer1684=0;setBeeAction(s,1,0,phase==1 ? 2:1,0);}
  if(!beeSteer(s,owner,angle,phase==1 ? .01745329238474369f:.03490658476948738f,phase==1 ? .05235987901687622f:.15707963705062866f))return false;
 }
 if(!beeFlightMotion(s,owner))return false;
 if(!(s.flags1680&16)){
  forwardSpeed(s,14);if(!beeHeight(s,s.target.y(),1,3))return false;
  if(s.position.y()<=s.target.y()+20.f)s.flags1680|=16;
 }else{
  s.target.y()=s.heightOffset+s.target.y();forwardSpeed(s,12);if(!beeHeight(s,s.target.y(),1,3))return false;
  if(s.target.y()-20.f<=s.position.y())s.flags1680&=byte(~16);
 }
 if(!beeIntegrateFlight(s,owner))return false;
 s.timer1688-=s.frameStep;
 if(s.timer1688<=0){
  s.timer1688=0;float sine,cosine;if(!beeReadAngles(s,owner,angles) || !sinCos(s,owner,angles.y(),sine,cosine))return false;
  const float distance=(s.forwardPrevious+s.forwardVelocity)*s.frameStep*2.5f;
  Math::Vector3d destination(sine*distance+s.position.x(),distance*0.f+s.position.y(),cosine*distance+s.position.z());
  call=BeeCall();call.operation=kBeeSegment;call.p=s.position;call.q=destination;call.a=0x11c0;
  if(!owner.call(s,call,reply))return false;
  if(reply.a){
   const Math::Vector3d contact=reply.p;
   static const uint profiles[]={0xcce3d0,0xcce410,0xcce450,0xcce490};
   for(uint profile:profiles){call=BeeCall();call.operation=kBeeHeightArea;call.a=profile;call.p=contact;if(!owner.call(s,call,reply))return false;if(reply.a){s.timer1688=600;setBeeAction(s,1,2,0,0);break;}}
  }
 }
 if(!(s.flags1444&2) && s.position.y()<player.p.y()+125.f){
  call=BeeCall();call.operation=kBeeDistanceSquared;call.p=s.position;call.q=player.p;if(!owner.call(s,call,reply))return false;
  if(reply.x<10000.f)setBeeAction(s,1,1,0,0);
 }
 if((s.setting==6 || s.setting==7 || s.setting==8) && (s.flags1444&1))s.flags1444&=~2U;
 return true;
}
bool advanceBeeIdle(BeeState &state,BeeOwner &owner){if(!validBee(state))return false;BeeState s=state;if(!idle(s,owner) || !validBee(s))return false;state=s;return true;}
bool advanceBee(BeeState &state,BeeOwner &owner){
 if(!validBee(state))return false;BeeState s=state;
 if(!beeCall(s,owner,kBeeCommonFrame))return false;s.w16f4=0;
 BeeCall call;call.operation=kBeePlayer;BeeReply player;if(!owner.call(s,call,player))return false;
 if((!player.present || int32(player.a)<1) && !queryBits(s,owner,0x80000000,true))return false;
 if(!consumeBeeHit(s,owner))return false;s.previousTurnRate=s.turnRate;
 bool ready=true;
 switch(s.primary){case 1:if(!(s.flags1580&1))ready=s.action==0 || s.action>=9 ? advanceBeeIdle(s,owner):advanceBeeAction(s,owner);break;case 2:ready=advanceBeeDamage(s,owner);break;case 3:ready=advanceBeeDeath(s,owner);break;case 4:ready=beeCall(s,owner,kBeePrimary4);break;default:break;}
 if(!ready || !validBee(s))return false;state=s;return true;
}
} }
