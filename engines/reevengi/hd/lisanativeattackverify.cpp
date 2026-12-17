/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "lisanativechild.h"
#include "cabinnative.h"
#include "common/debug.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaAttacks(){
 const auto fail=[&](const char*s){warning("HD Lisa attacks detail: %s; %s",s,_status.c_str());_status=s;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;
 // Private source-attack checkpoints. No completed ordinary Lisa AI or
 // fresh earned Cabin encounter is claimed; only target stances are steered.
 for(uint character=0;character<2;++character){
  const auto setup=[&](uint hp)->bool{
   if(character)_progress.startJill();else _progress.startChris();_progress.health=hp;
   const Math::Vector3d feet(-25,0,-609.5f),lisa(14.3f,0,-561);
   if(!loadRoom(3,0x14,&feet,14,1.39626348f)||!createLisaModel(0,lisa,-1.6231563f,2,0x11))return false;
   LisaActorState parent;parent.attackDamage=200;parent.configuration=0;parent.variant=1;
   for(uint i=0;i<5;++i){LisaActorCall r(kLisaChildrenInitialize);r.sourceAddress=0x5b59d0;r.a=i;LisaActorReply out;if(!_lisaNative[0]->call(r,parent,out)||!out.value)return false;}
   return _nativePlayer.life.category()==3&&(_nativePlayer.life.handle.high&0xffff)==1&&_nativeActorLives.resolve4EC610(_nativePlayer.life.handle).owner==this;
  };
  const uint maximum=character?960:1400;
  if(!setup(maximum))return fail("Actual current player/source child attack checkpoint did not load");
  const auto bag=_progress.inventory;const auto flags=_progress.campaign;auto actor=_lisaNative[0];
  // Real source queue publication is separate from its real receiver.
  if(!actor->queuePlayerHit(_playerPosition+Math::Vector3d(1,0,0),1)||_progress.health!=maximum||actor->_playerMessages.size()!=2||actor->_playerMessages[0].family!=3||actor->_playerMessages[1].family!=4)return fail("Lisa damage applied synchronously or lost family3/family4 ordering");
  if(!createLisaModel(1,Math::Vector3d(307,0,-382),-2.25f,2,0x11))return fail("Second actual Lisa actor failed");
  LisaActorState second;second.attackDamage=200;LisaActorCall init(kLisaChildrenInitialize);init.sourceAddress=0x5b59d0;LisaActorReply reply;
  if(!_lisaNative[1]->call(init,second,reply)||!_lisaNative[1]->queuePlayerHit(_playerPosition,1)||actor->_playerMessages.size()!=2||!_lisaNative[1]->_playerMessages.empty()||_lisaNative[1]->hitEffects())return fail("Separate Lisa actors did not share the actual hit-admission manager");
  if(!drainLisaPlayerHits()||_progress.health!=maximum-200||_playerDamage.reaction<0||_nativePlayer.receivedDirect!=1||_nativePlayer.receivedContact!=1||actor->hitEffects()!=1)return fail("Actual queued Lisa damage did not reach HP/pain/effect request owners");
  for(uint frame=0;frame<300&&_playerDamage.reaction>=0;++frame)updateGameplayStep(33);
  if(_playerDamage.reaction>=0||_progress.health!=maximum-200||_nativeHitAdmission.wordC0D0)return fail("Lisa hit did not release the actual ordinary player reaction");
  if(memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||memcmp(flags.words,_progress.campaign.words,sizeof(flags.words)))return fail("Lisa damage changed inventory or story flags");
  if(!setup(maximum)||!_lisaNative[0]->queuePlayerHit(_playerPosition,1))return fail("Sender post packet checkpoint failed");
  actor=_lisaNative[0];const auto postClock=actor->motion().clockSteps;ProgressState refused;
  if(writeProgress(_progress,"lisa-pending-damage-must-refuse",refused))return fail("Pending sender1464 messages were saved before post");
  _inventoryOpen=true;updateLisaModels(100);_inventoryOpen=false;_focusPaused=true;updateLisaModels(100);_focusPaused=false;
  if(_progress.health!=maximum||actor->_playerMessages.size()!=2||actor->motion().clockSteps!=postClock)return fail("Modal pause dispatched or lost sender messages");
  if(!updateLisaModels(33)||_progress.health!=maximum-200||!actor->_playerMessages.empty()||actor->motion().clockSteps!=postClock+1)return fail("Real sender model/post did not dispatch its own ordered messages exactly once");
  if(!setup(maximum)||!_lisaNative[0]->queuePlayerHit(_playerPosition,1))return fail("Removed-sender post checkpoint failed");
  actor=_lisaNative[0];if(!actor->retire()||!lisaMessagesPending())return fail("Retirement destroyed the retained sender's post messages");
  //Controlled475D50 continuation after the real virtual3C. Source572B10
  //continues after5F68F0; complete deferred-removal/outer dispatch is separate.
  if(!drainLisaPlayerHits()||_progress.health!=maximum-200||lisaMessagesPending())return fail("Retained sender post incorrectly re-resolved the removed attacker");
  if(!setup(maximum)||!_lisaNative[0]->queuePlayerHit(_playerPosition,1))return fail("Destroyed queue owner checkpoint failed");
  const auto destructionRandom=_campaignRandom;clearLisaModels();updateGameplayStep(33);
  if(lisaMessagesPending()||_progress.health!=maximum||memcmp(destructionRandom.words,_campaignRandom.words,sizeof(destructionRandom.words)))return fail("Destroyed sender left a fabricated player inbox or dispatched orphan messages");
  if(!setup(maximum))return fail("Natural source child attack checkpoint failed");actor=_lisaNative[0];
  LisaActorState parent;parent.attackDamage=200;parent.variant=1;
  LisaActorCall attack(kLisaChildCommand);attack.sourceAddress=0x5b5b20;attack.a=0;
  if(!actor->call(attack,parent,reply))return fail("Original child attack command refused");
  uint witnesses=0;
  for(uint frame=0;frame<150&&!_nativePlayer.receivedDirect;++frame){
   const auto&motion=actor->child(0)->motion();
   if(motion.published&&motion.animationMap[14]!=255){
    const auto point=motion.published->worldJoints[motion.animationMap[14]].getPosition();float y;
    if(floorHeight(_collisionMesh,point.x(),point.z(),point.y(),1000,1000,y)){
     Math::Vector3d feet(point.x(),y,point.z());moveInRoom(_collisionMesh,feet,Math::Vector3d());_playerPosition=feet;++witnesses;
    }
   }
   updateGameplayStep(33);
  }
  if(!witnesses||_nativePlayer.receivedDirect!=1||_progress.health!=maximum-200||_playerDamage.reaction<0||actor->child(0)->control().motion.motion!=4)return fail("Real moving child bone sweeps never damaged the actual on-floor player");
  const uint count=_nativePlayer.queuedDirect;_inventoryOpen=true;updateLisaModels(100);_inventoryOpen=false;_focusPaused=true;updateLisaModels(100);_focusPaused=false;
  if(_nativePlayer.queuedDirect!=count)return fail("Paused Lisa models published extra hits");
  for(uint frame=0;frame<300&&_playerDamage.reaction>=0;++frame)updateGameplayStep(33);
  if(_playerDamage.reaction>=0||!actor->call(attack,parent,reply))return fail("Recovered player or repeated source child command refused");
  for(uint frame=0;frame<150&&_nativePlayer.receivedDirect<2;++frame){
   const auto&m=actor->child(0)->motion();
   if(m.published&&m.animationMap[14]!=255){const auto point=m.published->worldJoints[m.animationMap[14]].getPosition();float y;
    if(floorHeight(_collisionMesh,point.x(),point.z(),point.y(),1000,1000,y)){Math::Vector3d feet(point.x(),y,point.z());moveInRoom(_collisionMesh,feet,Math::Vector3d());_playerPosition=feet;}}
   updateGameplayStep(33);
  }
  if(_nativePlayer.receivedDirect!=2||_progress.health!=maximum-400)return fail("Source hit-gate release prevented a second natural child attack after recovery");
  if(!setup(maximum))return fail("Stale source packet checkpoint failed");actor=_lisaNative[0];
  if(!actor->queuePlayerHit(_playerPosition,1))return fail("Actual stale packet publication refused");
  const auto oldPlayer=_nativePlayer.life.handle;const uint pending=actor->_playerMessages.size();
  if(!bindNativePlayer()||_nativeActorLives.resolve4EC610(oldPlayer).life)return fail("Current player reconstruction retained its old source identity");
  if(actor->_playerMessages.size()!=pending)return fail("Rebinding player destroyed a different actor's message list");const auto random=_campaignRandom;
  if(!drainLisaPlayerHits()||_progress.health!=maximum||memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("A stale target packet damaged the new current player or consumed damage RNG");
  if(!setup(100)||!_lisaNative[0]->queuePlayerHit(_playerPosition,1)||!drainLisaPlayerHits()||_progress.health||_playerDamage.reaction!=6)return fail("Lethal Lisa damage failed to enter the real player death controller");
  for(uint frame=0;frame<300&&!_gameOver.active;++frame)updateGameplayFrame(33);
  if(!_gameOver.active||_cabinNative->encounterReady()||_progress.campaign.get(1,45))return fail("Lethal Lisa packet missed game over or fabricated complete encounter state");
  //Two actual sender owners must share the player's signed source HP,
  //rather than re-importing canonical0 between their separate post lists.
  if(!setup(100)||!createLisaModel(1,Math::Vector3d(307,0,-382),0,0,0x11))return fail("Two-sender HP checkpoint failed");
  for(uint i=0;i<2;++i){auto&sender=*_lisaNative[i];PlayerDirectDamagePacket packet;packet.amount=i?50:200;packet.targetLow=_nativePlayer.life.handle.low;packet.targetHigh=_nativePlayer.life.handle.high;packet.attackerLow=sender.life().handle.low;packet.attackerHigh=sender.life().handle.high;if(!sender.queueDirectDamage(packet,_campaignRandom))return false;}
  if(!updateLisaModels(33)||_progress.health||_nativePlayer.ingress.health!=-150||_nativePlayer.receivedDirect!=2||lisaMessagesPending())return fail("Separate sender posts lost the actual player's negative source HP");
  //Source475900/475D50 fixture matrix on the ACTUAL retained main/player.
  //Queue publication is direct here; producer RNG was verified separately.
  for(uint count:{0U,1U,3U})for(uint stale=0;stale<2;++stale)for(uint removed=0;removed<2;++removed){
   if(!setup(maximum))return fail("Sender queue source-comparison checkpoint failed");actor=_lisaNative[0];
   const auto clock=actor->motion().clockSteps;const auto random=_campaignRandom;
   for(uint i=0;i<count;++i){PlayerDirectDamagePacket packet;packet.amount=int32(10*(i+1));packet.targetLow=_nativePlayer.life.handle.low;packet.targetHigh=_nativePlayer.life.handle.high;packet.attackerLow=actor->life().handle.low;packet.attackerHigh=actor->life().handle.high;
    if(!actor->queueDirectDamage(packet,_campaignRandom))return fail("Actual sender packet append failed");}
   if(actor->_playerMessages.size()!=count||_progress.health!=maximum)return fail("Publication changed HP or stored messages on another owner");
   if(stale&&!bindNativePlayer())return false;if(removed&&!actor->retire())return false;
   if(actor->_playerMessages.size()!=count)return fail("Player bind or sender removal destroyed the retained queue");
   if(!drainLisaPlayerHits()||actor->_playerMessages.size()||actor->_playerMessages.begin()!=nullptr||actor->motion().clockSteps!=clock)return fail("475D50 failed to release its owner's list or clocked a model");
   CampaignRandom expected=random;if(!stale)for(uint i=0;i<count;++i)expected.next();
   const uint hp=maximum-(stale?0:5*count*(count+1));
   if(_progress.health!=hp||_nativePlayer.receivedDirect!=(stale?0:count)||memcmp(expected.words,_campaignRandom.words,sizeof(expected.words)))return fail("Current/stale receiver or removed sender changed source HP/RNG behavior");
   debug("HD Lisa sender fixture: character%u count%u stale%u removed%u initial%u hp%u pending%u rng%u",character,count,stale,removed,maximum,_progress.health,uint(actor->_playerMessages.size()),stale?0:count);
  }
  debug("HD Lisa attacks: character%u actual source player identity, sender1464 model/post queues/shared gate, retained removal/destroyed owner distinction, natural child4 bone contact, HP/pain/recovery, pause, stale target and lethal game over PASS; explicit attack checkpoint/controlled on-floor stances",character);
 }
 debug("HD Lisa attacks: PASS both actual player profiles; ordinary full Cabin AI/encounter and EFL hit presentation remain incomplete");return true;
}
} }
