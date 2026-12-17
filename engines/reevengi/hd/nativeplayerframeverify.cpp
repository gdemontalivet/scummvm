/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "playerscript.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyNativePlayerFrame(){
 const auto fail=[&](const char*m){warning("HD native player frame detail: %s",_status.c_str());_status=m;return false;};
 Common::ScopedPtr<Common::SeekableWriteStream> raw;
 if(ConfMan.hasKey("hd_transition_capture")){
  raw.reset(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("native-player-yaw.bin")).createWriteStream());
  if(!raw)return fail("Native queued-yaw comparison output could not open");raw->write("PYAW",4);raw->writeUint32LE(1);raw->writeUint32LE(0);
 }
 uint records=0;
 const auto word=[](float value){uint32 bits;memcpy(&bits,&value,4);return bits;};
 for(uint ch=0;ch<2;++ch)for(uint weapon:{2U,3U,6U}){
  if(ch)_progress.startJill();else _progress.startChris();const uint item=ch&&weapon==2?1:weapon;
  if(!_progress.inventory.count(item)&&!_progress.inventory.add(item))return false;if(!_progress.equipWeapon(item))return false;
  _paused=_focusPaused=_gameMenuOpen=false;_nativeControl=GameControlWords();
  if(!loadRoom(1,6))return fail("Native common-frame fixture could not load its actual hall/player");
  _automaticCamera=false;memset(_keys,0,sizeof(_keys));updateGameplayStep(33);
  if(!_nativePlayer.controllerKnown||!_nativePlayer.normalPhysical)return fail("Actual normal frame did not publish its controller/world");
  const auto bag=_progress.inventory;const auto flags=_progress.campaign;const auto random=_campaignRandom;const uint hp=_progress.health;
  const auto exercise=[&](uint32 extras,float delta){
   auto&p=_nativePlayer;p.deferredFlags153C=extras;p.deferredYaw1C48=5.25f;
   const auto rotation=_playerScript?_playerScript->motion.actor.rotation:p.normalRotation;
   const auto normal=p.normalPhysical;const auto direct=_playerScript?_playerScript->motion.currentWorldCache:Common::SharedPtr<CabinParentPoseFrame>();
   const auto position=_playerPosition,home=p.home10C0;const float yaw=_playerYaw,frame=_motionFrame;
   const auto revision=p.normalWorldRevision;const uint32 dirty=p.bodyFlags1440;
   const auto pose=_pose;const auto joints=_playerBonePose;
   if(!requestNativePlayerPushYaw(.03125f)||!requestNativePlayerPushYaw(delta)||p.deferredYaw1C48!=delta||p.deferredFlags153C!=(extras|2))return false;
   const auto requested=_playerScript?_playerScript->motion.actor.rotation:p.normalRotation;
   if(memcmp(requested.getData(),rotation.getData(),16)||_playerYaw!=yaw||p.normalPhysical.get()!=normal.get()||_motionFrame!=frame||_pose!=pose)return false;
   if(!applyNativePlayerPushYaw())return false;
   const auto after=_playerScript?_playerScript->motion.actor.rotation:p.normalRotation;
   if(p.deferredFlags153C!=extras||word(p.deferredYaw1C48)||p.normalPhysical.get()!=normal.get()||p.normalWorldRevision!=revision||_playerPosition!=position||p.home10C0!=home||p.bodyFlags1440!=dirty||_motionFrame!=frame||_pose!=pose||_playerBonePose!=joints)return false;
   if(_playerScript&&(direct.get()!=_playerScript->motion.currentWorldCache.get()||_playerScript->motion.clockSteps))return false;
   if(raw){raw->writeUint32LE(extras);raw->writeUint32LE(word(delta));for(uint i=0;i<4;++i)raw->writeUint32LE(word(rotation.getData()[i]));raw->writeUint32LE(p.deferredFlags153C);raw->writeUint32LE(word(p.deferredYaw1C48));for(uint i=0;i<4;++i)raw->writeUint32LE(word(after.getData()[i]));}
   ++records;return true;
  };
  const float pi=3.1415927410125732f;
  for(float yaw:{0.f,.3f,-.8f,pi,-pi,pi*.5f,-pi*.5f,3.14f})for(float delta:{0.f,.10471975803375244f,-.10471975803375244f,.2f,-.2f})for(uint32 extras:{0U,8U,0x100U,0x80000000U}){
   _playerYaw=yaw;if(!updatePose()||!exercise(extras,delta))return fail("Normal source yaw request/application changed a physical publication or clock");
  }
  auto&p=_nativePlayer;
  for(uint32 unsupported:{1U,4U,5U,7U,0x80000005U}){
   p.deferredFlags153C=unsupported;p.deferredYaw1C48=.1f;const auto rotation=p.normalRotation;const auto physical=p.normalPhysical;
   if(applyNativePlayerPushYaw()||p.deferredFlags153C!=unsupported||p.deferredYaw1C48!=.1f||memcmp(p.normalRotation.getData(),rotation.getData(),16)||p.normalPhysical.get()!=physical.get())return fail("Unbound queued movement/controller service was acknowledged or erased");
  }
  _status.clear();p.deferredFlags153C=0;p.deferredYaw1C48=0;_playerYaw=.3f;if(!updatePose()||!requestNativePlayerPushYaw(.1f))return false;
  const auto held=p.normalPhysical;const auto heldPose=_pose;const float heldFrame=_motionFrame;
  updateGameplayStep(0);_paused=true;updateGameplayStep(33);_paused=false;_inventoryOpen=true;updateGameplayStep(33);_inventoryOpen=false;_focusPaused=true;updateGameplayStep(33);_focusPaused=false;
  if(!(p.deferredFlags153C&2)||p.deferredYaw1C48!=.1f||p.normalPhysical.get()!=held.get()||_pose!=heldPose||_motionFrame!=heldFrame)return fail("Paused/zero/inventory/focus native step consumed a queued turn or model clock");
  for(uint wordIndex=0;wordIndex<2;++wordIndex){auto&global=wordIndex?_nativeControl.word34:_nativeControl.word30;global|=1;updateGameplayStep(33);global&=~1U;
   if(!(p.deferredFlags153C&2)||p.normalPhysical.get()!=held.get()||_motionFrame!=heldFrame)return fail("Original player bit0 frame gate failed to hold queue and model");
  }
  const auto revision=p.normalWorldRevision;updateGameplayStep(33);
  if(p.deferredFlags153C||word(p.deferredYaw1C48)||p.normalWorldRevision!=revision+1||fabsf(_playerYaw-.4f)>.0001f)return fail("Actual gameplay frame did not apply the previous queued turn once before one model publication");
  updateGameplayStep(33);if(fabsf(_playerYaw-.4f)>.0001f)return fail("Actual common frame applied a consumed turn twice");
  if(!assignPlayerControlledMotion(3,0,0x10,5)||!_playerScript||!exercise(0x100,.1f))return fail("Current direct-player quaternion request changed its physical/root/cache/clock");
  p.deferredFlags153C=0;if(!releasePlayerScript())return false;
  if(_progress.health!=hp||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||memcmp(flags.words,_progress.campaign.words,sizeof(flags.words))||memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("Native frame/queue fixtures changed player resources, campaign or RNG");
  const auto old=p.life.handle;
  if(!requestNativePlayerPushYaw(.1f)||!retireNativePlayer()||requestNativePlayerPushYaw(.2f)||applyNativePlayerPushYaw()||p.deferredYaw1C48!=.1f)return fail("Retired actor accepted or consumed a current-player queue request");
  if(!bindNativePlayer()||p.life.handle.token()==old.token()||p.deferredFlags153C||word(p.deferredYaw1C48)||!p.normalPhysical)return fail("Replacement player retained a retired generation's queued turn/world owner");
  _status.clear();debug("HD native player frame: character%u bank%u actual normal/current-direct quaternion requests, original bit0 and native UI gates, one later model phase, physical B0/cache conservation and generation replacement PASS",ch,weapon);
 }
 if(raw){raw->seek(8);raw->writeUint32LE(records);if(raw->err())return false;}
 debug("HD native player frame: PASS %u actual queued-yaw records for original-code comparison; current Engine player/physical world, not a bookcase/ladder route",records);return true;
}
} }
