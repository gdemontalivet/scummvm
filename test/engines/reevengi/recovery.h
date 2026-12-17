#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/combat.h"
class HDRecoveryTestSuite : public CxxTest::TestSuite {
public:
	void testOriginalHerbPercentagesCriticalBoostAndOneWordPerUse() {
		using namespace Reevengi::HD;
		for (uint item:{34U,37U,41U,42U}) for (uint health:{100U,349U,350U,700U,1050U,1399U,1400U}) for (uint seed:{1U,2U,3U,4U}) {
			ProgressState state; state.startChris(); state.health=health; TS_ASSERT(state.inventory.add(item));
			CampaignRandom random; random.seed(seed); auto expected=random; const bool odd=(expected.next()&1)!=0;
			const bool two=item==37 || item==42;
			const float fraction=two ? (health<350 && odd ? 0.8f : 0.6f) : (health<350 && odd ? 0.4f : 0.25f);
			const uint result=MIN(1400U,uint(float(health)+1400.0f*fraction));
			TS_ASSERT(useRecoveryItem(state,1,random)); TS_ASSERT_EQUALS(state.health,result); TS_ASSERT_EQUALS(state.inventory.count(item),0U);
			for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],expected.words[w]);
		}
	}
	void testFullRecoveryItemsClampAndBlueOnlyDoesNotChangeUnpoisonedHealth() {
		using namespace Reevengi::HD;
		for (uint item:{33U,38U,39U,40U,36U}) {
			ProgressState state; state.startChris(); state.health=211; TS_ASSERT(state.inventory.add(item));
			CampaignRandom random; TS_ASSERT(useRecoveryItem(state,1,random)); TS_ASSERT_EQUALS(state.health,item==36 ? 211U : 1400U);
			TS_ASSERT_EQUALS(state.inventory.count(item),0U); TS_ASSERT_EQUALS(state.inventory.count(2),1U);
		}
	}
	void testRedHerbAndSerumRefuseWithoutConsumptionButRetainSourceRngAdvance() {
		using namespace Reevengi::HD;
		for (uint item:{35U,78U}) {
			ProgressState state; state.startChris(); state.health=400; TS_ASSERT(state.inventory.add(item));
			CampaignRandom random,expected; expected.next(); TS_ASSERT(!useRecoveryItem(state,1,random));
			TS_ASSERT_EQUALS(state.health,400U); TS_ASSERT_EQUALS(state.inventory.count(item),1U);
			for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],expected.words[w]);
		}
	}
	void testInvalidStateOrOwnershipNeverConsumesItemsOrRandomness() {
		using namespace Reevengi::HD;
		for (uint fault=0;fault<7;++fault) {
			ProgressState state; state.startChris(); state.health=500; state.inventory.add(34);
			uint slot=1;
			if (fault==0) state.health=0;
			if (fault==1) state.maxHealth=0;
			if (fault==2) state.health=1401;
			if (fault==3) slot=8;
			if (fault==4) state.inventory.slots[1].quantity=2;
			if (fault==5) state.inventory.slots[1].uses=2;
			if (fault==6) state.inventory.slots[1].ammunition=1;
			const uint health=state.health; CampaignRandom random,before;
			TS_ASSERT(!useRecoveryItem(state,slot,random)); TS_ASSERT_EQUALS(state.health,health); TS_ASSERT_EQUALS(state.inventory.slots[1].item,34U);
			for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],before.words[w]);
		}
	}
};
