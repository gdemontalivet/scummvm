/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/beeactions.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
const float kPi=3.1415927410125732421875f;
bool reply(BeeState &s,BeeOwner &o,BeeOperation op,BeeReply &r,uint a=0,uint b=0,uint c=0,uint d=0){BeeCall q;q.operation=op;q.a=a;q.b=b;q.c=c;q.d=d;return o.call(s,q,r);}
bool number(BeeState &s,BeeOwner &o,BeeOperation op,uint &out,uint a=0,uint b=0,uint c=0,uint d=0){BeeReply r;if(!reply(s,o,op,r,a,b,c,d))return false;out=r.a;return true;}
bool query(BeeState &s,BeeOwner &o,bool set,uint mask){if(!beeCall(s,o,set?kBeeQuerySet:kBeeQueryClear,mask))return false;if(set)s.queryFlags|=mask;else s.queryFlags&=mask;return true;}
bool sourceFloat(BeeState &s,BeeOwner &o,BeeOperation op,const Math::Vector3d &p,const Math::Vector3d &q,float &value,float x=0,float y=0){BeeCall c;c.operation=op;c.p=p;c.q=q;c.x=x;c.y=y;BeeReply r;if(!o.call(s,c,r) || !std::isfinite(r.x))return false;value=r.x;return true;}
bool scalarCall(BeeState &s,BeeOwner &o,BeeOperation op,uint a,float x,uint &out){BeeCall q;q.operation=op;q.a=a;q.x=x;BeeReply r;if(!o.call(s,q,r))return false;out=r.a;return true;}
bool sine(BeeState &s,BeeOwner &o,float angle,float &sn,float &cs){BeeCall q;q.operation=kBeeSinCos;q.x=angle;BeeReply r;if(!o.call(s,q,r) || !std::isfinite(r.x) || !std::isfinite(r.y))return false;sn=r.x;cs=r.y;return true;}
bool heading(BeeState &s,BeeOwner &o,const Math::Vector3d &target,float maximum,float &delta){Math::Vector3d angles;return beeReadAngles(s,o,angles) && sourceFloat(s,o,kBeeBoundedHeading,s.position,target,delta,angles.y(),maximum);}
bool turnTo(BeeState &s,BeeOwner &o,const Math::Vector3d &target,float maximum){float delta;Math::Vector3d a;return heading(s,o,target,maximum,delta) && beeReadAngles(s,o,a) && beeSetYaw(s,o,delta+a.y());}
void forward(BeeState &s,float factor){const float old=s.forwardVelocity,target=s.speedScale*factor,increment=s.speedScale*s.frameStep;s.forwardPrevious=old;if(target>old){s.forwardVelocity=old+increment;if(s.forwardVelocity>target)s.forwardVelocity=target;}else if(old>target){s.forwardVelocity=old-increment;if(s.forwardVelocity<target)s.forwardVelocity=target;}}
bool motionPair(BeeState &s,BeeOwner &o,uint primary,uint flags,uint blend){return beeCall(s,o,kBeeAssignAuxiliary,14,1,0) && beeCall(s,o,kBeeAssignPrimary,primary,0,flags,blend);}
bool finishedPair(BeeState &s,BeeOwner &o,uint &finished){return beeCall(s,o,kBeeSecondaryFinished) && number(s,o,kBeePrimaryFinished,finished);}
bool randomSound(BeeState &s,BeeOwner &o){uint r;return number(s,o,kBeeRandomByte,r) && beeCall(s,o,kBeeSound,28+(r&3),0xffffffffU);}
bool orbit(BeeState &s,BeeOwner &o,const Math::Vector3d &player,float radius,float maximum,bool female){
 float angle;if(!sourceFloat(s,o,kBeeAngleBetween,player,s.position,angle))return false;
 if(female){const float condition=angle+float(s.turnRate>0);angle=condition==0 ? .7853981852531433f:-.7853981852531433f;}
 else angle=angle+(s.turnRate>0 ? -.7853981852531433f:.7853981852531433f);
 float sn,cs;if(!sine(s,o,angle,sn,cs))return false;
 const Math::Vector3d target(player.x()+sn*radius,player.y()+0.f*radius,player.z()+cs*radius);
 return turnTo(s,o,target,s.frameStep*maximum);
}
bool encounterSounds(BeeState &s,BeeOwner &o){uint sound;if(!scalarCall(s,o,kBeeChanceSound,3,20.f,sound))return false;return !sound || beeCall(s,o,kBeeCombatVoice,3);}
bool action1(BeeState &s,BeeOwner &o){
 BeeReply player;if(!reply(s,o,kBeePlayer,player))return false;if(!player.present)return true;
 if(s.phase==2){
  if(!s.subphase){s.position.y()=player.p.y();if(!beeCall(s,o,kBeeAssignPrimary,29,0,16,0))return false;s.subphase=1;}
  else{uint done;if(!number(s,o,kBeePrimaryFinished,done))return false;if(done){s.w13d8=1;s.flags13b0=0x80000000U;if(!query(s,o,false,0xfffffff7U))return false;setBeeAction(s,3,0,0,0);}}
  return true;
 }
 if(s.phase==1){
  uint stage;if(!number(s,o,kBeeStageRoom,stage))return false;
  if(!s.subphase){if(!motionPair(s,o,20,1,2))return false;++s.subphase;}
  else{uint done;if(!finishedPair(s,o,done))return false;if(done)setBeeAction(s,1,0,0,0);}
  if(s.w1494!=0xffffffffU && !beeCall(s,o,kBeeReleaseEffect))return false;
  uint marker;if(!number(s,o,kBeeModelMarker,marker,13))return false;
  // Source retains the otherwise unused first Euler read before its bound.
  Math::Vector3d unused;if(!beeReadAngles(s,o,unused) || !turnTo(s,o,player.p,s.frameStep*.13089969754219055f))return false;
  float distance;if(!sourceFloat(s,o,kBeeDistanceSquared,s.position,player.p,distance))return false;
  if(distance>2500.f || (s.flags1444&2)){setBeeAction(s,1,0,0,0);if(!marker)return encounterSounds(s,o) && query(s,o,true,0x80000000U);}
  else if(marker){
   uint captured;if(!number(s,o,kBeeCaptureActive,captured))return false;
   if(!captured && !beeCall(s,o,kBeeLatch,9,0,7))return false;
   uint room;if(!number(s,o,kBeeRoomIdentity,room))return false;
   if(room!=0x20a){uint random;if(!number(s,o,kBeeRandomGlobal,random))return false;if((random&255)<4)s.w16f4|=1;}
   if(s.scale.x()!=1.f){
    if(player.a>0){uint damage;if(!number(s,o,kBeeCaptureDamage,damage,200))return false;BeeReply applied;if(!reply(s,o,kBeeApplyPlayerDamage,applied,s.w1464,damage,0,0))return false;
     if(applied.a){BeeCall knock;knock.operation=kBeeKnockback;knock.a=1;knock.b=1;knock.x=10;BeeReply ignored;if(!o.call(s,knock,ignored))return false;}}
   }else{
    uint damage;if(!number(s,o,kBeeCaptureDamage,damage,stage==0x20a ? 100:25))return false;
    if(damage<player.a && !beeCall(s,o,kBeeApplyPlayerDamage,s.w1464,damage,0,0))return false;
   }
   if(player.a>0){uint allowed;if(!scalarCall(s,o,kBeeSoundTimer,0,30,allowed))return false;if(allowed && !beeCall(s,o,kBeePlayerVoice,0))return false;}
  }else return encounterSounds(s,o) && query(s,o,true,0x80000000U);
  if(!beeCall(s,o,kBeeSound,32,0xffffffffU))return false;
  return encounterSounds(s,o) && query(s,o,true,0x80000000U);
 }
 if(!s.subphase){if(!motionPair(s,o,3,1,5))return false;++s.subphase;s.timer1684=0;if(!randomSound(s,o))return false;}
 else{uint ignored;if(!finishedPair(s,o,ignored))return false;}
 if(!orbit(s,o,player.p,30.f,.5235987901687622f,false))return false;
 BeeReply joint;if(!reply(s,o,kBeePlayerJoint,joint,4))return false;
 forward(s,6);const float target=joint.p.y();if(!beeHeight(s,target,1,6) || !beeIntegrateFlight(s,o))return false;
 s.timer1684=s.frameStep+s.timer1684;
 float distance;if(!sourceFloat(s,o,kBeeDistanceSquared,s.position,player.p,distance))return false;
 if(fabsf(s.position.y()-target)<10.f && distance<900.f){if(s.timer1684>15.f)setBeeAction(s,1,1,1,0);}
 else if(distance>10000.f){setBeeAction(s,1,0,0,0);return true;}
 if(s.timer1684>=30.f || (s.flags1444&2))setBeeAction(s,1,0,0,0);
 return true;
}
bool action2(BeeState &s,BeeOwner &o){
 if(s.phase==1){uint done;
  if(!s.subphase){if(!number(s,o,kBeeMotionTick,done,18,16,2))return false;if(done){s.flags1444|=0x100;uint r;if(!number(s,o,kBeeRandomByte,r))return false;s.subphase=1;s.timer1684=float((r&255)%7+30);}}
  else if(s.subphase==1){if(!beeCall(s,o,kBeeMotionTick,8,1,0))return false;s.timer1684-=s.frameStep;if(s.timer1684<=0){s.flags1444&=0xfffffeffU;s.timer1684=0;s.subphase=2;}}
  else if(s.subphase==2){if(!number(s,o,kBeeMotionTick,done,16,16,0))return false;if(done){if(!query(s,o,true,4))return false;setBeeAction(s,1,0,0,0);}}
  return true;
 }
 if(!beeCall(s,o,kBeeMotionTick,3,1,2))return false;Math::Vector3d angles;if(!beeReadAngles(s,o,angles))return false;float sn,cs;if(!sine(s,o,angles.y(),sn,cs))return false;
 float distance=(s.forwardPrevious+s.forwardVelocity)*s.frameStep*.5f;distance+=25.f;
 BeeCall q;q.operation=kBeeSegment;q.a=0x11c0;q.p=s.position;q.q=Math::Vector3d(sn*distance+s.position.x(),0.f*distance+s.position.y(),cs*distance+s.position.z());BeeReply r;if(!o.call(s,q,r))return false;
 if(!r.a)return beeHeight(s,s.position.y(),1,0) && beeIntegrateFlight(s,o);
 if(!query(s,o,false,0xfffffffbU))return false;
 const float yaw=atan2f(-r.q.x(),-r.q.z());if(!beeSetYaw(s,o,yaw) || !beeReadAngles(s,o,angles) || !sine(s,o,angles.y(),sn,cs))return false;
 s.position=Math::Vector3d(r.p.x()+sn*-6.f,r.p.y()+0.f*-6.f,r.p.z()+cs*-6.f);setBeeAction(s,1,2,1,0);return true;
}
bool action3(BeeState &s,BeeOwner &o){
 if(!s.phase){s.health=0;if(!query(s,o,false,0xfffffffbU))return false;s.position=Math::Vector3d(-860,200,-800);
  if(s.setting!=4){uint id;if(!number(s,o,kBeeIdentityRead,id))return false;BeeReply peer;if(!reply(s,o,kBeePeerStart,peer,4,id,1))return false;uint count=0,guard=0;
   while(peer.present){uint flags;if(!number(s,o,kBeePeerFlags,flags))return false;
    if((flags&1) && peer.b==12 && peer.c!=4 && int32(peer.d)>0)++count;
    if(++guard>4096 || !reply(s,o,kBeePeerNext,peer))return false;
   }if(count>7)return true;
  }setBeeAction(s,1,3,1,0);return true;
 }
 if(s.phase==1){if(!beeCall(s,o,kBeePartDefinitions))return false;s.w13d8=0;uint r;
  if(!number(s,o,kBeeRandomByte,r))return false;s.position.x()=(float(r&255)-128.f)*.078125f+s.position.x();
  if(!number(s,o,kBeeRandomByte,r))return false;s.position.y()=(float(r&255)-128.f)*.1953125f+s.position.y();
  if(!number(s,o,kBeeRandomByte,r))return false;s.position.z()=(float(r&255)-128.f)*.078125f+s.position.z();
  if(!number(s,o,kBeeRandomByte,r) || !beeSetYaw(s,o,(float(r&255)-128.f)*.0013635385548695922f-1.5707963705062866f))return false;
  setBeeAction(s,1,3,2,0);return beeCall(s,o,kBeeAssignPrimary,17,0,16,0);
 }
 if(s.phase==2){uint done;if(!number(s,o,kBeePrimaryFinished,done))return false;if(done){if(!query(s,o,true,4))return false;setBeeAction(s,1,s.setting==4 ? 4:0,0,0);}}
 return true;
}
bool predictedTarget(BeeState &s,BeeOwner &o,bool cached,const Math::Vector3d &player){BeeCall q;q.operation=cached ? kBeeRouteCached:kBeePrediction;q.p=cached ? s.initialPosition:player;BeeReply r;if(!o.call(s,q,r))return false;s.target=r.p+s.targetOffset;s.w16dc=0;return true;}
bool alternating(BeeState &s,BeeOwner &o,uint action,float angle,float accel1,float max1,float accel2,float max2){
 if(!s.phase){s.turnRate=0;setBeeAction(s,1,action,1,0);if(action==4){uint motion;if(!number(s,o,kBeeMotionId,motion,0))return false;if(motion!=16){s.verticalPrevious=s.verticalVelocity=4.800000190734863f;s.forwardPrevious=s.forwardVelocity=12;Math::Vector3d a;if(!beeReadAngles(s,o,a) || !beeSetYaw(s,o,a.y()+kPi))return false;}}return true;}
 if(s.phase==1 || s.phase==2){const bool first=s.phase==1;
  if(!s.subphase){s.subphase=1;s.timer1684=first ? float(s.seed1682%3+4):15.f;}
  s.timer1684-=s.frameStep;if(s.timer1684<=0){s.timer1684=0;setBeeAction(s,1,action,first ? 2:1,0);}
  return beeSteer(s,o,angle,first ? accel1:accel2,first ? max1:max2);
 }return true;
}
bool verticalCycle(BeeState &s,float lowerSpeed,float upperSpeed){
 if(!(s.flags1680&16)){forward(s,lowerSpeed);if(!beeHeight(s,s.target.y(),1,3))return false;if(s.position.y()<=s.target.y()+20.f)s.flags1680|=16;}
 else{s.target.y()=s.heightOffset+s.target.y();forward(s,upperSpeed);if(!beeHeight(s,s.target.y(),1,3))return false;if(s.target.y()-20.f<=s.position.y())s.flags1680&=0xef;}
 return true;
}
bool action4(BeeState &s,BeeOwner &o){
 BeeReply room;if(!reply(s,o,kBeeStageRoom,room))return false;
 if(room.a==0x405 && room.b!=8 && room.b!=7)return query(s,o,false,0xfffffff3U);
 if(!query(s,o,true,12) || !predictedTarget(s,o,true,Math::Vector3d()))return false;float angle;if(!heading(s,o,s.target,kPi,angle) || !alternating(s,o,4,angle,.03490658476948738f,.10471975803375244f,.06981316953897476f,.3141592741012573f) || !beeFlightMotion(s,o) || !verticalCycle(s,7,6) || !beeIntegrateFlight(s,o))return false;
 if((s.flags1444&3)==1){s.flags1444&=0xfffffdffU;s.w1690=0;setBeeAction(s,1,5,0,0);}return true;
}
bool action5(BeeState &s,BeeOwner &o){
 BeeReply player;if(!reply(s,o,kBeePlayer,player))return false;if(!player.present)return true;
 if(!query(s,o,true,12) || !predictedTarget(s,o,false,player.p))return false;float angle;
 if(!heading(s,o,s.target,kPi,angle) || !alternating(s,o,5,angle,.01745329238474369f,.05235987901687622f,.03490658476948738f,.15707963705062866f) || !beeFlightMotion(s,o) || !verticalCycle(s,21,18) || !beeIntegrateFlight(s,o))return false;
 if((s.flags1444&3)!=1)setBeeAction(s,1,4,0,0);
 if(s.position.y()<player.p.y()+125.f){float distance;if(!sourceFloat(s,o,kBeeDistanceSquared,s.position,player.p,distance))return false;if(distance<10000.f)setBeeAction(s,1,6,0,0);}
 return true;
}
bool action6(BeeState &s,BeeOwner &o){
 BeeReply player;if(!reply(s,o,kBeePlayer,player))return false;if(!player.present)return true;
 if(s.phase==1){
  if(!s.subphase){if(!motionPair(s,o,20,1,2))return false;++s.subphase;++s.w1690;}
  else{uint done;if(!finishedPair(s,o,done))return false;if(done){setBeeAction(s,1,6,0,0);if(s.w1690>2)s.flags1444&=0xfffffffeU;}}
  if(!turnTo(s,o,player.p,s.frameStep*.2617993950843811f))return false;
  if(s.w1494!=0xffffffffU && !beeCall(s,o,kBeeReleaseEffect))return false;
  uint captured;if(!number(s,o,kBeeCaptureActive,captured))return false;if(!captured && !(s.flags1444&2) && !beeCall(s,o,kBeeLatch,9,0,7))return false;
  uint marker;if(!number(s,o,kBeeModelMarker,marker,13))return false;if(marker && !beeCall(s,o,kBeeSound,32,0xffffffffU))return false;
  if(!encounterSounds(s,o))return false;if((s.flags1444&3)!=1)setBeeAction(s,1,4,0,0);return query(s,o,true,0x80000000U);
 }
 if(s.w1494!=0xffffffffU && !beeCall(s,o,kBeeReleaseEffect))return false;
 if(!s.subphase){if(!motionPair(s,o,3,1,5))return false;++s.subphase;uint random;if(!number(s,o,kBeeRandomByte,random))return false;s.timer1684=float(((random&255)*30>>8)+20);
  if(!randomSound(s,o))return false;uint captured;if(!number(s,o,kBeeCaptureActive,captured))return false;if(!captured && !beeCall(s,o,kBeeLatch,9,0,7))return false;
  if(!number(s,o,kBeeRandomByte,random))return false;s.f16b0=float(random&255)*.1171875f+30.f;
 }else{uint ignored;if(!finishedPair(s,o,ignored))return false;}
 float angle;if(!sourceFloat(s,o,kBeeAngleBetween,player.p,s.position,angle))return false;
 angle+=s.turnRate>0 ? -.7853981852531433f:.7853981852531433f;float sn,cs;if(!sine(s,o,angle,sn,cs))return false;
 const Math::Vector3d target(player.p.x()+sn*s.f16b0,player.p.y()+0.f*s.f16b0,player.p.z()+cs*s.f16b0);
 if(!turnTo(s,o,target,s.frameStep*1.0471975803375244f))return false;BeeReply joint;if(!reply(s,o,kBeePlayerJoint,joint,4))return false;forward(s,12);
 const float height=joint.p.y()+((s.flags1680&16) ? 25.f:-100.f);if(!beeHeight(s,height,1,3))return false;
 if(s.flags1680&16){if(height<=s.position.y())s.flags1680&=0xef;}else if(s.position.y()<=height)s.flags1680|=16;
 if(!beeIntegrateFlight(s,o))return false;s.timer1684-=s.frameStep;if(s.timer1684<=0){s.flags1444|=0x200;s.timer1684=0;setBeeAction(s,1,6,1,0);}
 if((s.flags1444&3)!=1)setBeeAction(s,1,4,0,0);return true;
}
bool action7(BeeState &s,BeeOwner &o){
 BeeReply player;if(!reply(s,o,kBeePlayer,player))return false;if(!player.present)return true;
 if(!s.phase){if(!motionPair(s,o,3,1,5))return false;s.phase=1;if(!randomSound(s,o))return false;}
 else{uint ignored;if(!finishedPair(s,o,ignored))return false;}
 if(!orbit(s,o,player.p,40.f,.5235987901687622f,true))return false;BeeReply joint;if(!reply(s,o,kBeePlayerJoint,joint,4))return false;forward(s,6);
 const float height=joint.p.y()+(s.phase==1 ? 25.f:-50.f);if(!beeHeight(s,height,1,6) || !beeIntegrateFlight(s,o))return false;
 if(s.phase==1){if(s.position.y()>height)s.phase=2;}else if(s.position.y()<height)s.phase=1;return true;
}
bool action8(BeeState &s,BeeOwner &o){
 if(s.setting<6 || s.setting>8)return false;const uint index=s.setting-6;
 if(!beeSetYaw(s,o,index==2 ? kPi:0))return false;
 static const float positions[3][3][3]={{{1267,146,-1280},{1243,102,-1286.5f},{1238,173,-1322}},{{-781,146,-800},{-810,102,-800},{-810,173,-845}},{{1264.300048828125f,122.4000015258789f,-1168},{1243,5,-1244.199951171875f},{1238,173,-1222.0999755859375f}}};
 const auto place=[&](uint group){s.position=Math::Vector3d(positions[group][index][0],positions[group][index][1],positions[group][index][2]);};
 if(!s.phase){s.flags1444|=0x100;if(!query(s,o,false,0xfffffffbU) || !query(s,o,false,0xfffffff7U))return false;place(0);if(!(s.flags1444&1))return true;
  s.flags13b0&=0x7fffffffU;s.flags1444&=0xfffffffeU;s.timer1684=index==1 ? 45.f:0.f;place(1);s.phase=1;
 }
 if(s.phase==1){s.timer1684-=s.frameStep;s.flags1444|=0x100;if(s.timer1684<=0){s.timer1684=0;if(!query(s,o,true,2) || !beeCall(s,o,kBeeAssignPrimary,index==0 ? 32:index==1 ? 33:16,0,24,0))return false;s.phase=2;}return true;}
 if(s.phase==2){s.flags1444|=0x100;uint done;if(!number(s,o,kBeePrimaryFinished,done))return false;if(done){s.flags1444|=2;s.phase=3;Math::Vector3d a;if(!beeReadAngles(s,o,a) || !beeSetYaw(s,o,a.y()+kPi))return false;}return true;}
 if(s.phase==3){s.flags1444&=0xfffffeffU;place(2);uint motion;if(!number(s,o,kBeeMotionId,motion,0))return false;if(motion==16){Math::Vector3d a;if(!beeReadAngles(s,o,a) || !beeSetYaw(s,o,a.y()+kPi))return false;}
  s.verticalPrevious=s.verticalVelocity=4.800000190734863f;s.forwardPrevious=s.forwardVelocity=12;s.turnRate=0;
  if(!beeIntegrateFlight(s,o))return false;forward(s,14);if(!motionPair(s,o,3,1,0))return false;setBeeAction(s,1,0,1,0);
 }return true;
}
}
bool advanceBeeAction(BeeState &state,BeeOwner &owner){
 if(!std::isfinite(state.frameStep) || state.frameStep<0 || !std::isfinite(state.speedScale) || state.speedScale<=0)return false;
 auto s=state;bool ok=false;switch(s.action){case 1:ok=action1(s,owner);break;case 2:ok=action2(s,owner);break;case 3:ok=action3(s,owner);break;case 4:ok=action4(s,owner);break;case 5:ok=action5(s,owner);break;case 6:ok=action6(s,owner);break;case 7:ok=action7(s,owner);break;case 8:ok=action8(s,owner);break;default:return false;}if(!ok)return false;state=s;return true;
}
} }
