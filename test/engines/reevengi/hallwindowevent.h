#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/hallwindow.h"
#include "common/array.h"
class HDHallWindowEventTestSuite:public CxxTest::TestSuite {
 struct Call{uint tag,a,b;Call(uint t,uint x=0,uint y=0):tag(t),a(x),b(y){}};
 struct Host:Reevengi::HD::HallWindowEventHost {
  Common::Array<Call> calls;uint actorIdentity=523,spawned=0,voices=0,protectedCalls=0,signals=0,finished=0;bool touching=false,done=false,dead=false;
  uint identity(uint slot)override{return slot ? actorIdentity:20;}
  bool defeated(uint id)override{calls.push_back(Call('D',id));return dead;}
  bool contact(uint n)override{calls.push_back(Call('C',n));return touching;}
  void flag(uint b,uint n)override{calls.push_back(Call('G',b,n));}
  void barrier(uint slot,bool enabled)override{calls.push_back(Call('B',slot,enabled));}
  void spawn(uint pattern,uint slot)override{spawned=pattern;calls.push_back(Call('N',pattern,slot));}
  void scenery(uint n,bool enabled)override{calls.push_back(Call('L',n,enabled));}
  void signal(uint slot,uint32 mask)override{++signals;calls.push_back(Call('S',slot,mask));}
  void protection(uint slot,float units)override{++protectedCalls;calls.push_back(Call('P',slot,uint(units)));}
  void mode(uint bit,bool enabled)override{calls.push_back(Call('M',bit,enabled));}
  void silence()override{calls.push_back(Call('Z'));}
  void fadeOut()override{calls.push_back(Call('O'));}
  void voice(uint slot,uint cue)override{++voices;calls.push_back(Call('V',slot,cue));}
  void sound(uint slot,uint cue)override{calls.push_back(Call('U',slot,cue));}
  void motion(uint slot,uint clip)override{calls.push_back(Call('T',slot,clip));}
  bool ready(uint slot)override{calls.push_back(Call('R',slot));return done;}
  void queue(uint event,uint parameter)override{calls.push_back(Call('Q',event,parameter));}
  void finish()override{++finished;calls.push_back(Call('F'));}
 };
 static bool resume(Reevengi::HD::HallWindowEvent &s,Host &h){using namespace Reevengi::HD;return (!s.waiting || advanceHallWindowWait(s,s.remaining)) && advanceHallWindowEvent(s,h);}
public:
 void testFirstWindowBreakRetainsProtectionReleaseObjectWaitAndDeathCleanup(){
  using namespace Reevengi::HD;HallWindowEvent s;Host h;
  TS_ASSERT(advanceHallWindowEvent(s,h));TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT(s.waiting);TS_ASSERT_EQUALS(s.remaining,1);TS_ASSERT_EQUALS(h.spawned,28U);TS_ASSERT_EQUALS(h.voices,1U);
  TS_ASSERT_EQUALS(h.calls[0].tag,uint('G'));TS_ASSERT_EQUALS(h.calls[0].b,149U);TS_ASSERT_EQUALS(h.calls[1].tag,uint('B'));TS_ASSERT_EQUALS(h.calls[2].b,8U);
  for(uint tick=1;tick<=68;++tick){TS_ASSERT(resume(s,h));TS_ASSERT_EQUALS(s.parameter,tick);if(tick==9)TS_ASSERT_EQUALS(h.signals,0U);if(tick==10)TS_ASSERT_EQUALS(h.signals,1U);}
  TS_ASSERT_EQUALS(h.protectedCalls,67U);TS_ASSERT_EQUALS(h.voices,1U);TS_ASSERT_EQUALS(s.phase,3U);
  TS_ASSERT(resume(s,h));TS_ASSERT_EQUALS(s.phase,3U);TS_ASSERT(!s.waiting);h.done=true;
  TS_ASSERT(advanceHallWindowEvent(s,h));TS_ASSERT_EQUALS(s.phase,4U);TS_ASSERT_EQUALS(s.remaining,10);
  TS_ASSERT(resume(s,h));TS_ASSERT_EQUALS(s.event,106U);TS_ASSERT_EQUALS(s.phase,0U);TS_ASSERT(!s.finished);
  TS_ASSERT(advanceHallWindowEvent(s,h));TS_ASSERT_EQUALS(h.finished,0U);
  h.dead=true;TS_ASSERT(advanceHallWindowEvent(s,h));TS_ASSERT(s.finished);TS_ASSERT_EQUALS(h.calls[h.calls.size()-3].tag,uint('O'));TS_ASSERT_EQUALS(h.calls[h.calls.size()-2].a,5U);
 }
 void testIdentityCheckIsForEnemy522Or523AndConservesAnUnboundEntry(){
  using namespace Reevengi::HD;
  for(uint id:{0U,20U,522U,523U}){HallWindowEvent s;s.event=105;s.parameter=99;Host h;h.actorIdentity=id;
   TS_ASSERT(advanceHallWindowEvent(s,h));TS_ASSERT_EQUALS(s.parameter,0U);
   if(id<522){TS_ASSERT(s.finished);TS_ASSERT_EQUALS(h.spawned,0U);TS_ASSERT_EQUALS(h.calls.size(),1U);}
   else{TS_ASSERT(!s.finished);TS_ASSERT_EQUALS(h.spawned,30U);TS_ASSERT_EQUALS(h.calls[0].b,id==522 ? 148U:149U);TS_ASSERT_EQUALS(h.signals,1U);TS_ASSERT_EQUALS(h.protectedCalls,0U);}
  }
 }
 void testSecondSlowEntryHasAnInitialWaitAndSeventyProtectionBoundary(){
  using namespace Reevengi::HD;HallWindowEvent s;s.event=109;Host h;h.touching=true;
  TS_ASSERT(advanceHallWindowEvent(s,h));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(h.spawned,31U);TS_ASSERT_EQUALS(h.voices,0U);
  TS_ASSERT(resume(s,h));TS_ASSERT_EQUALS(h.voices,1U);TS_ASSERT_EQUALS(h.signals,1U);TS_ASSERT_EQUALS(h.calls[h.calls.size()-1].b,3U);
  for(uint i=0;i<70;++i)TS_ASSERT(resume(s,h));TS_ASSERT_EQUALS(h.protectedCalls,69U);TS_ASSERT_EQUALS(s.phase,3U);
  h.done=true;TS_ASSERT(resume(s,h));TS_ASSERT_EQUALS(h.calls[h.calls.size()-1].tag,uint('L'));TS_ASSERT_EQUALS(h.calls[h.calls.size()-1].a,4U);TS_ASSERT_EQUALS(h.calls[h.calls.size()-1].b,0U);
  TS_ASSERT(resume(s,h));TS_ASSERT_EQUALS(s.event,111U);h.dead=true;TS_ASSERT(advanceHallWindowEvent(s,h));TS_ASSERT(s.finished);TS_ASSERT_EQUALS(h.calls[h.calls.size()-2].a,6U);
 }
 void testSecondNoticedEntryRemovesItsOverlayAtTwentyThreeBeforeObjectReadiness(){
  using namespace Reevengi::HD;HallWindowEvent s;s.event=110;Host h;
  TS_ASSERT(advanceHallWindowEvent(s,h));TS_ASSERT(resume(s,h));
  for(uint i=0;i<23;++i)TS_ASSERT(resume(s,h));TS_ASSERT_EQUALS(s.phase,3U);TS_ASSERT_EQUALS(h.signals,1U);TS_ASSERT_EQUALS(h.protectedCalls,0U);TS_ASSERT_EQUALS(h.calls[h.calls.size()-1].tag,uint('L'));TS_ASSERT_EQUALS(h.calls[h.calls.size()-1].b,0U);
  TS_ASSERT(resume(s,h));TS_ASSERT_EQUALS(s.phase,3U);TS_ASSERT(!s.waiting);TS_ASSERT_EQUALS(h.voices,1U);
 }
 void testRattleContactSuppressionAndItsTwoDifferentObjectPollingPolicies(){
  using namespace Reevengi::HD;
  for(uint event:{107U,108U,113U}){HallWindowEvent s;s.event=event;Host h;h.touching=true;
   TS_ASSERT(advanceHallWindowEvent(s,h));if(event!=113){TS_ASSERT(s.finished);TS_ASSERT_EQUALS(h.calls.size(),2U);continue;}
   TS_ASSERT(!s.finished);TS_ASSERT_EQUALS(h.calls[1].tag,uint('Q'));TS_ASSERT_EQUALS(h.calls[1].a,114U);TS_ASSERT_EQUALS(h.calls[1].b,1U);
  }
  for(uint event:{107U,108U}){HallWindowEvent s;s.event=event;Host h;TS_ASSERT(advanceHallWindowEvent(s,h));TS_ASSERT_EQUALS(h.calls[3].tag,uint('Q'));TS_ASSERT_EQUALS(h.calls[3].a,event==107 ? 115U:114U);TS_ASSERT(resume(s,h));TS_ASSERT_EQUALS(s.waiting,event==107);h.done=true;TS_ASSERT(resume(s,h));TS_ASSERT(s.finished);}
 }
 void testOriginalRattleSoundSequencesRetainAllCueAndWaitBoundaries(){
  using namespace Reevengi::HD;
  for(uint event:{114U,115U}){HallWindowEvent s;s.event=event;s.parameter=3;Host h;
   const uint delays114[]={11,24,15,24},delays115[]={19,11,20,10};
   for(uint i=0;i<4;++i){TS_ASSERT(resume(s,h));TS_ASSERT_EQUALS(s.remaining,event==114 ? delays114[i]:delays115[i]);TS_ASSERT_EQUALS(h.calls[h.calls.size()-1].a,1U);TS_ASSERT_EQUALS(h.calls[h.calls.size()-1].b,event==114 ? (i==0 ? 34U:36U):(i==3 ? 35U:36U));}
   TS_ASSERT(resume(s,h));TS_ASSERT(s.finished);TS_ASSERT_EQUALS(h.calls.size(),event==114 ? 5U:6U);if(event==115)TS_ASSERT_EQUALS(h.calls[4].b,36U);
  }
 }
};
