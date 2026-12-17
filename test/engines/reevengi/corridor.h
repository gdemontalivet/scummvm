/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/corridor.h"
class HDCorridorTestSuite : public CxxTest::TestSuite {
public:
 void testParallelWallSlideUsesCentreSupportAndStillRefusesUnsupportedMovesAndOtherCabinet(){
  using namespace Reevengi::HD;CorridorScene scene;scene.loaded=true;
  for(const auto &v:{Math::Vector3d(-1000,0,390),Math::Vector3d(-1000,0,1000),Math::Vector3d(1000,0,390),Math::Vector3d(1000,0,1000)})scene.baseCollision.vertices.push_back(v);
  for(uint i=0;i<2;++i){SceneTriangle t;t.vertex[0]=i ? 2 : 0;t.vertex[1]=1;t.vertex[2]=i ? 3 : 2;t.surfaceNormal=Math::Vector3d(0,1,0);scene.baseCollision.triangles.push_back(t);}
  float ground;TS_ASSERT(!floorHeight(scene.baseCollision,-83,357,0,10,10,ground));
  TS_ASSERT(corridorCabinetStepClear(scene,0,Math::Vector3d(-1,0,0)));
  TS_ASSERT(!corridorCabinetStepClear(scene,0,Math::Vector3d(0,0,-10)));
  scene.positions[1]=scene.positions[0];TS_ASSERT(!corridorCabinetStepClear(scene,0,Math::Vector3d(-1,0,0)));
 }
 void testCabinetYawRotatesOriginalBoundsAndRequiresFacingContactOnTheSameFloor(){
  using namespace Reevengi::HD;
  for(uint i=0;i<2;++i){const auto body=corridorCabinetBody(i);const Math::Vector3d origin(100,0,200),east=origin+body.center+Math::Vector3d(body.halfX+30,-55,0);
   TS_ASSERT_EQUALS(body.halfX,i ? 48 : 63);TS_ASSERT_EQUALS(body.halfZ,i ? 63 : 48);
   TS_ASSERT_EQUALS(corridorCabinetContact(i,origin,east,-float(M_PI/2)),1U);TS_ASSERT_EQUALS(corridorCabinetContact(i,origin,east,float(M_PI/2)),0U);
   TS_ASSERT_EQUALS(corridorCabinetContact(i,origin,east+Math::Vector3d(0,100,0),-float(M_PI/2)),0U);
  }
 }
 void testEachCabinetCoversItsItemUntilMovedAndBothBodiesJoinCollision(){
  using namespace Reevengi::HD;CorridorScene scene;scene.loaded=true;scene.baseCollision.vertices.push_back(Math::Vector3d());
  RoomPickup dagger;dagger.position=Math::Vector3d(-87.1459f,.7f,391.4179f);RoomPickup ammo;ammo.position=Math::Vector3d(287.948f,.7f,-344.861f);
  TS_ASSERT(!corridorPickupExposed(scene,dagger));TS_ASSERT(!corridorPickupExposed(scene,ammo));
  scene.positions[0].z()-=130;TS_ASSERT(corridorPickupExposed(scene,dagger));TS_ASSERT(!corridorPickupExposed(scene,ammo));
  scene.positions[1].x()-=130;TS_ASSERT(corridorPickupExposed(scene,ammo));
  SceneMesh mesh;TS_ASSERT(buildCorridorCollision(scene,mesh));TS_ASSERT_EQUALS(mesh.triangles.size(),20U);TS_ASSERT_EQUALS(mesh.vertices.size(),17U);
  const auto original=mesh;TS_ASSERT(!buildCorridorCollision(scene,mesh,2));TS_ASSERT_EQUALS(mesh.vertices.size(),original.vertices.size());
 }
 void testOriginalHiddenAmmoMaskAndSeparateDaggerIdentityAcrossAllDifficulties(){
  using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(10);
  for(uint i=3;i<=4;++i){events[i].type=4;events[i].enabled=true;events[i].areaType=1;
   for(const auto &p:{Math::Vector2d(-10,-10),Math::Vector2d(-10,10),Math::Vector2d(10,10),Math::Vector2d(10,-10)})events[i].polygon.push_back(p);
  }
  for(uint difficulty=0;difficulty<4;++difficulty){Common::Array<RoomPickup> items;Common::String error;TS_ASSERT(bindRoomPickups(1,8,events,items,error,difficulty));TS_ASSERT_EQUALS(items.size(),2U);
   TS_ASSERT_EQUALS(items[0].item,17U);TS_ASSERT_EQUALS(items[0].quantity,15U);TS_ASSERT_EQUALS(items[0].collectedBit,192U);TS_ASSERT_EQUALS(items[1].item,112U);TS_ASSERT_EQUALS(items[1].collectedBit,193U);TS_ASSERT_DELTA(items[1].position.y(),.7f,.00001f);
   ProgressState progress;progress.startChris(difficulty);TS_ASSERT_EQUALS(pickupAvailable(items[0],progress),difficulty!=2);TS_ASSERT(pickupAvailable(items[1],progress));progress.campaign.set(3,193);TS_ASSERT(!pickupAvailable(items[1],progress));
  }
  events[4].type=10;Common::Array<RoomPickup> items;Common::String error;TS_ASSERT(!bindRoomPickups(1,8,events,items,error));TS_ASSERT(items.empty());
 }
};
