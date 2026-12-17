/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "common/crc.h"
#include "common/endian.h"
#include "engines/reevengi/hd/shotgun.h"
class HDShotgunTestSuite : public CxxTest::TestSuite {
public:
 void testUntouchedRackAndCarriedReplacementAreDifferentStates() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();CeilingTrap trap;
  TS_ASSERT_EQUALS(shotgunRackItem(p),6U);TS_ASSERT(!startCeilingTrap(p,trap));
  TS_ASSERT(p.inventory.add(75));TS_ASSERT(takeRackGun(p,6));
  TS_ASSERT_EQUALS(shotgunRackItem(p),0U);TS_ASSERT(startCeilingTrap(p,trap));
  TS_ASSERT_EQUALS(p.inventory.count(75),1U);TS_ASSERT(p.campaign.get(3,207));
 }
 void testReplacementTransactionConsumesOnlyBrokenGunAndPersists() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();p.inventory.add(75);TS_ASSERT(takeRackGun(p,6));
  TS_ASSERT(placeRackGun(p,1));TS_ASSERT_EQUALS(p.inventory.count(6),1U);TS_ASSERT_EQUALS(p.inventory.count(75),0U);
  TS_ASSERT_EQUALS(shotgunRackItem(p),75U);TS_ASSERT(p.campaign.get(1,110));
  Common::Array<byte> bytes;Common::String error;ProgressState saved;
  TS_ASSERT(encodeProgress(p,bytes,error));TS_ASSERT(decodeProgress(bytes,saved,error));
  TS_ASSERT_EQUALS(shotgunRackItem(saved),75U);TS_ASSERT_EQUALS(saved.inventory.slots[2].ammunition,6U);
  CeilingTrap trap;TS_ASSERT(!startCeilingTrap(saved,trap));
 }
 void testTakeBackReplacementRearmsTrapWithoutDuplicatingGuns() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();p.inventory.add(75);TS_ASSERT(takeRackGun(p,6));TS_ASSERT(placeRackGun(p,1));
  TS_ASSERT(!takeRackGun(p,6));TS_ASSERT(takeRackGun(p,75));TS_ASSERT(!takeRackGun(p,75));
  TS_ASSERT_EQUALS(p.inventory.count(6),1U);TS_ASSERT_EQUALS(p.inventory.count(75),1U);
  CeilingTrap trap;TS_ASSERT(startCeilingTrap(p,trap));
 }
 void testReturningShotgunMakesThePassageSafe() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();TS_ASSERT(takeRackGun(p,6));TS_ASSERT(placeRackGun(p,1));
  TS_ASSERT_EQUALS(p.inventory.count(6),0U);TS_ASSERT_EQUALS(shotgunRackItem(p),6U);TS_ASSERT(!p.campaign.get(3,207));
  TS_ASSERT(takeRackGun(p,6));TS_ASSERT_EQUALS(p.inventory.slots[1].ammunition,6U);
 }
 void testFullBagWrongItemAndInvalidSlotsAreAtomic() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();for(uint i=0;i<5;++i)p.inventory.add(34);
  TS_ASSERT(!takeRackGun(p,6));TS_ASSERT(!p.campaign.get(1,108));TS_ASSERT_EQUALS(shotgunRackItem(p),6U);
  p.inventory.remove(5);TS_ASSERT(takeRackGun(p,6));TS_ASSERT(!placeRackGun(p,0));TS_ASSERT(!placeRackGun(p,8));
  TS_ASSERT_EQUALS(shotgunRackItem(p),0U);TS_ASSERT_EQUALS(p.inventory.count(6),1U);
 }
 void testOriginalCeilingDistanceAndFinalCrushAreLethalOnlyAtEnd() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();takeRackGun(p,6);CeilingTrap trap;TS_ASSERT(startCeilingTrap(p,trap));
  TS_ASSERT(!advanceCeilingTrap(trap,0));TS_ASSERT(!advanceCeilingTrap(trap,4));
  for(uint i=0;i<188;++i)TS_ASSERT(advanceCeilingTrap(trap,3));
  TS_ASSERT_EQUALS(trap.phase,CeilingTrap::kLower);TS_ASSERT(trap.height>181.49f);
  for(uint i=0;i<3 && trap.phase==CeilingTrap::kLower;++i)advanceCeilingTrap(trap,3);
  TS_ASSERT_EQUALS(trap.phase,CeilingTrap::kCrush);
  for(uint i=0;i<33;++i)advanceCeilingTrap(trap,3);
  TS_ASSERT_EQUALS(trap.phase,CeilingTrap::kCrush);TS_ASSERT_DELTA(trap.remaining,1,.001f);
  advanceCeilingTrap(trap,1);TS_ASSERT_EQUALS(trap.phase,CeilingTrap::kDead);TS_ASSERT_DELTA(trap.height,151.49797f,.001f);
  TS_ASSERT(!advanceCeilingTrap(trap,1));
 }
 void testShotgunAmmoMetadataRejectsOversizeAndSurvivesStorage() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();takeRackGun(p,6);
  TS_ASSERT(p.storeItem(1));TS_ASSERT_EQUALS(p.itemBox.slots[0].ammunition,6U);TS_ASSERT(p.retrieveItem(0));
  TS_ASSERT_EQUALS(p.inventory.slots[1].ammunition,6U);p.inventory.slots[1].ammunition=7;TS_ASSERT(!p.inventory.valid());
 }
 void testShellReloadConservesStacksAndNeverUsesPistolAmmo() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();TS_ASSERT(takeRackGun(p,6));TS_ASSERT(p.equipWeapon(6));
  for(uint i=0;i<5;++i)TS_ASSERT(p.fireFirearm());TS_ASSERT_EQUALS(p.firearmRounds(6),1U);
  TS_ASSERT(p.inventory.add(17,12,255));TS_ASSERT(!p.reloadFirearm());
  TS_ASSERT(p.inventory.add(18,2,255));TS_ASSERT(p.inventory.add(18,7,7));
  TS_ASSERT(p.reloadFirearm());TS_ASSERT_EQUALS(p.firearmRounds(6),6U);TS_ASSERT_EQUALS(p.inventory.count(18),4U);TS_ASSERT_EQUALS(p.inventory.count(17),12U);
  TS_ASSERT(!p.reloadFirearm());TS_ASSERT(!p.fireHandgun());
 }
 void testPartialRackRoundsSurviveDiskFormatWithoutFreeShells() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();TS_ASSERT(takeRackGun(p,6));TS_ASSERT(p.equipWeapon(6));
  TS_ASSERT(p.fireFirearm());TS_ASSERT(p.fireFirearm());p.shotgunHeadCounter=17;TS_ASSERT(placeRackGun(p,1));TS_ASSERT_EQUALS(p.shotgunRackRounds,4U);
  Common::Array<byte> bytes;Common::String error;ProgressState saved;
  TS_ASSERT(encodeProgress(p,bytes,error));TS_ASSERT(decodeProgress(bytes,saved,error));TS_ASSERT(takeRackGun(saved,6));
  TS_ASSERT_EQUALS(saved.firearmRounds(6),4U);TS_ASSERT_EQUALS(saved.shotgunHeadCounter,17U);TS_ASSERT(saved.equipWeapon(6));
  for(uint i=0;i<4;++i)TS_ASSERT(saved.fireFirearm());TS_ASSERT(!saved.fireFirearm());
  TS_ASSERT(placeRackGun(saved,1));TS_ASSERT(takeRackGun(saved,6));TS_ASSERT_EQUALS(saved.firearmRounds(6),0U);
  TS_ASSERT(saved.storeItem(1));TS_ASSERT_EQUALS(saved.itemBox.slots[0].ammunition,0U);TS_ASSERT(saved.retrieveItem(0));TS_ASSERT_EQUALS(saved.firearmRounds(6),0U);
 }
 void testVersion15RackMigrationDefaultsToOriginalSix() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();Common::Array<byte> bytes;Common::String error;ProgressState saved;
  TS_ASSERT(encodeProgress(p,bytes,error));bytes.resize(2784);WRITE_LE_UINT16(bytes.data()+4,15);WRITE_LE_UINT16(bytes.data()+6,2784);
  Common::CRC32 crc;WRITE_LE_UINT32(bytes.data()+2780,crc.crcFast(bytes.data(),2780));
  TS_ASSERT(decodeProgress(bytes,saved,error));TS_ASSERT_EQUALS(saved.shotgunRackRounds,6U);TS_ASSERT(takeRackGun(saved,6));TS_ASSERT_EQUALS(saved.firearmRounds(6),6U);
  p.shotgunRackRounds=7;TS_ASSERT(!encodeProgress(p,bytes,error));
 }
};
