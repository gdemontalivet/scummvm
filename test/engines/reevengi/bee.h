/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/bee.h"
#include "common/array.h"
#include <limits>
using namespace Reevengi::HD;
class BeeTestSuite:public CxxTest::TestSuite {
 class Owner:public BeeOwner {public:bool player=true,line=false,query=true;uint fail=0,random=0,areaCalls=0;uint motion[2]={3,4};float distance=20000,angle=.25f;Math::Vector3d target=Math::Vector3d(100,100,100);Common::Array<BeeCall> calls;
 bool call(BeeState &s,const BeeCall &c,BeeReply &r)override{calls.push_back(c);r=BeeReply();if(fail==c.operation)return false;
  switch(c.operation){case kBeePlayer:r.present=player;r.a=1400;r.p=Math::Vector3d();break;case kBeePrediction:r.p=target;break;case kBeeReadAngles:r.p=s.angles;break;case kBeeSetYaw:s.angles.y()=c.x;break;case kBeeBoundedHeading:r.x=angle;break;case kBeeDistanceSquared:r.x=distance;break;case kBeeSinCos:r.x=0;r.y=1;break;
  case kBeeMotionId:r.a=motion[c.a];break;case kBeeAssignPrimary:motion[0]=c.a;motion[1]=4;s.currentMotion1004=c.a;break;case kBeeAssignBlend:motion[0]=c.a;motion[1]=c.b;s.currentMotion1004=c.a;break;
  case kBeeRandomByte:r.a=++random;break;case kBeeHealth:s.health=s.maxHealth=566;break;case kBeeQuerySet:s.queryFlags|=c.a;break;case kBeeQueryClear:s.queryFlags&=c.a;break;case kBeeQueryTest:r.a=query;break;
  case kBeeSegment:r.a=line;r.p=Math::Vector3d(10,20,30);break;case kBeeHeightArea:++areaCalls;r.a=areaCalls==1;break;
  default:break;}return true;
 }
 uint count(BeeOperation operation)const{uint n=0;for(const auto &r:calls)n+=r.operation==operation;return n;}
 };
 BeeState flying(){BeeState s;s.frameStep=1;s.speedScale=1;s.primary=1;s.action=0;s.phase=1;s.health=s.maxHealth=500;s.w1494=~0U;s.timer1688=600;return s;}
 public:
 void testConstructorZerosOnlyItsSourceOwnedWork(){
  BeeState s;s.seed1568=42;s.seed1682=27;s.b1683=5;s.flags1680=9;s.forwardVelocity=7;s.targetOffset=Math::Vector3d(1,2,3);s.initialPosition=Math::Vector3d(4,5,6);Owner o;
  TS_ASSERT(constructBee(s,o));TS_ASSERT_EQUALS(s.seed1568,42U);TS_ASSERT_EQUALS(s.seed1682,0U);TS_ASSERT_EQUALS(s.b1683,0U);TS_ASSERT_EQUALS(s.flags1680,0U);TS_ASSERT_EQUALS(s.forwardVelocity,0.f);TS_ASSERT_EQUALS(s.targetOffset.x(),0.f);TS_ASSERT_EQUALS(s.initialPosition.x(),4.f);TS_ASSERT_EQUALS(o.calls.size(),1U);TS_ASSERT_EQUALS(o.calls[0].operation,kBeeBaseConstruct);
 }
 void testInitializerPreservesOriginalResourcesRngAndOffsets(){
  BeeState s;s.setting=2;s.seed1568=5;s.position=Math::Vector3d(10,20,30);Owner o;
  TS_ASSERT(initializeBee(s,o));TS_ASSERT_EQUALS(s.health,566);TS_ASSERT_EQUALS(s.maxHealth,566);TS_ASSERT_EQUALS(s.seed1682,5U);TS_ASSERT_EQUALS(s.heightOffset,90.f);TS_ASSERT_EQUALS(s.targetOffset.x(),-20.f);TS_ASSERT_EQUALS(s.targetOffset.y(),70.f);TS_ASSERT_EQUALS(s.targetOffset.z(),-20.f);TS_ASSERT_EQUALS(s.timer1688,160.f);TS_ASSERT_EQUALS(s.speedScale,.93f);TS_ASSERT_EQUALS(s.primary,1U);TS_ASSERT_EQUALS(s.action,0U);TS_ASSERT_EQUALS(s.initialPosition.x(),10.f);TS_ASSERT_EQUALS(o.count(kBeeRandomByte),2U);TS_ASSERT_EQUALS(o.calls[0].text,"model\\em\\em03\\em03");TS_ASSERT_EQUALS(o.calls.back().text,"effect\\prov\\em\\em03");
 }
 void testInitializerKeepsAllOriginalSettingBranches(){
  for(uint setting=0;setting<11;++setting){BeeState s;s.setting=setting;s.primary=9;s.action=9;Owner o;TS_ASSERT(initializeBee(s,o));
   TS_ASSERT_EQUALS(o.count(kBeeHealth),(setting==1 || setting==2) ? 1U:0U);
   if(setting==1){TS_ASSERT_EQUALS(s.primary,4U);}else if(setting==9){TS_ASSERT_EQUALS(s.primary,3U);TS_ASSERT_EQUALS(s.action,3U);TS_ASSERT(s.flags1444&0x100);}else if(setting<10){TS_ASSERT_EQUALS(s.primary,1U);}else{TS_ASSERT_EQUALS(s.primary,9U);}
   if(setting==3)TS_ASSERT_EQUALS(s.action,3U);if(setting==4 || setting==5)TS_ASSERT_EQUALS(s.action,4U);if(setting>=6 && setting<=8)TS_ASSERT_EQUALS(s.action,8U);
  }
 }
 void testAbsentPlayerLeavesIdleAndOwnersUntouched(){
  BeeState s=flying();s.position=Math::Vector3d(1,2,3);s.timer1684=6;Owner o;o.player=false;TS_ASSERT(advanceBeeIdle(s,o));TS_ASSERT_EQUALS(s.position.x(),1.f);TS_ASSERT_EQUALS(s.timer1684,6.f);TS_ASSERT_EQUALS(o.calls.size(),1U);TS_ASSERT_EQUALS(o.calls[0].operation,kBeePlayer);
 }
 void testFirstIdleUsesAuthoredFacingAndPhaseTimer(){
  BeeState s=flying();s.phase=0;Owner o;o.motion[0]=0;TS_ASSERT(advanceBeeIdle(s,o));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(s.subphase,0U);TS_ASSERT_EQUALS(s.turnRate,0.f);TS_ASSERT_EQUALS(s.angles.y(),3.1415927410125732f);TS_ASSERT_EQUALS(s.forwardPrevious,12.f);TS_ASSERT_EQUALS(s.verticalPrevious,4.800000190734863f);
  s.frameStep=0;o.calls.clear();TS_ASSERT(advanceBeeIdle(s,o));TS_ASSERT_EQUALS(s.subphase,1U);TS_ASSERT_EQUALS(s.timer1684,16.f);
 }
 void testSameFrameAttackCanSupersedeObstructionAction(){
  BeeState s=flying();s.timer1688=0;s.position=Math::Vector3d(0,20,0);Owner o;o.line=true;o.distance=900;TS_ASSERT(advanceBeeIdle(s,o));TS_ASSERT_EQUALS(s.timer1688,600.f);TS_ASSERT_EQUALS(o.areaCalls,1U);TS_ASSERT_EQUALS(s.action,1U);TS_ASSERT_EQUALS(o.count(kBeeSegment),1U);TS_ASSERT_EQUALS(o.count(kBeeDistanceSquared),1U);
 }
 void testActualContactNoticeRestoresActionsAndReleasesEffect(){
  BeeState s=flying();s.action=6;s.phase=3;s.flags15a8=1;s.flags1444=3;s.w1494=0;Owner o;TS_ASSERT(beeContactNotification(s,o));TS_ASSERT_EQUALS(s.action,5U);TS_ASSERT_EQUALS(s.phase,0U);TS_ASSERT_EQUALS(s.flags1444,2U);TS_ASSERT_EQUALS(s.flags15a8,0U);TS_ASSERT_EQUALS(o.count(kBeeReleaseEffect),1U);TS_ASSERT_EQUALS(o.calls.back().a,0x1490U);
  s.action=1;s.flags15a8=1;s.flags1444=3;o.query=false;TS_ASSERT(beeContactNotification(s,o));TS_ASSERT_EQUALS(s.action,1U);TS_ASSERT_EQUALS(s.flags1444,3U);TS_ASSERT_EQUALS(s.flags15a8,0U);
 }
 void testFailedResourceAndQueryConserveNativeState(){
  BeeState s=flying();s.target=Math::Vector3d(7,8,9);const auto before=s;Owner o;o.fail=kBeePrediction;TS_ASSERT(!advanceBeeIdle(s,o));TS_ASSERT_EQUALS(s.target.x(),before.target.x());TS_ASSERT_EQUALS(s.queryFlags,before.queryFlags);TS_ASSERT_EQUALS(s.phase,before.phase);
  Owner bad;bad.fail=kBeeEffectResource;TS_ASSERT(!initializeBee(s,bad));TS_ASSERT_EQUALS(s.speedScale,before.speedScale);TS_ASSERT_EQUALS(s.health,before.health);
 }
 void testMalformedStepRefusesBeforeAnyOwner(){
  BeeState s=flying();s.frameStep=std::numeric_limits<float>::quiet_NaN();Owner o;TS_ASSERT(!advanceBeeIdle(s,o));TS_ASSERT(o.calls.empty());
 }
};
