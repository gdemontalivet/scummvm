/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include <cmath>
#include "engines/reevengi/hd/motionassignment.h"
class HDMotionAssignmentTestSuite:public CxxTest::TestSuite {
 class Host:public Reevengi::HD::MotionAssignmentHost {public:
  uint calls=0;float sampled=0;bool refuse=false;
  bool sampleAssignedCache(Reevengi::HD::MotionChannelSlot &,Reevengi::HD::MotionAssignmentState &,uint,float frame)override{
   ++calls;sampled=frame;return !refuse;
  }
 };
 Reevengi::HD::MotionChannelResource resource(){
  Reevengi::HD::MotionChannelResource r;r.bound=true;r.frames=31;r.loopFrame=5;
  for(uint lane=0;lane<4;++lane){Reevengi::HD::MotionChannelMarkerRun run;run.value=1U<<lane;run.duration=31;r.markerRuns[lane].push_back(run);}return r;
 }
public:
 void testPrimaryFirstAssignmentAndSameIdReassignmentHaveDifferentTransitions(){
  using namespace Reevengi::HD;MotionChannelSlot slot;MotionAssignmentState state;MotionControllerBinding request;Host host;auto r=resource();bool resolved=false;
  request.motion=4;request.duration=9;request.start=3.75f;request.speed=.5f;
  TS_ASSERT(assignMotionChannel(slot,state,request,&r,true,host,resolved));TS_ASSERT(resolved);TS_ASSERT_EQUALS(slot.status,2);TS_ASSERT_EQUALS(slot.previousStatus,2);TS_ASSERT_EQUALS(slot.transitionDuration,9.f);TS_ASSERT_EQUALS(slot.transitionRemaining,0.f);TS_ASSERT_EQUALS(slot.blend,0.f);TS_ASSERT_EQUALS(slot.loop,0.f);TS_ASSERT_EQUALS(slot.frame,3.75f);TS_ASSERT_EQUALS(slot.weight,1.f);TS_ASSERT_EQUALS(host.sampled,3.f);
  slot.frame=20;TS_ASSERT(assignMotionChannel(slot,state,request,&r,true,host,resolved));TS_ASSERT_EQUALS(slot.status,0x102);TS_ASSERT_EQUALS(slot.previousStatus,2);TS_ASSERT_EQUALS(slot.transitionRemaining,9.f);TS_ASSERT_EQUALS(slot.blend,1.f);TS_ASSERT_EQUALS(slot.frame,3.75f);
 }
 void testOtherChannelFirstAssignmentStillTransitionsAndKeepsRawStart(){
  using namespace Reevengi::HD;MotionChannelSlot slot;MotionAssignmentState state;MotionControllerBinding request;Host host;auto r=resource();bool resolved=false;
  request.channel=2;request.motion=21;request.duration=4;request.start=500;request.speed=-1;
  TS_ASSERT(assignMotionChannel(slot,state,request,&r,true,host,resolved));TS_ASSERT_EQUALS(slot.status,0x102);TS_ASSERT_EQUALS(slot.interFrame,500.f);TS_ASSERT_EQUALS(slot.frame,30.f);TS_ASSERT_EQUALS(slot.previous,30.f);TS_ASSERT_EQUALS(slot.speed,-1.f);TS_ASSERT_EQUALS(host.sampled,30.f);
 }
 void testOvershootChangesAssignedFrameButNotRawMarkerStartOrInterFrame(){
  using namespace Reevengi::HD;MotionChannelSlot slot;slot.overshoot=5;MotionAssignmentState state;MotionControllerBinding request;Host host;auto r=resource();bool resolved=false;
  r.markerRuns[0].clear();for(uint i=0;i<8;++i){MotionChannelMarkerRun run;run.value=1U<<i;run.duration=4;r.markerRuns[0].push_back(run);}
  request.motion=4;request.start=2.5f;request.options=0x20000;
  TS_ASSERT(assignMotionChannel(slot,state,request,&r,true,host,resolved));TS_ASSERT_EQUALS(slot.frame,7.5f);TS_ASSERT_EQUALS(slot.interFrame,2.5f);TS_ASSERT_EQUALS(slot.overshoot,5.f);TS_ASSERT_EQUALS(slot.markers[0],3U);TS_ASSERT_EQUALS(host.sampled,7.f);
 }
 void testNegativeStartPreservedAndIntegerIndefiniteSampling(){
  using namespace Reevengi::HD;MotionChannelSlot slot;MotionAssignmentState state;MotionControllerBinding request;Host host;auto r=resource();bool resolved=false;
  request.motion=4;request.start=-2.75f;TS_ASSERT(assignMotionChannel(slot,state,request,&r,true,host,resolved));TS_ASSERT_EQUALS(slot.frame,-2.75f);TS_ASSERT_EQUALS(slot.interFrame,-2.75f);TS_ASSERT_EQUALS(host.sampled,-2.f);
  request.start=-4294967296.f;TS_ASSERT(assignMotionChannel(slot,state,request,&r,true,host,resolved));TS_ASSERT_EQUALS(host.sampled,-2147483648.f);
 }
 void testResourceAssignmentSetsOnlyCurrentMarkersAndShiftsActualAuxiliaryCache(){
  using namespace Reevengi::HD;MotionChannelSlot slot;MotionAssignmentState state;state.auxiliaryCache.resize(4);MotionControllerBinding request;Host host;auto r=resource();bool resolved=false;
  for(uint i=0;i<4;++i){slot.previousMarkers[i]=70+i;state.auxiliaryCache[i].value=10+i;state.auxiliaryCache[i].current=20+i;state.auxiliaryCache[i].previous=30+i;}
  r.auxiliaryCount=6;r.auxiliaryOffset=400;request.motion=4;r.motionFlags=3;
  TS_ASSERT(assignMotionChannel(slot,state,request,&r,true,host,resolved));TS_ASSERT_EQUALS(state.auxiliaryCount,4U);TS_ASSERT_EQUALS(state.auxiliaryOffset,400U);TS_ASSERT_EQUALS(slot.options,0U); // Headerflags apply only at laterrefresh.
  for(uint i=0;i<4;++i){TS_ASSERT_EQUALS(slot.markers[i],1U<<i);TS_ASSERT_EQUALS(slot.previousMarkers[i],70U+i);TS_ASSERT_EQUALS(state.auxiliaryCache[i].value,0U);TS_ASSERT_EQUALS(state.auxiliaryCache[i].current,0U);TS_ASSERT_EQUALS(state.auxiliaryCache[i].previous,20U+i);}
 }
 void testMissingResourceClearsOnlyTheSourceFieldsAndReportsFalseResolution(){
  using namespace Reevengi::HD;MotionChannelSlot slot;slot.id=4;slot.markerStreamsBound=true;MotionAssignmentState state;state.auxiliaryCache.resize(2);state.auxiliaryCount=2;state.auxiliaryOffset=90;MotionControllerBinding request;Host host;bool resolved=true;
  for(uint i=0;i<4;++i){slot.markers[i]=40+i;slot.previousMarkers[i]=50+i;}
  for(auto &cache:state.auxiliaryCache){cache.value=7;cache.current=8;cache.previous=9;}
  slot.frame=5;slot.previous=6;slot.interFrame=7;slot.end=30;slot.overshoot=2;request.motion=0xffff;request.options=0x104141;
  TS_ASSERT(assignMotionChannel(slot,state,request,nullptr,true,host,resolved));TS_ASSERT(!resolved);TS_ASSERT_EQUALS(slot.id,0xffff);TS_ASSERT_EQUALS(slot.options,0x101U);TS_ASSERT_EQUALS(slot.end,0.f);TS_ASSERT_EQUALS(slot.overshoot,2.f);TS_ASSERT(slot.markerStreamsBound);TS_ASSERT_EQUALS(host.calls,0U);TS_ASSERT_EQUALS(state.auxiliaryOffset,0U);
  for(uint i=0;i<4;++i){TS_ASSERT_EQUALS(slot.markers[i],0U);TS_ASSERT_EQUALS(slot.previousMarkers[i],50U+i);}
  for(const auto &cache:state.auxiliaryCache){TS_ASSERT_EQUALS(cache.value,0U);TS_ASSERT_EQUALS(cache.current,8U);TS_ASSERT_EQUALS(cache.previous,9U);}
 }
 void testAbsentModelAndUnboundAuxStorageAreDifferentBoundaries(){
  using namespace Reevengi::HD;MotionChannelSlot slot;MotionAssignmentState state;state.auxiliaryCache.resize(1);state.auxiliaryStorageBound=false;state.auxiliaryCache[0].value=7;MotionControllerBinding request;Host host;auto r=resource();bool resolved=true;
  request.motion=4;TS_ASSERT(assignMotionChannel(slot,state,request,&r,false,host,resolved));TS_ASSERT(!resolved);TS_ASSERT_EQUALS(state.auxiliaryCache[0].value,7U);TS_ASSERT_EQUALS(host.calls,0U);
  TS_ASSERT(!assignMotionChannel(slot,state,request,&r,true,host,resolved));TS_ASSERT_EQUALS(slot.id,0xffff);
 }
 void testMalformedNumericAndRefusedSamplerDoNotPublish(){
  using namespace Reevengi::HD;MotionChannelSlot slot;slot.id=4;slot.frame=9;MotionAssignmentState state;state.auxiliaryCache.resize(1);state.auxiliaryCache[0].current=17;MotionControllerBinding request;Host host;auto r=resource();bool resolved=false;
  request.motion=5;host.refuse=true;TS_ASSERT(!assignMotionChannel(slot,state,request,&r,true,host,resolved));TS_ASSERT_EQUALS(slot.id,4);TS_ASSERT_EQUALS(slot.frame,9.f);TS_ASSERT_EQUALS(state.auxiliaryCache[0].current,17U);TS_ASSERT(!resolved);
  host.refuse=false;request.channel=16;TS_ASSERT(!assignMotionChannel(slot,state,request,&r,true,host,resolved));request.channel=0;request.start=INFINITY;TS_ASSERT(!assignMotionChannel(slot,state,request,&r,true,host,resolved));request.start=0;r.frames=0;TS_ASSERT(!assignMotionChannel(slot,state,request,&r,true,host,resolved));
 }
};
