/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/endian.h"
#include "common/savefile.h"
#include "common/system.h"
#include "image/png.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyShotgunTrap() {
 const auto fail=[&](const char *message){_status=message;warning("HD Shotgun trap: %s",message);return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
 _progress.startChris();_paused=false;_automaticCamera=true;
 const Math::Vector3d closet(-100,0,-200),entry(-128.542511f,.000034f,314.368225f),rackEntry(104.881668f,0,260.582977f);
 const auto finish=[&](bool yes){while(!_dialogPages.empty())closeDialog(yes);};
 const auto stance=[&](uint event)->bool {
  if(event>=_events.size())return false;Math::Vector3d center;for(const auto &v:_events[event].polygon)center+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);
  for(uint h=0;h<32;++h)for(uint radius:{0U,35U,65U,90U}){
   float angle=h*float(M_PI/16);auto feet=center-Math::Vector3d(sinf(angle)*radius,0,cosf(angle)*radius);float floor;
   if(!floorHeight(_collisionMesh,feet.x(),feet.z(),0,40,40,floor))continue;feet.y()=floor;_playerPosition=feet;_playerYaw=angle;
   if(canReachEvent(_events[event],feet,angle))return true;
  }return false;
 };
 const auto settle=[&](){for(uint i=0;i<100 && shotgunBusy();++i)updateShotgunRoom(100);return !shotgunBusy();};
 const auto atDoor=[&](uint index)->bool {
  if(index>=_doors.size())return false;Math::Vector3d center;for(const auto &v:_doors[index].polygon)center+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);
  for(uint h=0;h<32;++h){const float angle=h*float(M_PI/16);auto feet=center-Math::Vector3d(sinf(angle)*55,0,cosf(angle)*55);float floor;
   if(!floorHeight(_collisionMesh,feet.x(),feet.z(),0,40,40,floor))continue;feet.y()=floor;_playerPosition=feet;_playerYaw=angle;
   if(facingDoor(_doors,feet,angle)==int(index))return true;
  }return false;
 };
 const auto capture=[&](const char *name)->uint {
  Graphics::Surface screen;screen.copyFrom(_background);auto depth=_roomDepth;ActorFlash light;light.roomLights=&_roomGeometry;light.roomCut=_cameraIndex;
  drawShotgunRoom(screen,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),depth,light);drawPickups(screen,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),depth,light);uint changed=0;
  for(int y=0;y<screen.h;++y)for(int x=0;x<screen.w;++x)changed+=READ_UINT32(screen.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
  if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!out || !Image::writePNG(*out,screen))changed=0;}
  screen.free();return changed;
 };
 // Real original Broken Shotgun pickup, including cancellation/revisit.
 if(!loadRoom(1,2,&closet,0,0) || _pickups.size()!=2 || _pickups[0].item!=75 || !stance(0))return fail("Broken Shotgun source pickup/stance absent");
 uint brokenPixels=0;for(uint cut=0;cut<_cameras.size();++cut){if(!loadBackground(cut))return false;brokenPixels+=capture(Common::String::format("broken-shotgun-%u.png",cut).c_str());}
 if(brokenPixels<20)return fail("Broken Shotgun world model is invisible");
 interact();if(!_pendingPickup)return fail("Broken Shotgun did not offer pickup");finish(false);if(_progress.inventory.count(75))return fail("Cancelled Broken Shotgun was granted");
 interact();finish(true);if(_progress.inventory.count(75)!=1 || !_progress.campaign.get(3,64))return fail("Actual Broken Shotgun pickup failed");
 if(!loadRoom(1,0x15,&entry,2,0) || shotgunUnsafe())return fail("Untouched ceiling room was unsafe");
 if(!loadRoom(1,0x16,&rackEntry,0,0) || !_shotgunRoom.loaded || !stance(1))return fail("Original Shotgun rack cannot be reached");
 uint visible=0;for(uint cut=0;cut<_cameras.size();++cut){if(!loadBackground(cut))return false;visible+=capture(Common::String::format("shotgun-rack-%u.png",cut).c_str());}
 if(visible<40)return fail("Original Shotgun rack is invisible");
 if(!stance(1))return false;interact();if(_pendingRackTake!=6 || !dialogChoice())return fail("Rack does not offer Shotgun choice");finish(false);
 if(_progress.inventory.count(6) || shotgunRackItem(_progress)!=6)return fail("Cancelled rack pickup changed trap state");
 interact();finish(true);if(_progress.inventory.count(6)!=1 || !settle() || shotgunRackItem(_progress))return fail("Shotgun pickup/rack animation failed");
 const ProgressState armed=_progress;
 // Having the Broken Shotgun in the bag must still trigger a lethal room.
 if(!atDoor(0))return fail("Shotgun-room exit cannot be reached");useDoor();
 if(_stage!=1 || _room!=0x15 || !shotgunUnsafe())return fail("Actual Shotgun-room exit did not trigger the ceiling trap");
 ProgressState ignored;if(writeProgress(_progress,"openre-hd-shotgun-verify",ignored))return fail("Active ceiling trap allowed save");
 const uint room=_room;useDoor();finish(true);if(_room!=room)return fail("Trap allowed escape before it was replaced");
 const float before=_shotgunRoom.trap.height;_paused=true;updateShotgunRoom(100);_paused=false;_focusPaused=true;updateShotgunRoom(100);_focusPaused=false;
 if(_shotgunRoom.trap.height!=before)return fail("Ceiling moved during pause/focus loss");
 if(!playCinematicScene("e115_00",true))return fail("Complete original ceiling warning failed playback");
 // Exercise actual warning scene playback and Enter skip, then physical descent.
 updateShotgunRoom(100);if(_shotgunRoom.trap.phase!=CeilingTrap::kLower || !_progress.campaign.get(0,96))return fail("Original ceiling warning/handoff did not complete");
 if(!_sound->verifyCeilingAudio(_status))return false;
 for(uint door:{0U,1U}){
  if(!atDoor(door))return fail("Trap door contact cannot be reached");useDoor();if(_dialogPages.empty())return fail("Jammed door did not show original message");finish(true);
  if(_room!=0x15)return fail("Descending ceiling allowed a locked exit");
 }
 _playerPosition=entry;_playerYaw=0;
 uint loweringPixels=0;for(uint i=0;i<260 && _progress.health;++i){updateShotgunRoom(100);if(i==100)loweringPixels=capture("shotgun-ceiling-lowering.png");}
 if(_progress.health || _shotgunRoom.trap.phase!=CeilingTrap::kDead || !loweringPixels)return fail("Ceiling was invisible or did not kill the trapped player");
 for(uint i=0;i<150 && !_gameOver.active;++i){updatePlayer(100);updateGameOver(100);}
 if(!_gameOver.active)return fail("Ceiling crush did not reach original You Are Dead presentation");
 _gameOver=GameOverState();_sound->pause(false);_progress=armed;
 // Actual inventory placement: decline first, then accept and save/reload.
 if(!loadRoom(1,0x16,&rackEntry,0,0) || !stance(1))return false;
 uint broken=~0U;for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==75)broken=i;
 if(broken==~0U)return fail("Broken Shotgun lost before rack exchange");
 _inventoryOpen=true;_inventorySelection=broken;useInventoryItem();if(_pendingUseItem!=75)return fail("Inventory use did not target empty rack");finish(false);
 if(!_progress.inventory.count(75) || shotgunRackItem(_progress))return fail("Declined rack exchange changed ownership");
 _inventoryOpen=true;useInventoryItem();finish(true);if(!settle() || shotgunRackItem(_progress)!=75 || _progress.inventory.count(75) || _progress.inventory.count(6)!=1)return fail("Broken Shotgun did not disarm trap");
 auto *saves=_system->getSavefileManager();const char *prefix="openre-hd-shotgun-trap-verify";
 for(const char *name:{"openre-hd-shotgun-trap-verify-a.sav","openre-hd-shotgun-trap-verify-b.sav"}){saves->clearError();saves->removeSavefile(name);}
 if(!saveProgress(prefix))return false;_progress.startChris();if(!loadProgress(prefix) || shotgunRackItem(_progress)!=75 || _progress.inventory.count(6)!=1 || _progress.inventory.count(75))return fail("Disk save/reload lost rack exchange");
 for(const char *name:{"openre-hd-shotgun-trap-verify-a.sav","openre-hd-shotgun-trap-verify-b.sav"}){saves->clearError();saves->removeSavefile(name);}
 if(!atDoor(0))return fail("Safe Shotgun-room exit cannot be reached");useDoor();
 if(_stage!=1 || _room!=0x15 || shotgunUnsafe())return fail("Saved replacement failed to keep actual doorway safe");
 for(uint i=0;i<300;++i)updateShotgunRoom(100);if(!_progress.health)return fail("Safe replacement route still killed player");
 if(!atDoor(0))return fail("Safe ceiling-room exit cannot be reached");useDoor();if(_stage!=1 || _room!=9)return fail("Disarmed ceiling still blocked corridor exit");
 if(!loadRoom(1,0x16,&rackEntry,0,0) || !stance(1))return false;interact();finish(true);
 if(!settle() || shotgunRackItem(_progress) || !_progress.inventory.count(75))return fail("Taking replacement back failed to rearm rack");
 uint gun=~0U;for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==6)gun=i;
 _inventorySelection=gun;_inventoryOpen=true;useInventoryItem();finish(true);if(!settle() || shotgunRackItem(_progress)!=6 || _progress.inventory.count(6))return fail("Returning original Shotgun failed");
 if(!loadRoom(1,0x15,&entry,2,0) || shotgunUnsafe())return fail("Returned Shotgun failed to keep passage safe");
 debug("HD Shotgun trap: PASS: original item75 pickup, rack mesh/motions (%u pixels), item6 six rounds, cancellation, carried-only lethal trap, locked exits/save refusal, original e115_00 skip, physical ceiling (%u pixels), death title, actual inventory replacement/save persistence, replacement removal and Shotgun return",visible,loweringPixels);
 return true;
}
} }
