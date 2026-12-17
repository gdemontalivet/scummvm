/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/fireplace.h"
class HDFireplaceTestSuite : public CxxTest::TestSuite {
public:
 void testOriginalStudyCutPairsOnlySwapWhenLit() {
  using namespace Reevengi::HD;
  for(uint cut=0;cut<6;++cut){TS_ASSERT_EQUALS(fireplaceScreen(cut,false),cut);TS_ASSERT_EQUALS(fireplaceScreen(cut,true),(cut+3)%6);}
  TS_ASSERT_EQUALS(fireplaceScreen(9,true),9U);
 }
 void testStudyLightDisablesLighterAndSwitchesExaminationWithoutGivingMap() {
  using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(12);
  events[3].type=11;events[3].number=77;events[3].areaType=16;events[4].type=11;events[4].number=108;
  events[5].type=events[6].type=10;events[6].number=1;events[7].type=4;Common::String error;
  TS_ASSERT(configureFireplaceEvents(events,false,error));TS_ASSERT(events[3].enabled);TS_ASSERT(events[5].enabled);TS_ASSERT(!events[6].enabled);TS_ASSERT(!events[7].enabled);
  TS_ASSERT(configureFireplaceEvents(events,true,error));TS_ASSERT(!events[3].enabled);TS_ASSERT(!events[5].enabled);TS_ASSERT(events[6].enabled);TS_ASSERT(!events[7].enabled);
  events[4].number=69;TS_ASSERT(!configureFireplaceEvents(events,false,error));TS_ASSERT(events[6].enabled);TS_ASSERT(!events[3].enabled);
 }
 void testMountConservesInventoryAndRequiresBothFlagsForMap() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();TS_ASSERT(!placeFireplaceMount(p,0));TS_ASSERT(p.inventory.add(108));
  TS_ASSERT(placeFireplaceMount(p,1));TS_ASSERT_EQUALS(p.inventory.count(108),0U);TS_ASSERT(p.campaign.get(1,144));TS_ASSERT(!fireplaceMapAvailable(p));TS_ASSERT(!placeFireplaceMount(p,1));
  p.campaign.set(1,143);TS_ASSERT(fireplaceMapAvailable(p));p.campaign.set(3,466);TS_ASSERT(!fireplaceMapAvailable(p));
  Common::Array<byte> bytes;Common::String error;ProgressState restored;TS_ASSERT(encodeProgress(p,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT(restored.campaign.get(1,144));TS_ASSERT(restored.campaign.get(3,466));
 }
 void testMountCanBePlacedAfterFireAndInvalidUseNeverConsumesIt() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();p.campaign.set(1,143);p.inventory.add(108);p.health=0;TS_ASSERT(!placeFireplaceMount(p,1));TS_ASSERT_EQUALS(p.inventory.count(108),1U);
  p.health=1400;TS_ASSERT(!placeFireplaceMount(p,9));TS_ASSERT(placeFireplaceMount(p,1));TS_ASSERT(fireplaceMapAvailable(p));
 }
 void testEventPriorityAcrossBothOrdersAndCollectedState() {
  using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(12);events[3].type=events[4].type=11;events[3].number=77;events[3].areaType=16;events[4].number=108;events[5].type=events[6].type=10;events[6].number=1;events[7].type=4;Common::String error;
  for(bool lit:{false,true})for(bool mounted:{false,true})for(bool collected:{false,true}){
   TS_ASSERT(configureFireplaceEvents(events,lit,error,mounted,collected));TS_ASSERT_EQUALS(events[3].enabled,!lit);TS_ASSERT_EQUALS(events[4].enabled,!mounted);TS_ASSERT_EQUALS(events[7].enabled,lit && mounted && !collected);TS_ASSERT_EQUALS(events[6].enabled,lit && !mounted);
  }
 }
};
