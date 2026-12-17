/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/residence402.h"
#include <vector>
#include <cstring>
using namespace Reevengi::HD;
class Residence402TestSuite:public CxxTest::TestSuite {
public:
 static uint32 bits(float x){uint32 v;memcpy(&v,&x,4);return v;}
 struct Host:Residence402Host {
  uint32 flags=0,word[2]={},cut=0,mode=0,global[2]={},context=0,enemyBits=0,random=0,choice=0,pause=0;
  bool hasContext=true,hasItem=true,hasEnemy=true,hasPlayer=true,ready=true,allow=true;
  int reject=-1;Math::Vector3d position=Math::Vector3d(11,100,33);
  std::vector<std::vector<uint32>> trace;
  uint32 flag(uint32 bank,uint32 bit){return bank==1&&bit==166?1:bank==3&&bit==340?2:bank==1&&bit==178?4:0;}
  bool call(const Residence402Call&r,Residence402Reply&o)override {
   if(!allow || reject==int(r.operation))return false;
   bool record=true;
   switch(r.operation){
   case kBathSharedDispatch:record=false;break;
   case kBathPauseWords:o.a=pause;record=false;break;
   case kBathCampaignRead:o.a=(flags&flag(r.a,r.b))!=0;record=false;break;
   case kBathCampaignSet:flags|=flag(r.a,r.b);break;
   case kBathRoomWordRead:o.a=word[r.a];record=false;break;
   case kBathRoomWordWrite:word[r.a]=r.b;record=false;break;
   case kBathCurrentCut:o.a=cut;record=false;break;
   case kBathCameraMode:mode=r.a;break;
   case kBathSpawn:o.actor=hasEnemy?reinterpret_cast<void*>(uintptr_t(2)):nullptr;break;
   case kBathPickup:o.actor=hasItem?reinterpret_cast<void*>(uintptr_t(1)):nullptr;break;
   case kBathEnemy:o.actor=hasEnemy?reinterpret_cast<void*>(uintptr_t(2)):nullptr;record=false;break;
   case kBathEnemyBits:enemyBits|=r.b;record=false;break;
   case kBathContextSet:if(hasContext)context|=1U<<r.a;break;
   case kBathContextClear:if(hasContext)context&=~(1U<<r.a);break;
   case kBathContextTest:o.a=!hasContext || (context&(1U<<r.a));record=false;break;
   case kBathRandom:o.a=random;record=false;break;
   case kBathChoice:o.a=choice;record=false;break;
   case kBathGlobalBit:if(r.c)global[r.a==0x30]|=1U<<r.b;else global[r.a==0x30]&=~(1U<<r.b);break;
   case kBathSelectCamera:cut=r.a;break;
   case kBathMessageSettled:case kBathCameraSettled:o.a=ready;record=false;break;
   case kBathPlayer:o.actor=hasPlayer?reinterpret_cast<void*>(uintptr_t(3)):nullptr;record=false;break;
   case kBathCameraPosition:o.p=position;record=false;break;
   case kBathCameraPositionWrite:position=r.p;break;
   default:break;
   }
   if(record)trace.push_back({uint32(r.operation),r.a,r.b,r.c,r.d,r.e,uint32(uintptr_t(r.actor)),bits(r.x),bits(r.p.x()),bits(r.p.y()),bits(r.p.z())});
   return true;
  }
  unsigned count(Residence402Operation op)const{unsigned n=0;for(const auto&r:trace)n+=r[0]==uint32(op);return n;}
 };
 static bool step(Residence402Task&s,Host&h,float delta=1){return advanceResidence402Task(s,delta,&h);}
 void testRoomEntryKeepsTheThreeOriginalAdmissionBranches(){
  for(uint32 mask=0;mask<4;++mask)for(uint32 present=0;present<4;++present){Host h;h.flags=mask;h.hasItem=present&1;h.hasEnemy=present&2;Residence402Room s;
   TS_ASSERT(initializeResidence402Room(s,&h));TS_ASSERT(s.initialized&&!s.refused);TS_ASSERT_EQUALS(h.count(kBathSpawn),1U);
   TS_ASSERT_EQUALS(h.count(kBathPickup),uint32((mask&1)&&!(mask&2)));
   TS_ASSERT_EQUALS(h.count(kBathStartTask),uint32((mask&1)&&!(mask&2)));
   TS_ASSERT_EQUALS(h.count(kBathRegister),uint32(!(mask&1)));
   TS_ASSERT(!initializeResidence402Room(s,&h));
  }
 }
 void testDecliningDrainRestoresControlWithoutGrantingTheKey(){
  Host h;h.word[1]=14;Residence402Task s;TS_ASSERT(initializeResidence402Task(101,s,&h));TS_ASSERT(step(s,h));TS_ASSERT_EQUALS(s.wait,kBathMessageWait);h.choice=1;
  TS_ASSERT(step(s,h));TS_ASSERT(s.removed);TS_ASSERT_EQUALS(h.context,0U);TS_ASSERT_EQUALS(h.count(kBathPickup),0U);TS_ASSERT_EQUALS(h.flags,0U);TS_ASSERT_EQUALS(h.word[1],0U);TS_ASSERT_EQUALS(h.global[1],0U);
 }
 void testAcceptedDrainWaitsForRealCameraMessagesAndEighteenUnitPan(){
  Host h;Residence402Task s;TS_ASSERT(initializeResidence402Task(101,s,&h));TS_ASSERT(step(s,h));h.ready=false;TS_ASSERT(step(s,h)&&s.phase==1);h.ready=true;
  TS_ASSERT(step(s,h)&&s.phase==2&&s.wait==kBathCameraWait);TS_ASSERT_EQUALS(h.global[1]&1U,0U);h.ready=false;TS_ASSERT(step(s,h)&&s.phase==2);h.ready=true;
  TS_ASSERT(step(s,h)&&s.phase==3);TS_ASSERT_DELTA(h.position.y(),99.9f,.001f);TS_ASSERT_EQUALS(h.flags,0U);
  for(uint i=0;i<200&&s.phase==3;++i)TS_ASSERT(step(s,h));TS_ASSERT_DELTA(h.position.y(),82.f,.0001f);TS_ASSERT_EQUALS(s.phase,4U);TS_ASSERT_EQUALS(s.remaining,15.f);
  TS_ASSERT(step(s,h,15)&&s.phase==5);TS_ASSERT(step(s,h)&&s.phase==6);TS_ASSERT_EQUALS(h.count(kBathPickup),1U);TS_ASSERT_EQUALS(h.flags,0U);
  h.ready=false;TS_ASSERT(step(s,h)&&!s.removed&&h.flags==0);h.ready=true;TS_ASSERT(step(s,h)&&s.removed);TS_ASSERT_EQUALS(h.flags,1U);TS_ASSERT_EQUALS(h.context,0U);TS_ASSERT_EQUALS(h.global[1],0U);
 }
 void testCollectionWakeDelayUsesSourceRandomModuloAndPauses(){
  for(uint32 random:{0U,1U,2U,3U,0xffffffffU}){Host h;Residence402Task s;TS_ASSERT(initializeResidence402Task(100,s,&h));TS_ASSERT(step(s,h)&&s.phase==0);h.flags=2;h.random=random;TS_ASSERT(step(s,h));
   const float wait[]={10,30,60};TS_ASSERT_EQUALS(s.remaining,wait[random%3]);h.pause=32;TS_ASSERT(step(s,h,100)&&s.remaining==wait[random%3]&&!s.removed);h.pause=0;TS_ASSERT(step(s,h,100)&&s.removed);TS_ASSERT_EQUALS(h.enemyBits,0x100U);
  }
 }
 void testContextSoundTaskDoesNotAdvanceWhileItsActualContextIsHeld(){
  Host h;h.context=1;Residence402Task s;TS_ASSERT(initializeResidence402Task(102,s,&h));TS_ASSERT(step(s,h)&&s.remaining==60);TS_ASSERT(step(s,h,60)&&s.phase==1&&s.remaining==1);TS_ASSERT_EQUALS(h.count(kBathSound),0U);
  h.context=0;TS_ASSERT(step(s,h)&&s.phase==2&&s.remaining==30);TS_ASSERT_EQUALS(h.flags,4U);TS_ASSERT(step(s,h,30)&&s.removed);TS_ASSERT_EQUALS(h.count(kBathSound),2U);TS_ASSERT_EQUALS(h.count(kBathMusic),1U);
 }
 void testNoopCameraAndMissingOwnersPreserveDistinctSourceOutcomes(){
  Host h;Residence402Task s;TS_ASSERT(initializeResidence402Task(103,s,&h)&&step(s,h)&&!s.removed&&h.trace.empty());
  TS_ASSERT(initializeResidence402Task(104,s,&h)&&step(s,h)&&!s.removed&&h.mode==1);h.word[0]=1;TS_ASSERT(step(s,h)&&s.removed);
  TS_ASSERT(initializeResidence402Task(101,s,&h));h.reject=kBathMessage;TS_ASSERT(!step(s,h)&&s.refused&&h.count(kBathPickup)==0&&h.flags==0);
  Residence402Room room;h.allow=false;TS_ASSERT(!initializeResidence402Room(room,&h)&&room.refused&&!room.initialized);
 }
};
