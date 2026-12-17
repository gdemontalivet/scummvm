#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/dog.h"
#include "engines/reevengi/hd/enemy.h"

class HDDogTestSuite : public CxxTest::TestSuite {
public:
	void testCourtyardVariantHasItsOriginalModelSpeedHealthAndNoCollarPart(){
		using namespace Reevengi::HD;
		for(uint difficulty=0;difficulty<4;++difficulty){
			EnemyActor actors[2];CampaignRandom random[2];
			for(uint type=0;type<2;++type){
				EnemySpawn spawn;spawn.type=type;spawn.setting=1;DogPresentation p;
				TS_ASSERT(dogPresentation(9,spawn,p));TS_ASSERT_EQUALS(p.model,type?"em002":"em00");TS_ASSERT_EQUALS(p.groups.size(),2U);
				EnemyModel model;model.name=p.model;model.motions.resize(1);model.motions[0].frames=2;random[type].seed(0x300);
				TS_ASSERT(initializeDog(spawn,model,actors[type],random[type],difficulty));
			}
			TS_ASSERT_EQUALS(actors[1].health,actors[0].health*120/100);
			TS_ASSERT_DELTA(actors[0].dog.playback-actors[1].dog.playback,.05f,.000001f);
			TS_ASSERT_SAME_DATA(random[0].words,random[1].words,sizeof(random[0].words));
		}
	}
	void testSpecialDogInitializationForcesItsVariantAndUsesAnimationSpeed() {
		using namespace Reevengi::HD;
		for (uint setting:{6U,7U}) for (uint type:{0U,1U,2U}) {
			EnemySpawn spawn; spawn.type=type; spawn.setting=setting; DogPresentation dog;
			TS_ASSERT(dogPresentation(9,spawn,dog)); TS_ASSERT_EQUALS(dog.archive,"em002"); TS_ASSERT_EQUALS(dog.model,"em002");
			TS_ASSERT_EQUALS(dog.groups.size(),3U); if (dog.groups.size()==3) { TS_ASSERT_EQUALS(dog.groups[0],0U); TS_ASSERT_EQUALS(dog.groups[1],1U); TS_ASSERT_EQUALS(dog.groups[2],3U); }
			TS_ASSERT_EQUALS(dog.initialMotion,3U); TS_ASSERT_EQUALS(dog.initialController,5U);
			TS_ASSERT_DELTA(dog.playbackSpeed,1.05f,0.000001f); TS_ASSERT_DELTA(dog.maximumTurnRate,0.1151917353f,0.000001f);
			TS_ASSERT_EQUALS(dog.healthLow,900U); TS_ASSERT_EQUALS(dog.healthHigh,1300U); TS_ASSERT_EQUALS(dog.healthExponent,2);
		}
		EnemySpawn spawn; spawn.setting=6; DogPresentation retained; retained.model="retained";
		TS_ASSERT(!dogPresentation(20,spawn,retained)); TS_ASSERT_EQUALS(retained.model,"retained");
		spawn.setting=5; TS_ASSERT(!dogPresentation(9,spawn,retained)); TS_ASSERT_EQUALS(retained.model,"retained");
	}
	void testSteeringMatchesTheOriginalFunctionOracleIncludingNegativeRoundingAndPi() {
		using namespace Reevengi::HD;
		// Original 0x57d7c0 emulated locally; only Euler angle accessors
		// are stubbed. These numeric facts include source branch asymmetries.
		const float cases[][8]={
			{0.0f,0.0f,1.0f,0.02f,0.1f,1.0f,0.009999999776f,0.01999999955f},
			{0.0f,0.0f,-1.0f,0.02f,0.1f,1.0f,-0.01000022888f,-0.01999998093f},
			{0.0f,0.09f,0.03f,0.02f,0.1f,1.0f,0.02999999933f,0.0f},
			{0.0f,-0.09f,-0.03f,0.02f,0.1f,1.0f,-0.03000020981f,0.0f},
			{0.0f,-0.05f,0.25f,0.02f,0.1f,1.0f,-0.03999996185f,-0.03000020981f},
			{0.0f,0.05f,-0.25f,0.02f,0.1f,1.0f,0.03999999911f,0.03000000119f},
			{0.0f,0.05f,0.2f,0.02f,0.1f,3.0f,0.2250000089f,0.1000000015f},
			{3.13f,0.1f,0.05f,0.02f,0.1f,1.0f,-3.103185415f,0.0f},
			{-3.13f,-0.1f,-0.05f,0.02f,0.1f,1.0f,3.103185177f,0.0f},
			{1.0f,0.1f,0.01f,0.02f,0.1f,1.0f,1.00999999f,0.0f},
			{1.0f,-0.1f,-0.01f,0.02f,0.1f,1.0f,0.9900000095f,0.0f},
			{0.0f,0.1f,0.25f,0.02f,0.1f,1.0f,0.1000000015f,0.1000000015f},
			{0.0f,-0.1f,-0.25f,0.02f,0.1f,1.0f,-0.09000015259f,-0.07999992371f},
			{0.0f,0.09f,0.0f,0.02f,0.1f,1.0f,0.0f,0.0f},
			{0.0f,0.0f,3.141592741f,0.02f,0.1f,1.0f,0.009999999776f,0.01999999955f},
			{0.0f,0.0f,-3.141592741f,0.02f,0.1f,1.0f,0.009999999776f,0.01999999955f},
		};
		for (const auto &row:cases) {
			DogTurnState state; state.yaw=row[0]; state.rate=row[1];
			TS_ASSERT(turnDog(state,row[2],row[3],row[4],row[5]));
			TS_ASSERT_DELTA(state.yaw,row[6],0.000001f); TS_ASSERT_DELTA(state.rate,row[7],0.000001f);
		}
	}
	void testInvalidOrPausedSteeringPreservesBothFields() {
		using namespace Reevengi::HD;
		for (uint mode=0;mode<6;++mode) {
			DogTurnState state; state.yaw=0.5f; state.rate=-0.03f;
			TS_ASSERT(!turnDog(state,mode==0 ? INFINITY : 1,mode==1 ? 0 : 0.02f,mode==2 ? -1 : 0.1f,mode==3 ? 0 : mode==4 ? 4 : mode==5 ? NAN : 1));
			TS_ASSERT_EQUALS(state.yaw,0.5f); TS_ASSERT_EQUALS(state.rate,-0.03f);
		}
	}
	void testWalkTurnClipAndByteWeightMatchTheOriginalFunctionOracle() {
		using namespace Reevengi::HD; uint clip=99,weight=99;
		// Original 0x57de60, with motion 3 and its matching turn channel.
		const float cases[][4]={
			{0.0f,0.1f,6.0f,0.0f},
			{0.025f,0.1f,6.0f,63.0f},
			{-0.09f,0.1f,5.0f,229.0f},
			{-0.2f,0.1f,5.0f,255.0f},
			{0.0999999f,0.1f,6.0f,254.0f},
			{0.1f,0.1f,6.0f,255.0f},
			{0.02f,0.1151917353f,6.0f,44.0f},
			{-0.03f,0.1151917353f,5.0f,66.0f},
		};
		for (const auto &row:cases) {
			TS_ASSERT(dogWalkBlend(row[0],row[1],clip,weight));
			TS_ASSERT_EQUALS(clip,uint(row[2])); TS_ASSERT_EQUALS(weight,uint(row[3]));
		}
		TS_ASSERT(!dogWalkBlend(0,0,clip,weight)); TS_ASSERT_EQUALS(clip,5U); TS_ASSERT_EQUALS(weight,66U);
	}
};
