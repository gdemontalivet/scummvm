#include <limits>
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/lisabodyframe.h"
class HDLisaRootTestSuite:public CxxTest::TestSuite {
 using Fields=Reevengi::HD::LisaRootFrameFields;
 struct Host:Reevengi::HD::LisaRootFrameHost {
  uint calls=0;bool ready=true;Math::Vector3d moved,center;
  bool cacheOnlyMove681070(const Math::Vector3d&p,Common::String&)override{calls=calls*10+1;moved=p;return ready;}
  bool refreshCenters4741B0(Common::String&)override{calls=calls*10+2;return ready;}
  void rootCenter1140(const Math::Vector3d&p)override{calls=calls*10+3;center=p;}
 };
 struct Anchor:Reevengi::HD::LisaMotionAnchorHost {
  uint reads=0,moves=0;byte id=0;bool mapped=true,ready=true,moveReady=true;
  Math::Vector3d point,delta;uint32 *flags=nullptr;
  bool actorBaseBone(byte animationId,Math::Vector3d&p,bool&present)override{++reads;id=animationId;p=point;present=mapped;return ready;}
  bool moveAnchor681070(const Math::Vector3d&d,Common::String&)override{++moves;delta=d;if(!moveReady)return false;if(flags)*flags|=0x40;return true;}
 };
public:
 void testMotionAnchorUsesSelectedLowByteAndPreservesMoveCallbackFlags(){
  using namespace Reevengi::HD;YawnActorBaseState b;b.boneIds[1]=0x1234000d;b.points[1]=Math::Vector4d(10,9999,20,7);
  uint32 parameter=0x113,flags=0x100;Anchor h;h.point=Math::Vector3d(7,-9999,24);h.flags=&flags;Common::String e;
  TS_ASSERT(finishLisaMotionAnchor572BC0(b,parameter,flags,h,e));TS_ASSERT_EQUALS(parameter,0U);TS_ASSERT_EQUALS(flags,0x150U);
  TS_ASSERT_EQUALS(h.id,13);TS_ASSERT_EQUALS(h.reads,1U);TS_ASSERT_EQUALS(h.moves,1U);TS_ASSERT_EQUALS(h.delta,Math::Vector3d(3,0,-4));
  TS_ASSERT_EQUALS(b.points[1],Math::Vector4d(10,9999,20,7));
 }
 void testMotionAnchorStrictSquaredLimitsAndPersistentMode(){
  using namespace Reevengi::HD;YawnActorBaseState b;b.boneIds[0]=1;uint32 parameter=1,flags=8;Anchor h;Common::String e;
  b.points[0]=Math::Vector4d(1.f/4096,0,1.f/4096,0);
  TS_ASSERT(finishLisaMotionAnchor572BC0(b,parameter,flags,h,e));TS_ASSERT_EQUALS(h.moves,0U);TS_ASSERT_EQUALS(flags,8U);
  b.points[0]=Math::Vector4d(50,0,0,0);TS_ASSERT(finishLisaMotionAnchor572BC0(b,parameter,flags,h,e));TS_ASSERT_EQUALS(h.moves,0U);
  b.points[0]=Math::Vector4d(49,0,0,0);TS_ASSERT(finishLisaMotionAnchor572BC0(b,parameter,flags,h,e));TS_ASSERT_EQUALS(h.moves,1U);TS_ASSERT_EQUALS(flags,0x18U);TS_ASSERT_EQUALS(parameter,1U);
 }
 void testMotionAnchorDisabledAndMissingBonesKeepSourceOneShotRules(){
  using namespace Reevengi::HD;YawnActorBaseState b;uint32 parameter=2,flags=8;Anchor h;Common::String e;
  TS_ASSERT(finishLisaMotionAnchor572BC0(b,parameter,flags,h,e));TS_ASSERT_EQUALS(parameter,2U);TS_ASSERT_EQUALS(h.reads,0U);
  parameter=3;TS_ASSERT(finishLisaMotionAnchor572BC0(b,parameter,flags,h,e));TS_ASSERT_EQUALS(parameter,0U);TS_ASSERT_EQUALS(h.reads,0U);
  b.boneIds[0]=0xfffffffeU;parameter=3;h.mapped=false;TS_ASSERT(finishLisaMotionAnchor572BC0(b,parameter,flags,h,e));TS_ASSERT_EQUALS(parameter,0U);TS_ASSERT_EQUALS(h.id,254);TS_ASSERT_EQUALS(h.moves,0U);TS_ASSERT_EQUALS(flags,8U);
 }
 void testMotionAnchorRefusalPreservesOneShotAndIgnoresUnusedCoordinates(){
  using namespace Reevengi::HD;YawnActorBaseState b;b.boneIds[0]=1;b.points[0]=Math::Vector4d(1,std::numeric_limits<float>::quiet_NaN(),0,0);
  uint32 parameter=3,flags=8;Anchor h;h.moveReady=false;Common::String e;
  TS_ASSERT(!finishLisaMotionAnchor572BC0(b,parameter,flags,h,e));TS_ASSERT_EQUALS(parameter,3U);TS_ASSERT_EQUALS(flags,8U);
  h.moveReady=true;h.point.getData()[1]=std::numeric_limits<float>::quiet_NaN();TS_ASSERT(finishLisaMotionAnchor572BC0(b,parameter,flags,h,e));TS_ASSERT_EQUALS(parameter,0U);TS_ASSERT_EQUALS(flags,0x18U);
 }
 void testPreviousRootPrecedesDeferredCorrectionAndRefreshDoesNotMoveBones(){
  using namespace Reevengi::HD;Fields s;s.position=Math::Vector3d(10,20,30);s.home10C0=Math::Vector3d(1,2,3);s.displacement10D0=Math::Vector3d(4,5,6);s.flags1440=0x101;Host h;Common::String e;
  TS_ASSERT(prepareLisaRootFields681410(s,h,e));TS_ASSERT_EQUALS(h.calls,2U);TS_ASSERT_EQUALS(s.previous10B0,Math::Vector3d(10,20,30));TS_ASSERT_EQUALS(s.position,Math::Vector3d(14,25,36));TS_ASSERT_EQUALS(s.home10C0,Math::Vector3d(1,2,3));TS_ASSERT_EQUALS(s.displacement10D0,Math::Vector3d());TS_ASSERT_EQUALS(s.flags1440,0x101U);
 }
 void testCacheOnlyMovePreservesRootUntilDeferredPhaseAndSkipsCenterRefresh(){
  using namespace Reevengi::HD;Fields s;s.position=Math::Vector3d(10,20,30);s.home10C0=Math::Vector3d(7,18,29);s.flags1440=0x141;s.displacement10D0=Math::Vector3d(1,0,0);Host h;Common::String e;
  TS_ASSERT(prepareLisaRootFields681410(s,h,e));TS_ASSERT_EQUALS(h.calls,13U);TS_ASSERT_EQUALS(h.moved,Math::Vector3d(3,2,1));TS_ASSERT_EQUALS(h.center,Math::Vector3d(10,20,30));TS_ASSERT_EQUALS(s.home10C0,h.center);TS_ASSERT_EQUALS(s.previous10B0,h.center);TS_ASSERT_EQUALS(s.position,Math::Vector3d(11,20,30));TS_ASSERT_EQUALS(s.flags1440,0x101U);
 }
 void testTinyFlaggedDeltaRefreshesInsteadOfTranslatingCache(){
  using namespace Reevengi::HD;Fields s;s.position=Math::Vector3d(.0001f,0,0);s.flags1440=0x40;Host h;Common::String e;
  TS_ASSERT(prepareLisaRootFields681410(s,h,e));TS_ASSERT_EQUALS(h.calls,2U);TS_ASSERT_EQUALS(s.flags1440,0U);TS_ASSERT_EQUALS(s.home10C0,Math::Vector3d());
 }
 void testDeferredReceiverPreservesTinyCorrectionsAndSourceAdditionOrder(){
  using namespace Reevengi::HD;Math::Vector3d s(16777216,0,0);Common::String e;
  TS_ASSERT(accumulateLisaDisplacement6811C0(s,Math::Vector3d(1,.0001f,0),e));TS_ASSERT_EQUALS(s.x(),16777216.f);TS_ASSERT_EQUALS(s.y(),.0001f);
  TS_ASSERT(accumulateLisaDisplacement6811C0(s,Math::Vector3d(-16777216,0,0),e));TS_ASSERT_EQUALS(s.x(),0.f);TS_ASSERT_EQUALS(s.y(),.0001f);
  auto before=s;TS_ASSERT(!accumulateLisaDisplacement6811C0(s,Math::Vector3d(std::numeric_limits<float>::quiet_NaN(),0,0),e));TS_ASSERT_EQUALS(s,before);
 }
 void testUnboundCenterOwnerDoesNotConsumePendingRootMovement(){
  using namespace Reevengi::HD;Fields s;s.position=Math::Vector3d(1,2,3);s.displacement10D0=Math::Vector3d(4,5,6);s.previous10B0=Math::Vector3d(9,8,7);Host h;h.ready=false;Common::String e;
  TS_ASSERT(!prepareLisaRootFields681410(s,h,e));TS_ASSERT_EQUALS(h.calls,2U);TS_ASSERT_EQUALS(s.position,Math::Vector3d(1,2,3));TS_ASSERT_EQUALS(s.displacement10D0,Math::Vector3d(4,5,6));TS_ASSERT_EQUALS(s.previous10B0,Math::Vector3d(9,8,7));
 }
};
