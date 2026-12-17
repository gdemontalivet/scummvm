/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/beeactions.h"
#include "common/array.h"
namespace Reevengi { namespace HD {
class BeeActionTestOwner:public BeeOwner {
 public:
 Common::Array<BeeCall> calls;bool playerPresent=true,finished=false,captured=false,marker=false,segment=false,allowedSound=false,fail=false,applied=false;
 uint playerHealth=800,room=0x20a,camera=0,peerCount=0,peerIndex=0,randomIndex=0,motion[2]={3,4};float headingValue=.25f,angleValue=.5f,distance=400;
 Math::Vector3d playerPosition=Math::Vector3d(12,0,30),joint=Math::Vector3d(12,150,30),prediction=Math::Vector3d(20,20,20);
 bool call(BeeState &s,const BeeCall &q,BeeReply &r)override{
  calls.push_back(q);if(fail)return false;
  switch(q.operation){
  case kBeePlayer:r.present=playerPresent;r.a=playerHealth;r.p=playerPosition;break;
  case kBeeStageRoom:r.a=room;r.b=camera;break;
  case kBeeRoomIdentity:r.a=room;break;
  case kBeeMotionId:r.a=motion[q.a?1:0];break;
  case kBeeAssignPrimary:motion[0]=q.a;s.currentMotion1004=q.a;break;
  case kBeeAssignBlend:motion[0]=q.a;motion[1]=q.b;break;
  case kBeePrimaryFinished:case kBeeSecondaryFinished:case kBeeMotionTick:r.a=finished;break;
  case kBeeReadAngles:r.p=s.angles;break;
  case kBeeSetYaw:s.angles.y()=q.x;break;
  case kBeeAngleBetween:r.x=angleValue;break;
  case kBeeBoundedHeading:r.x=headingValue;break;
  case kBeeDistanceSquared:r.x=distance;break;
  case kBeeSinCos:r.x=.5f;r.y=.75f;break;
  case kBeePlayerJoint:r.p=joint;break;
  case kBeeRouteCached:case kBeePrediction:r.p=prediction;break;
  case kBeeRandomByte:r.a=(randomIndex++*37+11)&255;break;
  case kBeeRandomGlobal:r.a=2;break;
  case kBeeCaptureActive:r.a=captured;break;
  case kBeeModelMarker:r.a=marker;break;
  case kBeeCaptureDamage:r.a=q.a;break;
  case kBeeApplyPlayerDamage:r.a=applied;break;
  case kBeeSoundTimer:case kBeeChanceSound:r.a=allowedSound;break;
  case kBeeSegment:r.a=segment;r.p=Math::Vector3d(80,90,100);r.q=Math::Vector3d(1,0,0);break;
  case kBeeIdentityRead:r.a=12;break;
  case kBeePeerStart:peerIndex=0;r.present=peerIndex<peerCount;r.b=12;r.c=0;r.d=400;break;
  case kBeePeerNext:++peerIndex;r.present=peerIndex<peerCount;r.b=12;r.c=0;r.d=400;break;
  case kBeePeerFlags:r.a=1;break;
  case kBeePartDefinitions:s.health=400;break;
  default:break;
  }return true;
 }
 uint count(BeeOperation op)const{uint n=0;for(const auto &q:calls)n+=q.operation==op;return n;}
};
static BeeState beeActionFixture(uint action,uint phase=0,uint subphase=0){BeeState s;s.primary=1;s.action=action;s.phase=phase;s.subphase=subphase;s.frameStep=1;s.speedScale=1;s.position=Math::Vector3d(10,100,20);s.angles=Math::Vector3d(0,.5f,0);s.health=s.maxHealth=600;s.w1494=0xffffffffU;s.heightOffset=70;s.seed1682=27;s.verticalVelocity=2;s.verticalPrevious=1;s.forwardVelocity=5;s.forwardPrevious=4;s.timer1684=20;s.flags1444=1;s.queryFlags=0xffffffffU;s.primaryFrame1018=10;s.secondaryFrame1048=3;s.currentMotion1004=3;return s;}
} }
class HDBeeActionsTestSuite:public CxxTest::TestSuite {
public:
 void testEmitterWaitsForRealPeerLimitThenUsesFourRandomSamples(){using namespace Reevengi::HD;auto s=beeActionFixture(3);BeeActionTestOwner o;o.peerCount=8;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.phase,0U);TS_ASSERT_EQUALS(s.health,0);TS_ASSERT_EQUALS(o.count(kBeePeerFlags),8U);o.calls.clear();o.peerCount=7;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(o.randomIndex,4U);TS_ASSERT_EQUALS(s.health,400);o.finished=true;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.action,0U);TS_ASSERT(s.queryFlags&4);}
 void testThreeAuthoredEmergenceSettingsUseTheirActualTimersAndMotions(){using namespace Reevengi::HD;for(uint setting=6;setting<=8;++setting){auto s=beeActionFixture(8);s.setting=setting;s.flags1444=0;BeeActionTestOwner o;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.phase,0U);TS_ASSERT(!(s.queryFlags&4));s.flags1444|=1;TS_ASSERT(advanceBeeAction(s,o));if(setting==7){TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(s.timer1684,44.f);s.timer1684=0;TS_ASSERT(advanceBeeAction(s,o));}TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(o.motion[0],setting==6?32U:setting==7?33U:16U);o.finished=true;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.phase,3U);TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.action,0U);TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT(s.flags1444&2);TS_ASSERT(!(s.flags1444&0x100));}}
 void testFemaleStingUsesPlayerJointFlightAndNeverDirectClipSeven(){using namespace Reevengi::HD;auto s=beeActionFixture(7);s.position.y()=220;BeeActionTestOwner o;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(o.count(kBeePlayerJoint),1U);TS_ASSERT_EQUALS(o.motion[0],3U);TS_ASSERT_EQUALS(o.count(kBeeLatch),0U);s.position.y()=0;o.calls.clear();TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(o.count(kBeeAssignPrimary),0U);TS_ASSERT_EQUALS(o.count(kBeeSecondaryFinished),1U);}
 void testOrdinaryAttackPreservesOriginalLethalAndNonlethalDamageBranches(){using namespace Reevengi::HD;auto s=beeActionFixture(1,1);BeeActionTestOwner o;o.marker=true;o.playerHealth=50;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(o.count(kBeeLatch),1U);TS_ASSERT_EQUALS(o.count(kBeeCaptureDamage),1U);TS_ASSERT_EQUALS(o.count(kBeeApplyPlayerDamage),0U);s=beeActionFixture(1,1);s.scale=Math::Vector3d(.45f,.45f,.45f);o.calls.clear();o.applied=true;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(o.count(kBeeApplyPlayerDamage),1U);TS_ASSERT_EQUALS(o.count(kBeeKnockback),1U);TS_ASSERT(s.queryFlags&0x80000000U);}
 void testObstructionTransitionUsesActualContactAndNormalBeforeAttachedPause(){using namespace Reevengi::HD;auto s=beeActionFixture(2);BeeActionTestOwner o;o.segment=true;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(s.subphase,0U);TS_ASSERT(!(s.queryFlags&4));TS_ASSERT_EQUALS(s.position.x(),77.f);o.finished=true;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.subphase,1U);TS_ASSERT(s.flags1444&0x100);s.timer1684=0;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.subphase,2U);TS_ASSERT(!(s.flags1444&0x100));TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.action,0U);TS_ASSERT(s.queryFlags&4);}
 void testMissingPlayerAndUnsupportedOwnerDoNotInventCompletion(){using namespace Reevengi::HD;for(uint action:{1U,5U,6U,7U}){auto s=beeActionFixture(action);const auto before=s;BeeActionTestOwner o;o.playerPresent=false;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.phase,before.phase);TS_ASSERT_EQUALS(s.position,before.position);o.fail=true;TS_ASSERT(!advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.phase,before.phase);TS_ASSERT_EQUALS(s.position,before.position);}}
 void testIdleVariantsHonorOriginalCameraAndStrikeAttemptGates(){using namespace Reevengi::HD;auto s=beeActionFixture(4);BeeActionTestOwner o;o.room=0x405;o.camera=2;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(o.calls.size(),2U);TS_ASSERT(!(s.queryFlags&12));s=beeActionFixture(5);o=BeeActionTestOwner();TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.action,6U);s=beeActionFixture(6,1,1);s.w1690=3;o=BeeActionTestOwner();o.finished=true;TS_ASSERT(advanceBeeAction(s,o));TS_ASSERT_EQUALS(s.action,4U);TS_ASSERT(!(s.flags1444&1));}
};
