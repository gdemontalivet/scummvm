#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/pianostory.h"
class HDPianoStoryTestSuite : public CxxTest::TestSuite {
public:
	void testOriginalEntryBranchesAcrossAllFourStoryBits() {
		using namespace Reevengi::HD;
		// Independent original4a97c0 call traces, bits70/74/71/2.
		const int motions[]={-1,2,-1,3,-1,3,-1,3,-1,-1,-1,3,-1,-1,-1,-1};
		for(uint mask=0;mask<16;++mask){ProgressState p;p.startChris();const uint bits[]={70,74,71,2};for(uint i=0;i<4;++i)p.campaign.set(0,bits[i],(mask>>i)&1);
			const PianoEntry entry=pianoEntry(p);TS_ASSERT_EQUALS(entry.scoreUse,!(mask&1));TS_ASSERT_EQUALS(entry.completion,(mask&7)==3);
			TS_ASSERT_EQUALS(entry.rebeccaMotion,motions[mask]);TS_ASSERT_EQUALS(entry.talk,(mask&1) && !entry.completion && !(mask&8));
		}
	}
	void testPracticeUsesOnlyOriginalHallAndMedicalVisitGates() {
		using namespace Reevengi::HD;
		for(uint stage=1;stage<=3;++stage)for(uint room=0;room<32;++room){ProgressState p;p.startChris();p.campaign.set(0,70);p.campaign.set(0,75);
			const bool visit=stage==1 && (room==0 || room==6);TS_ASSERT_EQUALS(pianoPracticeVisit(p,stage,room),visit);TS_ASSERT_EQUALS(p.campaign.get(0,74),visit);
			TS_ASSERT_EQUALS(p.campaign.get(0,2),stage==1 && room==6);TS_ASSERT(!p.campaign.get(0,71));TS_ASSERT(!p.campaign.get(1,75));
			TS_ASSERT(!pianoPracticeVisit(p,stage,room));
		}
	}
	void testCompleteScoreIsConsumedFromExactlyItsSelectedSlot() {
		using namespace Reevengi::HD;ProgressState p;p.startChris();TS_ASSERT(p.inventory.add(32));TS_ASSERT(p.inventory.add(129));
		TS_ASSERT(!finishPianoLesson(p,1));TS_ASSERT(!p.campaign.get(0,70));TS_ASSERT(p.inventory.add(71));
		uint slot=0;while(slot<p.inventory.capacity && p.inventory.slots[slot].item!=71)++slot;
		TS_ASSERT(finishPianoLesson(p,slot));TS_ASSERT(!p.inventory.count(71));TS_ASSERT_EQUALS(p.inventory.count(32),1U);TS_ASSERT_EQUALS(p.inventory.count(129),1U);
		TS_ASSERT(p.campaign.get(0,70));TS_ASSERT(!p.campaign.get(0,74));TS_ASSERT(!p.campaign.get(0,71));TS_ASSERT(!p.campaign.get(1,75));TS_ASSERT(!finishPianoLesson(p,slot));
	}
	void testCompletionRequiresVisitAndPublishesOnlyOriginalOutcome() {
		using namespace Reevengi::HD;ProgressState p;p.startChris();p.campaign.set(0,70);p.campaign.set(3,133);p.campaign.set(0,74);
		p.health=0;TS_ASSERT(!finishPianoCompletion(p));p.health=700;TS_ASSERT(finishPianoCompletion(p));TS_ASSERT_EQUALS(p.health,700U);
		TS_ASSERT(p.campaign.get(0,71));TS_ASSERT(p.campaign.get(1,75));TS_ASSERT(p.campaign.get(3,133));TS_ASSERT(!p.campaign.get(0,72));TS_ASSERT(!p.campaign.get(0,73));TS_ASSERT(!finishPianoCompletion(p));
		for(uint cut=0;cut<10;++cut){TS_ASSERT_EQUALS(pianoScreen(cut,false),cut);TS_ASSERT_EQUALS(pianoScreen(cut,true),cut==1 ? 7U : cut==6 ? 8U : cut);}
	}
	void testEmblemExchangePreservesWoodAndNativeSaveConservation() {
		using namespace Reevengi::HD;ProgressState p;p.startChris();TS_ASSERT(p.takeEmblem());p.campaign.set(0,70);p.campaign.set(0,74);
		TS_ASSERT(finishPianoCompletion(p));TS_ASSERT(p.campaign.get(3,134));TS_ASSERT_EQUALS(pianoEmblem(p),70U);
		TS_ASSERT(takePianoEmblem(p,70));TS_ASSERT(p.campaign.get(0,73));TS_ASSERT_EQUALS(p.inventory.count(70),1U);TS_ASSERT_EQUALS(pianoEmblem(p),0U);TS_ASSERT(!takePianoEmblem(p,70));
		uint slot=0;while(slot<p.inventory.capacity && p.inventory.slots[slot].item!=69)++slot;TS_ASSERT(placePianoEmblem(p,slot));
		TS_ASSERT_EQUALS(pianoEmblem(p),69U);TS_ASSERT(!p.inventory.count(69));TS_ASSERT(p.campaign.get(3,132));TS_ASSERT(!p.campaign.get(3,134));
		Common::Array<byte> bytes;Common::String error;TS_ASSERT(encodeProgress(p,bytes,error));ProgressState loaded;TS_ASSERT(decodeProgress(bytes,loaded,error));TS_ASSERT_EQUALS(pianoEmblem(loaded),69U);
		TS_ASSERT(takePianoEmblem(p,69));TS_ASSERT_EQUALS(p.inventory.count(69),1U);TS_ASSERT_EQUALS(pianoEmblem(p),0U);
		slot=0;while(slot<p.inventory.capacity && p.inventory.slots[slot].item!=70)++slot;TS_ASSERT(placePianoEmblem(p,slot));TS_ASSERT_EQUALS(pianoEmblem(p),70U);TS_ASSERT(!p.inventory.count(70));TS_ASSERT(encodeProgress(p,bytes,error));
	}
	void testFullBagAndUnavailablePuzzlePreserveTheEmblem() {
		using namespace Reevengi::HD;ProgressState p;p.startChris();TS_ASSERT(!takePianoEmblem(p,70));p.campaign.set(1,75);p.campaign.set(3,134);
		while(p.inventory.add(44)){}TS_ASSERT(!takePianoEmblem(p,70));TS_ASSERT(!p.campaign.get(3,135));TS_ASSERT(!p.campaign.get(0,73));
		p.inventory.remove(1);p.campaign.set(1,64);TS_ASSERT(!takePianoEmblem(p,70));TS_ASSERT(!p.campaign.get(3,135));
	}
	void testGateDelayAndClampsAtVariableSourceSteps() {
		using namespace Reevengi::HD;
		for(float units:{.5f,1.0f,3.0f}){PianoGate gate;gate.height=0;gate.wait=40;gate.direction=1;bool finished=false;
			for(uint i=0;i<uint(40/units);++i){TS_ASSERT(advancePianoGate(gate,units,finished));TS_ASSERT(!finished);TS_ASSERT_EQUALS(gate.height,0);}
			for(uint i=0;i<500 && !finished;++i)TS_ASSERT(advancePianoGate(gate,units,finished));TS_ASSERT(finished);TS_ASSERT_EQUALS(gate.height,239.5f);TS_ASSERT_EQUALS(gate.direction,0);
			gate.direction=-1;finished=false;for(uint i=0;i<500 && !finished;++i)TS_ASSERT(advancePianoGate(gate,units,finished));TS_ASSERT(finished);TS_ASSERT_EQUALS(gate.height,0);TS_ASSERT_EQUALS(gate.direction,0);
		}
		PianoGate gate;gate.direction=-1;bool done=true;TS_ASSERT(!advancePianoGate(gate,0,done));TS_ASSERT(!done);TS_ASSERT_EQUALS(gate.height,239.5f);
	}

};
