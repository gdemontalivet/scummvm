/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/playerpushanchor.h"
#include "common/str.h"
using namespace Reevengi::HD;
class PlayerPushAnchorTestSuite:public CxxTest::TestSuite {
public:
 struct Host:PlayerPushAnchorHost {
  PlayerPushAnchorTarget target;Common::String trace;float yaws[2]={},sy=0,cy=1,trigYaw=0;uint reads=0;bool present=true,blocked=false,available=true,queryReady=true;
  Math::Vector3d query;uint32 category=0,identity=0;
  Host(){originalResidenceBookcaseBox(0x3a,target.box);target.position=Math::Vector3d(100,0,-200);target.actor=this;}
  bool resolvePushTarget(uint32 c,uint32 i,PlayerPushAnchorTarget*&out)override{trace+='R';category=c;identity=i;out=present?&target:nullptr;return available;}
  bool pushTargetYaw(const PlayerPushAnchorTarget&,float&out)override{trace+='Y';out=yaws[reads++];return true;}
  bool pushTargetSinCos(float yaw,float&s,float&c)override{trigYaw=yaw;trace+='T';s=sy;c=cy;return true;}
  bool beginPushAnchorFilter()override{trace+='F';return true;}
  bool pushAnchorSphere(const Math::Vector3d&p,bool&b)override{trace+='Q';query=p;b=blocked;return queryReady;}
  bool pushAnchorBlocked(PlayerPushState&)override{trace+='B';return true;}
  bool endPushAnchorFilter()override{trace+='X';return true;}
 };
 static PlayerPushState player(){PlayerPushState s;s.category=0xa0;s.identity=0xabcd1234;s.direction=4;s.position=Math::Vector3d(100,0,-100);s.positionW=7;return s;}
 void testAbsentHandleIsDifferentFromAnUnavailableRegistry(){
  Host h;h.present=false;auto s=player();const auto p=s.position;TS_ASSERT(anchorOriginalPlayerPush(s,4,6,1,h));TS_ASSERT_EQUALS(s.position,p);TS_ASSERT_EQUALS(h.trace,"R");TS_ASSERT_EQUALS(h.category,0xa0U);TS_ASSERT_EQUALS(h.identity,0xabcd1234U);
  h=Host();h.available=false;s=player();TS_ASSERT(!anchorOriginalPlayerPush(s,4,6,1,h));TS_ASSERT(s.refused);
 }
 void testOnlyTheLateralAxisMovesAndThePlayerIsNotSnappedForward(){
  Host h;auto s=player();s.position.x()=50;TS_ASSERT(anchorOriginalPlayerPush(s,4,6,1,h));TS_ASSERT_EQUALS(h.trace,"RYYT");TS_ASSERT_EQUALS(s.position,Math::Vector3d(51,0,-100));TS_ASSERT_EQUALS(s.positionW,7.f);
  s=player();s.direction=1;const float x=s.position.x();TS_ASSERT(anchorOriginalPlayerPush(s,4,6,.5f,h=Host()));TS_ASSERT_EQUALS(s.position.x(),x);TS_ASSERT_EQUALS(s.position.z(),-100.5f);
 }
 void testWithinOnePointOneUsesExactCenterAndTheBandCanHoldStill(){
  Host h;auto s=player();const float center=h.target.position.x()+h.target.box.center.x();s.position.x()=center+1;
  TS_ASSERT(anchorOriginalPlayerPush(s,4,6,1,h));TS_ASSERT_EQUALS(s.position.x(),center);
  h=Host();s=player();s.position.x()=center+10;TS_ASSERT(anchorOriginalPlayerPush(s,4,6,1,h));TS_ASSERT_EQUALS(s.position.x(),center+10);
 }
 void testYawQuadrantAndTrigonometryAreSeparateOriginalReads(){
  Host h;h.yaws[0]=1.5707963705062866f;h.yaws[1]=0;auto s=player();s.position.x()=140;
  TS_ASSERT(anchorOriginalPlayerPush(s,4,6,1,h));TS_ASSERT_EQUALS(h.reads,2U);TS_ASSERT_EQUALS(s.position.x(),139.f);
 }
 void testSpecialRoomsUseRealSphereQueryAndAlwaysCloseTheFilter(){
  for(bool blocked:{false,true}){Host h;h.blocked=blocked;auto s=player();s.position.x()=50;const auto before=s.position;
   TS_ASSERT(anchorOriginalPlayerPush(s,2,2,1,h));TS_ASSERT_EQUALS(h.trace,blocked?"RYYTFQBX":"RYYTFQX");
   TS_ASSERT_EQUALS(s.position.x(),blocked?before.x():before.x()+1);TS_ASSERT_EQUALS(h.query.y(),before.y());TS_ASSERT_EQUALS(h.query.z(),before.z());
  }
 }
 void testTinySpecialCorrectionDoesNotPublishOrOpenAQuery(){
  Host h;auto s=player();s.position.x()=h.target.position.x()+h.target.box.center.x()+.0001f;const auto before=s.position;
  TS_ASSERT(anchorOriginalPlayerPush(s,2,2,1,h));TS_ASSERT_EQUALS(h.trace,"RYYT");TS_ASSERT_EQUALS(s.position,before);
 }
 void testMissingPhysicsRefusesAfterClosingItsActualQueryContext(){
  Host h;h.queryReady=false;auto s=player();s.position.x()=50;const auto before=s.position;
  TS_ASSERT(!anchorOriginalPlayerPush(s,2,2,1,h));TS_ASSERT(s.refused);TS_ASSERT_EQUALS(s.position,before);TS_ASSERT_EQUALS(h.trace,"RYYTFQX");
 }
};
