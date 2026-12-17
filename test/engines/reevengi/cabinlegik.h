#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/cabinlegik.h"
using namespace Reevengi::HD;
class CabinLegIkLeafTest : public CxxTest::TestSuite {
public:
 void testDisableOnlySetsAdmissionAndLeavesWeightTarget() {
  CabinLegWeights s;s.disableMask=4;s.legs[0].target=.375f;
  cabinLegEnabled6800E0(s,0,1);TS_ASSERT_EQUALS(s.disableMask,5u);TS_ASSERT(!s.legs[0].enabled);TS_ASSERT_EQUALS(s.legs[0].target,.375f);
  cabinLegEnabled6800E0(s,1,1);TS_ASSERT_EQUALS(s.disableMask,4u);TS_ASSERT(s.legs[1].enabled);
  cabinLegEnabled6800E0(s,2,2);TS_ASSERT_EQUALS(s.disableMask,6u);TS_ASSERT(!s.legs[1].enabled);
 }
 void testOwnerTimeAndDetachUseGlobalFallbackNotNodeCopiedUnits() {
  CabinLegWeights s;s.units=700;for(auto &w:s.legs){w.current=0;w.target=1;w.rate=.25f;w.hasTimeOwner=true;w.timeOwnerUnits=2;}
  s.legs[0].timeOwnerFlags=1;s.legs[1].timeOwnerFlags=3;bool detached[2];cabinLegWeights680050(s,1,detached);
  TS_ASSERT_EQUALS(s.legs[0].current,.5f);TS_ASSERT_EQUALS(s.legs[1].current,.25f);TS_ASSERT(!detached[0]);TS_ASSERT(detached[1]);TS_ASSERT(!s.legs[1].hasTimeOwner);TS_ASSERT_EQUALS(s.legs[0].nodeUnits,700.0f);
 }
 void testUnboundAndFailedLineOwnerAreTransactional() {
  struct Failure : CabinLegGroundOwner {bool query(const CabinLegGroundQuery &,CabinLegGroundHit &h) override {h.outcome=999;h.point.y=-999;return false;}} failed;
  CabinLegGroundState s;s.distance=123;CabinLegPoint p(5,22,7,9);CabinLegGroundHit h;h.outcome=77;h.point.y=33;int result=55;
  TS_ASSERT(!runCabinLegGround67FBA0(s,p,h,nullptr,result));TS_ASSERT(!runCabinLegGround67FBA0(s,p,h,&failed,result));TS_ASSERT_EQUALS(s.distance,123.0f);TS_ASSERT_EQUALS(p.y,22.0f);TS_ASSERT_EQUALS(h.outcome,77);TS_ASSERT_EQUALS(h.point.y,33.0f);TS_ASSERT_EQUALS(result,55);
 }
 void testRealLineRequestUsesUnmodifiedOriginalFilterAndZeroW() {
  CabinLegGroundState s;CabinLegPoint p(5,22,7,19);auto q=cabinLegGroundQuery67FBA0(s,p);TS_ASSERT_EQUALS(q.upper.y,52.0f);TS_ASSERT_EQUALS(q.lower.y,11.0f);TS_ASSERT_EQUALS(q.upper.w,0.0f);TS_ASSERT_EQUALS(q.lower.w,0.0f);TS_ASSERT_EQUALS(q.filters[0],0x7fffffffu);TS_ASSERT_EQUALS(q.filters[1],0x3fffffffu);TS_ASSERT_EQUALS(q.filters[4],10u);
 }
 void testSourceZeroDistanceSnapsButPositiveWithinHeightReturnsTwo() {
  CabinLegGroundState s;s.height=8;CabinLegPoint p(5,22,7);CabinLegGroundHit h;h.outcome=1;h.point.y=11;h.materialAvailable=true;h.normal=CabinLegPoint(0,2,0);
  TS_ASSERT_EQUALS(cabinLegGround67FBA0(s,p,h),1);TS_ASSERT_EQUALS(s.rememberedNormal.y,1.0f);TS_ASSERT_EQUALS(p.y,22.0f);
  h.point.y=10;TS_ASSERT_EQUALS(cabinLegGround67FBA0(s,p,h),2);TS_ASSERT_EQUALS(p.y,22.0f);
 }
 void testSourceMaterial40UsesGlobalUpAndMissKeepsActualHistory() {
  CabinLegGroundState s;CabinLegPoint p(5,22,7);CabinLegGroundHit h;h.outcome=1;h.point.y=11;h.materialAvailable=true;h.materialFlags=0x40;h.normal=CabinLegPoint(1,0,0,13);
  TS_ASSERT_EQUALS(cabinLegGround67FBA0(s,p,h),1);TS_ASSERT_EQUALS(s.rememberedNormal.x,0.0f);TS_ASSERT_EQUALS(s.rememberedNormal.y,1.0f);TS_ASSERT_EQUALS(h.normal.w,13.0f);
  h.outcome=0;s.groundLevel=11;h.point.w=17;TS_ASSERT_EQUALS(cabinLegGround67FBA0(s,p,h),1);TS_ASSERT_EQUALS(s.queryOutcome,1);TS_ASSERT_EQUALS(h.point.w,17.0f);TS_ASSERT_EQUALS(h.normal.w,13.0f);
 }
};
