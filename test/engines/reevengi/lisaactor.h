/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/lisaactor.h"
#include "engines/reevengi/hd/lisacurves.h"
#include <vector>
#include <limits>
using namespace Reevengi::HD;
class LisaActorTestHost:public LisaActorHost{
public:
 std::vector<LisaActorCall> calls;
 LisaActorOperation reject=kLisaSourceFrameTarget315;bool complete=false,contact=false;
 bool children=true,channelOverride=false;uint channelIds[2]={0,0};uint32 markers=0,draws=0,random=0,clocks=0;int32 receivedDamage=0;
 float floor=0;
 bool realCurves=false;LisaCurveBank curves;
 Math::Vector3d playerPosition=Math::Vector3d(1000,0,1000);
 bool call(const LisaActorCall &r,LisaActorState &s,LisaActorReply &o)override{
  calls.push_back(r);if(r.operation==reject)return false;
  if(realCurves && (r.operation==kLisaCurveBegin || r.operation==kLisaCurveAppend || r.operation==kLisaCurveValue || r.operation==kLisaCurveSample)){Common::String error;return dispatchLisaCurveCall(curves,r,o,error);}
  switch(r.operation){case kLisaRandomWord:o.a=random;++draws;return true;
  case kLisaPlayer:case kLisaResolveTarget:o.target.actor=r.operation==kLisaPlayer?reinterpret_cast<void*>(1):r.actor;o.target.position=playerPosition;o.target.previousPosition=playerPosition;o.target.health=1000;return true;
  case kLisaResourcePreflight:case kLisaBaseInitialize:case kLisaPartsInitialize:case kLisaApplyCollision:case kLisaEffectInitialize:case kLisaSetQuery:case kLisaSetYaw:case kLisaBaseFrame:case kLisaBodyPublish:case kLisaCollisionRefresh:case kLisaEffect:case kLisaVoice:case kLisaChildCommand:case kLisaIncomingEffect:case kLisaPlayerReaction:case kLisaHitVisual:case kLisaGeometryNotice:case kLisaBoundSound:return true;
  case kLisaChildrenInitialize:o.value=children;return true;
  case kLisaChainInitialize:o.target.actor=reinterpret_cast<void*>(2);return true;
  case kLisaActorLifetime:o.a=1;return true;
  case kLisaMotionAssign:s.motionA=r.a;s.motionB=0xffffffff;s.motionFrame=float(r.b);s.motionFlags=r.c;return true;
  case kLisaMotionBlend:s.motionA=r.a;s.motionB=r.b;s.motionFrame=float(r.c);s.motionFlags=r.d;return true;
  case kLisaChannelMotion:o.a=channelOverride?channelIds[r.a&1]:(r.a?s.motionB:s.motionA);return true;
  case kLisaMotionAdvance:o.value=complete;return true;
  case kLisaMotionTick:if(s.motionA==r.a)o.value=complete;else{s.motionA=r.a;s.motionB=0xffffffff;s.motionFrame=0;s.motionFlags=r.b;}return true;
  case kLisaMotionWindow:case kLisaMotionMarker:case kLisaMotionEdge:o.value=(markers&r.a)!=0;return true;
  case kLisaRouteTarget:o.p=r.actor?playerPosition:s.path;return true;
  case kLisaHiddenPlayerPoint:o.p=playerPosition;return true;
  case kLisaCurrentCut:case kLisaGlobalWords:case kLisaPlayerAction:o.a=0;return true;
  case kLisaPlayerEquipment:o.value=false;return true;
  case kLisaBoneCurrent:case kLisaBonePrevious:o.p=Math::Vector3d(float(r.a),0,r.operation==kLisaBoneCurrent?2:1);return true;
  case kLisaFloorHeight:o.x=floor;return true;
  case kLisaTargetCapsule:o.p=playerPosition;return true;
  case kLisaCapsuleSweep:o.value=contact;return true;
  case kLisaHitAdmission:o.value=true;return true;
  case kLisaPlayerHit:receivedDamage=int32(r.a);o.value=false;return true;
  case kLisaAreaContains:case kLisaTypedLine:o.value=false;return true;
  case kLisaHeightBand:o.a=0;o.b=0;return true;
  default:return false;
  }
 }
 uint count(LisaActorOperation op)const{uint n=0;for(auto &r:calls)if(r.operation==op)++n;return n;}
 const LisaActorCall *first(LisaActorOperation op)const{for(auto &r:calls)if(r.operation==op)return &r;return nullptr;}
};
class LisaActorTestSuite:public CxxTest::TestSuite{
 bool init(LisaActorState &s,LisaActorTestHost &h,uint config=0,uint setting=0,uint variant=0){return initializeLisaActor(s,0x314,config,setting,variant,Math::Vector3d(0,0,0),0,&h);}
public:
 void testActorFlagPublishesQueryAfterActionBeforeSoundMarkers(){
  for(bool enabled:{false,true}){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h,0,1));if(enabled)s.flags|=0x2000;h.calls.clear();
   TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.query&0x40,enabled?0x40U:0U);
   uint setters=0,queryIndex=0,markerIndex=uint(h.calls.size());
   for(uint i=0;i<h.calls.size();++i){const auto&r=h.calls[i];
    if(r.operation==kLisaSetQuery && r.a==0x40){++setters;queryIndex=i;TS_ASSERT_EQUALS(r.b,1U);TS_ASSERT_EQUALS(r.sourceAddress,0x476160U);}
    if(r.operation==kLisaMotionMarker && markerIndex==h.calls.size())markerIndex=i;
   }
   TS_ASSERT_EQUALS(setters,enabled?1U:0U);if(enabled)TS_ASSERT(queryIndex<markerIndex);
  }
 }
 void testLogicLeavesOriginalPostOwnerForAfterTheModelStage(){
  LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h,0,1));h.calls.clear();h.reject=kLisaBodyPublish;
  TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT(!s.refused);TS_ASSERT_EQUALS(h.count(kLisaBaseFrame),1U);TS_ASSERT_EQUALS(h.count(kLisaBodyPublish),0U);
  // A missing later post owner must not be called prematurely by logic.
  h.calls.clear();s.field1740=1;s.secondary=reinterpret_cast<void*>(3);
  TS_ASSERT(!postLisaActor(s,&h));TS_ASSERT(s.refused);TS_ASSERT_EQUALS(h.count(kLisaBodyPublish),1U);TS_ASSERT_EQUALS(h.count(kLisaSetQuery),0U);
 }
 void testPostNotifiesTheCurrentSecondaryAfterBaseWithoutRepeatingLogicOrClocks(){
  LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h,0,1));h.calls.clear();s.field1740=1;s.secondary=reinterpret_cast<void*>(3);
  const uint draws=h.draws;const float frame=s.motionFrame;
  TS_ASSERT(postLisaActor(s,&h));TS_ASSERT_EQUALS(h.calls.size(),2U);
  if(h.calls.size()==2){TS_ASSERT_EQUALS(h.calls[0].operation,kLisaBodyPublish);TS_ASSERT_EQUALS(h.calls[0].sourceAddress,0x5e2d70U);TS_ASSERT_EQUALS(h.calls[1].operation,kLisaSetQuery);TS_ASSERT_EQUALS(h.calls[1].actor,s.secondary);TS_ASSERT_EQUALS(h.calls[1].a,0x40U);TS_ASSERT_EQUALS(h.calls[1].b,1U);}
  TS_ASSERT_EQUALS(h.count(kLisaBaseFrame),0U);TS_ASSERT_EQUALS(h.count(kLisaMotionAdvance),0U);TS_ASSERT_EQUALS(h.draws,draws);TS_ASSERT_EQUALS(s.motionFrame,frame);
 }
 void testActualFlightActionUsesOwnedCumulativeCurveAndLandsAfterItsSourcePhase(){
  LisaActorState s;LisaActorTestHost h;h.realCurves=true;h.children=false;h.playerPosition=Math::Vector3d(0,0,230);TS_ASSERT(init(s,h));
  s.position=Math::Vector3d(0,100,0);s.action=6;s.phase=1;
  const float heights[]={49,101,137,155,164,169,171,173,174,173,171,166,159,150,139,127,113,95,75,54,33,12};
  for(uint tick=1;tick<=23;++tick){TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.position.y(),100+(tick<=22?heights[tick-1]:12));TS_ASSERT_EQUALS(s.position.z(),float(tick*10));TS_ASSERT_EQUALS(h.curves.axis[2].clock,float(tick));}
  TS_ASSERT_EQUALS(h.curves.axis[2].offsets.size(),23U);TS_ASSERT_EQUALS(s.phase,3U);TS_ASSERT_EQUALS(s.health,1000);
  TS_ASSERT_EQUALS(h.curves.axis[0].clock,0.f);TS_ASSERT_EQUALS(h.curves.axis[1].clock,0.f);
  TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.position.y(),300.f);TS_ASSERT_EQUALS(s.phase,4U);TS_ASSERT_EQUALS(s.flags&0x200,0U);
 }
 void testInitializerUsesActualRequiredOwnersAndFiveDistinctSourceRandomDraws(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h));TS_ASSERT(s.initialized);TS_ASSERT_EQUALS(s.health,1000);TS_ASSERT_EQUALS(s.flags,0x800U);TS_ASSERT_EQUALS(s.main,1U);TS_ASSERT_EQUALS(s.action,1U);TS_ASSERT_EQUALS(h.draws,5U);TS_ASSERT_EQUALS(h.count(kLisaChildrenInitialize),5U);TS_ASSERT_EQUALS(h.count(kLisaChainInitialize),1U);TS_ASSERT_EQUALS(s.clock16AC,30.f);TS_ASSERT_EQUALS(s.clock16B0,240.f);TS_ASSERT_EQUALS(s.clock16BC,30.f);}
 void testConfigurationThreeHealthUsesSourceScale(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h,3));TS_ASSERT_EQUALS(s.health,750);}
 void testUnboundResourceOwnerCannotCreateAConstantSpeedFallback(){LisaActorState s;LisaActorTestHost h;h.reject=kLisaResourcePreflight;TS_ASSERT(!init(s,h));TS_ASSERT(!s.initialized);TS_ASSERT_EQUALS(h.count(kLisaMotionAssign),0U);}
 void testOtherLisaArenaCannotSilentlyReuseCabinOwner(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(!initializeLisaActor(s,0x315,0,0,0,Math::Vector3d(),0,&h));TS_ASSERT(s.refused);TS_ASSERT(h.calls.empty());}
 void testFirstScriptSettingIsFrozenUntilActualRoomSignal(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h,0,1));h.calls.clear();TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.action,10U);TS_ASSERT_EQUALS(s.phase,0U);TS_ASSERT_EQUALS(s.motionSpeed,0.f);TS_ASSERT_EQUALS(h.count(kLisaMotionAdvance),0U);TS_ASSERT_EQUALS(s.commonFlags&1,1U);TS_ASSERT_EQUALS(s.query&0xc,0U);}
 void testActionTenSourceSignalAndCompletionWrapperDoNotAdvanceModelClock(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h,0,1));s.commonFlags|=2;TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(s.motionSpeed,1.f);h.calls.clear();TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(h.count(kLisaMotionAdvance),1U);TS_ASSERT_EQUALS(h.clocks,0U);TS_ASSERT_EQUALS(s.action,10U);h.complete=true;TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.action,11U);TS_ASSERT_EQUALS(s.phase,0U);TS_ASSERT_EQUALS(s.commonFlags&2,0U);}
 void testScriptedReleaseRequiresTheWholeThreeSignalHandshake(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h,0,2));TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.phase,1U);s.commonFlags|=2;TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(s.action,11U);s.commonFlags&=~2U;TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.phase,3U);TS_ASSERT_EQUALS(s.query&0xc,0U);s.commonFlags|=2;TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.action,2U);TS_ASSERT_EQUALS(s.commonFlags&1,0U);TS_ASSERT_EQUALS(s.query&0xc,0xcU);TS_ASSERT_EQUALS(s.bodyFlags&0x80000000U,0U);}
 void testARequiredFrameServiceFailurePermanentlyRefusesController(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h));h.reject=kLisaRouteTarget;TS_ASSERT(!advanceLisaActor(s,1,&h));TS_ASSERT(s.refused);h.reject=kLisaSourceFrameTarget315;h.calls.clear();TS_ASSERT(!advanceLisaActor(s,1,&h));TS_ASSERT(h.calls.empty());}
 void testFatalPacketKnocksLisaDownWithoutPermanentEnemyDefeat(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h));s.health=100;s.hitKind=4;s.hitRangeSquared=39999;TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.health,0);TS_ASSERT_EQUALS(s.main,2U);TS_ASSERT_EQUALS(s.action,4U);TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(s.motionA,0x15U);TS_ASSERT_EQUALS(s.query&8,0U);TS_ASSERT_EQUALS(h.count(kLisaPersistentDeath),0U);TS_ASSERT_EQUALS(h.count(kLisaDeathNotify),0U);}
 void testKnockdownWaitsForRealClipCompletionBeforeStartingRecovery(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h));s.main=2;s.action=4;s.phase=1;s.health=0;TS_ASSERT(advanceLisaActor(s,500,&h));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(s.health,0);h.complete=true;TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.phase,2U);h.complete=false;TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.phase,3U);TS_ASSERT_EQUALS(s.duration,300.f);TS_ASSERT_EQUALS(s.elapsed,0.f);}
 void testRecoveryKeepsActualGetUpCompletionSeparateFromThreeHundredUnitClock(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h,3));s.main=2;s.action=4;s.phase=3;s.duration=300;s.elapsed=299;s.health=0;s.motionA=0x24;s.motionB=0x25;TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.phase,4U);TS_ASSERT_EQUALS(s.health,0);TS_ASSERT(advanceLisaActor(s,10,&h));TS_ASSERT_EQUALS(s.motionA,9U);TS_ASSERT_EQUALS(s.health,0);h.complete=true;TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.health,750);TS_ASSERT_EQUALS(s.main,1U);TS_ASSERT_EQUALS(h.count(kLisaPersistentDeath),0U);}
 void testChildRecoilCommandsRetainPerChildServiceOrder(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h));s.main=2;s.action=1;s.phase=0;h.calls.clear();TS_ASSERT(advanceLisaActor(s,1,&h));std::vector<LisaActorCall> children;for(auto&r:h.calls)if(r.operation==kLisaChildCommand)children.push_back(r);TS_ASSERT_EQUALS(children.size(),10U);for(uint i=0;i<5&&children.size()==10;++i){TS_ASSERT_EQUALS(children[i*2].a,i);TS_ASSERT_EQUALS(children[i*2].sourceAddress,0x5b5bc0U);TS_ASSERT_EQUALS(children[i*2+1].a,i);TS_ASSERT_EQUALS(children[i*2+1].sourceAddress,0x5b5bd0U);TS_ASSERT_EQUALS(children[i*2+1].x,.75f);TS_ASSERT_EQUALS(children[i*2+1].y,10.f);}}
 void testSweptBoneContactUsesPreviousAndCurrentAuthoredSelectors(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h,3));s.main=1;s.action=8;s.phase=1;s.attackDamage=350;s.motionA=10;h.markers=4;h.contact=true;h.calls.clear();TS_ASSERT(advanceLisaActor(s,1,&h));const LisaActorCall*q=h.first(kLisaCapsuleSweep);TS_ASSERT(q);if(q){TS_ASSERT_EQUALS(q->a,8U);TS_ASSERT_EQUALS(q->x,40.f);TS_ASSERT_EQUALS(q->y,15.f);TS_ASSERT_EQUALS(q->r.x(),8.f);TS_ASSERT_EQUALS(q->r.z(),2.f);TS_ASSERT_EQUALS(q->s.z(),1.f);}TS_ASSERT_EQUALS(h.receivedDamage,262);TS_ASSERT_EQUALS(h.count(kLisaPlayerReaction),1U);TS_ASSERT_EQUALS(s.flags&0x10,0x10U);}
 void testMissingSweptContactOwnerRefusesRatherThanInventingAHit(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h));s.action=8;s.phase=1;s.motionA=10;s.attackDamage=350;h.markers=4;h.reject=kLisaCapsuleSweep;TS_ASSERT(!advanceLisaActor(s,1,&h));TS_ASSERT(s.refused);TS_ASSERT_EQUALS(h.count(kLisaPlayerHit),0U);}
 void testActualChannelClipsAreDistinctFromTheMslWrapperSelection(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h));s.action=2;s.phase=1;s.choice1681=0;s.motionA=99;s.motionB=88;h.channelOverride=true;h.channelIds[0]=2;h.channelIds[1]=3;h.calls.clear();TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(h.count(kLisaChannelMotion),2U);TS_ASSERT_EQUALS(h.count(kLisaMotionAdvance),1U);TS_ASSERT_EQUALS(h.count(kLisaMotionBlend),0U);TS_ASSERT_EQUALS(s.motionA,99U);}

 void testSourceUnorderedFloorResultUsesTheNoFloorBranch(){LisaActorState s;LisaActorTestHost h;TS_ASSERT(init(s,h));h.floor=std::numeric_limits<float>::quiet_NaN();TS_ASSERT(advanceLisaActor(s,1,&h));TS_ASSERT_EQUALS(s.bodyHeight1104,-100.f);}

};
