/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/specimen.h"
class HDSpecimenTestSuite:public CxxTest::TestSuite {
public:
 void testOriginalSwapRequiresBothEmptyBoardsAndCarriedObjects(){using namespace Reevengi::HD;ProgressState p;p.startChris();
  TS_ASSERT_EQUALS(specimenDisplayItem(p,0),116U);TS_ASSERT_EQUALS(specimenDisplayItem(p,1),115U);
  TS_ASSERT(!specimenReady(p));TS_ASSERT(!specimenTake(p,0,115));TS_ASSERT(specimenTake(p,0,116));TS_ASSERT(specimenTake(p,1,115));
  TS_ASSERT_EQUALS(specimenDisplayItem(p,0),0U);TS_ASSERT_EQUALS(specimenDisplayItem(p,1),0U);TS_ASSERT(!specimenTake(p,0,116));
  TS_ASSERT(specimenPlace(p,0,2));TS_ASSERT_EQUALS(specimenDisplayItem(p,0),115U);TS_ASSERT(!specimenPlace(p,0,1));
  TS_ASSERT(specimenPlace(p,1,1));TS_ASSERT_EQUALS(specimenDisplayItem(p,1),116U);TS_ASSERT(!specimenReady(p));TS_ASSERT(!specimenSolve(p));
  TS_ASSERT(specimenTake(p,1,116));TS_ASSERT(specimenTakeHook(p));TS_ASSERT(!specimenTakeHook(p));
  // The runtime table's ordinary116+117 recipe produces118; the item rules
  // own combining. This fixture starts at the recipe's validated result.
  p.inventory.slots[1].item=118;p.inventory.remove(2);TS_ASSERT(specimenPlace(p,1,1));
  TS_ASSERT(specimenReady(p));TS_ASSERT(specimenSolve(p));TS_ASSERT(!specimenSolve(p));TS_ASSERT(!specimenTake(p,0,115));
  TS_ASSERT_EQUALS(specimenDisplayItem(p,0),115U);TS_ASSERT(!specimenCollectCrest(p));TS_ASSERT(specimenReleaseBee(p));
  TS_ASSERT(!specimenReleaseBee(p));TS_ASSERT_EQUALS(specimenDisplayItem(p,0),0U);TS_ASSERT(specimenCollectCrest(p));TS_ASSERT(!specimenCollectCrest(p));
  TS_ASSERT_EQUALS(p.inventory.count(57),1U);TS_ASSERT(p.campaign.get(3,138));
 }
 void testFullInventoryConservesDisplayedItemsAndFinitePickups(){using namespace Reevengi::HD;ProgressState p;p.startChris();for(uint i=1;i<6;++i)TS_ASSERT(p.inventory.add(34));
  TS_ASSERT(!specimenTake(p,0,116));TS_ASSERT(!p.campaign.get(3,140));TS_ASSERT(!specimenTakeHook(p));TS_ASSERT(!p.campaign.get(3,141));
  p.campaign.set(1,70);p.campaign.set(1,79);TS_ASSERT(!specimenCollectCrest(p));TS_ASSERT(!p.campaign.get(3,138));p.inventory.remove(5);TS_ASSERT(specimenCollectCrest(p));
 }
 void testReversibleLocationFlagsPersistWithoutRespawningStoredSpecimens(){using namespace Reevengi::HD;ProgressState p;p.startChris();TS_ASSERT(specimenTake(p,1,115));TS_ASSERT(p.storeItem(1));TS_ASSERT(!specimenPlace(p,0,1));
  Common::Array<byte> b;Common::String e;ProgressState q;TS_ASSERT(encodeProgress(p,b,e));TS_ASSERT(decodeProgress(b,q,e));TS_ASSERT_EQUALS(specimenDisplayItem(q,1),0U);TS_ASSERT_EQUALS(q.itemBox.count(115),1U);
  TS_ASSERT(q.retrieveItem(0));TS_ASSERT(specimenTake(q,0,116));TS_ASSERT(specimenPlace(q,0,1));TS_ASSERT(q.campaign.get(1,73));TS_ASSERT(!q.campaign.get(3,139));
  TS_ASSERT(specimenTake(q,0,115));TS_ASSERT(specimenPlace(q,1,2));TS_ASSERT(!q.campaign.get(1,73));
 }
 void testEveryHeldAndPositionCombinationUsesOriginalSwitchPredicate(){using namespace Reevengi::HD;for(uint bits=0;bits<32;++bits){ProgressState p;p.startChris();p.campaign.set(3,139,bits&1);p.campaign.set(3,140,bits&2);p.campaign.set(1,73,bits&4);p.campaign.set(1,74,bits&8);p.campaign.set(1,72,bits&16);TS_ASSERT_EQUALS(specimenReady(p),bits==28);const auto before=p.campaign;TS_ASSERT_EQUALS(specimenSolve(p),bits==28);for(uint bank=0;bank<8;++bank)for(uint bit=0;bit<CampaignFlags::capacity(bank);++bit)if(bank!=1 || bit!=70)TS_ASSERT_EQUALS(p.campaign.get(bank,bit),before.get(bank,bit));}}
 void testEventConfigurationIsStrictAtomicAndReversible(){using namespace Reevengi::HD;Common::Array<RoomEvent> a;a.resize(17);const uint types[]={4,9,0,0,11,11,11,1,11,11,11,1,10,4,10,10,10};const uint numbers[]={0,2,3,1,115,116,118,128,115,116,118,129,3,1,0,1,2};for(uint i=0;i<17;++i){a[i].type=types[i];a[i].number=numbers[i];a[i].areaType=i>=4&&i<=11?16:17;}ProgressState p;p.startChris();Common::String e;TS_ASSERT(configureSpecimenEvents(a,p,e));TS_ASSERT(!a[4].enabled);TS_ASSERT(!a[8].enabled);TS_ASSERT(!a[13].enabled);TS_ASSERT(specimenTake(p,0,116));TS_ASSERT(configureSpecimenEvents(a,p,e));TS_ASSERT(a[4].enabled);TS_ASSERT(!a[8].enabled);a[6].number=0;const bool before=a[4].enabled;p.campaign.set(1,70);TS_ASSERT(!configureSpecimenEvents(a,p,e));TS_ASSERT_EQUALS(a[4].enabled,before);}
};
