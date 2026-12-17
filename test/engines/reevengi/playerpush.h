/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/playerpush.h"
#include <vector>
#include <cstring>
using namespace Reevengi::HD;
class PlayerPushTestSuite:public CxxTest::TestSuite {
public:
 static uint32 bits(float x){uint32 v;memcpy(&v,&x,4);return v;}
 struct Host:PlayerPushHost {
  std::vector<std::vector<uint32>> trace;bool complete=false,crossed=false;float frame=0,yaw=0,secondYaw=0;
  uint yawReads=0;int reject=-1;float matrix[16]={1,0,0,0,0,1,0,0,0,0,1,0,100,0,-200,1};
  bool pushCall(PlayerPushState &,const PlayerPushCall&r,PlayerPushReply&o)override{
   if(reject==int(r.operation))return false;bool record=true;
   switch(r.operation){
   case kPushRootMatrix:memcpy(o.matrix,matrix,sizeof(matrix));break;
   case kPushMotionComplete:o.a=complete;break;
   case kPushFrameCrossed:o.a=crossed;break;
   case kPushFrameRead:o.x=frame;record=false;break;
   case kPushYawRead:o.x=yawReads++?secondYaw:yaw;break;
   case kPushYawWrite:yaw=r.x;break;
   default:break;
   }
   if(record)trace.push_back({uint32(r.operation),r.a,r.b,r.c,r.d,bits(r.x)});return true;
  }
  unsigned count(PlayerPushOperation op)const{unsigned n=0;for(const auto&r:trace)n+=r[0]==uint32(op);return n;}
 };
 static PlayerPushState pushing(uint phase=0){PlayerPushState s;s.action=7;s.phase=phase;s.direction=4;s.position=Math::Vector3d(100,5,-200);s.bodyOffset=Math::Vector3d(0,-100,0);return s;}
 void testRequestAndRestrictedReleaseUseTheActualControllerOwner(){
  Host h;PlayerPushState s;TS_ASSERT(requestOriginalPlayerPush(s,3,0xa0,0x12340021,h));TS_ASSERT_EQUALS(s.action,7U);TS_ASSERT_EQUALS(s.phase,0U);TS_ASSERT_EQUALS(s.category,0xa0U);TS_ASSERT_EQUALS(s.identity,0x12340021U);
  TS_ASSERT(releaseOriginalPlayerPush(s,h));TS_ASSERT_EQUALS(s.phase,4U);TS_ASSERT_EQUALS(h.count(kPushController),2U);
  TS_ASSERT(releaseOriginalPlayerPush(s,h));TS_ASSERT_EQUALS(h.count(kPushController),2U);s.primary=2;s.phase=1;TS_ASSERT(releaseOriginalPlayerPush(s,h));TS_ASSERT_EQUALS(s.phase,1U);
 }
 void testFirstPhaseUsesCurrentBodyMatrixAndPreservesFeetHeight(){
  Host h;auto s=pushing();s.positionW=7;TS_ASSERT(advanceOriginalPlayerPush(s,4,6,h));
  TS_ASSERT_EQUALS(s.position,Math::Vector3d(100,5,-200));TS_ASSERT_EQUALS(s.positionW,0.f);TS_ASSERT_EQUALS(s.phase,1U);
  TS_ASSERT_EQUALS(h.trace[1][0],uint32(kPushMotion));TS_ASSERT_EQUALS(h.trace[1][1],3U);TS_ASSERT_EQUALS(h.trace[1][3],0x10U);TS_ASSERT_EQUALS(h.trace[1][4],5U);TS_ASSERT_EQUALS(h.count(kPushAnchor),1U);
 }
 void testCancellingTheStartReversesItsCurrentFrameAndStillAnchors(){
  Host h;h.frame=12.9f;h.yaw=.2f;h.secondYaw=.3f;auto s=pushing(1);
  TS_ASSERT(advanceOriginalPlayerPush(s,4,6,h));TS_ASSERT_EQUALS(s.phase,5U);TS_ASSERT_EQUALS(h.yawReads,2U);TS_ASSERT_EQUALS(h.count(kPushMotionComplete),0U);TS_ASSERT_EQUALS(h.count(kPushAnchor),1U);
  const auto&m=h.trace[h.trace.size()-2];TS_ASSERT_EQUALS(m[1],3U);TS_ASSERT_EQUALS(m[2],12U);TS_ASSERT_EQUALS(m[3],0x50U);TS_ASSERT_EQUALS(m[4],5U);
  TS_ASSERT_DELTA(h.yaw,.19528024196624756f,.000001f);
 }
 void testHeldStartWaitsForRealMotionCompletion(){
  Host h;auto s=pushing(1);s.input=1;TS_ASSERT(advanceOriginalPlayerPush(s,4,6,h));TS_ASSERT_EQUALS(s.phase,1U);
  h.complete=true;TS_ASSERT(advanceOriginalPlayerPush(s,4,6,h));TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(h.count(kPushMotion),0U);
  TS_ASSERT(advanceOriginalPlayerPush(s,4,6,h));TS_ASSERT_EQUALS(s.phase,3U);TS_ASSERT_EQUALS(h.count(kPushSoundStart),1U);TS_ASSERT_EQUALS(h.count(kPushVibration),1U);
 }
 void testLoopMarkerOwnsSoundAndInputReleaseDoesNotSkipTheFinishClip(){
  Host h;auto s=pushing(3);s.input=0x10000;TS_ASSERT(advanceOriginalPlayerPush(s,4,6,h));TS_ASSERT_EQUALS(s.phase,3U);TS_ASSERT_EQUALS(h.count(kPushSoundStart),0U);
  h.crossed=true;s.input=0;TS_ASSERT(advanceOriginalPlayerPush(s,4,6,h));TS_ASSERT_EQUALS(s.phase,4U);TS_ASSERT_EQUALS(h.count(kPushSoundStart),1U);
  TS_ASSERT(advanceOriginalPlayerPush(s,4,6,h));TS_ASSERT_EQUALS(s.phase,5U);TS_ASSERT_EQUALS(h.count(kPushSoundStop),1U);
  const auto&m=h.trace[h.trace.size()-2];TS_ASSERT_EQUALS(m[1],5U);TS_ASSERT_EQUALS(m[3],0x10U);TS_ASSERT_EQUALS(m[4],5U);
 }
 void testOriginalRoomCoefficientIsScopedToR315(){
  Host h;auto s=pushing(3);s.input=1;TS_ASSERT(advanceOriginalPlayerPush(s,4,6,h));TS_ASSERT_EQUALS(s.motionScale,Math::Vector3d(1,1,1));
  TS_ASSERT(advanceOriginalPlayerPush(s,3,21,h));TS_ASSERT_EQUALS(s.motionScale,Math::Vector3d(.5f,.5f,.5f));TS_ASSERT_EQUALS(s.motionScaleW,0.f);
 }
 void testExitUsesStrictThirtyFrameBoundaryOrActualCompletion(){
  Host h;auto s=pushing(5);s.input=1;h.frame=30;TS_ASSERT(advanceOriginalPlayerPush(s,4,6,h));TS_ASSERT_EQUALS(s.action,7U);
  h.frame=30.01f;TS_ASSERT(advanceOriginalPlayerPush(s,4,6,h));TS_ASSERT_EQUALS(s.action,0U);TS_ASSERT_EQUALS(s.parameter,1U);
  s=pushing(5);s.input=0;h.frame=0;h.complete=true;TS_ASSERT(advanceOriginalPlayerPush(s,4,6,h));TS_ASSERT_EQUALS(s.action,0U);
 }
 void testMissingSourceServiceCannotPretendThePushCompleted(){
  Host h;auto s=pushing(2);h.reject=kPushSoundStart;TS_ASSERT(!advanceOriginalPlayerPush(s,4,6,h));TS_ASSERT(s.refused);TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(h.count(kPushAnchor),0U);
  h.reject=-1;TS_ASSERT(!advanceOriginalPlayerPush(s,4,6,h));TS_ASSERT_EQUALS(s.action,7U);
 }
};
