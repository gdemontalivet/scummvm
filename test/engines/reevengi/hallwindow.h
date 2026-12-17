#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/hallwindow.h"
#include "common/array.h"
#include "engines/reevengi/hd/gameplay.h"
class HDHallWindowTestSuite:public CxxTest::TestSuite {
 struct Host:Reevengi::HD::HallWindowHost {
  Common::Array<uint32> words;Common::Array<uint> requests,contacts;uint used=0,finished=0;bool touching=false;
  uint32 nextRandom()override{return words[used++];}
  bool contact(uint n)override{contacts.push_back(n);return touching;}
  void request(uint e)override{requests.push_back(e);}
  void finish()override{++finished;}
 };
public:
 void testTaskRegistrationKeepsDoorAndRichardGatesIndependent(){
  using namespace Reevengi::HD;CampaignFlags flags;TS_ASSERT_EQUALS(hallWindowTasks(flags),0U);
  flags.set(4,16);TS_ASSERT_EQUALS(hallWindowTasks(flags),1U);flags.set(0,98);TS_ASSERT_EQUALS(hallWindowTasks(flags),3U);
  flags.set(2,523);TS_ASSERT_EQUALS(hallWindowTasks(flags),2U);flags.set(2,20);TS_ASSERT_EQUALS(hallWindowTasks(flags),0U);
  flags=CampaignFlags();flags.set(0,99);TS_ASSERT_EQUALS(hallWindowTasks(flags),2U);flags.set(1,7);TS_ASSERT_EQUALS(hallWindowTasks(flags),0U);
  flags=CampaignFlags();flags.set(4,16);flags.set(0,98);flags.set(3,69);TS_ASSERT_EQUALS(hallWindowTasks(flags),2U);
  flags.set(3,69,false);flags.set(1,8);TS_ASSERT_EQUALS(hallWindowTasks(flags),2U);flags.set(1,7);TS_ASSERT_EQUALS(hallWindowTasks(flags),0U);
 }
 void testFirstWindowWaitRattleAndLaterContactUseOriginalIntervalsAndDrawOrder(){
  using namespace Reevengi::HD;HallWindowGate state;Host h;for(uint word:{179U,1U,119U,0U})h.words.push_back(word);
  TS_ASSERT(advanceHallWindowGate(state,h));TS_ASSERT_EQUALS(state.phase,1U);TS_ASSERT_EQUALS(state.remaining,299);TS_ASSERT_EQUALS(h.used,1U);
  TS_ASSERT(advanceHallWindowWait(state,298));TS_ASSERT(state.waiting);TS_ASSERT_EQUALS(state.remaining,1);
  TS_ASSERT(!advanceHallWindowGate(state,h));TS_ASSERT_EQUALS(h.used,1U);
  TS_ASSERT(advanceHallWindowWait(state,1));TS_ASSERT(!state.waiting);
  TS_ASSERT(advanceHallWindowGate(state,h));TS_ASSERT_EQUALS(h.requests.size(),1U);TS_ASSERT_EQUALS(h.requests[0],108U);TS_ASSERT_EQUALS(state.phase,3U);TS_ASSERT_EQUALS(state.remaining,239);TS_ASSERT_EQUALS(h.used,3U);
  TS_ASSERT(advanceHallWindowWait(state,240));TS_ASSERT_EQUALS(state.remaining,-1);h.touching=true;
  TS_ASSERT(advanceHallWindowGate(state,h));TS_ASSERT(state.finished);TS_ASSERT_EQUALS(h.finished,1U);TS_ASSERT_EQUALS(h.requests[1],104U);TS_ASSERT_EQUALS(h.contacts[0],10U);TS_ASSERT_EQUALS(h.used,4U);
 }
 void testFirstWindowOutsideContactRattlesWithoutProbabilityAndWaitsNextInvocation(){
  using namespace Reevengi::HD;HallWindowGate state;state.phase=3;Host h;h.words.push_back(0);h.words.push_back(0);
  TS_ASSERT(advanceHallWindowGate(state,h));TS_ASSERT_EQUALS(h.used,1U);TS_ASSERT_EQUALS(h.requests[0],107U);TS_ASSERT_EQUALS(state.phase,2U);TS_ASSERT(!state.waiting);
  TS_ASSERT(advanceHallWindowGate(state,h));TS_ASSERT_EQUALS(state.phase,3U);TS_ASSERT_EQUALS(state.remaining,120);TS_ASSERT_EQUALS(h.used,2U);
 }
 void testSecondWindowDelayedChoiceStillRequiresItsOriginalContact(){
  using namespace Reevengi::HD;HallWindowGate state;state.event=103;Host h;h.words.push_back(0x80000000U);h.words.push_back(2);h.touching=false;
  TS_ASSERT(advanceHallWindowGate(state,h));TS_ASSERT_EQUALS(h.used,0U);TS_ASSERT_EQUALS(state.phase,0U);
  h.touching=true;TS_ASSERT(advanceHallWindowGate(state,h));TS_ASSERT_EQUALS(state.phase,1U);TS_ASSERT_EQUALS(state.remaining,90);TS_ASSERT(state.waiting);
  TS_ASSERT(advanceHallWindowWait(state,90));h.touching=false;TS_ASSERT(advanceHallWindowGate(state,h));TS_ASSERT(h.requests.empty());TS_ASSERT_EQUALS(state.phase,1U);
  h.touching=true;TS_ASSERT(advanceHallWindowGate(state,h));TS_ASSERT_EQUALS(h.requests[0],110U);TS_ASSERT(state.finished);TS_ASSERT_EQUALS(h.used,2U);
 }
 void testSecondWindowIncludesBothImmediateAmbushesRattleOnlyDelayAndNoEncounter(){
  using namespace Reevengi::HD;
  const uint32 words[]={0,0x40000000U,0x60000000U,0xc0000000U,0xffffffffU};
  const uint events[]={109,110,113,0,0};
  for(uint i=0;i<5;++i){HallWindowGate state;state.event=103;Host h;h.touching=true;h.words.push_back(words[i]);h.words.push_back(0);
   TS_ASSERT(advanceHallWindowGate(state,h));if(events[i]){TS_ASSERT_EQUALS(h.requests[0],events[i]);TS_ASSERT(state.finished);}
   else if(i==3){TS_ASSERT(state.waiting);TS_ASSERT_EQUALS(state.phase,2U);TS_ASSERT_EQUALS(state.remaining,30);TS_ASSERT(advanceHallWindowWait(state,30));TS_ASSERT(advanceHallWindowGate(state,h));TS_ASSERT_EQUALS(h.requests[0],109U);}
   else {TS_ASSERT(state.finished);TS_ASSERT(h.requests.empty());TS_ASSERT_EQUALS(h.used,1U);}
  }
 }
 void testWaitAndFinishedGuardsConserveStateAndHost(){
  using namespace Reevengi::HD;HallWindowGate state;Host h;state.waiting=true;state.remaining=1;
  TS_ASSERT(!advanceHallWindowWait(state,-1));TS_ASSERT_EQUALS(state.remaining,1);TS_ASSERT(state.waiting);
  TS_ASSERT(advanceHallWindowWait(state,0));TS_ASSERT(state.waiting);TS_ASSERT(!advanceHallWindowGate(state,h));TS_ASSERT_EQUALS(h.used,0U);
  state.waiting=false;state.finished=true;TS_ASSERT(!advanceHallWindowGate(state,h));TS_ASSERT_EQUALS(h.finished,0U);
 }
};
