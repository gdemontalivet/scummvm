/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/motionmodelupdate.h"
class HDMotionModelUpdateTestSuite:public CxxTest::TestSuite {
 class Host:public Reevengi::HD::MotionModelUpdateHost {
 public:
  Common::Array<uint> trace;uint refused=0;bool activate=true;
  bool visit(uint op){trace.push_back(op);return refused!=op;}
  bool refresh(Reevengi::HD::MotionModelUpdateState &s,Reevengi::HD::MotionControllerModel &m)override{
   if(!visit(1))return false;for(auto &slot:m.slots)slot.status&=~2;if(activate)s.flags|=0x20000000;return true;
  }
  bool resetPose(Reevengi::HD::MotionModelUpdateState &,Reevengi::HD::MotionControllerModel &)override{return visit(2);}
  bool rootMotion(Reevengi::HD::MotionModelUpdateState &s,Reevengi::HD::MotionControllerModel &m)override{
   TS_ASSERT_EQUALS(m.slots[0].frame,4.75f);TS_ASSERT_EQUALS(s.intervals[0].to,6.25f);return visit(3);
  }
  bool ordinaryPose(Reevengi::HD::MotionModelUpdateState &,Reevengi::HD::MotionControllerModel &m)override{TS_ASSERT_EQUALS(m.slots[0].frame,4.75f);return visit(4);}
  bool specialPose(Reevengi::HD::MotionModelUpdateState &,Reevengi::HD::MotionControllerModel &)override{return visit(5);}
  bool advanceClock(Reevengi::HD::MotionModelUpdateState &,Reevengi::HD::MotionControllerModel &m)override{m.slots[0].frame+=m.units;return visit(6);}
 };
 static void setup(Reevengi::HD::MotionModelUpdateState &s,Reevengi::HD::MotionControllerModel &m){
  s.resourceBound=true;s.boneCount=49;s.channelCount=3;m.units=1.5f;m.slots[0].id=4;m.slots[0].frame=4.75f;m.slots[0].end=50;
 }
public:
 void testRefreshRootPoseThenClockOrderAndIntervals(){
  using namespace Reevengi::HD;MotionModelUpdateState s;MotionControllerModel m;setup(s,m);m.slots[0].status=2;Host host;
  TS_ASSERT(updateMotionModel(s,m,&host));TS_ASSERT_EQUALS(host.trace.size(),4U);TS_ASSERT_EQUALS(host.trace[0],1U);TS_ASSERT_EQUALS(host.trace[1],3U);TS_ASSERT_EQUALS(host.trace[2],4U);TS_ASSERT_EQUALS(host.trace[3],6U);
  TS_ASSERT_EQUALS(s.intervals[0].from,4.75f);TS_ASSERT_EQUALS(s.intervals[0].to,6.25f);TS_ASSERT_EQUALS(m.slots[0].frame,6.25f);
 }
 void testCombinedFlagsSelectSpecialPoseAndRetainHighBits(){
  using namespace Reevengi::HD;MotionModelUpdateState s;MotionControllerModel m;setup(s,m);s.flags=0x20000003;s.retainedFlags=0x100;m.slots[1].options=0x40;m.slots[2].options=0x80000008;Host host;
  TS_ASSERT(updateMotionModel(s,m,&host));TS_ASSERT_EQUALS(s.flags,0x20000148U);TS_ASSERT_EQUALS(host.trace[0],3U);TS_ASSERT_EQUALS(host.trace[1],5U);TS_ASSERT_EQUALS(host.trace[2],6U);
 }
 void testAbsentResourceOrZeroChannelsDoNotRequireOwners(){
  using namespace Reevengi::HD;MotionModelUpdateState s;MotionControllerModel m;TS_ASSERT(updateMotionModel(s,m,nullptr));s.resourceBound=true;s.channelCount=0;TS_ASSERT(updateMotionModel(s,m,nullptr));s.channelCount=3;TS_ASSERT(!updateMotionModel(s,m,nullptr));
 }
 void testEmptyModelResetsOnlyForPendingTransitionsThenClocks(){
  using namespace Reevengi::HD;MotionModelUpdateState s;MotionControllerModel m;setup(s,m);Host host;s.flags=0;m.slots[2].status=0x100;
  TS_ASSERT(updateMotionModel(s,m,&host));TS_ASSERT_EQUALS(host.trace.size(),2U);TS_ASSERT_EQUALS(host.trace[0],2U);TS_ASSERT_EQUALS(host.trace[1],6U);
 }
 void testPrimaryPoseSuppressionAndFloorSamplingAreSeparateFromClock(){
  using namespace Reevengi::HD;MotionModelUpdateState s;MotionControllerModel m;setup(s,m);s.flags=0x20000000;m.slots[0].options=0xa00;Host host;
  TS_ASSERT(updateMotionModel(s,m,&host));TS_ASSERT_EQUALS(host.trace.size(),2U);TS_ASSERT_EQUALS(host.trace[0],3U);TS_ASSERT_EQUALS(host.trace[1],6U);TS_ASSERT_EQUALS(s.intervals[0].from,4.f);TS_ASSERT_EQUALS(s.intervals[0].to,6.25f);
 }
 void testRefusedPoseConservesOwnedModelAndIntervalState(){
  using namespace Reevengi::HD;MotionModelUpdateState s;MotionControllerModel m;setup(s,m);s.flags=0x20000000;s.intervals[0].from=99;Host host;host.refused=4;
  TS_ASSERT(!updateMotionModel(s,m,&host));TS_ASSERT_EQUALS(m.slots[0].frame,4.75f);TS_ASSERT_EQUALS(s.intervals[0].from,99.f);TS_ASSERT_EQUALS(host.trace.size(),2U);
 }
 void testSourceCurveDefaultsAndExplicitParameters(){
  using namespace Reevengi::HD;float value=7;TS_ASSERT(evaluateMotionTransitionCurve(0,0,.5f,value));TS_ASSERT_EQUALS(value,.125f);TS_ASSERT(evaluateMotionTransitionCurve(0,1,.25f,value));TS_ASSERT_EQUALS(value,.15625f);
  TS_ASSERT(evaluateMotionTransitionCurve(1,1,.5f,value));TS_ASSERT_EQUALS(value,.875f);TS_ASSERT(evaluateMotionTransitionCurve(0,0,-1,value));TS_ASSERT_EQUALS(value,-1.f);
  const float previous=value;TS_ASSERT(!evaluateMotionTransitionCurve(1e30f,0,.5f,value));TS_ASSERT_EQUALS(value,previous);
 }
};
