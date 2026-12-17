/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisiontree.h"
class HDCollisionPairTestSuite : public CxxTest::TestSuite {
	Math::Vector3d _vertices[6]={Math::Vector3d(0,0,0),Math::Vector3d(0,0,20),Math::Vector3d(20,0,0),
		Math::Vector3d(0,0,20),Math::Vector3d(20,0,20),Math::Vector3d(20,0,0)};
	byte _seam[3]={1,2,0};
	void faces(Reevengi::HD::SceneTriangle triangles[2]) {
		for (uint i=0;i<2;++i) { triangles[i].surfaceNormal=Math::Vector3d(0,1,0);triangles[i].collisionFlags=0x6100; }
	}
public:
	void testSharedSeamSelectsSecondFaceAndKeepsStationaryAcceptanceRule() {
		using namespace Reevengi::HD;SceneTriangle triangles[2];faces(triangles);SpherePairContact result;bool hit=false;
		TS_ASSERT(querySphereTrianglePair(_vertices,triangles,_seam,Math::Vector3d(18,1.5f,18),1,Math::Vector3d(),result,hit));
		TS_ASSERT(hit);TS_ASSERT(!result.contact.hit);TS_ASSERT_EQUALS(result.selected,1U);TS_ASSERT(result.normalChanged);
		TS_ASSERT_EQUALS(result.contact.separation,.5f);TS_ASSERT_EQUALS(result.contact.point,Math::Vector3d(18,.5f,18));TS_ASSERT_EQUALS(result.vertices[1],_vertices[4]);
	}
	void testMovingEdgeCapsuleAndDisabledEdgeHaveDifferentPublication() {
		using namespace Reevengi::HD;SceneTriangle triangles[2];faces(triangles);SpherePairContact result;bool hit=false;
		TS_ASSERT(querySphereTrianglePair(_vertices,triangles,_seam,Math::Vector3d(-.5f,3,10),1,Math::Vector3d(0,-5,0),result,hit));
		TS_ASSERT(hit);TS_ASSERT_EQUALS(result.selected,0U);TS_ASSERT_DELTA(result.contact.point.x(),0,.0001f);TS_ASSERT_DELTA(result.contact.travel,3-sqrtf(.75f),.0001f);
		triangles[0].collisionEdges[0]=1;result.vertices[0]=Math::Vector3d(71,73,79);
		TS_ASSERT(querySphereTrianglePair(_vertices,triangles,_seam,Math::Vector3d(-.5f,3,10),1,Math::Vector3d(0,-5,0),result,hit));
		TS_ASSERT(!hit);TS_ASSERT(result.contact.hit);TS_ASSERT_EQUALS(result.contact.point,Math::Vector3d(-.5f,0,10));TS_ASSERT_EQUALS(result.vertices[0],Math::Vector3d(71,73,79));
		TS_ASSERT(querySphereTrianglePair(_vertices,triangles,_seam,Math::Vector3d(-.01f,3,10),1,Math::Vector3d(0,-5,0),result,hit));TS_ASSERT(hit);TS_ASSERT(!result.normalChanged);
	}
	void testEarlyRecedingMissLeavesQueryOutputsUntouched() {
		using namespace Reevengi::HD;SceneTriangle triangles[2];faces(triangles);SpherePairContact result;result.side=42;result.selected=9;result.contact.travel=7;result.contact.point=Math::Vector3d(1,2,3);bool hit=true;
		TS_ASSERT(querySphereTrianglePair(_vertices,triangles,_seam,Math::Vector3d(2,3,2),1,Math::Vector3d(0,2,0),result,hit));
		TS_ASSERT(!hit);TS_ASSERT_EQUALS(result.side,42);TS_ASSERT_EQUALS(result.selected,9U);TS_ASSERT_EQUALS(result.contact.travel,7);TS_ASSERT_EQUALS(result.contact.point,Math::Vector3d(1,2,3));
	}
	void testRecoveryFoldPublishesItsHitAndBlocksLaterMovingCandidate() {
		using namespace Reevengi::HD;SceneTriangle triangles[2];faces(triangles);CollisionSurfaceRules rules;rules.upperY=.7f;rules.middleY=.3f;rules.lowerY=-.3f;
		CollisionTriangleSelection state;bool accepted=false;uint selected=~0U;
		TS_ASSERT(accumulateSpherePair(_vertices,triangles,_seam,Math::Vector3d(18,1.5f,18),1,Math::Vector3d(),rules,0,.01f,false,state,selected,accepted));
		TS_ASSERT(accepted);TS_ASSERT(state.hit);TS_ASSERT(state.contact.hit);TS_ASSERT_EQUALS(selected,1U);TS_ASSERT_DELTA(state.contact.separation,.499f,.00001f);
		TS_ASSERT_EQUALS(state.plane.normal,triangles[0].surfaceNormal);TS_ASSERT_EQUALS(state.plane.offset,0);
		const auto saved=state;
		TS_ASSERT(accumulateSpherePair(_vertices,triangles,_seam,Math::Vector3d(2,3,2),1,Math::Vector3d(0,-5,0),rules,0,.01f,false,state,selected,accepted));
		TS_ASSERT(!accepted);TS_ASSERT_EQUALS(state.contact.point,saved.contact.point);TS_ASSERT_EQUALS(selected,1U);
	}
	void testInvalidSeamCannotPublishPartialContactOrHit() {
		using namespace Reevengi::HD;SceneTriangle triangles[2];faces(triangles);SpherePairContact result;result.side=42;result.contact.point=Math::Vector3d(1,2,3);bool hit=true;const byte bad[]={1,2,6};
		TS_ASSERT(!querySphereTrianglePair(_vertices,triangles,bad,Math::Vector3d(2,1,2),1,Math::Vector3d(),result,hit));
		TS_ASSERT(hit);TS_ASSERT_EQUALS(result.side,42);TS_ASSERT_EQUALS(result.contact.point,Math::Vector3d(1,2,3));
	}
};
