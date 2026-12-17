/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/residence406.h"
#include <vector>
#include <cstring>
using namespace Reevengi::HD;
class Residence406TestSuite:public CxxTest::TestSuite {
public:
 static uint32 bits(float x){uint32 v;memcpy(&v,&x,4);return v;}
 struct Host:Residence406Host {
  uint32 flags=0,present=15,word=0,global[2]={},choice=0,pause=0,pauseOther=0;
  bool ready=true;int reject=-1;
  std::vector<std::vector<uint32>> trace;
  bool call(const Residence406Call&r,Residence406Reply&o)override {
   if(reject==int(r.operation))return false;bool record=true;
   switch(r.operation){
   case kBookDispatch:record=false;break;
   case kBookPause:o.a=pause;o.b=pauseOther;record=false;break;
   case kBookFlagRead:o.a=(flags&(r.b==156?1:2))!=0;record=false;break;
   case kBookFlagSet:flags|=r.b==156?1:2;break;
   case kBookCreate:o.actor=(present&(r.a==0x3a?1:2))?reinterpret_cast<void*>(uintptr_t(r.a-0x39)):nullptr;break;
   case kBookDoorOwner:o.actor=(present&4)?reinterpret_cast<void*>(uintptr_t(4)):nullptr;record=false;break;
   case kBookPickup:o.actor=(present&8)?reinterpret_cast<void*>(uintptr_t(3)):nullptr;break;
   case kBookBoundItem:o.actor=(present&2)?reinterpret_cast<void*>(uintptr_t(2)):nullptr;record=false;break;
   case kBookWordRead:o.a=word;record=false;break;
   case kBookWordWrite:word=r.b;record=false;break;
   case kBookGlobalBit:if(r.c)global[r.a==0x30]|=1U<<r.b;else global[r.a==0x30]&=~(1U<<r.b);break;
   case kBookChoice:o.a=choice;record=false;break;
   case kBookMessageSettled:o.a=ready;record=false;break;
   default:break;
   }
   if(record)trace.push_back({uint32(r.operation),r.a,r.b,r.c,r.d,r.e,uint32(uintptr_t(r.actor)),bits(r.p.x()),bits(r.p.y()),bits(r.p.z()),bits(r.w)});
   return true;
  }
  unsigned count(Residence406Operation op)const{unsigned n=0;for(const auto&r:trace)n+=r[0]==uint32(op);return n;}
  const std::vector<uint32> *nth(Residence406Operation op,unsigned i=0)const{for(const auto&r:trace)if(r[0]==uint32(op)){if(!i)return &r;--i;}return nullptr;}
 };
 void testInitialRoomCreatesBothAuthoredShelvesAndKeepsTheLowerDoorDisabled(){
  Host h;Residence406Room r;TS_ASSERT(initializeResidence406Room(r,&h));TS_ASSERT(r.initialized&&!r.refused);
  TS_ASSERT_EQUALS(h.count(kBookCreate),2U);TS_ASSERT_EQUALS(h.count(kBookLock),0U);TS_ASSERT_EQUALS(h.count(kBookRegisterBridge),2U);
  TS_ASSERT_EQUALS((*h.nth(kBookCreate))[7],bits(89.83300018310547f));TS_ASSERT_EQUALS((*h.nth(kBookCreate,1))[9],bits(-243.97000122070312f));
  TS_ASSERT_EQUALS((*h.nth(kBookDoorEnabled))[2],0U);TS_ASSERT_EQUALS(h.count(kBookScenario),0U);TS_ASSERT_EQUALS(h.flags,0U);
  TS_ASSERT_EQUALS((*h.nth(kBookCollisionBind))[1],2U);TS_ASSERT_EQUALS((*h.nth(kBookCollisionBind))[2],2U);
  TS_ASSERT(!initializeResidence406Room(r,&h));
 }
 void testSavedCompletionProfilesSelectTheExactSideAndLockBothProps(){
  for(uint32 flags=1;flags<4;++flags){Host h;h.flags=flags;Residence406Room r;TS_ASSERT(initializeResidence406Room(r,&h));
   TS_ASSERT_EQUALS(h.count(kBookLock),2U);TS_ASSERT_EQUALS(h.count(kBookQueryAnd),1U);TS_ASSERT_EQUALS(h.count(kBookRegisterBridge),0U);
   TS_ASSERT_EQUALS((*h.nth(kBookCreate))[9],bits(-335.3340148925781f));
   TS_ASSERT_EQUALS((*h.nth(kBookCreate,1))[7],bits(flags&1?322.8990173339844f:109.2979965209961f));
   TS_ASSERT_EQUALS((*h.nth(kBookDoorEnabled))[2],0U);TS_ASSERT_EQUALS(h.flags,flags);
  }
 }
 void testNullableFactoryOrAreaOwnersDoNotSkipTheOtherSourceServices(){
  for(uint32 present=0;present<16;++present){Host h;h.present=present;Residence406Room r;TS_ASSERT(initializeResidence406Room(r,&h));
   TS_ASSERT_EQUALS(h.count(kBookCreate),2U);TS_ASSERT_EQUALS(h.count(kBookFinalize),uint32(bool(present&1)+bool(present&2)));
   TS_ASSERT_EQUALS(h.count(kBookDoorEnabled),uint32(bool(present&4)));TS_ASSERT_EQUALS(h.count(kBookPickup),1U);
   TS_ASSERT_EQUALS(h.count(kBookBind),uint32(bool(present&1)+bool(present&2)+bool(present&8)));TS_ASSERT_EQUALS(h.count(kBookQueue),1U);
  }
 }
 void testOriginalRoomPickupKeepsItsIdentityAndRelativeTransform(){
  Host h;Residence406Room r;TS_ASSERT(initializeResidence406Room(r,&h));const auto &p=*h.nth(kBookPickup);
  TS_ASSERT_EQUALS(p[1],211U);TS_ASSERT_EQUALS(p[2],1U);TS_ASSERT_EQUALS(p[3],484U);TS_ASSERT_EQUALS(p[4],9U);TS_ASSERT_EQUALS(p[5],0U);
  TS_ASSERT_EQUALS(p[7],bits(21.80000114440918f));TS_ASSERT_EQUALS(p[8],bits(88.5f));TS_ASSERT_EQUALS(p[9],bits(15.699999809265137f));
 }
 void testPersistentContactCallbackTracksOnlyUnmovedSlotOne(){
  for(uint32 flags=0;flags<4;++flags)for(uint32 present:{0U,15U}){Host h;h.flags=flags;h.present=present;Residence406Task s;
   TS_ASSERT(initializeResidence406Task(101,s,&h));TS_ASSERT(advanceResidence406Task(s,&h));TS_ASSERT(!s.removed);
   TS_ASSERT_EQUALS(h.count(kBookContactUpdate),uint32(!flags&&bool(present&2)));TS_ASSERT_EQUALS(h.flags,flags);
  }
 }
 void testPointCallbacksCommitOnlyTheirOwnFlagAndMapUpdate(){
  for(uint32 event:{105U,106U}){Host h;Residence406Task s;TS_ASSERT(initializeResidence406Task(event,s,&h));TS_ASSERT(advanceResidence406Task(s,&h));
   TS_ASSERT_EQUALS(h.flags,event==105?1U:2U);TS_ASSERT_EQUALS(h.count(kBookAevEnabled),2U);TS_ASSERT_EQUALS(h.count(kBookMapUpdate),1U);
   TS_ASSERT_EQUALS(h.count(kBookDoorEnabled),0U);TS_ASSERT_EQUALS(h.count(kBookScenario),0U);TS_ASSERT(!s.removed);
  }
 }
 void testLadderQuestionWaitsForRealMessageAndDeclineRestoresControl(){
  Host h;h.word=14;Residence406Task s;TS_ASSERT(initializeResidence406Task(104,s,&h));TS_ASSERT(advanceResidence406Task(s,&h));
  TS_ASSERT(s.messageWait&&s.phase==1);TS_ASSERT_EQUALS(h.word,0U);TS_ASSERT_EQUALS(h.global[1],9U);
  h.ready=false;TS_ASSERT(advanceResidence406Task(s,&h));TS_ASSERT(!s.removed);TS_ASSERT_EQUALS(h.count(kBookScenario),0U);
  h.ready=true;h.choice=1;TS_ASSERT(advanceResidence406Task(s,&h));TS_ASSERT(s.removed);TS_ASSERT_EQUALS(h.global[1],0U);
  TS_ASSERT_EQUALS(h.count(kBookDoorEnabled),0U);TS_ASSERT_EQUALS(h.count(kBookScenario),0U);TS_ASSERT_EQUALS(h.flags,0U);
 }
 void testLadderAcceptEnablesOriginalAdrThenStartsScenarioOne(){
  for(uint32 present:{0U,15U}){Host h;h.present=present;Residence406Task s;TS_ASSERT(initializeResidence406Task(104,s,&h));
   TS_ASSERT(advanceResidence406Task(s,&h));TS_ASSERT(advanceResidence406Task(s,&h));TS_ASSERT(s.removed);
   TS_ASSERT_EQUALS(h.count(kBookScenario),1U);TS_ASSERT_EQUALS((*h.nth(kBookScenario))[1],1U);TS_ASSERT_EQUALS(h.count(kBookDoorEnabled),uint32(bool(present&4)));
   TS_ASSERT_EQUALS(h.flags,0U);TS_ASSERT_EQUALS(h.count(kBookPickup),0U);
  }
 }
 void testSharedPauseWordsHoldEveryCallbackAndMessageWait(){
  for(uint32 event:{101U,104U,105U,106U})for(uint32 other:{0U,1U}){Host h;Residence406Task s;TS_ASSERT(initializeResidence406Task(event,s,&h));
   if(other)h.pauseOther=32;else h.pause=32;TS_ASSERT(advanceResidence406Task(s,&h));TS_ASSERT(h.trace.empty());TS_ASSERT_EQUALS(s.phase,0U);TS_ASSERT_EQUALS(h.flags,0U);
  }
 }
 void testRefusedOwnerCannotCommitOrRunAgain(){
  Host h;h.reject=kBookCreate;Residence406Room r;TS_ASSERT(!initializeResidence406Room(r,&h));TS_ASSERT(r.refused&&!r.initialized);
  TS_ASSERT_EQUALS(h.count(kBookQueue),0U);h.reject=-1;TS_ASSERT(!initializeResidence406Room(r,&h));
  Host q;Residence406Task s;TS_ASSERT(initializeResidence406Task(105,s,&q));q.reject=kBookMapUpdate;
  TS_ASSERT(!advanceResidence406Task(s,&q));TS_ASSERT(s.refused);TS_ASSERT_EQUALS(q.flags,0U);q.reject=-1;TS_ASSERT(!advanceResidence406Task(s,&q));
  TS_ASSERT(!initializeResidence406Task(100,s,&q));TS_ASSERT(!initializeResidence406Task(103,s,&q));
 }
};
