#include <cxxtest/TestSuite.h>
#include "common/crc.h"
#include "common/endian.h"
#include "engines/reevengi/hd/combat.h"
#include "engines/reevengi/hd/opening.h"
class HDPoisonTestSuite : public CxxTest::TestSuite {
public:
	void testAcceptedHitApplicationPreservesClockAndSpecialPoisonIsOneShot() {
		using namespace Reevengi::HD;
		for (uint seed=1;seed<20;++seed) {
			ProgressState state; state.startChris(); state.poisonClock=7.25f; CampaignRandom random; random.seed(seed); auto expected=random;
			const bool applied=(expected.next()&1)!=0; TS_ASSERT_EQUALS(tryOrdinaryPoison(state,random),applied);
			TS_ASSERT_EQUALS(state.poisonFlags,applied ? 1U : 0U); TS_ASSERT_EQUALS(state.poisonClock,7.25f);
			for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],expected.words[w]);
			if (applied) { TS_ASSERT(!tryOrdinaryPoison(state,random)); for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],expected.words[w]); }
		}
		ProgressState special; special.startChris(); special.poisonFlags=1; special.poisonClock=11;
		TS_ASSERT(applySpecialPoison(special)); TS_ASSERT_EQUALS(special.poisonFlags,5U); TS_ASSERT(special.campaign.get(1,48)); TS_ASSERT_EQUALS(special.poisonClock,11);
		special.poisonFlags=0; TS_ASSERT(!applySpecialPoison(special)); TS_ASSERT_EQUALS(special.poisonFlags,0U);
	}
	void testDrainUsesNineteenUnitsOneWordAndNeverKillsAtOneHp() {
		using namespace Reevengi::HD; ProgressState state; state.health=10; state.poisonFlags=1; state.poisonClock=18;
		CampaignRandom random,before=random; bool damaged=true;
		TS_ASSERT(advancePoison(state,0.5f,false,random,damaged)); TS_ASSERT(!damaged); TS_ASSERT_EQUALS(state.health,10U); TS_ASSERT_EQUALS(state.poisonClock,18.5f);
		TS_ASSERT(advancePoison(state,0.5f,false,random,damaged)); TS_ASSERT(damaged); TS_ASSERT_EQUALS(state.health,9U); TS_ASSERT_EQUALS(state.poisonClock,0);
		before.next(); for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],before.words[w]);
		state.health=1; state.poisonClock=18; state.poisonFlags=5;
		TS_ASSERT(advancePoison(state,100,false,random,damaged)); TS_ASSERT(!damaged); TS_ASSERT_EQUALS(state.health,1U); TS_ASSERT_EQUALS(state.poisonClock,118);
		for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],before.words[w]);
		state.poisonFlags=0; TS_ASSERT(advancePoison(state,1,false,random,damaged)); TS_ASSERT_EQUALS(state.poisonClock,0);
	}
	void testBlockedDamageAccumulatesAndLargeUpdatesDoNotCatchUpWithMultipleHits() {
		using namespace Reevengi::HD; ProgressState state; state.poisonFlags=4; state.health=100;
		CampaignRandom random,before=random; bool damaged=false;
		TS_ASSERT(advancePoison(state,19,true,random,damaged)); TS_ASSERT(!damaged); TS_ASSERT_EQUALS(state.health,100U); TS_ASSERT_EQUALS(state.poisonClock,19);
		for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],before.words[w]);
		TS_ASSERT(advancePoison(state,0,false,random,damaged)); TS_ASSERT(damaged); TS_ASSERT_EQUALS(state.health,99U); TS_ASSERT_EQUALS(state.poisonClock,0);
		TS_ASSERT(advancePoison(state,100,false,random,damaged)); TS_ASSERT(damaged); TS_ASSERT_EQUALS(state.health,98U); TS_ASSERT_EQUALS(state.poisonClock,81);
	}
	void testBlueAndSerumCureDifferentFlagsWhileOtherHealingRetainsPoison() {
		using namespace Reevengi::HD;
		for (uint flags:{0U,1U,4U,5U}) for (uint item:{33U,34U,35U,36U,37U,38U,39U,40U,41U,42U,78U}) {
			ProgressState state; state.startChris(); state.health=500; state.poisonFlags=flags; state.poisonClock=8.5f; state.inventory.add(item);
			CampaignRandom random,expected; expected.next(); const bool used=item!=35 && (item!=78 || (flags&4));
			TS_ASSERT_EQUALS(useRecoveryItem(state,1,random),used);
			const uint remaining=item==78 && used ? flags&~4U : (item==36 || item==40 || item==41 || item==42) ? flags&~1U : flags;
			TS_ASSERT_EQUALS(state.poisonFlags,remaining); TS_ASSERT_EQUALS(state.poisonClock,8.5f);
			TS_ASSERT_EQUALS(state.inventory.count(item),used ? 0U : 1U);
			if (item==36 || item==78 || !used) TS_ASSERT_EQUALS(state.health,500U);
			for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],expected.words[w]);
		}
	}
	void testPoisonOverridesLivingHealthButNotDeathOrUnrelatedStatusBits() {
		using namespace Reevengi::HD;
		for (uint flags:{1U,4U,5U}) { TS_ASSERT_EQUALS(healthCondition(1400,1400,flags),kHealthPoison); TS_ASSERT_EQUALS(healthCondition(1,1400,flags),kHealthPoison); TS_ASSERT_EQUALS(healthCondition(0,1400,flags),kHealthDead); }
		TS_ASSERT_EQUALS(healthCondition(1400,1400,2),kHealthFine); TS_ASSERT_EQUALS(Common::String(healthConditionName(kHealthPoison)),"Poison");
	}
	void testVersionTenRetainsFlagsWithFreshActorClockAndLegacyNineInventsNoPoison() {
		using namespace Reevengi::HD; ProgressState state; state.startChris(); state.health=650; state.poisonFlags=5; state.poisonClock=18.75f; state.inventory.addHandgun(8);
		Common::Array<byte> data; Common::String error; TS_ASSERT(encodeProgress(state,data,error)); TS_ASSERT_EQUALS(data.size(),uint(kProgressSaveSize));
		ProgressState restored; TS_ASSERT(decodeProgress(data,restored,error)); TS_ASSERT_EQUALS(restored.poisonFlags,5U); TS_ASSERT_EQUALS(restored.poisonClock,0); TS_ASSERT_EQUALS(restored.handgunRounds(),8U);
		const auto valid=data; const Common::CRC32 crc;
		data.resize(2588); WRITE_LE_UINT16(data.data()+4,9); WRITE_LE_UINT16(data.data()+6,2588); WRITE_LE_UINT32(data.data()+2584,crc.crcFast(data.data(),2584));
		TS_ASSERT(decodeProgress(data,restored,error)); TS_ASSERT_EQUALS(restored.poisonFlags,0U); TS_ASSERT_EQUALS(restored.poisonClock,0); TS_ASSERT_EQUALS(restored.health,650U); TS_ASSERT_EQUALS(restored.handgunRounds(),8U);
		for (uint fault=0;fault<3;++fault) {
			data=valid;
			if (fault==0) WRITE_LE_UINT32(data.data()+2584,2);
			if (fault==1) WRITE_LE_UINT32(data.data()+2584,8);
			if (fault==2) WRITE_LE_UINT32(data.data()+2584,0xffffffff);
			WRITE_LE_UINT32(data.data()+data.size()-4,crc.crcFast(data.data(),data.size()-4));
			TS_ASSERT(!decodeProgress(data,restored,error)); TS_ASSERT_EQUALS(restored.poisonFlags,0U); TS_ASSERT_EQUALS(restored.health,650U);
		}
	}
	void testInvalidPoisonOrDeltaDoesNotPublishStateOrRng() {
		using namespace Reevengi::HD;
		for (uint fault=0;fault<4;++fault) {
			ProgressState state; state.poisonFlags=1; state.poisonClock=18; float units=1;
			if (fault==0) units=-1;
			if (fault==1) state.poisonFlags=2;
			if (fault==2) state.poisonClock=-1;
			if (fault==3) state.health=1401;
			CampaignRandom random,before=random; bool damaged=true; const uint hp=state.health;
			TS_ASSERT(!advancePoison(state,units,false,random,damaged)); TS_ASSERT(damaged); TS_ASSERT_EQUALS(state.health,hp);
			for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],before.words[w]);
		}
	}
};
