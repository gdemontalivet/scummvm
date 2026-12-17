/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisanativelegs.h"
#include "engine.h"
#include "lisanative.h"
#include "lisanativechain.h"
#include "lisanativechild.h"
#include "cabinnative.h"
#include "common/debug.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaPost(){
 const auto fail=[&](const char*s){warning("HD Lisa post: %s; %s",s,_status.c_str());_status=s;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=false;
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();const Math::Vector3d feet(-25,0,-609.5f),position(14.3f,0,-561);
  if(!loadRoom(3,0x14,&feet,14,0)||!createLisaModel(0,position,0,0,0x11)||!createLisaModel(1,position+Math::Vector3d(30,0,0),0,0,0x11))return fail("Actual main/body resources failed");
  auto source=_lisaNative[0],target=_lisaNative[1];
  LisaActorState chainState;LisaActorReply chainReply;LisaActorCall chainInit(kLisaChainInitialize);chainInit.sourceAddress=0x694390;chainInit.a=22;
  if(!source->createChildModels(1,0,1)||!source->call(chainInit,chainState,chainReply))return fail("Actual retained post tree lacks its chain or five children");
  auto*chain=source->_chain.get();const auto chainIdentity=chain->life().handle;
  // Actual setting1/variant0/common1 children wait in action2. Each has
  // one initial scale retarget (one RNG draw), then a15..29-unit duration;
  //these four .99-unit model frames cannot reach another retarget or idle.
  if(!(source->_life.query&0x20)||source->_childParentControl.commonFlags!=1)return false;
  for(const auto&child:source->_children){const auto&c=child->control();if(c.primary!=1||c.action!=2||c.flags1448||c.scaleDuration||c.scaleElapsed||!(c.scaleFlags&1))return fail("Unexpected child RNG profile in retained-post tree");}
  auto&list=source->_otherActorDeltas;const auto before=_progress;const auto random=_campaignRandom;const auto serial=_nativeActorSerial.counter;
  if(list.count2C0||source->_life.deferredRemoveFE4||target->_life.deferredRemoveFE4)return fail("Actual source constructor fields were not zero");
  // Both source globals suppress the WHOLE post, including removal with
  //a noninvalid effect and a reached1574 that would otherwise refuse.
  const auto globals=_nativeControl;
  for(uint which=0;which<2;++which){
   auto&word=which?_nativeControl.word34:_nativeControl.word30;word|=2;
   source->_life.deferredRemoveFE4=1;source->_removal.effects1610[0].low=1;source->_removal.controller1574=source.get();list.count2C0=1;
   LisaActorState postState;LisaActorReply postReply;LisaActorCall post(kLisaBodyPublish);post.sourceAddress=0x5e2d70;
   if(!source->call(post,postState,postReply)||!source->bound()||list.count2C0!=1||source->_life.deferredRemoveFE4!=1||_progress.health!=before.health||memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("Source global30/34 gate reached actor work or lost its real native owner");
   _nativeControl=globals;source->_life.deferredRemoveFE4=0;source->_removal.effects1610[0]=SourceEffectHandle();source->_removal.controller1574=nullptr;list.count2C0=0;
  }
  LisaActorState directState;LisaActorReply directReply;LisaActorCall direct(kLisaBodyPublish);direct.sourceAddress=0x5e2d70;
  target->_removal.controller1574=target.get();
  if(target->call(direct,directState,directReply)||!target->bound())return fail("Reached nonnull1574 post owner was fabricated absent");
  target->_removal.controller1574=nullptr;_status.clear();direct.sourceAddress=0;
  if(target->call(direct,directState,directReply))return fail("Wrong source address acquired native body-post authority");_status.clear();
  direct.sourceAddress=0x5e2d70;if(!target->call(direct,directState,directReply))return fail("Live concrete body-post operation refused its real owner");
  const auto stage=[&](const Math::Vector3d&delta){list.count2C0=2;list.entries[0].target=target->_life.handle;list.entries[0].delta=delta;list.entries[0].deltaW=17;list.entries[1].target=target->_life.handle;list.entries[1].delta=Math::Vector3d(.25f,0,0);};
  stage(Math::Vector3d(.75f,0,0));const auto point=target->position();const auto clock=target->motion().clockSteps;const auto pose=target->motion().published;
  _focusPaused=true;updateLisaModels(100);_focusPaused=false;_inventoryOpen=true;updateLisaModels(100);_inventoryOpen=false;
  if(list.count2C0!=2||target->motion().clockSteps!=clock||target->position()!=point||target->pendingDisplacement10D0()!=Math::Vector3d())return fail("Paused model consumed the sender's body-delta list");
  if(!publishNativeDeltaList(list)||list.count2C0||list.entries[0].deltaW||target->pendingDisplacement10D0()!=Math::Vector3d(1,0,0)||target->position()!=point||target->motion().published!=pose||target->motion().clockSteps!=clock)return fail("Actual4EC610/46FF10 moved a model instead of accumulating its real10D0");
  if(!target->advance(33)||target->pendingDisplacement10D0()!=Math::Vector3d()||fabsf(target->position().x()-point.x()-1-target->motion().rootResult.displacement.x())>.001f)return fail("Next actual receiver root pass did not consume its pending correction");
  stage(Math::Vector3d(.75f,0,0));const auto current=target->position();const auto currentClock=target->motion().clockSteps;
  if(!updateLisaModels(33)||list.count2C0||target->pendingDisplacement10D0()!=Math::Vector3d(1,0,0)||fabsf(target->position().x()-current.x()-target->motion().rootResult.displacement.x())>.001f||target->motion().clockSteps!=currentClock+1)return fail("Same frame applied post correction before receiver's model/root pass");
  if(!updateLisaModels(33)||target->pendingDisplacement10D0()!=Math::Vector3d()||target->motion().clockSteps!=currentClock+2)return fail("Later root pass lost or duplicated the source post correction");
  //Live player is a valid lookup, but its distinct cache/root owner is not
  //yet bound here. Do not manufacture a second player/movement bridge.
  list.count2C0=1;list.entries[0].target=_nativePlayer.life.handle;list.entries[0].delta=Math::Vector3d(1,0,0);
  if(publishNativeDeltaList(list)||list.count2C0!=1||list.entries[0].target.low!=_nativePlayer.life.handle.low)return fail("Unbound live target was treated as absent or consumed");_status.clear();
  //Noninvalid effects require the actual missing manager BEFORE controller
  //removal. Known constructor-invalid handles need no fabricated manager.
  stage(Math::Vector3d(.75f,0,0));source->_life.deferredRemoveFE4=1;source->_removal.effects1610[0].low=1;const auto held=target->pendingDisplacement10D0();const auto heldClock=target->motion().clockSteps;
  if(updateLisaModels(33)||target->motion().clockSteps!=heldClock||list.count2C0!=2||target->pendingDisplacement10D0()!=held||!source->bound()||source->_life.deferredRemoveFE4!=1)return fail("Missing effect owner was fabricated absent during removal");source->_removal.effects1610[0]=SourceEffectHandle();_status.clear();
  //The real retained source must finish delta, messages, capture and1570
  //post AFTER its own identity was unregistered by source virtual3C.
  PlayerDirectDamagePacket packet;packet.amount=7;packet.targetLow=_nativePlayer.life.handle.low;packet.targetHigh=_nativePlayer.life.handle.high;packet.attackerLow=source->_life.handle.low;packet.attackerHigh=source->_life.handle.high;
  if(!source->queueDirectDamage(packet,_campaignRandom))return false;source->_captureFields.link.captured.low=_nativePlayer.life.handle.low;source->_captureFields.link.captured.high=_nativePlayer.life.handle.high;requestActorCaptureParameter4E52B0(source->_captureFields,37);
  const auto removedClock=source->motion().clockSteps;const auto removedId=source->_life.handle;
  if(!updateLisaModels(33)||list.count2C0||target->pendingDisplacement10D0()!=Math::Vector3d(1,0,0)||source->bound()||_nativeActorLives.resolve4EC610(removedId).life||source->_life.stateLow3()!=3||!source->_life.present||source->_life.deferredRemoveFE4!=1||!source->_playerMessages.empty()||_nativePlayer.captureFields.parameter48!=37||source->_captureFields.link.flags5C&0x10||_progress.health!=before.health-7||source->motion().clockSteps!=removedClock+1||!source->_legs||source->_legs->controllerLife().parent1CD0||!source->_legs->postVirtual28())return fail("Source removal lost its retained SAME-post sequence");
  if(chain->bound()||_nativeActorLives.resolve4EC610(chainIdentity).life||!chain->_unitPresent||chain->_unit.groups[0].active18||source->_removedChildren.size()!=5)return fail("FE4 removal did not detach the real chain/unit and five children before retained post completion");
  const auto removedChainSteps=chain->steps();
  if(source->advance(33)||chain->advance(.033f)||chain->steps()!=removedChainSteps)return fail("Retained post tree resumed removed chain clocks");
  if(source->publishCaptureLink())return fail("Outside-post retired sender acquired publication authority");
  stage(Math::Vector3d(.75f,0,0));const auto dead=target->_life.handle;const auto pending=target->pendingDisplacement10D0();if(!target->retire()||_nativeActorLives.resolve4EC610(dead).life||!publishNativeDeltaList(list)||list.count2C0||target->pendingDisplacement10D0()!=pending)return fail("Stale target was written or retained as a live queued recipient");
  CampaignRandom after=random;for(uint draw=0;draw<6;++draw)after.next();if(memcmp(after.words,_campaignRandom.words,sizeof(after.words)))return fail("Five initial child retarget draws plus one retained message damage draw changed");
  if(_progress.health!=before.health-7||memcmp(before.inventory.slots,_progress.inventory.slots,sizeof(before.inventory.slots))||memcmp(before.campaign.words,_progress.campaign.words,sizeof(before.campaign.words))||_nativeActorSerial.counter!=serial||_cabinNative->encounterReady())return fail("Body post altered HP/bag/story/RNG/serial or enabled incomplete encounter");
  debug("HD Lisa post: character%u actual sender list/current receiver10D0, pause, next-root consumption, unsupported/stale identity, global30/34 gate, effect-owner refusal and retained actual removal/post PASS",character);
 }
 debug("HD Lisa post: PASS actual5E2D70 global gate and retained actual body-post leaves; full resource teardown/outer dispatcher and encounter remain incomplete");return true;
}
} }
