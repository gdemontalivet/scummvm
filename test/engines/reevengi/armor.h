#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/armor.h"
#include <limits>
class HDArmorTestSuite : public CxxTest::TestSuite {
public:
	void testOriginalFactoryIdentitiesSlotsAndAbsoluteRoomPositions() {
		using namespace Reevengi::HD;
		const uint models[]={144,155,145,145,146,155}, slots[]={3,4,1,2,6,7};
		ArmorObjectProfile p;
		for (uint i=0;i<6;++i) { TS_ASSERT(armorObjectProfile(i,p)); TS_ASSERT_EQUALS(p.model,models[i]); TS_ASSERT_EQUALS(p.slot,slots[i]); }
		TS_ASSERT_EQUALS(p.position.y(),0); TS_ASSERT_EQUALS(p.position.z(),-572.25f);
		TS_ASSERT(armorObjectProfile(2,p)); TS_ASSERT_EQUALS(p.yaw,-float(M_PI));
		TS_ASSERT(!armorObjectProfile(6,p)); TS_ASSERT_EQUALS(p.slot,1U);
	}
	void testSourceCrossingWindowUsesPreviousPositionAndStrictEdges() {
		using namespace Reevengi::HD; bool hit=true;
		const float x=251.6800079f;
		TS_ASSERT(armorPathEnd(Math::Vector3d(x-3,0,0),Math::Vector3d(x+3,0,0),0,0,hit)); TS_ASSERT(hit);
		TS_ASSERT(armorPathEnd(Math::Vector3d(x-2,0,0),Math::Vector3d(x-2,0,0),0,0,hit)); TS_ASSERT(!hit);
		TS_ASSERT(armorPathEnd(Math::Vector3d(x+2,0,0),Math::Vector3d(x-3,0,0),0,0,hit)); TS_ASSERT(hit);
		TS_ASSERT(armorPathEnd(Math::Vector3d(x,0,0),Math::Vector3d(x,0,0),0,0,hit)); TS_ASSERT(hit);
		TS_ASSERT(!armorPathEnd(Math::Vector3d(),Math::Vector3d(),4,0,hit)); TS_ASSERT(hit);
	}
	void testBarriersRetainOriginalOvershootThenClampAndContextSignals() {
		using namespace Reevengi::HD; ArmorBarriers p; uint signals=99;
		p.left=378; p.right=228; p.gate=16;
		TS_ASSERT(advanceArmorBarriers(p,false,3,signals));
		TS_ASSERT_EQUALS(p.left,375); TS_ASSERT_EQUALS(p.right,231); TS_ASSERT_EQUALS(p.gate,4); TS_ASSERT_EQUALS(signals,0U);
		TS_ASSERT(advanceArmorBarriers(p,false,3,signals));
		TS_ASSERT_EQUALS(p.left,377); TS_ASSERT_EQUALS(p.right,228.8000031f); TS_ASSERT_EQUALS(p.gate,15);
		TS_ASSERT_EQUALS(signals,(1U<<7)|(1U<<8)|(1U<<11));
		uint accumulated=0;
		for (uint i=0;i<150 && accumulated!=((1U<<7)|(1U<<8)|(1U<<11));++i) { TS_ASSERT(advanceArmorBarriers(p,true,1,signals)); accumulated|=signals; }
		TS_ASSERT_EQUALS(accumulated,(1U<<7)|(1U<<8)|(1U<<11));
		TS_ASSERT_EQUALS(p.left,497.6000061f); TS_ASSERT_EQUALS(p.right,102.3499985f); TS_ASSERT(p.gate>=445.3000183f && p.gate<=449.3000183f);
	}
	void testPedestalLowersAndRaisesWithoutEarlyCompletion() {
		using namespace Reevengi::HD; ArmorBarriers p; bool done=true;
		for (uint i=0;i<30;++i) { TS_ASSERT(advanceArmorPedestal(p,false,3,done)); TS_ASSERT(!done); }
		TS_ASSERT_EQUALS(p.pedestal,400); TS_ASSERT(advanceArmorPedestal(p,false,3,done)); TS_ASSERT(done);
		for (uint i=0;i<30;++i) { TS_ASSERT(advanceArmorPedestal(p,true,3,done)); TS_ASSERT(!done); }
		TS_ASSERT_EQUALS(p.pedestal,445); TS_ASSERT(advanceArmorPedestal(p,true,0,done)); TS_ASSERT(done);
	}
	void testMalformedInputPreservesBothStateAndOutput() {
		using namespace Reevengi::HD; ArmorBarriers p; uint flags=77; bool done=true;
		TS_ASSERT(!advanceArmorBarriers(p,true,std::numeric_limits<float>::quiet_NaN(),flags));
		TS_ASSERT_EQUALS(flags,77U); TS_ASSERT_EQUALS(p.left,497.66900634765625f);
		TS_ASSERT(!advanceArmorPedestal(p,false,-1,done)); TS_ASSERT(done); TS_ASSERT_EQUALS(p.pedestal,445);
		bool hit=false; TS_ASSERT(!armorPathEnd(Math::Vector3d(std::numeric_limits<float>::infinity(),0,0),Math::Vector3d(),0,0,hit)); TS_ASSERT(!hit);
	}

	void testSourcePathTraversesAllCornersAndReversesFromEachSegment() {
		using namespace Reevengi::HD;
		for (uint stop:{10U,40U,95U,150U,240U,440U}) {
			ArmorPath path; bool done=false;
			for (uint i=0;i<stop;++i) TS_ASSERT(advanceArmorPath(path,false,false,1,done));
			TS_ASSERT_EQUALS(path.position.y(),400);
			for (uint i=0;i<2000 && !done;++i) TS_ASSERT(advanceArmorPath(path,true,false,1,done));
			TS_ASSERT(done); TS_ASSERT_EQUALS(path.turns,0U);
			TS_ASSERT_DELTA(path.position.x(),-14.6179991,0.0001); TS_ASSERT_DELTA(path.position.z(),-560.401001,0.0001);
		}
		ArmorPath path; bool done=false;
		for (uint i=0;i<2000 && !done;++i) {
			const bool arrived=path.turns==30 && path.position.z()>=-159;
			TS_ASSERT(advanceArmorPath(path,false,arrived,1,done));
		}
		TS_ASSERT(done); TS_ASSERT_EQUALS(path.turns,30U); TS_ASSERT(path.position.z()>=-159 && path.position.z()<-150);
	}
	void testOrbitalTurnPreservesRadiusHeightAndNormalizesYaw() {
		using namespace Reevengi::HD; ArmorPath p; p.position=Math::Vector3d(-11.0180006f,400,-657.8009644f); p.yaw=3.14f;
		const Math::Vector3d center(33.19500351f,400,-657.0720215f); const float radius=(p.position-center).length();
		for (uint i=0;i<45;++i) TS_ASSERT(turnArmorPath(p,3,-2,1));
		TS_ASSERT_DELTA((p.position-center).length(),radius,0.001); TS_ASSERT_EQUALS(p.position.y(),400);
		TS_ASSERT(p.yaw>=-float(M_PI) && p.yaw<=float(M_PI));
		const ArmorPath before=p; TS_ASSERT(!turnArmorPath(p,9,-2,1)); TS_ASSERT_EQUALS(p.position,before.position);
	}
	void testFullBagAndUnavailableKeyDoNotActivateTrapOrChangeFlags() {
		using namespace Reevengi::HD; ProgressState p; p.startChris(); while (p.inventory.add(34)) {}
		ArmorTrap trap; const CampaignFlags flags=p.campaign;
		TS_ASSERT(!takeArmorKey(p,trap)); TS_ASSERT_EQUALS(trap.phase,ArmorTrap::kIdle);
		TS_ASSERT(!memcmp(flags.words,p.campaign.words,sizeof(flags.words)));
		p.inventory.remove(1); TS_ASSERT(takeArmorKey(p,trap)); TS_ASSERT_EQUALS(p.inventory.count(46),1U);
		for (const InventorySlot &slot:p.inventory.slots) if (slot.item==46) TS_ASSERT_EQUALS(slot.uses,7);
		TS_ASSERT(p.campaign.get(3,341)); TS_ASSERT(!takeArmorKey(p,trap)); TS_ASSERT_EQUALS(p.inventory.count(46),1U);
	}
	void testImitationAndRealKeyReturnAreAtomicAndRetainDifferentSourceFlags() {
		using namespace Reevengi::HD;
		for (uint item:{29U,46U}) {
			ProgressState p; p.startChris(); p.inventory.add(29); ArmorTrap trap;
			TS_ASSERT(takeArmorKey(p,trap)); uint slot=0;
			for (uint i=0;i<p.inventory.capacity;++i) if (p.inventory.slots[i].item==item) slot=i;
			TS_ASSERT(!returnArmorKey(p,trap,slot)); trap.phase=ArmorTrap::kHunt; trap.cutoff=true;
			TS_ASSERT(!returnArmorKey(p,trap,slot)); trap.cutoff=false;
			TS_ASSERT(returnArmorKey(p,trap,slot)); TS_ASSERT_EQUALS(trap.phase,ArmorTrap::kWithdraw);
			TS_ASSERT_EQUALS(p.inventory.count(item),0U); TS_ASSERT_EQUALS(p.campaign.get(3,341),item==29);
			TS_ASSERT_EQUALS(p.campaign.get(1,163),item==29); TS_ASSERT(!p.campaign.get(3,357));
			TS_ASSERT(!returnArmorKey(p,trap,slot));
		}
	}
	void testMalformedPathDoesNotPublishPartialMovementOrOutput() {
		using namespace Reevengi::HD; ArmorPath path; path.turns=4; bool done=true;
		TS_ASSERT(!advanceArmorPath(path,false,false,1,done)); TS_ASSERT(done); TS_ASSERT_EQUALS(path.turns,4U);
		path=ArmorPath(); const ArmorPath before=path;
		TS_ASSERT(!advanceArmorPath(path,false,false,-1,done)); TS_ASSERT_EQUALS(path.position,before.position);
	}
};
