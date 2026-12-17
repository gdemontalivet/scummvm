#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/kitchen.h"
#include "engines/reevengi/hd/enemycombat.h"
class HDKitchenTestSuite:public CxxTest::TestSuite {
public:
 void testOriginalElevatorCurveHasFiniteLowerStopAndCannotRestartWhileMoving(){
  using namespace Reevengi::HD;KitchenScene s;Common::String error;s.loaded=true;s.elevatorY=500;
  TS_ASSERT(beginKitchenLowering(s,error));const auto initial=s.curve;
  TS_ASSERT(!beginKitchenLowering(s,error));TS_ASSERT_EQUALS(s.curve.offsets.size(),initial.offsets.size());
  float prior=500;uint frames=0;
  while(s.lowering && frames<601){TS_ASSERT(advanceKitchenLowering(s,1,error));TS_ASSERT(s.elevatorY>=0 && s.elevatorY<=prior);prior=s.elevatorY;++frames;}
  TS_ASSERT(!s.lowering);TS_ASSERT_EQUALS(s.elevatorY,0);TS_ASSERT(frames>100 && frames<601);TS_ASSERT(!beginKitchenLowering(s,error));
 }
 void testCharacterDifficultyPickupsAndExactKitchenEnemyIdentities(){
  using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(12);
  for(uint i:{3U,4U,6U}){events[i].type=4;events[i].enabled=true;events[i].areaType=17;for(uint k=0;k<4;++k)events[i].polygon.push_back(Math::Vector2d(0,0));}
  for(uint character=0;character<2;++character)for(uint difficulty=0;difficulty<4;++difficulty){
   Common::Array<RoomPickup> pickups;Common::String error;TS_ASSERT(bindRoomPickups(2,28,events,pickups,error,difficulty,character));
   const uint count=character ? (difficulty==2 ? 0:difficulty==1 ? 1:2):(difficulty==2 ? 1:difficulty==1 ? 2:3);TS_ASSERT_EQUALS(pickups.size(),count);
   for(const auto &p:pickups){TS_ASSERT(p.item==44 || p.item==112 || p.item==17);if(p.item==44){TS_ASSERT_EQUALS(character,0);TS_ASSERT_EQUALS(p.collectedBit,100);TS_ASSERT_EQUALS(p.event,4);TS_ASSERT_EQUALS(p.position.y(),135.5f);}}
  }
  for(uint i=0;i<4;++i){uint id=0;TS_ASSERT(enemyPersistentId(2,28,i,id));TS_ASSERT_EQUALS(id,i<2 ? 138+i:144+i);}
  TS_ASSERT(ordinaryZombieProfile(2,28,138,"em10"));TS_ASSERT(ordinaryZombieProfile(2,28,139,"em10"));TS_ASSERT(ordinaryZombieProfile(2,28,147,"em11"));TS_ASSERT(!ordinaryZombieProfile(2,28,147,"em10"));
 }
 void testKitchenOneTimeEncounterFlagAndHelmetMilestone(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();TS_ASSERT(!kitchenEncounterDone(p));
  p.campaign.set(1,40);TS_ASSERT(kitchenEncounterDone(p));p.campaign.set(1,40,false);p.campaign.set(3,69);TS_ASSERT(kitchenEncounterDone(p));
 }
};
