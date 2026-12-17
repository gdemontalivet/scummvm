/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionslide.h"
class HDCollisionSlideTestSuite : public CxxTest::TestSuite {
public:
	void testFloorRemainderPreservesHorizontalTravelAndSourceStopCodes() {
		using namespace Reevengi::HD;
		CollisionSlideInput in;in.rules.upperY=.7f;in.rules.middleY=.1f;in.rules.lowerY=-.7f;
		in.normal=Math::Vector3d(0,1,0);in.classificationY=1;in.staticStop=.1f;
		CollisionSlideState s;s.movement=Math::Vector3d(2,-4,3);s.corner=1;byte code=99;
		TS_ASSERT(resolveCollisionSlide(in,s,code));TS_ASSERT_EQUALS(code,0);TS_ASSERT_EQUALS(s.corner,0);
		TS_ASSERT_EQUALS(s.movement,Math::Vector3d(2,0,3));
		s.movement=Math::Vector3d(0,-4,0);s.fraction=.1f;
		TS_ASSERT(resolveCollisionSlide(in,s,code));TS_ASSERT_EQUALS(code,2);TS_ASSERT_EQUALS(s.movement,Math::Vector3d());
		s.movement=Math::Vector3d(0,-4,0);s.fraction=.1001f;
		TS_ASSERT(resolveCollisionSlide(in,s,code));TS_ASSERT_EQUALS(code,1);
	}
	void testCornerHistoryUsesSourcePlaneIntersectionAndRefusesParallelWithoutPublication() {
		using namespace Reevengi::HD;
		CollisionPlane a,b;a.normal=Math::Vector3d(1,0,0);a.offset=-2;b.normal=Math::Vector3d(0,1,0);b.offset=-3;
		Math::Vector3d point(9,8,7),direction(6,5,4);bool hit=false;
		TS_ASSERT(collisionPlaneIntersection(a,b,point,direction,hit));TS_ASSERT(hit);
		TS_ASSERT_EQUALS(point,Math::Vector3d(2,3,0));TS_ASSERT_EQUALS(direction,Math::Vector3d(0,0,1));
		b=a;const auto p=point,d=direction;
		TS_ASSERT(collisionPlaneIntersection(a,b,point,direction,hit));TS_ASSERT(!hit);TS_ASSERT_EQUALS(point,p);TS_ASSERT_EQUALS(direction,d);
		b.normal=a.normal*-1;b.offset=-a.offset;
		TS_ASSERT(collisionPlaneIntersection(a,b,point,direction,hit));TS_ASSERT(hit);
		TS_ASSERT_EQUALS(point,Math::Vector3d());TS_ASSERT_EQUALS(direction,Math::Vector3d());
	}
	void testSphereConstraintRetainsNegativeSeparationCorrection() {
		using namespace Reevengi::HD;
		CollisionSlideInput in;in.rules.upperY=.7f;in.rules.middleY=.1f;in.rules.lowerY=-.7f;
		in.optionC2=true;in.normal=Math::Vector3d(1,0,0);in.classificationY=0;
		in.body.radius=5;in.beforeMovement=Math::Vector3d(1,2,3);in.contactPoint=Math::Vector3d();
		CollisionSlideState s;s.position=Math::Vector3d(10,30,0);s.movement=Math::Vector3d(0,-1,2);byte code=99;
		TS_ASSERT(resolveCollisionSlide(in,s,code));TS_ASSERT_EQUALS(code,0);
		TS_ASSERT_DELTA(s.movement.x(),-4.99f,.000001f);TS_ASSERT_EQUALS(s.movement.y(),0);TS_ASSERT_EQUALS(s.movement.z(),0);
	}
	void testInvalidSlidePreservesStateAndStatus() {
		using namespace Reevengi::HD;
		CollisionSlideInput in;in.optionC2=true;in.shape=CollisionSlideShape(99);
		CollisionSlideState s;s.position=Math::Vector3d(1,2,3);s.movement=Math::Vector3d(4,5,6);s.corner=1;byte code=77;
		TS_ASSERT(!resolveCollisionSlide(in,s,code));TS_ASSERT_EQUALS(code,77);TS_ASSERT_EQUALS(s.position,Math::Vector3d(1,2,3));
		TS_ASSERT_EQUALS(s.movement,Math::Vector3d(4,5,6));TS_ASSERT_EQUALS(s.corner,1);
	}
};
