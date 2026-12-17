/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/beecombat.h"
using namespace Reevengi::HD;
class BeeCombatTestSuite:public CxxTest::TestSuite {
 class Owner:public BeeOwner {
 public:
  bool player=true,complete=false,near=false,area=false;uint playerMode=0,counter=4,rng=8,stage=0;
  uint calls=0,randomDraws=0,damageCalls=0,feedback=0,defeats=0,notifies=0,effects=0,lastSound=0,lastKind=0,lastFlash=0;
  bool call(BeeState &s,const BeeCall &r,BeeReply &q)override{
   ++calls;q=BeeReply();switch(r.operation){
   case kBeePlayer:q.present=player;break;
   case kBeePlayerSex:q.a=playerMode;break;
   case kBeeDamageSubtract:++randomDraws;++damageCalls;s.health-=int32(r.a);break;
   case kBeeFeedback:++feedback;lastKind=r.a;lastFlash=r.d;break;
   case kBeeMarkDefeat:++defeats;break;
   case kBeeNotify:++notifies;break;
   case kBeeSinCos:q.x=sinf(r.x);q.y=cosf(r.x);break;
   case kBeeReadAngles:q.p=s.angles;break;
   case kBeeSetYaw:s.angles.y()=r.x;break;
   case kBeeRandomSigned:counter+=r.a;q.a=counter;break;
   case kBeeRandomByte:++randomDraws;q.a=rng;break;
   case kBeeEnsureMotion:q.a=complete;s.currentMotion1004=r.a;break;
   case kBeeAssignPrimary:s.currentMotion1004=r.a;break;
   case kBeePrimaryFinished:q.a=complete;break;
   case kBeeStageRoom:q.a=stage;break;
   case kBeeArea:q.a=area;break;
   case kBeeNearPlayer:q.a=near;break;
   case kBeeSound:lastSound=r.a;break;
   case kBeeEffect:++effects;break;
   case kBeeQuerySet:case kBeeQueryClear:break;
   default:return false;
   }return true;
  }
 };
 public:
 void testBiasedSourceHealthUsesFullLowWordAndKeepsInvalidOutput(){
  uint hp=0,other=0;
  TS_ASSERT(beeHealthFromRandom(0,0,true,0,hp));TS_ASSERT_EQUALS(hp,400U);
  TS_ASSERT(beeHealthFromRandom(0,0,true,32768,hp));TS_ASSERT_EQUALS(hp,600U);
  TS_ASSERT(beeHealthFromRandom(0,0,true,65535,hp));TS_ASSERT_EQUALS(hp,800U);
  TS_ASSERT(beeHealthFromRandom(0,0,true,255,hp));TS_ASSERT(hp<500U);
  TS_ASSERT(beeHealthFromRandom(0,0,true,0x123400ff,other));TS_ASSERT_EQUALS(hp,other);
  TS_ASSERT(beeHealthFromRandom(0,3,true,65535,hp));TS_ASSERT_EQUALS(hp,400U);
  TS_ASSERT(!beeHealthFromRandom(3,0,true,0,hp));TS_ASSERT_EQUALS(hp,400U);
  TS_ASSERT(!beeHealthFromRandom(0,4,true,0,hp));TS_ASSERT_EQUALS(hp,400U);
 }
 void testOriginalSampledHealthAndVeryEasyScaling(){
  uint hp=0;TS_ASSERT(beeHealthFromSample(0,0,false,0,hp));TS_ASSERT_EQUALS(hp,200U);TS_ASSERT(beeHealthFromSample(0,1,false,255,hp));TS_ASSERT_EQUALS(hp,600U);
  TS_ASSERT(beeHealthFromSample(1,2,true,255,hp));TS_ASSERT_EQUALS(hp,600U);TS_ASSERT(beeHealthFromSample(2,3,true,0,hp));TS_ASSERT_EQUALS(hp,300U);TS_ASSERT(beeHealthFromSample(0,3,true,255,hp));TS_ASSERT_EQUALS(hp,400U);
  const uint before=hp;TS_ASSERT(!beeHealthFromSample(3,0,true,0,hp));TS_ASSERT_EQUALS(hp,before);TS_ASSERT(!beeHealthFromSample(0,0,true,256,hp));TS_ASSERT_EQUALS(hp,before);
 }
 void testOriginalWeaponDamageClassesAndOverride(){
  TS_ASSERT_EQUALS(beeWeaponDamage(1,0),250U);TS_ASSERT_EQUALS(beeWeaponDamage(2,0),300U);TS_ASSERT_EQUALS(beeWeaponDamage(4,0),600U);TS_ASSERT_EQUALS(beeWeaponDamage(8,0),750U);
  TS_ASSERT_EQUALS(beeWeaponDamage(15,0),300U);TS_ASSERT_EQUALS(beeWeaponDamage(17,0),0U);TS_ASSERT_EQUALS(beeWeaponDamage(~0U,4),99999U);
 }
 void testQueuedHitRequiresPlayerAndRetainsNoHit(){
  BeeState s;s.health=700;s.w13dc=2;s.w13d8=8;Owner o;o.player=false;TS_ASSERT(consumeBeeHit(s,o));TS_ASSERT_EQUALS(s.health,700);TS_ASSERT_EQUALS(s.w13dc,2U);TS_ASSERT_EQUALS(s.w13d8,8U);TS_ASSERT_EQUALS(o.calls,1U);
  o.player=true;s.w13dc=0;TS_ASSERT(consumeBeeHit(s,o));TS_ASSERT_EQUALS(o.calls,2U);TS_ASSERT_EQUALS(o.damageCalls,0U);
 }
 void testHandgunHitEntersRecoilAndKnifeUsesPlayerMode(){
  BeeState s;s.health=700;s.w13dc=2;Owner o;TS_ASSERT(consumeBeeHit(s,o));TS_ASSERT_EQUALS(s.health,400);TS_ASSERT_EQUALS(s.primary,2U);TS_ASSERT_EQUALS(s.action,0U);TS_ASSERT_EQUALS(s.w13d8,1U);TS_ASSERT_EQUALS(s.w13dc,0U);TS_ASSERT_EQUALS(s.queryFlags&4,4U);TS_ASSERT_EQUALS(o.feedback,1U);TS_ASSERT_EQUALS(o.randomDraws,1U);
  s.health=700;s.w13dc=1;o.playerMode=1;TS_ASSERT(consumeBeeHit(s,o));TS_ASSERT_EQUALS(s.health,550);TS_ASSERT_EQUALS(o.lastSound,18U);TS_ASSERT_EQUALS(o.lastKind,0U);
 }
 void testSettingFourSpecialHitIsSilentAndConsumesRng(){
  BeeState s;s.health=700;s.setting=4;s.w13dc=15;s.primary=1;s.action=4;Owner o;TS_ASSERT(consumeBeeHit(s,o));TS_ASSERT_EQUALS(s.health,700);TS_ASSERT_EQUALS(s.action,4U);TS_ASSERT_EQUALS(o.feedback,0U);TS_ASSERT_EQUALS(o.randomDraws,1U);TS_ASSERT_EQUALS(s.w13d8,0U);
  s.w13dc=2;TS_ASSERT(consumeBeeHit(s,o));TS_ASSERT_EQUALS(s.health,-9299);TS_ASSERT_EQUALS(s.primary,1U);TS_ASSERT_EQUALS(s.action,3U);TS_ASSERT_EQUALS(o.notifies,1U);
 }
 void testSwarmPowerHitRecyclesWithManagerCount(){
  BeeState s;s.health=700;s.setting=3;s.w13dc=8;Owner o;TS_ASSERT(consumeBeeHit(s,o));TS_ASSERT_EQUALS(s.health,-50);TS_ASSERT_EQUALS(s.primary,1U);TS_ASSERT_EQUALS(s.action,3U);TS_ASSERT_EQUALS(s.scale.x(),1.75f);TS_ASSERT_EQUALS(o.counter,5U);TS_ASSERT_EQUALS(o.notifies,1U);TS_ASSERT_EQUALS(o.randomDraws,1U);
  s.w13dc=10;TS_ASSERT(consumeBeeHit(s,o));TS_ASSERT_EQUALS(s.scale.x(),1.f);TS_ASSERT_EQUALS(o.lastKind,16U);TS_ASSERT_EQUALS(o.lastFlash,1U);TS_ASSERT_EQUALS(o.counter,6U);
 }
 void testDamageDampsFallsAndOnlyResolvesOnActualMovement(){
  BeeState s;s.health=100;s.frameStep=1;s.speedScale=1;s.forwardVelocity=.25f;s.position=Math::Vector3d(0,120,0);s.w13d8=1;Owner o;
  TS_ASSERT(advanceBeeDamage(s,o));TS_ASSERT_EQUALS(s.forwardPrevious,.25f);TS_ASSERT_EQUALS(s.forwardVelocity,0.f);TS_ASSERT_EQUALS(s.w13d8,1U);TS_ASSERT(s.position.y()<120);TS_ASSERT_EQUALS(s.primary,0U);
  s.velocity1170=Math::Vector3d(1,0,0);s.setting=4;TS_ASSERT(advanceBeeDamage(s,o));TS_ASSERT_EQUALS(s.primary,1U);TS_ASSERT_EQUALS(s.action,4U);TS_ASSERT_EQUALS(s.w13d8,0U);TS_ASSERT_EQUALS(o.lastSound,8U);
  s.health=-10;o.stage=0x408;o.area=true;TS_ASSERT(advanceBeeDamage(s,o));TS_ASSERT_EQUALS(s.health,1);TS_ASSERT_EQUALS(s.primary,1U);TS_ASSERT_EQUALS(s.action,0U);TS_ASSERT_EQUALS(o.defeats,1U);
 }
 void testDeathMotionStagesAndNearbyFinalization(){
  BeeState s;s.health=0;s.primary=3;s.queryFlags=~0U;Owner o;
  TS_ASSERT(advanceBeeDeath(s,o));TS_ASSERT_EQUALS(s.b16f0,1U);TS_ASSERT_EQUALS(s.currentMotion1004,22U);TS_ASSERT_EQUALS(s.action,0U);TS_ASSERT_EQUALS(o.notifies,1U);TS_ASSERT_EQUALS(s.queryFlags&12,0U);
  o.complete=true;TS_ASSERT(advanceBeeDeath(s,o));TS_ASSERT_EQUALS(o.notifies,1U);TS_ASSERT_EQUALS(s.action,1U);
  TS_ASSERT(advanceBeeDeath(s,o));TS_ASSERT_EQUALS(s.action,2U);TS_ASSERT_EQUALS(s.currentMotion1004,23U);
  TS_ASSERT(advanceBeeDeath(s,o));TS_ASSERT_EQUALS(s.action,3U);TS_ASSERT_EQUALS(s.currentMotion1004,24U);TS_ASSERT_EQUALS(o.effects,0U);
  TS_ASSERT(advanceBeeDeath(s,o));TS_ASSERT_EQUALS(s.currentMotion1004,28U);TS_ASSERT_DELTA(s.angles.y(),-2.094395160675049f,.000001f);
  o.near=true;TS_ASSERT(advanceBeeDeath(s,o));TS_ASSERT_EQUALS(o.effects,1U);TS_ASSERT_EQUALS(o.randomDraws,1U);TS_ASSERT_EQUALS(o.lastSound,35U);TS_ASSERT_EQUALS(s.queryFlags&34,0U);
 }
};
