/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionrecovery.h"
class HDCollisionRecoveryTestSuite : public CxxTest::TestSuite {
	Reevengi::HD::CollisionSurfaceRules rules() {
		Reevengi::HD::CollisionSurfaceRules r;r.upperY=.7f;r.middleY=.3f;r.lowerY=-.3f;return r;
	}
public:
	void testRecoveryBoundsCoverBothTranslatedEndpointsForEachSourceShape() {
		using namespace Reevengi::HD;CollisionMotionShape shape;shape.first=Math::Vector3d(-2,-3,-4);shape.second=Math::Vector3d(2,3,4);shape.radius=5;
		for (uint type=5;type<=7;++type) {
			shape.type=type;CollisionBox box;
			TS_ASSERT(collisionRecoveryBounds(shape,Math::Vector3d(10,20,30),Math::Vector3d(3,-2,1),box));
			TS_ASSERT_EQUALS(box.minimum,type==7 ? Math::Vector3d(8,15,26):Math::Vector3d(3,10,21));
			TS_ASSERT_EQUALS(box.maximum,type==5 ? Math::Vector3d(16,22,32):type==6 ? Math::Vector3d(20,28,40):Math::Vector3d(15,23,35));
		}
	}
	void testRecoveryUsesPlaneForClassificationAndContactNormalForCorrection() {
		using namespace Reevengi::HD;CollisionRecoveryContact c;c.hit=true;c.normal=Math::Vector3d(1,0,0);c.plane.normal=Math::Vector3d(0,1,0);c.separation=-2;
		CollisionRecoveryState s;s.position=Math::Vector3d(4,5,6);
		TS_ASSERT(resolveCollisionRecoveryContact(rules(),Math::Vector3d(1,2,3),Math::Vector3d(3,3,3),c,true,s));
		TS_ASSERT_DELTA(s.position.x(),3.1f,.00001f);TS_ASSERT_EQUALS(s.position.y(),2);TS_ASSERT_EQUALS(s.position.z(),3);TS_ASSERT_EQUALS(s.flags,1U);
		TS_ASSERT_EQUALS(s.normal,Math::Vector3d(1,0,0));TS_ASSERT_EQUALS(s.plane.normal,Math::Vector3d(0,1,0));TS_ASSERT_EQUALS(s.penetration,2);TS_ASSERT(s.reported);
	}
	void testMovingTransformedContactPublishesWorldPlaneWithoutTranslatingNormals() {
		using namespace Reevengi::HD;CollisionRecoveryContact c;c.hit=true;c.transformed=true;c.dynamic=true;c.point=Math::Vector3d(2,3,4);
		c.normal=Math::Vector3d(1,0,0);c.plane.normal=Math::Vector3d(0,0,1);c.plane.offset=99;c.travel=10;c.fraction=.25f;
		c.basis[0]=Math::Vector3d(0,0,-1);c.basis[2]=Math::Vector3d(1,0,0);c.translation=Math::Vector3d(10,20,30);
		CollisionRecoveryState s;TS_ASSERT(resolveCollisionRecoveryContact(rules(),Math::Vector3d(1,2,3),Math::Vector3d(8,4,-4),c,true,s));
		TS_ASSERT_EQUALS(s.position.x(),3);TS_ASSERT_EQUALS(s.position.y(),3);TS_ASSERT_DELTA(s.position.z(),1.9f,.00001f);
		TS_ASSERT_EQUALS(s.point,Math::Vector3d(14,23,28));TS_ASSERT_EQUALS(s.normal,Math::Vector3d(0,0,-1));TS_ASSERT_EQUALS(s.plane.normal,Math::Vector3d(1,0,0));
		TS_ASSERT_EQUALS(s.plane.offset,-14);TS_ASSERT_EQUALS(s.flags,36U);TS_ASSERT_EQUALS(s.travel,10);
	}
	void testMissAndAbsentReportOwnerPreservePreviousReport() {
		using namespace Reevengi::HD;CollisionRecoveryState s;s.flags=123;s.position=Math::Vector3d(4,5,6);s.reported=true;s.point=Math::Vector3d(7,8,9);s.penetration=42;
		CollisionRecoveryContact c;TS_ASSERT(resolveCollisionRecoveryContact(rules(),Math::Vector3d(),Math::Vector3d(),c,true,s));
		TS_ASSERT_EQUALS(s.flags,0U);TS_ASSERT_EQUALS(s.position,Math::Vector3d(4,5,6));TS_ASSERT_EQUALS(s.point,Math::Vector3d(7,8,9));TS_ASSERT_EQUALS(s.penetration,42);
		c.hit=true;c.normal=Math::Vector3d(1,0,0);c.plane.normal=Math::Vector3d(0,1,0);
		TS_ASSERT(resolveCollisionRecoveryContact(rules(),Math::Vector3d(),Math::Vector3d(),c,false,s));TS_ASSERT_EQUALS(s.point,Math::Vector3d(7,8,9));TS_ASSERT_EQUALS(s.penetration,42);
	}
	void testMovingContactRetainsUnpopulatedSeparationSentinelInReport() {
		using namespace Reevengi::HD;CollisionRecoveryContact c;c.hit=true;c.normal=Math::Vector3d(1,0,0);c.plane.normal=Math::Vector3d(0,1,0);
		c.travel=1;c.fraction=.5f;c.separation=3.4028234663852886e+38f;CollisionRecoveryState s;
		TS_ASSERT(resolveCollisionRecoveryContact(rules(),Math::Vector3d(),Math::Vector3d(2,0,0),c,true,s));
		TS_ASSERT_DELTA(s.position.x(),1.1f,.00001f);TS_ASSERT_EQUALS(s.penetration,-3.4028234663852886e+38f);TS_ASSERT_EQUALS(s.flags,1U);
	}
	void testInvalidBoundsAndContactCannotPartiallyPublishState() {
		using namespace Reevengi::HD;CollisionBox box;box.minimum=Math::Vector3d(1,2,3);CollisionMotionShape shape;shape.type=7;shape.first=Math::Vector3d(2,0,0);shape.second=Math::Vector3d(1,0,0);
		TS_ASSERT(!collisionRecoveryBounds(shape,Math::Vector3d(),Math::Vector3d(),box));TS_ASSERT_EQUALS(box.minimum,Math::Vector3d(1,2,3));
		CollisionRecoveryContact c;c.hit=true;c.transformed=true;c.translation=Math::Vector3d(1000001,0,0);CollisionRecoveryState s;s.flags=123;s.position=Math::Vector3d(4,5,6);
		TS_ASSERT(!resolveCollisionRecoveryContact(rules(),Math::Vector3d(),Math::Vector3d(),c,true,s));TS_ASSERT_EQUALS(s.flags,123U);TS_ASSERT_EQUALS(s.position,Math::Vector3d(4,5,6));TS_ASSERT(!s.reported);
	}
};
