#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/playerclimb.h"
#include "common/array.h"
using namespace Reevengi::HD;
class HDPlayerClimbTestSuite:public CxxTest::TestSuite {
 struct Host:PlayerClimbHost {
  Common::Array<PlayerClimbRequest> calls;Common::Array<uint> crossed;
  uint16 status=0;uint polls=0;int reject=-1;
  bool climbCall(PlayerClimbState &,const PlayerClimbRequest &r)override{calls.push_back(r);return int(r.operation)!=reject;}
  bool climbMarker(uint frame,bool &hit)override{hit=false;for(uint at:crossed)if(frame==at)hit=true;return true;}
  bool climbModelStatus(uint16 &out)override{++polls;out=status;return true;}
  uint count(PlayerClimbOperation op)const{uint n=0;for(const auto&r:calls)if(r.operation==op)++n;return n;}
  const PlayerClimbRequest *last(PlayerClimbOperation op)const{for(uint n=calls.size();n;--n)if(calls[n-1].operation==op)return &calls[n-1];return nullptr;}
 };
public:
 void testRealRequestPublishesControllerThenGameFlagAndKeepsCurrentHeight(){
  PlayerClimbState s;s.position=Math::Vector3d(4,401.25f,7);Host h;
  TS_ASSERT(requestPlayerClimb(s,Math::Vector3d(-3,1.25f,9),-4,h));
  TS_ASSERT(s.anchor1C20==Math::Vector3d(-3,401.25f,9));TS_ASSERT_EQUALS(s.targetYaw1C48,1.25f);
  TS_ASSERT_EQUALS(s.action1434,13U);TS_ASSERT_EQUALS(s.remaining1C98,2U);TS_ASSERT_EQUALS(s.phase1438,0U);
  TS_ASSERT_EQUALS(h.calls.size(),2U);TS_ASSERT_EQUALS(h.calls[0].operation,kPlayerClimbController);
  TS_ASSERT_EQUALS(h.calls[0].a,1U);TS_ASSERT_EQUALS(h.calls[0].b,13U);TS_ASSERT_EQUALS(h.calls[1].operation,kPlayerClimbGameFlagClear);TS_ASSERT_EQUALS(h.calls[1].a,5U);
 }
 void testLibraryDownOwnsAuthoredOffsetFlagsAndFifteenUnitAlignment(){
  PlayerClimbState s;s.position=Math::Vector3d(0,400,0);s.queryFF4=0x403f;Host h;
  TS_ASSERT(requestPlayerClimb(s,Math::Vector3d(3,0,20),-4,h));TS_ASSERT(advancePlayerClimb(s,0x216,1,h));
  TS_ASSERT_EQUALS(h.last(kPlayerClimbMotion)->a,11U);TS_ASSERT_EQUALS(h.last(kPlayerClimbMotion)->c,0x110U);TS_ASSERT_EQUALS(h.last(kPlayerClimbMotion)->d,4U);
  TS_ASSERT_EQUALS(s.queryFF4,0x4073U);TS_ASSERT(s.busy13D8&1);TS_ASSERT_EQUALS(s.floorReady1884,0U);
  TS_ASSERT_EQUALS(s.alignClock18A0,15.f);TS_ASSERT_EQUALS(s.field1594,5U);
  for(uint n=0;n<5;++n)TS_ASSERT(advancePlayerClimb(s,0x216,3,h));
  TS_ASSERT_DELTA(s.position.x(),3.f,.00001f);TS_ASSERT_DELTA(s.position.z(),30.f,.00001f);TS_ASSERT_EQUALS(s.position.y(),400.f);
  TS_ASSERT_EQUALS(h.last(kPlayerClimbMotionFlags)->a,0x110U);TS_ASSERT_EQUALS(s.phase1438,1U);
 }
 void testSourceStartAndLoopUseDifferentActualStatusPredicates(){
  PlayerClimbState s;s.action1434=13;s.phase1438=1;s.remaining1C98=2;s.anchor1C20.y()=400;Host h;
  h.status=2;TS_ASSERT(advancePlayerClimb(s,0x216,1,h));TS_ASSERT_EQUALS(s.phase1438,1U);
  h.status=1;TS_ASSERT(advancePlayerClimb(s,0x216,1,h));TS_ASSERT_EQUALS(s.phase1438,2U);
  TS_ASSERT(advancePlayerClimb(s,0x216,1,h));TS_ASSERT_EQUALS(s.phase1438,3U);TS_ASSERT_EQUALS(s.position.y(),230.f);
  TS_ASSERT_EQUALS(h.last(kPlayerClimbMotion)->a,12U);TS_ASSERT_EQUALS(h.last(kPlayerClimbMotion)->d,6U);
  h.status=1;TS_ASSERT(advancePlayerClimb(s,0x216,1,h));TS_ASSERT_EQUALS(s.remaining1C98,2U);
  h.status=4;TS_ASSERT(advancePlayerClimb(s,0x216,1,h));TS_ASSERT_EQUALS(s.remaining1C98,1U);TS_ASSERT_EQUALS(s.position.y(),130.f);
  TS_ASSERT_EQUALS(h.last(kPlayerClimbMotion)->c,0x2110U);TS_ASSERT_EQUALS(h.last(kPlayerClimbMotion)->d,0U);
  TS_ASSERT(advancePlayerClimb(s,0x216,1,h));TS_ASSERT_EQUALS(s.remaining1C98,0U);TS_ASSERT_EQUALS(s.phase1438,6U);
  // This is the source pre-root-motion endpoint; actual clip13 root work
  // is mandatory and supplied by the native model owner, not by this test.
  TS_ASSERT_EQUALS(s.position.y(),33.5f);TS_ASSERT_EQUALS(h.last(kPlayerClimbMotion)->a,13U);TS_ASSERT_EQUALS(h.last(kPlayerClimbMotion)->c,0x111U);
  TS_ASSERT_EQUALS(h.last(kPlayerClimbSound)->a,0x63U);TS_ASSERT_EQUALS(h.last(kPlayerClimbSound)->b,0x17U);
 }
 void testMarkerPrecedenceAndActualBoneChoice(){
  PlayerClimbState s;s.action1434=13;s.phase1438=3;s.remaining1C98=4;Host h;h.crossed.push_back(1);h.crossed.push_back(14);
  TS_ASSERT(advancePlayerClimb(s,0x216,1,h));TS_ASSERT_EQUALS(h.count(kPlayerClimbSound),1U);
  TS_ASSERT_EQUALS(h.last(kPlayerClimbSound)->a,0x62U);TS_ASSERT_EQUALS(h.last(kPlayerClimbSound)->b,0x13U);
  TS_ASSERT_EQUALS(s.remaining1C98,4U);TS_ASSERT_EQUALS(h.count(kPlayerClimbMotion),0U);
 }
 void testShortUpFallsThroughAndOnlyRealCompletionRestoresControl(){
  PlayerClimbState s;s.action1434=12;s.phase1438=1;s.remaining1C98=0;s.busy13D8=1;s.queryFF4=0x4073;Host h;h.status=1;
  TS_ASSERT(advancePlayerClimb(s,0x216,1,h));TS_ASSERT_EQUALS(s.phase1438,4U);
  TS_ASSERT(advancePlayerClimb(s,0x216,1,h));TS_ASSERT_EQUALS(s.phase1438,6U);TS_ASSERT_DELTA(s.position.y(),33.7f,.00001f);
  TS_ASSERT_EQUALS(h.last(kPlayerClimbMotion)->a,10U);TS_ASSERT_EQUALS(h.last(kPlayerClimbMotion)->c,0x10U);
  TS_ASSERT(advancePlayerClimb(s,0x216,1,h));TS_ASSERT_EQUALS(s.action1434,12U);TS_ASSERT_EQUALS(h.count(kPlayerClimbController),0U);
  h.status=4;h.crossed.push_back(2);h.crossed.push_back(20);TS_ASSERT(advancePlayerClimb(s,0x216,1,h));
  TS_ASSERT_EQUALS(s.action1434,0U);TS_ASSERT_EQUALS(s.parameter143C,1U);TS_ASSERT_EQUALS(s.busy13D8,0U);TS_ASSERT_EQUALS(s.queryFF4,0x403fU);TS_ASSERT_EQUALS(s.floorReady1884,1U);
  TS_ASSERT_EQUALS(h.count(kPlayerClimbBodyShape),0U);TS_ASSERT_EQUALS(h.last(kPlayerClimbSound)->a,0x63U);
 }
 void testDownCompletionOwnsBodyAndQueriesButNeverHealsOrChangesStory(){
  PlayerClimbState s;s.action1434=13;s.phase1438=6;s.busy13D8=3;s.queryFF4=0x4073;Host h;h.status=4;
  TS_ASSERT(advancePlayerClimb(s,0x216,1,h));TS_ASSERT_EQUALS(s.busy13D8,0U);TS_ASSERT_EQUALS(s.action1434,0U);
  TS_ASSERT_EQUALS(h.calls.size(),4U);TS_ASSERT_EQUALS(h.calls[0].operation,kPlayerClimbController);TS_ASSERT_EQUALS(h.calls[1].operation,kPlayerClimbBodyShape);
  TS_ASSERT_EQUALS(h.calls[1].a,20U);TS_ASSERT_EQUALS(h.calls[1].b,10U);TS_ASSERT_EQUALS(h.calls[1].c,0U);
  TS_ASSERT_EQUALS(h.calls[2].operation,kPlayerClimbQueryOr);TS_ASSERT_EQUALS(h.calls[3].operation,kPlayerClimbQueryAnd);
 }
 void testCharacterOffsetsAreSourceBranchesAndInterruptionIsOwnedExternally(){
  PlayerClimbState s;s.character1580=1;s.action1434=13;s.position.y()=s.anchor1C20.y()=400;Host h;
  TS_ASSERT(advancePlayerClimb(s,0x216,1,h));for(uint n=0;n<5;++n)TS_ASSERT(advancePlayerClimb(s,0x216,3,h));TS_ASSERT_DELTA(s.position.z(),5.f,.00001f);
  const auto before=s;const uint calls=h.calls.size();s.primary1430=2;TS_ASSERT(!advancePlayerClimb(s,0x216,1,h));
  TS_ASSERT(s.position==before.position);TS_ASSERT_EQUALS(h.calls.size(),calls);TS_ASSERT_EQUALS(s.primary1430,2U);
 }
 void testInvalidInputAndMandatoryOwnerFailureDoNotPretendCompletion(){
  PlayerClimbState s;s.position.y()=400;Host h;
  TS_ASSERT(!requestPlayerClimb(s,Math::Vector3d(),129,h));TS_ASSERT(h.calls.empty());TS_ASSERT_EQUALS(s.action1434,0U);
  s.action1434=13;h.reject=kPlayerClimbMotion;TS_ASSERT(!advancePlayerClimb(s,0x216,1,h));
  TS_ASSERT_EQUALS(s.phase1438,0U);TS_ASSERT_EQUALS(s.busy13D8,0U);TS_ASSERT_EQUALS(h.count(kPlayerClimbQueryAnd),0U);
 }
};
