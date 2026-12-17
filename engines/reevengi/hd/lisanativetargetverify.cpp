/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "lisanativechild.h"
#include "playerscript.h"
#include "cabinnative.h"
#include "common/debug.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaTargets(){
 const auto fail=[&](const char*s){warning("HD Lisa targets detail: %s; %s",s,_status.c_str());_status=s;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
 _wide=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticMotion=_animate=true;
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();
  const Math::Vector3d feet(-25,0,-609.5f);
  if(!loadRoom(3,0x14,&feet,14,1.39626348f)||!createLisaModel(0,Math::Vector3d(14.3f,0,-561),-1.6231563f,2,0x11)||!createLisaModel(1,Math::Vector3d(307,0,-382),-2.25f,2,0x11))return fail("Native target room/actors did not load");
  auto actor=_lisaNative[0];LisaActorState state;LisaActorReply reply;LisaActorCall player(kLisaPlayer);player.sourceAddress=0x5e2590;
  if(!actor->call(player,state,reply)||!reply.target.actor||reply.target.actor==this||reply.target.actor==actor.get()||reply.target.position!=_playerPosition||reply.target.previousPosition!=_playerPosition||reply.target.health!=int32(_progress.health)||reply.target.main!=1)return fail("Main Lisa current-player target is not an actual source generation/view");
  const auto original=reply.target.actor;const auto identity=_nativePlayer.life.handle;
  LisaActorCall characterRead(kLisaPlayerEquipment);characterRead.sourceAddress=0x4fb600;characterRead.actor=original;
  if(!actor->call(characterRead,state,reply)||reply.a!=character||reply.value!=(character!=0))return fail("Actual current-player1580 constructor field was replaced by equipped gear or a default character");
  if(!_lisaNative[1]->call(player,state,reply)||reply.target.actor!=original)return fail("Two actual Lisa actors did not share the same current player reference");
  LisaActorCall resolve(kLisaResolveTarget);resolve.sourceAddress=0x5e24f0;resolve.actor=original;
  bool moved=false;_keys[0]=true;
  for(uint frame=0;frame<12;++frame){
   const auto before=_playerPosition;updateGameplayStep(33);
   if(!actor->call(resolve,state,reply)||reply.target.actor!=original||reply.target.position!=_playerPosition||reply.target.previousPosition!=before||reply.target.yaw!=_playerYaw)return fail("Live target lost real on-floor player movement/previous frame/yaw");
   moved|=(_playerPosition-before).length()>.001f;
  }
  _keys[0]=false;if(!moved)return fail("Actual target movement proof never moved the player");
  const auto beforePause=reply.target;_inventoryOpen=true;updateGameplayStep(100);_inventoryOpen=false;
  if(!actor->call(resolve,state,reply)||reply.target.position!=beforePause.position||reply.target.previousPosition!=beforePause.previousPosition)return fail("Modal pause changed the source target trajectory");
  LisaActorState parent;parent.attackDamage=200;parent.secondary=original;
  LisaActorCall init(kLisaChildrenInitialize);init.sourceAddress=0x5b59d0;
  if(!actor->call(init,parent,reply))return fail("Secondary-target child initializer refused");
  auto*child=const_cast<LisaNativeChild*>(actor->child(0));CabinChildActorView owner,secondary;owner.identity=actor->life().token();
  if(!child->parentTarget5B39B0(owner,secondary)||!secondary.present||secondary.identity!=identity.token()||secondary.position!=_playerPosition)return fail("Actual child secondary target did not resolve its parent reference");
  const uint health=_progress.health;
  if(!actor->queuePlayerHit(_playerPosition,1)||!drainLisaPlayerHits()||!actor->call(resolve,state,reply)||reply.target.main!=2||!(reply.target.damageFlags&1)||reply.target.damageValue!=_playerDamage.invulnerability||reply.target.health!=int32(health-200))return fail("Main target view lost the real pain/health/contact owners");
  for(uint frame=0;frame<300&&_playerDamage.reaction>=0;++frame)updateGameplayStep(33);
  if(!actor->call(resolve,state,reply)||reply.target.main!=1||reply.target.damageFlags)return fail("Recovered real player remained a busy source target");
  if(!assignPlayerScript(0,0,0x11,0)||!actor->call(resolve,state,reply)||reply.target.main!=_playerScript->fields.primary1430||reply.target.query!=_playerScript->fields.queryFF4)return fail("Main target did not alias the actual current scripted controller");
  if(!releasePlayerScript()||!actor->call(resolve,state,reply)||reply.target.main!=1)return fail("Normal controller handback lost the source target");
  // Cached FC4 may change without reconstructing the actor. Resolve the
  // retained handle through actual4EC610 fallback, keeping the same target.
  const uint32 serial=_nativeActorSerial.counter;bool registered=false;
  if(!_nativeActorLives.unregister4EC260(_nativePlayer.life,_status)||!_nativeActorLives.register4EC3A0(_nativePlayer.life,this,_nativePlayer.life.handle.low,1,registered,_status)||!registered||_nativePlayer.life.handle.high==identity.high||_nativeActorSerial.counter!=serial)return fail("Same-player registry re-registration checkpoint failed");
  if(!actor->call(resolve,state,reply)||reply.target.actor!=original||!actor->call(player,state,reply)||reply.target.actor!=original||!child->parentTarget5B39B0(owner,secondary)||!secondary.present||secondary.identity!=_nativePlayer.life.token())return fail("Cached-slot fallback lost the same actual source player");
  const auto random=_campaignRandom;const auto bag=_progress.inventory;const auto flags=_progress.campaign;const uint hp=_progress.health;
  const uint free=_nativeActorLives.freeCount();bool recycled=false;LisaActorHandle previous=original;
  if(!retireNativePlayer()||!actor->call(player,state,reply)||reply.target.actor||!actor->call(resolve,state,reply)||reply.target.actor||!child->parentTarget5B39B0(owner,secondary)||secondary.present)return fail("Known absent current player did not clear main and child target views");
  if(actor->call(characterRead,state,reply))return fail("Character getter dereferenced a retired player generation");
  // Explicit same-room source-player reconstruction checkpoints. No save
  // mutation, naturally selected main AI decision or complete fight claimed.
  for(uint generation=0;generation<64;++generation){
   if(!bindNativePlayer())return fail("Source player reconstruction refused");
   recycled|=(_nativePlayer.life.handle.high>>16)==(identity.high>>16);resolve.actor=previous;
   if(!actor->call(resolve,state,reply)||reply.target.actor||_nativeActorLives.resolve4EC610(identity).life)return fail("A retired source target became the reconstructed player");
   if(!child->parentTarget5B39B0(owner,secondary)||secondary.present)return fail("Child secondary target followed a stale parent reference into a new player");
   if(!actor->call(player,state,reply)||!reply.target.actor||reply.target.actor==previous||reply.target.previousPosition!=_playerPosition||_nativeActorLives.freeCount()!=free)return fail("New source player reference reused a retained generation or registry slot owner");
   previous=reply.target.actor;
  }
  if(!recycled||memcmp(random.words,_campaignRandom.words,sizeof(random.words))||_progress.health!=hp||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||memcmp(flags.words,_progress.campaign.words,sizeof(flags.words)))return fail("Target reconstruction failed source-slot recycling or changed gameplay state");
  resolve.actor=original;if(!actor->call(resolve,state,reply)||reply.target.actor)return fail("First retired target became live after source slot recycling");
  // Unknown pointers are rejected without dereferencing or treating them as
  // the current Engine player. A known-null handle is valid target absence.
  reply.target.actor=previous;resolve.actor=this;
  if(actor->call(resolve,state,reply)||reply.target.actor!=previous)return fail("Host address was accepted or refusal changed the caller target");
  resolve.actor=nullptr;if(!actor->call(resolve,state,reply)||reply.target.actor)return fail("Known absent source target did not resolve as absent");
  parent.secondary=previous;LisaActorCall idle(kLisaChildCommand);idle.sourceAddress=0x5b5bc0;
  if(!actor->call(idle,parent,reply)||!child->parentTarget5B39B0(owner,secondary)||!secondary.present||secondary.identity!=_nativePlayer.life.token())return fail("Child could not receive the newly selected real player target");
  if(_cabinNative->encounterReady()||_progress.campaign.get(1,45))return fail("Target services fabricated full Cabin encounter readiness/completion");
  const auto departed=_nativePlayer.life.handle;const RoomDoor outside=_doors[0];
  if(!loadRoom(outside.stage,outside.room,&outside.destination,outside.cut,outside.yaw)||!_nativePlayerReferences.empty()||_nativeActorLives.resolve4EC610(departed).life||_nativePlayer.previousPosition!=_playerPosition)return fail("Actual room handoff retained old player references/trajectory");
  resolve.actor=previous;reply.target.actor=nullptr;
  if(actor->call(resolve,state,reply)||reply.target.actor)return fail("Retired Lisa host resolved a borrowed target after room departure");
  debug("HD Lisa targets: character%u shared player reference, on-floor current/previous movement, pause, pain/recovery/script, child secondary,64 reconstructions/slot recycling and stale/unknown/null targets PASS",character);
 }
 _status.clear();debug("HD Lisa targets: PASS both current player profiles; complete main AI/route/leg/chain and ordinary Cabin encounter remain incomplete");return true;
}
} }
