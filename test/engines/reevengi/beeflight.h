/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/beeflight.h"
#include "common/array.h"
#include <limits>
using namespace Reevengi::HD;
class BeeFlightTestSuite:public CxxTest::TestSuite {
 class Owner:public BeeFlightMotionOwner {public:uint motion[2]={3,4},after=0;Common::Array<uint> reads;Common::Array<BeeFlightMotionRequest> requests;
  bool currentMotion(uint slot,uint &result)override{reads.push_back(slot);result=motion[slot];return true;}
  bool request(const BeeFlightMotionRequest &r)override{requests.push_back(r);if(r.operation==kBeeFlightPrimary){motion[0]=3;motion[1]=after;}return true;}
 };
 public:
 void testSteeringEarlyBrakeAndCounterTurnDoNotRequestYaw(){
  BeeFlightSteeringState s;s.turnRate=.3f;s.yaw=2;
  TS_ASSERT(advanceBeeFlightSteering(s,1,1,.1f,.2f,1));TS_ASSERT_DELTA(s.turnRate,.1f,.000001f);TS_ASSERT_EQUALS(s.yaw,2.f);TS_ASSERT(!s.yawRequested);
  s.turnRate=-.1f;TS_ASSERT(advanceBeeFlightSteering(s,1,1,.1f,.2f,1));TS_ASSERT_EQUALS(s.turnRate,0.f);TS_ASSERT_EQUALS(s.yaw,2.f);TS_ASSERT(!s.yawRequested);
 }
 void testSteeringUsesSourceTrapezoidAndOriginalZeroSignBranch(){
  BeeFlightSteeringState s;s.turnRate=.1f;
  TS_ASSERT(advanceBeeFlightSteering(s,1,1,.1f,.2f,1));TS_ASSERT_EQUALS(s.turnRate,.2f);TS_ASSERT_DELTA(s.yaw,.15f,.000001f);TS_ASSERT(s.yawRequested);
  s=BeeFlightSteeringState();TS_ASSERT(advanceBeeFlightSteering(s,0,1,.1f,.2f,1));TS_ASSERT_EQUALS(s.turnRate,.2f);TS_ASSERT_EQUALS(s.yaw,.1f);
 }
 void testSourceBrakingCanCrossThroughZeroWithoutInventedClamp(){
  BeeFlightSteeringState s;s.turnRate=.1f;
  TS_ASSERT(advanceBeeFlightSteering(s,.01f,1,.1f,.2f,1));TS_ASSERT_EQUALS(s.turnRate,-.1f);TS_ASSERT_EQUALS(s.yaw,0.f);
  s.turnRate=-.1f;TS_ASSERT(advanceBeeFlightSteering(s,-.01f,1,.1f,.2f,1));TS_ASSERT_EQUALS(s.turnRate,.1f);TS_ASSERT_EQUALS(s.yaw,0.f);
 }
 void testHeightCapturesPreviousVelocityAndDoesNotIntegratePosition(){
  BeeFlightHeightState s;s.velocity=2;s.previousVelocity=-8;
  TS_ASSERT(advanceBeeFlightHeight(s,10,30,1,.1f,.2f,1));TS_ASSERT_EQUALS(s.previousVelocity,2.f);TS_ASSERT_EQUALS(s.velocity,1.8f);
  s.velocity=-1;TS_ASSERT(advanceBeeFlightHeight(s,10,30,1,.1f,6,1));TS_ASSERT_EQUALS(s.previousVelocity,-1.f);TS_ASSERT_EQUALS(s.velocity,-.9f);
 }
 void testHeightStoppingDistanceAndEqualTargetKeepSourceBranches(){
  BeeFlightHeightState s;s.velocity=1;TS_ASSERT(advanceBeeFlightHeight(s,10,10.01f,1,1,6,1));TS_ASSERT_EQUALS(s.previousVelocity,1.f);TS_ASSERT_EQUALS(s.velocity,-1.f);
  s=BeeFlightHeightState();TS_ASSERT(advanceBeeFlightHeight(s,10,10,1,1,6,1));TS_ASSERT_EQUALS(s.velocity,2.f);
 }
 void testSteeringAndHeightRefuseInvalidWithoutPublishing(){
  BeeFlightSteeringState s;s.turnRate=2;s.yaw=3;s.yawRequested=true;TS_ASSERT(!advanceBeeFlightSteering(s,1,0,.1f,1,1));TS_ASSERT_EQUALS(s.turnRate,2.f);TS_ASSERT_EQUALS(s.yaw,3.f);TS_ASSERT(s.yawRequested);
  BeeFlightHeightState h;h.velocity=2;h.previousVelocity=3;TS_ASSERT(!advanceBeeFlightHeight(h,1,std::numeric_limits<float>::infinity(),1,1,1,1));TS_ASSERT_EQUALS(h.velocity,2.f);TS_ASSERT_EQUALS(h.previousVelocity,3.f);
 }
 void testMotionRetainsWeightAndBothCompletionQueries(){
  Owner o;TS_ASSERT(synchronizeBeeFlightMotion(3.5f,8.5f,-.1f,o));TS_ASSERT_EQUALS(o.reads.size(),2U);TS_ASSERT_EQUALS(o.requests.size(),3U);TS_ASSERT_EQUALS(o.requests[0].operation,kBeeFlightWeight);TS_ASSERT_EQUALS(o.requests[0].a,97U);TS_ASSERT_EQUALS(o.requests[1].operation,kBeeFlightSecondaryComplete);TS_ASSERT_EQUALS(o.requests[2].operation,kBeeFlightPrimaryComplete);
 }
 void testMotionZeroTurnChecksBothDirectionsAndAlternatesEmptyBlend(){
  Owner o;TS_ASSERT(synchronizeBeeFlightMotion(1,2,0,o));TS_ASSERT_EQUALS(o.reads.size(),3U);TS_ASSERT_EQUALS(o.requests.size(),2U);TS_ASSERT_EQUALS(o.requests[1].operation,kBeeFlightBlend);TS_ASSERT_EQUALS(o.requests[1].b,5U);TS_ASSERT_EQUALS(o.requests[1].f,0U);
  o=Owner();o.motion[1]=5;TS_ASSERT(synchronizeBeeFlightMotion(1,2,0,o));TS_ASSERT_EQUALS(o.reads.size(),2U);TS_ASSERT_EQUALS(o.requests[1].b,4U);
 }
 void testMotionQueriesSecondaryAfterActualBaseOwnerAssignment(){
  Owner o;o.motion[0]=0;o.after=5;TS_ASSERT(synchronizeBeeFlightMotion(-1.75f,8.5f,.1f,o));TS_ASSERT_EQUALS(o.requests.size(),5U);TS_ASSERT_EQUALS(o.requests[1].operation,kBeeFlightPrimary);TS_ASSERT_EQUALS(o.requests[1].a,3U);TS_ASSERT_EQUALS(o.requests[1].b,0xffffffffU);TS_ASSERT_EQUALS(o.requests[1].d,8U);TS_ASSERT_EQUALS(o.requests[2].operation,kBeeFlightWeight);
 }
 void testMotionSaturatesBlendWeightAndRefusesBeforeOwnerCalls(){
  Owner o;o.motion[1]=0;TS_ASSERT(synchronizeBeeFlightMotion(1,2,100,o));TS_ASSERT_EQUALS(o.requests[1].operation,kBeeFlightBlend);TS_ASSERT_EQUALS(o.requests[1].f,255U);
  Owner refused;TS_ASSERT(!synchronizeBeeFlightMotion(std::numeric_limits<float>::quiet_NaN(),2,1,refused));TS_ASSERT(refused.reads.empty());TS_ASSERT(refused.requests.empty());
 }
};
