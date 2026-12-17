/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "common/crc.h"
#include "common/endian.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"

class HDDifficultyTestSuite : public CxxTest::TestSuite {
	void checksum(Common::Array<byte> &data) {const Common::CRC32 crc;WRITE_LE_UINT32(data.data()+data.size()-4,crc.crcFast(data.data(),data.size()-4));}
	Reevengi::HD::RoomEvent area(uint type=17) {
		Reevengi::HD::RoomEvent e;e.enabled=true;e.type=4;e.areaType=type;
		for(auto p:{Math::Vector2d(0,0),Math::Vector2d(10,0),Math::Vector2d(10,10),Math::Vector2d(0,10)})e.polygon.push_back(p);return e;
	}
public:
	void testStairHallHasOriginalSuppliesAndHardModeOmitsTwoOptionalItems() {
		using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(4);events[1]=area();events[2]=events[3]=area(1);
		for(uint difficulty=0;difficulty<4;++difficulty){Common::Array<RoomPickup> items;Common::String error;TS_ASSERT(bindRoomPickups(1,18,events,items,error,difficulty));TS_ASSERT_EQUALS(items.size(),difficulty==2 ? 1U : 3U);TS_ASSERT_EQUALS(items.back().collectedBit,351U);TS_ASSERT_EQUALS(items.back().item,34U);
			if(difficulty!=2){TS_ASSERT_EQUALS(items[0].item,17U);TS_ASSERT_EQUALS(items[0].quantity,15U);TS_ASSERT_DELTA(items[0].position.y(),78.9f,.001f);}
		}
	}
	void testOriginalDifficultyCharacterMasksAndTitleOrder() {
		using namespace Reevengi::HD;
		for(uint mask=0;mask<256;++mask)for(uint character=0;character<2;++character){
			TS_ASSERT_EQUALS(originalPickupAllowed(mask,3,character),originalPickupAllowed(mask,0,character));
			for(uint level=0;level<3;++level)TS_ASSERT_EQUALS(originalPickupAllowed(mask,level,character),bool((mask&(character ? 0x20 : 0x10)) && (mask&(1U<<level))));
		}
		TS_ASSERT(!originalPickupAllowed(0xff,4));TS_ASSERT(!originalPickupAllowed(0xff,0,2));
		uint current=3;for(uint expected:{0U,1U,2U,3U}){current=nextSupplyDifficulty(current,1,true);TS_ASSERT_EQUALS(current,expected);}
		TS_ASSERT_EQUALS(nextSupplyDifficulty(3,-1,true),2U);
	}
	void testNewGameExcludesHardWhileOnceAgainRetainsItsOriginalSelector() {
		using namespace Reevengi::HD;uint current=kSupplyVeryEasy;
		for(uint expected:{0U,1U,3U}){current=nextSupplyDifficulty(current,1);TS_ASSERT_EQUALS(current,expected);}
		TS_ASSERT_EQUALS(nextSupplyDifficulty(kSupplyVeryEasy,-1),uint(kSupplyNormal));
		TS_ASSERT_EQUALS(nextSupplyDifficulty(kSupplyHard,1),uint(kSupplyEasy));
		TS_ASSERT_EQUALS(nextSupplyDifficulty(kSupplyNormal,1,true),uint(kSupplyHard));
	}
	void testDifficultyRoundTripAndInvalidValuesDoNotReplaceLiveState() {
		using namespace Reevengi::HD;Common::Array<byte> bytes;Common::String error;
		for(uint difficulty=0;difficulty<4;++difficulty){
			ProgressState state;state.startChris(difficulty);state.inventory.add(34);state.campaign.set(3,115);
			TS_ASSERT(encodeProgress(state,bytes,error));TS_ASSERT_EQUALS(READ_LE_UINT16(bytes.data()+4),uint(kProgressSaveVersion));
			ProgressState restored;TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT_EQUALS(restored.supplyDifficulty,difficulty);TS_ASSERT(restored.campaign.get(3,115));TS_ASSERT_EQUALS(restored.inventory.count(34),1U);
		}
		ProgressState state;state.startChris(4);TS_ASSERT(!encodeProgress(state,bytes,error));
		state.startChris();TS_ASSERT(encodeProgress(state,bytes,error));bytes[41]=4;checksum(bytes);state.room=7;
		TS_ASSERT(!decodeProgress(bytes,state,error));TS_ASSERT_EQUALS(state.room,7U);TS_ASSERT_EQUALS(state.supplyDifficulty,0U);
	}
	void testVersionThirteenKeepsTheOriginalNativeEasySupplyLayout() {
		using namespace Reevengi::HD;ProgressState state;state.startChris();state.inventory.add(17,15,255);state.campaign.set(3,71);
		Common::Array<byte> bytes;Common::String error;TS_ASSERT(encodeProgress(state,bytes,error));bytes.resize(2652);WRITE_LE_UINT16(bytes.data()+6,2652);WRITE_LE_UINT16(bytes.data()+4,13);checksum(bytes);
		ProgressState restored;restored.supplyDifficulty=2;TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT_EQUALS(restored.supplyDifficulty,0U);TS_ASSERT_EQUALS(restored.inventory.count(17),15U);TS_ASSERT(restored.campaign.get(3,71));
		bytes[41]=1;checksum(bytes);TS_ASSERT(!decodeProgress(bytes,restored,error));
	}
	void testMirrorCorridorHasAnExtraGreenHerbOnEasierSettingsOnly() {
		using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(5);for(auto &e:events)e=area();events[2]=events[4]=area(1);
		for(uint difficulty=0;difficulty<4;++difficulty){Common::Array<RoomPickup> items;Common::String error;TS_ASSERT(bindRoomPickups(2,20,events,items,error,difficulty));
			TS_ASSERT_EQUALS(items.size(),difficulty==0 || difficulty==3 ? 4U : 3U);uint green=0;for(const auto &p:items)green+=p.item==34;TS_ASSERT_EQUALS(green,difficulty==0 || difficulty==3 ? 2U : 1U);
			ProgressState state;state.startChris(difficulty);for(const auto &p:items){TS_ASSERT(pickupAvailable(p,state));state.campaign.set(3,p.collectedBit);TS_ASSERT(!pickupAvailable(p,state));}
		}
	}
	void testStorageAmmoIsEasierOnlyWhileProgressionKeyRemains() {
		using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(16);events[0]=area(1);events[3]=area();events[3].number=71;events[9]=area();events[9].number=70;
		for(uint difficulty=0;difficulty<4;++difficulty){Common::Array<RoomPickup> items;Common::String error;TS_ASSERT(bindRoomPickups(1,24,events,items,error,difficulty));TS_ASSERT_EQUALS(items.size(),difficulty==0 || difficulty==3 ? 3U : 2U);TS_ASSERT_EQUALS(items[0].item,44U);}
	}
	void testDarkRoomAlternativesShareOneCollectionIdentityAndLightingGate() {
		using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(11);events[1]=area();events[1].number=65;events[4]=area();events[4].number=84;events[6]=area();events[6].number=85;
		for(uint difficulty=0;difficulty<4;++difficulty){Common::Array<RoomPickup> items;Common::String error;TS_ASSERT(bindRoomPickups(2,15,events,items,error,difficulty));TS_ASSERT_EQUALS(items.size(),difficulty==2 ? 2U : 3U);
			for(const auto &p:items)if(p.collectedBit==98){TS_ASSERT_EQUALS(p.item,difficulty==1 ? 17U : 18U);TS_ASSERT_EQUALS(p.quantity,difficulty==1 ? 15U : 6U);ProgressState state;state.startChris(difficulty);TS_ASSERT(!pickupAvailable(p,state));state.campaign.set(1,32);TS_ASSERT(pickupAvailable(p,state));state.campaign.set(3,98);TS_ASSERT(!pickupAvailable(p,state));}
		}
	}
};
