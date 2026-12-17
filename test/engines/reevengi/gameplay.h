#include <cxxtest/TestSuite.h>
#include "common/crc.h"
#include "common/endian.h"
#include "engines/reevengi/hd/gameplay.h"

class HDGameplayTestSuite : public CxxTest::TestSuite {
private:
	Common::Array<byte> messages() {
		Common::Array<byte> d; d.resize(41+1+40+1024+8+15); memset(d.data(),0,d.size());
		memcpy(d.data(),"GMD",3); WRITE_LE_UINT32(d.data()+4,0x10302); WRITE_LE_UINT32(d.data()+8,1);
		WRITE_LE_UINT32(d.data()+20,2); WRITE_LE_UINT32(d.data()+24,2); WRITE_LE_UINT32(d.data()+28,8);
		WRITE_LE_UINT32(d.data()+32,15); WRITE_LE_UINT32(d.data()+36,1); d[40]='x';
		WRITE_LE_UINT32(d.data()+42,1); // Labels need not be in text ID order.
		WRITE_LE_UINT32(d.data()+62,0); WRITE_LE_UINT32(d.data()+62+12,4);
		memcpy(d.data()+42+40+1024,"two\0one\0",8);
		memcpy(d.data()+42+40+1024+8,"First.\0Second.\0",15);
		return d;
	}
	void checksum(Common::Array<byte> &d) { const Common::CRC32 crc; WRITE_LE_UINT32(d.data()+d.size()-4,crc.crcFast(d.data(),d.size()-4)); }
public:
 void testControlRoomKeyRequiresDrainAndPreservesItsOriginalSingleUse(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();
  TS_ASSERT(!p.collectPickup(110,1,340));TS_ASSERT(!p.inventory.count(110));TS_ASSERT(!p.campaign.get(3,340));
  p.campaign.set(1,166);TS_ASSERT(!p.collectPickup(110,2,340));TS_ASSERT(!p.collectPickup(110,1,341));
  while(p.inventory.add(6,1,1)){}TS_ASSERT(!p.collectPickup(110,1,340));TS_ASSERT(!p.campaign.get(3,340));
  TS_ASSERT(p.inventory.remove(1));TS_ASSERT(p.collectPickup(110,1,340));TS_ASSERT(!p.collectPickup(110,1,340));
  TS_ASSERT_EQUALS(p.inventory.count(110),1U);TS_ASSERT_EQUALS(p.inventory.slots[1].uses,1);
  Common::Array<byte> bytes;Common::String error;ProgressState restored;TS_ASSERT(encodeProgress(p,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT_EQUALS(restored.inventory.slots[1].uses,1);
 }

 void testResidence001KeyRetainsItsSingleDoorUseAndCollectionOwnership(){
  using namespace Reevengi::HD;ProgressState state;state.startChris();
  TS_ASSERT(!state.collectPickup(49,2,366));TS_ASSERT(!state.collectPickup(49,1,365));TS_ASSERT(!state.collectPickup(49,1,366,2));
  TS_ASSERT(state.collectPickup(49,1,366));TS_ASSERT(!state.collectPickup(49,1,366));
  TS_ASSERT_EQUALS(state.inventory.count(49),1U);TS_ASSERT(state.campaign.get(3,366));
  Common::Array<byte> bytes;Common::String error;ProgressState restored;
  TS_ASSERT(encodeProgress(state,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));
  for(const auto&slot:restored.inventory.slots)if(slot.item==49)TS_ASSERT_EQUALS(slot.uses,1);
 }
 void testMagnumCylinderReloadConservesMatchingAmmoAndPersistsEquipped(){
  using namespace Reevengi::HD;ProgressState state;state.startChris();TS_ASSERT(state.inventory.add(11));TS_ASSERT(state.inventory.add(25,9,255));TS_ASSERT(state.inventory.add(17,10,255));TS_ASSERT(state.inventory.add(18,4,255));
  uint slot=0;for(uint i=0;i<state.inventory.capacity;++i)if(state.inventory.slots[i].item==11)slot=i;state.equippedWeapon=11;
  TS_ASSERT(!state.fireFirearm());TS_ASSERT(state.reloadFirearm());TS_ASSERT_EQUALS(state.firearmRounds(11),6U);TS_ASSERT_EQUALS(state.inventory.count(25),3U);TS_ASSERT_EQUALS(state.inventory.count(17),10U);TS_ASSERT_EQUALS(state.inventory.count(18),4U);
  TS_ASSERT(!state.reloadFirearm());TS_ASSERT(state.fireFirearm());TS_ASSERT(state.fireFirearm());TS_ASSERT(state.reloadFirearm());TS_ASSERT_EQUALS(state.firearmRounds(11),6U);TS_ASSERT_EQUALS(state.inventory.count(25),1U);
  Common::Array<byte> data;Common::String error;ProgressState restored;TS_ASSERT(encodeProgress(state,data,error));TS_ASSERT(decodeProgress(data,restored,error));TS_ASSERT_EQUALS(restored.equippedWeapon,11U);TS_ASSERT_EQUALS(restored.firearmRounds(11),6U);
  state.inventory.slots[slot].ammunition=7;TS_ASSERT(!encodeProgress(state,data,error));
 }
 void testFuelConsumptionPersistsPerTankAndOlderSavesStartWithUntouchedSupplies(){
  using namespace Reevengi::HD;Common::Array<byte> bytes;Common::String error;
  ProgressState state;state.startChris(kSupplyEasy);for(uint i=0;i<5;++i)state.fuelTaken[i]=i+1;
  TS_ASSERT(encodeProgress(state,bytes,error));ProgressState restored;TS_ASSERT(decodeProgress(bytes,restored,error));
  for(uint i=0;i<5;++i)TS_ASSERT_EQUALS(restored.fuelTaken[i],i+1);
  state.startChris(kSupplyHard);state.fuelTaken[0]=5;TS_ASSERT(!encodeProgress(state,bytes,error));state.fuelTaken[0]=4;
  TS_ASSERT(encodeProgress(state,bytes,error));bytes.resize(2932);WRITE_LE_UINT16(bytes.data()+4,21);WRITE_LE_UINT16(bytes.data()+6,2932);checksum(bytes);
  TS_ASSERT(decodeProgress(bytes,restored,error));for(byte value:restored.fuelTaken)TS_ASSERT_EQUALS(value,0);
  state.startJill();for(byte value:state.fuelTaken)TS_ASSERT_EQUALS(value,0);
 }
 void testSelectedOriginalCharacterOwnsStartingEquipmentHealthAndSavedIdentity(){
  using namespace Reevengi::HD;ProgressState jill;jill.startJill(kSupplyNormal);
  TS_ASSERT_EQUALS(jill.character,1U);TS_ASSERT_EQUALS(jill.health,960U);TS_ASSERT_EQUALS(jill.inventory.capacity,8U);TS_ASSERT_EQUALS(jill.handgunRounds(),15U);TS_ASSERT_EQUALS(jill.inventory.count(1),1U);TS_ASSERT_EQUALS(jill.personalItem,0U);
  TS_ASSERT(jill.campaign.get(1,111));TS_ASSERT(jill.campaign.get(4,65));Common::Array<byte> bytes;Common::String error;ProgressState restored;
  TS_ASSERT(encodeProgress(jill,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT_EQUALS(restored.character,1U);TS_ASSERT_EQUALS(restored.health,960U);TS_ASSERT_EQUALS(restored.equippedWeapon,3U);
  jill.character=0;TS_ASSERT(!encodeProgress(jill,bytes,error));jill.startChris();TS_ASSERT_EQUALS(jill.health,1400U);TS_ASSERT_EQUALS(jill.inventory.capacity,6U);TS_ASSERT_EQUALS(jill.inventory.count(2),1U);TS_ASSERT_EQUALS(jill.character,0U);
 }
 void testVersion19SavesRemainChrisAndUnknownCharactersAreRejected(){
  using namespace Reevengi::HD;ProgressState state;state.startChris();Common::Array<byte> bytes;Common::String error;TS_ASSERT(encodeProgress(state,bytes,error));
  WRITE_LE_UINT32(bytes.data()+2920,2);checksum(bytes);ProgressState restored;TS_ASSERT(!decodeProgress(bytes,restored,error));
  TS_ASSERT(encodeProgress(state,bytes,error));bytes.resize(2924);WRITE_LE_UINT16(bytes.data()+4,19);WRITE_LE_UINT16(bytes.data()+6,2924);checksum(bytes);restored.startJill();TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT_EQUALS(restored.character,0U);TS_ASSERT_EQUALS(restored.personalItem,77U);TS_ASSERT_EQUALS(restored.maxHealth,1400U);
 }
 void testOriginalStartingBoxSuppliesVaryByDifficultyAndNeverReplenish() {
  using namespace Reevengi::HD;
  for(uint difficulty=0;difficulty<4;++difficulty){ProgressState state;state.startChris(difficulty);
   TS_ASSERT(state.initializeStartingStorage());TS_ASSERT(state.startingStorageInitialized);
   TS_ASSERT_EQUALS(state.itemBox.count(33),1U);TS_ASSERT_EQUALS(state.itemBox.count(17),difficulty==0 || difficulty==3 ? 15U : 0U);
   TS_ASSERT_EQUALS(state.itemBox.count(68),difficulty==2 ? 0U : 3U);
   TS_ASSERT(state.retrieveItem(0));TS_ASSERT_EQUALS(state.inventory.count(33),1U);TS_ASSERT_EQUALS(state.itemBox.count(33),0U);
   TS_ASSERT(state.initializeStartingStorage());TS_ASSERT_EQUALS(state.itemBox.count(33),0U);
   Common::Array<byte> bytes;Common::String error;ProgressState restored;
   TS_ASSERT(encodeProgress(state,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT(restored.startingStorageInitialized);
   TS_ASSERT(restored.initializeStartingStorage());TS_ASSERT_EQUALS(restored.itemBox.count(33),0U);
   restored.startChris(difficulty);TS_ASSERT(restored.initializeStartingStorage());TS_ASSERT_EQUALS(restored.itemBox.count(33),1U);
  }
 }
 void testStartingSuppliesWaitForSpaceWithoutOverwritingExistingStorage() {
  using namespace Reevengi::HD;ProgressState state;state.startChris();
  for(auto &slot:state.itemBox.slots){slot.item=34;slot.quantity=1;}
  state.itemBox.slots[255]=InventorySlot();const ItemBox before=state.itemBox;
  TS_ASSERT(!state.initializeStartingStorage());TS_ASSERT(!state.startingStorageInitialized);TS_ASSERT_EQUALS(state.itemBox.count(34),before.count(34));TS_ASSERT_EQUALS(state.itemBox.count(33),0U);
  state.itemBox.slots[254]=state.itemBox.slots[253]=InventorySlot();TS_ASSERT(state.initializeStartingStorage());
  TS_ASSERT_EQUALS(state.itemBox.count(34),253U);TS_ASSERT_EQUALS(state.itemBox.count(33),1U);TS_ASSERT_EQUALS(state.itemBox.count(17),15U);TS_ASSERT_EQUALS(state.itemBox.count(68),3U);
 }
 void testEmptyFuelCanteenIsAnObjectAndSurvivesStorageAndSaving() {
  using namespace Reevengi::HD;ProgressState state;state.startChris();state.inventory.capacity=1;
  TS_ASSERT(!state.collectPickup(27,0,68));TS_ASSERT(!state.campaign.get(3,68));state.inventory.remove(0);
  TS_ASSERT(!state.collectPickup(27,1,68));TS_ASSERT(state.collectPickup(27,0,68));TS_ASSERT_EQUALS(state.inventory.count(27),1U);TS_ASSERT_EQUALS(state.fuelCanteenCharges,0U);
  TS_ASSERT(state.storeItem(0));TS_ASSERT_EQUALS(state.itemBox.count(27),1U);TS_ASSERT(!state.collectPickup(27,0,68));
  Common::Array<byte> bytes;Common::String error;ProgressState restored;TS_ASSERT(encodeProgress(state,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));
  TS_ASSERT_EQUALS(restored.itemBox.count(27),1U);TS_ASSERT(restored.retrieveItem(0));TS_ASSERT_EQUALS(restored.fuelCanteenCharges,0U);
 }
 void testVersionEighteenMigratesMissingStartingSuppliesOnce() {
  using namespace Reevengi::HD;ProgressState state;state.startChris();state.itemBox.slots[9].item=34;state.itemBox.slots[9].quantity=1;
  Common::Array<byte> bytes;Common::String error;TS_ASSERT(encodeProgress(state,bytes,error));bytes.resize(2924);WRITE_LE_UINT16(bytes.data()+6,2924);WRITE_LE_UINT16(bytes.data()+4,18);bytes[42]=bytes[43]=0;checksum(bytes);
  ProgressState restored;TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT(!restored.startingStorageInitialized);TS_ASSERT_EQUALS(restored.itemBox.count(34),1U);
  TS_ASSERT(restored.initializeStartingStorage());TS_ASSERT_EQUALS(restored.itemBox.count(33),1U);TS_ASSERT_EQUALS(restored.itemBox.count(34),1U);
  TS_ASSERT(encodeProgress(restored,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT(restored.initializeStartingStorage());TS_ASSERT_EQUALS(restored.itemBox.count(33),1U);
  bytes[42]=2;checksum(bytes);TS_ASSERT(!decodeProgress(bytes,restored,error));
 }

	void testZombieAwarenessPersistsAllIdentityBitsMigratesOldSavesAndResetsForNewGame() {
		using namespace Reevengi::HD;ProgressState state;state.startChris();
		for(uint id:{0U,18U,31U,32U,134U,175U,522U,1023U})TS_ASSERT(state.markZombieAlerted(id));
		TS_ASSERT(!state.markZombieAlerted(1024));TS_ASSERT(!state.zombieAlerted(1024));
		Common::Array<byte> data;Common::String error;TS_ASSERT(encodeProgress(state,data,error));
		ProgressState loaded;TS_ASSERT(decodeProgress(data,loaded,error));
		TS_ASSERT_SAME_DATA(state.alertedZombies,loaded.alertedZombies,sizeof(state.alertedZombies));
		TS_ASSERT(!loaded.zombieAlerted(19));
		auto corrupt=data;corrupt[2788]^=1;loaded.health=777;
		TS_ASSERT(!decodeProgress(corrupt,loaded,error));TS_ASSERT_EQUALS(loaded.health,777U);TS_ASSERT(loaded.zombieAlerted(18));
		data.resize(2792);WRITE_LE_UINT16(data.data()+4,16);WRITE_LE_UINT16(data.data()+6,2792);checksum(data);
		TS_ASSERT(decodeProgress(data,loaded,error));for(uint word:loaded.alertedZombies)TS_ASSERT_EQUALS(word,0U);
		TS_ASSERT(loaded.markZombieAlerted(18));loaded.startChris();for(uint word:loaded.alertedZombies)TS_ASSERT_EQUALS(word,0U);
	}
	void testStableInventoryPackingPreservesMetadataAndSelectionMap() {
		using namespace Reevengi::HD;Inventory bag;bag.slots[1].item=3;bag.slots[1].quantity=1;bag.slots[1].ammunition=7;bag.slots[3].item=45;bag.slots[3].quantity=1;bag.slots[3].uses=3;bag.slots[5].item=68;bag.slots[5].quantity=4;
		uint map[Inventory::kMaxSlots];bag.compact(map);
		TS_ASSERT(bag.valid());TS_ASSERT_EQUALS(map[1],0U);TS_ASSERT_EQUALS(map[3],1U);TS_ASSERT_EQUALS(map[5],2U);TS_ASSERT_EQUALS(map[0],6U);
		TS_ASSERT_EQUALS(bag.slots[0].item,3U);TS_ASSERT_EQUALS(bag.slots[0].ammunition,7U);TS_ASSERT_EQUALS(bag.slots[1].uses,3);TS_ASSERT_EQUALS(bag.slots[2].quantity,4U);
		for(uint i=3;i<bag.capacity;++i)TS_ASSERT_EQUALS(bag.slots[i].item,0U);
		bag.compact(map);TS_ASSERT_EQUALS(map[0],0U);TS_ASSERT_EQUALS(map[2],2U);
	}
	void testStoragePackingRetainsDuplicateOrderAndDiskMetadata() {
		using namespace Reevengi::HD;ProgressState state;state.startChris();state.itemBox.slots[4].item=3;state.itemBox.slots[4].quantity=1;state.itemBox.slots[4].ammunition=2;state.itemBox.slots[40]=state.itemBox.slots[4];state.itemBox.slots[40].ammunition=14;state.itemBox.slots[255].item=45;state.itemBox.slots[255].quantity=1;state.itemBox.slots[255].uses=2;state.itemBox.compact();
		TS_ASSERT(state.itemBox.valid());TS_ASSERT_EQUALS(state.itemBox.slots[0].ammunition,2U);TS_ASSERT_EQUALS(state.itemBox.slots[1].ammunition,14U);TS_ASSERT_EQUALS(state.itemBox.slots[2].uses,2);TS_ASSERT_EQUALS(state.itemBox.slots[3].item,0U);
		Common::Array<byte> bytes;Common::String error;ProgressState restored;TS_ASSERT(encodeProgress(state,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT_EQUALS(restored.itemBox.slots[1].ammunition,14U);TS_ASSERT_EQUALS(restored.itemBox.slots[2].uses,2);
	}

 void testBlueGemstoneRequiresCompletedStatueAndKeepsItsCollectionBit(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();TS_ASSERT(!p.collectPickup(73,1,130));p.campaign.set(1,69);
  TS_ASSERT(!p.collectPickup(73,1,131));TS_ASSERT(!p.collectPickup(73,2,130));TS_ASSERT(p.collectPickup(73,1,130));TS_ASSERT(!p.collectPickup(73,1,130));
  TS_ASSERT_EQUALS(p.inventory.count(73),1U);Common::Array<byte> data;Common::String error;TS_ASSERT(encodeProgress(p,data,error));ProgressState loaded;TS_ASSERT(decodeProgress(data,loaded,error));TS_ASSERT_EQUALS(loaded.inventory.count(73),1U);TS_ASSERT(loaded.campaign.get(1,69));TS_ASSERT(loaded.campaign.get(3,130));
 }

	void testNewChrisCampaignGetsOriginalCommonStartupFlagsWithoutGrantingProgressionItems() {
		using namespace Reevengi::HD;
		ProgressState state; state.inventory.add(96); state.campaign.set(3,215); state.startChris();
		CampaignFlags expected; expected.set(1,111);
		for (uint bit:{65U,80U,82U,83U}) expected.set(4,bit);
		TS_ASSERT_EQUALS(memcmp(expected.words,state.campaign.words,sizeof(expected.words)),0);
		TS_ASSERT_EQUALS(state.inventory.count(2),1U); TS_ASSERT(!state.inventory.count(96)); TS_ASSERT(!state.inventory.count(24));
		Common::Array<byte> data; Common::String error; ProgressState restored;
		TS_ASSERT(encodeProgress(state,data,error)); TS_ASSERT(decodeProgress(data,restored,error));
		TS_ASSERT_EQUALS(memcmp(expected.words,restored.campaign.words,sizeof(expected.words)),0);
		// Incoming saves preserve their own flags; startup is not a load-time grant.
		state.campaign.set(1,111,false); TS_ASSERT(encodeProgress(state,data,error)); TS_ASSERT(decodeProgress(data,restored,error));
		TS_ASSERT(!restored.campaign.get(1,111));
	}
	void testCollectedOldKeyCanMergeInAFullBagAndCannotRespawnAfterUse() {
		using namespace Reevengi::HD;
		ProgressState state; state.inventory.capacity=1;
		TS_ASSERT(state.inventory.add(2)); TS_ASSERT(!state.collectPickup(44,1,70,Inventory::kMaxQuantity));
		TS_ASSERT(!state.campaign.get(3,70)); state.inventory.remove(0);
		TS_ASSERT(state.inventory.add(44,2,Inventory::kMaxQuantity)); TS_ASSERT(state.collectPickup(44,1,70,Inventory::kMaxQuantity));
		TS_ASSERT_EQUALS(state.inventory.count(44),3U); TS_ASSERT_EQUALS(state.inventory.slots[0].uses,-1);
		TS_ASSERT(state.inventory.remove(0,3)); TS_ASSERT(!state.collectPickup(44,1,70,Inventory::kMaxQuantity));
		TS_ASSERT(state.campaign.get(3,70));
	}
	void testItemBoxTransfersPreserveEmblemKeyMetadataAndEquipmentOwnership() {
		using namespace Reevengi::HD;
		ProgressState s; s.startChris(); TS_ASSERT(s.equipWeapon(2));
		TS_ASSERT(s.takeEmblem()); TS_ASSERT(s.inventory.addKey(45,3));
		TS_ASSERT(s.storeItem(0)); TS_ASSERT_EQUALS(s.equippedWeapon,0U); TS_ASSERT_EQUALS(s.itemBox.count(2),1U);
		TS_ASSERT(s.storeItem(1)); TS_ASSERT(!s.hasEmblem()); TS_ASSERT(!s.canTakeEmblem()); TS_ASSERT(!s.placeEmblem());
		TS_ASSERT(s.storeItem(2)); TS_ASSERT_EQUALS(s.itemBox.slots[2].uses,3);
		Common::Array<byte> data; Common::String error; TS_ASSERT(encodeProgress(s,data,error));
		ProgressState loaded; TS_ASSERT(decodeProgress(data,loaded,error)); TS_ASSERT_EQUALS(loaded.itemBox.slots[2].uses,3);
		TS_ASSERT(loaded.retrieveItem(1)); TS_ASSERT(loaded.hasEmblem()); TS_ASSERT(loaded.placeEmblem());
		TS_ASSERT(loaded.retrieveItem(2)); TS_ASSERT_EQUALS(loaded.inventory.slots[0].uses,3);
		TS_ASSERT_EQUALS(loaded.itemBox.count(45),0U); TS_ASSERT_EQUALS(loaded.inventory.count(45),1U);
		TS_ASSERT(encodeProgress(loaded,data,error));
	}
	void testItemBoxFullDestinationIsAtomicAndKnownStacksMerge() {
		using namespace Reevengi::HD;
		ProgressState s; s.inventory.capacity = 1; s.inventory.add(68,3,999);
		TS_ASSERT(s.storeItem(0)); s.inventory.add(68,4,999); TS_ASSERT(s.storeItem(0));
		TS_ASSERT_EQUALS(s.itemBox.slots[0].quantity,7U); s.inventory.add(68,2,999);
		TS_ASSERT(s.retrieveItem(0)); TS_ASSERT_EQUALS(s.inventory.count(68),9U);
		s.itemBox.slots[255].item=34; s.itemBox.slots[255].quantity=1;
		TS_ASSERT(!s.retrieveItem(255)); TS_ASSERT_EQUALS(s.itemBox.count(34),1U); TS_ASSERT_EQUALS(s.inventory.count(68),9U);
		for (uint i=0;i<ItemBox::kSlots;++i) { s.itemBox.slots[i].item=35; s.itemBox.slots[i].quantity=1; }
		TS_ASSERT(!s.storeItem(0)); TS_ASSERT_EQUALS(s.inventory.count(68),9U); TS_ASSERT_EQUALS(s.itemBox.count(35),256U);
		TS_ASSERT(!s.storeItem(8)); TS_ASSERT(!s.retrieveItem(256));
	}
	void testVersionSixMigratesEmptyStorageAndVersionSevenRejectsCorruptBoxSlots() {
		using namespace Reevengi::HD;
		ProgressState s; s.startChris(); s.inventory.addKey(45,2);
		Common::Array<byte> bytes; Common::String error; TS_ASSERT(encodeProgress(s,bytes,error));
		Common::Array<byte> legacy = bytes; legacy.resize(520); WRITE_LE_UINT16(legacy.data()+4,6); WRITE_LE_UINT16(legacy.data()+6,520); checksum(legacy);
		ProgressState loaded; loaded.itemBox.slots[0].item=34; loaded.itemBox.slots[0].quantity=1;
		TS_ASSERT(decodeProgress(legacy,loaded,error)); TS_ASSERT_EQUALS(loaded.itemBox.count(34),0U); TS_ASSERT_EQUALS(loaded.inventory.slots[1].uses,2);
		for (uint mode=0;mode<4;++mode) {
			Common::Array<byte> bad = bytes;
			if (mode==0) WRITE_LE_UINT16(bad.data()+518,1); // Quantity with no item.
			if (mode==1) { WRITE_LE_UINT16(bad.data()+516,133); WRITE_LE_UINT16(bad.data()+518,1); }
			if (mode==2) WRITE_LE_UINT16(bad.data()+520,1); // Key uses on empty slot.
			if (mode==3) { WRITE_LE_UINT16(bad.data()+516,69); WRITE_LE_UINT16(bad.data()+518,1); }
			checksum(bad); loaded.room=7; TS_ASSERT(!decodeProgress(bad,loaded,error)); TS_ASSERT_EQUALS(loaded.room,7U);
		}
	}
	void testKeyUsesPersistWithoutTurningThemIntoOwnedObjectQuantities() {
		using namespace Reevengi::HD;
		ProgressState s; s.startChris(); TS_ASSERT(s.inventory.addKey(45,6)); TS_ASSERT_EQUALS(s.inventory.count(45),1U);
		s.inventory.slots[1].uses = 0; s.campaign.set(4,2); s.saveCount = 4;
		Common::Array<byte> data; Common::String error; TS_ASSERT(encodeProgress(s,data,error));
		ProgressState restored; TS_ASSERT(decodeProgress(data,restored,error));
		TS_ASSERT_EQUALS(restored.inventory.slots[1].uses,0); TS_ASSERT_EQUALS(restored.inventory.count(45),1U); TS_ASSERT(restored.campaign.get(4,2));
		data.resize(504); WRITE_LE_UINT16(data.data()+4,5); WRITE_LE_UINT16(data.data()+6,504); checksum(data);
		TS_ASSERT(decodeProgress(data,restored,error)); TS_ASSERT_EQUALS(restored.inventory.slots[1].uses,-1); TS_ASSERT_EQUALS(restored.saveCount,4U);
		TS_ASSERT(!s.inventory.addKey(34,2)); TS_ASSERT(!s.inventory.addKey(45,0));
		s.inventory.slots[0].uses = 1; TS_ASSERT(!encodeProgress(s,data,error)); // Knife cannot carry a key counter.
	}
	void testOnlyObservedDoorSoundTagsAreStrippedForPresentation() {
		using namespace Reevengi::HD;
		Common::String plain;
		TS_ASSERT(doorMessageText("<SE 1 0x25>Locked.<PAGE>A sword.",plain)); TS_ASSERT_EQUALS(plain,"Locked.<PAGE>A sword.");
		TS_ASSERT(doorMessageText("Used it.<SE 1 0x29>",plain)); TS_ASSERT_EQUALS(plain,"Used it.");
		TS_ASSERT(!doorMessageText("<SE 2 0x25>Unknown bank",plain)); TS_ASSERT_EQUALS(plain,"Used it.");
		TS_ASSERT(!doorMessageText("<SE 1 0x99>Unknown cue",plain)); TS_ASSERT(!doorMessageText("<SE 1 0x25",plain));
	}
	void testExplicitChoiceAndColorFormattingNeverExecutesScripts() {
		using namespace Reevengi::HD;
		Common::Array<Common::String> pages;
		TS_ASSERT(messagePages("A typewriter.<PAGE>Use the <COL 70A040FF>ribbon<COL DFDFBFFF>?<YN>",pages,true));
		TS_ASSERT_EQUALS(pages.size(),2U); TS_ASSERT_EQUALS(pages[1],"Use the ribbon?");
		TS_ASSERT(!messagePages("Use it?<YN>",pages)); TS_ASSERT(pages.empty());
		TS_ASSERT(!messagePages("Use it?",pages,true)); TS_ASSERT(pages.empty());
		TS_ASSERT(!messagePages("Use it?<YN><YNJ script NULL>",pages,true)); TS_ASSERT(pages.empty());
		TS_ASSERT(!messagePages("Use it?<YN>side effect",pages,true));
		TS_ASSERT(!messagePages("<COL 70G040FF>Invalid",pages)); TS_ASSERT(!messagePages("<COL 123>Invalid",pages));
	}
	void testTypewriterConsumesOneRibbonAndSaturatesTheOriginalSaveCount() {
		using namespace Reevengi::HD;
		ProgressState s; s.startChris(); TS_ASSERT(!s.useInkRibbon()); TS_ASSERT_EQUALS(s.saveCount,0U);
		TS_ASSERT(s.inventory.add(68,2,999)); TS_ASSERT(s.useInkRibbon()); TS_ASSERT_EQUALS(s.inventory.count(68),1U);
		TS_ASSERT_EQUALS(s.saveCount,1U); s.saveCount = 99;
		TS_ASSERT(s.useInkRibbon()); TS_ASSERT_EQUALS(s.saveCount,99U); TS_ASSERT_EQUALS(s.inventory.count(68),0U);
		TS_ASSERT_EQUALS(s.inventory.slots[1].item,0U); TS_ASSERT(!s.useInkRibbon()); TS_ASSERT_EQUALS(s.saveCount,99U);
		Common::Array<byte> data; Common::String error; TS_ASSERT(encodeProgress(s,data,error));
		ProgressState restored; TS_ASSERT(decodeProgress(data,restored,error)); TS_ASSERT_EQUALS(restored.saveCount,99U);
		s.saveCount = 100; TS_ASSERT(!encodeProgress(s,data,error));
	}
	void testVersionFourKeepsCampaignFlagsAndStartsTypewriterCountAtZero() {
		using namespace Reevengi::HD;
		ProgressState s; s.startChris(); TS_ASSERT(s.takeEmblem()); TS_ASSERT(s.collectPickup(68,3,177,999));
		Common::Array<byte> d; Common::String error; TS_ASSERT(encodeProgress(s,d,error));
		d.resize(500); WRITE_LE_UINT16(d.data()+4,4); WRITE_LE_UINT16(d.data()+6,500); checksum(d);
		ProgressState restored; TS_ASSERT(decodeProgress(d,restored,error));
		TS_ASSERT_EQUALS(restored.saveCount,0U); TS_ASSERT_EQUALS(restored.inventory.count(68),3U);
		TS_ASSERT(restored.campaign.get(3,177)); TS_ASSERT(restored.campaign.get(3,132));
	}
	void testOriginalFlagBankBoundariesDoNotAlias() {
		using namespace Reevengi::HD;
		CampaignFlags flags;
		for (uint bank = 0; bank < 8; ++bank) {
			TS_ASSERT(!flags.get(bank,0)); TS_ASSERT(!flags.get(bank,CampaignFlags::capacity(bank)-1));
			TS_ASSERT(flags.set(bank,0)); TS_ASSERT(flags.set(bank,31)); TS_ASSERT(flags.set(bank,32));
			TS_ASSERT(flags.set(bank,CampaignFlags::capacity(bank)-1));
			TS_ASSERT(!flags.set(bank,CampaignFlags::capacity(bank)));
		}
		TS_ASSERT(!flags.set(8,0)); TS_ASSERT(!flags.set(0,0xffffffff)); TS_ASSERT(!flags.get(8,0));
		for (uint bank = 0; bank < 8; ++bank) {
			TS_ASSERT(flags.get(bank,0)); TS_ASSERT(flags.get(bank,31)); TS_ASSERT(flags.get(bank,32));
			TS_ASSERT(flags.get(bank,CampaignFlags::capacity(bank)-1)); TS_ASSERT(!flags.get(bank,1));
			TS_ASSERT(flags.set(bank,31,false)); TS_ASSERT(!flags.get(bank,31)); TS_ASSERT(flags.get(bank,32));
		}
	}
	void testPickupStacksAtomicallyAndCannotRespawnAfterConsumption() {
		using namespace Reevengi::HD;
		ProgressState s; s.inventory.capacity = 2;
		TS_ASSERT(s.inventory.add(34)); TS_ASSERT(s.inventory.add(68,4,Inventory::kMaxQuantity));
		TS_ASSERT(s.collectPickup(68,3,177,Inventory::kMaxQuantity));
		TS_ASSERT_EQUALS(s.inventory.count(68),7U); TS_ASSERT(s.campaign.get(3,177));
		TS_ASSERT(!s.collectPickup(68,3,177,Inventory::kMaxQuantity)); TS_ASSERT_EQUALS(s.inventory.count(68),7U);
		TS_ASSERT(s.inventory.remove(1,7)); TS_ASSERT(!s.collectPickup(68,3,177,Inventory::kMaxQuantity));
		TS_ASSERT(!s.collectPickup(69,1,12)); TS_ASSERT(!s.collectPickup(34,1,132)); TS_ASSERT(!s.collectPickup(34,1,512));
		ProgressState full; full.inventory.capacity = 1; TS_ASSERT(full.inventory.add(34));
		TS_ASSERT(!full.collectPickup(68,3,177,Inventory::kMaxQuantity)); TS_ASSERT(!full.campaign.get(3,177));
		TS_ASSERT_EQUALS(full.inventory.count(34),1U); TS_ASSERT_EQUALS(full.inventory.count(68),0U);
		full.inventory.remove(0); TS_ASSERT(full.inventory.add(68,998,Inventory::kMaxQuantity));
		TS_ASSERT(!full.collectPickup(68,3,177,Inventory::kMaxQuantity)); TS_ASSERT(!full.campaign.get(3,177));
		TS_ASSERT_EQUALS(full.inventory.count(68),998U);
	}
	void testWhistleAndItsAttachedMemoCommitTogetherAndSurviveReload() {
		using namespace Reevengi::HD;
		ProgressState state; state.startChris(); state.inventory.capacity=1;
		TS_ASSERT(!state.collectPickup(96,1,124));
		TS_ASSERT(!state.campaign.get(3,124)); TS_ASSERT(!state.campaign.get(3,510));
		TS_ASSERT(state.inventory.remove(0));
		TS_ASSERT(!state.collectPickup(96,2,124)); TS_ASSERT(!state.collectPickup(96,1,125));
		TS_ASSERT(!state.collectPickup(96,1,124,999));
		TS_ASSERT(!state.inventory.count(96)); TS_ASSERT(!state.campaign.get(3,510));
		TS_ASSERT(state.collectPickup(96,1,124));
		TS_ASSERT_EQUALS(state.inventory.count(96),1U);
		TS_ASSERT(state.campaign.get(3,124)); TS_ASSERT(state.campaign.get(3,510));
		TS_ASSERT(!state.campaign.get(3,215)); TS_ASSERT(!state.inventory.count(24));
		Common::Array<byte> data; Common::String error; ProgressState restored;
		TS_ASSERT(encodeProgress(state,data,error)); TS_ASSERT(decodeProgress(data,restored,error));
		TS_ASSERT_EQUALS(restored.inventory.count(96),1U);
		TS_ASSERT(restored.campaign.get(3,124)); TS_ASSERT(restored.campaign.get(3,510));
		TS_ASSERT(restored.inventory.remove(0));
		TS_ASSERT(!restored.collectPickup(96,1,124)); TS_ASSERT(restored.campaign.get(3,510));
	}
	void testCampaignFlagsPersistAndEmblemMustAgreeWithOriginalFlag() {
		using namespace Reevengi::HD;
		ProgressState s; s.startChris(); TS_ASSERT(s.takeEmblem()); TS_ASSERT(s.campaign.get(3,132));
		for (uint bank = 0; bank < 8; ++bank) TS_ASSERT(s.campaign.set(bank,CampaignFlags::capacity(bank)-1));
		TS_ASSERT(s.collectPickup(68,3,177,Inventory::kMaxQuantity));
		Common::Array<byte> d; Common::String error; TS_ASSERT(encodeProgress(s,d,error));
		ProgressState restored; TS_ASSERT(decodeProgress(d,restored,error));
		for (uint i = 0; i < CampaignFlags::kWords; ++i) TS_ASSERT_EQUALS(restored.campaign.words[i],s.campaign.words[i]);
		TS_ASSERT_EQUALS(restored.inventory.count(68),3U); TS_ASSERT(!restored.collectPickup(68,3,177,Inventory::kMaxQuantity));
		restored.campaign.set(3,132,false); TS_ASSERT(!encodeProgress(restored,d,error));
		TS_ASSERT(s.placeEmblem()); TS_ASSERT(!s.campaign.get(3,132)); TS_ASSERT(encodeProgress(s,d,error));
		d[100] ^= 1; TS_ASSERT(!decodeProgress(d,restored,error)); // New flag payload is covered by the CRC.
	}
	void testVersionThreeMigratesEmblemAndKeepsEquipment() {
		using namespace Reevengi::HD;
		ProgressState s; s.startChris(); TS_ASSERT(s.equipWeapon(2)); TS_ASSERT(s.takeEmblem());
		Common::Array<byte> d; Common::String error; TS_ASSERT(encodeProgress(s,d,error));
		d.resize(84); WRITE_LE_UINT16(d.data()+4,3); WRITE_LE_UINT16(d.data()+6,84); checksum(d);
		ProgressState restored; TS_ASSERT(decodeProgress(d,restored,error));
		TS_ASSERT_EQUALS(restored.equippedWeapon,2U); TS_ASSERT_EQUALS(restored.inventory.count(69),1U);
		TS_ASSERT(restored.campaign.get(3,132)); TS_ASSERT(!restored.campaign.get(3,177));
	}
	void testGmdLabelsResolveTheirTextIds() {
		using namespace Reevengi::HD;
		Common::Array<GameMessage> m; Common::String error;
		TS_ASSERT(decodeMessages(messages(),m,error)); TS_ASSERT_EQUALS(m.size(),2U);
		const GameMessage *one=findMessage(m,"one"), *two=findMessage(m,"two");
		TS_ASSERT(one); TS_ASSERT(two); if (!one || !two) return;
		TS_ASSERT_EQUALS(one->text,"First."); TS_ASSERT_EQUALS(two->text,"Second.");
		TS_ASSERT(!findMessage(m,"missing"));
		TS_ASSERT_EQUALS(findMessageById(m,0),one); TS_ASSERT_EQUALS(findMessageById(m,1),two); TS_ASSERT(!findMessageById(m,2));
	}
	void testMalformedMessageTablesPublishNoPartialResult() {
		using namespace Reevengi::HD;
		for (uint mode=0;mode<8;++mode) {
			Common::Array<byte> d=messages();
			if (mode==0) d.resize(39);
			if (mode==1) WRITE_LE_UINT32(d.data()+28,0xffffffffU);
			if (mode==2) WRITE_LE_UINT32(d.data()+42,0); // Duplicate text ID.
			if (mode==3) WRITE_LE_UINT32(d.data()+42+12,8); // Label outside pool.
			if (mode==4) d[d.size()-1]='!';
			if (mode==5) WRITE_LE_UINT32(d.data()+4,0x10303);
			if (mode==6) WRITE_LE_UINT32(d.data()+24,1);
			if (mode==7) WRITE_LE_UINT32(d.data()+8,0);
			Common::Array<GameMessage> m; Common::String error;
			TS_ASSERT(!decodeMessages(d,m,error)); TS_ASSERT(m.empty());
		}
	}
	void testMessagePagesDoNotExecuteEventCommands() {
		using namespace Reevengi::HD;
		Common::Array<Common::String> pages;
		TS_ASSERT(messagePages("<CUT 8><F 0x03 0x00 0x01>\r\nFirst.<PAGE>\r\nSecond.<OC>",pages));
		TS_ASSERT_EQUALS(pages.size(),2U); if (pages.size()!=2) return;
		TS_ASSERT_EQUALS(pages[0],"First."); TS_ASSERT_EQUALS(pages[1],"Second.");
		TS_ASSERT(!messagePages("Proceed?<YN><YNJ script NULL>",pages)); TS_ASSERT(pages.empty());
		TS_ASSERT(!messagePages("Broken<CUT 8",pages)); TS_ASSERT(pages.empty());
	}
	void testCenteredFilePagesRemainReadableWithoutExecutingTags() {
		using namespace Reevengi::HD; Common::Array<Common::String> pages;
		TS_ASSERT(messagePages("\r\n<CNTR>Book of Curses<PAGE><CNTR>The four masks,\r\n<CNTR>evil will awaken.",pages));
		TS_ASSERT_EQUALS(pages.size(),2U); if (pages.size()!=2) return;
		TS_ASSERT_EQUALS(pages[0],"Book of Curses"); TS_ASSERT_EQUALS(pages[1],"The four masks,\nevil will awaken.");
		TS_ASSERT(!messagePages("<CNTR script>Text",pages)); TS_ASSERT(pages.empty());
	}
	void testProgressRoundTripIncludesPositionInventoryAndRoomFlags() {
		using namespace Reevengi::HD;
		ProgressState s; s.sequence=42; s.flags=kPictureExamined; TS_ASSERT(s.takeEmblem()); s.stage=1; s.room=5; s.camera=2;
		s.position.set(-818,0,25); s.yaw=-1.5f;
		Common::Array<byte> d; Common::String error; TS_ASSERT(encodeProgress(s,d,error)); TS_ASSERT_EQUALS(d.size(),uint(kProgressSaveSize));
		ProgressState restored; TS_ASSERT(decodeProgress(d,restored,error));
		TS_ASSERT_EQUALS(restored.sequence,42U); TS_ASSERT_EQUALS(restored.flags,s.flags); TS_ASSERT(restored.hasEmblem());
		TS_ASSERT_EQUALS(restored.stage,1U); TS_ASSERT_EQUALS(restored.room,5U); TS_ASSERT_EQUALS(restored.camera,2U);
		TS_ASSERT_DELTA(restored.position.x(),-818,0.001f); TS_ASSERT_DELTA(restored.position.y(),0,0.001f);
		TS_ASSERT_DELTA(restored.position.z(),25,0.001f); TS_ASSERT_DELTA(restored.yaw,-1.5f,0.001f);
	}
	void testDamagedOrUnsupportedSavesNeverMutateLiveState() {
		using namespace Reevengi::HD;
		Common::Array<byte> valid; Common::String error; ProgressState initial;
		TS_ASSERT(encodeProgress(initial,valid,error));
		for (uint mode=0;mode<9;++mode) {
			Common::Array<byte> d=valid;
			if (mode==0) d.resize(43);
			if (mode==1) d.push_back(0);
			if (mode==2) d[24]^=1;
			if (mode==3) { WRITE_LE_UINT16(d.data()+4,kProgressSaveVersion+1); checksum(d); }
			if (mode==4) { WRITE_LE_UINT32(d.data()+24,0x7fc00000); checksum(d); }
			if (mode==5) { WRITE_LE_UINT16(d.data()+16,0); checksum(d); }
			if (mode==6) { WRITE_LE_UINT32(d.data()+12,0x8000); checksum(d); }
			if (mode==7) { WRITE_LE_UINT16(d.data()+20,256); checksum(d); }
			if (mode==8) { WRITE_LE_UINT16(d.data()+22,1); checksum(d); }
			ProgressState live; TS_ASSERT(live.takeEmblem()); live.room=7;
			TS_ASSERT(!decodeProgress(d,live,error)); TS_ASSERT(live.hasEmblem()); TS_ASSERT_EQUALS(live.room,7U);
		}
	}
	void testOpeningEnemyMemoryPersistsAcrossRoomsAndVersionTwelveMigratesEmpty() {
		using namespace Reevengi::HD;ProgressState state;state.startChris();state.campaign.set(1,3);state.room=18;
		state.openingZombie.present=true;state.openingZombie.health=173;state.openingZombie.maxHealth=733;state.openingZombie.position=Math::Vector3d(-1200,400,-40);state.openingZombie.yaw=.75f;
		Common::Array<byte> data;Common::String error;TS_ASSERT(encodeProgress(state,data,error));ProgressState decoded;TS_ASSERT(decodeProgress(data,decoded,error));
		TS_ASSERT(decoded.openingZombie.present);TS_ASSERT_EQUALS(decoded.openingZombie.health,173U);TS_ASSERT_EQUALS(decoded.openingZombie.maxHealth,733U);TS_ASSERT_EQUALS(decoded.openingZombie.position,state.openingZombie.position);TS_ASSERT_EQUALS(decoded.openingZombie.yaw,.75f);
		data.resize(2624);WRITE_LE_UINT16(data.data()+4,12);WRITE_LE_UINT16(data.data()+6,2624);checksum(data);TS_ASSERT(decodeProgress(data,decoded,error));TS_ASSERT(!decoded.openingZombie.present);TS_ASSERT_EQUALS(decoded.room,18U);
		decoded.startChris();TS_ASSERT(!decoded.openingZombie.present);TS_ASSERT_EQUALS(decoded.openingZombie.health,0U);
	}
	void testMalformedOpeningEnemyMemoryCannotReplaceLiveProgress() {
		using namespace Reevengi::HD;ProgressState state;state.startChris();state.campaign.set(1,3);state.openingZombie.present=true;state.openingZombie.health=100;state.openingZombie.maxHealth=600;
		Common::Array<byte> data;Common::String error;TS_ASSERT(encodeProgress(state,data,error));
		for(uint mode=0;mode<5;++mode){auto bad=data;if(mode==0)WRITE_LE_UINT32(bad.data()+2620,2);if(mode==1)WRITE_LE_UINT32(bad.data()+2628,0);if(mode==2)WRITE_LE_UINT32(bad.data()+2624,601);if(mode==3)WRITE_LE_UINT32(bad.data()+2632,0x7fc00000);if(mode==4)WRITE_LE_UINT32(bad.data()+2644,0x7f800000);checksum(bad);ProgressState live;live.room=99;TS_ASSERT(!decodeProgress(bad,live,error));TS_ASSERT_EQUALS(live.room,99U);}
	}
	void testInventoryCapacityAndAtomicStackAllocation() {
		using namespace Reevengi::HD;
		Inventory bag; TS_ASSERT(bag.valid()); TS_ASSERT_EQUALS(bag.capacity,6U);
		TS_ASSERT(bag.add(17,25,30)); TS_ASSERT(bag.add(17,10,30));
		TS_ASSERT_EQUALS(bag.slots[0].quantity,30U); TS_ASSERT_EQUALS(bag.slots[1].quantity,5U);
		TS_ASSERT(bag.add(34,4)); TS_ASSERT_EQUALS(bag.count(34),4U);
		TS_ASSERT(!bag.add(17,30,30)); // Existing stack has only 25 spaces, no free slot.
		TS_ASSERT_EQUALS(bag.count(17),35U); TS_ASSERT_EQUALS(bag.slots[1].quantity,5U);
		TS_ASSERT(!bag.add(0)); TS_ASSERT(!bag.add(133)); TS_ASSERT(!bag.add(17,0)); TS_ASSERT(!bag.add(17,1,1000));
		TS_ASSERT(!bag.remove(6)); TS_ASSERT(!bag.remove(0,31)); TS_ASSERT_EQUALS(bag.count(17),35U);
		TS_ASSERT(bag.remove(1,5)); TS_ASSERT_EQUALS(bag.slots[1].item,0U); TS_ASSERT_EQUALS(bag.slots[1].quantity,0U);
		TS_ASSERT(bag.add(69)); TS_ASSERT_EQUALS(bag.slots[1].item,69U);
	}
	void testInventoryRejectsInactiveSlotsAndBrokenItemQuantityPairs() {
		using namespace Reevengi::HD;
		Inventory bag; bag.capacity=9; TS_ASSERT(!bag.valid()); TS_ASSERT(!bag.add(69));
		bag.capacity=0; TS_ASSERT(!bag.valid()); bag.capacity=6;
		bag.slots[6].item=69; bag.slots[6].quantity=1; TS_ASSERT(!bag.valid());
		bag.slots[6]=InventorySlot(); bag.slots[0].quantity=1; TS_ASSERT(!bag.valid());
		bag.slots[0].item=17; bag.slots[0].quantity=1000; TS_ASSERT(!bag.valid());
		bag.slots[0].quantity=10; TS_ASSERT(bag.valid());
	}
	void testEmblemOwnershipAndPlacementConserveTheItem() {
		using namespace Reevengi::HD;
		ProgressState progress; TS_ASSERT(progress.canTakeEmblem()); TS_ASSERT(!progress.placeEmblem());
		TS_ASSERT(progress.takeEmblem()); TS_ASSERT(progress.hasEmblem()); TS_ASSERT(!progress.canTakeEmblem());
		TS_ASSERT(!progress.takeEmblem()); TS_ASSERT_EQUALS(progress.inventory.count(69),1U);
		for (uint i=0; i<4; ++i) {
			TS_ASSERT(progress.placeEmblem()); TS_ASSERT(!progress.hasEmblem()); TS_ASSERT(progress.canTakeEmblem());
			TS_ASSERT(!progress.placeEmblem()); TS_ASSERT(progress.flags & kEmblemPlaced);
			TS_ASSERT(progress.takeEmblem()); TS_ASSERT_EQUALS(progress.inventory.count(69),1U); TS_ASSERT(!(progress.flags & kEmblemPlaced));
		}
		ProgressState full; TS_ASSERT(full.inventory.add(34,6)); TS_ASSERT(!full.takeEmblem());
		TS_ASSERT(full.canTakeEmblem()); TS_ASSERT_EQUALS(full.flags,0U); TS_ASSERT_EQUALS(full.inventory.count(34),6U);
	}
	void testVersionOneSaveMigratesCollectedEmblemIntoInventory() {
		using namespace Reevengi::HD;
		ProgressState previous; previous.flags=kPictureExamined; TS_ASSERT(previous.takeEmblem()); previous.sequence=7;
		Common::Array<byte> data; Common::String error; TS_ASSERT(encodeProgress(previous,data,error));
		data.resize(44); WRITE_LE_UINT16(data.data()+4,1); WRITE_LE_UINT16(data.data()+6,44); checksum(data);
		ProgressState restored; TS_ASSERT(decodeProgress(data,restored,error));
		TS_ASSERT_EQUALS(restored.sequence,7U); TS_ASSERT_EQUALS(restored.flags,3U); TS_ASSERT_EQUALS(restored.inventory.count(69),1U);
		TS_ASSERT(encodeProgress(restored,data,error)); TS_ASSERT_EQUALS(READ_LE_UINT16(data.data()+4),uint(kProgressSaveVersion)); TS_ASSERT_EQUALS(data.size(),uint(kProgressSaveSize));
	}
	void testPlacedEmblemAndOtherInventorySurviveVersionTwoSave() {
		using namespace Reevengi::HD;
		ProgressState previous; TS_ASSERT(previous.takeEmblem()); TS_ASSERT(previous.placeEmblem());
		TS_ASSERT(previous.inventory.add(17,45,30));
		Common::Array<byte> data; Common::String error; TS_ASSERT(encodeProgress(previous,data,error));
		data.resize(80); WRITE_LE_UINT16(data.data()+4,2); WRITE_LE_UINT16(data.data()+6,80); checksum(data);
		ProgressState restored; TS_ASSERT(decodeProgress(data,restored,error));
		TS_ASSERT(!restored.hasEmblem()); TS_ASSERT(restored.canTakeEmblem()); TS_ASSERT_EQUALS(restored.inventory.count(17),45U);
		TS_ASSERT_EQUALS(restored.inventory.slots[0].quantity,30U); TS_ASSERT_EQUALS(restored.inventory.slots[1].quantity,15U);
		TS_ASSERT(restored.takeEmblem()); TS_ASSERT_EQUALS(restored.inventory.count(69),1U);
	}
	void testMalformedInventoryNeverReplacesLiveProgress() {
		using namespace Reevengi::HD;
		Common::Array<byte> valid; Common::String error; ProgressState initial; TS_ASSERT(encodeProgress(initial,valid,error));
		for (uint mode=0; mode<11; ++mode) {
			Common::Array<byte> data=valid;
			if (mode==0) data[40]=0;
			if (mode==1) data[40]=9;
			if (mode==2) data[42]=2; // Byte41 stores supply difficulty in v14.
			if (mode==3) WRITE_LE_UINT16(data.data()+46,1); // Quantity without item.
			if (mode==4) { WRITE_LE_UINT16(data.data()+44,133); WRITE_LE_UINT16(data.data()+46,1); }
			if (mode==5) { WRITE_LE_UINT16(data.data()+68,17); WRITE_LE_UINT16(data.data()+70,1); } // Inactive slot.
			if (mode==6) WRITE_LE_UINT32(data.data()+12,kEmblemPlaced); // Placement without collection.
			if (mode==7) { WRITE_LE_UINT16(data.data()+44,69); WRITE_LE_UINT16(data.data()+46,1); } // Duplicate world ownership.
			if (mode==8) WRITE_LE_UINT16(data.data()+76,133); // Unknown personal item for this character.
			if (mode==9) WRITE_LE_UINT16(data.data()+78,2); // Unowned equipped weapon.
			if (mode==10) WRITE_LE_UINT16(data.data()+78,69); // Puzzle item cannot be equipped.
			checksum(data); ProgressState live; TS_ASSERT(live.takeEmblem());
			TS_ASSERT(!decodeProgress(data,live,error)); TS_ASSERT(live.hasEmblem()); TS_ASSERT_EQUALS(live.flags,uint32(kEmblemTaken));
		}
	}
	void testChrisStartsWithKnifeAndSeparateLighter() {
		using namespace Reevengi::HD;
		ProgressState start; start.startChris();
		TS_ASSERT_EQUALS(start.inventory.capacity,6U); TS_ASSERT_EQUALS(start.inventory.slots[0].item,2U);
		TS_ASSERT_EQUALS(start.inventory.count(2),1U); TS_ASSERT_EQUALS(start.inventory.count(77),0U);
		TS_ASSERT_EQUALS(start.personalItem,77U); TS_ASSERT_EQUALS(start.equippedWeapon,0U);
		TS_ASSERT_EQUALS(itemMessageLabel(2),"item0010"); TS_ASSERT_EQUALS(itemMessageLabel(2,1),"item0021");
		TS_ASSERT_EQUALS(itemMessageLabel(77),"item0770"); TS_ASSERT(itemMessageLabel(0).empty());
		TS_ASSERT(start.takeEmblem()); TS_ASSERT_EQUALS(start.inventory.slots[1].item,69U);
		TS_ASSERT(!start.equipWeapon(69)); TS_ASSERT(!start.equipWeapon(3));
		TS_ASSERT(start.equipWeapon(2)); TS_ASSERT_EQUALS(start.equippedWeapon,2U);
		TS_ASSERT(start.equipWeapon(0)); TS_ASSERT_EQUALS(start.equippedWeapon,0U);
	}
	void testEquippedKnifeAndPersonalItemPersist() {
		using namespace Reevengi::HD;
		ProgressState start; start.startChris(); TS_ASSERT(start.equipWeapon(2));
		Common::Array<byte> data; Common::String error; TS_ASSERT(encodeProgress(start,data,error));
		TS_ASSERT_EQUALS(data.size(),uint(kProgressSaveSize)); TS_ASSERT_EQUALS(READ_LE_UINT16(data.data()+4),uint(kProgressSaveVersion));
		ProgressState restored; TS_ASSERT(decodeProgress(data,restored,error));
		TS_ASSERT_EQUALS(restored.equippedWeapon,2U); TS_ASSERT_EQUALS(restored.personalItem,77U); TS_ASSERT_EQUALS(restored.inventory.count(2),1U);
		restored.inventory.remove(0); TS_ASSERT(!encodeProgress(restored,data,error));
	}
	void testExaminationsExcludeUnknownAndStoryGatedBindings() {
		using namespace Reevengi::HD;
		TS_ASSERT_EQUALS(examinationLabel(1,5,1),"picture"); TS_ASSERT_EQUALS(examinationLabel(1,6,4),"m4");
		TS_ASSERT_EQUALS(examinationLabel(1,7,6),"mes06");
		TS_ASSERT(examinationLabel(1,5,5).empty()); TS_ASSERT(examinationLabel(1,6,6).empty());
		TS_ASSERT(examinationLabel(2,5,1).empty()); TS_ASSERT(examinationLabel(1,7,100).empty());
	}
};
