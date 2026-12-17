/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/dog.h"
#include "engines/reevengi/hd/enemy.h"

class HDDogCharacterTestSuite : public CxxTest::TestSuite {
	Reevengi::HD::EnemyModel model() {
		Reevengi::HD::EnemyModel result;
		result.name="em002";
		result.motions.resize(61);
		for (auto &clip:result.motions) clip.frames=20;
		return result;
	}
	Reevengi::HD::EnemyActor dog() {
		Reevengi::HD::EnemyActor result;
		result.dog.active=true;
		result.dog.type=2;
		result.health=result.maxHealth=1300;
		return result;
	}
public:
 void testMagnumUsesThirteenHundredDamageAndStrongKnockdownAtEitherRange(){
  using namespace Reevengi::HD;const auto source=model();
  for(uint character=0;character<2;++character)for(float distance:{50.f,600.f}){
   auto actor=dog();actor.health=actor.maxHealth=2000;CampaignRandom rng,expected=rng;
   TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,distance),true,rng,false,false,character,true));TS_ASSERT_EQUALS(actor.health,700U);TS_ASSERT_EQUALS(actor.combatPhase,1U);TS_ASSERT_EQUALS(actor.motion,16U);expected.next();TS_ASSERT_SAME_DATA(rng.words,expected.words,sizeof(rng.words));
  }
 }
	void testChrisAndJillKnifePowerRetainsTheSameHealthRandomRequest() {
		using namespace Reevengi::HD;
		const auto source=model();
		for (uint character=0;character<2;++character) {
			auto actor=dog(); CampaignRandom random,expected=random;
			TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,50),false,random,false,false,character));
			TS_ASSERT_EQUALS(actor.health,character ? 1192U : 1120U);
			expected.next();
			TS_ASSERT_SAME_DATA(random.words,expected.words,sizeof(random.words));
		}
	}
	void testHandgunPowerDoesNotChangeWithCharacter() {
		using namespace Reevengi::HD;
		const auto source=model();
		for (uint character=0;character<2;++character) {
			auto actor=dog(); CampaignRandom random;
			TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,50),true,random,false,false,character));
			TS_ASSERT_EQUALS(actor.health,1100U);
		}
	}
	void testShotgunCharacterRangesKeepTheOriginalStrictEndpoints() {
		using namespace Reevengi::HD;
		const auto source=model();
		// Original57c360 data: head bonus ends at200/350, half power
		// begins beyond500/750. These are accepted damage packets, not
		// a claim that every moving head is inside the weapon volume.
		const uint cases[][5]={
			{199,750,750,1,1}, {200,550,750,0,1}, {201,550,750,0,1},
			{349,550,750,0,1}, {350,550,550,0,0}, {351,550,550,0,0},
			{500,550,550,0,0}, {501,275,550,0,0},
			{750,275,550,0,0}, {751,275,275,0,0}
		};
		for (const auto &row:cases) for (uint character=0;character<2;++character) {
			auto actor=dog(); CampaignRandom random,expected=random;
			TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,row[0]),true,random,true,true,character));
			TS_ASSERT_EQUALS(actor.health,1300U-row[1+character]);
			TS_ASSERT_EQUALS(actor.combatPhase==1,row[3+character]!=0);
			expected.next();
			TS_ASSERT_SAME_DATA(random.words,expected.words,sizeof(random.words));
		}
	}
	void testJillWiderHeadRangeStillRequiresActualHeadContact() {
		using namespace Reevengi::HD;
		const auto source=model();
		for (uint character=0;character<2;++character) {
			auto actor=dog(); CampaignRandom random;
			TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,300),true,random,true,false,character));
			TS_ASSERT_EQUALS(actor.health,750U);
			TS_ASSERT_EQUALS(actor.combatPhase,0U); // Collar low-strength far reaction is suppressed.
		}
	}
	void testInvalidCharacterDoesNotSpendAHitOrRandomWord() {
		using namespace Reevengi::HD;
		const auto source=model();auto actor=dog();CampaignRandom random,before=random;
		actor.frame=7; actor.dog.step=3;
		TS_ASSERT(!applyDogWeapon(actor,source,Math::Vector3d(0,0,50),false,random,false,false,2));
		TS_ASSERT_EQUALS(actor.health,1300U);TS_ASSERT_EQUALS(actor.frame,7.f);TS_ASSERT_EQUALS(actor.dog.step,3U);
		TS_ASSERT_SAME_DATA(random.words,before.words,sizeof(random.words));
	}
};
