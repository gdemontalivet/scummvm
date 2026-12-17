/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/bathroom.h"
class HDBathroomTestSuite : public CxxTest::TestSuite {
 Common::Array<Reevengi::HD::RoomEvent> events(){Common::Array<Reevengi::HD::RoomEvent> e;e.resize(15);e[5].type=0;e[5].number=1;e[5].areaType=17;e[8].type=4;e[8].number=77;e[8].areaType=17;e[8].polygon.push_back(Math::Vector2d(240,-180));e[8].polygon.push_back(Math::Vector2d(440,-180));e[8].polygon.push_back(Math::Vector2d(440,-60));e[8].polygon.push_back(Math::Vector2d(240,-60));return e;}
public:
 void testOverlappingBathroomDoorRegionsSelectOnlyTheCurrentSide(){
  using namespace Reevengi::HD;Common::Array<RoomDoor> d;d.resize(6);Common::String error;
  for(uint i:{1U,3U}){d[i].stage=1;d[i].room=9;d[i].enabled=true;
   const float lo=i==1?166.692825f:95.121178f,hi=i==1?293.167542f:214.257721f;
   d[i].polygon.push_back(Math::Vector2d(223,lo));d[i].polygon.push_back(Math::Vector2d(223,hi));d[i].polygon.push_back(Math::Vector2d(320,hi));d[i].polygon.push_back(Math::Vector2d(320,lo));
  }
  d[1].destination=Math::Vector3d(242.750565f,-1.875943f,254.760696f);d[3].destination=Math::Vector3d(246.446442f,-1.875943f,136.302155f);
  const Math::Vector3d corridor(270,-1.875943f,238);
  TS_ASSERT_EQUALS(facingDoor(d,corridor,float(M_PI)),1);
  TS_ASSERT(configureBathroomDoors(d,corridor,error));TS_ASSERT_EQUALS(facingDoor(d,corridor,float(M_PI)),3);
  TS_ASSERT(configureBathroomDoors(d,d[3].destination,error));TS_ASSERT(d[1].enabled);TS_ASSERT(!d[3].enabled);
  TS_ASSERT(configureBathroomDoors(d,d[1].destination,error));TS_ASSERT(!d[1].enabled);TS_ASSERT(d[3].enabled);
  d.resize(3);TS_ASSERT(!configureBathroomDoors(d,corridor,error));
 }
 void testDrainSwitchesOnlyOriginalCameraPairAndInteraction(){using namespace Reevengi::HD;auto e=events();Common::String error;TS_ASSERT(configureBathroomEvents(e,false,error));TS_ASSERT(e[5].enabled);TS_ASSERT(!e[8].enabled);TS_ASSERT(configureBathroomEvents(e,true,error));TS_ASSERT(!e[5].enabled);TS_ASSERT(e[8].enabled);e[8].number=78;TS_ASSERT(!configureBathroomEvents(e,false,error));TS_ASSERT(e[8].enabled);for(uint cut=0;cut<41;++cut){TS_ASSERT_EQUALS(bathroomScreen(cut,false),cut);TS_ASSERT_EQUALS(bathroomScreen(cut,true),(cut==12 || cut==13) ? cut+4 : cut);}}
 void testOldKeyIsGatedCollectedOnceAndRetainsStackInSavedState(){using namespace Reevengi::HD;auto e=events();Common::Array<RoomPickup> p;Common::String error;TS_ASSERT(bindRoomPickups(1,9,e,p,error));TS_ASSERT_EQUALS(p.size(),1U);if(p.empty())return;TS_ASSERT_EQUALS(p[0].item,44U);TS_ASSERT_EQUALS(p[0].collectedBit,77U);TS_ASSERT_EQUALS(p[0].sourceFlags,8U);TS_ASSERT_DELTA(p[0].position.y(),26.5f,.001f);ProgressState state;state.startChris();TS_ASSERT(!pickupAvailable(p[0],state));state.campaign.set(1,37);TS_ASSERT(pickupAvailable(p[0],state));TS_ASSERT(state.collectPickup(44,1,77,Inventory::kMaxQuantity));TS_ASSERT(!pickupAvailable(p[0],state));TS_ASSERT(!state.collectPickup(44,1,77,Inventory::kMaxQuantity));Common::Array<byte> data;ProgressState restored;TS_ASSERT(encodeProgress(state,data,error));TS_ASSERT(decodeProgress(data,restored,error));TS_ASSERT(restored.campaign.get(1,37));TS_ASSERT(restored.campaign.get(3,77));TS_ASSERT_EQUALS(restored.inventory.count(44),1U);}
};
