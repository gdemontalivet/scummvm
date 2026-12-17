/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/system.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
int ProbeEngine::currentShotgunRack() const {
 if(_customRoom || _stage!=1 || _room!=0x16 || !_shotgunRoom.loaded || !_shotgunRoom.rack || shotgunBusy() || _events.size()<5)return -1;
 return canReachEvent(_events[1],_playerPosition,_playerYaw) ? 1 : -1;
}
bool ProbeEngine::interactShotgunRack() {
 if(currentShotgunRack()<0)return false;
 const uint item=shotgunRackItem(_progress);const GameMessage *name=itemMessage(item);
 if(item && name && showMessage("Take the "+name->text+"?"))_pendingRackTake=item;
 else if(!item)showMessage("There is an empty gun rack here. Place a gun on it from the inventory.");
 return true;
}
bool ProbeEngine::useShotgunItem(uint item) {
 if((item!=6 && item!=75) || currentShotgunRack()<0 || shotgunRackItem(_progress))return false;
 const GameMessage *name=itemMessage(item);
 if(name && showMessage("Place the "+name->text+"?")){_pendingUseItem=item;_inventoryOpen=false;return true;}
 return false;
}
bool ProbeEngine::confirmRackTake(uint item) {
 if(currentShotgunRack()<0 || !loadInventoryIcon(item))return false;
 ProgressState next=_progress;if(!takeRackGun(next,item))return false;
 _progress=next;_shotgunRoom.motion=1;_shotgunRoom.frame=0;_shotgunRoom.animating=true;
 if(_sound){_sound->pickup();_sound->roomCue(0x15);}
 debug("HD Shotgun: rack item%u taken; trap armed, source109/110 cleared",item);return true;
}
bool ProbeEngine::confirmRackPlace(uint item) {
 if(currentShotgunRack()<0 || _inventorySelection>=_progress.inventory.capacity || _progress.inventory.slots[_inventorySelection].item!=item)return false;
 ProgressState next=_progress;if(!placeRackGun(next,_inventorySelection))return false;
 _progress=next;_shotgunRoom.motion=0;_shotgunRoom.frame=0;_shotgunRoom.animating=true;
 if(_sound)_sound->roomCue(0x14);
 debug("HD Shotgun: item%u placed on rack; source109/110 restored, ceiling safe",item);return true;
}
bool ProbeEngine::updateShotgunRoom(uint32 elapsed) {
 if(_customRoom || !_shotgunRoom.loaded || !elapsed || _paused || _focusPaused || _gameMenuOpen || _gameOver.active || !_roomMode || _boxOpen || _inventoryOpen || _examineOpen || _filesOpen || _saveMenuMode!=kSaveMenuNone || !_dialogPages.empty() || _doorTransition.active())return false;
 auto &scene=_shotgunRoom;
 const float units=MIN<uint32>(elapsed,100)*.03f;
 if(scene.rack){
  if(!scene.animating)return false;
  scene.frame=MIN<float>(scene.motions[scene.motion].frames-1,scene.frame+units);
  scene.animating=scene.frame<scene.motions[scene.motion].frames-1;
  return poseShotgunRack(scene,_status);
 }
 auto &trap=scene.trap;if(!trap.unsafe() || trap.phase==CeilingTrap::kDead)return false;
 if(trap.phase==CeilingTrap::kWarning){
  // Original60da40 requests e115_00 once (bank0/96). Enter skips
// presentation through the shared cinematic player, never the lethal trap.
  if(!_progress.campaign.get(0,96)){
   _richardPlayed=true;
   if(!playCinematicScene("e115_00",ConfMan.getBool("hd_probe_headless"),ConfMan.getBool("hd_probe_headless")) || shouldQuit())return false;
   _progress.campaign.set(0,96);
  }
  if(!loadBackground(selectCamera(_cameraRegions,_playerPosition,_cameraIndex)))return false;
  _cameraPan.reset();memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();
  _notice="The doors are jammed! The ceiling is coming down!";_noticeUntil=_system->getMillis()+5000;
  if(_sound && !_sound->ceilingMotor(true))warning("HD Shotgun: ceiling motor could not start");
 }
 if(!advanceCeilingTrap(trap,units))return false;
 scene.position.y()=trap.height;
 if(trap.phase==CeilingTrap::kDead){
  if(_sound){_sound->ceilingMotor(false);_sound->roomCue(0x17);_sound->roomCue(0x18);}
  _progress.health=0;_playerDamage=PlayerDamageState();_knife=KnifeState();_handgun=HandgunState();_knifeInput=KnifeInput();
  debug("HD Shotgun: original ceiling crush reached; HP0, original death36/You Are Dead presentation");
 }
 return true;
}
void ProbeEngine::drawShotgunRoom(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash) {
 if(_customRoom || !_shotgunRoom.loaded)return;
 const auto &s=_shotgunRoom;
 if(!s.rack && (s.trap.phase==CeilingTrap::kSafe || s.trap.phase==CeilingTrap::kWarning))return;
 drawPlayer(screen,s.model.mesh,projection,s.position,0,depth,&s.model.materials,&s.model.textures,&s.pose,&flash,&s.normals);
 if(!s.rack)return;
 const uint item=shotgunRackItem(_progress);if(!item)return;
 for(const auto &model:_pickupModels)if(model.item==item){
  drawPlayer(screen,model.mesh,projection,s.attachment+Math::Vector3d(0,item==6 ? 6 : 4,0),float(M_PI/2),depth,&model.materials,&model.textures,nullptr,&flash);break;
 }
}
} }
