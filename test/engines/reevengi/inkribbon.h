/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/gameplay.h"
class HDInkRibbonTestSuite : public CxxTest::TestSuite {
public:
 void testRecoveredMansionBundlesHonorOriginalDifficultyAndPositions(){
  using namespace Reevengi::HD;const uint rooms[]={15,22,9,2,17},counts[]={16,11,9,6,20},indices[]={2,8,0,2,1},bits[]={178,211,187,67,201};
  for(uint profile=0;profile<5;++profile)for(uint difficulty=0;difficulty<4;++difficulty){Common::Array<RoomEvent> e;e.resize(counts[profile]);auto &a=e[indices[profile]];a.type=profile==3 ? 12:4;a.number=profile==3 ? 3:0;a.areaType=17;a.floor=2;a.polygon.push_back(Math::Vector2d(0,0));a.polygon.push_back(Math::Vector2d(100,0));a.polygon.push_back(Math::Vector2d(100,100));a.polygon.push_back(Math::Vector2d(0,100));Common::Array<RoomPickup> p;Common::String error;
   TS_ASSERT(appendInkRibbonPickups(profile==2 ? 2:1,rooms[profile],e,difficulty,p,error));const bool available=profile==0 ? (difficulty==0 || difficulty==3):profile==1 ? difficulty!=2:true;TS_ASSERT_EQUALS(p.size(),available ? 1U:0U);if(p.empty())continue;TS_ASSERT_EQUALS(p[0].item,68U);TS_ASSERT_EQUALS(p[0].quantity,3U);TS_ASSERT_EQUALS(p[0].collectedBit,bits[profile]);TS_ASSERT(p[0].hasModel);TS_ASSERT_EQUALS(p[0].searchCut,profile==3 ? 3:profile==4 ? 4:-1);
   if(profile==3)TS_ASSERT_DELTA(p[0].position.y(),83.79661560058594f,.0001f);if(profile==4)TS_ASSERT_DELTA(p[0].position.y(),31.5f,.0001f);
   if(profile==2)TS_ASSERT_DELTA(p[0].position.y(),230.f,.0001f);
   ProgressState state;state.startChris(difficulty);TS_ASSERT(pickupAvailable(p[0],state));TS_ASSERT(state.collectPickup(68,3,bits[profile],Inventory::kMaxQuantity));TS_ASSERT(state.useInkRibbon());TS_ASSERT_EQUALS(state.inventory.count(68),2U);TS_ASSERT(!pickupAvailable(p[0],state));Common::Array<byte> bytes;ProgressState restored;TS_ASSERT(encodeProgress(state,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT_EQUALS(restored.inventory.count(68),2U);TS_ASSERT(!pickupAvailable(p[0],restored));
  }
 }
 void testMalformedOrDuplicateRibbonBindingPreservesExistingObjects(){using namespace Reevengi::HD;Common::Array<RoomEvent> events;Common::Array<RoomPickup> pickups;RoomPickup other;other.item=32;other.event=1;other.collectedBit=133;pickups.push_back(other);Common::String error;TS_ASSERT(!appendInkRibbonPickups(1,15,events,0,pickups,error));TS_ASSERT_EQUALS(pickups.size(),1U);events.resize(16);auto &a=events[2];a.type=4;a.number=0;a.areaType=17;for(uint i=0;i<4;++i)a.polygon.push_back(Math::Vector2d(i&1,i>>1));TS_ASSERT(appendInkRibbonPickups(1,15,events,0,pickups,error));TS_ASSERT_EQUALS(pickups.size(),2U);TS_ASSERT(!appendInkRibbonPickups(1,15,events,0,pickups,error));TS_ASSERT_EQUALS(pickups.size(),2U);TS_ASSERT(!appendInkRibbonPickups(1,15,events,4,pickups,error));TS_ASSERT_EQUALS(pickups[0].item,32U);}
};
