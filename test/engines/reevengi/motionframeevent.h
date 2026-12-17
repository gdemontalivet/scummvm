/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/motionframeevent.h"
#include "engines/reevengi/hd/motioncontroller.h"
#include <limits>
class HDMotionFrameEventTestSuite:public CxxTest::TestSuite {
public:
 void testControllerViewReadsSource1CInsteadOfDistinct24InBothDirections(){
  using namespace Reevengi::HD;MotionControllerState s;s.frame=13.75f;s.integerFrame=13;s.previousInteger=12;bool hit=true;
  TS_ASSERT(crossedControllerMotionFrame(s,nullptr,13,hit));TS_ASSERT(!hit);
  s.integerFrame=12;s.previousInteger=13;TS_ASSERT(crossedControllerMotionFrame(s,nullptr,13,hit));TS_ASSERT(hit);
  s.flags=0x40;s.frame=10.75f;s.integerFrame=15;s.previousInteger=8;
  TS_ASSERT(crossedControllerMotionFrame(s,nullptr,13,hit));TS_ASSERT(hit);
  s.integerFrame=12;s.previousInteger=15;TS_ASSERT(crossedControllerMotionFrame(s,nullptr,13,hit));TS_ASSERT(!hit);
 }
 void testCompletionQueryAndMaintenancePublishDifferentMarkerEpochsWithoutAnExtraClock(){
  using namespace Reevengi::HD;MotionControllerState s;MotionControllerModel m;
  s.frame=s.publishedFrame=12.25f;s.integerFrame=12;s.previousInteger=777;m.slots[0].frame=13.75f;m.slots[0].end=60;m.slots[0].status=2;
  TS_ASSERT(publishMotionControllerFrame(s,&m));
  uint result=99;bool hit=false;TS_ASSERT(queryMotionCompletion(s,&m,result));TS_ASSERT_EQUALS(result,0U);
  TS_ASSERT(crossedControllerMotionFrame(s,&m,13,hit));TS_ASSERT(hit);TS_ASSERT_EQUALS(m.slots[0].frame,13.75f);
  TS_ASSERT(maintainMotionController(s,&m,nullptr));TS_ASSERT_EQUALS(s.integerFrame,13U);TS_ASSERT_EQUALS(s.previousInteger,777U);
  TS_ASSERT(crossedControllerMotionFrame(s,&m,13,hit));TS_ASSERT(!hit);TS_ASSERT_EQUALS(m.slots[0].frame,13.75f);
 }
 void testControllerViewPreservesActualModelMetadataAndInitialZeroShortcut(){
  using namespace Reevengi::HD;MotionControllerState s;s.flags=1;s.frame=2;s.integerFrame=18;s.end=20;
  bool hit=true;TS_ASSERT(!crossedControllerMotionFrame(s,nullptr,19,hit));TS_ASSERT(hit);
  MotionControllerModel m;m.slots[0].status=4;TS_ASSERT(crossedControllerMotionFrame(s,&m,19,hit));TS_ASSERT(hit);
  m.slots[0].status=0;TS_ASSERT(crossedControllerMotionFrame(s,&m,19,hit));TS_ASSERT(!hit);
  s.frame=0;s.sampleState=1;TS_ASSERT(crossedControllerMotionFrame(s,nullptr,0,hit));TS_ASSERT(hit);
 }
 void testBeeAttackFrameThirteenIsCrossedOnlyOnceAcrossAnOrdinaryStep(){
  using namespace Reevengi::HD;MotionFrameEventState s;s.currentFrame18=13.75f;s.previousInteger1C=12;bool hit=false;
  TS_ASSERT(crossedMotionFrame(s,13,hit));TS_ASSERT(hit);TS_ASSERT(crossedMotionFrame(s,14,hit));TS_ASSERT(!hit);
  s.previousInteger1C=13;TS_ASSERT(crossedMotionFrame(s,13,hit));TS_ASSERT(!hit);
 }
 void testReverseCrossingUsesOppositeHalfOpenInterval(){
  using namespace Reevengi::HD;MotionFrameEventState s;s.flags4C=0x40;s.currentFrame18=10.9f;s.previousInteger1C=15;bool hit=false;
  TS_ASSERT(crossedMotionFrame(s,13,hit));TS_ASSERT(hit);TS_ASSERT(crossedMotionFrame(s,15,hit));TS_ASSERT(!hit);
  TS_ASSERT(crossedMotionFrame(s,10,hit));TS_ASSERT(hit);TS_ASSERT(crossedMotionFrame(s,9,hit));TS_ASSERT(!hit);
 }
 void testInitialFrameZeroShortcutPrecedesUnboundModelMetadata(){
  using namespace Reevengi::HD;MotionFrameEventState s;s.initial20=1;s.flags4C=1;s.currentFrame18=.8f;bool hit=false;
  TS_ASSERT(crossedMotionFrame(s,0,hit));TS_ASSERT(hit);
  TS_ASSERT(!crossedMotionFrame(s,1,hit));TS_ASSERT(hit);
  s.modelSlotPresent=true;TS_ASSERT(crossedMotionFrame(s,0,hit));TS_ASSERT(hit);
  s.initial20=0;TS_ASSERT(crossedMotionFrame(s,0,hit));TS_ASSERT(!hit);
 }
 void testActualModelWordBitFourIsReachedOnlyThroughSlotFlagOne(){
  using namespace Reevengi::HD;MotionFrameEventState s;s.currentFrame18=2;s.previousInteger1C=18;s.frameCount14=20;
  s.modelSlotPresent=true;s.modelSlotFlags4A6=4;bool hit=false;
  TS_ASSERT(crossedMotionFrame(s,19,hit));TS_ASSERT(!hit);
  s.flags4C=1;TS_ASSERT(crossedMotionFrame(s,19,hit));TS_ASSERT(hit);
  TS_ASSERT(crossedMotionFrame(s,1,hit));TS_ASSERT(hit);TS_ASSERT(crossedMotionFrame(s,10,hit));TS_ASSERT(!hit);
  s.modelSlotFlags4A6=0;TS_ASSERT(crossedMotionFrame(s,19,hit));TS_ASSERT(!hit);
 }
 void testSpecialReverseUsesLiteralSourceIntervals(){
  using namespace Reevengi::HD;MotionFrameEventState s;s.currentFrame18=18;s.previousInteger1C=2;s.frameCount14=20;
  s.flags4C=0x41;s.modelSlotPresent=true;s.modelSlotFlags4A6=4;bool hit=false;
  TS_ASSERT(crossedMotionFrame(s,19,hit));TS_ASSERT(hit);TS_ASSERT(crossedMotionFrame(s,1,hit));TS_ASSERT(!hit);
  // Preserve the original formula even in unusual nonwrapped input.
  s.currentFrame18=2;s.previousInteger1C=8;TS_ASSERT(crossedMotionFrame(s,19,hit));TS_ASSERT(hit);
 }
 void testNonfiniteReachedCountAndMissingModelOwnerRefuseAtomically(){
  using namespace Reevengi::HD;MotionFrameEventState s;s.currentFrame18=2;s.previousInteger1C=1;s.flags4C=1;bool hit=true;
  TS_ASSERT(!crossedMotionFrame(s,13,hit));TS_ASSERT(hit);
  s.modelSlotPresent=true;s.modelSlotFlags4A6=4;s.frameCount14=std::numeric_limits<float>::infinity();
  TS_ASSERT(!crossedMotionFrame(s,13,hit));TS_ASSERT(hit);
  s.previousInteger1C=2;TS_ASSERT(crossedMotionFrame(s,13,hit));TS_ASSERT(!hit);
 }
 void testUnsignedMarkerAndInvalidCurrentFrameAreDistinct(){
  using namespace Reevengi::HD;MotionFrameEventState s;s.previousInteger1C=0x80000000U;s.currentFrame18=4294967040.f;bool hit=false;
  TS_ASSERT(crossedMotionFrame(s,0xffffff00U,hit));TS_ASSERT(hit);
  s.currentFrame18=-.1f;TS_ASSERT(!crossedMotionFrame(s,13,hit));TS_ASSERT(hit);
  s.currentFrame18=std::numeric_limits<float>::quiet_NaN();TS_ASSERT(!crossedMotionFrame(s,13,hit));TS_ASSERT(hit);
 }
};
