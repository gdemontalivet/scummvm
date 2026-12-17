#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/yawnactor.h"
#include <limits>
class HDYawnActorTestSuite : public CxxTest::TestSuite {
 class Host : public Reevengi::HD::YawnActorBaseHost {public:
  uint reads=0,refuse=~0U,missing=~0U;byte ids[2]={};
  bool actorBaseBone(byte id,Math::Vector3d &point,bool &present)override {
   ids[reads++]=id;if(id==refuse)return false;present=id!=missing;point=Math::Vector3d(id,id+1,id+2);return true;
  }
 };
public:
 void testSourceDisabledAnchorsDoNotReadPoseOrClearStaleCoordinates() {
  using namespace Reevengi::HD;YawnActorBaseState state;state.points[0]=Math::Vector4d(4,5,6,7);Host h;
  TS_ASSERT(advanceYawnActorBase(state,h));TS_ASSERT_EQUALS(h.reads,0U);TS_ASSERT_EQUALS(state.points[0],Math::Vector4d(4,5,6,7));
 }
 void testAnchorsReadLowByteIdsInOrderAndClearOnlyPresentFourthComponent() {
  using namespace Reevengi::HD;YawnActorBaseState state;state.boneIds[0]=0x123411;state.boneIds[1]=0xff;
  state.points[1]=Math::Vector4d(4,5,6,7);Host h;h.missing=255;
  TS_ASSERT(advanceYawnActorBase(state,h));TS_ASSERT_EQUALS(h.reads,2U);TS_ASSERT_EQUALS(h.ids[0],17);TS_ASSERT_EQUALS(h.ids[1],255);
  TS_ASSERT_EQUALS(state.points[0],Math::Vector4d(17,18,19,0));TS_ASSERT_EQUALS(state.points[1],Math::Vector4d(4,5,6,7));
 }
 void testUnavailableSecondPoseDoesNotPublishFirstAnchor() {
  using namespace Reevengi::HD;YawnActorBaseState state;state.boneIds[0]=17;state.boneIds[1]=18;state.points[0]=Math::Vector4d(4,5,6,7);Host h;h.refuse=18;
  TS_ASSERT(!advanceYawnActorBase(state,h));TS_ASSERT_EQUALS(h.reads,2U);TS_ASSERT_EQUALS(state.points[0],Math::Vector4d(4,5,6,7));
 }
 void testBodyTargetArrivesInExactlyTheAuthoredNumberOfUpdates() {
  using namespace Reevengi::HD;YawnBodyDimensions body;body.radius=10;body.offset=-20;body.targetRadius=40;body.targetOffset=10;body.updates=3;
  for(uint i=0;i<3;++i){TS_ASSERT(advanceYawnBodyDimensions(body));TS_ASSERT_EQUALS(body.updates,2-int(i));TS_ASSERT_DELTA(body.radius,20+10*i,.00001);TS_ASSERT_DELTA(body.offset,-10+10*int(i),.00001);}
  body.targetRadius=80;TS_ASSERT(advanceYawnBodyDimensions(body));TS_ASSERT_EQUALS(body.radius,40.f);
 }
 void testNegativeBodyCounterRetainsSourceSignedReciprocalAndDecrement() {
  using namespace Reevengi::HD;YawnBodyDimensions body;body.radius=10;body.offset=-20;body.targetRadius=40;body.targetOffset=10;body.updates=-2;
  TS_ASSERT(advanceYawnBodyDimensions(body));TS_ASSERT_EQUALS(body.updates,-3);TS_ASSERT_EQUALS(body.radius,-5.f);TS_ASSERT_EQUALS(body.offset,-35.f);
 }
 void testBodyArithmeticRefusalIsAtomicAndZeroCounterDoesNotReadTargets() {
  using namespace Reevengi::HD;YawnBodyDimensions body;body.targetOffset=std::numeric_limits<float>::infinity();body.updates=2;
  TS_ASSERT(!advanceYawnBodyDimensions(body));TS_ASSERT_EQUALS(body.radius,50.f);TS_ASSERT_EQUALS(body.updates,2);
  body.updates=0;TS_ASSERT(advanceYawnBodyDimensions(body));TS_ASSERT_EQUALS(body.radius,50.f);
 }
};
