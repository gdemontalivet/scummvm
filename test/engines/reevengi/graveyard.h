#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/graveyard.h"
class HDGraveyardTestSuite : public CxxTest::TestSuite {
public:
 void testMaskProfilesKeepTheOriginalItemFaceFlagAndCutMapping() {
  using namespace Reevengi::HD;
  const uint items[]={126,127,128,125},cuts[]={16,18,19,17};
  for(uint i=0;i<4;++i){const auto *mask=cryptMaskProfile(items[i]);TS_ASSERT(mask);TS_ASSERT_EQUALS(mask->bit,50+i);TS_ASSERT_EQUALS(mask->inspectArea,6+i);TS_ASSERT_EQUALS(mask->useArea,10+i);TS_ASSERT_EQUALS(mask->cut,cuts[i]);TS_ASSERT_EQUALS(mask->message,3+i*2);}
  TS_ASSERT(!cryptMaskProfile(124));TS_ASSERT(!cryptMaskProfile(129));
 }
 void testMaskPlacementsAreOrderIndependentAtomicAndPersistWithoutBossRewards() {
  using namespace Reevengi::HD;ProgressState progress;progress.startChris();
  const uint items[]={128,125,127,126};for(uint item:items)TS_ASSERT(progress.inventory.add(item));
  TS_ASSERT(!placeCryptMask(progress,1));TS_ASSERT_EQUALS(cryptMaskCount(progress),0U);progress.campaign.set(1,49);
  for(uint i=0;i<4;++i){
   uint slot=0;while(slot<progress.inventory.capacity && progress.inventory.slots[slot].item!=items[i])++slot;
   TS_ASSERT(placeCryptMask(progress,slot));TS_ASSERT_EQUALS(cryptMaskCount(progress),i+1);TS_ASSERT_EQUALS(progress.inventory.count(items[i]),0U);
   bool empty=false;for(uint k=0;k<progress.inventory.capacity;++k){if(!progress.inventory.slots[k].item)empty=true;else TS_ASSERT(!empty);}
   Common::Array<byte> data;Common::String error;ProgressState loaded;TS_ASSERT(encodeProgress(progress,data,error));TS_ASSERT_EQUALS(data.size(),uint(kProgressSaveSize));TS_ASSERT(decodeProgress(data,loaded,error));TS_ASSERT_EQUALS(cryptMaskCount(loaded),i+1);progress=loaded;
  }
  TS_ASSERT(!progress.campaign.get(2,166));TS_ASSERT(!progress.campaign.get(3,107));TS_ASSERT_EQUALS(progress.inventory.count(53),0U);
  TS_ASSERT(progress.inventory.add(125));TS_ASSERT(!placeCryptMask(progress,1));TS_ASSERT_EQUALS(progress.inventory.count(125),1U);
 }
 void testMaskRegionsDisableOnlyUsedItemSlotsAndRejectForeignProfiles() {
  using namespace Reevengi::HD;ProgressState progress;progress.startChris();Common::String error;Common::Array<RoomEvent> events;events.resize(30);
  const uint items[]={126,127,128,125};for(uint i=0;i<4;++i){events[10+i].type=11;events[10+i].number=items[i];events[6+i].number=i+2;}
  events[20].enabled=true;progress.campaign.set(1,51);
  TS_ASSERT(configureCryptMaskEvents(events,progress,error));for(uint i=0;i<4;++i){TS_ASSERT(events[6+i].enabled);TS_ASSERT_EQUALS(events[10+i].enabled,i!=1);}
  TS_ASSERT(events[20].enabled);events[12].number=125;const auto before=events;TS_ASSERT(!configureCryptMaskEvents(events,progress,error));TS_ASSERT_EQUALS(events[12].number,before[12].number);TS_ASSERT(!events[11].enabled);
 }
	void testOnlyTheActualArrowheadCanBeginAndNoProgressChangesBeforeCompletion() {
		using namespace Reevengi::HD; ProgressState progress; progress.startChris(); progress.inventory.add(21);
		TombOpening tomb; TS_ASSERT(!beginTombOpening(tomb,progress,1)); TS_ASSERT(!tomb.active());
		progress.inventory.slots[1].item=28;
		TS_ASSERT(beginTombOpening(tomb,progress,1)); TS_ASSERT(tomb.active()); TS_ASSERT(!tomb.arrowVisible());
		TS_ASSERT_EQUALS(progress.inventory.count(28),1U); TS_ASSERT(!progress.campaign.get(1,0x31));
		TS_ASSERT(!commitTombOpening(tomb,progress)); TS_ASSERT(!beginTombOpening(tomb,progress,1));
	}
	void testSourceInsertionWaitsTranslationCollisionThresholdAndCompletion() {
		using namespace Reevengi::HD; ProgressState progress; progress.startChris(); progress.inventory.add(28);
		TombOpening tomb; TS_ASSERT(beginTombOpening(tomb,progress,1)); TombStep step; uint inserted=0, sliding=0, collision=0, finished=0;
		for (uint i=0;i<9;++i) { TS_ASSERT(advanceTombOpening(tomb,100,step)); TS_ASSERT(!step.inserted); }
		TS_ASSERT(advanceTombOpening(tomb,100,step)); TS_ASSERT(step.inserted); inserted+=step.inserted;
		TS_ASSERT_EQUALS(tomb.phase,2U); TS_ASSERT(tomb.arrowVisible()); TS_ASSERT_EQUALS(tomb.wait,30);
		for (uint i=0;i<10;++i) { TS_ASSERT(advanceTombOpening(tomb,100,step)); sliding+=step.sliding; }
		TS_ASSERT_EQUALS(tomb.phase,3U); const float start=tomb.z;
		for (uint i=0;i<35;++i) { TS_ASSERT(advanceTombOpening(tomb,100,step)); collision+=step.collision; }
		TS_ASSERT_DELTA(tomb.z,start-210,0.01f); TS_ASSERT(!tomb.collisionChanged);
		TS_ASSERT(advanceTombOpening(tomb,100,step)); collision+=step.collision; TS_ASSERT(step.collision);
		while (tomb.active()) { TS_ASSERT(advanceTombOpening(tomb,100,step)); inserted+=step.inserted; sliding+=step.sliding; collision+=step.collision; finished+=step.finished; }
		TS_ASSERT_EQUALS(inserted,1U); TS_ASSERT_EQUALS(sliding,1U); TS_ASSERT_EQUALS(collision,1U); TS_ASSERT_EQUALS(finished,1U);
		TS_ASSERT(tomb.opened); TS_ASSERT(tomb.arrowVisible()); TS_ASSERT(tomb.z<=-2890);
		TS_ASSERT(commitTombOpening(tomb,progress)); TS_ASSERT_EQUALS(progress.inventory.count(28),0U);
		TS_ASSERT(progress.campaign.get(1,0x31)); TS_ASSERT(!progress.campaign.get(3,0xd7));
		TS_ASSERT(!commitTombOpening(tomb,progress)); TS_ASSERT(!advanceTombOpening(tomb,100,step));
	}
	void testChunkingPauseAndChangedOwnershipCannotCommitOrDuplicateTheOpening() {
		using namespace Reevengi::HD; ProgressState progress; progress.startChris(); progress.inventory.add(28);
		TombOpening a,b; TS_ASSERT(beginTombOpening(a,progress,1)); b=a; TombStep step; step.finished=true;
		TS_ASSERT(!advanceTombOpening(a,0,step)); TS_ASSERT(step.finished); TS_ASSERT_EQUALS(a.wait,30);
		for (uint i=0;i<800;++i) if (a.active()) TS_ASSERT(advanceTombOpening(a,10,step));
		for (uint i=0;i<80;++i) if (b.active()) TS_ASSERT(advanceTombOpening(b,100,step));
		TS_ASSERT(a.opened && b.opened);
		// Source deletes on the first step at/below the threshold; the
		// discarded object's final overshoot depends on the update size.
		TS_ASSERT(a.z<=-2890 && a.z>-2891); TS_ASSERT(b.z<=-2890 && b.z>-2896);
		progress.inventory.slots[1].item=21; TS_ASSERT(!commitTombOpening(a,progress));
		TS_ASSERT_EQUALS(progress.inventory.count(21),1U); TS_ASSERT(!progress.campaign.get(1,0x31));
	}
	void testOpenedEntranceFlagAndItemConsumptionSurviveTheExistingSaveSchema() {
		using namespace Reevengi::HD; ProgressState progress; progress.startChris(); progress.inventory.add(28);
		TombOpening tomb; TS_ASSERT(beginTombOpening(tomb,progress,1)); TombStep step;
		while (tomb.active()) TS_ASSERT(advanceTombOpening(tomb,100,step));
		TS_ASSERT(commitTombOpening(tomb,progress)); Common::Array<byte> bytes; Common::String error; ProgressState loaded;
		TS_ASSERT(encodeProgress(progress,bytes,error)); TS_ASSERT_EQUALS(bytes.size(),uint(kProgressSaveSize)); TS_ASSERT(decodeProgress(bytes,loaded,error));
		TS_ASSERT(loaded.campaign.get(1,0x31)); TS_ASSERT(!loaded.inventory.count(28));
		TombOpening reset; TS_ASSERT(!beginTombOpening(reset,loaded,1));
	}
};
