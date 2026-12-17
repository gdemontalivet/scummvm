#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/cupboard.h"
class HDCupboardTestSuite : public CxxTest::TestSuite {
public:
	void testOriginalWaitSignalPairRequestAndStrictSixtyUnitExit() {
		using namespace Reevengi::HD;CupboardState state;CupboardMotionRequest motion;
		state.commonFlags=7;state.bodyFlags=0x40;
		TS_ASSERT(advanceCupboard(state,1,false,0,5,105,motion));TS_ASSERT_EQUALS(state.phase,1U);
		TS_ASSERT_EQUALS(motion.kind,1U);TS_ASSERT_EQUALS(motion.primary,0U);TS_ASSERT_EQUALS(motion.flags,1U);TS_ASSERT_EQUALS(motion.transition,5U);
		TS_ASSERT_EQUALS(state.commonFlags,0x80000007U);
		TS_ASSERT(advanceCupboard(state,1,false,0,5,105,motion));TS_ASSERT_EQUALS(state.phase,1U);TS_ASSERT_EQUALS(motion.kind,0U);
		state.flags=0x100;TS_ASSERT(advanceCupboard(state,1,false,0,5,105,motion));TS_ASSERT_EQUALS(state.phase,2U);
		TS_ASSERT(advanceCupboard(state,1,false,0,5,105,motion));TS_ASSERT_EQUALS(state.phase,3U);TS_ASSERT_EQUALS(state.bodyFlags,0x48U);
		TS_ASSERT_EQUALS(motion.kind,2U);TS_ASSERT_EQUALS(motion.primary,5U);TS_ASSERT_EQUALS(motion.secondary,105U);TS_ASSERT_EQUALS(motion.flags,17U);
		for(uint i=0;i<60;++i)TS_ASSERT(advanceCupboard(state,1,false,0,5,105,motion));
		TS_ASSERT_EQUALS(state.primary,8U);TS_ASSERT_EQUALS(state.clocks[0],60);TS_ASSERT_EQUALS(state.weight,255U);
		TS_ASSERT(advanceCupboard(state,.5f,false,0,5,105,motion));TS_ASSERT_EQUALS(state.primary,1U);TS_ASSERT_EQUALS(state.substate,1U);
		TS_ASSERT_EQUALS(state.phase,0U);TS_ASSERT_EQUALS(state.commonFlags,7U);TS_ASSERT_EQUALS(state.bodyFlags,0x40U);TS_ASSERT_EQUALS(state.flags,0x80000100U);
	}
	void testOriginalBlendIsPerCallWhileClockUsesSuppliedUnitsAndCanBeMasked() {
		using namespace Reevengi::HD;CupboardState state;CupboardMotionRequest motion;state.phase=3;state.blend=247;
		TS_ASSERT(advanceCupboard(state,.5f,false,0,5,105,motion));TS_ASSERT_EQUALS(state.blend,253);TS_ASSERT_EQUALS(state.weight,253U);TS_ASSERT_EQUALS(state.clocks[0],.5f);
		TS_ASSERT(advanceCupboard(state,3,false,0,5,105,motion));TS_ASSERT_EQUALS(state.blend,255);TS_ASSERT_EQUALS(state.clocks[0],3.5f);
		state.flags=0x1000;state.blend=7;state.weight=19;
		TS_ASSERT(advanceCupboard(state,2,false,0,5,105,motion));TS_ASSERT_EQUALS(state.blend,7);TS_ASSERT_EQUALS(state.weight,19U);TS_ASSERT_EQUALS(state.clocks[0],5.5f);
		state.phase=2;TS_ASSERT(advanceCupboard(state,1,true,0,7,107,motion));TS_ASSERT_EQUALS(motion.primary,2U);TS_ASSERT_EQUALS(motion.secondary,102U);
	}
	void testNoticedBranchHasPriorityOverReleaseAndInvalidInputPreservesOutputs() {
		using namespace Reevengi::HD;CupboardState state;state.phase=1;state.flags=0x80000100U;state.commonFlags=0x80000011U;
		state.clocks[1]=7;state.clocks[2]=9;state.clocks[3]=11;CupboardMotionRequest motion;
		TS_ASSERT(advanceCupboard(state,1,false,0,5,105,motion));TS_ASSERT_EQUALS(state.primary,1U);TS_ASSERT_EQUALS(state.substate,11U);
		TS_ASSERT_EQUALS(state.clocks[0],2);for(uint i=1;i<4;++i)TS_ASSERT_EQUALS(state.clocks[i],0);
		TS_ASSERT_EQUALS(state.commonFlags,17U);motion.kind=99;
		TS_ASSERT(!advanceCupboard(state,1,false,0,5,105,motion));TS_ASSERT_EQUALS(motion.kind,99U);TS_ASSERT_EQUALS(state.primary,1U);
		state=CupboardState();TS_ASSERT(!advanceCupboard(state,-1,false,0,5,105,motion));TS_ASSERT_EQUALS(state.phase,0U);TS_ASSERT_EQUALS(motion.kind,99U);
	}
	void testOneSidedEntryKeepsAuthoredHeightOutsideFloorAndBlocksInteriorExit() {
		using namespace Reevengi::HD;SceneMesh mesh;
		for(const Math::Vector3d &v:{Math::Vector3d(0,-100,100),Math::Vector3d(0,300,100),Math::Vector3d(0,-100,-100),Math::Vector3d(0,300,-100)})mesh.vertices.push_back(v);
		for(uint half=0;half<2;++half){SceneTriangle face;face.vertex[0]=half ? 1 : 0;face.vertex[1]=half ? 3 : 1;face.vertex[2]=2;face.surfaceNormal=Math::Vector3d(-1,0,0);face.collisionFlags=0x40008100;mesh.triangles.push_back(face);}
		Math::Vector3d result(99,98,97);
		TS_ASSERT(cupboardEntryMove(mesh,Math::Vector3d(85,-1,0),Math::Vector3d(-10,0,0),20,result));TS_ASSERT_EQUALS(result,Math::Vector3d(75,-1,0));
		TS_ASSERT(cupboardEntryMove(mesh,Math::Vector3d(85,-1,0),Math::Vector3d(-150,0,0),20,result));TS_ASSERT_EQUALS(result,Math::Vector3d(-65,-1,0));
		const Math::Vector3d previous=result;TS_ASSERT(!cupboardEntryMove(mesh,Math::Vector3d(-65,-1,0),Math::Vector3d(150,0,0),20,result));TS_ASSERT_EQUALS(result,previous);
	}
};
