/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "playerscript.h"
#include "common/debug.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaPlayerClass(){
 const auto fail=[&](const char*s){warning("HD Lisa player class: %s; %s",s,_status.c_str());_status=s;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=false;
 for(uint character=0;character<2;++character)for(uint weapon:{2U,3U,6U}){
  if(character)_progress.startJill();else _progress.startChris();const uint item=weapon==2&&character?1:weapon;
  if(!_progress.inventory.count(item)&&!_progress.inventory.add(item))return false;if(!_progress.equipWeapon(item))return false;
  if(weapon!=2)for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==item)_progress.inventory.slots[i].ammunition=weapon==3?15:6;
  const Math::Vector3d feet(-25,0,-609.5f),position(14.3f,0,-561);
  if(!loadRoom(3,0x14,&feet,14,0)||!createLisaModel(0,position,0,0,0x11))return fail("Actual player/main resources failed");
  auto actor=_lisaNative[0];LisaActorState state;state.setting=1;state.commonFlags=1;LisaActorCall request(kLisaPlayerAction);request.sourceAddress=0x69d990;LisaActorReply result;
  if(actor->call(request,state,result))return fail("Unpublished current controller was invented at player bind");
  const auto check=[&](uint expected){
   const auto random=_campaignRandom;const auto before=_progress;const auto clock=actor->motion().clockSteps;const auto serial=_nativeActorSerial.counter;const auto pose=_pose;const auto feetNow=_playerPosition;
   for(uint repeat=0;repeat<10;++repeat)if(!actor->call(request,state,result)||result.a!=expected)return false;
   return actor->motion().clockSteps==clock&&_nativeActorSerial.counter==serial&&_pose==pose&&_playerPosition==feetNow&&_progress.health==before.health&&_progress.equippedWeapon==before.equippedWeapon&&!memcmp(before.inventory.slots,_progress.inventory.slots,sizeof(before.inventory.slots))&&!memcmp(before.campaign.words,_progress.campaign.words,sizeof(before.campaign.words))&&!memcmp(random.words,_campaignRandom.words,sizeof(random.words));
  };
  LisaActorCall player(kLisaPlayer);LisaActorReply view;if(!actor->call(player,state,view)||!view.target.actor)return false;request.actor=view.target.actor;
  updatePlayerControl(34);if(!check(0))return fail("Idle controller publication/getter failed");
  const uint originalItem=_progress.equippedWeapon;_progress.equippedWeapon=0;if(!check(0))return fail("Getter classified from gear instead of the cached field");_progress.equippedWeapon=originalItem;
  _keys[0]=true;updatePlayerControl(34);if(!check(1))return fail("Walking publication failed");
  _running=true;updatePlayerControl(34);if(!check(2))return fail("Running publication failed");
  _keys[0]=false;_keys[1]=true;updatePlayerControl(34);if(!check(3))return fail("Backward controller publication failed");
  _keys[1]=false;_running=false;updatePlayerControl(34);if(!check(0))return false;
  _knifeInput.ready=true;updatePlayerControl(34);if(!check(4))return fail("Actual weapon draw classification failed");
  for(uint i=0;i<90;++i){updatePlayerControl(34);if(weapon==2?_knife.phase==KnifeState::kReady:_handgun.phase==HandgunState::kReady)break;}
  if(!check(4))return fail("Actual weapon ready classification failed");
  _knifeInput.attack=true;updatePlayerControl(34);
  if(!check(weapon==2?5:6))return fail("Actual native swing entry/fire initialization classification failed");
  _knifeInput.attack=false;updatePlayerControl(34);if(!check(6))return fail("Initialized weapon action classification failed");
  const auto pausedPose=_pose;const auto pausedFeet=_playerPosition;const float pausedKnife=_knife.frame,pausedGun=_handgun.frame;const auto published=_nativePlayer.playerState1A40;_inventoryOpen=true;updatePlayerControl(100);_inventoryOpen=false;_focusPaused=true;updatePlayerControl(100);_focusPaused=false;_paused=true;updatePlayerControl(100);_paused=false;_mapOpen=true;updatePlayerControl(100);_mapOpen=false;if(!check(published)||_pose!=pausedPose||_playerPosition!=pausedFeet||_knife.frame!=pausedKnife||_handgun.frame!=pausedGun)return fail("Paused controller changed actual pose/clock or cached classification");
  _knifeInput=KnifeInput();for(uint i=0;i<150;++i){updatePlayerControl(34);if(_knife.phase==KnifeState::kLowered&&_handgun.phase==HandgunState::kLowered)break;}
  if(!check(0))return fail("Released weapon did not publish locomotion state");
  if(weapon!=2){
   if(!_progress.inventory.add(weapon==3?17:18,2,255))return false;
   _knifeInput.ready=true;for(uint i=0;i<90&&_handgun.phase!=HandgunState::kReady;++i)updatePlayerControl(34);
   _handgunReload=true;updatePlayerControl(34);_handgunReload=false;
   if(_handgun.phase!=HandgunState::kReload||!check(4))return fail("Reload was misclassified as source pushing class11");
   _knifeInput=KnifeInput();for(uint i=0;i<180&&_handgun.phase!=HandgunState::kLowered;++i)updatePlayerControl(34);if(!check(0))return false;
  }
  if(!assignPlayerScript(0x51,0,0x10,0))return fail("Actual script handoff failed");
  const auto scriptClock=_playerScript->motion.clockSteps;updatePlayerControl(34);if(!check(13)||_playerScript->motion.clockSteps!=scriptClock+1)return fail("Script state/current single model owner was not published");
  if(!placePlayerScript(feet,Math::Vector3d())||!releasePlayerScript())return false;updatePlayerControl(34);if(!check(0))return fail("Real script handback classification failed");
  if(!actor->queuePlayerHit(_playerPosition+Math::Vector3d(100,0,0),0)||!drainLisaPlayerHits())return fail("Actual pain ingress failed");
  if(!check(0))return fail("Getter recomputed controller state before its publisher");updatePlayerControl(34);if(!check(8))return fail("Actual pain controller did not publish class8");
  for(uint i=0;i<200&&_playerDamage.reaction>=0;++i)updatePlayerControl(34);if(!check(0))return fail("Pain completion did not publish live normal controller");
  if(!retireNativePlayer()||actor->call(request,state,result))return fail("Retired current player classification remained readable");
  debug("HD Lisa player class: character%u bank%u actual gait/weapon/script/pain/cache/pause/lifetime PASS",character,weapon);
 }
 debug("HD Lisa player class: PASS current live cached69D990 owner, actual controller publishers and shared69E3BB classifier; full Lisa dispatcher/body/effects/room still incomplete");return true;
}
} }
