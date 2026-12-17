/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/motionchannelclock.h"
class HDMotionChannelClockTestSuite:public CxxTest::TestSuite {
 struct Host:Reevengi::HD::MotionChannelClockHost {
  uint curves=0,releases=0,forward=0,reverse=0,samples=0;float ratio=0,sampled=0;bool accept=true;
  bool transitionCurve(Reevengi::HD::MotionChannelSlot &,uint,float r,float &value)override{++curves;ratio=r;value=r*r;return accept;}
  bool releaseBoneOwners(Reevengi::HD::MotionChannelSlot &,uint)override{++releases;return accept;}
  bool wrapRoot(Reevengi::HD::MotionChannelSlot &,uint,bool back,uint count)override{(back ? reverse:forward)+=count;return accept;}
  bool sampleCache(Reevengi::HD::MotionChannelSlot &,uint,float frame)override{++samples;sampled=frame;return accept;}
 };
 Reevengi::HD::MotionChannelSlot slot(){Reevengi::HD::MotionChannelSlot s;s.id=1;s.end=10;s.speed=1;s.options=4;s.markerStreamsBound=true;return s;}
public:
 void testRawUnsignedAssignmentStartDoesNotRefuseAClampedReverseClock(){
  using namespace Reevengi::HD;auto s=slot();s.interFrame=float(0xffffffffU);s.frame=10;s.speed=-1;Host h;
  TS_ASSERT(advanceMotionChannel(s,1,0,h));TS_ASSERT_EQUALS(s.frame,9.f);TS_ASSERT_EQUALS(s.interFrame,4294967296.f);TS_ASSERT_EQUALS(h.samples,1U);
  s.interFrame=INFINITY;TS_ASSERT(!advanceMotionChannel(s,1,0,h));TS_ASSERT_EQUALS(s.frame,9.f);
 }
 void testPredictiveStatusPrecedesTheReachedEndpoint(){
  using namespace Reevengi::HD;auto s=slot();s.frame=8;Host h;TS_ASSERT(advanceMotionChannel(s,1,0,h));TS_ASSERT_EQUALS(s.frame,9.f);TS_ASSERT_EQUALS(s.previous,8.f);TS_ASSERT_EQUALS(s.status,1);TS_ASSERT_EQUALS(s.previousStep,1.f);TS_ASSERT_EQUALS(h.samples,1U);
 }
 void testForwardReachedBoundaryClearsPredictionAndClamps(){
  using namespace Reevengi::HD;auto s=slot();s.frame=9;s.status=1;Host h;TS_ASSERT(advanceMotionChannel(s,1,0,h));TS_ASSERT_EQUALS(s.frame,10.f);TS_ASSERT_EQUALS(s.status,4);TS_ASSERT_EQUALS(s.previousStatus,1);TS_ASSERT_EQUALS(s.previous,9.f);TS_ASSERT_EQUALS(h.forward,0U);
 }
 void testReverseBoundaryRetainsBothSourceStatusBits(){
  using namespace Reevengi::HD;auto s=slot();s.frame=.5f;s.speed=-1;Host h;TS_ASSERT(advanceMotionChannel(s,1,0,h));TS_ASSERT_EQUALS(s.frame,0.f);TS_ASSERT_EQUALS(s.status,5);TS_ASSERT_EQUALS(s.previous,.5f);TS_ASSERT_EQUALS(s.previousStep,-1.f);
 }
 void testForwardLoopUsesAuthoredLoopFrameAndTwoMarkerRanges(){
  using namespace Reevengi::HD;auto s=slot();s.options=0;s.frame=9;s.loop=2;
  for(uint i=0;i<10;++i){MotionChannelMarkerRun r;r.duration=1;r.value=1U<<i;s.markerRuns[0].push_back(r);}Host h;
  TS_ASSERT(advanceMotionChannel(s,1,0,h));TS_ASSERT_EQUALS(s.frame,2.f);TS_ASSERT_EQUALS(s.status,4);TS_ASSERT_EQUALS(h.forward,1U);TS_ASSERT_EQUALS(h.reverse,0U);TS_ASSERT_EQUALS(s.markers[0],0x204U);
 }
 void testMultipleWrapsDoNotLoseRootOwnerWork(){
  using namespace Reevengi::HD;auto s=slot();s.options=0;s.frame=9;Host h;TS_ASSERT(advanceMotionChannel(s,30,0,h));TS_ASSERT_EQUALS(s.frame,9.f);TS_ASSERT_EQUALS(h.forward,3U);TS_ASSERT_EQUALS(h.samples,1U);
 }
 void testReverseLoopAddsTheActualPeriod(){
  using namespace Reevengi::HD;auto s=slot();s.options=0;s.frame=.25f;s.loop=2;s.speed=-1;Host h;TS_ASSERT(advanceMotionChannel(s,1,0,h));TS_ASSERT_EQUALS(s.frame,7.25f);TS_ASSERT_EQUALS(h.reverse,1U);TS_ASSERT_EQUALS(h.forward,0U);TS_ASSERT_EQUALS(s.previous,.25f);
 }
 void testEmptyChannelStillFinishesTransitionBeforeReturning(){
  using namespace Reevengi::HD;auto s=slot();s.id=0xffff;s.status=0x100;s.transitionRemaining=.5f;s.blend=1;s.previousStep=7;Host h;TS_ASSERT(advanceMotionChannel(s,1,0,h));TS_ASSERT_EQUALS(s.status,5);TS_ASSERT_EQUALS(s.transitionRemaining,0.f);TS_ASSERT_EQUALS(s.blend,0.f);TS_ASSERT_EQUALS(s.previousStep,7.f);TS_ASSERT_EQUALS(h.releases,1U);TS_ASSERT_EQUALS(h.samples,0U);
 }
 void testTransitionCurveIsAnExplicitRequiredOwner(){
  using namespace Reevengi::HD;auto s=slot();s.status=0x100;s.transitionRemaining=4;s.transitionDuration=8;s.blend=1;Host h;TS_ASSERT(advanceMotionChannel(s,1,0,h));TS_ASSERT_EQUALS(h.curves,1U);TS_ASSERT_EQUALS(h.ratio,.375f);TS_ASSERT_EQUALS(s.transitionRemaining,3.f);TS_ASSERT_EQUALS(s.blend,.140625f);TS_ASSERT(s.status&0x100);
 }
 void testSourcePauseOptionSkipsMarkersAndSampling(){
  using namespace Reevengi::HD;auto s=slot();s.options=0x14;s.frame=8;s.markers[0]=77;s.previousMarkers[0]=88;s.markerStreamsBound=false;Host h;TS_ASSERT(advanceMotionChannel(s,2,0,h));TS_ASSERT_EQUALS(s.frame,8.f);TS_ASSERT_EQUALS(s.previous,8.f);TS_ASSERT_EQUALS(s.status,1);TS_ASSERT_EQUALS(s.previousStep,2.f);TS_ASSERT_EQUALS(s.markers[0],77U);TS_ASSERT_EQUALS(s.previousMarkers[0],88U);TS_ASSERT_EQUALS(h.samples,0U);
 }
 void testMarkerRunsAccumulateAcrossSourceInterval(){
  using namespace Reevengi::HD;auto s=slot();MotionChannelMarkerRun a;a.value=1;a.duration=2;MotionChannelMarkerRun b;b.value=2;b.duration=3;s.markerRuns[0].push_back(a);s.markerRuns[0].push_back(b);s.markers[0]=99;s.markers[1]=77;Host h;
  TS_ASSERT(advanceMotionChannel(s,3,0,h));TS_ASSERT_EQUALS(s.frame,3.f);TS_ASSERT_EQUALS(s.markers[0],3U);TS_ASSERT_EQUALS(s.previousMarkers[0],99U);TS_ASSERT_EQUALS(s.markers[1],0U);TS_ASSERT_EQUALS(s.previousMarkers[1],77U);
 }
 void testMissingStreamsOrRefusedOwnersConserveClock(){
  using namespace Reevengi::HD;auto s=slot();s.frame=3;s.markerStreamsBound=false;Host h;TS_ASSERT(!advanceMotionChannel(s,1,0,h));TS_ASSERT_EQUALS(s.frame,3.f);TS_ASSERT_EQUALS(s.previous,0.f);TS_ASSERT_EQUALS(s.status,0);
  s.markerStreamsBound=true;h.accept=false;TS_ASSERT(!advanceMotionChannel(s,1,0,h));TS_ASSERT_EQUALS(s.frame,3.f);TS_ASSERT_EQUALS(s.previousStep,0.f);
 }
 void testNumericRefusalDoesNotPublishAFalseCompletedChannel(){
  using namespace Reevengi::HD;auto s=slot();s.speed=NAN;Host h;TS_ASSERT(!advanceMotionChannel(s,1,0,h));TS_ASSERT_EQUALS(s.status,0);TS_ASSERT_EQUALS(h.samples,0U);
 }
};
