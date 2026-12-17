/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/movableboxscene.h"
#include "common/array.h"
using namespace Reevengi::HD;
class MovableBoxSceneTestSuite:public CxxTest::TestSuite {
public:
 struct Host:MovableBoxSceneHost {
  uint yawReads=0,trigReads=0,moves=0;bool hit=false,available=true;float sy=0,cy=1;
  Math::Vector3d offset,normal,movement;Common::Array<Math::Vector3d> from,to;
  bool boxYaw(float&y)override{++yawReads;y=0;return true;}
  bool boxSinCos(float,float&s,float&c)override{++trigReads;s=sy;c=cy;return true;}
  bool boxSceneSegment(const CollisionExtendedQuery&p,const Math::Vector3d&a,const Math::Vector3d&b,bool&h,Math::Vector3d&point,Math::Vector3d&n)override{
   TS_ASSERT_EQUALS(p.filter.triangleMask,0x800U);from.push_back(a);to.push_back(b);h=hit;point=b+offset;n=normal;return available;
  }
  bool moveBoxSceneActor(MovableBoxSceneState&s,const Math::Vector3d&d)override{++moves;movement=d;s.position+=d;return true;}
 };
 static MovableBoxSceneState body(){MovableBoxSceneState s;s.bound=true;s.queryFlags=4;s.shapeFlags=3;originalResidenceBookcaseBox(0x3a,s.box);s.position=Math::Vector3d(100,5,-200);s.profile.filter.triangleMask=0x800;return s;}
 void testAllTwelveAuthoredSegmentsRunEvenWhenEveryRayMisses(){
  auto s=body();Host h;uint32 result=99;TS_ASSERT(resolveOriginalMovableBoxScene(s,h,result));TS_ASSERT_EQUALS(result,0U);TS_ASSERT_EQUALS(h.to.size(),12U);TS_ASSERT_EQUALS(h.yawReads,12U);TS_ASSERT_EQUALS(h.trigReads,12U);TS_ASSERT_EQUALS(h.moves,1U);TS_ASSERT_EQUALS(h.movement,Math::Vector3d());
  const auto center=s.position+s.box.center;
  TS_ASSERT_EQUALS(h.from[0].x(),center.x());TS_ASSERT_EQUALS(h.to[0].x(),center.x()+s.box.halfX);TS_ASSERT_DELTA(h.to[3].x(),center.x()-s.box.halfX,.0001f);
  TS_ASSERT_EQUALS(h.to[6].z(),center.z()+s.box.halfZ);TS_ASSERT_EQUALS(h.to[9].z(),center.z()-s.box.halfZ);
  for(const auto&p:h.to)TS_ASSERT_EQUALS(p.y(),35.f);
 }
 void testRayHitsFoldCorrectionsAndMoveTheActualOwnerOnlyOnce(){
  auto s=body();Host h;h.hit=true;h.offset=Math::Vector3d(2,100,-3);h.normal=Math::Vector3d(1,10,-1);uint32 result=0;
  const auto before=s.position;TS_ASSERT(resolveOriginalMovableBoxScene(s,h,result));TS_ASSERT_EQUALS(result,1U);TS_ASSERT_EQUALS(h.moves,1U);TS_ASSERT_EQUALS(h.to.size(),12U);
  TS_ASSERT_DELTA(h.movement.x(),2.1f,.0001f);TS_ASSERT_EQUALS(h.movement.y(),0.f);TS_ASSERT_DELTA(h.movement.z(),-3.1f,.0001f);TS_ASSERT_EQUALS(s.position,before+h.movement);
 }
 void testSignedAccumulatorKeepsSourceExtremesAndAllowsOppositeSignReplacement(){
  auto s=body();Host h;h.hit=true;h.offset=Math::Vector3d(2,0,-3);s.resolvedDelta=Math::Vector3d(5,7,-10);uint32 result=0;
  TS_ASSERT(queryOriginalMovableBoxSegment(s,Math::Vector3d(),Math::Vector3d(10,0,0),h,result));TS_ASSERT_EQUALS(s.resolvedDelta,Math::Vector3d(5,7,-10));
  h.offset=Math::Vector3d(-1,0,1);TS_ASSERT(queryOriginalMovableBoxSegment(s,Math::Vector3d(),Math::Vector3d(10,0,0),h,result));TS_ASSERT_EQUALS(s.resolvedDelta,Math::Vector3d(-1,7,1));
 }
 void testDisabledActorPreservesPreviousCorrectionWithoutQueryOrMovement(){
  for(bool present:{false,true}){auto s=body();s.actorPresent=present;s.queryFlags=0;s.resolvedDelta=Math::Vector3d(1,2,3);s.resolvedW=7;Host h;uint32 result=99;
   TS_ASSERT(resolveOriginalMovableBoxScene(s,h,result));TS_ASSERT_EQUALS(result,0U);TS_ASSERT_EQUALS(s.resolvedDelta,Math::Vector3d(1,2,3));TS_ASSERT_EQUALS(s.resolvedW,7.f);TS_ASSERT_EQUALS(h.moves,0U);TS_ASSERT(h.to.empty());
  }
 }
 void testUnavailableWorldAndNonboxOwnersRefuseInsteadOfReturningClear(){
  auto s=body();Host h;h.available=false;uint32 result=99;TS_ASSERT(!resolveOriginalMovableBoxScene(s,h,result));TS_ASSERT_EQUALS(h.moves,0U);TS_ASSERT_EQUALS(result,99U);
  s=body();s.shapeFlags=1;h=Host();TS_ASSERT(!resolveOriginalMovableBoxScene(s,h,result));TS_ASSERT(h.to.empty());
  s=body();s.bound=false;TS_ASSERT(!resolveOriginalMovableBoxScene(s,h,result));TS_ASSERT(h.to.empty());
 }
};
