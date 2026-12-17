#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collision.h"
#include "engines/reevengi/hd/geometry.h"

class HDCollisionTestSuite : public CxxTest::TestSuite {
public:
	void testOriginalAttributeInclusionExclusionAndPianoPlayerBarrier() {
		using namespace Reevengi::HD;
		for(uint32 highA:{0U,0x40000000U,0x80000000U,0xc0000000U})
			for(uint32 highB:{0U,0x40000000U,0x80000000U,0xc0000000U}) {
				const bool inverse=((highA ^ highB)&0x40000000U)!=0;
				TS_ASSERT_EQUALS(collisionAttributeMatches(highA|2,highB|2),!inverse);
				TS_ASSERT_EQUALS(collisionAttributeMatches(highA|2,highB|4),inverse);
				TS_ASSERT_EQUALS(collisionAttributeMatches(highA,highB),inverse);
			}
		TS_ASSERT(collisionAttributeMatches(0x6200,0x40008000));
		TS_ASSERT(!collisionAttributeMatches(0x6200,0x40008200));
		TS_ASSERT(collisionAttributeMatches(0x100,0x40008200));
		TS_ASSERT(!collisionAttributeMatches(0x6000,0x40002000));
	}
	void testOriginalSurfaceClassificationsThresholdsModesAndMaskPriority() {
		using namespace Reevengi::HD;
		CollisionSurfaceRules rules; rules.upperY=0.7f; rules.middleY=0.3f; rules.lowerY=-0.3f;
		struct Golden { float y; uint32 values[7]; };
		const Golden golden[]={{0.8f,{1,1,2,4,16,1,2}},{0.5f,{2,1,2,4,16,4,2}},
			{0.3f,{4,4,4,4,16,4,2}},{-0.3f,{4,4,4,4,16,4,2}},{-0.30000004f,{8,8,8,8,16,8,2}}};
		for (const auto &row:golden) for (uint mode=0;mode<7;++mode) {
			uint32 result=99; TS_ASSERT(classifyCollisionSurface(rules,mode,0,Math::Vector3d(0,row.y,0),result)); TS_ASSERT_EQUALS(result,row.values[mode]);
		}
		rules.masks[0]=1; rules.masks[1]=3; rules.masks[2]=7;
		const uint32 categories[]={7,6,4,8},expected[]={0x81,0x102,0x204,0x10};
		for (uint n=0;n<4;++n) { uint32 result=99; TS_ASSERT(classifyCollisionSurface(rules,4,categories[n],Math::Vector3d(0,1,0),result)); TS_ASSERT_EQUALS(result,expected[n]); }
	}
	void testOriginalMovingSelectionUsesNearFractionPreferencesAndExactFaceTie() {
		using namespace Reevengi::HD;
		CollisionSurfaceRules rules; rules.upperY=0.7f; rules.middleY=0.3f; rules.lowerY=-0.3f;
		CollisionSweepSelection previous; previous.fraction=0.5f; previous.category=0; previous.outwardNormal=Math::Vector3d(0,1,0);
		bool accept=true;
		TS_ASSERT(acceptCollisionSweep(rules,0,previous,0.4995f,0,Math::Vector3d(0,-0.2f,0),Math::Vector3d(0,1,0),0.01f,accept)); TS_ASSERT(!accept);
		TS_ASSERT(acceptCollisionSweep(rules,0,previous,0.498f,0,Math::Vector3d(0,-0.2f,0),Math::Vector3d(0,1,0),0.01f,accept)); TS_ASSERT(accept);
		previous.outwardNormal=Math::Vector3d(0,0.2f,0);
		TS_ASSERT(acceptCollisionSweep(rules,0,previous,0.5005f,0,Math::Vector3d(0,-1,0),Math::Vector3d(0,1,0),0.01f,accept)); TS_ASSERT(accept);
		TS_ASSERT(acceptCollisionSweep(rules,0,previous,0.505f,0,Math::Vector3d(0,-1,0),Math::Vector3d(0,1,0),0.01f,accept)); TS_ASSERT(!accept);
		previous.normalChanged=true;
		TS_ASSERT(acceptCollisionSweep(rules,0,previous,0.505f,0,Math::Vector3d(0,-1,0),Math::Vector3d(0,1,0),0.01f,accept)); TS_ASSERT(accept);
		for (uint axis=0;axis<3;++axis) {
			Math::Vector3d normal(0,1,0); normal.getData()[axis]+=0.0001f;
			TS_ASSERT(acceptCollisionSweep(rules,0,previous,0.505f,0,Math::Vector3d(0,-1,0),normal,0.01f,accept)); TS_ASSERT(!accept);
		}
		TS_ASSERT(acceptCollisionSweep(rules,0,previous,0,0,Math::Vector3d(0,-1,0),Math::Vector3d(0,1,0),0.01f,accept)); TS_ASSERT(!accept);
		previous.separation=-0.5f;
		TS_ASSERT(acceptCollisionSweep(rules,0,previous,0.4f,0,Math::Vector3d(0,-1,0),Math::Vector3d(0,1,0),0.01f,accept)); TS_ASSERT(!accept);
	}
	void testOriginalTriangleAccumulationRetainsBestMovingContactAndCategory() {
		using namespace Reevengi::HD;
		Math::Vector3d vertices[]={Math::Vector3d(),Math::Vector3d(10,0,0),Math::Vector3d(0,0,10)};
		SceneTriangle triangle; triangle.surfaceNormal=Math::Vector3d(0,-1,0); triangle.collisionFlags=19;
		CollisionSurfaceRules rules; CollisionTriangleSelection state; bool accepted=false;
		TS_ASSERT(accumulateSphereTriangle(vertices,triangle,Math::Vector3d(2,-5,2),1,Math::Vector3d(0,10,0),rules,0,0.01f,false,state,accepted));
		TS_ASSERT(accepted); TS_ASSERT(state.hit); TS_ASSERT(state.contact.hit); TS_ASSERT_EQUALS(state.contact.travel,4); TS_ASSERT_EQUALS(state.sweep.fraction,0.4f); TS_ASSERT_EQUALS(state.sweep.category,19U);
		TS_ASSERT_EQUALS(state.contact.point,Math::Vector3d(2,0,2)); TS_ASSERT_EQUALS(state.sweep.outwardNormal,Math::Vector3d(0,-1,0)); TS_ASSERT(!state.sweep.normalChanged);
		triangle.collisionFlags=23; for (auto &v:vertices) v.y()=1;
		TS_ASSERT(accumulateSphereTriangle(vertices,triangle,Math::Vector3d(2,-5,2),1,Math::Vector3d(0,10,0),rules,0,0.01f,false,state,accepted));
		TS_ASSERT(!accepted); TS_ASSERT_EQUALS(state.contact.travel,4); TS_ASSERT_EQUALS(state.sweep.category,19U);
		for (auto &v:vertices) v.y()=-1;
		TS_ASSERT(accumulateSphereTriangle(vertices,triangle,Math::Vector3d(2,-5,2),1,Math::Vector3d(0,10,0),rules,0,0.01f,false,state,accepted));
		TS_ASSERT(accepted); TS_ASSERT_EQUALS(state.contact.travel,3); TS_ASSERT_EQUALS(state.sweep.fraction,0.3f); TS_ASSERT_EQUALS(state.sweep.category,23U); TS_ASSERT_EQUALS(state.plane.offset,-1);
	}
	void testOriginalStaticSelectionFrontPriorityMarginAndMovingRefusal() {
		using namespace Reevengi::HD;
		Math::Vector3d vertices[]={Math::Vector3d(),Math::Vector3d(10,0,0),Math::Vector3d(0,0,10)};
		SceneTriangle triangle; triangle.surfaceNormal=Math::Vector3d(0,-1,0);
		CollisionSurfaceRules rules; CollisionTriangleSelection state; bool accepted=false;
		TS_ASSERT(accumulateSphereTriangle(vertices,triangle,Math::Vector3d(2,0.5f,2),1,Math::Vector3d(),rules,0,0.01f,true,state,accepted)); TS_ASSERT(!accepted); TS_ASSERT(!state.hit);
		TS_ASSERT(accumulateSphereTriangle(vertices,triangle,Math::Vector3d(2,0.5f,2),1,Math::Vector3d(),rules,0,0.01f,false,state,accepted)); TS_ASSERT(accepted); TS_ASSERT(state.backSide);
		TS_ASSERT_EQUALS(state.contact.separation,-0.501f); TS_ASSERT_EQUALS(state.sweep.separation,-0.501f); TS_ASSERT_EQUALS(state.sweep.fraction,0);
		TS_ASSERT_EQUALS(state.contact.point,Math::Vector3d(2,-0.5f,2));
		TS_ASSERT(accumulateSphereTriangle(vertices,triangle,Math::Vector3d(2,-0.9f,2),1,Math::Vector3d(),rules,0,0.01f,false,state,accepted)); TS_ASSERT(accepted); TS_ASSERT(!state.backSide);
		TS_ASSERT_DELTA(state.contact.separation,-0.101f,0.0000001f);
		TS_ASSERT(accumulateSphereTriangle(vertices,triangle,Math::Vector3d(2,-0.2f,2),1,Math::Vector3d(),rules,0,0.01f,false,state,accepted)); TS_ASSERT(accepted); TS_ASSERT_EQUALS(state.contact.separation,-0.801f);
		TS_ASSERT(accumulateSphereTriangle(vertices,triangle,Math::Vector3d(2,-5,2),1,Math::Vector3d(0,10,0),rules,0,0.01f,false,state,accepted)); TS_ASSERT(!accepted);
		TS_ASSERT_EQUALS(state.contact.point,Math::Vector3d(2,0.8f,2)); TS_ASSERT_EQUALS(state.contact.separation,-0.801f);
	}
	void testSelectionInvalidInputPreservesResultAndEarlierContact() {
		using namespace Reevengi::HD;
		CollisionSurfaceRules rules; CollisionTriangleSelection state; state.contact.point=Math::Vector3d(19,23,29); state.sweep.category=7;
		SceneTriangle triangle; triangle.surfaceNormal=Math::Vector3d(0,-1,0); bool accepted=true;
		TS_ASSERT(!accumulateSphereTriangle(nullptr,triangle,Math::Vector3d(),1,Math::Vector3d(),rules,0,0.01f,false,state,accepted));
		TS_ASSERT(accepted); TS_ASSERT_EQUALS(state.contact.point,Math::Vector3d(19,23,29)); TS_ASSERT_EQUALS(state.sweep.category,7U); TS_ASSERT(!state.hit);
		rules.upperY=1000001; uint32 kind=91;
		TS_ASSERT(!classifyCollisionSurface(rules,0,0,Math::Vector3d(),kind)); TS_ASSERT_EQUALS(kind,91U);
		TS_ASSERT(!acceptCollisionSweep(rules,0,state.sweep,0.4f,0,Math::Vector3d(),Math::Vector3d(),0,accepted)); TS_ASSERT(accepted);
	}
	void testOriginalSBCEdgeBytesSelectCapsulesWithoutDroppingRawFlags() {
		using namespace Reevengi::HD;
		struct Golden { byte flags[3],mask; };
		const Golden golden[]={{{0,0,0},7},{{1,2,4},2},{{128,255,1},2},{{0,4,1},1},{{2,1,0},5},{{2,2,2},7},{{1,1,1},0},{{4,1,0},4}};
		for (const auto &row:golden) {
			SceneTriangle triangle; memcpy(triangle.collisionEdges,row.flags,3);
			TS_ASSERT_EQUALS(collisionEdgeMask(triangle),row.mask);
			for (uint n=0;n<3;++n) TS_ASSERT_EQUALS(triangle.collisionEdges[n],row.flags[n]);
		}
	}
	void testOriginalSceneTriangleFilteringMotionSelectionAndEdgeFlags() {
		using namespace Reevengi::HD;
		const Math::Vector3d vertices[]={Math::Vector3d(),Math::Vector3d(10,0,0),Math::Vector3d(0,0,10)};
		struct Golden { Math::Vector3d position,movement; byte edgeAB; Math::Vector3d point,normal; float separation,travel; bool hit,changed; };
		const Golden golden[]={
			{Math::Vector3d(2,-5,2),Math::Vector3d(0,10,0),0,Math::Vector3d(2,0,2),Math::Vector3d(0,1,0),0,4,true,false},
			{Math::Vector3d(2,5,2),Math::Vector3d(0,-10,0),0,Math::Vector3d(19,23,29),Math::Vector3d(0.1f,0.2f,0.3f),31,37,false,true},
			{Math::Vector3d(2,-0.5f,2),Math::Vector3d(0,-1,0),0,Math::Vector3d(19,23,29),Math::Vector3d(0.1f,0.2f,0.3f),31,37,false,true},
			{Math::Vector3d(2,-0.5f,2),Math::Vector3d(0,-0.01f,0),0,Math::Vector3d(2,0.5f,2),Math::Vector3d(0,1,0),-0.5f,0,true,false},
			{Math::Vector3d(2,1,2),Math::Vector3d(),0,Math::Vector3d(2,0,2),Math::Vector3d(0,-1,0),0,0,true,true},
			{Math::Vector3d(5,-5,-0.5f),Math::Vector3d(0,10,0),1,Math::Vector3d(5,0,-0.5f),Math::Vector3d(0,1,0),0,4,false,true},
			{Math::Vector3d(5,-5,-0.5f),Math::Vector3d(0,10,0),2,Math::Vector3d(5,0,0),Math::Vector3d(0,0.866025447845459f,0.5f),0,4.133974552154541f,true,true},
			{Math::Vector3d(5,-0.2f,-0.5f),Math::Vector3d(),4,Math::Vector3d(5,0.17139069736003876f,0.4284767508506775f),Math::Vector3d(0,0.371390700340271f,0.9284767508506775f),-0.46148353815078735f,0,true,true},
		};
		for (const auto &row:golden) {
			SceneTriangle triangle; triangle.surfaceNormal=Math::Vector3d(0,-1,0); triangle.collisionEdges[0]=row.edgeAB;
			SphereSweepContact out; out.point=Math::Vector3d(19,23,29); out.normal=Math::Vector3d(0.1f,0.2f,0.3f); out.separation=31; out.travel=37; out.hit=true;
			bool hit=true,changed=true;
			TS_ASSERT(querySphereTriangle(vertices,triangle,row.position,1,row.movement,out,hit,changed));
			TS_ASSERT_EQUALS(hit,row.hit); TS_ASSERT_EQUALS(changed,row.changed); TS_ASSERT(out.hit);
			TS_ASSERT_EQUALS(out.point,row.point); TS_ASSERT_EQUALS(out.normal,row.normal); TS_ASSERT_EQUALS(out.separation,row.separation); TS_ASSERT_EQUALS(out.travel,row.travel);
		}
	}
	void testSceneTriangleRefusalPreservesContactAndNormalState() {
		using namespace Reevengi::HD; SceneTriangle triangle; triangle.surfaceNormal=Math::Vector3d(0,1,0);
		Math::Vector3d vertices[]={Math::Vector3d(),Math::Vector3d(1,0,0),Math::Vector3d(0,0,1)};
		SphereSweepContact out; out.point=Math::Vector3d(19,23,29); out.normal=Math::Vector3d(0.1f,0.2f,0.3f); out.separation=31; out.travel=37; out.hit=true;
		bool hit=true,changed=false;
		TS_ASSERT(querySphereTriangle(vertices,triangle,Math::Vector3d(0,-5,0),1,Math::Vector3d(0,10,0),out,hit,changed)); TS_ASSERT(!hit); TS_ASSERT(!changed);
		hit=true; TS_ASSERT(!querySphereTriangle(nullptr,triangle,Math::Vector3d(),1,Math::Vector3d(),out,hit,changed));
		TS_ASSERT(!querySphereTriangle(vertices,triangle,Math::Vector3d(),-1,Math::Vector3d(),out,hit,changed));
		triangle.surfaceNormal=Math::Vector3d(); TS_ASSERT(!querySphereTriangle(vertices,triangle,Math::Vector3d(),1,Math::Vector3d(),out,hit,changed));
		triangle.surfaceNormal=Math::Vector3d(0,1,0); vertices[2]=vertices[1]; TS_ASSERT(!querySphereTriangle(vertices,triangle,Math::Vector3d(),1,Math::Vector3d(),out,hit,changed));
		TS_ASSERT(hit); TS_ASSERT(!changed); TS_ASSERT(out.hit); TS_ASSERT_EQUALS(out.point,Math::Vector3d(19,23,29)); TS_ASSERT_EQUALS(out.normal,Math::Vector3d(0.1f,0.2f,0.3f)); TS_ASSERT_EQUALS(out.travel,37); TS_ASSERT_EQUALS(out.separation,31);
	}
	void testOriginalFiniteSegmentDistanceClampsAndParallelOrdering() {
		using namespace Reevengi::HD;
		const Math::Vector3d a(0,0,0),b(10,0,0);
		struct Golden { Math::Vector3d c,d; float alongA,alongB,squared; };
		const Golden golden[]={
			{Math::Vector3d(5,-5,2),Math::Vector3d(5,5,2),5,5,4},
			{Math::Vector3d(5,-5,0),Math::Vector3d(5,5,0),5,5,0},
			{Math::Vector3d(2,3,0),Math::Vector3d(8,3,0),2,0,9},
			{Math::Vector3d(8,3,0),Math::Vector3d(2,3,0),2,6,9},
			{Math::Vector3d(-5,3,0),Math::Vector3d(-1,3,0),0,4,10},
			{Math::Vector3d(12,3,0),Math::Vector3d(15,3,0),10,0,13},
			{Math::Vector3d(-2,3,0),Math::Vector3d(12,3,0),0,2,9},
			{a,b,0,0,0},{b,a,0,10,0},
		};
		for (const auto &row:golden) { SegmentDistance out; TS_ASSERT(segmentDistance(a,b,row.c,row.d,out)); TS_ASSERT_EQUALS(out.alongA,row.alongA); TS_ASSERT_EQUALS(out.alongB,row.alongB); TS_ASSERT_EQUALS(out.squared,row.squared); }
	}
	void testOriginalSegmentSphereEntryExitInsideAndPreservedMiss() {
		using namespace Reevengi::HD;
		struct Golden { Math::Vector3d start,end,point,normal; float separation,travel; };
		const Golden golden[]={
			{Math::Vector3d(-5,0,0),Math::Vector3d(5,0,0),Math::Vector3d(-1,0,0),Math::Vector3d(1,0,0),0,4},
			{Math::Vector3d(-5,1,0),Math::Vector3d(5,1,0),Math::Vector3d(0,1,0),Math::Vector3d(0,-1,0),0,5},
			{Math::Vector3d(0,0,0),Math::Vector3d(5,0,0),Math::Vector3d(1,0,0),Math::Vector3d(-1,0,0),0,1},
			{Math::Vector3d(-0.5f,0,0),Math::Vector3d(0.5f,0,0),Math::Vector3d(0.5f,0,0),Math::Vector3d(1,0,0),-0.5f,1},
			{Math::Vector3d(-5,0,0),Math::Vector3d(-1,0,0),Math::Vector3d(-1,0,0),Math::Vector3d(1,0,0),0,4},
			{Math::Vector3d(1,0,0),Math::Vector3d(5,0,0),Math::Vector3d(1,0,0),Math::Vector3d(-1,0,0),0,0},
		};
		SphereSweepContact out; bool hit=false;
		for (const auto &row:golden) {
			TS_ASSERT(sweepSegmentSphere(row.start,row.end,Math::Vector3d(),1,out,hit)); TS_ASSERT(hit); TS_ASSERT(out.hit);
			TS_ASSERT_EQUALS(out.point,row.point); TS_ASSERT_EQUALS(out.normal,row.normal); TS_ASSERT_EQUALS(out.separation,row.separation); TS_ASSERT_EQUALS(out.travel,row.travel);
		}
		const SphereSweepContact kept=out;
		TS_ASSERT(sweepSegmentSphere(Math::Vector3d(-5,2,0),Math::Vector3d(5,2,0),Math::Vector3d(),1,out,hit)); TS_ASSERT(!hit);
		TS_ASSERT_EQUALS(out.point,kept.point); TS_ASSERT_EQUALS(out.normal,kept.normal); TS_ASSERT_EQUALS(out.travel,kept.travel); TS_ASSERT_EQUALS(out.separation,kept.separation); TS_ASSERT(out.hit);
	}
	void testOriginalCapsuleSideCapOverlapAndEndpointBoundary() {
		using namespace Reevengi::HD; CollisionCapsule capsule; capsule.end=Math::Vector3d(0,10,0); capsule.radius=1;
		struct Golden { Math::Vector3d a,b,point,normal; float separation,travel; bool hit; };
		const Golden golden[]={
			{Math::Vector3d(-5,5,0),Math::Vector3d(5,5,0),Math::Vector3d(-1,5,0),Math::Vector3d(1,0,0),0,4,true},
			{Math::Vector3d(-5,-0.5f,0),Math::Vector3d(5,-0.5f,0),Math::Vector3d(-0.8660253882408142f,-0.5f,0),Math::Vector3d(0.8660253882408142f,0.5f,0),0,4.133974552154541f,true},
			{Math::Vector3d(0,-5,0),Math::Vector3d(0,15,0),Math::Vector3d(0,-1,0),Math::Vector3d(0,1,0),0,4,true},
			{Math::Vector3d(0,5,0),Math::Vector3d(5,5,0),Math::Vector3d(1,5,0),Math::Vector3d(-1,0,0),-1,0,true},
			{Math::Vector3d(0.2f,5,0),Math::Vector3d(0.4f,6,0),Math::Vector3d(1,5,0),Math::Vector3d(-1,0,0),-0.800000011920929f,0,true},
			{Math::Vector3d(-5,5,0),Math::Vector3d(-1,5,0),Math::Vector3d(-1,5,0),Math::Vector3d(1,0,0),0,4,true},
			{Math::Vector3d(0,-5,0),Math::Vector3d(0,-1,0),Math::Vector3d(0,-1,0),Math::Vector3d(0,1,0),0,4,false},
		};
		for (const auto &row:golden) {
			SphereSweepContact out; bool hit=true; TS_ASSERT(sweepSegmentCapsule(row.a,row.b,capsule,out,hit));
			TS_ASSERT_EQUALS(hit,row.hit); TS_ASSERT_EQUALS(out.hit,row.hit); TS_ASSERT_EQUALS(out.point,row.point); TS_ASSERT_EQUALS(out.normal,row.normal); TS_ASSERT_EQUALS(out.separation,row.separation); TS_ASSERT_EQUALS(out.travel,row.travel);
		}
		SphereSweepContact missed; missed.point=Math::Vector3d(19,23,29); missed.normal=Math::Vector3d(0.1f,0.2f,0.3f); missed.separation=31; missed.travel=37; missed.hit=true; bool missedHit=true;
		TS_ASSERT(sweepSegmentCapsule(Math::Vector3d(-5,-3,0.5f),Math::Vector3d(5,-3,0.5f),capsule,missed,missedHit));
		TS_ASSERT(!missedHit); TS_ASSERT(!missed.hit); TS_ASSERT_EQUALS(missed.point,Math::Vector3d(19,23,29)); TS_ASSERT_EQUALS(missed.normal,Math::Vector3d(0.1f,0.2f,0.3f)); TS_ASSERT_EQUALS(missed.separation,0); TS_ASSERT_EQUALS(missed.travel,4.133974552154541f);
		capsule.end=capsule.start; SphereSweepContact out; bool hit=false;
		TS_ASSERT(sweepSegmentCapsule(Math::Vector3d(-5,0,0),Math::Vector3d(-1,0,0),capsule,out,hit)); TS_ASSERT(hit); TS_ASSERT_EQUALS(out.travel,4);
	}
	void testOriginalFiniteTriangleEdgesVerticesAndDisabledSeams() {
		using namespace Reevengi::HD;
		const Math::Vector3d triangle[]={Math::Vector3d(0,0,0),Math::Vector3d(10,0,0),Math::Vector3d(0,0,10)},normal(0,-1,0);
		struct Golden { Math::Vector3d position,point,normal; float travel; byte mask; bool hit; };
		const Golden golden[]={
			{Math::Vector3d(2,5,2),Math::Vector3d(2,0,2),Math::Vector3d(0,-1,0),4,7,true},
			{Math::Vector3d(5,5,-0.5f),Math::Vector3d(5,0,0),Math::Vector3d(0,-0.866025447845459f,0.5f),4.133974552154541f,7,true},
			{Math::Vector3d(-0.5f,5,5),Math::Vector3d(0,0,5),Math::Vector3d(0.5f,-0.866025447845459f,0),4.133974552154541f,7,true},
			{Math::Vector3d(5.5f,5,5.5f),Math::Vector3d(4.999999523162842f,1.7881393432617188e-7f,5.000000476837158f),Math::Vector3d(-0.5000003576278687f,-0.70710688829422f,-0.49999940395355225f),4.292892932891846f,7,true},
			{Math::Vector3d(-0.5f,5,-0.5f),Math::Vector3d(),Math::Vector3d(0.5f,-0.7071067690849304f,0.5f),4.292893409729004f,7,true},
			{Math::Vector3d(5,5,-0.5f),Math::Vector3d(5,0,-0.5f),Math::Vector3d(0,-1,0),4,0,false},
			{Math::Vector3d(5,5,-0.01f),Math::Vector3d(5,0,-0.01f),Math::Vector3d(0,-1,0),4,0,true},
		};
		for (const auto &row:golden) {
			SphereSweepContact out; bool hit=false; TS_ASSERT(sweepSphereTriangle(triangle,normal,row.position,1,Math::Vector3d(0,-10,0),row.mask,out,hit));
			TS_ASSERT_EQUALS(hit,row.hit); TS_ASSERT(out.hit); TS_ASSERT_EQUALS(out.point,row.point); TS_ASSERT_EQUALS(out.normal,row.normal); TS_ASSERT_EQUALS(out.travel,row.travel); TS_ASSERT_EQUALS(out.separation,0);
		}
		SphereSweepContact out; bool hit=false; TS_ASSERT(sweepSphereTriangle(triangle,normal,Math::Vector3d(5,0.2f,-0.5f),1,Math::Vector3d(),7,out,hit));
		TS_ASSERT(hit); TS_ASSERT(out.hit); TS_ASSERT_EQUALS(out.point,Math::Vector3d(5,-0.17139069736003876f,0.4284767508506775f)); TS_ASSERT_EQUALS(out.normal,Math::Vector3d(0,-0.371390700340271f,0.9284767508506775f)); TS_ASSERT_EQUALS(out.separation,-0.46148353815078735f); TS_ASSERT_EQUALS(out.travel,0);
	}
	void testInvalidFiniteSweepInputsPreserveBothOutputs() {
		using namespace Reevengi::HD; SphereSweepContact out; out.point=Math::Vector3d(19,23,29); out.normal=Math::Vector3d(0.1f,0.2f,0.3f); out.travel=37; out.separation=31; out.hit=true; bool hit=true;
		const Math::Vector3d a(0,0,0),b(1,0,0),normal(0,1,0); Math::Vector3d triangle[]={a,b,Math::Vector3d(0,0,1)};
		TS_ASSERT(!sweepSegmentSphere(a,a,a,1,out,hit)); TS_ASSERT(!sweepSegmentSphere(a,b,a,-1,out,hit));
		CollisionCapsule capsule; capsule.end=b; capsule.radius=1; TS_ASSERT(!sweepSegmentCapsule(a,a,capsule,out,hit));
		capsule.radius=-1; TS_ASSERT(!sweepSegmentCapsule(a,b,capsule,out,hit));
		TS_ASSERT(!sweepSphereTriangle(triangle,normal,a,1,b,8,out,hit)); TS_ASSERT(!sweepSphereTriangle(nullptr,normal,a,1,b,7,out,hit));
		triangle[2]=b; TS_ASSERT(!sweepSphereTriangle(triangle,normal,a,1,b,7,out,hit));
		SegmentDistance distance; distance.squared=7; distance.alongA=11; distance.alongB=13;
		TS_ASSERT(!segmentDistance(a,a,a,b,distance)); TS_ASSERT(!segmentDistance(a,b,a,Math::Vector3d(2000000,0,0),distance));
		TS_ASSERT_EQUALS(distance.squared,7); TS_ASSERT_EQUALS(distance.alongA,11); TS_ASSERT_EQUALS(distance.alongB,13);
		TS_ASSERT(hit); TS_ASSERT(out.hit); TS_ASSERT_EQUALS(out.point,Math::Vector3d(19,23,29)); TS_ASSERT_EQUALS(out.normal,Math::Vector3d(0.1f,0.2f,0.3f)); TS_ASSERT_EQUALS(out.travel,37); TS_ASSERT_EQUALS(out.separation,31);
	}
	void testOriginalSpherePlaneSweepIntervalsOverlapAndParallelMotion() {
		using namespace Reevengi::HD; CollisionPlane plane; plane.normal=Math::Vector3d(0,1,0);
		struct Golden { float height,radius; Math::Vector3d movement,point,normal; float separation,travel; bool hit; };
		const Golden golden[]={
			{5,1,Math::Vector3d(0,-10,0),Math::Vector3d(1,0,2),Math::Vector3d(0,-1,0),0,4,true},
			{-5,1,Math::Vector3d(0,10,0),Math::Vector3d(1,0,2),Math::Vector3d(0,1,0),0,4,true},
			{5,1,Math::Vector3d(0,10,0),Math::Vector3d(1,0,2),Math::Vector3d(0,-1,0),0,-4,false},
			{5,1,Math::Vector3d(0,-2,0),Math::Vector3d(1,0,2),Math::Vector3d(0,-1,0),0,4,false},
			{1,1,Math::Vector3d(0,-2,0),Math::Vector3d(1,0,2),Math::Vector3d(0,-1,0),0,0,true},
			{-1,1,Math::Vector3d(0,2,0),Math::Vector3d(1,0,2),Math::Vector3d(0,1,0),0,0,true},
			{0.5f,1,Math::Vector3d(4,0,0),Math::Vector3d(1,-0.5f,2),Math::Vector3d(0,-1,0),-0.5f,0,true},
			{-0.5f,1,Math::Vector3d(0,-3,0),Math::Vector3d(1,0.5f,2),Math::Vector3d(0,1,0),-0.5f,0,true},
			{0,1,Math::Vector3d(0,1,0),Math::Vector3d(1,1,2),Math::Vector3d(0,1,0),-1,0,true},
			{5,1,Math::Vector3d(2,0,0),Math::Vector3d(),Math::Vector3d(),0,0,false},
			{5,1,Math::Vector3d(0,-4,0),Math::Vector3d(1,0,2),Math::Vector3d(0,-1,0),0,4,true},
			{0,0,Math::Vector3d(0,1,0),Math::Vector3d(1,0,2),Math::Vector3d(0,-1,0),0,0,true},
			{2,1,Math::Vector3d(0,-0.00001f,0),Math::Vector3d(),Math::Vector3d(),0,0,false},
			{5,1,Math::Vector3d(3,-10,-5),Math::Vector3d(2.200000047683716f,0,0),Math::Vector3d(0,-1,0),0,4.630334854125977f,true},
		};
		for (const auto &row:golden) {
			SphereSweepContact contact; TS_ASSERT(sweepSpherePlane(plane,Math::Vector3d(1,row.height,2),row.radius,row.movement,contact));
			TS_ASSERT_EQUALS(contact.hit,row.hit); TS_ASSERT_EQUALS(contact.point,row.point); TS_ASSERT_EQUALS(contact.normal,row.normal);
			TS_ASSERT_EQUALS(contact.separation,row.separation); TS_ASSERT_EQUALS(contact.travel,row.travel);
		}
	}
	void testNearParallelPlaneMissRetainsFiniteDistantIntersection() {
		using namespace Reevengi::HD;
		CollisionPlane plane;plane.normal=Math::Vector3d(0,1,0);
		for(float vertical:{-.0001f,.0001f}) {
			SphereSweepContact contact;
			TS_ASSERT(sweepSpherePlane(plane,Math::Vector3d(0,61,0),50,Math::Vector3d(10,vertical,0),contact));
			TS_ASSERT(!contact.hit);
			TS_ASSERT(vertical<0 ? contact.point.x()>1000000 : contact.point.x()<-1000000);
			TS_ASSERT(vertical<0 ? contact.travel>1000000 : contact.travel<-1000000);
			TS_ASSERT_EQUALS(contact.normal,Math::Vector3d(0,-1,0));
			const Math::Vector3d triangle[]={Math::Vector3d(-10,0,-10),Math::Vector3d(0,0,10),Math::Vector3d(10,0,-10)};
			SphereSweepContact triangleContact;bool hit=true;
			TS_ASSERT(sweepSphereTriangle(triangle,plane.normal,Math::Vector3d(0,61,0),50,Math::Vector3d(10,vertical,0),7,triangleContact,hit));
			TS_ASSERT(!hit);TS_ASSERT_EQUALS(triangleContact.point,contact.point);TS_ASSERT_EQUALS(triangleContact.travel,contact.travel);
		}
	}
	void testOriginalObliquePlaneSweepAndInvalidInputPreservation() {
		using namespace Reevengi::HD; CollisionPlane plane; plane.normal=Math::Vector3d(0.6f,0.8f,0); plane.offset=-2;
		SphereSweepContact contact;
		TS_ASSERT(sweepSpherePlane(plane,Math::Vector3d(10,-3,4),1,Math::Vector3d(-12,-8,1),contact));
		TS_ASSERT(contact.hit); TS_ASSERT_EQUALS(contact.point,Math::Vector3d(8.870588302612305f,-4.1529412269592285f,4.044117450714111f));
		TS_ASSERT_EQUALS(contact.normal,Math::Vector3d(-0.6f,-0.8f,0)); TS_ASSERT_EQUALS(contact.travel,0.6378012895584106f); TS_ASSERT_EQUALS(contact.separation,0);
		const SphereSweepContact kept=contact;
		TS_ASSERT(!sweepSpherePlane(plane,Math::Vector3d(),-1,Math::Vector3d(),contact));
		TS_ASSERT(!sweepSpherePlane(plane,Math::Vector3d(),10000,Math::Vector3d(),contact));
		TS_ASSERT(!sweepSpherePlane(plane,Math::Vector3d(2000000,0,0),1,Math::Vector3d(),contact));
		plane.normal=Math::Vector3d(); TS_ASSERT(!sweepSpherePlane(plane,Math::Vector3d(),1,Math::Vector3d(1,0,0),contact));
		uint32 bits=0x7fc00000; float nonfinite; memcpy(&nonfinite,&bits,4); plane.normal=Math::Vector3d(0,1,0); plane.offset=nonfinite;
		TS_ASSERT(!sweepSpherePlane(plane,Math::Vector3d(),1,Math::Vector3d(1,0,0),contact));
		TS_ASSERT_EQUALS(contact.hit,kept.hit); TS_ASSERT_EQUALS(contact.point,kept.point); TS_ASSERT_EQUALS(contact.normal,kept.normal); TS_ASSERT_EQUALS(contact.separation,kept.separation); TS_ASSERT_EQUALS(contact.travel,kept.travel);
	}
	void testOriginalTriangleFaceEdgeAndVertexContacts() {
		using namespace Reevengi::HD;
		const Math::Vector3d triangle[]={Math::Vector3d(0,0,0),Math::Vector3d(10,0,0),Math::Vector3d(0,0,10)};
		struct Golden { Math::Vector3d position,closest,normal; float separation; };
		const Golden golden[]={
			{Math::Vector3d(2,2,2),Math::Vector3d(2,0,2),Math::Vector3d(0,1,0),1},
			{Math::Vector3d(2,-2,2),Math::Vector3d(2,0,2),Math::Vector3d(0,-1,0),1},
			{Math::Vector3d(5,0,-2),Math::Vector3d(5,0,0),Math::Vector3d(0,0,-1),1},
			{Math::Vector3d(-2,0,5),Math::Vector3d(0,0,5),Math::Vector3d(-1,0,0),1},
			{Math::Vector3d(7,0,7),Math::Vector3d(4.999999046325684f,0,5.000000953674316f),Math::Vector3d(0.7071071267127991f,0,0.7071064114570618f),1.8284270763397217f},
			{Math::Vector3d(-1,0,-1),Math::Vector3d(0,0,0),Math::Vector3d(-0.7071067690849304f,0,-0.7071067690849304f),0.41421353816986084f},
			{Math::Vector3d(12,0,-1),Math::Vector3d(10,0,0),Math::Vector3d(0.8944271802902222f,0,-0.4472135901451111f),1.2360680103302002f},
			{Math::Vector3d(-1,0,12),Math::Vector3d(0,0,10),Math::Vector3d(-0.4472135901451111f,0,0.8944271802902222f),1.2360680103302002f},
		};
		for (const auto &row:golden) {
			TriangleDistance distance; SphereTriangleContact contact;
			TS_ASSERT(pointTriangleDistance(triangle,row.position,distance)); TS_ASSERT(sphereTriangleContact(triangle,row.position,1,contact));
			TS_ASSERT_EQUALS(distance.point,row.closest); TS_ASSERT_EQUALS(distance.normal,row.normal);
			TS_ASSERT_EQUALS(contact.normal,row.normal*-1); TS_ASSERT_EQUALS(contact.separation,row.separation); TS_ASSERT(!contact.hit);
			for (uint c=0;c<3;++c) TS_ASSERT_DELTA(contact.point.getData()[c],row.position.getData()[c]-row.normal.getData()[c],0.000001f);
		}
	}
	void testOriginalNearZeroFallbackWindingAndSeparationMargin() {
		using namespace Reevengi::HD;
		Math::Vector3d triangle[]={Math::Vector3d(0,0,0),Math::Vector3d(10,0,0),Math::Vector3d(0,0,10)};
		const Math::Vector3d positions[]={Math::Vector3d(2,0.0005f,2),Math::Vector3d(-0.01f,0,-0.01f),Math::Vector3d(5,0,-0.01f)};
		const Math::Vector3d closest[]={positions[0],Math::Vector3d(0,0,0),Math::Vector3d(5,0,0)};
		for (uint n=0;n<3;++n) {
			TriangleDistance distance; SphereTriangleContact contact;
			TS_ASSERT(pointTriangleDistance(triangle,positions[n],distance)); TS_ASSERT(sphereTriangleContact(triangle,positions[n],1,contact));
			TS_ASSERT_EQUALS(distance.point,closest[n]); TS_ASSERT_EQUALS(distance.distance,0); TS_ASSERT_EQUALS(distance.normal,Math::Vector3d(0,-1,0));
			TS_ASSERT(contact.hit); TS_ASSERT_EQUALS(contact.separation,-1); TS_ASSERT_EQUALS(contact.normal,Math::Vector3d(0,1,0));
		}
		SphereTriangleContact contact;
		TS_ASSERT(sphereTriangleContact(triangle,Math::Vector3d(2,1,2),1,contact)); TS_ASSERT(contact.hit); TS_ASSERT_EQUALS(contact.separation,0);
		TS_ASSERT(sphereTriangleContact(triangle,Math::Vector3d(2,1.0009f,2),1,contact)); TS_ASSERT(contact.hit);
		TS_ASSERT(sphereTriangleContact(triangle,Math::Vector3d(2,1.001f,2),1,contact)); TS_ASSERT(!contact.hit); TS_ASSERT_EQUALS(contact.separation,0.001000046730041504f);
		SWAP(triangle[1],triangle[2]); TS_ASSERT(sphereTriangleContact(triangle,positions[0],1,contact));
		TS_ASSERT_EQUALS(contact.normal,Math::Vector3d(0,-1,0)); TS_ASSERT_EQUALS(contact.separation,-1);
	}
	void testInvalidStaticGeometryPreservesResults() {
		using namespace Reevengi::HD;
		Math::Vector3d triangle[]={Math::Vector3d(0,0,0),Math::Vector3d(1,0,0),Math::Vector3d(2,0,0)};
		TriangleDistance distance; distance.point=Math::Vector3d(1,2,3); distance.normal=Math::Vector3d(4,5,6); distance.distance=17;
		SphereTriangleContact contact; contact.point=distance.point; contact.normal=distance.normal; contact.separation=18; contact.hit=true;
		TS_ASSERT(!pointTriangleDistance(triangle,Math::Vector3d(),distance)); TS_ASSERT(!sphereTriangleContact(triangle,Math::Vector3d(),1,contact));
		triangle[2]=Math::Vector3d(0,0,1);
		TS_ASSERT(!sphereTriangleContact(triangle,Math::Vector3d(),-1,contact)); TS_ASSERT(!sphereTriangleContact(triangle,Math::Vector3d(),10000,contact));
		TS_ASSERT(!pointTriangleDistance(nullptr,Math::Vector3d(),distance));
		uint32 bits=0x7f800000; float nonfinite; memcpy(&nonfinite,&bits,4); triangle[2].x()=nonfinite;
		TS_ASSERT(!pointTriangleDistance(triangle,Math::Vector3d(),distance)); TS_ASSERT(!sphereTriangleContact(triangle,Math::Vector3d(),1,contact));
		TS_ASSERT_EQUALS(distance.point,Math::Vector3d(1,2,3)); TS_ASSERT_EQUALS(distance.normal,Math::Vector3d(4,5,6)); TS_ASSERT_EQUALS(distance.distance,17);
		TS_ASSERT_EQUALS(contact.point,distance.point); TS_ASSERT_EQUALS(contact.normal,distance.normal); TS_ASSERT_EQUALS(contact.separation,18); TS_ASSERT(contact.hit);
	}
};
