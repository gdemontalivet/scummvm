/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/enemy.h"
#include "common/crc.h"
#include "common/endian.h"
class HDKeeperStorageTestSuite:public CxxTest::TestSuite {
 void checksum(Common::Array<byte> &bytes){Common::CRC32 crc;WRITE_LE_UINT32(bytes.data()+bytes.size()-4,crc.crcFast(bytes.data(),bytes.size()-4));}
public:
 void testBatteryUsesSeparateJillInventoryAndPersistsWithFullBag(){
  using namespace Reevengi::HD;ProgressState s;s.startJill();
  for(uint n=0;n<s.inventory.capacity;++n)if(!s.inventory.slots[n].item){s.inventory.slots[n].item=34;s.inventory.slots[n].quantity=1;}
  const Inventory bag=s.inventory;TS_ASSERT(s.collectPickup(121,1,367));TS_ASSERT_EQUALS(s.defensiveBatteries,1U);TS_ASSERT(s.campaign.get(3,367));TS_ASSERT(!s.inventory.count(121));
  for(uint n=0;n<bag.capacity;++n){TS_ASSERT_EQUALS(s.inventory.slots[n].item,bag.slots[n].item);TS_ASSERT_EQUALS(s.inventory.slots[n].quantity,bag.slots[n].quantity);}
  TS_ASSERT(!s.collectPickup(121,1,367));Common::Array<byte> bytes;Common::String error;ProgressState restored;
  TS_ASSERT(encodeProgress(s,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT_EQUALS(restored.defensiveBatteries,1U);TS_ASSERT_EQUALS(restored.character,1U);
 }
 void testBatteryRefusalDoesNotPublishCollection(){
  using namespace Reevengi::HD;ProgressState s;s.startChris();TS_ASSERT(!s.collectPickup(121,1,367));TS_ASSERT(!s.campaign.get(3,367));
  s.startJill();TS_ASSERT(!s.collectPickup(121,2,367));TS_ASSERT(!s.campaign.get(3,367));s.defensiveBatteries=255;TS_ASSERT(!s.collectPickup(121,1,367));TS_ASSERT(!s.campaign.get(3,367));
 }
 void testVersion20ChrisAndJillSaveMigration(){
  using namespace Reevengi::HD;
  for(uint character=0;character<2;++character){ProgressState s;if(character)s.startJill();else s.startChris();Common::Array<byte> bytes;Common::String error;TS_ASSERT(encodeProgress(s,bytes,error));
   bytes.resize(2928);WRITE_LE_UINT16(bytes.data()+4,20);WRITE_LE_UINT16(bytes.data()+6,2928);checksum(bytes);ProgressState restored;restored.defensiveBatteries=99;
   TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT_EQUALS(restored.character,character);TS_ASSERT_EQUALS(restored.defensiveBatteries,0U);
  }
 }
 void testBatteryBoundsAndCharacterAreValidatedAfterChecksum(){
  using namespace Reevengi::HD;ProgressState s;s.startJill();Common::Array<byte> bytes;Common::String error;TS_ASSERT(encodeProgress(s,bytes,error));WRITE_LE_UINT32(bytes.data()+2924,256);checksum(bytes);ProgressState restored;restored.startChris();TS_ASSERT(!decodeProgress(bytes,restored,error));TS_ASSERT_EQUALS(restored.character,0U);
  s.startChris();s.defensiveBatteries=1;TS_ASSERT(!encodeProgress(s,bytes,error));
 }
 void testKeeperDifficultyProfilesAndLiveVariantWhitelist(){
  using namespace Reevengi::HD;CampaignFlags flags;
  for(uint difficulty=0;difficulty<4;++difficulty)TS_ASSERT_EQUALS(enemyPattern(1,14,flags,difficulty),2);
  flags.set(1,141);const uint patterns[]={17,1,20,17};for(uint difficulty=0;difficulty<4;++difficulty)TS_ASSERT_EQUALS(enemyPattern(1,14,flags,difficulty),int(patterns[difficulty]));
  TS_ASSERT(ordinaryZombieProfile(1,14,519,"em11"));TS_ASSERT(ordinaryZombieProfile(1,14,520,"em12"));TS_ASSERT(!ordinaryZombieProfile(1,14,519,"em10"));TS_ASSERT(!ordinaryZombieProfile(1,14,520,"em11"));
 }
};
