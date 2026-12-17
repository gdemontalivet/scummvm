/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/cabinr314.h"
#include "common/array.h"
#include <limits>
using namespace Reevengi::HD;
class CabinR314TestSuite:public CxxTest::TestSuite {
public:
 struct Actor {Math::Vector3d p,q;uint32 query,bits;Actor():query(0x3f),bits(0){}};
 struct Host:CabinR314Host {
  Common::Array<CabinR314Call> calls;Actor prop,player,enemy[2],pickup[3];Actor *bound[2];
  bool campaign[7][600],aev[13],adr[2],cameraRegion,paused,cameraDone,messageDone,contextPresent,stance,nullPlayer,nullSpawn;
  uint32 global2c,global30,context,character,cut,choice,random[32],draws;int fail;
  Host():cameraRegion(true),paused(false),cameraDone(false),messageDone(false),contextPresent(true),stance(true),nullPlayer(false),nullSpawn(false),global2c(0),global30(0),context(0),character(0),cut(12),choice(1),draws(0),fail(-1){
   for(uint i=0;i<7;++i)for(uint j=0;j<600;++j)campaign[i][j]=false;for(uint i=0;i<13;++i)aev[i]=true;adr[0]=true;adr[1]=false;bound[0]=&enemy[0];bound[1]=&enemy[1];for(uint i=0;i<32;++i)random[i]=0;
  }
  uint tally(CabinR314Operation op,uint32 a=0xffffffffU,uint32 b=0xffffffffU)const{uint n=0;for(const auto &r:calls)if(r.operation==op&&(a==0xffffffffU||r.a==a)&&(b==0xffffffffU||r.b==b))++n;return n;}
  bool call(const CabinR314Call &r,CabinR314Reply &out)override{
   calls.push_back(r);if(int(r.operation)==fail)return false;Actor *a=static_cast<Actor *>(r.actor);
   switch(r.operation){
   case kCabinPauseWords:out.a=global30|(paused?0x20:0);return true;
   case kCabinCharacter:out.a=character;return true;
   case kCabinCampaignRead:out.a=campaign[r.a][r.b];return true;
   case kCabinCampaignWrite:campaign[r.a][r.b]=r.c!=0;return true;
   case kCabinRandomWord:out.a=random[draws++%32];return true;
   case kCabinPickup481c40:if(campaign[3][r.c]){aev[r.d]=false;out.actor=nullptr;}else {aev[r.d]=true;out.actor=&pickup[r.a==60?1:r.a==0x130?2:0];}return true;
   case kCabinFactory:out.actor=&prop;return true;
   case kCabinActorEuler:a->q=r.q;return true;
   case kCabinActorQuery:if(r.b)a->query|=r.a;else a->query&=~r.a;return true;
   case kCabinActorPose:a->p=r.p;a->q=r.q;return true;
   case kCabinActorPositionRead:out.p=a->p;return true;
   case kCabinActorPositionWrite:a->p=r.p;return true;
   case kCabinActorBits:if(r.c)a->bits|=r.b;else a->bits&=~r.b;return true;
   case kCabinAevEnabled:aev[r.a]=r.b!=0;return true;
   case kCabinAdrEnabled:adr[r.a]=r.b!=0;return true;
   case kCabinCameraRegionEnabled:cameraRegion=r.b!=0;return true;
   case kCabinPlayer:out.actor=nullPlayer?nullptr:&player;return true;
   case kCabinEnemy:out.actor=bound[r.a];return true;
   case kCabinEnemySpawn:out.actor=nullSpawn?nullptr:&enemy[r.a==2?1:0];return true;
   case kCabinBindEnemy:bound[r.a]=a;return true;
   case kCabinGlobalBit:{uint32 &w=r.a==0x2c?global2c:global30;if(r.c)w|=1U<<r.b;else w&=~(1U<<r.b);return true;}
   case kCabinContextRead:out.a=!contextPresent||(context&(1U<<r.a));return true;
   case kCabinContextWrite:if(contextPresent)context|=1U<<r.a;return true;
   case kCabinCurrentCamera:out.a=cut;return true;
   case kCabinSelectCamera:cut=r.a;return true;
   case kCabinCameraSettled:out.a=cameraDone;return true;
   case kCabinPlayerStance:out.a=stance;return true;
   case kCabinPlayerAlign:a->p=r.p;a->q=Math::Vector3d(0,r.x,0);return true;
   case kCabinMessageSettled:out.a=messageDone;return true;
   case kCabinChoiceAnswer:out.a=choice;return true;
   case kCabinBindItem:case kCabinIdentityBind:case kCabinEnemyPreload:case kCabinActorCreate:case kCabinActorPost:
   case kCabinAmbientSpawn:case kCabinQueueTask:case kCabinRegisterCallback:case kCabinAevNumber:case kCabinAevType:
   case kCabinVariantMapRefresh:case kCabinCutRemap:case kCabinCameraNotification:case kCabinPlayerBegin:case kCabinPlayerWeaponMode:
   case kCabinActorMotion:case kCabinPlayerControllerReset:case kCabinPlayerResume:case kCabinPlayerVoice:case kCabinBoundSound:case kCabinStreamPause:
   case kCabinFade:case kCabinRoomPresentation:case kCabinRoomSound:case kCabinPositionSound:case kCabinMusicRequest:case kCabinMusicSelect:
   case kCabinRoomMessage:case kCabinScenarioStart:case kCabinRemoveEvent:return true;
   }
   return false;
  }
 };
 static CabinR314Task task(uint32 e){CabinR314Task t;initializeCabinR314Task(e,t);return t;}
 void testFirstVisitDoesNotGrantCrankOrSpawnLisa(){
  Host h;CabinR314RoomState r;TS_ASSERT(initializeCabinR314Room(0x314,r,&h));TS_ASSERT(r.initialized&&!r.refused);
  TS_ASSERT_EQUALS(h.draws,8U);TS_ASSERT_EQUALS(h.tally(kCabinAmbientSpawn),6U);TS_ASSERT_EQUALS(h.tally(kCabinPickup481c40,60,1),1U);
  TS_ASSERT_EQUALS(h.tally(kCabinIdentityBind,410,1),1U);TS_ASSERT_EQUALS(h.tally(kCabinEnemyPreload,19),1U);
  TS_ASSERT_EQUALS(h.tally(kCabinQueueTask,15,101),1U);TS_ASSERT_EQUALS(h.tally(kCabinQueueTask,15,106),1U);TS_ASSERT_EQUALS(h.tally(kCabinQueueTask,15,107),1U);
  TS_ASSERT(!h.aev[5]&&!h.aev[7]&&!h.aev[10]);TS_ASSERT(h.aev[4]);TS_ASSERT_EQUALS(h.tally(kCabinEnemySpawn),0U);TS_ASSERT_EQUALS(h.tally(kCabinCampaignWrite),0U);
  TS_ASSERT_EQUALS(h.prop.query,0x23fU);const uint calls=h.calls.size();TS_ASSERT(initializeCabinR314Room(0x314,r,&h));TS_ASSERT_EQUALS(calls,h.calls.size());
 }
 void testSourceRandomAmbientCountsAndPositions(){Host h;h.random[0]=1;h.random[5]=1;CabinR314RoomState r;TS_ASSERT(initializeCabinR314Room(0x314,r,&h));TS_ASSERT_EQUALS(h.draws,10U);TS_ASSERT_EQUALS(h.tally(kCabinAmbientSpawn),8U);uint i=0;for(const auto &c:h.calls)if(c.operation==kCabinAmbientSpawn){TS_ASSERT_EQUALS(c.p.x(),i<4?-365.5f:154.90000915527344f);++i;}}
 void testCollectedReloadArmsContactWithoutRegrantingOrSyntheticScene(){Host h;h.campaign[3][96]=true;CabinR314RoomState r;TS_ASSERT(initializeCabinR314Room(0x314,r,&h));TS_ASSERT(!h.aev[4]&&!h.aev[7]);TS_ASSERT_EQUALS(h.tally(kCabinRegisterCallback,1,100),1U);TS_ASSERT_EQUALS(h.tally(kCabinQueueTask,15,101),0U);TS_ASSERT_EQUALS(h.tally(kCabinEnemySpawn),0U);TS_ASSERT(!h.campaign[1][45]);}
 void testCompletedVisitDoesNotReplayIntroOrFabricateDeadLisa(){Host h;h.campaign[1][45]=h.campaign[3][96]=true;CabinR314RoomState r;TS_ASSERT(initializeCabinR314Room(0x314,r,&h));TS_ASSERT_EQUALS(h.tally(kCabinRegisterCallback,1,100),0U);TS_ASSERT_EQUALS(h.tally(kCabinQueueTask,15,101),0U);TS_ASSERT_EQUALS(h.tally(kCabinEnemySpawn),0U);TS_ASSERT_EQUALS(h.tally(kCabinCampaignWrite),0U);TS_ASSERT_EQUALS(h.tally(kCabinEnemyPreload,19),1U);}
 void testLateVariantOwnsRemapsAndActualChoiceCallback(){Host h;h.campaign[1][210]=true;CabinR314RoomState r;TS_ASSERT(initializeCabinR314Room(0x314,r,&h));TS_ASSERT(h.aev[10]);TS_ASSERT_EQUALS(h.tally(kCabinVariantMapRefresh),1U);TS_ASSERT_EQUALS(h.tally(kCabinCutRemap,10,11),1U);TS_ASSERT_EQUALS(h.tally(kCabinCutRemap,8,9),1U);TS_ASSERT_EQUALS(h.tally(kCabinRegisterCallback,3,108),1U);}
 void testCrankMonitorWaitsForRealCollectedFlagThenRegistersSiblings(){Host h;auto t=task(101);TS_ASSERT(advanceCabinR314Task(t,1,&h));TS_ASSERT(!t.removed);TS_ASSERT_EQUALS(h.tally(kCabinRegisterCallback),0U);h.campaign[3][96]=true;TS_ASSERT(advanceCabinR314Task(t,1,&h));TS_ASSERT(t.removed&&h.aev[5]&&!h.aev[4]&&!h.cameraRegion);TS_ASSERT_EQUALS(h.tally(kCabinRegisterCallback,1,100),1U);TS_ASSERT_EQUALS(h.tally(kCabinQueueTask,15,103),1U);TS_ASSERT_EQUALS(h.tally(kCabinQueueTask,15,104),1U);TS_ASSERT_EQUALS(h.tally(kCabinCampaignWrite),0U);}
 void testPreludeNeedsOriginalCameraAndPreservesItsOwnTimer(){Host h;auto t=task(103);TS_ASSERT(advanceCabinR314Task(t,100,&h));TS_ASSERT_EQUALS(t.phase,0U);h.cut=5;TS_ASSERT(advanceCabinR314Task(t,100,&h));TS_ASSERT_EQUALS(t.phase,1U);TS_ASSERT_EQUALS(t.remaining,40.f);TS_ASSERT_EQUALS(h.tally(kCabinQueueTask,15,105),1U);TS_ASSERT(advanceCabinR314Task(t,39,&h));TS_ASSERT(!t.removed);TS_ASSERT(advanceCabinR314Task(t,1,&h));TS_ASSERT(t.removed);TS_ASSERT_EQUALS(h.tally(kCabinPlayerResume,3),1U);TS_ASSERT_EQUALS(h.global2c,0U);TS_ASSERT_EQUALS(h.global30,0U);}
 void testGlimpseUsesSharedContextAndRealPatternThenHidesItsOwnActor(){Host h;auto t=task(104);h.cut=11;TS_ASSERT(advanceCabinR314Task(t,1,&h));TS_ASSERT_EQUALS(h.tally(kCabinEnemySpawn),0U);h.cut=12;TS_ASSERT(advanceCabinR314Task(t,1,&h));TS_ASSERT_EQUALS(t.phase,1U);TS_ASSERT_EQUALS(h.tally(kCabinEnemySpawn,2,0),1U);TS_ASSERT(h.enemy[1].bits&2);h.enemy[1].p=Math::Vector3d(265,0,-155);TS_ASSERT(advanceCabinR314Task(t,50,&h));TS_ASSERT(t.removed);TS_ASSERT_EQUALS(h.enemy[1].p,Math::Vector3d(265,500,-155));TS_ASSERT_EQUALS(h.enemy[1].query&0x22,0U);TS_ASSERT_EQUALS(h.tally(kCabinCampaignWrite),0U);}
 void testGlimpseStopsIfMainScriptSignalsOrOriginalContextIsNull(){for(uint i=0;i<2;++i){Host h;auto t=task(104);h.context=i?0:1;h.contextPresent=!i;TS_ASSERT(advanceCabinR314Task(t,1,&h));TS_ASSERT(t.removed);TS_ASSERT_EQUALS(h.tally(kCabinEnemySpawn),0U);}}
 void testMainCameraWaitAndTimerPauseDiscardOvershoot(){Host h;auto t=task(100);TS_ASSERT(advanceCabinR314Task(t,100,&h));TS_ASSERT_EQUALS(t.phase,1U);TS_ASSERT_EQUALS(t.wait,kCabinCameraWait);TS_ASSERT(advanceCabinR314Task(t,100,&h));TS_ASSERT_EQUALS(h.tally(kCabinEnemySpawn),0U);h.cameraDone=true;TS_ASSERT(advanceCabinR314Task(t,100,&h));TS_ASSERT_EQUALS(t.phase,2U);TS_ASSERT_EQUALS(t.remaining,30.f);h.paused=true;TS_ASSERT(advanceCabinR314Task(t,100,&h));TS_ASSERT_EQUALS(t.remaining,30.f);h.paused=false;TS_ASSERT(advanceCabinR314Task(t,100,&h));TS_ASSERT_EQUALS(t.phase,3U);TS_ASSERT_EQUALS(t.remaining,4.f);}
 void testFullScriptBothCharactersNeverGrantsCrankOrKillsLisa(){for(uint ch=0;ch<2;++ch){Host h;h.character=ch;h.cameraDone=true;auto t=task(100);uint iterations=0;for(;iterations<100&&!t.removed;++iterations)TS_ASSERT(advanceCabinR314Task(t,1000,&h));TS_ASSERT(t.removed);TS_ASSERT_EQUALS(t.phase,25U);TS_ASSERT(h.campaign[1][45]);TS_ASSERT(!h.campaign[3][96]);TS_ASSERT_EQUALS(h.tally(kCabinCampaignWrite),1U);TS_ASSERT_EQUALS(h.tally(kCabinEnemySpawn,1,0),1U);TS_ASSERT_EQUALS(h.tally(kCabinActorMotion,0x206),2U);TS_ASSERT_EQUALS(h.tally(kCabinPlayerControllerReset),2U);TS_ASSERT_EQUALS(h.cut,14U);TS_ASSERT_EQUALS(h.global2c,0U);TS_ASSERT_EQUALS(h.global30,0U);TS_ASSERT_EQUALS(h.player.query&4,4U);TS_ASSERT_EQUALS(h.enemy[0].p,Math::Vector3d(14.300000190734863f,0,-561));TS_ASSERT(h.enemy[0].bits&2);TS_ASSERT_EQUALS(h.tally(kCabinMusicSelect,3,0x14),1U);}}
 void testCharacterVoiceWaitAndWakeElevationComeFromExactSource(){for(uint ch=0;ch<2;++ch){Host h;h.character=ch;auto t=task(100);t.phase=10;TS_ASSERT(advanceCabinR314Task(t,1,&h));TS_ASSERT_EQUALS(t.remaining,ch?200.f:100.f);TS_ASSERT_EQUALS(h.tally(kCabinRoomSound,1,ch?0x15:0x14),1U);t.phase=18;t.wait=kCabinNoWait;TS_ASSERT(advanceCabinR314Task(t,1,&h));TS_ASSERT_EQUALS(h.player.p.y(),ch?7.f:0.f);}}
 void testSoundOwnersRespectCameraGateAndEveryOriginalRngDraw(){Host h;auto t=task(107);h.cut=0;TS_ASSERT(advanceCabinR314Task(t,0,&h));TS_ASSERT_EQUALS(h.draws,1U);TS_ASSERT_EQUALS(t.wait,kCabinNoWait);h.cut=10;h.random[1]=0x20;TS_ASSERT(advanceCabinR314Task(t,0,&h));TS_ASSERT_EQUALS(h.draws,2U);TS_ASSERT_EQUALS(t.remaining,90.f);TS_ASSERT_EQUALS(h.tally(kCabinRoomSound),0U);TS_ASSERT(advanceCabinR314Task(t,90,&h));TS_ASSERT_EQUALS(h.draws,3U);TS_ASSERT_EQUALS(h.tally(kCabinRoomSound,1,0x6a),1U);}
 void testSoundVariantThreeDrawsASecondWordAndPreludeCuesAreSeparated(){Host h;h.cut=10;h.random[0]=0x30;h.random[1]=1;auto t=task(107);TS_ASSERT(advanceCabinR314Task(t,1,&h));TS_ASSERT_EQUALS(h.draws,2U);TS_ASSERT_EQUALS(h.tally(kCabinRoomSound,1,0x6b),1U);auto p=task(105);TS_ASSERT(advanceCabinR314Task(p,1,&h));TS_ASSERT_EQUALS(p.remaining,42.f);TS_ASSERT_EQUALS(h.tally(kCabinRoomSound,0,0x7d),1U);TS_ASSERT(advanceCabinR314Task(p,41,&h));TS_ASSERT(!p.removed);TS_ASSERT(advanceCabinR314Task(p,1,&h));TS_ASSERT(p.removed);TS_ASSERT_EQUALS(h.tally(kCabinRoomSound,0,0x7c),1U);}
 void testAmbientPositionalOneShotKeepsResidentControllerWithoutReplay(){Host h;auto t=task(106);TS_ASSERT(advanceCabinR314Task(t,100,&h));TS_ASSERT_EQUALS(t.remaining,1.f);TS_ASSERT(advanceCabinR314Task(t,1,&h));TS_ASSERT_EQUALS(t.phase,2U);TS_ASSERT(!t.removed);TS_ASSERT(advanceCabinR314Task(t,100,&h));TS_ASSERT_EQUALS(h.tally(kCabinPositionSound,1,0x3e),1U);}
 void testLateExitChoiceWaitsForRealAnswerAndRearmsAreaForEitherChoice(){for(uint answer=0;answer<2;++answer){Host h;h.choice=answer;h.aev[10]=false;auto t=task(108);TS_ASSERT(advanceCabinR314Task(t,1,&h));TS_ASSERT_EQUALS(t.wait,kCabinMessageWait);TS_ASSERT(advanceCabinR314Task(t,100,&h));TS_ASSERT(!t.removed&&!h.adr[1]);h.messageDone=true;TS_ASSERT(advanceCabinR314Task(t,1,&h));TS_ASSERT(t.removed&&h.aev[10]);TS_ASSERT_EQUALS(h.adr[1],answer==0);TS_ASSERT_EQUALS(h.tally(kCabinScenarioStart,1),answer==0?1U:0U);}}
 void testUnsupportedOwnersFailWithoutCompletingEncounter(){Host h;auto t=task(100);t.phase=1;h.fail=kCabinActorMotion;TS_ASSERT(!advanceCabinR314Task(t,1,&h));TS_ASSERT(t.refused&&!t.removed);TS_ASSERT_EQUALS(t.phase,1U);TS_ASSERT(!h.campaign[1][45]);Host missing;auto n=task(100);n.phase=1;missing.nullSpawn=true;TS_ASSERT(!advanceCabinR314Task(n,1,&missing));TS_ASSERT(!missing.campaign[1][45]);}
 void testCancellationUsesLifecycleBeforePauseAndRejectsMalformedInput(){Host h;h.paused=true;auto t=task(100);t.cancelRequested=true;TS_ASSERT(advanceCabinR314Task(t,1,&h));TS_ASSERT(t.removed);TS_ASSERT_EQUALS(h.tally(kCabinPauseWords),0U);auto invalid=task(101);TS_ASSERT(!advanceCabinR314Task(invalid,std::numeric_limits<float>::quiet_NaN(),&h));CabinR314Task unsupported;TS_ASSERT(!initializeCabinR314Task(102,unsupported));TS_ASSERT(unsupported.refused);CabinR314RoomState room;TS_ASSERT(!initializeCabinR314Room(0x315,room,&h));}
};
