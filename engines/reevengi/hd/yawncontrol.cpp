/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawncontrol.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool validPoint(const Math::Vector3d &p){return fabsf(p.x())<100000 && fabsf(p.y())<100000 && fabsf(p.z())<100000;}
bool initializeYawnControl(uint room,uint setting,uint difficulty,const Math::Vector3d &position,float yaw,CampaignRandom &random,YawnControlState &state){
 if(room>0xffff || setting>255 || difficulty>3 || !validPoint(position) || !(fabsf(yaw)<10000))return false;
 YawnControlState next;CampaignRandom rng=random;
 const int32 base=difficulty==3 ? 2250:3000,extra=difficulty==3 ? 750:1000;
 next.maximumHealth=next.damage.health=base+(room==0x210 ? 0:extra);
 next.damage.setting=setting;next.damage.flags=room==0x210 ? 0x20:0x80;
 next.damage.stamina=setting==1 ? 150.f:90.f;
 next.position=setting==1 ? Math::Vector3d(-130,400,110):position;
 next.front.heading=setting==1 ? -1.535889744758606f:yaw;
 next.damage.attackCount=rng.nextByte()%3+2;
 for(auto &joint:next.joints)joint.enabled=true;
 state=next;random=rng;return true;
}
static void advancePositive(float &value,float units){if(value>0){value-=units;if(value<=0)value=0;}}
bool advanceYawnSharedTimers(YawnControlState &state,float units){
 const auto &d=state.damage;
 if(!(units>=0 && units<=3) || d.setting>255 || d.health< -1000000 || d.health>1000000)return false;
 for(float value:{d.stamina,d.shake,d.recoil,d.recoilSpeed,d.voiceClock,d.damageTotal,d.retreatClock,state.lowHealthClock,state.bodyClock})if(!(fabsf(value)<1e9f))return false;
 auto next=state;auto &damage=next.damage;
 advancePositive(damage.stamina,units);
 if(damage.shake>0){
  // The source decrements the duration without clamping it, then integrates
  // recoil once per update. Gravity20 is not multiplied by the time step.
  damage.shake-=units;damage.recoil+=damage.recoilSpeed;damage.recoilSpeed-=20;
  if(damage.recoil<0)damage.recoil=0;
 }
 advancePositive(damage.voiceClock,units);advancePositive(damage.damageTotal,units);
 if(damage.setting!=1)advancePositive(next.lowHealthClock,units);
 advancePositive(next.bodyClock,units);
 if((damage.flags&0x80) && damage.retreatClock>0){
  damage.retreatClock-=units;
  if(damage.retreatClock<=0){damage.retreatClock=0;damage.health=0;}
 }
 next.bodyMarker=false;
 // +61 enabled, +70 position, +80 Euler rotation and +6c pulse survive.
 // Only source68/69/6b and yaw+a0 are reset before the owning action.
 for(auto &joint:next.joints){joint.positionOverride=false;joint.rotationOverride=false;joint.yawEnabled=false;joint.yaw=0;}
 state=next;return true;
}
static void reactionRecovery(YawnControlState &s,uint substate){
 s.damage.primary=1;s.damage.substate=substate;s.damage.phase=s.damage.parameter=0;
}
static float reactionProduct(float a,float b){volatile float product=a*b;return product;}
static float controlHeading(float value){
 const float twoPi=6.2831854820251465f;
 float result=value-reactionProduct(float(int(reactionProduct(value,.15915493667125702f))),twoPi);
 if(value<0)result+=twoPi;
 if(result>3.1415927410125732f)result-=twoPi;
 return result;
}
static float boundedControlHeading(const Math::Vector3d &from,const Math::Vector3d &to,float heading,float bound){
 const float dx=to.x()-from.x(),dz=to.z()-from.z();
 const float relative=controlHeading(float(atan2l(dx,dz)-static_cast<long double>(heading)));
 if(relative>0)return MIN(relative,bound);
 float amount=bound;if(-bound<relative)amount=-relative;if(relative<0)amount=-amount;return amount;
}
static uint32 controlBits(float value){uint32 bits;memcpy(&bits,&value,4);return bits;}
static float planarSquared(const Math::Vector3d &a,const Math::Vector3d &b);
static bool pathPoint(const Math::Vector3d &p){return fabsf(p.x())<1e9f && fabsf(p.y())<1e9f && fabsf(p.z())<1e9f;}
static float pathHeadingDifference(float from,float to){
 float delta=to-from;const float pi=3.1415927410125732f,twoPi=6.2831854820251465f;
 if(delta<0)delta+=twoPi;
 if(delta<pi)return MIN(delta,pi);
 delta-=twoPi;return pi> -delta ? delta:-pi;
}
static float pathPackedSine(float value){
 // Source c02050's ordinary argument range and SSE rounding/product order.
 // Real actor headings and the cosine-shift lane are within this range.
 if(fabsf(value)>10000)return sinf(value);
 const float scaled=reactionProduct(value,.31830987334251404f),base=floorf(scaled),fraction=scaled-base;
 int whole=int(base);if(fraction>.5f || (fraction==.5f && (whole&1)))++whole;
 const float count=float(whole);
 float reduced=value-reactionProduct(count,3.140625f);
 reduced-=reactionProduct(count,.0009675025939941406f);
 reduced-=reactionProduct(count,1.5099067240953445e-07f);
 const float precise=reduced-reactionProduct(count,5.126688136514179e-12f),square=reactionProduct(reduced,reduced);
 float result=reactionProduct(2.6079999315697933e-06f,square)-.0001981069945031777f;
 result=reactionProduct(result,square)+.008333074860274792f;
 result=reactionProduct(result,square)-.16666658222675323f;
 result=reactionProduct(reactionProduct(result,square),precise)+precise;
 return (whole&1) ? -result:result;
}
bool correctYawnPathTurn(YawnControlState &s,float requested,YawnReactionHost &host,YawnPathQueries &queries){
 if(!pathPoint(s.position) || !(fabsf(s.front.heading)<10000 && fabsf(requested)<10000))return false;
 const int count=queries.waypointCount();if(count==-1)return true;if(count< -1 || count>65536)return false;
 const auto saved=s.path,head=host.bonePoint(s.damage.headBone);
 const Math::Vector3d from(head.x(),s.position.y()+50,head.z());
 if(!pathPoint(from))return false;
 float bestAngle=3.1415927410125732f,bestDifference=3.1415927410125732f;
 for(int index=0;index<count;++index){
  Math::Vector3d point;if(!queries.waypoint(index,point) || !pathPoint(point)){s.path=saved;return false;}point.y()+=50;
  if(planarSquared(from,point)<22500)continue;
  bool hit=false;Math::Vector3d normal;
  if(!queries.segment(from,point,hit,normal)){s.path=saved;return false;}
  if(hit)continue;
  const float heading=boundedControlHeading(s.position,point,s.front.heading,3.1415927410125732f),angle=fabsf(heading);
  if(angle>1.0471975803375244f && angle>bestAngle)continue;
  const float difference=fabsf(pathHeadingDifference(heading,requested));
  if(difference<=bestDifference || (angle<=1.0471975803375244f && bestAngle>=1.0471975803375244f)){
   s.path=point;bestAngle=angle;bestDifference=difference;
  }
 }
 return true;
}
bool correctYawnPathForward(YawnControlState &s,YawnReactionHost &host,YawnPathQueries &queries){
 if(!pathPoint(s.position) || !pathPoint(s.path) || !(fabsf(s.front.heading)<10000))return false;
 const auto head=host.bonePoint(s.damage.headBone);if(!pathPoint(head))return false;
 const float angle=s.front.heading;
 const bool tiny=fabsf(angle)<.0001220703125f;
 const float sine=tiny ? angle:pathPackedSine(angle);
 const float cosine=tiny ? 1-reactionProduct(reactionProduct(angle,angle),.5f):pathPackedSine(fabsf(angle)+1.5707963705062866f);
 const Math::Vector3d to(head.x()+reactionProduct(sine,150),head.y(),head.z()+reactionProduct(cosine,150));
 bool hit=false;Math::Vector3d normal;if(!queries.segment(head,to,hit,normal))return false;
 if(!hit)return true;
 const float physical=queries.physicalHeading();
 float wall=float(atan2l(-normal.x(),-normal.z()));if(std::isnan(wall))wall=physical;
 if(!(fabsf(wall)<10000))return false;
 const float difference=pathHeadingDifference(s.front.heading,wall);
 if(fabsf(difference)>.39269909262657166f){
  const float pathAngle=boundedControlHeading(head,s.path,s.front.heading,3.1415927410125732f);
  if(difference>0 && pathAngle<0)return correctYawnPathTurn(s,s.front.heading,host,queries);
 }
 return true;
}
bool selectYawnTarget(YawnControlState &s,CampaignRandom &random,YawnReactionHost &host,YawnPathQueries &queries){
 for(float value:{s.position.x(),s.position.y(),s.position.z()})if(!(fabsf(value)<1e9f))return false;
 if(!(fabsf(s.front.heading)<10000))return false;
 static const Math::Vector3d route[]={Math::Vector3d(-458.6000061035156f,400,110.5f),
  Math::Vector3d(-465.20001220703125f,400,-450),Math::Vector3d(-465.20001220703125f,400,-688),
  Math::Vector3d(-180,400,-690),Math::Vector3d(-22,400,-690)};
 if(s.damage.setting==1){
  if(s.routeIndex==1){
   const float direction=8.742277657347586e-08f;
   if((reactionProduct(route[1].x(),direction)+route[1].z())-(reactionProduct(s.position.x(),direction)+s.position.z())> -50)s.routeIndex=2;
  }else{
   const auto &point=route[s.routeIndex<5 ? s.routeIndex:0];
   if(planarSquared(s.position,point)<22500 && s.routeIndex<4){++s.routeIndex;if(s.routeIndex==3)s.damage.stamina=30;}
  }
  s.path=route[s.routeIndex<5 ? s.routeIndex:0];return true;
 }
 if(!host.playerPresent())return true;
 const auto root=s.position;
 s.position=host.bonePoint(s.damage.headBone);
 Math::Vector3d target;
 if(s.damage.health<=0)target=Math::Vector3d(178.5f,0,-373.6000061035156f);
 else if(s.damage.flags&0x20)target=host.playerPoint();
 else if(s.damage.flags&0x200)target=Math::Vector3d(-16.399999618530273f,0,253.1999969482422f);
 else if(!host.playerPresent())target=host.playerPoint();
 else{
  if(s.position.z()>100)s.damage.flags&=~0x800000U;
  else if(s.position.z()< -450)s.damage.flags|=0x800000;
  if(s.damage.flags&0x1000)s.damage.flags|=0x800000;
  const auto player=host.playerPoint();
  if((s.damage.flags&0x800000) || player.z()<100 || player.x()>200 || player.x()< -250 || s.position.x()>140 || s.position.x()< -140)target=player;
  else target=Math::Vector3d(-45,0,-550);
 }
 host.invoke(kYawnRouteTarget,s,random,controlBits(target.x()),controlBits(target.y()),controlBits(target.z()));
 s.position=root;
 const auto head=host.bonePoint(s.damage.headBone);
 const float distance=planarSquared(head,s.path);
 const float angle=boundedControlHeading(head,s.path,s.front.heading,3.1415927410125732f);
 if(fabsf(angle)<=.8975979089736938f && distance>=22500)return correctYawnPathForward(s,host,queries);
 return correctYawnPathTurn(s,angle,host,queries);
}
bool consumeYawnHit(YawnControlState &s,CampaignRandom &random,YawnFrameHost &player,YawnDamageEvents &events,YawnDamageResult &result){
 result=YawnDamageResult();
 if(!player.playerPresent() || player.playerHealth()<1 || !s.pendingHit.flags)return true;
 auto hit=s.pendingHit;s.pendingHit.flags=0;s.damage.damageScale=1;
 hit.attackerAlive=true;hit.attackerFemale=hit.weapon==1 && player.playerFemale();
 hit.actorY=s.position.y();hit.attackerY=player.playerPoint().y();
 return applyYawnHit(s.damage,hit,random,result,&events);
}
bool advanceYawnFrame(YawnControlState &s,float units,CampaignRandom &random,YawnFrameHost &host,YawnPathQueries &queries){
 if(!(units>=0 && units<=3) || !pathPoint(s.position))return false;
 for(float value:{s.postVoiceClock,s.captureClock,s.playerAngle,s.playerDistance,s.targetDistanceSquared,s.damage.damageScale})if(!(fabsf(value)<1e18f))return false;
 // Complete5e2a40 wrapper: actor tick, CURRENT player-root distance, context
 // update, then the actor's virtualCC. Capture the frame's primary later.
 if(!host.frame(kYawnFrameBaseActor,s,random))return false;
 if(host.playerPresent()){
  const auto player=host.playerPoint();if(!pathPoint(player) || !pathPoint(s.position))return false;
  const float x=s.position.x()-player.x(),z=s.position.z()-player.z();
  s.targetDistanceSquared=reactionProduct(z,z)+reactionProduct(x,x);s.playerDistance=sqrtf(s.targetDistanceSquared);
 }
 // Source681b60 owns the shared actor13e0 clock.18000 and above are sentinel
 // values; ordinary positive values decrement and clamp only below zero.
 if(s.damage.damageScale>0 && s.damage.damageScale<18000){s.damage.damageScale-=units;if(s.damage.damageScale<0)s.damage.damageScale=0;}
 if(!host.frame(kYawnFrameBaseVirtual,s,random))return false;
 const auto player=host.playerPresent() ? host.playerPoint():Math::Vector3d();
 const uint oldPrimary=s.damage.primary;s.commonFlags&=0xbfffffffU;
 if(oldPrimary && !host.frame(kYawnFrameDamage,s,random))return false;
 s.damage.flags&=0xffbcc1b1U;
 const float yaw=host.actorHeading();if(!pathPoint(s.position) || !pathPoint(player) || !(fabsf(yaw)<10000))return false;
 s.playerAngle=boundedControlHeading(s.position,player,yaw,3.1415927410125732f);s.targetAngle=fabsf(s.playerAngle);
 if(!s.damage.primary){if(host.room()!=0x210)s.damage.flags|=0x200;}
 else{
  if(player.y()+10<s.position.y() || s.position.y()<player.y()-10)s.damage.flags|=0x200;
  if(!selectYawnTarget(s,random,host,queries))return false;
  if(host.playerPresent()){
   const auto from=host.bonePoint(0),to=host.playerBonePoint(0);bool hit=false;
   if(!pathPoint(from) || !pathPoint(to) || !host.visibility(from,to,hit))return false;
   if(hit)s.damage.flags&=~0x1000U;else s.damage.flags|=0x1000;
  }
  if(s.targetAngle>.7853981852531433f || !(s.damage.flags&0x1000))s.damage.flags|=0x400;
 }
 if(!advanceYawnSharedTimers(s,units) || !host.dispatch(s.damage.primary<5 ? s.damage.primary:0,s,units,random))return false;
 // The source tests EBX captured before damage/dispatch, not current1430.
 if(oldPrimary==4){
  if(!(s.commonFlags&4)){
   s.bendLimit=.19634954631328583f;s.damage.flags&=~0x4000U;
   if(!(s.damage.flags&0x80))host.invoke(kYawnReactionWave,s,random);
  }else if(s.damage.flags&0x4000){s.postHeadPhase=0;s.postHeadBone=17;s.damage.flags|=0x4000;}
  s.postVoiceClock=0;
  return !(s.damage.flags&0x80) || host.frame(kYawnFrameBodyPost,s,random);
 }
 if(s.postVoiceClock>0){s.postVoiceClock-=units;if(s.postVoiceClock<=0)host.invoke(kYawnReactionVoiceCue,s,random,49);}
 if(!host.frame(kYawnFrameBodyFinalize,s,random) || !host.frame(kYawnFrameBodyPost,s,random) || !host.frame(kYawnFrameEffectsPost,s,random))return false;
 if(host.invoke(kYawnReactionMarker,s,random,0x80))host.invoke(kYawnOwnedEffect,s,random,1);
 if(s.captureClock>0){
  s.captureClock-=units;
  if(s.captureClock<=0 && host.playerPresent() && host.playerPrimary()!=3){
   if(!host.frame(kYawnFramePoisonCapture,s,random))return false;s.commonFlags|=2;
  }
 }
 return true;
}
bool advanceYawnTargetVelocity(YawnControlState &s,uint mode,float units,CampaignRandom &random,YawnReactionHost &host){
 if(!(units>=0 && units<=3 && fabsf(s.movementClock)<1e9f && fabsf(s.localVelocity.x())<1e9f && fabsf(s.localVelocity.z())<1e9f &&
      fabsf(s.targetDistanceSquared)<1e9f && fabsf(s.damage.damageTotal)<1e9f && fabsf(s.swayPhase)<10000 && fabsf(s.front.heading)<10000) ||
    !validPoint(s.position) || !validPoint(s.path))return false;
 if(!host.playerPresent())return true;
 s.movementClock=units+s.movementClock;if(s.movementClock<1)return true;s.movementClock-=1;
 const float decay=.8500000238418579f;
 if(mode==1){s.localVelocity.z()=reactionProduct(s.localVelocity.z(),decay);s.localVelocity.x()=reactionProduct(s.localVelocity.x(),decay);return true;}
 if(mode==2 || mode==3){
  const bool active=host.invoke(kYawnAttackMotionWindow,s,random,8)!=0;
  float speed=reactionProduct(s.localVelocity.z(),decay);
  if(active)speed+=mode==3 ? 5.700000286102295f:s.damage.setting==1 ? 1.2000000476837158f:3.f;
  s.localVelocity.z()=speed;s.localVelocity.x()=reactionProduct(s.localVelocity.x(),decay);
  if(mode==2 && speed>20)s.localVelocity.z()=20;
  return true;
 }
 const float angle=fabsf(boundedControlHeading(s.position,s.path,s.front.heading,3.1415927410125732f));
 if(s.damage.setting==1){
  float speed=reactionProduct(s.localVelocity.z(),decay);
  if(s.routeIndex<4 && host.playerHealth()>0){
   speed+=(s.targetDistanceSquared>22500 || angle>1.847995638847351f || s.routeIndex>=3) ? .9750000238418579f:.5250000357627869f;
  }
  s.localVelocity.z()=speed;s.localVelocity.x()=reactionProduct(s.localVelocity.x(),decay);return true;
 }
 if(s.damage.health<=0)s.localVelocity.z()=reactionProduct(s.localVelocity.z(),decay)+.9750000238418579f;
 if(s.damage.flags&0x200){
  const float dx=s.position.x()- -16.399999618530273f,dz=s.position.z()-253.1999969482422f;
  float speed=reactionProduct(s.localVelocity.z(),decay);
  if(reactionProduct(dz,dz)+reactionProduct(dx,dx)>=10000)speed+=.675000011920929f;
  s.localVelocity.z()=speed;
 }
 float amount=.5250000357627869f;
 if(s.targetDistanceSquared>22500 || angle>1.847995638847351f)amount=(s.damage.flags&0x400) || s.damage.damageTotal>400 ? 1.2000000476837158f:.8250000476837158f;
 s.localVelocity.z()=reactionProduct(s.localVelocity.z(),decay)+amount;
 if(s.localVelocity.z()<=1){s.localVelocity.x()=reactionProduct(s.localVelocity.x(),decay);return true;}
 s.swayPhase=controlHeading(s.swayPhase+.09817477315664291f);
 float wave=sinf(s.swayPhase);wave=(s.damage.flags&0x80) ? reactionProduct(wave,4):wave+wave;
 if(!host.invoke(kYawnTargetActorArea,s,random,150))wave=reactionProduct(wave,.5f);
 s.localVelocity.x()=reactionProduct(s.localVelocity.x(),.800000011920929f)+reactionProduct(wave,.20000000298023224f);
 return true;
}
bool steerYawnTowardsPath(YawnControlState &s,float units){
 if(!(units>=0 && units<=3) || !validPoint(s.position) || !validPoint(s.path) ||
    !(fabsf(s.front.heading)<10000 && fabsf(s.localVelocity.z())<1e9f && s.turnSpeed>=0 && s.turnSpeed<10000))return false;
 if(s.localVelocity.z()<=.800000011920929f)return true;
 // Original FPATAN keeps its extended result through the subtraction;
 // only then is the relative angle rounded to single precision.
 const float bound=reactionProduct(s.turnSpeed,units);
 const float relative=boundedControlHeading(s.position,s.path,s.front.heading,bound);
 s.front.heading=controlHeading(relative+s.front.heading);return true;
}
bool advanceYawnHeadMotion(YawnControlState &s,float units,CampaignRandom &random,YawnReactionHost &host){
 if(!(units>=0 && units<=3 && fabsf(s.headVoiceClock)<1e9f && fabsf(s.headWaitClock)<1e9f))return false;
 switch(s.headMotionPhase){
 case 0:
  host.invoke(kYawnReactionHeadAssign,s,random,((~random.next())&1)+21);
  ++s.headMotionPhase;s.headVoiceClock=3;break;
 case 1:case 4:{
  const byte phase=s.headMotionPhase;
  if(s.headVoiceClock>0){s.headVoiceClock-=units;if(s.headVoiceClock<=0)host.invoke(kYawnReactionVoiceCue,s,random,51);}
  const uint32 forced=phase==1 ? 0x40:0x400040;
  if(!(s.damage.flags&forced) && !host.invoke(kYawnReactionHeadFinished,s,random))return true;
  const byte draw=random.nextByte();
  if(phase==1)++s.headMotionPhase;else s.headMotionPhase=2;
  s.headWaitClock=draw%100;break;
 }
 case 2:
  if(!(s.damage.flags&0x400040)){
   if(s.headWaitClock>0){s.headWaitClock-=units;return true;}
   s.headMotionPhase=0;
   if((s.damage.flags&0x2001)!=1 && !(random.next()&3))s.headMotionPhase=3;
  }break;
 case 3:
  host.invoke(kYawnReactionHeadAssign,s,random,23);
  ++s.headMotionPhase;s.headVoiceClock=5;break;
 default:break;
 }
 return true;
}
bool advanceYawnMovementVoice(YawnControlState &s,uint kind,uint period,float units,CampaignRandom &random,YawnReactionHost &host){
 if(!(units>=0 && units<=3 && std::isfinite(s.movementVoiceClock) && fabsf(s.movementStep)<1e9f))return false;
 if(s.movementVoiceClock>0){s.movementVoiceClock-=units;return true;}
 if(!kind && units*.5f>s.movementStep)return true;
 s.movementVoiceClock=float(period);
 if(kind==1){host.invoke(kYawnReactionVoiceCue,s,random,42);return true;}
 uint cue=s.movementVoiceIndex>=1 && s.movementVoiceIndex<=3 ? 37+s.movementVoiceIndex:37;
 if(!(random.next()&15))cue=41;
 host.invoke(kYawnReactionVoiceCue,s,random,cue);
 s.movementVoiceIndex=(s.movementVoiceIndex+1)&3;
 return true;
}
static void reactionBlend(YawnControlState &s,float units){
 // Preserve the source's single precision products and sum ordering.
 const float speed=s.localVelocity.z();s.movementStep=speed;
 float bend=.07853981852531433f,scale=.3499999940395355f;
 s.turnSpeed=0;
 if(speed>.0010000000474974513f){
  s.turnSpeed=speed*.005817764438688755f;
  bend=reactionProduct(speed,.02617994137108326f)+bend;
  scale=reactionProduct(speed,.14444443583488464f)+scale;
 }
 float retained=units*.949999988079071f;if(retained>=1)retained=1;
 const float incoming=1-retained;
 s.bendLimit=reactionProduct(retained,s.bendLimit)+reactionProduct(incoming,bend);
 s.bodyScale=reactionProduct(retained,s.bodyScale)+reactionProduct(incoming,scale);
}
static bool advanceControlPose(YawnControlState &s,float units,CampaignRandom &random,YawnReactionHost &host,bool &finished,bool blend=true){
 if(!advanceYawnHeadMotion(s,units,random,host))return false;
 host.invoke(s.damage.flags&4 ? kYawnReactionSample:kYawnReactionFollow,s,random);
 host.invoke(kYawnReactionSolve,s,random);host.invoke(kYawnReactionWave,s,random);
 finished=host.invoke(kYawnReactionAdvanceMotion,s,random)!=0;
 if(blend)reactionBlend(s,units);return true;
}
bool advanceYawnReaction(YawnControlState &s,float units,CampaignRandom &random,YawnReactionHost &host){
 if(!(fabsf(s.swayPhase)<10000 && fabsf(s.damage.damageTotal)<1e9f && fabsf(s.targetDistanceSquared)<1e9f))return false;
 auto &hit=s.damage;
 if(hit.primary!=2 || hit.substate>3 || !(units>=0 && units<=3))return false;
 for(float value:{s.movementClock,s.localVelocity.x(),s.localVelocity.z(),s.bodyScale,s.bendLimit,s.headVoiceClock,s.headWaitClock})
  if(!(fabsf(value)<1e9f))return false;
 if(!std::isfinite(s.movementVoiceClock) || !validPoint(s.position) || !validPoint(s.path) ||
    !(fabsf(s.front.heading)<10000 && s.turnSpeed>=0 && s.turnSpeed<10000))return false;
 const uint reaction=hit.substate;
 // Reaction1 alone returns before setting common flags when no player exists.
 if(reaction==1 && !host.playerPresent())return true;
 s.commonFlags|=0x40000000;
 if(reaction>=2)hit.flags|=2;
 if(hit.phase==0){
  if(reaction<=1 && hit.attackCount)--hit.attackCount;
  uint motion=17,tail=3;uint32 flags=0x80000000;bool alternate=false;
  if(reaction==1){
   const float heading=host.playerHeading(s),angle=fabsf(heading);
   motion=14;
   if(angle>=.7853981852531433f && angle<=2.356194496154785f){motion=16;if(heading<=0)flags|=0x100;}
  }else if(reaction==2){
   const bool clear=host.invoke(kYawnReactionCanAdvance,s,random)!=0;
   alternate=clear && !(hit.health>0 && !(random.next()&1));
   motion=alternate ? 37:18;
  }else if(reaction==3){motion=20;tail=5;}
  host.invoke(kYawnReactionMotion,s,random,motion,0,flags,tail);
  if(reaction==2){if(alternate)hit.flags|=0x100000;else hit.flags&=~0x100000U;}
  host.invoke(kYawnReactionBindHead,s,random,reaction==0 ? 18:26);
  if(reaction==0)hit.flags&=~1U;else hit.flags|=1;
  if(reaction==2)hit.attackCount=random.nextByte()%3+2;
  ++hit.phase;
 }else if(hit.phase!=1)return true;
 if(reaction<=1){
  if(!advanceYawnTargetVelocity(s,0,units,random,host))return false;
  if(!steerYawnTowardsPath(s,units))return false;
 }else if(host.playerPresent()){
  s.movementClock+=units;
  if(s.movementClock>=1){s.movementClock-=1;s.localVelocity.z()*=.8500000238418579f;s.localVelocity.x()*=.8500000238418579f;}
 }
 bool finished;if(!advanceControlPose(s,units,random,host,finished))return false;
 host.invoke(kYawnReactionEffects,s,random,0);
 if(!advanceYawnMovementVoice(s,0,12,units,random,host))return false;
 if(reaction==2 && host.invoke(kYawnReactionMarker,s,random,0x20))host.invoke(kYawnReactionDust,s,random,0);
 // The source global visual-effects gate suppresses the marker query itself.
 if(reaction==3 && !host.effectsSuppressed() &&
    host.invoke(kYawnReactionMarker,s,random,4))host.invoke(kYawnOwnedEffect,s,random,4);
 if(finished){
  uint next=0;
  if(reaction!=0 && !(reaction==2 && (hit.flags&0x100000))){
   const bool clear=host.invoke(kYawnReactionCanAdvance,s,random)!=0;
   next=(!clear || (hit.health>0 && (random.next()&3))) ? 1:3;
  }
  reactionRecovery(s,next);
 }
 return true;
}
static void attackDecay(YawnControlState &s,float units,YawnReactionHost &host){
 if(host.playerPresent()){
  s.movementClock+=units;
  if(s.movementClock>=1){s.movementClock-=1;s.localVelocity.z()*=.8500000238418579f;s.localVelocity.x()*=.8500000238418579f;}
 }
}
static void attackTurn(YawnControlState &s,const Math::Vector3d &head,float units){
 const float change=boundedControlHeading(head,s.path,s.front.heading,reactionProduct(units,.04908738657832146f));
 s.front.heading=controlHeading(s.front.heading+change);
}
static float playerAngle(YawnControlState &s,YawnReactionHost &host){
 const auto head=host.bonePoint(s.damage.headBone);
 return boundedControlHeading(head,host.playerPoint(),s.front.heading,3.1415927410125732f);
}
static float planarSquared(const Math::Vector3d &a,const Math::Vector3d &b){
 const float z=a.z()-b.z(),x=a.x()-b.x();return reactionProduct(z,z)+reactionProduct(x,x);
}
bool advanceYawnIdle(YawnControlState &s,float units,CampaignRandom &random,YawnReactionHost &host){
 if(!(fabsf(s.swayPhase)<10000 && fabsf(s.damage.damageTotal)<1e9f && fabsf(s.targetDistanceSquared)<1e9f))return false;
 auto &hit=s.damage;
 if(hit.primary!=1 || hit.substate!=0 || !(units>=0 && units<=3))return false;
 for(float v:{s.movementClock,s.localVelocity.x(),s.localVelocity.y(),s.localVelocity.z(),s.bodyScale,s.bendLimit,
     s.headVoiceClock,s.headWaitClock,s.actionClock,s.idleClock,s.movePeriod,s.targetDistanceSquared,s.targetAngle,hit.stamina,s.lowHealthClock})if(!(fabsf(v)<1e9f))return false;
 if(!std::isfinite(s.movementVoiceClock) || !validPoint(s.position) || !validPoint(s.path) ||
    !(fabsf(s.front.heading)<10000 && s.turnSpeed>=0 && s.turnSpeed<10000))return false;
 if(!host.playerPresent())return true;
 s.commonFlags|=0x40000000;
 if(hit.phase==10 || hit.phase==11){
  if(hit.phase==10){
   s.front.heading=3.1415927410125732f;host.invoke(kYawnSetPhysicalHeading,s,random,0x40490fdb);
   host.invoke(kYawnReactionBindHead,s,random,18);host.invoke(kYawnReactionMotion,s,random,0,0,0,0);
   hit.flags&=~1U;++hit.phase;
  }
  bool finished;if(!advanceControlPose(s,units,random,host,finished,false))return false;
  hit.phase=0;s.actionClock-=units;return true;
 }
 if(!hit.phase){
  host.invoke(kYawnReactionBindHead,s,random,18);hit.flags&=~1U;
  s.actionClock=random.nextByte()%30+30;s.idleClock=random.nextByte()%150+225;
  if(hit.parameter){hit.parameter=0;hit.stamina=150;}
  ++hit.phase;s.movePeriod=48;
 }else if(hit.phase!=1)return true;
 host.invoke(kYawnReactionMotion,s,random,0,0,0,8);
 s.movePeriod+=units;if(s.movePeriod>=255)s.movePeriod=0;
 if(!advanceYawnTargetVelocity(s,(int32(s.movePeriod)&0x38)==0,units,random,host))return false;
 if(!steerYawnTowardsPath(s,units))return false;
 bool finished;if(!advanceControlPose(s,units,random,host,finished))return false;
 host.invoke(kYawnReactionEffects,s,random,0);
 if(!advanceYawnMovementVoice(s,0,12,units,random,host))return false;
 if(hit.setting==1){
  if(host.invoke(kYawnAttackSpecialGate,s,random) || s.targetDistanceSquared>=90000 || host.playerHealth()<=0 ||
     (hit.flags&0x200) || hit.stamina>0 || (hit.flags&0x100) || host.invoke(kYawnPlayerAction,s,random))return true;
  const uint32 bits=host.invoke(kYawnPlayerActionFrame,s,random);float frame;memcpy(&frame,&bits,4);
  if(!std::isfinite(frame) || fabsf(frame)>=1e9f)return false;
  if(int32(frame))return true;
  if(s.routeIndex>=3)reactionRecovery(s,10);else if(s.routeIndex==1)reactionRecovery(s,4);
  return true;
 }
 if(hit.health<=0){
  if((hit.flags&0x20) && planarSquared(s.position,Math::Vector3d(178.5f,0,-373.6000061035156f))<10000)s.commonFlags|=1;
  return true;
 }
 if((hit.flags&0x200) || host.playerHealth()<=0)return true;
 if(s.targetAngle<.19634954631328583f && s.targetDistanceSquared<52900 && hit.stamina<=0 && host.playerHealth()<340 &&
    host.playerPresent() && host.invoke(kYawnAttackPlayerArea,s,random,130) && s.lowHealthClock<=0){reactionRecovery(s,7);return true;}
 const float range=host.playerHealth()>=340 ? 122500.f:52900.f;
 if(s.targetDistanceSquared<range && hit.stamina<=0 && (hit.flags&0x1000)){
  if(s.targetAngle<.5235987901687622f){reactionRecovery(s,4);return true;}
  if(s.attackCounter){reactionRecovery(s,2);return true;}
 }
 advancePositive(s.idleClock,units);
 if(s.actionClock<=0){
  if(hit.setting!=1 && (s.attackCounter>1 || s.idleClock==0)){reactionRecovery(s,2);return true;}
 }else if(!(hit.flags&0x400) && (hit.flags&0x1000))advancePositive(s.actionClock,units);
 const auto tail=host.bonePoint(46);
 if(planarSquared(s.position,tail)<10000 || planarSquared(s.position,host.bonePoint(48))<10000)reactionRecovery(s,2);
 return true;
}
bool advanceYawnStaging(YawnControlState &s,float units,CampaignRandom &random,YawnReactionHost &host){
 auto &hit=s.damage;
 if(hit.primary!=1 || (hit.substate!=8 && hit.substate!=9) || !(units>=0 && units<=3))return false;
 for(float v:{s.actionClock,s.movementStep,s.bodyScale,s.bendLimit,s.position.x(),s.position.y(),s.position.z(),
     s.cachedPosition.x(),s.cachedPosition.y(),s.cachedPosition.z()})if(!(fabsf(v)<1e9f))return false;
 if(!std::isfinite(s.movementVoiceClock))return false;
 if(hit.substate==8){
  if(!hit.phase){
   host.invoke(kYawnHiddenPosition,s,random);
   host.invoke(kYawnReactionMotion,s,random,0,0,0,0);
   host.invoke(kYawnQueryFlags,s,random,0,0xffffffed);++hit.phase;
  }
 }else if(!hit.phase){
  hit.setting=0;s.position=s.cachedPosition=Math::Vector3d();host.invoke(kYawnResetEuler,s,random);
  host.invoke(kYawnReactionMotion,s,random,31,0,0,0);
  s.actionClock=hit.parameter ? 90.f:0.f;host.invoke(kYawnQueryFlags,s,random,0,0xffffffef);++hit.phase;
 }else if(hit.phase==1){
  if(s.actionClock>0){s.actionClock-=units;host.invoke(kYawnReactionMotion,s,random,31,0,0,0);}
  else{
   if(host.invoke(kYawnReactionAdvanceMotion,s,random))++hit.phase;
   if(!advanceYawnMovementVoice(s,2,12,units,random,host))return false;
  }
  s.bodyScale=.3499999940395355f;s.bendLimit=.4000000059604645f;host.invoke(kYawnReactionWave,s,random);
 }else if(hit.phase==2){
  s.position=Math::Vector3d(352.70001220703125f,0,211.3000030517578f);
  host.invoke(kYawnSetPhysicalHeading,s,random,0x3fc8f5c3);hit.flags&=~0x100U;
  for(float &angle:s.front.angles)angle=0;
  host.invoke(kYawnReactionMotion,s,random,0,0,0,0);host.invoke(kYawnQueryFlags,s,random,1,0x10);
  reactionRecovery(s,0);
 }
 host.invoke(kYawnReactionSample,s,random);return true;
}
bool advanceYawnMovement(YawnControlState &s,float units,CampaignRandom &random,YawnReactionHost &host){
 if(!(fabsf(s.swayPhase)<10000 && fabsf(s.damage.damageTotal)<1e9f && fabsf(s.targetDistanceSquared)<1e9f))return false;
 auto &hit=s.damage;
 if(hit.primary!=1 || hit.substate!=1 || !(units>=0 && units<=3))return false;
 for(float v:{s.movementClock,s.localVelocity.x(),s.localVelocity.y(),s.localVelocity.z(),s.bodyScale,s.bendLimit,
     s.headVoiceClock,s.headWaitClock,s.actionClock,s.actionEffectClock,s.targetDistanceSquared,s.bodyStartFrame,s.bodyBlendDuration,
     s.blendSwitchClock,s.leftEffectClock,s.rightEffectClock,hit.stamina})if(!(fabsf(v)<1e9f))return false;
 if(s.bodyBlend< -1000000 || s.bodyBlend>1000000 || !std::isfinite(s.movementVoiceClock) || !validPoint(s.position) || !validPoint(s.path) ||
    !(fabsf(s.front.heading)<10000 && fabsf(s.front.turn)<10000 && s.turnSpeed>=0 && s.turnSpeed<10000))return false;
 if(!host.playerPresent())return true;
 s.commonFlags|=0x40000000;
 if(!hit.phase){
  if(hit.parameter==1 || hit.parameter==2){
   const uint parameter=hit.parameter;
   if(parameter==2)hit.parameter=0;
   host.invoke(kYawnReactionMotion,s,random,parameter==1 ? 30:1,0,0,0);
   for(uint i=16;i<49;++i)s.front.angles[i]=0;
   hit.headBone=0;host.invoke(kYawnMovementHeading,s,random);
   s.localVelocity=Math::Vector3d();hit.flags|=1;s.turnSpeed=s.movementClock=0;
   hit.headBone=26;hit.stamina=150;hit.parameter=0;
   host.invoke(kYawnReactionSample,s,random);return true;
  }
  s.actionClock=random.nextByte()%60+60;
  const bool far=s.targetDistanceSquared>=160000;
  if(far)hit.flags&=~0x40000U;else hit.flags|=0x40000;
  s.bodyMotionA=far ? 5:4;s.bodyMotionB=far ? 13:12;
  host.invoke(kYawnReactionBindHead,s,random,26);hit.flags|=0x8001;++hit.phase;
  s.actionEffectClock=0;s.bodyStartFrame=7;s.bodyBlendDuration=8;s.bodyBlend=0;s.blendSwitchClock=15;
 }else if(hit.phase!=1)return true;
 if(s.blendSwitchClock>0){
  s.blendSwitchClock-=units;
  if(s.blendSwitchClock<=0){
   s.blendSwitchClock=0;
   if(!(hit.flags&0x8000)){
    if(s.targetDistanceSquared>160000){hit.flags|=0x8000;s.blendSwitchClock=120;}
   }else if(s.targetDistanceSquared<160000 && s.actionEffectClock<10){hit.flags&=~0x8000U;s.blendSwitchClock=90;}
  }
 }
 if(hit.flags&0x8000){
  s.bodyBlend=int32(float(s.bodyBlend)-reactionProduct(reactionProduct(float(s.bodyBlend),.1f),units));
  if(s.bodyBlend<=1)s.bodyBlend=0;
 }else{
  s.bodyBlend=int32(reactionProduct(float(s.bodyBlend),.8999999761581421f)+reactionProduct(units,25.5f));
  if(s.bodyBlend>=254){s.bodyBlend=255;hit.flags|=0x2000;}
 }
 s.bodyControllerWeight=byte(s.bodyBlend);
 host.invoke(kYawnMovementBlend,s,random,s.bodyMotionA,s.bodyMotionB,uint32(int32(s.bodyStartFrame)),uint32(int32(s.bodyBlendDuration)));
 // Original487190 unconditionally returns0. Its caller's nonzero-return
 // pair-switch branch cannot run; distance alone must not change the pair.
 if(host.invoke(kYawnAttackMotionWindow,s,random,8)){if(!advanceYawnTargetVelocity(s,0,units,random,host))return false;}
 else attackDecay(s,units,host);
 if(!steerYawnTowardsPath(s,units))return false;
 bool finished;if(!advanceControlPose(s,units,random,host,finished))return false;
 host.invoke(kYawnReactionEffects,s,random,0);
 if(!advanceYawnMovementVoice(s,0,12,units,random,host))return false;
 if(!s.bodyBlend){
  float *clocks[]={&s.leftEffectClock,&s.rightEffectClock};
  for(uint side=0;side<2;++side){
   if(*clocks[side]<=0){*clocks[side]=random.nextByte()%60+30;host.invoke(kYawnMovementOffsetEffect,s,random,side);}
   else *clocks[side]-=units;
  }
  if(s.actionEffectClock<=0){s.actionEffectClock=random.nextByte()%120+60;host.invoke(kYawnOwnedEffect,s,random,host.effectsSuppressed() ? 2:5);}
  else s.actionEffectClock-=units;
 }
 if(hit.health<=0){if(host.invoke(kYawnReactionCanAdvance,s,random))reactionRecovery(s,3);return true;}
 const auto head=host.bonePoint(hit.headBone),player=host.playerPoint();
 const float distance=planarSquared(head,player);
 const float angle=fabsf(boundedControlHeading(head,player,s.front.heading,3.1415927410125732f));
 if(s.actionClock>0){
  s.actionClock-=units;
  if(s.actionClock<=0){
   s.actionClock=0;
   const bool clear=host.invoke(kYawnReactionCanAdvance,s,random)!=0;
   if((clear && ((angle>.7853981852531433f && distance<90000) || distance>90000)) ||
      (s.followupCount>1 && s.targetDistanceSquared>90000 && host.invoke(kYawnReactionCanAdvance,s,random))){reactionRecovery(s,3);return true;}
   if((hit.flags&0x1000) && s.followupCount<2 && angle<1.5707963705062866f){reactionRecovery(s,host.playerHealth()>=790 ? 11:6);return true;}
  }
 }
 if(hit.stamina>0 || host.playerHealth()<1 || !(hit.flags&0x1000) || distance>=62500 || angle>=1.7453293800354004f)return true;
 const auto currentHead=host.bonePoint(hit.headBone);
 const float combined=controlHeading(s.front.turn+s.front.heading);
 const float adjusted=fabsf(boundedControlHeading(currentHead,host.playerPoint(),combined,3.1415927410125732f));
 // Assembly5cf8a9 uses saved absolute heading, then saved squared distance.
 // The decompiler's unaff_EBX and final angle/distance operands are wrong.
 if(adjusted>=.2617993950843811f && (angle>1.2566370964050293f || distance>=22500))return true;
 reactionRecovery(s,5);return true;
}
bool advanceYawnAttack(YawnControlState &s,float units,CampaignRandom &random,YawnReactionHost &host){
 if(!(fabsf(s.swayPhase)<10000 && fabsf(s.damage.damageTotal)<1e9f && fabsf(s.targetDistanceSquared)<1e9f))return false;
 auto &hit=s.damage;const uint action=hit.substate;
 if(hit.primary!=1 || !((action>=2 && action<=7) || action==10 || action==11) || !(units>=0 && units<=3))return false;
 for(float v:{s.movementClock,s.localVelocity.x(),s.localVelocity.z(),s.bodyScale,s.bendLimit,s.headVoiceClock,s.headWaitClock,s.actionClock,s.actionEffectClock,s.targetDistanceSquared})if(!(fabsf(v)<1e9f))return false;
 if(!std::isfinite(s.movementVoiceClock) || !validPoint(s.position) || !validPoint(s.path) || !(fabsf(s.front.heading)<10000 && s.turnSpeed>=0 && s.turnSpeed<10000))return false;
 if((action==2 || action==4 || action==5 || action==7) && !host.playerPresent())return true;
 if(action==7){hit.flags|=0x46;s.commonFlags&=~0x40000000U;}
 else {s.commonFlags|=0x40000000;if(action==6 || action==11)hit.flags|=0x800;else hit.flags|=(action==4 || action==5 || action==10) ? 0x400002:2;}
 if(hit.phase==0){
  uint motion=0,startFrame=0,blendDuration=8,head=26;uint32 flags=0;
  switch(action){
  case 2:motion=2;startFrame=5;break;
  case 3:motion=3;startFrame=5;flags=0x10;break;
  case 4:{
   hit.flags&=~0x80000U;
   const bool area=host.invoke(kYawnAttackPlayerArea,s,random,100)!=0;
   if(area || s.targetDistanceSquared>=40000 || hit.setting==1){const bool special=!(random.next()&3);motion=special ? 8:33;startFrame=special ? 0:3;}
   else {const bool special=!(random.next()&1);motion=special ? 35:11;head=special ? 26:22;startFrame=3;if(special)hit.flags|=0x80000;}
   flags=0x10;break;
  }
  case 5:{
   const auto point=host.bonePoint(hit.headBone);const float distance=planarSquared(point,host.playerPoint());
   const float heading=playerAngle(s,host),angle=fabsf(heading);flags=0x80000010;startFrame=3;
   if(distance>=40000 || host.invoke(kYawnAttackPlayerArea,s,random,100) || angle>=1.5707963705062866f){
    if(angle>=.39269909262657166f || !(random.next()&3)){motion=7;if(heading>=0)flags|=0x100;}
    else motion=(random.next()&1) ? 6:36;
   }else motion=34;
   break;
  }
  case 6:motion=9;startFrame=3;flags=0x80000000;break;
  case 7:motion=10;flags=0x80000010;blendDuration=3;break;
  case 10:motion=11;flags=0x80000000;blendDuration=3;head=22;break;
  case 11:motion=19;startFrame=3;flags=0x80000000;break;
  }
  host.invoke(kYawnReactionMotion,s,random,motion,startFrame,flags,blendDuration);
  host.invoke(kYawnReactionBindHead,s,random,head);
  if(action==4){
   if(motion==35 || motion==11)hit.flags|=0x200000;else hit.flags&=~0x200000U;
   ++s.attackCounter;
  }
  hit.flags|=1;
  if(action==2)host.invoke(kYawnReactionVoiceCue,s,random,((~random.next())&1)+32);
  if(action==5)++s.attackCounter;
  if(action==4 || action==10){if(!host.effectsSuppressed())host.invoke(kYawnOwnedEffect,s,random,6);}
  if(action==10)++s.attackCounter;
  if(action==6 || action==11)++s.followupCount;
  if(action==7){hit.flags|=0x10;host.invoke(kYawnAttackLatch,s,random,19,0,1);}
  if(action==11){s.actionEffectClock=0;host.invoke(kYawnOwnedEffect,s,random,20);}
  ++hit.phase;
  if(action==3){s.actionClock=60;s.attackCounter=0;}
  if(action==4 || action==10){s.followupCount=0;s.actionClock=60;}
  if(action==5){s.followupCount=1;s.actionClock=60;}
  if(action==7)s.actionClock=27;
 }else if(hit.phase!=1)return true;
 if(action==7 && s.actionClock>0){s.actionClock-=units;if(s.actionClock<=0){s.actionClock=0;if(hit.headBone<48)host.invoke(kYawnReactionBindHead,s,random,hit.headBone+1);}}
 if(action==4 || action==10){
  const auto head=host.bonePoint(hit.headBone);
  if(hit.setting==1 || host.invoke(action==4 ? kYawnAttackMotionWindow:kYawnReactionMarker,s,random,2))attackTurn(s,head,units);
 }else if(action==5){
  if(host.invoke(kYawnReactionMarker,s,random,2)){const auto head=host.bonePoint(hit.headBone);attackTurn(s,head,units);}
  if(host.invoke(kYawnReactionMarker,s,random,0x40))hit.flags|=0x10008;
 }
 if(action==4){if(!advanceYawnTargetVelocity(s,2,units,random,host))return false;}
 else if(action!=10)attackDecay(s,units,host);
 if((action==2 || action==3) && !steerYawnTowardsPath(s,units))return false;
 bool finished;if(!advanceControlPose(s,units,random,host,finished))return false;
 host.invoke(kYawnReactionEffects,s,random,action==7 ? 1:0);
 if(action==2 || action==3 || action==7)if(!advanceYawnMovementVoice(s,0,12,units,random,host))return false;
 if(action==3){if(host.invoke(kYawnReactionMarker,s,random,0x20))host.invoke(kYawnReactionDust,s,random,1);if(finished)reactionRecovery(s,0);return true;}
 if(action==6){if(!host.effectsSuppressed() && host.invoke(kYawnReactionMarker,s,random,4))host.invoke(kYawnOwnedEffect,s,random,4);if(finished)reactionRecovery(s,1);return true;}
 if(action==11){if(finished)reactionRecovery(s,1);return true;}
 if(action==7){
  if(host.invoke(kYawnReactionMarker,s,random,0x10)){
   host.invoke(kYawnAttackImpact,s,random,0x3f800000,1);
   host.invoke(kYawnAttackCaptureDamage,s,random,0,0,2);
   host.invoke(kYawnAttackPlayerSound,s,random,0,0,4);
  }return true;
 }
 if(action==2){
  if(finished){const float angle=fabsf(playerAngle(s,host));const uint32 choice=random.next();uint next=1;
   if((choice&1) && (hit.flags&0x1000) && s.followupCount<2 && angle<1.5707963705062866f)next=host.playerHealth()>=790 ? 11:6;
   reactionRecovery(s,next);return true;}
  if(!host.effectsSuppressed() && host.invoke(kYawnReactionMarker,s,random,4))host.invoke(kYawnOwnedEffect,s,random,4);
  if(host.invoke(kYawnReactionMarker,s,random,1))host.invoke(kYawnOwnedEffect,s,random,7);
  return true;
 }
 if(action==4){
  if(!host.effectsSuppressed() && host.invoke(kYawnReactionMarker,s,random,4))host.invoke(kYawnOwnedEffect,s,random,4);
  if(host.invoke(kYawnReactionMarker,s,random,0x20))host.invoke(kYawnReactionDust,s,random,(hit.flags&0x200000)!=0);
  if(!host.invoke(kYawnAttackSpecialGate,s,random)){
   if(host.invoke(kYawnReactionMarker,s,random,1))host.invoke(kYawnAttackContact,s,random,0);
   if(finished){hit.stamina=random.nextByte()%60+90;if(hit.setting==1)hit.stamina=random.nextByte()%15+15;reactionRecovery(s,(hit.flags&0x80000)!=0);}
  }return true;
 }
 if(action==10){
  if(host.invoke(kYawnReactionMarker,s,random,1))host.invoke(kYawnAttackContact,s,random,2);
  if(finished){hit.stamina=random.nextByte()%60+90;uint next=0;if(hit.setting==1)hit.stamina=random.nextByte()%15+15;else if(!(random.next()&3))next=2;reactionRecovery(s,next);}return true;
 }
 // Action5's marker/contact path can alter followupCount before recovery.
 if(host.invoke(kYawnReactionMarker,s,random,0x20))host.invoke(kYawnReactionDust,s,random,0);
 if(host.invoke(kYawnReactionMarker,s,random,1) && host.invoke(kYawnAttackContact,s,random,0))s.followupCount=0;
 if(!host.effectsSuppressed() && host.invoke(kYawnReactionMarker,s,random,4))host.invoke(kYawnOwnedEffect,s,random,4);
 if(finished){
  hit.stamina=random.nextByte()%60+90;const float angle=fabsf(playerAngle(s,host));const uint32 choice=random.next();
  if(!(choice&3) && (hit.flags&0x1000) && s.followupCount<2 && angle<1.5707963705062866f){reactionRecovery(s,host.playerHealth()>=790 ? 11:6);return true;}
  if(!(random.next()&3) && host.invoke(kYawnReactionCanAdvance,s,random) && s.targetDistanceSquared>90000){reactionRecovery(s,3);return true;}
  reactionRecovery(s,1);host.invoke(kYawnReactionVoiceCue,s,random,(random.next()&1) ? 32:33);
 }
 return true;
}
bool advanceYawnPrimary1Action(YawnControlState &s,float units,CampaignRandom &random,YawnReactionHost &host){
 if(s.damage.primary!=1)return false;
 switch(s.damage.substate){
 case 0:return advanceYawnIdle(s,units,random,host);
 case 1:return advanceYawnMovement(s,units,random,host);
 case 8:case 9:return advanceYawnStaging(s,units,random,host);
 default:return advanceYawnAttack(s,units,random,host);
 }
}
} }
