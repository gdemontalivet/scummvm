/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/socketr11a.h"
#include "common/array.h"
#include <limits>
using namespace Reevengi::HD;
class SocketR11aTestSuite:public CxxTest::TestSuite {
public:
 struct Actor {Math::Vector3d p,q;uint32 query;Actor():query(0){}};
 struct Host:SocketR11aHost {
  Common::Array<SocketR11aCall> calls;Actor item,player,dog;Actor *bound;
  bool campaign[7][600],aev[8],adr[2],global[32],paused,cameraDone,messageDone,pickupDone,sceneDone,nullDisplay,nullDog;
  uint32 character,previous,mailbox,cut,random[16],draws;int fail;
  Host():bound(&item),paused(false),cameraDone(false),messageDone(false),pickupDone(false),sceneDone(false),nullDisplay(false),nullDog(false),character(0),previous(0x10a),mailbox(0),cut(2),draws(0),fail(-1){
   for(uint32 i=0;i<7;++i)for(uint32 j=0;j<600;++j)campaign[i][j]=false;
   for(uint32 i=0;i<8;++i)aev[i]=true;adr[0]=true;adr[1]=false;
   for(uint32 i=0;i<32;++i)global[i]=false;for(uint32 i=0;i<16;++i)random[i]=0;
  }
  uint32 tally(SocketR11aOperation op,uint32 a=0xffffffffU,uint32 b=0xffffffffU)const{uint32 n=0;for(uint32 i=0;i<calls.size();++i)if(calls[i].operation==op&&(a==0xffffffffU||calls[i].a==a)&&(b==0xffffffffU||calls[i].b==b))++n;return n;}
  bool call(const SocketR11aCall &r,SocketR11aReply &out)override{
   calls.push_back(r);if(int(r.operation)==fail)return false;Actor *a=static_cast<Actor *>(r.actor);
   switch(r.operation){
   case kSocketPauseWords:out.a=paused?0x20:0;return true;
   case kSocketCharacter:out.a=character;return true;
   case kSocketPreviousRoom:out.a=previous;return true;
   case kSocketCampaignRead:out.a=campaign[r.a][r.b];return true;
   case kSocketCampaignWrite:campaign[r.a][r.b]=r.c!=0;return true;
   case kSocketMailboxRead:out.a=mailbox;return true;
   case kSocketMailboxWrite:mailbox=r.a;return true;
   case kSocketDisplay:item.p=r.p;item.q=r.q;out.actor=nullDisplay?nullptr:&item;return true;
   case kSocketBindItem:bound=a;return true;
   case kSocketItem:out.actor=bound;return true;
   case kSocketActorQuery:if(r.b)a->query|=r.a;else a->query&=~r.a;return true;
   case kSocketActorPose:a->p=r.p;a->q=r.q;return true;
   case kSocketAevEnabled:aev[r.a]=r.b!=0;return true;
   case kSocketAdrEnabled:adr[r.a]=r.b!=0;return true;
   case kSocketRandomWord:out.a=random[draws%16];++draws;return true;
   case kSocketCurrentCamera:out.a=cut;return true;
   case kSocketSelectCamera:cut=r.a;return true;
   case kSocketCameraSettled:out.a=cameraDone;return true;
   case kSocketGlobalBit:global[r.b]=r.c!=0;return true;
   case kSocketPlayer:out.actor=&player;return true;
   case kSocketMessageSettled:out.a=messageDone;return true;
   case kSocketPickupSettled:out.a=pickupDone;return true;
   case kSocketEnemySpawn:out.actor=nullDog?nullptr:&dog;return true;
   case kSocketSceneSettled:out.a=sceneDone;return true;
   case kSocketPickupFixed:case kSocketIdentityBind:case kSocketEnemyPreload:case kSocketEnemyRevisit:
   case kSocketRegisterCallback:case kSocketQueueTask:case kSocketAmbientSpawn:case kSocketCameraNotification:
   case kSocketRoomPresentation:case kSocketPlayerControllerReset:case kSocketRoomMessage:case kSocketAevMode480360:
   case kSocketPickupBegin:case kSocketFadeIn:case kSocketRoomSound:case kSocketPositionSound:case kSocketBindEnemy:
   case kSocketEnemyBits:case kSocketEnemySound:case kSocketScenePrepare:case kSocketSceneRequest:
   case kSocketPlayerResume:case kSocketRemoveEvent:return true;
   }
   return false;
  }
 };
 static SocketR11aTask task(uint32 event){SocketR11aTask s;initializeSocketR11aTask(event,s);return s;}
 static void inspectUntilMessage(Host &h,SocketR11aTask &s){advanceSocketR11aTask(s,1,&h);h.cameraDone=true;advanceSocketR11aTask(s,1,&h);advanceSocketR11aTask(s,1,&h);}
public:
 void testEmptyChrisInitializerPreservesRealDoorAndDisplayGates(){
  Host h;h.random[0]=1;SocketR11aRoomState s;TS_ASSERT(initializeSocketR11aRoom(0x11a,s,&h));
  TS_ASSERT(!h.adr[1]);TS_ASSERT(h.aev[0]&&h.aev[2]&&h.aev[5]);TS_ASSERT(!h.aev[3]&&!h.aev[4]);
  TS_ASSERT_EQUALS(h.item.query,0x200U);TS_ASSERT_EQUALS(h.item.p.y(),138.94509887695312f);
  TS_ASSERT_EQUALS(h.tally(kSocketIdentityBind,583,1),1U);TS_ASSERT_EQUALS(h.tally(kSocketEnemyPreload,9),1U);
  TS_ASSERT_EQUALS(h.tally(kSocketRegisterCallback,3,107),1U);TS_ASSERT_EQUALS(h.tally(kSocketRegisterCallback,2,101),1U);
  TS_ASSERT_EQUALS(h.tally(kSocketAmbientSpawn),10U);TS_ASSERT_EQUALS(h.draws,5U);TS_ASSERT_EQUALS(h.tally(kSocketCampaignWrite),0U);
  TS_ASSERT_EQUALS(h.tally(kSocketQueueTask,15,100),1U);TS_ASSERT_EQUALS(h.tally(kSocketQueueTask,15,110),1U);
  uint32 before=h.calls.size();TS_ASSERT(initializeSocketR11aRoom(0x11a,s,&h));TS_ASSERT_EQUALS(h.calls.size(),before);
 }
 void testPlacedReloadRecreatesRemovalPickupAndLivingDogReturn(){
  Host h;h.campaign[1][139]=h.campaign[1][175]=true;SocketR11aRoomState s;TS_ASSERT(initializeSocketR11aRoom(0x11a,s,&h));
  TS_ASSERT(h.adr[1]);TS_ASSERT(!h.aev[0]&&!h.aev[2]&&!h.aev[4]&&!h.aev[5]&&!h.aev[6]);TS_ASSERT(h.item.query&2);
  TS_ASSERT_EQUALS(h.tally(kSocketPickupFixed,53,1),1U);TS_ASSERT_EQUALS(h.tally(kSocketEnemyRevisit,1),1U);TS_ASSERT_EQUALS(h.tally(kSocketEnemyPreload),0U);
  Host helmet;helmet.campaign[1][175]=helmet.campaign[3][69]=true;SocketR11aRoomState t;TS_ASSERT(initializeSocketR11aRoom(0x11a,t,&helmet));TS_ASSERT_EQUALS(helmet.tally(kSocketEnemyRevisit),0U);
 }
 void testJillInitializerUsesOriginalStoryGatesAndPreviousRoom(){
  for(uint32 bits=0;bits<16;++bits){Host h;h.character=1;h.previous=(bits&8)?0x10b:0x10a;h.campaign[0][130]=(bits&1)!=0;h.campaign[3][219]=(bits&2)!=0;h.campaign[3][69]=(bits&4)!=0;SocketR11aRoomState s;
   TS_ASSERT(initializeSocketR11aRoom(0x11a,s,&h));bool eligible=(bits&1)==0&&(bits&2)==0&&(bits&4)&&(bits&8);
   TS_ASSERT_EQUALS(h.tally(kSocketRegisterCallback,1,106),eligible?1U:0U);TS_ASSERT_EQUALS(h.tally(kSocketAevEnabled,3,0),eligible?0U:1U);
  }
 }
 void testAcceptedUsePushesPlacementAndWaitsActualCamera(){
  Host h;h.mailbox=53;h.campaign[3][320]=true;SocketR11aTask s=task(100);TS_ASSERT(advanceSocketR11aTask(s,1,&h));
  TS_ASSERT_EQUALS(h.mailbox,0U);TS_ASSERT(h.campaign[1][139]&&h.campaign[4][81]);TS_ASSERT(!h.campaign[3][320]);
  TS_ASSERT_EQUALS(s.callback,103U);TS_ASSERT_EQUALS(s.depth,1U);TS_ASSERT_EQUALS(s.returnCallback[0],100U);TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(h.cut,5U);
  TS_ASSERT(h.global[0]&&h.global[1]&&h.global[8]&&h.global[3]);TS_ASSERT(!h.aev[0]&&!h.aev[3]&&!h.aev[4]&&!h.aev[5]);
  TS_ASSERT(advanceSocketR11aTask(s,1000,&h));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(s.elapsed,0.0f);TS_ASSERT(!h.adr[1]);
 }
 void testPlacementThresholdsCheckBeforeAdvanceAndPopOriginalMonitor(){
  Host h;h.mailbox=53;SocketR11aTask s=task(100);TS_ASSERT(advanceSocketR11aTask(s,1,&h));h.cameraDone=true;
  TS_ASSERT(advanceSocketR11aTask(s,59,&h));TS_ASSERT_EQUALS(s.elapsed,60.0f);TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(h.tally(kSocketRoomSound,1,0x14),0U);
  TS_ASSERT(advanceSocketR11aTask(s,40,&h));TS_ASSERT_EQUALS(s.elapsed,100.0f);TS_ASSERT_EQUALS(s.phase,3U);TS_ASSERT(h.item.query&2);TS_ASSERT(!h.adr[1]);
  TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,4U);TS_ASSERT_EQUALS(s.remaining,10.0f);
  TS_ASSERT(advanceSocketR11aTask(s,9,&h));TS_ASSERT(!h.adr[1]);TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT(h.adr[1]);TS_ASSERT_EQUALS(h.cut,2U);TS_ASSERT_EQUALS(s.phase,5U);
  TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT_EQUALS(s.callback,100U);TS_ASSERT_EQUALS(s.phase,0U);TS_ASSERT_EQUALS(s.depth,0U);TS_ASSERT(!s.removed);
  TS_ASSERT(!h.global[0]&&!h.global[1]&&!h.global[8]&&!h.global[3]);TS_ASSERT(h.aev[3]);TS_ASSERT_EQUALS(h.item.p.z(),-697.33837890625f);
  TS_ASSERT_EQUALS(h.tally(kSocketRoomSound,1,0x14),1U);TS_ASSERT_EQUALS(h.tally(kSocketRoomSound,1,0x29),1U);
 }
 void testWrongMailboxAndAlreadyPlacedUsePreserveOriginalBehavior(){
  Host h;SocketR11aTask s=task(100);h.mailbox=52;TS_ASSERT(advanceSocketR11aTask(s,1000,&h));TS_ASSERT_EQUALS(h.tally(kSocketMailboxWrite),0U);
  h.mailbox=53;h.campaign[1][139]=true;TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT_EQUALS(h.mailbox,53U);TS_ASSERT_EQUALS(h.tally(kSocketFadeIn),1U);TS_ASSERT_EQUALS(s.depth,0U);
 }
 void testEmptyInspectionWaitsForMessageThenRestoresActualCamera(){
  Host h;SocketR11aTask s=task(101);inspectUntilMessage(h,s);TS_ASSERT_EQUALS(s.phase,20U);TS_ASSERT_EQUALS(h.tally(kSocketRoomMessage,0),1U);
  TS_ASSERT(advanceSocketR11aTask(s,1000,&h));TS_ASSERT_EQUALS(s.callback,101U);h.messageDone=true;TS_ASSERT(advanceSocketR11aTask(s,1,&h));
  TS_ASSERT_EQUALS(s.callback,0x611d30U);TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT(h.aev[0]&&h.aev[5]);TS_ASSERT_EQUALS(h.cut,2U);TS_ASSERT(!s.removed);
  TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT(s.removed);TS_ASSERT(h.aev[1]);TS_ASSERT(!h.global[8]&&!h.global[1]&&!h.global[3]);
  TS_ASSERT_EQUALS(h.tally(kSocketPickupBegin),0U);
 }
 void testRemovalCommitsOnlyAfterPickupOwnerSetsCollected320(){
  Host h;h.campaign[1][139]=h.campaign[4][81]=true;h.adr[1]=true;h.item.query=2;SocketR11aTask s=task(101);inspectUntilMessage(h,s);h.messageDone=true;
  TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT_EQUALS(s.phase,11U);TS_ASSERT_EQUALS(h.tally(kSocketPickupBegin,2,0),1U);
  TS_ASSERT(advanceSocketR11aTask(s,1000,&h));TS_ASSERT(h.campaign[1][139]&&h.adr[1]);
  h.pickupDone=h.campaign[3][320]=true;TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT(!h.campaign[1][139]&&!h.campaign[4][81]&&!h.adr[1]);TS_ASSERT(!(h.item.query&2));TS_ASSERT(h.aev[0]&&h.aev[2]&&h.aev[5]);TS_ASSERT_EQUALS(h.tally(kSocketQueueTask,15,102),1U);
 }
 void testPickupCancelLeavesDoorAndObjectInPlace(){
  Host h;h.campaign[1][139]=h.campaign[4][81]=true;h.item.query=2;h.adr[1]=true;SocketR11aTask s=task(101);inspectUntilMessage(h,s);h.messageDone=true;advanceSocketR11aTask(s,1,&h);h.pickupDone=true;
  TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT(h.campaign[1][139]&&h.campaign[4][81]&&h.adr[1]);TS_ASSERT(h.item.query&2);TS_ASSERT_EQUALS(h.tally(kSocketQueueTask,15,102),0U);
 }
 void testRemovalSoundUsesFiveUnitWaitAndDiscardsOvershoot(){
  Host h;SocketR11aTask s=task(102);TS_ASSERT(advanceSocketR11aTask(s,100,&h));TS_ASSERT_EQUALS(s.remaining,5.0f);TS_ASSERT(!s.removed);
  TS_ASSERT(advanceSocketR11aTask(s,4,&h));TS_ASSERT_EQUALS(h.tally(kSocketRoomSound),0U);TS_ASSERT(advanceSocketR11aTask(s,100,&h));TS_ASSERT(s.removed);TS_ASSERT_EQUALS(h.tally(kSocketRoomSound,1,0x15),1U);
 }
 void testDogContactWaitsThirtyThenUsesActualPatternOneAndIdentityOwner(){
  for(uint32 nil=0;nil<2;++nil){Host h;h.nullDog=nil!=0;SocketR11aTask s=task(107);TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT_EQUALS(h.tally(kSocketPositionSound,1,0x1a),1U);TS_ASSERT(!h.campaign[1][175]);
   TS_ASSERT(advanceSocketR11aTask(s,29,&h));TS_ASSERT_EQUALS(h.tally(kSocketEnemySpawn),0U);TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT(h.campaign[1][175]);TS_ASSERT(s.removed);TS_ASSERT_EQUALS(h.tally(kSocketEnemySpawn,1,0),1U);TS_ASSERT_EQUALS(h.tally(kSocketEnemySound,2,0xb),nil?0U:1U);TS_ASSERT_EQUALS(h.tally(kSocketEnemyBits,0x1444,0x8000),nil?0U:1U);
  }
 }
 void testAmbientDrawsBeforeCameraGateAndPreservesConditionalExtraDraw(){
  Host h;SocketR11aTask s=task(110);TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT_EQUALS(h.draws,1U);TS_ASSERT_EQUALS(h.tally(kSocketRoomSound),0U);
  h.cut=4;h.random[1]=2;TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT_EQUALS(h.draws,2U);TS_ASSERT_EQUALS(s.wait,kSocketNoWait);
  h.random[2]=3;h.random[3]=1;TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT_EQUALS(h.draws,4U);TS_ASSERT_EQUALS(h.tally(kSocketRoomSound,1,0x6b),1U);TS_ASSERT_EQUALS(s.remaining,90.0f);
  TS_ASSERT(advanceSocketR11aTask(s,89,&h));TS_ASSERT_EQUALS(h.draws,4U);TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT_EQUALS(h.draws,5U);
 }
 void testSceneCallbackRequiresRealSceneCompletion(){
  Host h;SocketR11aTask forward=task(106);TS_ASSERT(advanceSocketR11aTask(forward,1,&h));TS_ASSERT(forward.removed);TS_ASSERT_EQUALS(h.tally(kSocketQueueTask,3,105),1U);
  SocketR11aTask s=task(105);TS_ASSERT(advanceSocketR11aTask(s,1000,&h));TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT(!s.removed);TS_ASSERT(!h.campaign[0][130]);TS_ASSERT_EQUALS(h.tally(kSocketSceneRequest,0,0),1U);
  h.sceneDone=true;TS_ASSERT(advanceSocketR11aTask(s,1,&h));TS_ASSERT(s.removed);TS_ASSERT(h.campaign[0][130]&&h.campaign[3][335]);TS_ASSERT(!h.aev[3]);
 }
 void testScenePoseCallbacksUseOriginalItemTransforms(){
  Host h;SocketR11aTask a=task(108);TS_ASSERT(advanceSocketR11aTask(a,1,&h));TS_ASSERT_EQUALS(h.item.p.x(),100.20000457763672f);TS_ASSERT(a.removed);
  SocketR11aTask b=task(109);TS_ASSERT(advanceSocketR11aTask(b,1,&h));TS_ASSERT_EQUALS(h.item.p.x(),91.79280853271484f);TS_ASSERT(b.removed);
 }
 void testPauseInvalidInputAndMissingOwnerFailClosed(){
  Host h;SocketR11aTask s=task(102);advanceSocketR11aTask(s,1,&h);h.paused=true;TS_ASSERT(advanceSocketR11aTask(s,1000,&h));TS_ASSERT_EQUALS(s.remaining,5.0f);
  TS_ASSERT(!advanceSocketR11aTask(s,std::numeric_limits<float>::quiet_NaN(),&h));TS_ASSERT(s.refused);
  SocketR11aTask bad;TS_ASSERT(!initializeSocketR11aTask(104,bad));TS_ASSERT(bad.refused);
  SocketR11aRoomState r;Host wrong;TS_ASSERT(!initializeSocketR11aRoom(0x11b,r,&wrong));TS_ASSERT(wrong.calls.empty());
  Host failing;failing.fail=kSocketRoomMessage;SocketR11aTask t=task(101);inspectUntilMessage(failing,t);TS_ASSERT(t.refused);uint32 n=failing.calls.size();failing.fail=-1;TS_ASSERT(!advanceSocketR11aTask(t,1,&failing));TS_ASSERT_EQUALS(failing.calls.size(),n);
 }
};
