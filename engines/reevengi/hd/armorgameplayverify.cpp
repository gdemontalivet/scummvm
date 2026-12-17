/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/util.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::verifyArmorGameplay(bool acquired) {
 const ProgressState original=_progress; const CampaignRandom random=_campaignRandom; const EnemyScene enemies=_enemies;
 const uint stage=_stage,room=_room,cut=_cameraIndex; const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw;
 const bool info=_showInfo; _showInfo=false; _paused=false;
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();
 initGraphics(kSceneWidth, screenHeight(_wide),&format);
 const auto fail=[&](const char *message)->bool { warning("HD Armor gameplay detail: %s",_status.c_str()); _status=message; warning("HD Armor gameplay: %s",message); return false; };
 const auto finish=[&](bool accept) { for(uint i=0;i<64 && !_dialogPages.empty();++i) closeDialog(accept); };
 const auto capture=[&](const char *name)->bool {
  draw(); Graphics::Surface image; Graphics::Surface *screen=_system->lockScreen(); image.copyFrom(*screen); _system->unlockScreen();
  bool ok=true; if(ConfMan.hasKey("hd_transition_capture")) { Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream()); ok=out && Image::writePNG(*out,image); }
  image.free(); return ok;
 };
 const auto contactDoor=[&](uint targetStage,uint targetRoom)->bool {
  for(uint d=0;d<_doors.size();++d) {
   const RoomDoor door=_doors[d]; if(door.stage!=targetStage || door.room!=targetRoom) continue;
   float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
   for(const Math::Vector2d &p:door.polygon) { left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY()); }
   for(int band=0;band<30;++band) for(float x=left-40;x<=right+40;x+=10) for(float z=top-40;z<=bottom+40;z+=10) {
    float ground; if(!floorHeight(_collisionMesh,x,z,band*50,40,40,ground)) continue;
    Math::Vector3d feet(x,ground,z); moveInRoom(_collisionMesh,feet,Math::Vector3d());
    for(uint h=0;h<8;++h) if(facingDoor(_doors,feet,h*float(M_PI/4))==int(d)) { _playerPosition=feet;_playerYaw=h*float(M_PI/4);return true; }
   }
  }
  return false;
 };
 const auto enter=[&](uint targetStage,uint targetRoom)->bool {
  if(!contactDoor(targetStage,targetRoom)) return false;
  useDoor();finish(true); if(_stage!=targetStage || _room!=targetRoom) { useDoor();finish(true); }
  return _stage==targetStage && _room==targetRoom;
 };
 if(acquired) {
  if(_stage!=2 || _room!=3 || _progress.inventory.count(29)!=1 || !_progress.campaign.get(3,215) || !_progress.collarDrop.present)
   return fail("Actual Armor route did not start with the acquired Collar-derived Imitation");
  if(!enter(1,1) || !enter(2,0x14) || !enter(2,0x17)) return fail("Original terrace/corridor door route did not reach the Armor Key room");
 } else {
  _progress.startChris(); if(!_progress.inventory.add(29)) return false;
  const Math::Vector3d arrival(-820,0.000006f,-698.6881103515625f);
  if(!loadRoom(2,0x17,&arrival,0,0)) return fail("Owned-Imitation presentation fixture could not enter r217");
 }
 const auto approach=[&]()->bool {
  // r217's installed RTP is empty. These explicit player steering targets
  // follow its SBC ramp and corridor bend; every step uses normal movement.
  for(const Math::Vector3d &target:{Math::Vector3d(-150,400,-700),Math::Vector3d(300,400,-700),Math::Vector3d(300,400,-230)}) {
   bool reached=false;
   for(uint i=0;i<1000;++i) {
    Math::Vector3d delta=target-_playerPosition;delta.y()=0;
    if(delta.length()<10 && fabsf(_playerPosition.y()-target.y())<2) { reached=true;break; }
    _playerYaw=atan2f(delta.x(),delta.z());_keys[0]=true;updatePlayer(100);_keys[0]=false;
   }
   if(!reached) { warning("HD Armor route stalled at(%.3f %.3f %.3f) toward(%.3f %.3f %.3f)",_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),target.x(),target.y(),target.z());return false; }
  }
  _playerYaw=0;return currentArmorPedestal()==0;
 };
 if(!approach() || !capture("armor-live-pedestal-approach.png")) return fail("Actual collision route did not approach the original pedestal examination region");
 const Math::Vector3d contact=_playerPosition;
 const auto take=[&]()->bool { _playerPosition=contact; _playerYaw=0; interact(); if(!_pendingArmorTake) return false; finish(true);return _armorRoom.trap.phase==ArmorTrap::kLower; };
 const auto until=[&](ArmorTrap::Phase phase)->bool {
  for(uint i=0;i<2000 && _armorRoom.trap.phase!=phase;++i) { updateArmor(100); updatePlayer(100); }
  return _armorRoom.trap.phase==phase;
 };
 const auto use=[&](uint item,bool accept)->bool {
  for(uint i=0;i<_progress.inventory.capacity;++i) if(_progress.inventory.slots[i].item==item) _inventorySelection=i;
  _playerPosition=contact; _playerYaw=0; _inventoryOpen=true;useInventoryItem();
  if(_pendingUseItem!=item) { _inventoryOpen=false; return false; } finish(accept); return true;
 };
 const char *prefix="hd-armor-gameplay-verification";
 if(!saveProgress(prefix)) return false;
 interact();finish(false);
 if(_progress.campaign.get(3,341) || _progress.inventory.count(46)) return fail("Cancelled Armor Key examination granted ownership");
 const Inventory bag=_progress.inventory;while(_progress.inventory.add(34)) {}
 interact();finish(true);
 if(_progress.campaign.get(3,341) || _armorRoom.trap.unsafe()) return fail("A full inventory consumed or activated the Armor Key");
 _progress.inventory=bag;
 interact(); _playerPosition=Math::Vector3d(-820,0,-698.6881103515625f); finish(true); _playerPosition=contact;
 if(_progress.campaign.get(3,341) || _progress.inventory.count(46)) return fail("Stale remote confirmation acquired the Armor Key");
 if(!take() || _progress.inventory.count(46)!=1 || !_progress.campaign.get(3,341)) return fail("Actual pedestal interaction did not acquire the source seven-use Armor Key");
 const float pedestal=_armorRoom.trap.barriers.pedestal;
 _focusPaused=true;if(updateArmor(100)) return fail("Focus loss advanced the trap");_focusPaused=false;
 _inventoryOpen=true;if(updateArmor(100)) return fail("Inventory advanced the trap");_inventoryOpen=false;
 _paused=true;if(updateArmor(100)) return fail("Paused clock advanced the trap");_paused=false;
 if(updateArmor(0) || _armorRoom.trap.barriers.pedestal!=pedestal || updatePlayer(100)) return fail("Zero time or frozen player changed the opening trap sequence");
 ProgressState refused;
 if(writeProgress(_progress,"hd-armor-transient-refused",refused)) return fail("An incomplete trap was saved without its live state");
 useDoor(); if(_stage!=2 || _room!=0x17) return fail("An active trap allowed a room escape");
 if(!until(ArmorTrap::kHunt) || !_progress.campaign.get(1,185) || _armorRoom.trap.barriers.pedestal!=400 || !capture("armor-live-trap-closed.png")) return fail("Original pedestal/barrier sequence did not release the Knight");
 if(!use(46,false) || _progress.inventory.count(46)!=1 || _armorRoom.trap.phase!=ArmorTrap::kHunt) return fail("Cancelled real-key placement changed ownership");
 for(uint i=0;i<400 && _armorRoom.trap.path.turns!=6;++i) { updateArmor(100);updatePlayer(100); }
 if(_armorRoom.trap.path.turns!=6 || (_armorRoom.trap.path.position-Math::Vector3d(-14.6179991f,400,-560.401001f)).length()<20)
  return fail("The Knight did not enter its first turn before the real-key return");
 if(roomSegmentClear(_collisionMesh,Math::Vector3d(300,500,-600),Math::Vector3d(300,500,-750)) ||
    !roomSegmentClear(_armorRoom.baseCollision,Math::Vector3d(300,500,-600),Math::Vector3d(300,500,-750)))
  return fail("The original active trap collision region did not block its exit");
 if(!use(46,true) || !capture("armor-live-knight-reversing.png") || _progress.inventory.count(46) || _progress.campaign.get(3,341) || !until(ArmorTrap::kIdle) || _armorRoom.keyItem!=46)
  return fail("Returning the real key did not reset the trap and its original pickup flag");
 if(!take() || !until(ArmorTrap::kHunt)) return fail("The returned Armor Key could not be taken again");
 const Common::Path game=ConfMan.getPath("path"); const CampaignFlags flags=_progress.campaign;
 ConfMan.setPath("path",game.join("__missing_armor_imitation__"));
 const bool request=use(29,true);ConfMan.setPath("path",game);
 if(!request || _progress.inventory.count(29)!=1 || _progress.inventory.count(46)!=1 || _armorRoom.trap.phase!=ArmorTrap::kHunt ||
    memcmp(flags.words,_progress.campaign.words,sizeof(flags.words))) return fail("A failed replacement asset consumed the Imitation or stopped the trap");
 bool moved=false,cutoff=false,refusedLate=false;
 const uint health=_progress.health;
 for(uint i=0;i<1500 && _armorRoom.trap.phase!=ArmorTrap::kDead;++i) {
  updateArmor(100);updatePlayer(100);
  if(!moved && _armorRoom.trap.path.turns==30) { if(!capture("armor-live-knight-advance.png")) return false;moved=true; }
  if(_armorRoom.trap.cutoff) {
   cutoff=true;
   if(!refusedLate && _armorRoom.trap.phase==ArmorTrap::kHunt) {
    if(use(29,true) || _progress.inventory.count(29)!=1 || _progress.campaign.get(1,163)) return fail("The original late-use cutoff accepted an Imitation");
    refusedLate=true;
   }
  }
  if(_armorRoom.trap.phase!=ArmorTrap::kDead && _progress.health!=health) return fail("Nonlethal Knight recoil incorrectly removed health");
 }
 if(!moved || !cutoff || !refusedLate || _armorRoom.trap.phase!=ArmorTrap::kDead || _progress.health || _progress.campaign.get(1,163) ||
    _progress.inventory.count(29)!=1 || !capture("armor-live-crush-death.png")) return fail("The unresolved original Knight path did not end in the fatal trap");
 for(uint i=0;i<150 && !_gameOver.active;++i){updatePlayer(100);updateGameOver(100);}
 if(!_gameOver.active)return fail("Fatal Knight trap did not reach the death presentation");
 _gameOver.milliseconds=3000;if(!capture("armor-you-are-dead.png"))return false;
 if(!loadProgress(prefix) || !_progress.health || _armorRoom.trap.unsafe() || _progress.campaign.get(3,341) || _progress.inventory.count(29)!=1)
  return fail("Reload after the trap death did not restore the safe pre-pickup campaign");
 if(_gameOver.active)return fail("Trap reload retained the death overlay");
 if(!take() || !until(ArmorTrap::kHunt)) return fail("Safe reload did not allow another actual key pickup");
 for(uint i=0;i<1000 && !(_armorRoom.trap.path.turns==30 && _armorRoom.trap.path.position.z()>-460);++i) { updateArmor(100);updatePlayer(100); }
 if(_armorRoom.trap.path.turns!=30 || _armorRoom.trap.cutoff || (!loadBackground(3) || !capture("armor-live-knight-before-imitation.png")))
  return fail("The live Knight did not reach the final corridor before the replacement");
 if(!use(29,true) || !until(ArmorTrap::kIdle) ||
    _progress.inventory.count(29) || _progress.inventory.count(46)!=1 || !_progress.campaign.get(1,163) || !_progress.campaign.get(3,341) ||
    _armorRoom.keyItem!=29 || !capture("armor-live-imitation-fitted.png")) return fail("The actual Imitation exchange did not retain the Armor Key and restore the trap");
 if(!saveProgress(prefix) || !loadProgress(prefix) || _armorRoom.trap.unsafe() || _armorRoom.keyItem!=29 || _progress.inventory.count(46)!=1)
  return fail("The solved Armor Key/Imitation state did not survive disk restoration");
 if(acquired) { if(!enter(2,0x14) || !enter(1,1)) return fail("The restored original passage did not lead back to the Armor lock"); }
 else if(!loadRoom()) return false;
 int lock=-1;
 for(uint i=0;i<_doors.size();++i) if((_doors[i].key&0x7f)==4 && !_progress.campaign.get(4,_doors[i].page)) { lock=i; break; }
 if(lock<0 || !contactDoor(_doors[lock].stage,_doors[lock].room)) return fail("No original Armor lock could be approached");
 const uint page=_doors[lock].page;
 useDoor();finish(true);
 int key=-1;for(uint i=0;i<_progress.inventory.capacity;++i) if(_progress.inventory.slots[i].item==46) key=i;
 if(key<0 || _progress.inventory.slots[key].uses!=6 || !_progress.campaign.get(4,page) || !saveProgress(prefix) || !loadProgress(prefix) || _progress.inventory.slots[key].uses!=6)
  return fail("The earned Armor Key did not unlock its original door and persist six remaining uses");
 // The fast balcony fixture starts with an owned Whistle, omitting the
 // actually acquired Sword Key/locks used by the complete campaign replay.
 if(acquired && !ConfMan.getBool("hd_verify_balcony_only") && !verifyRichardGameplay(true)) return false;
 for(const char *suffix:{"-a.sav","-b.sav"}) _system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 _progress=original;
 if(!loadRoom(stage,room,&position,cut,yaw,&original)) return false;
 _campaignRandom=random;_enemies=enemies;_showInfo=info;
 debug("HD Armor gameplay: PASS: %s, original room approach, cancel/full/stale gates, seven-use key46/collected341, source moving pedestal/barriers/Knight path, pause/save/exit gates, real-key return/reset, replacement-asset refusal, nonlethal recoil versus terminal crush, pre-death reload, item29 placement/163 and restored route, actual Armor lock/six uses/disk reload; campaign restored; dynamic response, exact event/camera timing and voice/effect mixing remain approximate",acquired ? "actual Collar-derived Imitation and original terrace/corridor doors" : "explicit isolated owned-Imitation fixture");
 return true;
}
} // namespace HD
} // namespace Reevengi
