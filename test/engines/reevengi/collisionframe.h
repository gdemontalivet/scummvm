#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionframe.h"
class HDCollisionFrameTestSuite : public CxxTest::TestSuite {
public:
	void testAutomaticHoldHistoryAndAllClassificationTransitions() {
		using namespace Reevengi::HD;CollisionFrame f;CollisionTransform a;uint status=99;a.value[12]=10;
		TS_ASSERT(assignCollisionFrame(f,&a,0,true,status));TS_ASSERT_EQUALS(status,1U);TS_ASSERT_EQUALS(f.stationary,1);TS_ASSERT_EQUALS(f.autoHold,0);
		a.value[12]=20;TS_ASSERT(assignCollisionFrame(f,&a,0,true,status));TS_ASSERT_EQUALS(status,5U);TS_ASSERT_EQUALS(f.stationary,0);TS_ASSERT_EQUALS(f.matrix[0].value[12],20);TS_ASSERT_EQUALS(f.matrix[1].value[12],15);TS_ASSERT_EQUALS(f.matrix[2].value[12],10);
		a.value[12]=30;TS_ASSERT(assignCollisionFrame(f,&a,0,true,status));TS_ASSERT_EQUALS(status,0U);TS_ASSERT_EQUALS(f.matrix[2].value[12],20);
		TS_ASSERT(assignCollisionFrame(f,&a,0,true,status));TS_ASSERT_EQUALS(status,6U);TS_ASSERT_EQUALS(f.stationary,1);for(uint i=0;i<3;++i)TS_ASSERT_EQUALS(f.matrix[i].value[12],30);
		TS_ASSERT(assignCollisionFrame(f,nullptr,0,true,status));TS_ASSERT_EQUALS(status,2U);TS_ASSERT(!f.transformed);TS_ASSERT_EQUALS(f.autoHold,0);
		TS_ASSERT(assignCollisionFrame(f,&a,0,false,status));TS_ASSERT_EQUALS(status,3U);TS_ASSERT(assignCollisionFrame(f,nullptr,0,true,status));TS_ASSERT_EQUALS(status,4U);TS_ASSERT(assignCollisionFrame(f,nullptr,0,true,status));TS_ASSERT_EQUALS(status,0U);
	}
	void testStationaryComparisonIncludesFourthMatrixComponentAndExactEpsilon() {
		using namespace Reevengi::HD;CollisionFrame f;f.autoHold=0;CollisionTransform a;uint status;
		TS_ASSERT(assignCollisionFrame(f,&a,0,true,status));TS_ASSERT_EQUALS(status,1U);
		a.value[15]+=1.1920928955078125e-7f;TS_ASSERT(assignCollisionFrame(f,&a,0,true,status));TS_ASSERT_EQUALS(status,0U);TS_ASSERT_EQUALS(f.stationary,1);
		a.value[15]+=2*1.1920928955078125e-7f;TS_ASSERT(assignCollisionFrame(f,&a,0,true,status));TS_ASSERT_EQUALS(status,5U);TS_ASSERT_EQUALS(f.stationary,0);
	}
	void testInverseModesAndSingularFullInverseFallback() {
		using namespace Reevengi::HD;CollisionTransform a;a.value[0]=2;a.value[5]=3;a.value[10]=4;a.value[12]=10;a.value[13]=20;a.value[14]=30;uint status;
		CollisionFrame f;TS_ASSERT(assignCollisionFrame(f,&a,1,false,status));TS_ASSERT_EQUALS(f.inverse[0].value[0],2);TS_ASSERT_EQUALS(f.inverse[0].value[12],-20);
		f.fullInverse=true;TS_ASSERT(assignCollisionFrame(f,&a,1,false,status));TS_ASSERT_EQUALS(f.inverse[0].value[0],.5f);TS_ASSERT_DELTA(f.inverse[0].value[13],-20.f/3,.00001f);
		a=CollisionTransform();a.value[15]=0;TS_ASSERT(assignCollisionFrame(f,&a,1,false,status));for(uint i=0;i<16;++i)TS_ASSERT_EQUALS(f.inverse[0].value[i],i%5==0 ? 1:0);
	}
	void testSourceBoundsCentreScalingAndPreviousFrameUnion() {
		using namespace Reevengi::HD;CollisionBox local{Math::Vector3d(10,0,0),Math::Vector3d(20,2,4)},out;CollisionFrame f;CollisionTransform a;a.value[0]=2;a.value[12]=5;uint status;
		TS_ASSERT(assignCollisionFrame(f,&a,1,false,status));TS_ASSERT(collisionFrameBounds(local,f,out));TS_ASSERT_EQUALS(out.minimum.x(),10);TS_ASSERT_EQUALS(out.maximum.x(),30);
		a.value[12]=25;TS_ASSERT(assignCollisionFrame(f,&a,0,false,status));TS_ASSERT(collisionFrameBounds(local,f,out));TS_ASSERT_EQUALS(out.minimum.x(),10);TS_ASSERT_EQUALS(out.maximum.x(),50);
		TS_ASSERT(assignCollisionFrame(f,nullptr,0,true,status));TS_ASSERT(collisionFrameBounds(local,f,out));TS_ASSERT_EQUALS(out.minimum,local.minimum);TS_ASSERT_EQUALS(out.maximum,local.maximum);
		// Original broad-phase golden: pairwise centre/translation addition
		// differs by one ULP from a left-associated dot plus translation.
		local=CollisionBox{Math::Vector3d(-718.5f,0,-717),Math::Vector3d(718,1379.5001220703125f,900)};a=CollisionTransform();a.value[0]=a.value[10]=.8709405064582825f;a.value[2]=-.4913884699344635f;a.value[8]=.4913884699344635f;a.value[12]=119.24110412597656f;a.value[13]=235.8170166015625f;a.value[14]=-136.32774353027344f;
		TS_ASSERT(assignCollisionFrame(f,&a,1,false,status));TS_ASSERT(collisionFrameBounds(local,f,out));TS_ASSERT_EQUALS(out.maximum.x(),1186.8260498046875f);
	}
	void testInvalidAssignmentsAndDegenerateBoundsPreserveCallerState() {
		using namespace Reevengi::HD;CollisionFrame f;CollisionTransform a;uint status=99;a.value[12]=8;TS_ASSERT(assignCollisionFrame(f,&a,0,true,status));const auto kept=f;a.value[3]=NAN;status=77;
		TS_ASSERT(!assignCollisionFrame(f,&a,0,true,status));TS_ASSERT_EQUALS(status,77U);TS_ASSERT_EQUALS(f.matrix[0].value[12],kept.matrix[0].value[12]);TS_ASSERT_EQUALS(f.autoHold,kept.autoHold);
		CollisionBox box{Math::Vector3d(-1,-1,-1),Math::Vector3d(1,1,1)},out{Math::Vector3d(4,5,6),Math::Vector3d(7,8,9)};f.matrix[0].value[0]=0;
		TS_ASSERT(!collisionFrameBounds(box,f,out));TS_ASSERT_EQUALS(out.minimum,Math::Vector3d(4,5,6));TS_ASSERT_EQUALS(out.maximum,Math::Vector3d(7,8,9));
	}
};
