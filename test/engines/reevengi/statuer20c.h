/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/statuer20c.h"
#include "common/array.h"
#include <limits>
using namespace Reevengi::HD;
class StatueR20cTestSuite:public CxxTest::TestSuite {
 struct Actor {Math::Vector3d p;uint32 type,query;bool locked;Actor():type(0),query(0),locked(false){}};
 struct Host:StatueR20cHost {
  Common::Array<StatueR20cCall> calls;
  Actor pool[64],player,context;Actor *items[16];uint32 count,words[4],randoms[16],draws,cut,answer,character,mode;
  bool campaign[4][600],flags[160],messageDone,cameraDone,fileDone,contextPresent,paused;
  int failOperation;bool nilPickup;
  Host():count(0),draws(0),cut(0),answer(0),character(0),mode(0),messageDone(false),cameraDone(false),fileDone(false),contextPresent(true),paused(false),failOperation(-1),nilPickup(false){
   for(uint32 i=0;i<16;++i){items[i]=nullptr;randoms[i]=0;}
   for(uint32 i=0;i<4;++i){words[i]=0;for(uint32 j=0;j<600;++j)campaign[i][j]=false;}
   words[2]=words[3]=16;for(uint32 i=0;i<160;++i)flags[i]=false;
  }
  Actor *make(uint32 slot,const Math::Vector3d &p){Actor *a=&pool[count++];a->p=p;items[slot]=a;return a;}
  uint32 tally(StatueR20cOperation op,uint32 a=0xffffffffU)const{uint32 n=0;for(uint32 i=0;i<calls.size();++i)if(calls[i].operation==op&&(a==0xffffffffU||calls[i].a==a))++n;return n;}
  bool call(const StatueR20cCall &r,StatueR20cReply &out)override{
   calls.push_back(r);if(int(r.operation)==failOperation)return false;Actor *actor=static_cast<Actor *>(r.actor);
   switch(r.operation){
   case kStatuePauseWords:out.a=paused?0x20:0;out.b=0;return true;
   case kStatueFactory:case kStatueDisplay481f10:case kStatuePickup481e80:
    if(r.operation==kStatuePickup481e80&&nilPickup)return true;
    out.actor=&pool[count];pool[count].p=r.p;pool[count].type=r.a;++count;return true;
   case kStatueBindItem:items[r.a]=actor;return true;
   case kStatueItem:out.actor=items[r.a];return true;
   case kStatuePlayer:out.actor=&player;return true;
   case kStatueSceneContext:out.actor=contextPresent?&context:nullptr;return true;
   case kStatuePositionRead:out.p=actor->p;return true;
   case kStatuePositionWrite:actor->p=r.p;return true;
   case kStatueActorLock:actor->locked=r.a!=0;return true;
   case kStatueActorQuery:if(r.b)actor->query|=r.a;else actor->query&=~r.a;return true;
   case kStatueCampaignRead:out.a=campaign[r.a][r.b];return true;
   case kStatueCampaignSet:campaign[r.a][r.b]=true;return true;
   case kStatueSceneFlagRead:out.a=flags[r.a];return true;
   case kStatueSceneFlagWrite:flags[r.a]=r.b!=0;return true;
   case kStatueRoomWordRead:out.a=words[(r.a-0x668)/4];return true;
   case kStatueRoomWordWrite:words[(r.a-0x668)/4]=r.b;return true;
   case kStatueDynamicCallback:out.a=1;return true;
   case kStatueCurrentCamera:out.a=cut;return true;
   case kStatueChoiceAnswer:out.a=answer;return true;
   case kStatueCharacter:out.a=character;return true;
   case kStatuePlayerMode:out.a=mode;return true;
   case kStatueRandomWord:out.a=randoms[draws%16];++draws;return true;
   case kStatueMessageSettled:out.a=messageDone;return true;
   case kStatueCameraSettled:out.a=cameraDone;return true;
   case kStatueFileAcquireSettled:out.a=fileDone;return true;
   case kStatueStageBind:case kStatueAmbientSpawn:case kStatueActorCreate:case kStatueActorRotate:case kStatueActorRawWrite:
   case kStatueActorPost:case kStatueAuxRestore:case kStatueAuxRemove:case kStatueRegisterCallback:case kStatueRemoveCallback:
   case kStatueQueueTask:case kStatueAevEnabled:case kStatueAdrEnabled:case kStatueProbeStatueAev:case kStatueCutRemap:
   case kStatueSelectCamera:case kStatueCameraNotification:case kStatueGlobalBit:case kStatueRoomPresentation:
   case kStatueRoomMessage:case kStatueFileAcquireBegin:case kStatueFade:case kStatuePlayerSuspend:case kStatuePlayerResume:
   case kStatuePlayerWeaponRead:case kStatueMotion571e20:case kStatueAlignBase:case kStatueAlignPlayer:case kStatueCrushPlayer:
   case kStatueRoomSound:case kStatueStopRoomSound:case kStatueBoundSound:case kStatueRumbleStart:
   case kStatueEffectAttach:case kStatueEffectRelease:case kStatueEffectPosition:case kStatueRumbleStop:case kStatueRemoveEvent:return true;
   }
   return false;
  }
 };
 static void walls(Host &h){h.make(14,Math::Vector3d(1151.7000732421875f,400,-813.7999877929688f));h.make(15,Math::Vector3d(1698.5999755859375f,400,-813.7999877929688f));}
 static StatueR20cTask task(uint32 event,uint32 side=0){StatueR20cTask s;initializeStatueR20cTask(event,s,side);return s;}
public:
 void testOriginalInitializerHasBookOnLowerFloorWithoutSolveGate(){
  Host h;StatueR20cRoomState s;TS_ASSERT(initializeStatueR20cRoom(0x20c,s,&h));TS_ASSERT(s.initialized);
  TS_ASSERT_EQUALS(h.tally(kStatueAmbientSpawn),6U);TS_ASSERT_EQUALS(h.tally(kStatuePickup481e80),4U);
  TS_ASSERT(h.items[1]);TS_ASSERT_DELTA(h.items[1]->p.x(),1046.6f,.0001f);TS_ASSERT_EQUALS(h.items[1]->p.y(),1.0f);
  TS_ASSERT_EQUALS(h.items[14]->type,0x10U);TS_ASSERT_EQUALS(h.items[15]->type,0x11U);TS_ASSERT(h.items[14]->locked);TS_ASSERT(h.items[15]->locked);
  TS_ASSERT_EQUALS(h.items[11]->type,0x20U);TS_ASSERT(!h.items[11]->locked);TS_ASSERT(h.items[12]->locked);
  TS_ASSERT_EQUALS(h.items[11]->p.z(),-1282.0999755859375f);TS_ASSERT_EQUALS(h.items[12]->p.y(),400.0f);
  TS_ASSERT_EQUALS(h.tally(kStatueRegisterCallback),2U);TS_ASSERT_EQUALS(h.words[1],0U);TS_ASSERT_EQUALS(h.words[2],16U);
  TS_ASSERT_EQUALS(h.tally(kStatueCampaignSet),0U); // The coordinator grants nothing.
  uint32 seen=0;for(uint32 i=0;i<h.calls.size();++i){const StatueR20cCall &r=h.calls[i];TS_ASSERT_EQUALS(r.sourceEvent,0U);
   if(r.operation==kStatuePickup481e80&&r.b==91){TS_ASSERT_EQUALS(r.a,0x37U);TS_ASSERT_EQUALS(r.d,34U);TS_ASSERT_EQUALS(r.e,2U);TS_ASSERT_EQUALS(r.f,0x15U);++seen;}
   if(r.operation==kStatueDisplay481f10){TS_ASSERT_EQUALS(r.q.x(),3.8399999141693115f);TS_ASSERT_EQUALS(r.q.y(),1.5700000524520874f);}
  }TS_ASSERT_EQUALS(seen,1U);
 }
 void testSolvedReloadRestoresOriginalTransformsWithoutTrapCallback(){
  Host h;h.campaign[1][14]=h.campaign[1][15]=true;StatueR20cRoomState s;TS_ASSERT(initializeStatueR20cRoom(0x20c,s,&h));
  TS_ASSERT_EQUALS(h.items[10]->p.x(),611.4000244140625f);TS_ASSERT_EQUALS(h.items[11]->p.x(),1566.4000244140625f);TS_ASSERT_EQUALS(h.items[12]->p.y(),600.0f);
  TS_ASSERT(h.items[11]->locked);TS_ASSERT(h.items[12]->locked);TS_ASSERT_EQUALS(h.items[11]->query&8,0U);
  TS_ASSERT_EQUALS(h.tally(kStatueRegisterCallback),0U);TS_ASSERT_EQUALS(h.tally(kStatueAdrEnabled),0U);
  TS_ASSERT_EQUALS(h.tally(kStatuePickup481e80),4U);TS_ASSERT(!initializeStatueR20cRoom(0x20c,s,&h));
 }
 void testMissingOwnerRefusesPermanentlyAndInvalidRoomDoesNothing(){
  Host h;StatueR20cRoomState s;TS_ASSERT(!initializeStatueR20cRoom(0x20b,s,&h));TS_ASSERT(h.calls.empty());
  h.failOperation=kStatueAmbientSpawn;TS_ASSERT(!initializeStatueR20cRoom(0x20c,s,&h));TS_ASSERT(s.refused);uint32 count=h.calls.size();
  h.failOperation=-1;TS_ASSERT(!initializeStatueR20cRoom(0x20c,s,&h));TS_ASSERT_EQUALS(h.calls.size(),count);
  StatueR20cTask t=task(100);h.failOperation=kStatueRoomWordRead;TS_ASSERT(!advanceStatueR20cTask(t,1,&h));TS_ASSERT(t.refused);count=h.calls.size();
  h.failOperation=-1;TS_ASSERT(!advanceStatueR20cTask(t,1,&h));TS_ASSERT_EQUALS(h.calls.size(),count);
 }
 void testWallStartFallsThroughAndIdleStillConsumesOriginalRng(){
  Host h;walls(h);h.words[1]=1;StatueR20cTask s=task(100);TS_ASSERT(advanceStatueR20cTask(s,1,&h));
  TS_ASSERT_EQUALS(h.words[1],2U);TS_ASSERT_DELTA(h.items[14]->p.x(),1152.300048828125f,.00001f);TS_ASSERT(h.flags[3]);TS_ASSERT(h.flags[6]);TS_ASSERT_EQUALS(h.draws,1U);
  TS_ASSERT_EQUALS(h.tally(kStatueRumbleStart,0x25),1U);TS_ASSERT_EQUALS(h.tally(kStatueEffectAttach),2U);
  h.words[1]=0;h.calls.clear();TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(h.draws,2U);TS_ASSERT_EQUALS(h.tally(kStatuePositionWrite),0U);
  h.paused=true;h.calls.clear();TS_ASSERT(advanceStatueR20cTask(s,1000,&h));TS_ASSERT_EQUALS(h.draws,2U);TS_ASSERT_EQUALS(h.calls.size(),1U);
 }
 void testStatueBlockingStopsWallsAtWiderGapWithoutClearingState(){
  Host h;walls(h);h.words[1]=2;h.flags[8]=true;h.flags[6]=true;StatueR20cTask s=task(100);
  TS_ASSERT(advanceStatueR20cTask(s,1000,&h));TS_ASSERT_EQUALS(h.items[14]->p.x(),1377.1500244140625f);TS_ASSERT_EQUALS(h.items[15]->p.x(),1473.1500244140625f);
  TS_ASSERT_EQUALS(h.words[1],2U);TS_ASSERT(h.flags[7]);TS_ASSERT(!h.flags[6]);TS_ASSERT(!h.flags[3]);
  TS_ASSERT_EQUALS(h.tally(kStatueRumbleStop),1U);TS_ASSERT_EQUALS(h.tally(kStatueRoomSound),1U);
 }
 void testRetractModesKeepStrictAndInclusiveLeftEndpointPredicates(){
  Host h;walls(h);h.items[15]->p.x()=1600;h.words[1]=4;StatueR20cTask s=task(100);
  TS_ASSERT(advanceStatueR20cTask(s,0,&h));TS_ASSERT_EQUALS(h.tally(kStatueEffectRelease,0x188),0U);
  h.calls.clear();h.words[1]=6;TS_ASSERT(advanceStatueR20cTask(s,0,&h));TS_ASSERT_EQUALS(h.tally(kStatueEffectRelease,0x188),1U);
  h.words[1]=3;h.items[14]->p.x()=1200;h.items[15]->p.x()=1650;TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(h.words[1],4U);
  TS_ASSERT_DELTA(h.items[14]->p.x(),1199.300048828125f,.00001f);
 }
 void testMonitorRegistersActualHoleAndSwitchCallbacksAndStrictCrushGap(){
  Host h;walls(h);h.campaign[1][15]=true;h.flags[0x80]=h.flags[0x81]=true;StatueR20cTask s=task(101);
  h.make(11,Math::Vector3d(1400,400,-600));h.player.p=Math::Vector3d(1420,400,-600);
  TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(h.words[2],1U);TS_ASSERT_EQUALS(h.words[3],1U);
  TS_ASSERT_EQUALS(h.tally(kStatueDynamicCallback),2U);
  h.flags[0x80]=h.flags[0x81]=false;h.flags[0x83]=true;h.items[14]->p.x()=1400;h.items[15]->p.x()=1496;h.player.p.x()=1440;h.calls.clear();
  TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(h.tally(kStatueRemoveCallback),2U);TS_ASSERT_EQUALS(h.tally(kStatueQueueTask),0U);
  h.items[15]->p.x()=1495;h.calls.clear();TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT(h.flags[4]);TS_ASSERT_EQUALS(h.tally(kStatueQueueTask,15),1U);
  const StatueR20cCall &r=h.calls[h.calls.size()-2];TS_ASSERT_EQUALS(r.operation,kStatueQueueTask);TS_ASSERT_EQUALS(r.b,107U);TS_ASSERT_EQUALS(r.c,1U);TS_ASSERT_EQUALS(r.d,0U);
  h.calls.clear();TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(h.tally(kStatueQueueTask),0U);
 }
 void testStatueSolveChecksBeforeMovementAndCommitsAfterSocketClamp(){
  Host h;h.make(11,Math::Vector3d());h.make(12,Math::Vector3d(1434.375,400,-462.494));StatueR20cTask s=task(104);
  TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(h.items[11]->p.x(),1564.449951171875f);TS_ASSERT_DELTA(h.items[11]->p.z(),-533.7559814453125f,.00001f);
  h.items[11]->p.z()=-472;TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(s.wait,kStatueTimerWait);TS_ASSERT_EQUALS(h.items[11]->p.z(),-473.29998779296875f);
  TS_ASSERT(advanceStatueR20cTask(s,14,&h));TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(h.items[12]->p.y(),400.0f);
  h.items[12]->p.y()=599;TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,3U);TS_ASSERT_EQUALS(h.items[12]->p.y(),602.0f);TS_ASSERT(!h.campaign[1][15]);
  TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT(s.removed);TS_ASSERT_EQUALS(h.items[12]->p.y(),600.0f);TS_ASSERT(h.campaign[1][15]);TS_ASSERT(!h.campaign[3][34]);
 }
 void testGraveWaitsForFileOwnerAndModalOwnerBeforeMovingDoor(){
  Host h;h.make(10,Math::Vector3d(681.4f,3.15f,-374.845f));StatueR20cTask s=task(103);
  TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(s.wait,kStatueFileWait);TS_ASSERT_EQUALS(h.tally(kStatueRoomMessage),0U);
  TS_ASSERT(advanceStatueR20cTask(s,1000,&h));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(h.tally(kStatueRoomMessage),0U);
  h.fileDone=true;TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(s.wait,kStatueMessageWait);TS_ASSERT_EQUALS(h.tally(kStatueRoomMessage,1),1U);
  TS_ASSERT(advanceStatueR20cTask(s,1000,&h));TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(h.tally(kStatuePositionWrite),0U);
  h.messageDone=true;TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,3U);TS_ASSERT_EQUALS(s.remaining,15.0f);
  TS_ASSERT(advanceStatueR20cTask(s,15,&h));TS_ASSERT_EQUALS(s.phase,4U);TS_ASSERT_EQUALS(h.draws,2U);TS_ASSERT_DELTA(h.items[10]->p.x(),675.4f,.0001f);
  h.items[10]->p.x()=611;TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT(s.removed);TS_ASSERT(h.campaign[1][14]);TS_ASSERT_EQUALS(h.items[10]->p.x(),611.4000244140625f);
 }
 void testSwitchNoRestoresWithoutStartingWallsAndSolvedSwitchDoesNothing(){
  Host h;walls(h);h.player.p.x()=1100;h.answer=1;StatueR20cTask s=task(102);
  TS_ASSERT(advanceStatueR20cTask(s,1,&h));h.messageDone=true;TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT(s.removed);TS_ASSERT_EQUALS(h.words[1],0U);
  TS_ASSERT_EQUALS(h.tally(kStatueAevEnabled,3),1U);
  h.calls.clear();h.campaign[1][15]=true;s=task(102);TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT(s.removed);TS_ASSERT_EQUALS(h.tally(kStatueRoomMessage),0U);
 }
 void testSwitchYesStartsRetractionBeforeFifteenUnitModalRecovery(){
  Host h;walls(h);h.items[14]->p.x()=1400;h.items[15]->p.x()=1450;h.player.p.x()=1300;
  StatueR20cTask s=task(102);TS_ASSERT(advanceStatueR20cTask(s,1,&h));h.messageDone=true;
  TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(s.remaining,15.0f);TS_ASSERT_EQUALS(h.words[1],3U);
  StatueR20cTask wall=task(100);TS_ASSERT(advanceStatueR20cTask(wall,1,&h));TS_ASSERT_EQUALS(h.words[1],4U);
  TS_ASSERT_DELTA(h.items[14]->p.x(),1399.300048828125f,.00001f);TS_ASSERT(!s.removed);
  TS_ASSERT(advanceStatueR20cTask(s,14,&h));TS_ASSERT(!s.removed);TS_ASSERT_EQUALS(s.remaining,1.0f);
  TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT(s.removed);
 }
 void testHoleJumpRequiresRealCameraThenExactThirtyUnitRecovery(){
  Host h;StatueR20cTask s=task(105);TS_ASSERT(advanceStatueR20cTask(s,1,&h));h.messageDone=true;
  TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(s.remaining,15.0f);
  TS_ASSERT(advanceStatueR20cTask(s,15,&h));TS_ASSERT_EQUALS(s.remaining,5.0f);
  TS_ASSERT(advanceStatueR20cTask(s,5,&h));TS_ASSERT_EQUALS(s.wait,kStatueCameraWait);TS_ASSERT_EQUALS(h.tally(kStatueMotion571e20,2),1U);
  TS_ASSERT(advanceStatueR20cTask(s,1000,&h));TS_ASSERT_EQUALS(s.phase,4U);TS_ASSERT_EQUALS(h.tally(kStatueFade),1U);
  h.cameraDone=true;TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(s.remaining,30.0f);
  TS_ASSERT(advanceStatueR20cTask(s,29,&h));TS_ASSERT(!s.removed);TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT(s.removed);
  TS_ASSERT_EQUALS(h.tally(kStatuePlayerResume,10),1U);TS_ASSERT_EQUALS(h.tally(kStatueAevEnabled,0),1U);
 }
 void testTrapTriggerAndCrushPayloadRetainCameraTimingAndCharacterVoice(){
  Host h;StatueR20cTask trigger=task(106);TS_ASSERT(advanceStatueR20cTask(trigger,1,&h));TS_ASSERT(trigger.removed);TS_ASSERT_EQUALS(h.words[1],1U);
  h.calls.clear();h.character=1;h.mode=1;h.flags[6]=true;StatueR20cTask s=task(107,1);
  TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(h.tally(kStatueSelectCamera,11),1U);
  TS_ASSERT(advanceStatueR20cTask(s,1000,&h));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(h.tally(kStatueAlignBase),0U);
  h.cameraDone=true;TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(s.remaining,1.0f);
  TS_ASSERT(advanceStatueR20cTask(s,1,&h));TS_ASSERT_EQUALS(s.remaining,19.0f);TS_ASSERT_EQUALS(h.tally(kStatueAlignBase),2U);
  TS_ASSERT(advanceStatueR20cTask(s,19,&h));TS_ASSERT_EQUALS(s.remaining,10.0f);TS_ASSERT_EQUALS(h.words[1],0U);
  TS_ASSERT(advanceStatueR20cTask(s,10,&h));TS_ASSERT_EQUALS(s.remaining,30.0f);TS_ASSERT_EQUALS(h.tally(kStatueStopRoomSound),1U);
  TS_ASSERT_EQUALS(h.tally(kStatueCrushPlayer),0U);TS_ASSERT(advanceStatueR20cTask(s,30,&h));TS_ASSERT(s.removed);TS_ASSERT_EQUALS(h.tally(kStatueCrushPlayer),1U);
  bool jill=false;for(uint32 i=0;i<h.calls.size();++i)if(h.calls[i].operation==kStatueRoomSound&&h.calls[i].b==0x1f)jill=true;TS_ASSERT(jill);
 }
 void testInvalidTasksAndDeltasNeverInvokeOwners(){
  Host h;StatueR20cTask s;TS_ASSERT(!initializeStatueR20cTask(99,s));TS_ASSERT(!advanceStatueR20cTask(s,1,&h));
  TS_ASSERT(initializeStatueR20cTask(100,s));TS_ASSERT(!advanceStatueR20cTask(s,-1,&h));TS_ASSERT(!advanceStatueR20cTask(s,std::numeric_limits<float>::quiet_NaN(),&h));TS_ASSERT(h.calls.empty());
 }
};
