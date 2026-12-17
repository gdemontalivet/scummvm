#include <cxxtest/TestSuite.h>
#include "common/crc.h"
#include "common/endian.h"
#include "engines/reevengi/hd/gameplay.h"
class HDAmmunitionTestSuite : public CxxTest::TestSuite {
public:
	void testCollectedHandgunIsOneObjectWithFifteenRoundsAndAnEmptyGunRemainsOwned() {
		using namespace Reevengi::HD; ProgressState state; state.startChris();
		TS_ASSERT(state.collectPickup(3,15,18)); TS_ASSERT_EQUALS(state.inventory.count(3),1U); TS_ASSERT_EQUALS(state.handgunRounds(),15U);
		TS_ASSERT(!state.collectPickup(3,15,18)); TS_ASSERT(state.equipWeapon(3));
		for (uint i=0;i<15;++i) TS_ASSERT(state.fireHandgun());
		TS_ASSERT_EQUALS(state.handgunRounds(),0U); TS_ASSERT_EQUALS(state.inventory.count(3),1U); TS_ASSERT(state.inventory.valid());
		TS_ASSERT(!state.fireHandgun()); TS_ASSERT(state.equipWeapon(2)); TS_ASSERT(!state.fireHandgun());
	}
	void testReloadConservesRoundsAcrossStacksAndRefusesFullOrAbsentAmmunition() {
		using namespace Reevengi::HD; ProgressState state; state.startChris(); TS_ASSERT(state.inventory.addHandgun(4));
		TS_ASSERT(state.inventory.add(17,7,7)); TS_ASSERT(state.inventory.add(17,8,8)); TS_ASSERT(state.equipWeapon(3));
		TS_ASSERT(state.reloadHandgun()); TS_ASSERT_EQUALS(state.handgunRounds(),15U); TS_ASSERT_EQUALS(state.inventory.count(17),4U);
		TS_ASSERT(!state.reloadHandgun()); TS_ASSERT(state.fireHandgun()); TS_ASSERT(state.reloadHandgun());
		TS_ASSERT_EQUALS(state.handgunRounds(),15U); TS_ASSERT_EQUALS(state.inventory.count(17),3U);
		state.inventory.slots[1].ammunition=0; state.inventory.slots[2]=InventorySlot(); state.inventory.slots[3]=InventorySlot();
		TS_ASSERT(!state.reloadHandgun()); TS_ASSERT_EQUALS(state.handgunRounds(),0U);
	}
	void testLoadedRoundsMoveWithTheWeaponThroughStorageAndVersionNineSaves() {
		using namespace Reevengi::HD; ProgressState state; state.startChris(); TS_ASSERT(state.inventory.addHandgun(11)); TS_ASSERT(state.equipWeapon(3));
		TS_ASSERT(state.storeItem(1)); TS_ASSERT_EQUALS(state.equippedWeapon,0U); TS_ASSERT_EQUALS(state.itemBox.slots[0].ammunition,11U);
		Common::Array<byte> data; Common::String error; TS_ASSERT(encodeProgress(state,data,error));
		TS_ASSERT_EQUALS(data.size(),uint(kProgressSaveSize)); TS_ASSERT_EQUALS(READ_LE_UINT16(data.data()+4),uint(kProgressSaveVersion));
		ProgressState restored; TS_ASSERT(decodeProgress(data,restored,error)); TS_ASSERT_EQUALS(restored.itemBox.slots[0].ammunition,11U);
		TS_ASSERT(restored.retrieveItem(0)); TS_ASSERT_EQUALS(restored.handgunRounds(),11U); TS_ASSERT(restored.equipWeapon(3));
		TS_ASSERT(encodeProgress(restored,data,error)); ProgressState loaded; TS_ASSERT(decodeProgress(data,loaded,error)); TS_ASSERT_EQUALS(loaded.handgunRounds(),11U);
	}
	void testLegacySaveDoesNotInventAmmunitionAndInvalidRoundMetadataIsTransactional() {
		using namespace Reevengi::HD; ProgressState state; state.startChris(); TS_ASSERT(state.inventory.addHandgun(10));
		Common::Array<byte> data; Common::String error; TS_ASSERT(encodeProgress(state,data,error)); const auto valid=data; const Common::CRC32 crc;
		for (uint value:{16U,65535U}) {
			data=valid; WRITE_LE_UINT16(data.data()+2058,value); WRITE_LE_UINT32(data.data()+data.size()-4,crc.crcFast(data.data(),data.size()-4));
			ProgressState live=state; TS_ASSERT(!decodeProgress(data,live,error)); TS_ASSERT_EQUALS(live.handgunRounds(),10U);
		}
		data=valid; data.resize(2060); WRITE_LE_UINT16(data.data()+4,8); WRITE_LE_UINT16(data.data()+6,2060); WRITE_LE_UINT32(data.data()+2056,crc.crcFast(data.data(),2056));
		ProgressState legacy; TS_ASSERT(decodeProgress(data,legacy,error)); TS_ASSERT_EQUALS(legacy.inventory.count(3),1U); TS_ASSERT_EQUALS(legacy.handgunRounds(),0U);
		state.inventory.slots[0].ammunition=1; TS_ASSERT(!state.inventory.valid()); TS_ASSERT(!encodeProgress(state,data,error));
	}
};
