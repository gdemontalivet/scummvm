#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/artroom.h"
#include "engines/reevengi/hd/enemycombat.h"
#include "common/crc.h"
#include "common/endian.h"
class HDArtRoomTestSuite : public CxxTest::TestSuite {
public:
 void testLadderContactRequiresARealFaceFacingAndFloor(){
  using namespace Reevengi::HD;const auto b=artLadderBody();const Math::Vector3d origin(340,0,-89),east=origin+b.center+Math::Vector3d(b.halfX+30,-b.center.y(),0);
  TS_ASSERT_EQUALS(artLadderContact(origin,east,-float(M_PI/2)),1U);TS_ASSERT_EQUALS(artLadderContact(origin,east,float(M_PI/2)),0U);
  TS_ASSERT_EQUALS(artLadderContact(origin,east+Math::Vector3d(0,100,0),-float(M_PI/2)),0U);
  ArtRoomScene scene;SceneMesh mesh;TS_ASSERT(!buildArtRoomCollision(scene,mesh));scene.loaded=true;scene.baseCollision.vertices.push_back(Math::Vector3d());TS_ASSERT(buildArtRoomCollision(scene,mesh));TS_ASSERT_EQUALS(mesh.triangles.size(),10U);
 }
 void testDaggerUsesSeparateInventoryAndSurvivesSaveMigration(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();while(p.inventory.add(34)){}
  TS_ASSERT(p.collectPickup(112,1,82));TS_ASSERT_EQUALS(p.defensiveDaggers,1U);TS_ASSERT_EQUALS(p.inventory.count(112),0U);TS_ASSERT(!p.collectPickup(112,1,82));
  Common::Array<byte> bytes;Common::String error;TS_ASSERT(encodeProgress(p,bytes,error));ProgressState read;TS_ASSERT(decodeProgress(bytes,read,error));TS_ASSERT_EQUALS(read.defensiveDaggers,1U);
  bytes.resize(2920);WRITE_LE_UINT16(bytes.data()+4,17);WRITE_LE_UINT16(bytes.data()+6,2920);const Common::CRC32 crc;WRITE_LE_UINT32(bytes.data()+2916,crc.crcFast(bytes.data(),2916));
  TS_ASSERT(decodeProgress(bytes,read,error));TS_ASSERT_EQUALS(read.defensiveDaggers,0U);TS_ASSERT(read.campaign.get(3,82));
  p.defensiveDaggers=255;TS_ASSERT(!p.collectPickup(112,1,83));TS_ASSERT(!p.campaign.get(3,83));p.startChris();TS_ASSERT_EQUALS(p.defensiveDaggers,0U);
 }
 void testAlcoveEncounterUsesOriginalIdentityAndOneShotFlag(){
  using namespace Reevengi::HD;CampaignFlags flags;uint id=0;
  TS_ASSERT_EQUALS(enemyPattern(1,7,flags,0),-1);flags.set(1,46);TS_ASSERT_EQUALS(enemyPattern(1,7,flags,0),16);
  TS_ASSERT(enemyPersistentId(1,7,0,id));TS_ASSERT_EQUALS(id,140U);TS_ASSERT(ordinaryZombieProfile(1,7,140,"em10"));
 }
};
