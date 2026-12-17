#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/corpseburn.h"
#include "common/crc.h"
#include "common/endian.h"
class HDCorpseBurnTestSuite : public CxxTest::TestSuite {
public:
 void testOriginalFacingSampleUsesExpandedBoxPlanes(){
  using namespace Reevengi::HD;const Math::Vector3d root;
  TS_ASSERT(corpseBurnContains(Math::Vector3d(60,-70,70),0,root,0));
  TS_ASSERT(!corpseBurnContains(Math::Vector3d(60.01f,0,0),0,root,0));
  TS_ASSERT(!corpseBurnContains(Math::Vector3d(0,60.01f,0),0,root,0));
  TS_ASSERT(!corpseBurnContains(Math::Vector3d(0,-70.01f,0),0,root,0));
  TS_ASSERT(!corpseBurnContains(Math::Vector3d(0,0,70.01f),0,root,0));
  TS_ASSERT(corpseBurnContains(Math::Vector3d(0,0,125),float(M_PI),root,0));
  TS_ASSERT(!corpseBurnContains(Math::Vector3d(0,0,125),0,root,0));
  TS_ASSERT(corpseBurnContains(Math::Vector3d(90,0,0),0,root,float(M_PI/2)));
  TS_ASSERT(!corpseBurnContains(Math::Vector3d(111,0,0),0,root,float(M_PI/2)));
 }
 void testBurnedBodiesPersistSeparatelyFromDefeatAndHeadDestruction(){
  using namespace Reevengi::HD;ProgressState state;state.startChris();
  TS_ASSERT(!state.markZombieBurned(18));state.campaign.set(2,18);TS_ASSERT(state.markZombieBurned(18));
  TS_ASSERT(!state.zombieHeadDestroyed(18));TS_ASSERT(!state.zombieBurned(19));TS_ASSERT(!state.markZombieBurned(1024));
  Common::Array<byte> bytes;Common::String error;TS_ASSERT(encodeProgress(state,bytes,error));ProgressState restored;TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT(restored.zombieBurned(18));TS_ASSERT(!restored.zombieHeadDestroyed(18));
  state.startChris();TS_ASSERT(!state.zombieBurned(18));state.startJill();TS_ASSERT(!state.zombieBurned(18));
 }
 void testPreviousFuelRefillSavesLoadWithoutInventingBurnedBodies(){
  using namespace Reevengi::HD;ProgressState state;state.startChris();TS_ASSERT(state.inventory.add(27));state.fuelCanteenCharges=2;state.fuelTaken[0]=2;state.campaign.set(2,18);TS_ASSERT(state.markZombieBurned(18));
  Common::Array<byte> bytes;Common::String error;TS_ASSERT(encodeProgress(state,bytes,error));bytes.resize(2940);WRITE_LE_UINT16(bytes.data()+4,22);WRITE_LE_UINT16(bytes.data()+6,2940);Common::CRC32 crc;WRITE_LE_UINT32(bytes.data()+2936,crc.crcFast(bytes.data(),2936));
  ProgressState restored;TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT_EQUALS(restored.fuelCanteenCharges,2U);TS_ASSERT_EQUALS(restored.fuelTaken[0],2U);TS_ASSERT(restored.campaign.get(2,18));TS_ASSERT(!restored.zombieBurned(18));
 }
 void testInvalidBurnedIdentityDoesNotReplaceCurrentProgress(){
  using namespace Reevengi::HD;ProgressState state;state.startChris();state.burnedZombies[0]=1;Common::Array<byte> bytes;Common::String error;TS_ASSERT(!encodeProgress(state,bytes,error));
  state.burnedZombies[0]=0;TS_ASSERT(encodeProgress(state,bytes,error));WRITE_LE_UINT32(bytes.data()+2936,1);Common::CRC32 crc;WRITE_LE_UINT32(bytes.data()+bytes.size()-4,crc.crcFast(bytes.data(),bytes.size()-4));ProgressState restored;restored.health=777;TS_ASSERT(!decodeProgress(bytes,restored,error));TS_ASSERT_EQUALS(restored.health,777U);
 }
};
