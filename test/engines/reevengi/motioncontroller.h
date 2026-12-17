/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/motioncontroller.h"
class HDMotionControllerTestSuite:public CxxTest::TestSuite {
 class Bindings:public Reevengi::HD::MotionControllerHost {
 public:
  Common::Array<Reevengi::HD::MotionControllerBinding> calls;bool refuse=false;
  uint assigned=0,refreshed=0,tested=0;
  bool bind(Reevengi::HD::MotionControllerModel &m,const Reevengi::HD::MotionControllerBinding &r)override{
   calls.push_back(r);auto &slot=m.slots[r.channel];slot.id=r.motion;slot.frame=slot.previous=r.start;slot.end=30+r.motion;slot.speed=r.speed;slot.options=r.options;slot.status=2;return !refuse;
  }
  bool assignSignals(Reevengi::HD::MotionControllerState &,uint32,uint32)override{++assigned;return true;}
  bool refreshSignal(Reevengi::HD::MotionControllerState &s,uint channel)override{++refreshed;s.markers[channel]=0xc080;return true;}
  bool signalWindow(Reevengi::HD::MotionControllerState &,byte mask,uint channel,bool &present)override{++tested;TS_ASSERT_EQUALS(mask,0x80);present=channel==1;return true;}
 };
 class Clock:public Reevengi::HD::MotionChannelClockHost {
 public:
  bool transitionCurve(Reevengi::HD::MotionChannelSlot &,uint,float ratio,float &value)override{value=ratio;return true;}
  bool releaseBoneOwners(Reevengi::HD::MotionChannelSlot &,uint)override{return true;}
  bool wrapRoot(Reevengi::HD::MotionChannelSlot &,uint,bool,uint)override{return true;}
  bool sampleCache(Reevengi::HD::MotionChannelSlot &,uint,float)override{return true;}
 };
public:
 void testRepeatedCompletionQueriesDoNotAdvanceAndCanPredictBoundary(){
  using namespace Reevengi::HD;MotionControllerState s;MotionControllerModel model;auto &slot=model.slots[0];slot.id=2;slot.end=5;slot.options=4;slot.markerStreamsBound=true;Clock clock;uint result=9;
  for(uint i=0;i<100;++i){TS_ASSERT(queryMotionCompletion(s,&model,result));TS_ASSERT_EQUALS(result,0U);TS_ASSERT_EQUALS(slot.frame,0.f);}
  model.units=2;TS_ASSERT(advanceMotionChannel(slot,2,0,clock));TS_ASSERT(publishMotionControllerFrame(s,&model));TS_ASSERT_EQUALS(s.frame,2.f);
  TS_ASSERT(queryMotionCompletion(s,&model,result));TS_ASSERT_EQUALS(result,0U);
  TS_ASSERT(advanceMotionChannel(slot,2,0,clock));TS_ASSERT(publishMotionControllerFrame(s,&model));TS_ASSERT_EQUALS(s.frame,4.f);
  TS_ASSERT(queryMotionCompletion(s,&model,result));TS_ASSERT_EQUALS(result,1U);TS_ASSERT(slot.frame<slot.end);
  TS_ASSERT(queryMotionCompletion(s,&model,result));TS_ASSERT_EQUALS(slot.frame,4.f);
 }
 void testSynchronizationChangesOnlySourceBodyChannelsAndRetainsHead(){
  using namespace Reevengi::HD;MotionControllerState s;s.frame=12;s.speed=-.5f;s.flags=0xa101;s.weight=128;MotionControllerModel m;m.slots[0].id=4;m.slots[1].id=12;m.slots[2].id=22;m.slots[2].frame=7;m.slots[2].speed=.75f;
  TS_ASSERT(synchronizeMotionController(s,&m));TS_ASSERT_EQUALS(m.slots[0].frame,12.f);TS_ASSERT_EQUALS(m.slots[1].previous,12.f);TS_ASSERT_EQUALS(m.slots[0].speed,-.5f);TS_ASSERT_EQUALS(m.slots[1].options,0x541U);TS_ASSERT_DELTA(m.slots[1].weight,128.f/255.f,.000001f);
  TS_ASSERT_EQUALS(m.slots[2].frame,7.f);TS_ASSERT_EQUALS(m.slots[2].speed,.75f);TS_ASSERT(s.sampleChanged);
  m.slots[0].frame=13;m.slots[1].frame=14;TS_ASSERT(synchronizeMotionController(s,&m));TS_ASSERT_EQUALS(m.slots[0].frame,13.f);TS_ASSERT_EQUALS(m.slots[1].frame,14.f);
 }
 void testRepeatedBlendKeepsFramesButSingleAssignmentRestartsSameMotion(){
  using namespace Reevengi::HD;MotionControllerState s;s.frame=s.publishedFrame=15;MotionControllerModel m;m.slots[0].id=4;m.slots[1].id=12;m.slots[0].frame=15;m.slots[1].frame=16;Bindings host;
  TS_ASSERT(assignControllerBlend(s,&m,4,12,0,0,10,90,Math::Vector3d(),&host));TS_ASSERT(host.calls.empty());TS_ASSERT_EQUALS(m.slots[0].frame,15.f);TS_ASSERT_EQUALS(m.slots[1].frame,16.f);TS_ASSERT_EQUALS(s.weight,90);
  TS_ASSERT(assignControllerMotion(s,&m,4,0,0,10,Math::Vector3d(),&host));TS_ASSERT_EQUALS(host.calls.size(),2U);TS_ASSERT(host.calls[0].main);TS_ASSERT_EQUALS(host.calls[1].channel,1U);TS_ASSERT_EQUALS(m.slots[0].frame,0.f);
 }
 void testHeadRequestHasIndependentFourUnitBlendAndStatusQuery(){
  using namespace Reevengi::HD;MotionControllerState s;s.speed=.5f;MotionControllerModel m;Bindings host;
  TS_ASSERT(assignControllerHead(s,&m,21,1,11,&host));TS_ASSERT_EQUALS(host.calls.size(),1U);TS_ASSERT_EQUALS(host.calls[0].channel,2U);TS_ASSERT_EQUALS(host.calls[0].duration,4.f);TS_ASSERT_EQUALS(host.calls[0].start,11.f);TS_ASSERT_EQUALS(host.calls[0].speed,.5f);TS_ASSERT_EQUALS(m.slots[2].weight,1.f);
  m.slots[2].frame=12;TS_ASSERT(assignControllerHead(s,&m,21,0,0,&host));TS_ASSERT_EQUALS(host.calls.size(),1U);TS_ASSERT_EQUALS(m.slots[2].frame,12.f);
  m.slots[2].status=4;bool complete=false;TS_ASSERT(queryHeadMotionCompletion(&m,complete));TS_ASSERT(complete);TS_ASSERT(queryHeadMotionCompletion(nullptr,complete));TS_ASSERT(!complete);
 }
 void testSingleAssignmentPreservesUnsignedStartAndSignalOwnership(){
  using namespace Reevengi::HD;MotionControllerState s;s.signalsBound=true;MotionControllerModel m;Bindings host;
  TS_ASSERT(assignControllerMotion(s,&m,5,0xffffffffU,0x40,3,Math::Vector3d(1,2,3),&host));TS_ASSERT_EQUALS(host.calls[0].start,4294967296.f);TS_ASSERT_EQUALS(host.calls[0].speed,-1.f);TS_ASSERT_EQUALS(s.integerFrame,0U);TS_ASSERT_EQUALS(s.resetVector,Math::Vector3d(1,2,3));
  TS_ASSERT_EQUALS(host.assigned,1U);TS_ASSERT_EQUALS(host.refreshed,3U);TS_ASSERT_EQUALS(host.tested,3U);TS_ASSERT_EQUALS(s.event50,1U);for(uint i=0;i<3;++i)TS_ASSERT_EQUALS(s.markers[i],0x80);TS_ASSERT(s.signalsAssigned);
 }
 void testCompletionResultsAndLoopOnlyDisplacementCleanup(){
  using namespace Reevengi::HD;MotionControllerState s;s.flags=s.publishedFlags=1;s.frame=s.publishedFrame=2.75f;s.displacement=s.pending=Math::Vector3d(1,2,3);MotionControllerModel m;m.slots[0].id=4;m.slots[0].status=1;uint result=0;
  TS_ASSERT(queryMotionCompletion(s,&m,result));TS_ASSERT_EQUALS(result,2U);TS_ASSERT_EQUALS(s.integerFrame,2U);TS_ASSERT_EQUALS(s.displacement,Math::Vector3d());TS_ASSERT_EQUALS(s.pending,Math::Vector3d());
  s.flags=s.publishedFlags=0;s.displacement=Math::Vector3d(1,2,3);TS_ASSERT(queryMotionCompletion(s,&m,result));TS_ASSERT_EQUALS(result,1U);TS_ASSERT_EQUALS(s.displacement,Math::Vector3d(1,2,3));
 }
 void testPublicationAndBothSourceSecondaryRetirementModes(){
  using namespace Reevengi::HD;MotionControllerState s;s.duration=1;s.secondaryTransition=1;s.secondaryFrom=1;s.secondaryBlend=1;MotionControllerModel m;m.units=2;m.slots[0].frame=6;m.slots[1].id=12;Bindings host;
  TS_ASSERT(publishMotionControllerFrame(s,&m));TS_ASSERT_EQUALS(s.frame,6.f);TS_ASSERT_EQUALS(s.publishedFrame,6.f);TS_ASSERT_EQUALS(s.duration,0.f);
  TS_ASSERT(maintainMotionController(s,&m,&host));TS_ASSERT_DELTA(m.slots[1].weight,.8f,.000001f);TS_ASSERT(host.calls.empty());
  for(uint i=0;i<5 && s.secondaryTransition;++i)TS_ASSERT(maintainMotionController(s,&m,&host));TS_ASSERT_EQUALS(s.secondaryTransition,0U);TS_ASSERT_EQUALS(m.slots[1].weight,0.f);TS_ASSERT_EQUALS(host.calls.back().motion,0xffffU);
  s.secondaryTransition=2;m.slots[1].id=12;m.slots[1].status=0x100;host.calls.clear();TS_ASSERT(maintainMotionController(s,&m,&host));TS_ASSERT(host.calls.empty());m.slots[1].status=2;TS_ASSERT(maintainMotionController(s,&m,&host));TS_ASSERT_EQUALS(s.secondary,0xffffU);
 }
 void testMissingOwnersAndRefusedBindingDoNotPublishPartialState(){
  using namespace Reevengi::HD;MotionControllerState s;s.frame=s.publishedFrame=7;MotionControllerModel m;m.slots[0].id=4;m.slots[0].frame=7;Bindings host;host.refuse=true;
  TS_ASSERT(!assignControllerMotion(s,&m,5,0,0,0,Math::Vector3d(),&host));TS_ASSERT_EQUALS(s.frame,7.f);TS_ASSERT_EQUALS(m.slots[0].id,4);TS_ASSERT_EQUALS(m.slots[0].frame,7.f);TS_ASSERT_EQUALS(host.calls.size(),1U);
  TS_ASSERT(!assignControllerMotion(s,&m,5,0,0,0,Math::Vector3d(),nullptr));TS_ASSERT(assignControllerMotion(s,nullptr,5,0,0,0,Math::Vector3d(),nullptr));uint result=0;TS_ASSERT(queryMotionCompletion(s,nullptr,result));TS_ASSERT_EQUALS(result,1U);
 }
};
