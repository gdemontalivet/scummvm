/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/specimenbeerelease.h"
#include <limits>
using namespace Reevengi::HD;
class SpecimenBeeReleaseTestSuite:public CxxTest::TestSuite {
 bool has(const Common::Array<SpecimenBeeReleaseRequest> &r,SpecimenBeeReleaseOperation op,uint a) {for(const auto &e:r)if(e.operation==op && e.a==a)return true;return false;}
 public:
 void testStartupRequestsOriginalOwnershipAndPose(){
  SpecimenBeeReleaseState s;SpecimenBeeReleaseInput i;Common::Array<SpecimenBeeReleaseRequest> r;
  TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(s.painDelay,118.f);TS_ASSERT_EQUALS(r.size(),13U);
  TS_ASSERT_EQUALS(r[0].operation,kSpecimenReleaseFlag);TS_ASSERT_EQUALS(r[0].a,1U);TS_ASSERT_EQUALS(r[0].b,79U);
  TS_ASSERT_EQUALS(r[4].operation,kSpecimenReleaseSpawn);TS_ASSERT_EQUALS(r[5].operation,kSpecimenReleaseBind);TS_ASSERT_EQUALS(r[7].operation,kSpecimenReleaseDisableBee);
  TS_ASSERT_EQUALS(r[11].operation,kSpecimenReleaseCamera);TS_ASSERT_EQUALS(r[11].a,2U);
  TS_ASSERT_EQUALS(specimenBeeReleaseScale(false).x(),.44999998807907104f);TS_ASSERT_EQUALS(specimenBeeReleaseScale(true).x(),1.f);
  TS_ASSERT_EQUALS(specimenBeeReleaseYaw(true),-2.7950000762939453f);
 }
 void testEmergenceWaitsRealMotionAndRestoresAuthoredCamera(){
  SpecimenBeeReleaseState s;s.phase=1;SpecimenBeeReleaseInput i;Common::Array<SpecimenBeeReleaseRequest> r;
  TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT(has(r,kSpecimenReleaseBeeMotion,31));TS_ASSERT(!has(r,kSpecimenReleaseCamera,4));
  TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT(r.empty());TS_ASSERT_EQUALS(s.phase,2U);
  i.beeMotionFinished=true;TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT_EQUALS(s.phase,4U);TS_ASSERT_EQUALS(r.size(),3U);TS_ASSERT_EQUALS(r[1].operation,kSpecimenReleaseCamera);TS_ASSERT_EQUALS(r[1].a,4U);
 }
 void testMalePairUsesActualClipsAndSingleDelayedPainCue(){
  SpecimenBeeReleaseState s;s.phase=4;s.painDelay=118;SpecimenBeeReleaseInput i;i.frameStep=3;Common::Array<SpecimenBeeReleaseRequest> r;
  TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT_EQUALS(s.phase,5U);TS_ASSERT_EQUALS(s.painDelay,115.f);TS_ASSERT(has(r,kSpecimenReleasePlayerMotion,56));TS_ASSERT(has(r,kSpecimenReleaseBeeMotion,30));TS_ASSERT(!has(r,kSpecimenReleaseEnableBee,0));
  i.frameStep=114;TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT_EQUALS(s.painDelay,1.f);TS_ASSERT(r.empty());
  i.frameStep=2;TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT_EQUALS(s.painDelay,0.f);TS_ASSERT_EQUALS(r.size(),1U);TS_ASSERT_EQUALS(r[0].operation,kSpecimenReleaseRoomSound);TS_ASSERT_EQUALS(r[0].a,2U);TS_ASSERT_EQUALS(r[0].b,8U);
  TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT(r.empty());
 }
 void testFemalePairUsesControllerActionAndNoMalePainTimer(){
  SpecimenBeeReleaseState s;s.phase=4;s.painDelay=118;SpecimenBeeReleaseInput i;i.sex=1;i.frameStep=120;Common::Array<SpecimenBeeReleaseRequest> r;
  TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT(has(r,kSpecimenReleasePlayerMotion,25));TS_ASSERT(has(r,kSpecimenReleaseEnableBee,0));TS_ASSERT(has(r,kSpecimenReleaseBeeAction,1));TS_ASSERT(!has(r,kSpecimenReleaseBeeMotion,30));TS_ASSERT_EQUALS(s.painDelay,118.f);
  TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT(r.empty());
 }
 void testCompletionDamagesExactlyOnceAndEnablesCrest(){
  SpecimenBeeReleaseState s;s.phase=5;SpecimenBeeReleaseInput i;i.playerMotionFinished=true;Common::Array<SpecimenBeeReleaseRequest> r;
  TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT(s.complete);TS_ASSERT_EQUALS(s.phase,6U);TS_ASSERT_EQUALS(r.size(),10U);
  TS_ASSERT_EQUALS(r[0].operation,kSpecimenReleasePlayerDamage);TS_ASSERT_EQUALS(r[0].a,10U);TS_ASSERT_EQUALS(r[1].operation,kSpecimenReleasePlayerQuerySet);TS_ASSERT_EQUALS(r[1].a,12U);
  TS_ASSERT_EQUALS(r[4].operation,kSpecimenReleaseEnableArea);TS_ASSERT_EQUALS(r[4].a,13U);TS_ASSERT_EQUALS(r[5].operation,kSpecimenReleaseControlClear);TS_ASSERT_EQUALS(r[5].a,18U);TS_ASSERT_EQUALS(r[6].a,17U);TS_ASSERT_EQUALS(r[9].operation,kSpecimenReleaseFinish);
  TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT(r.empty());
 }
 void testMissingActorsFollowOriginalNoOwnerBranches(){
  SpecimenBeeReleaseState s;s.phase=1;SpecimenBeeReleaseInput i;i.playerPresent=i.beePresent=i.specimenPresent=i.spawnSucceeded=false;Common::Array<SpecimenBeeReleaseRequest> r;
  TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT_EQUALS(s.phase,4U);TS_ASSERT(!has(r,kSpecimenReleaseBeeMotion,31));
  TS_ASSERT(advanceSpecimenBeeRelease(s,i,r));TS_ASSERT(s.complete);TS_ASSERT(!has(r,kSpecimenReleasePlayerDamage,10));TS_ASSERT(has(r,kSpecimenReleaseEnableArea,13));
 }
 void testInvalidInputConservesPriorStateAndOutput(){
  SpecimenBeeReleaseState s;s.phase=5;s.painDelay=17;SpecimenBeeReleaseInput i;i.frameStep=std::numeric_limits<float>::quiet_NaN();Common::Array<SpecimenBeeReleaseRequest> r;SpecimenBeeReleaseRequest marker;marker.a=123;r.push_back(marker);
  TS_ASSERT(!advanceSpecimenBeeRelease(s,i,r));TS_ASSERT_EQUALS(s.phase,5U);TS_ASSERT_EQUALS(s.painDelay,17.f);TS_ASSERT_EQUALS(r.size(),1U);TS_ASSERT_EQUALS(r[0].a,123U);
 }
};
