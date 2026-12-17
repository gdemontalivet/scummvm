/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "lisanativechild.h"
#include "cabinnative.h"
#include "common/debug.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaLink(){
 const auto fail=[&](const char*s){warning("HD Lisa link: %s; %s",s,_status.c_str());_status=s;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=false;
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();const Math::Vector3d feet(-25,0,-609.5f),position(14.3f,0,-561);
  if(!loadRoom(3,0x14,&feet,14,0)||!createLisaModel(0,position,0,0,0x11)||!createLisaModel(1,position+Math::Vector3d(30,0,0),0,0,0x11))return fail("Actual main/player resources failed");
  auto actor=_lisaNative[0],receiver=_lisaNative[1];if(!actor->createChildModels(1,0,1))return fail("Actual five child constructors failed");
  auto&s=actor->_captureFields;auto&player=_nativePlayer.captureFields;
  if(s.link.state!=0xffffffffU||s.link.profile!=0xffffffffU||s.phase44Known||s.link.flags5C||s.parameter48||player.link.profile!=0xffffffffU||player.phase44Known)return fail("Native source constructor defaults were invented");
  for(auto&child:actor->_children)if(!child||child->_captureFields.phase44Known||child->_captureFields.link.profile!=0xffffffffU)return fail("Child source component was not constructed");
  const auto before=_progress;const auto serial=_nativeActorSerial.counter;const auto clock=actor->motion().clockSteps;const auto random=_campaignRandom;
  const auto identity=[](const CabinNativeLife&life){BeeCaptureIdentity id;id.low=life.handle.low;id.high=life.handle.high;return id;};
  s.link.captured=identity(_nativePlayer.life);s.link.capturer=identity(actor->_life);s.link.flags5C=0xa;
  if(actor->publishCaptureLink()||s.link.flags5C!=0xa||player.link.flags5C)return fail("Reached unknown phase44 was read or earlier bits partially transferred");_status.clear();
  //Controlled actual component checkpoint; this does not claim native capture acceptance.
  s.phase44Known=true;s.link.phase44=77;s.link.flags5C=0x3fb;
  requestActorCaptureParameter4E52B0(s,9);requestActorCaptureStatus4E52C0(s,3,true);requestActorCaptureStatus4E52C0(s,4,false);
  if(!actor->publishCaptureLink()||s.link.flags5C!=1||player.link.flags5C!=0xfe800||player.link.phase44!=77||!player.phase44Known||player.parameter48!=9||player.statusOn4C!=3||player.statusOff50!=4||s.statusOn4C||s.statusOff50||actor->motion().clockSteps!=clock||memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("Actual main/player notification fields or clock/RNG conservation failed");
  player.parameter48=100;if(!actor->publishCaptureLink()||player.parameter48!=100)return fail("Consumed parameter notification was duplicated");
  s.link.captured=identity(actor->_life);s.link.flags5C=0x39;s.parameter48=52;s.statusOn4C=5;s.statusOff50=10;
  if(!actor->publishCaptureLink()||s.link.flags5C!=0xe001||s.parameter48!=52||s.statusOn4C||s.statusOff50)return fail("Self link used duplicate sender/receiver status storage");
  for(uint i=0;i<5;++i){
   auto&child=*actor->_children[i];auto&fields=child._captureFields;fields.link.captured=identity(_nativePlayer.life);fields.link.capturer=identity(actor->_life);fields.link.flags5C=2;
   requestActorCaptureParameter4E52B0(fields,20+i);requestActorCaptureStatus4E52C0(fields,1U<<i,true);player.link.flags5C=0;
   const auto mainClock=actor->motion().clockSteps,childClock=child.motion().clockSteps;
   _focusPaused=true;updateLisaModels(100);_focusPaused=false;_inventoryOpen=true;updateLisaModels(100);_inventoryOpen=false;
   if(fields.link.flags5C!=0x32||actor->motion().clockSteps!=mainClock||child.motion().clockSteps!=childClock||player.link.flags5C)return fail("Pause consumed a real child's pending notification or advanced its model");
   if(!updateLisaModels(33)||fields.link.flags5C||player.link.flags5C!=0xc800||player.parameter48!=20+i||player.statusOn4C!=(1U<<i)||player.statusOff50||actor->motion().clockSteps!=mainClock+1||child.motion().clockSteps!=childClock+1)return fail("Actual model phase did not publish each child's same component fields once");
  }
  //The current player's actual same fields can publish too; no second player object.
  player.link.captured=identity(actor->_life);player.link.capturer=identity(_nativePlayer.life);player.link.flags5C=0x10;requestActorCaptureParameter4E52B0(player,63);
  const auto publishClock=actor->motion().clockSteps;
  if(!publishNativeCapture(player,_nativePlayer.life)||player.link.flags5C||s.parameter48!=63||actor->motion().clockSteps!=publishClock)return fail("Current player emitter did not resolve its actual component");
  //Post component is independent of the source logic query20 gate.
  LisaActorState state;state.query=actor->_life.query;LisaActorReply reply;LisaActorCall query(kLisaSetQuery);query.a=0x20;query.b=0;
  s.link.captured=identity(_nativePlayer.life);s.link.flags5C=0x10;requestActorCaptureParameter4E52B0(s,64);
  if(!actor->call(query,state,reply)||!updateLisaModels(33)||s.link.flags5C||player.parameter48!=64||actor->motion().clockSteps!=publishClock+1)return fail("Query20-disabled model withheld the shared post component");
  query.b=1;if(!actor->call(query,state,reply))return false;
  //Actual current receiver, then its real registry retirement: no synthetic actor lookup.
  auto&d=receiver->_captureFields;s.link.captured=identity(receiver->_life);s.link.capturer=identity(receiver->_life);s.link.flags5C=0x410;requestActorCaptureParameter4E52B0(s,71);d.link.flags5C=1;
  if(!actor->publishCaptureLink()||s.link.flags5C!=0x400||d.parameter48!=71)return fail("Active current capturer did not retain latch400");
  d.link.flags5C&=~1U;if(!actor->publishCaptureLink()||(s.link.flags5C&0x400))return fail("Released live capturer did not clear latch400");
  if(!receiver->retire())return fail("Actual receiver retirement failed");s.link.flags5C=0x410;s.parameter48=99;
  if(!actor->publishCaptureLink()||s.link.flags5C!=0x410||d.parameter48!=71)return fail("Stale captured/capturer generation consumed or wrote notification payload");
  if(_progress.health!=before.health||_progress.equippedWeapon!=before.equippedWeapon||memcmp(before.inventory.slots,_progress.inventory.slots,sizeof(before.inventory.slots))||memcmp(before.campaign.words,_progress.campaign.words,sizeof(before.campaign.words))||_nativeActorSerial.counter!=serial||_cabinNative->encounterReady())return fail("Component publication changed gameplay authority, allocated another actor or enabled incomplete encounter");
  if(!actor->retire()||actor->publishCaptureLink())return fail("Retired sender retained component publication authority");
  debug("HD Lisa link: character%u actual main/five children/player fields, alias-safe payload, pause/model phase, current/stale generation and retirement PASS",character);
 }
 debug("HD Lisa link: PASS actual shared4E52E0 component only; full post dispatcher, capture acceptance/player control and encounter remain incomplete");return true;
}
} }
