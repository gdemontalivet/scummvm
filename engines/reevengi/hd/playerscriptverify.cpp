/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/playerscript.h"
#include "engines/reevengi/hd/nativeplayerpush.h"
#include "engines/reevengi/hd/sourceeuler-body-extension.h"
#include "common/debug.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyPlayerScript(){
 const auto fail=[&](const char*message){warning("HD player script detail: %s",_status.c_str());_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_focusPaused=false;_gameMenuOpen=false;
 for(uint character=0;character<2;++character)for(uint weapon:{2U,3U,6U}){
  if(character)_progress.startJill();else _progress.startChris();
  const uint item=weapon==2&&character?1:weapon;
  if(!_progress.inventory.count(item)&&!_progress.inventory.add(item))return false;
  if(!_progress.equipWeapon(item))return false;
  const Math::Vector3d start(-90.3f,100,-173.8f);
  if(!loadRoom(3,0x14,&start))return fail("Current player room/model could not load");
  _progress.health=750;const auto inventory=_progress.inventory;const auto flags=_progress.campaign;
  const uint bank=_activeWeaponBank;
  _keys[0]=true;for(uint n=0;n<12;++n)updatePlayer(33);_keys[0]=false;
  // A direct source action captures the ACTUAL normal pose, including a
  // fractional frame and an in-progress native locomotion transition. No
  // old-motion seek/rounding, bind-pose stand-in or second model clock.
  for(uint handoff=0;handoff<2;++handoff){
   _keys[0]=true;_keys[2]=handoff!=0;updatePlayer(handoff?13:17);
   const auto physicalPose=_pose;const auto physicalJoints=_playerBonePose;const auto position=_playerPosition;const float yaw=_playerYaw;
   const uint32 query=_nativePlayer.life.query,primary=_nativePlayer.primary1430,action=_nativePlayer.action1434,phase=_nativePlayer.phase1438,parameter=_nativePlayer.parameter143C;
   if(assignPlayerControlledMotion(0xffff,0,0x10,5)||playerScriptOwned())return fail("Invalid direct action took current player ownership");
   if(!assignPlayerControlledMotion(3,0,0x10,5)||!_playerScript||!_playerScript->directControl)return fail("Direct push-start could not capture the current physical player");
   if(!_keys[0]||_keys[2]!=(handoff!=0)||_pose!=physicalPose||_playerBonePose!=physicalJoints||_playerPosition!=position||fabsf(atan2f(sinf(_playerYaw-yaw),cosf(_playerYaw-yaw)))>.00001f||_playerScript->motion.clockSteps||_motionIndex!=3||_motionFrame!=0){debug("HD direct player handoff: keys%d/%d pose%d joints%d position%d yaw%.9f/%.9f clocks%llu motion%u frame%.9f",_keys[0],_keys[2],_pose==physicalPose,_playerBonePose==physicalJoints,_playerPosition==position,_playerYaw,yaw,(unsigned long long)_playerScript->motion.clockSteps,_motionIndex,_motionFrame);return fail("Direct player handoff changed held input/physical pose/placement or ticked a clock");}
   const auto&fields=_playerScript->fields;
   if(fields.queryFF4!=query||fields.primary1430!=primary||fields.action1434!=action||fields.phase1438!=phase||fields.parameter143C!=parameter||fields.movie1540||_nativePlayer.life.query!=query||_activeWeaponBank!=bank)return fail("Direct player handoff replaced source control/query/weapon ownership");
   auto&runtime=_playerScript->motion;
   const auto capturedLocals=runtime.refresh.bones;
   _paused=true;updatePlayer(100);_paused=false;updatePlayer(0);
   if(runtime.clockSteps||_pose!=physicalPose)return fail("Paused/zero-time direct action advanced the model");
   if(!updatePlayer(33)||runtime.clockSteps!=1)return fail("Direct action did not run exactly one current-player model pass");
   uint captured=0;for(uint b=0;b<runtime.refresh.transitions.size();++b){const auto&t=runtime.refresh.transitions[b];if(t.owner!=0)continue;++captured;
    if(t.position!=capturedLocals[b].position||t.rotation!=capturedLocals[b].rotation||t.scale!=capturedLocals[b].scale)return fail("Push transition captured another pose instead of the actual normal-control locals");
   }
   if(!captured)return fail("Push transition has no captured actual physical joints");
   const auto firstPose=_pose;
   if(!assignPlayerControlledMotion(4,0,0x11,1)||runtime.clockSteps!=1||_pose!=firstPose||!_keys[0])return fail("Direct push-loop assignment ticked/reset input or replaced current pose");
   updatePlayer(33);if(runtime.clockSteps!=2)return fail("Direct loop assignment advanced an extra model clock");
   if(assignPlayerScript(0xffff,0,0x10,0)||!_playerScript->directControl)return fail("Refused script assignment damaged direct player control");
   if(!releasePlayerScript()||playerScriptOwned())return fail("Direct player did not release to normal control");
   _keys[0]=_keys[2]=false;
   if(_progress.health!=750||memcmp(inventory.slots,_progress.inventory.slots,sizeof(inventory.slots))||memcmp(flags.words,_progress.campaign.words,sizeof(flags.words)))return fail("Direct player handoff changed health, inventory or campaign progression");
  }
  const auto before=_playerPosition;const float frameBefore=_motionFrame;
  if(assignPlayerScript(0xffff,0,0x10,0)||playerScriptOwned()||_playerPosition!=before||_motionFrame!=frameBefore)return fail("Unbound source motion changed the current player");
  if(assignPlayerScript(0x51,0,0x10,3)||playerScriptOwned()||_playerPosition!=before||_motionFrame!=frameBefore)return fail("Unsupported first blend replaced the actual current player");
  if(!assignPlayerScript(0x51,0,0x10,0)||!playerScriptOwned()||_activeWeaponBank!=bank)return fail("Original knockdown did not take current player control");
  const uint64 clock=_playerScript->motion.clockSteps;const auto pose=_pose;const auto feet=_playerPosition;
  _focusPaused=true;updatePlayer(100);_focusPaused=false;
  _inventoryOpen=true;updatePlayer(100);_inventoryOpen=false;updatePlayer(0);
  if(clock!=_playerScript->motion.clockSteps||_pose!=pose||_playerPosition!=feet)return fail("Paused/zero-time scripted player advanced its model");
  ProgressState refused;if(writeProgress(_progress,"script-incomplete-must-refuse",refused))return fail("Unfinished scripted player was saved");
  for(uint n=0;n<25;++n)updatePlayer(33);
  if(_playerScript->motion.clockSteps!=clock+25||_pose==pose)return fail("Script owner did not advance exactly one actual model pass per player tick");
  if(!assignPlayerScript(0x24,0,0x10,4))return fail("Knockdown recovery assignment refused");
  for(uint n=0;n<10;++n)updatePlayer(33);
  const uint64 recoveryClock=_playerScript->motion.clockSteps;
  Math::Matrix4 rootBefore,previousBefore;
  if(!playerScriptWorldJoint(-1,false,rootBefore)||!playerScriptWorldJoint(0,true,previousBefore))return fail("Current/previous physical player WORLD owner is missing");
  if(!placePlayerScript(Math::Vector3d(-70,0,-620),Math::Vector3d(0,1.5707963705f,0))||_playerScript->motion.clockSteps!=recoveryClock)return fail("Authored player placement added a model clock");
  Math::Matrix4 placedRoot,previousAfter;if(!playerScriptWorldJoint(-1,false,placedRoot)||!playerScriptWorldJoint(0,true,previousAfter)||previousBefore!=previousAfter||(placedRoot.getPosition()-_playerPosition).length()>.001f)return fail("Placement corrupted the previous physical pose or failed to publish the actual root");
  if(!assignPlayerScript(0x42,0,0x10,0))return fail("Original wake-up motion refused");for(uint n=0;n<20;++n)updatePlayer(33);
  if(!assignPlayerScript(0x206,0,0x11,3))return fail("CURRENT selected weapon motion206 could not bind");for(uint n=0;n<15;++n)updatePlayer(33);
  if(_playerScript->motion.weaponResource!=(weapon==2?1:weapon==3?2:4))return fail("Script changed the actual selected weapon resource");
  if(!assignPlayerScript(0,0,0,3)||!placePlayerScript(Math::Vector3d(-25,0,-609.5f),Math::Vector3d(0,1.39626348f,0)))return fail("Final source player placement refused");
  if(!loadBackground(14))return fail("Original final Cabin camera could not load");
  _showPlayer=false;draw();Graphics::Surface empty;empty.copyFrom(_scene);_showPlayer=true;draw();uint visible=0;
  for(int y=0;y<_scene.h;++y)for(int x=0;x<_scene.w;++x)visible+=READ_UINT32(_scene.getBasePtr(x,y))!=READ_UINT32(empty.getBasePtr(x,y));empty.free();
  if(visible<100)return fail("Owned scripted player did not render into the actual room");
  if(ConfMan.hasKey("hd_transition_capture")){const auto name=Common::String::format("player-script-%u-%u.png",character,weapon);Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!out||!Image::writePNG(*out,_scene))return fail("Live scripted player capture failed");}
  if(_progress.health!=750||memcmp(inventory.slots,_progress.inventory.slots,sizeof(inventory.slots))||memcmp(flags.words,_progress.campaign.words,sizeof(flags.words)))return fail("Player script changed HP, inventory or progression flags");
  if(!releasePlayerScript()||playerScriptOwned()||_activeWeaponBank!=bank)return fail("Current player did not return to normal control");
  const auto released=_playerPosition;_keys[0]=true;for(uint n=0;n<10;++n)updatePlayer(33);_keys[0]=false;
  if((_playerPosition-released).length()<1||_progress.health!=750)return fail("Normal movement did not resume without healing");
  debug("HD player script: character%u actual bank%u/weapon%u source sequence51/24/42/206/0, owned clocks, placement, render, normal handoff PASS",character,bank,weapon);
 }
 if(!verifyFileCatalog())return false;
 if(!verifyNativePlayerFrame()||!verifyNativePlayerPush())return false;
 if(!verifyResidenceBookcaseModels()||!verifyResidenceBookcaseFrameOrder()||!verifyNativeEnemyBodies())return false;
 debug("HD player script: PASS six actual Engine player/selected-bank profiles, direct physical-pose handoffs and action7 request/start/loop/release/reverse/anchor/control, real source model/control/pose owner and native input/render/save guards. Registered target service fixtures only, not a Residence puzzle/route proof");_status.clear();return true;
}
bool ProbeEngine::verifyNativePlayerPush(){
 const auto fail=[&](const char*m){warning("HD native push detail: %s",_status.c_str());_status=m;return false;};
 // An actual registered physics-target fixture exercises only the CURRENT
 //native player action/anchor services. It has no puzzle/reward/model owner
 //and is never presented as an instantiated Residence bookcase or route.
 class Target:public PlayerPushAnchorHost {
  ProbeEngine&e;
 public:
  CabinNativeLife life;PlayerPushAnchorTarget body;bool registered=false;uint resolutions=0;
  explicit Target(ProbeEngine&engine):e(engine){
   if(!originalResidenceBookcaseBox(0x3a,body.box))return;
   body.actor=this;body.position=e._playerPosition+Math::Vector3d(-body.box.center.x(),0,body.box.halfZ+30-body.box.center.z());
   cabinNativeConstructIdentity5F66C0(e._nativeActorSerial,life);cabinNativeIdentityBits(life,0xfffffcdfU,0xc0);cabinNativeIdentityBits(life,0xfffffcbfU,0xa0);
   life.present=true;life.flags0C=2|0xc00;life.query=0x2af;
   bool result=false;registered=e._nativeActorLives.register4EC3A0(life,this,life.handle.low,0,result,e._status)&&result;
  }
  ~Target(){if(registered)e._nativeActorLives.unregister4EC260(life,e._status);}
  bool resolvePushTarget(uint32 low,uint32 high,PlayerPushAnchorTarget*&out)override{
   ++resolutions;CabinNativeHandle handle;handle.low=low;handle.high=high;const auto binding=e._nativeActorLives.resolve4EC610(handle);out=nullptr;
   if(!binding.life)return true;if(binding.life!=&life||binding.owner!=this)return false;out=&body;return true;
  }
  bool pushTargetYaw(const PlayerPushAnchorTarget&t,float&out)override{if(&t!=&body)return false;out=0;return true;}
  bool pushTargetSinCos(float yaw,float&sy,float&cy)override{SourceBodyTrig t;if(!sourceEulerBodyTrig(Math::Vector3d(0,0,yaw),kSourceModernPacked,t,e._status))return false;sy=t.z[0];cy=t.z[1];return true;}
  bool beginPushAnchorFilter()override{return false;}
  bool pushAnchorSphere(const Math::Vector3d&,bool&)override{return false;}
  bool pushAnchorBlocked(PlayerPushState&)override{return false;}
  bool endPushAnchorFilter()override{return false;}
 };
 for(uint ch=0;ch<2;++ch)for(uint weapon:{2U,3U,6U}){
  if(ch)_progress.startJill();else _progress.startChris();const uint item=weapon==2&&ch?1:weapon;
  if(!_progress.inventory.count(item)&&!_progress.inventory.add(item))return false;if(!_progress.equipWeapon(item))return false;
  // Constructor fixtures use the actual authored two-way ADR positions.
  // Earned campaign traversal remains a distinct mandatory route test.
  const Math::Vector3d hallArrival(1278.5931396484375f,1.8224760293960571f,-843.0131225585938f);
  if(!loadRoom(4,5,&hallArrival,5))return fail("Native push fixture cannot load the authored Residence hall arrival");
  const RoomDoor*entry=nullptr;for(const auto&door:_doors)if(door.stage==4&&door.room==6){entry=&door;break;}
  if(!entry)return fail("Residence hall has no authored room006 arrival");const auto arrival=*entry;
  _automaticCamera=false;
  if(!loadRoom(4,6,&arrival.destination,arrival.cut,arrival.yaw))return fail("Native push fixture cannot load the actual room/bank/model");
  updatePlayer(33);const auto bag=_progress.inventory;const auto flags=_progress.campaign;const auto random=_campaignRandom;const uint hp=_progress.health,bank=_activeWeaponBank;
  Target target(*this);if(!target.registered)return fail("Native push target physical lifetime could not register");
  NativePlayerPush push(*this,target);_keys[0]=true;
  if(!push.request(4,target.life.handle.low,target.life.handle.high)||push.state().phase||_nativePlayer.primary1430!=1||_nativePlayer.action1434!=7||playerScriptOwned())return fail("Source push request did not publish action7 before motion assignment");
  if(!push.update(.99f,1)||!_playerScript||!_playerScript->directControl||_playerScript->motion.clockSteps||push.state().phase!=1)return fail("Source push phase0 did not hand off current player without ticking");
  updatePlayer(33);uint64 clocks=_playerScript->motion.clockSteps;if(clocks!=1)return fail("Native push phase0 ran more than one actual model pass");
  // Cancel while starting: source reverses clip3, then its real completion
  // releases the player. It must not start a looping push cue.
  _keys[0]=false;
  if(!push.update(.99f,0)||push.state().phase!=5||_playerScript->motion.controller.motion!=3||!(_playerScript->motion.controller.flags&0x40)||_playerScript->motion.clockSteps!=clocks)return fail("Native push start cancellation did not reverse the actual clip without a clock");
  updatePlayer(33);
  for(uint tick=0;push.active()&&tick<150;++tick){if(!push.update(.99f,0))return fail("Native reversed push update refused");updatePlayer(33);}
  if(push.active()||push.failed()||playerScriptOwned()||_sound->shelfCueActive()||_nativePlayer.action1434!=0)return fail("Native reversed push did not restore normal control/audio");
  // Re-press from normal control, let the actual start reader finish, run
  //loop4, then use6A4960/clip5 and real completion to return to idle.
  updatePlayer(33);
  _keys[0]=true;
  if(!push.request(4,target.life.handle.low,target.life.handle.high))return fail("Native push could not be requested again after cancellation");
  for(uint tick=0;push.active()&&push.state().phase!=3&&tick<200;++tick){if(!push.update(.99f,1))return fail("Native push start/turn/loop source controller refused");updatePlayer(33);}
  if(!push.active()||push.failed()||push.state().phase!=3||!_playerScript||_playerScript->motion.controller.motion!=4||!_sound->shelfCueActive()||!target.resolutions)return fail("Native push did not reach actual loop/anchor/audio ownership");
  _showPlayer=false;draw();Graphics::Surface backdrop;backdrop.copyFrom(_scene);_showPlayer=true;draw();uint visible=0;
  for(int y=0;y<_scene.h;++y)for(int x=0;x<_scene.w;++x)visible+=READ_UINT32(_scene.getBasePtr(x,y))!=READ_UINT32(backdrop.getBasePtr(x,y));backdrop.free();
  if(visible<100)return fail("Actual native push pose did not render into the Residence view");
  if(ConfMan.hasKey("hd_transition_capture")){const auto name=Common::String::format("native-push-%u-%u.png",ch,weapon);Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!out||!Image::writePNG(*out,_scene))return fail("Native push rendering capture failed");}
  const auto pose=_pose;const auto position=_playerPosition;const uint64 heldClock=_playerScript->motion.clockSteps;
  _inventoryOpen=true;const bool inventoryAdvanced=push.update(3,1)||updatePlayer(100);_inventoryOpen=false;
  _paused=true;const bool pauseAdvanced=push.update(3,1)||updatePlayer(100);_paused=false;
  if(inventoryAdvanced||pauseAdvanced||_playerScript->motion.clockSteps!=heldClock||_pose!=pose||_playerPosition!=position||push.state().phase!=3)return fail("Paused native push changed its controller/pose/model clock");
  for(uint tick=0;tick<12;++tick){const uint64 before=_playerScript->motion.clockSteps;if(!push.update(.99f,1)||_playerScript->motion.clockSteps!=before)return fail("Native push controller ticked a model");updatePlayer(33);if(_playerScript->motion.clockSteps!=before+1)return fail("Native push model phase did not tick exactly once");}
  _keys[0]=false;if(!push.release()||push.state().phase!=4)return fail("Actual6A4960 release did not enter phase4");
  for(uint tick=0;push.active()&&tick<200;++tick){if(!push.update(.99f,0))return fail("Native push stop/completion refused");updatePlayer(33);}
  _keys[0]=false;
  if(push.active()||push.failed()||playerScriptOwned()||_sound->shelfCueActive()||_nativePlayer.action1434!=0||_nativePlayer.life.query!=0x2f||_activeWeaponBank!=bank)return fail("Native push loop release lost input/model/control/query/audio ownership");
  if(_progress.health!=hp||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||memcmp(flags.words,_progress.campaign.words,sizeof(flags.words))||memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("Native player push action changed health, inventory, RNG or campaign flags");
  debug("HD native push: character%u bank%u source six phases, actual current model, cancellation/repress/release, registered anchor, audio, pause and single clock PASS",ch,weapon);
 }
 return true;
}
} }
