/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "common/array.h"
#include "engines/reevengi/hd/libraryyawn.h"
class HDLibraryYawnTestSuite : public CxxTest::TestSuite {
public:
 struct Actor {uint32 identity;int32 health;uint32 flags,finished,summary;Actor():identity(0),health(100),flags(0),finished(0),summary(0){}};
 struct Host : Reevengi::HD::LibraryYawnHost {
  using Op=Reevengi::HD::LibraryYawnOperation;
  Common::Array<Reevengi::HD::LibraryYawnCall> calls;
  Actor playerOwner,bossOwner,sceneOwner,props[20];
  void *playerValue,*bossValue,*sceneValue,*items[8];
  uint32 word2c,word30,word34,camera,character,modal668,propCount,rngIndex;
  bool seen,dead,collected,settled,modalDone;
  int refusal;
  Host():playerValue(&playerOwner),bossValue(&bossOwner),sceneValue(&sceneOwner),word2c(0),word30(0),word34(0),
   camera(5),character(0),modal668(0),propCount(0),rngIndex(0),seen(false),dead(false),collected(false),settled(true),modalDone(true),refusal(-1){
   playerOwner.identity=1;bossOwner.identity=2;sceneOwner.identity=3;for(auto &i:items)i=nullptr;
  }
  bool call(const Reevengi::HD::LibraryYawnCall &r,Reevengi::HD::LibraryYawnReply &out)override{
   using namespace Reevengi::HD;calls.push_back(r);if(int(r.operation)==refusal)return false;
   switch(r.operation){
   case kLibraryPauseWords:out.a=word30;out.b=word34;return true;
   case kLibraryCurrentCamera:out.a=(r.sourceEvent==103 && !settled)?0xffffffffU:camera;return true;
   case kLibraryCameraSettled:out.a=settled;return true;
   case kLibraryModalSettled:out.a=modalDone;return true;
   case kLibraryCampaignRead:
    if(r.a==1 && r.b==179)out.a=seen;else if(r.a==2 && r.b==584)out.a=dead;else return false;return true;
   case kLibraryCampaignSet:
    if(r.a==1 && r.b==48)return true;if(r.a==1 && r.b==179){seen=true;return true;}return false;
   case kLibraryCharacter:out.a=character;return true;
   case kLibraryGlobalBit:{uint32 &w=r.a==0x2c?word2c:word30;if(r.c)w|=1U<<r.b;else w&=~(1U<<r.b);return true;}
   case kLibraryPlayer:out.actor=playerValue;return true;
   case kLibraryEnemy:out.actor=bossValue;return true;
   case kLibraryItem:if(r.a>=8)return false;out.actor=items[r.a];return true;
   case kLibrarySceneContext:out.actor=sceneValue;return true;
   case kLibraryActorScalar:{if(!r.actor)return false;const Actor &a=*static_cast<Actor*>(r.actor);
    if(r.a==0x13bc)out.a=a.health;else if(r.a==0x1444)out.a=a.flags;else if(r.a==0x1044)out.a=a.finished;
    else if(r.a==0x1a40)out.a=a.summary;else return false;return true;}
   case kLibraryFactoryProp:case kLibraryPickup481e50:case kLibraryDisplay481f10:case kLibraryPickup481c40:
    if(r.operation==kLibraryPickup481c40 && collected){out.actor=nullptr;return true;}
    if(propCount>=20)return false;props[propCount].identity=100+propCount;out.actor=&props[propCount++];return true;
   case kLibraryBindItem:if(r.a>=8)return false;items[r.a]=r.actor;return true;
   case kLibraryBindEnemy:bossValue=r.actor;return true;
   case kLibrarySpawnEnemy:out.actor=&bossOwner;return true;
   case kLibrarySelectCamera:camera=r.a;return true;
   case kLibraryRandomWord:out.a=(rngIndex++&1)?16:3;return true;
   case kLibraryRoom668Read:out.a=modal668;return true;
   case kLibraryRoom668Write:modal668=r.a;return true;
   case kLibraryEffectRequest:out.handle.identity=77;out.handle.slot=4;return true;
   case kLibraryEffectRelease:out.handle=LibraryYawnHandle();return true;
   case kLibraryCameraNotification:case kLibraryStageBind:case kLibraryRoomVectors:case kLibraryActorCreate:
   case kLibraryRotateActor:case kLibraryActorQueryOr:case kLibraryActorPost:case kLibraryMotion680fb0:
   case kLibraryMotion571e20:case kLibraryRoomValue4d5100:case kLibraryBindEnemyIdentity:case kLibraryPreloadEnemy:
   case kLibraryAreaEnabled:case kLibraryRegisterCallback:case kLibraryQueueTask:case kLibraryCutRemap:
   case kLibraryMusicSelectorWrite:case kLibraryMusicStart:case kLibraryMusicStop:case kLibraryRemoveActor:
   case kLibrarySuspendPlayer:case kLibraryResumePlayer:case kLibraryPlayer6a4c40:case kLibrarySuspendBoss:
   case kLibraryPose6818c0:case kLibraryPose681790:case kLibraryController:case kLibraryRoomSound:
   case kLibraryRoomPositionalSound:case kLibraryRoom4f1bb0:case kLibraryRoom4f1ab0:case kLibraryFadeOut:
   case kLibraryFadeIn:case kLibraryRumble:case kLibraryGlobalE478cWrite:case kLibraryModalBegin:
   case kLibraryJillCompletion:case kLibraryRemoveEvent:return true;
   }
   return false;
  }
  uint count(Op op)const{uint n=0;for(const auto &c:calls)n+=c.operation==op;return n;}
  const Reevengi::HD::LibraryYawnCall *last(Op op)const{for(int i=int(calls.size())-1;i>=0;--i)if(calls[i].operation==op)return &calls[i];return nullptr;}
 };
 void testInitializerHasSourcePropsAndActualCallbacks(){
  using namespace Reevengi::HD;Host h;LibraryYawnRoomState state;TS_ASSERT(initializeLibraryYawnRoom(0x216,state,&h));
  TS_ASSERT(state.initialized);TS_ASSERT_EQUALS(h.count(kLibraryFactoryProp),5U);TS_ASSERT_EQUALS(h.count(kLibraryPickup481e50),2U);
  TS_ASSERT_EQUALS(h.count(kLibrarySpawnEnemy),0U);TS_ASSERT_EQUALS(h.last(kLibraryQueueTask)->b,103U);
  TS_ASSERT_EQUALS(h.last(kLibraryRegisterCallback)->a,2U);TS_ASSERT_EQUALS(h.last(kLibraryRegisterCallback)->b,106U);
  TS_ASSERT_EQUALS(h.last(kLibraryAreaEnabled)->a,4U);TS_ASSERT_EQUALS(h.last(kLibraryAreaEnabled)->b,0U);
  auto p=h.last(kLibraryRoomVectors);TS_ASSERT_EQUALS(p->p.y(),-400);TS_ASSERT_EQUALS(p->q.y(),400);
  uint n=h.calls.size();TS_ASSERT(initializeLibraryYawnRoom(0x216,state,&h));TS_ASSERT_EQUALS(h.calls.size(),n);
 }
 void testLivingRevisitKeepsOriginalDistinctSelectorAndPattern(){
  using namespace Reevengi::HD;Host h;h.seen=true;LibraryYawnRoomState state;TS_ASSERT(initializeLibraryYawnRoom(0x216,state,&h));
  TS_ASSERT_EQUALS(h.last(kLibrarySpawnEnemy)->a,1U);TS_ASSERT_EQUALS(h.last(kLibraryMusicSelectorWrite)->a,0x5c7ccU);
  TS_ASSERT_EQUALS(h.last(kLibraryQueueTask)->b,104U);TS_ASSERT_EQUALS(h.count(kLibraryFactoryProp),4U);
 }
 void testDefeatedRevisitHasWorldPickupWithoutEnemyOrCaseCallback(){
  using namespace Reevengi::HD;Host h;h.seen=h.dead=true;LibraryYawnRoomState state;TS_ASSERT(initializeLibraryYawnRoom(0x216,state,&h));
  TS_ASSERT_EQUALS(h.count(kLibrarySpawnEnemy),0U);TS_ASSERT_EQUALS(h.count(kLibraryRegisterCallback),0U);
  auto p=h.last(kLibraryPickup481c40);TS_ASSERT(p);TS_ASSERT_EQUALS(p->a,92U);TS_ASSERT_EQUALS(p->c,364U);
  TS_ASSERT_EQUALS(p->d,4U);TS_ASSERT_EQUALS(p->e,9U);TS_ASSERT_EQUALS(p->p.x(),0);TS_ASSERT_DELTA(p->p.y(),15.8,1e-5);
  TS_ASSERT_EQUALS(h.last(kLibraryRoomValue4d5100)->b,1U);
 }
 void testIntroCameraGateAndLiteralFirstPhaseFallthrough(){
  using namespace Reevengi::HD;Host h;h.camera=4;LibraryYawnTask s;TS_ASSERT(initializeLibraryYawnTask(103,s));
  TS_ASSERT(advanceLibraryYawnTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,0U);TS_ASSERT_EQUALS(h.count(kLibraryMotion571e20),0U);
  h.camera=5;TS_ASSERT(advanceLibraryYawnTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(s.wait,kLibraryTimerWait);
  TS_ASSERT_EQUALS(h.last(kLibraryMotion571e20)->a,79U);TS_ASSERT_EQUALS(h.last(kLibraryMusicStart)->a,0x5c71cU);
  TS_ASSERT_EQUALS(h.last(kLibraryQueueTask)->b,102U);TS_ASSERT(!h.seen);
  h.character=1;TS_ASSERT(advanceLibraryYawnTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,3U);TS_ASSERT_EQUALS(s.remaining,70);
 }
 void testIntroRequiresActualDescentStateAndEffectBeforeCampaign(){
  using namespace Reevengi::HD;Host h;LibraryYawnTask s;initializeLibraryYawnTask(103,s);s.phase=5;
  h.playerOwner.summary=9;TS_ASSERT(advanceLibraryYawnTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,5U);TS_ASSERT(!h.seen);
  h.playerOwner.summary=10;TS_ASSERT(advanceLibraryYawnTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,6U);TS_ASSERT_EQUALS(h.camera,7U);
  TS_ASSERT(advanceLibraryYawnTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,7U);TS_ASSERT_EQUALS(h.last(kLibraryController)->d,1U);
  TS_ASSERT(!h.seen);TS_ASSERT(advanceLibraryYawnTask(s,90,&h));TS_ASSERT(h.seen);
  TS_ASSERT_EQUALS(h.last(kLibraryEffectRequest)->a,0U);TS_ASSERT_EQUALS(s.remaining,60);
 }
 void testMusicStopsAtSourceDefeatFlagEvenBeforeActualHPZero(){
  using namespace Reevengi::HD;Host h;LibraryYawnTask s;initializeLibraryYawnTask(102,s);h.bossOwner.health=1;h.dead=true;
  TS_ASSERT(advanceLibraryYawnTask(s,1,&h));TS_ASSERT(s.removed);TS_ASSERT_EQUALS(h.last(kLibraryMusicStop)->c,3000U);
  TS_ASSERT_EQUALS(h.last(kLibraryMusicSelectorWrite)->a,0x5c83cU);TS_ASSERT_EQUALS(h.last(kLibraryMusicSelectorWrite)->b,0U);
 }
 void testDeathWaitsForModelAndDoesNotInventDirectGrant(){
  using namespace Reevengi::HD;Host h;h.bossOwner.health=0;LibraryYawnTask s;initializeLibraryYawnTask(104,s);
  TS_ASSERT(advanceLibraryYawnTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(h.camera,14U);
  TS_ASSERT(advanceLibraryYawnTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(s.effect.identity,77U);
  TS_ASSERT_EQUALS(h.last(kLibraryMotion571e20)->a,26U);
  for(float dt:{15.f,45.f,13.f,16.f})TS_ASSERT(advanceLibraryYawnTask(s,dt,&h));
  TS_ASSERT_EQUALS(s.auxiliary,4U);TS_ASSERT_EQUALS(h.count(kLibraryRumble),1U);
  TS_ASSERT_EQUALS(h.count(kLibraryPickup481c40),0U);h.bossOwner.finished=1;
  TS_ASSERT(advanceLibraryYawnTask(s,0,&h));TS_ASSERT_EQUALS(s.phase,4U);TS_ASSERT_EQUALS(s.remaining,60);
  TS_ASSERT(advanceLibraryYawnTask(s,60,&h));TS_ASSERT(advanceLibraryYawnTask(s,15,&h));
  TS_ASSERT_EQUALS(s.phase,6U);TS_ASSERT_EQUALS(h.camera,16U);TS_ASSERT(advanceLibraryYawnTask(s,1,&h));
  TS_ASSERT_EQUALS(h.count(kLibraryPickup481c40),1U);TS_ASSERT_EQUALS(h.count(kLibraryEffectRelease),1U);
  TS_ASSERT_EQUALS(h.count(kLibraryCampaignSet),0U);TS_ASSERT_EQUALS(s.effect.identity,0xffffffffU);TS_ASSERT_EQUALS(s.remaining,150);
 }
 void testModalUsesRealCompletionAndSavedCamera(){
  using namespace Reevengi::HD;Host h;h.camera=11;h.modalDone=false;LibraryYawnTask s;initializeLibraryYawnTask(106,s);
  TS_ASSERT(advanceLibraryYawnTask(s,1,&h));TS_ASSERT_EQUALS(h.camera,15U);
  TS_ASSERT(advanceLibraryYawnTask(s,1,&h));TS_ASSERT_EQUALS(s.wait,kLibraryModalWait);
  TS_ASSERT(advanceLibraryYawnTask(s,999,&h));TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(h.camera,15U);
  h.modalDone=true;TS_ASSERT(advanceLibraryYawnTask(s,1,&h));TS_ASSERT_EQUALS(h.camera,11U);
  TS_ASSERT(advanceLibraryYawnTask(s,1,&h));TS_ASSERT_EQUALS(s.remaining,2);
  TS_ASSERT(advanceLibraryYawnTask(s,2,&h));TS_ASSERT(s.removed);TS_ASSERT_EQUALS(h.last(kLibraryAreaEnabled)->a,5U);TS_ASSERT_EQUALS(h.last(kLibraryAreaEnabled)->b,1U);
 }
 void testMovingSoundUsesTwoOrderedDrawsAndCallbackCounter(){
  using namespace Reevengi::HD;Host h;LibraryYawnTask s;initializeLibraryYawnTask(105,s);
  TS_ASSERT(advanceLibraryYawnTask(s,2,&h));TS_ASSERT_EQUALS(h.count(kLibraryRandomWord),2U);TS_ASSERT_EQUALS(s.position.x(),45);
  TS_ASSERT_EQUALS(h.last(kLibraryRoomPositionalSound)->b,41U);TS_ASSERT_EQUALS(s.auxiliary,12U);
  TS_ASSERT(advanceLibraryYawnTask(s,3,&h));TS_ASSERT_EQUALS(s.auxiliary,11U);TS_ASSERT_EQUALS(s.position.x(),0);
  TS_ASSERT_EQUALS(h.count(kLibraryRandomWord),2U);
 }
 void testPausePreservesWaitAndRefusalNeverReplaysEffects(){
  using namespace Reevengi::HD;Host h;LibraryYawnTask s;initializeLibraryYawnTask(100,s);s.phase=1;s.wait=kLibraryTimerWait;s.remaining=7;
  h.word34=32;TS_ASSERT(advanceLibraryYawnTask(s,100,&h));TS_ASSERT_EQUALS(s.remaining,7);TS_ASSERT_EQUALS(h.count(kLibrarySpawnEnemy),0U);
  Host refused;initializeLibraryYawnTask(103,s);refused.refusal=kLibraryMusicStart;
  TS_ASSERT(!advanceLibraryYawnTask(s,1,&refused));TS_ASSERT(s.refused);uint n=refused.calls.size();
  TS_ASSERT(!advanceLibraryYawnTask(s,1,&refused));TS_ASSERT_EQUALS(refused.calls.size(),n);
 }
};
