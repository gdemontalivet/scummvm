/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/cresttombs.h"
#include "engines/reevengi/hd/items.h"
class CrestTombsTestSuite : public CxxTest::TestSuite {
public:
 void testBothPanelDirectionsStayWithinTheFrameAndNeverJumpBackAtCompletion(){
  using namespace Reevengi::HD;
  for(bool opening:{true,false}){
   float pitch=opening ? kCrestTombClosedPitch:kCrestTombOpenPitch;
   uint steps=0;bool complete=false;
   while(!complete && steps<130){
    const float before=pitch;complete=stepCrestTombPitch(pitch,opening);++steps;
    TS_ASSERT(pitch>=kCrestTombClosedPitch && pitch<=kCrestTombOpenPitch);
    TS_ASSERT(opening ? pitch>=before:pitch<=before);
    TS_ASSERT(fabsf(pitch-before)<=.017454f);
   }
   TS_ASSERT(complete);TS_ASSERT(steps>=120 && steps<=121);
   const float endpoint=pitch;
   for(uint i=0;i<30;++i)TS_ASSERT(stepCrestTombPitch(pitch,opening));
   TS_ASSERT_EQUALS(pitch,endpoint);
  }
 }
 void testOwnedWindIsConsumedWithoutGrantingCrestsOrSkippingThePanel(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();p.inventory.add(57);
  TS_ASSERT(fitTombCrest(p,1));TS_ASSERT_EQUALS(p.inventory.count(57),0U);
  TS_ASSERT(p.campaign.get(1,61));TS_ASSERT(!p.campaign.get(1,56));TS_ASSERT(!p.campaign.get(3,113));
  for(uint item:{56U,58U,59U}){TS_ASSERT(!p.inventory.count(item));TS_ASSERT(!takeTombItem(p,item));}
  TS_ASSERT(!fitTombCrest(p,1));
 }
 void testAllSixSocketOrdersRequireTheCorrectBackButtonsAndConserveOwnership(){
  using namespace Reevengi::HD;const uint orders[][3]={{56,58,59},{56,59,58},{58,56,59},{58,59,56},{59,56,58},{59,58,56}};
  for(const auto &order:orders){ProgressState p;p.startChris();p.campaign.set(1,56);
   for(uint i=0;i<3;++i){const uint item=order[i];const auto *c=crestProfile(item);TS_ASSERT(takeTombItem(p,item));TS_ASSERT(!takeTombItem(p,item));
    uint slot=0;while(slot<p.inventory.capacity && p.inventory.slots[slot].item!=item)++slot;
    TS_ASSERT(!fitTombCrest(p,slot));p.campaign.set(6,item);TS_ASSERT(fitTombCrest(p,slot));TS_ASSERT(p.campaign.get(1,c->placed));TS_ASSERT(!p.inventory.count(item));TS_ASSERT_EQUALS(fittedTombCrests(p),i+1);
    TS_ASSERT(!p.campaign.get(1,57));TS_ASSERT(!takeTombItem(p,11));
   }
  }
 }
 void testFullBagAndDuplicateStorageRefusePickupWithoutLosingThePhysicalObject(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();p.campaign.set(1,56);while(p.inventory.add(34)){}
  TS_ASSERT(!takeTombItem(p,59));TS_ASSERT(!p.campaign.get(3,111));p.inventory.remove(1);TS_ASSERT(takeTombItem(p,59));
  p.campaign.set(3,111,false);TS_ASSERT(!takeTombItem(p,59));TS_ASSERT(!p.campaign.get(3,111));
 }
 void testReturnRecoveryAndLoadedMagnumSurviveTheExistingSaveFormat(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();p.campaign.set(1,56);p.campaign.set(1,61);
  TS_ASSERT(takeTombItem(p,56));TS_ASSERT(fitTombCrest(p,1,true));TS_ASSERT(!p.campaign.get(3,110));TS_ASSERT(takeTombItem(p,56));
  p.campaign.set(1,57);TS_ASSERT(takeTombItem(p,11));TS_ASSERT(!takeTombItem(p,11));TS_ASSERT(takeTombItem(p,57));
  TS_ASSERT(!p.campaign.get(1,61));TS_ASSERT(p.campaign.get(3,113));
  Common::Array<byte> data;Common::String error;ProgressState restored;TS_ASSERT(encodeProgress(p,data,error));TS_ASSERT(decodeProgress(data,restored,error));
  TS_ASSERT_EQUALS(restored.inventory.count(11),1U);uint rounds=0;for(const auto &slot:restored.inventory.slots)if(slot.item==11)rounds=slot.ammunition;TS_ASSERT_EQUALS(rounds,6U);TS_ASSERT(restored.campaign.get(3,109));
 }
 void testCrestButtonRequiresTheBackAndAnOwnedSingleCrest(){
  using namespace Reevengi::HD;ItemRules rules;rules.items.resize(133);auto &d=rules.items[56];d.name=196;d.examineType=5;d.examineMessage=198;
  ProgressState p;p.startChris();p.inventory.add(56);TS_ASSERT(!rules.examine(p,1,56,0,0));TS_ASSERT(!p.campaign.get(6,56));
  TS_ASSERT(rules.examine(p,1,56,0,float(M_PI)));TS_ASSERT(p.campaign.get(6,56));TS_ASSERT_EQUALS(p.inventory.count(56),1U);TS_ASSERT(!rules.examine(p,1,56,0,float(M_PI)));
 }
};
