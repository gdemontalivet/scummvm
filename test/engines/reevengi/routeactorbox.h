/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/routeactorbox.h"
class HDRouteActorBoxTestSuite:public CxxTest::TestSuite {
 Reevengi::HD::RouteActorBox box(){Reevengi::HD::RouteActorBox b;b.shapeFlags=2;b.extentX=10;b.extentZ=20;b.extentY=30;return b;}
public:
 void testCapsuleUsesRootVerticalSegmentAndReturnsRoot(){
  using namespace Reevengi::HD;auto b=box();b.shapeFlags=1;b.position=Math::Vector3d(10,20,30);b.offset=Math::Vector3d(999,999,999);b.extentZ=20;b.extentY=180;b.yaw=NAN;
  Math::Vector3d out(91,92,93);bool hit=false;
  TS_ASSERT(queryRouteActorBody(b,Math::Vector3d(-100,50,30),Math::Vector3d(100,50,30),3,hit,out));TS_ASSERT(hit);TS_ASSERT_EQUALS(out,b.position);
  out=Math::Vector3d(91,92,93);TS_ASSERT(queryRouteActorBody(b,Math::Vector3d(-100,250,30),Math::Vector3d(100,250,30),3,hit,out));TS_ASSERT(!hit);TS_ASSERT_EQUALS(out,Math::Vector3d(100,92,93));
 }
 void testModeRejectedBoxDoesNotReadShapeOrWritePoint(){
  using namespace Reevengi::HD;auto b=box();b.position.x()=NAN;b.extentZ=NAN;Math::Vector3d out(91,92,93);bool hit=true;
  TS_ASSERT(queryRouteActorBody(b,Math::Vector3d(),Math::Vector3d(1,2,3),2,hit,out));TS_ASSERT(!hit);TS_ASSERT_EQUALS(out,Math::Vector3d(91,92,93));
 }
 void testModeOneNonboxIsMissAndWritesOnlyOutputX(){
  using namespace Reevengi::HD;auto b=box();b.shapeFlags=1;b.yaw=NAN;b.extentX=NAN;Math::Vector3d out(91,92,93);bool hit=true;
  TS_ASSERT(queryRouteActorBox(b,Math::Vector3d(),Math::Vector3d(1,2,3),hit,out));TS_ASSERT(!hit);TS_ASSERT_EQUALS(out,Math::Vector3d(1,92,93));
 }
 void testSixOriginalDirectedFacesAcceptBothRouteDirections(){
  using namespace Reevengi::HD;auto b=box();
  for(uint axis=0;axis<3;++axis)for(int direction:{-1,1}){Math::Vector3d from,to,out;from.getData()[axis]=100*direction;to.getData()[axis]=-100*direction;bool hit=false;
   TS_ASSERT(queryRouteActorBox(b,from,to,hit,out));TS_ASSERT(hit);const float expected=(axis==0 ? 10:axis==1 ? 30:20)*direction;TS_ASSERT_DELTA(out.getData()[axis],expected,.0001f);
  }
 }
 void testYawUsesSourceQuadrantExtentsRatherThanAnOrientedBox(){
  using namespace Reevengi::HD;auto b=box();Math::Vector3d out;bool hit=true;const Math::Vector3d from(15,100,0),to(15,-100,0);
  b.yaw=.3f;TS_ASSERT(queryRouteActorBox(b,from,to,hit,out));TS_ASSERT(!hit);
  b.yaw=1.5707963705062866f;TS_ASSERT(queryRouteActorBox(b,from,to,hit,out));TS_ASSERT(hit);TS_ASSERT_DELTA(out.y(),30,.0001f);
 }
 void testQuarterYawBoundaryIsInclusiveWithoutSwap(){
  using namespace Reevengi::HD;auto b=box();Math::Vector3d out;bool hit=true;const Math::Vector3d from(15,100,0),to(15,-100,0);
  b.yaw=.7853981852531433f;TS_ASSERT(queryRouteActorBox(b,from,to,hit,out));TS_ASSERT(!hit);
  uint32 word=0x3f490fdc;memcpy(&b.yaw,&word,4);TS_ASSERT(queryRouteActorBox(b,from,to,hit,out));TS_ASSERT(hit);
  b.yaw=-.7853981852531433f;TS_ASSERT(queryRouteActorBox(b,from,to,hit,out));TS_ASSERT(!hit);
  word=0xbf490fdc;memcpy(&b.yaw,&word,4);TS_ASSERT(queryRouteActorBox(b,from,to,hit,out));TS_ASSERT(hit);
 }
 void testOffsetRotatesByPhysicalYawBeforeRootTranslation(){
  using namespace Reevengi::HD;auto b=box();b.position=Math::Vector3d(100,200,300);b.offset=Math::Vector3d(3,4,5);b.yaw=1.5707963705062866f;
  Math::Vector3d out;bool hit=false;TS_ASSERT(queryRouteActorBox(b,Math::Vector3d(105,300,297),Math::Vector3d(105,100,297),hit,out));TS_ASSERT(hit);TS_ASSERT_DELTA(out.x(),105,.0001f);TS_ASSERT_DELTA(out.y(),234,.0001f);TS_ASSERT_DELTA(out.z(),297,.0001f);
 }
 void testFirstAcceptedFaceRetainsOriginalTinyPiRotationEffects(){
  using namespace Reevengi::HD;auto b=box();Math::Vector3d out;bool hit=false;
  TS_ASSERT(queryRouteActorBox(b,Math::Vector3d(0,0,100),Math::Vector3d(0,0,-100),hit,out));TS_ASSERT(hit);
  uint32 word;memcpy(&word,out.getData()+2,4);TS_ASSERT_EQUALS(word,1101004804U);
  // A slab calculation would publish exactly20; original46ee30 rounding
  // after directed face construction publishes the retained source word.
 }
 void testInvalidBoxConservesOutputsAndDoesNotBecomeClear(){
  using namespace Reevengi::HD;auto b=box();b.extentZ=NAN;Math::Vector3d out(91,92,93);bool hit=true;
  TS_ASSERT(!queryRouteActorBox(b,Math::Vector3d(),Math::Vector3d(1,2,3),hit,out));TS_ASSERT(hit);TS_ASSERT_EQUALS(out,Math::Vector3d(91,92,93));
 }
};
