#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/combat.h"
class HDCaptureTestSuite : public CxxTest::TestSuite {
public:
	void testSourceVolumeHasTwoShoulderRaysAndSmallForwardSphere() {
		using namespace Reevengi::HD; ZombieCaptureShape shape;
		TS_ASSERT(zombieCaptureShape(Math::Vector3d(10,20,30),0,shape));
		TS_ASSERT_EQUALS(shape.start[0],Math::Vector3d(35,100,30)); TS_ASSERT_EQUALS(shape.end[0],Math::Vector3d(35,100,80));
		TS_ASSERT_EQUALS(shape.start[1],Math::Vector3d(-15,100,30)); TS_ASSERT_EQUALS(shape.center,Math::Vector3d(10,120,60));
		TS_ASSERT(zombieCaptureShape(Math::Vector3d(),float(M_PI/2),shape)); TS_ASSERT_DELTA(shape.center.x(),30,0.00001f); TS_ASSERT_DELTA(shape.center.z(),0,0.00001f);
	}
	void testCapsuleContactRefusesExactTangencyAtSideAndBothEnds() {
		using namespace Reevengi::HD; ZombieCaptureShape shape; TS_ASSERT(zombieCaptureShape(Math::Vector3d(),0,shape));
		TS_ASSERT(zombieCaptureContact(shape,Math::Vector3d(44.999f,0,30),40,170)); TS_ASSERT(!zombieCaptureContact(shape,Math::Vector3d(45,0,30),40,170));
		TS_ASSERT(zombieCaptureContact(shape,Math::Vector3d(0,144.999f,30),40,170)); TS_ASSERT(!zombieCaptureContact(shape,Math::Vector3d(0,145,30),40,170));
		TS_ASSERT(zombieCaptureContact(shape,Math::Vector3d(0,-114.999f,30),40,170)); TS_ASSERT(!zombieCaptureContact(shape,Math::Vector3d(0,-115,30),40,170));
	}
	void testCaptureTruncatesInvulnerabilityAndKeepsSeparateStatusSlopeGates() {
		using namespace Reevengi::HD;
		TS_ASSERT(zombieCaptureEligible(0,0.999f,0,0,false,0,false)); TS_ASSERT(!zombieCaptureEligible(0,1,0,0,false,0,false));
		TS_ASSERT(!zombieCaptureEligible(1,0,0,0,false,0,false)); TS_ASSERT(zombieCaptureEligible(2,0,0x20,0,false,0,false));
		for (uint flags:{0x80U,0x100U,0x180U}) TS_ASSERT(!zombieCaptureEligible(0,0,flags,0,false,0,false));
		TS_ASSERT(!zombieCaptureEligible(0,0,0,0,true,0,false)); TS_ASSERT(!zombieCaptureEligible(0,0,0,0,false,0,true));
		TS_ASSERT(zombieCaptureEligible(0,0,0,0.17453292f,false,0,false)); TS_ASSERT(!zombieCaptureEligible(0,0,0,0.17453294f,false,0,false));
	}
	void testEitherShoulderRayCanIndependentlyBlockCapture() {
		using namespace Reevengi::HD; ZombieCaptureShape shape; TS_ASSERT(zombieCaptureShape(Math::Vector3d(),0,shape));
		SceneMesh walls; TS_ASSERT(zombieCaptureClear(shape,walls));
		for (int sign:{-1,1}) {
			walls.vertices.clear(); walls.triangles.clear();
			walls.vertices.push_back(Math::Vector3d(sign*20,70,25)); walls.vertices.push_back(Math::Vector3d(sign*30,70,25)); walls.vertices.push_back(Math::Vector3d(sign*25,100,25));
			SceneTriangle triangle; triangle.vertex[0]=0;triangle.vertex[1]=1;triangle.vertex[2]=2;walls.triangles.push_back(triangle);
			TS_ASSERT(!zombieCaptureClear(shape,walls));
		}
	}
	void testChrisFrontAnchorUsesAuthoredFacingAndRearUsesItsOwnOffset() {
		using namespace Reevengi::HD; Math::Vector3d position; float yaw;
		TS_ASSERT(zombieCaptureAnchor(Math::Vector3d(10,20,30),0,true,position,yaw)); TS_ASSERT_EQUALS(position,Math::Vector3d(10,20,95)); TS_ASSERT_EQUALS(yaw,0);
		TS_ASSERT(zombieCaptureAnchor(Math::Vector3d(10,20,30),0.5f,true,position,yaw)); TS_ASSERT_DELTA(position.x(),41.1626586914f,0.00002f); TS_ASSERT_DELTA(position.z(),87.0428619385f,0.00002f); TS_ASSERT_DELTA(yaw,0.5f,0.000001f);
		TS_ASSERT(zombieCaptureAnchor(Math::Vector3d(),0,false,position,yaw)); TS_ASSERT_EQUALS(position,Math::Vector3d(1.12f,0,68.8310012817f)); TS_ASSERT_DELTA(yaw,float(M_PI),0.000001f);
		const Math::Vector3d before=position; const float oldYaw=yaw;
		TS_ASSERT(!zombieCaptureAnchor(Math::Vector3d(1000000,0,0),0,true,position,yaw)); TS_ASSERT_EQUALS(position,before); TS_ASSERT_EQUALS(yaw,oldYaw);
	}
};
