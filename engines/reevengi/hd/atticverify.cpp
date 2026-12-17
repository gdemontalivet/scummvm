/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyAtticItems(){
 const auto fail=[&](const char *message){warning("HD attic detail: %s at%.2f %.2f %.2f; %s",message,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_status.c_str());_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_roomMode=true;_paused=_focusPaused=false;_automaticCamera=true;
 const auto finish=[&](bool accept){for(uint n=0;n<64 && !_dialogPages.empty();++n)closeDialog(accept);};
 uint walks=0,visible=0;
 const auto stance=[&](uint index,Math::Vector3d &point,float &yaw){
  if(index>=_events.size())return false;const auto &area=_events[index];Math::Vector3d center;float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f,best=1e12f;bool found=false;
  for(auto p:area.polygon){center+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY());}
  for(float x=left-70;x<=right+70;x+=10){for(float z=top-70;z<=bottom+70;z+=10){float y;if(!floorHeight(_collisionMesh,x,z,area.floor*50,40,40,y))continue;Math::Vector3d p(x,y,z);moveInRoom(_collisionMesh,p,Math::Vector3d());const float heading=atan2f(center.x()-p.x(),center.z()-p.z());
   const float distance=(p-_playerPosition).length();if(distance<best && canReachEvent(area,p,heading,30)){found=true;best=distance;point=p;yaw=heading;}
  }}
  return found;
 };
 const auto walk=[&](const Math::Vector3d &target){
  for(uint n=0;n<1600;++n){auto delta=target-_playerPosition;delta.y()=0;const float distance=delta.length();if(distance<.1f)return true;delta*=MIN(3.f,distance)/distance;const auto before=_playerPosition;moveInRoom(_collisionMesh,_playerPosition,delta);++walks;if((_playerPosition-before).length()<.001f)return false;
  }
  return false;
 };
 for(uint difficulty=0;difficulty<4;++difficulty){
  const char *prefix="hd-attic-items-verify";for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
  _progress.startChris();_progress.supplyDifficulty=difficulty;const Math::Vector3d corridor(207.430374f,99.56337f,202.69359f);if(!loadRoom(2,14,&corridor,2,-float(M_PI/2)))return false;
  if(_doors.size()!=4 || _doors[1].stage!=2 || _doors[1].room!=16 || _doors[1].key!=133 || _doors[1].page!=9)return fail("Original Shield door profile differs");
  bool reached=false;const auto door=_doors[1];for(auto v:door.polygon)for(float dx=-30;dx<=30 && !reached;dx+=10)for(float dz=-30;dz<=30 && !reached;dz+=10){float ground;if(!floorHeight(_collisionMesh,v.getX()+dx,v.getY()+dz,100,50,50,ground))continue;Math::Vector3d p(v.getX()+dx,ground,v.getY()+dz);moveInRoom(_collisionMesh,p,Math::Vector3d());for(uint h=0;h<8;++h)if(facingDoor(_doors,p,h*float(M_PI/4))==1){_playerPosition=p;_playerYaw=h*float(M_PI/4);reached=true;break;}}
  if(!reached)return fail("Attic door cannot be reached");useDoor();finish(false);if(_room!=14 || _progress.campaign.get(4,9))return fail("Attic opened without Shield Key");
  // Owned-key checkpoint only; acquisition is verified by the dining clock.
  if(!_progress.inventory.addKey(47,1))return false;useDoor();finish(false);if(!_progress.campaign.get(4,9))return fail("Shield Key did not unlock attic page9");useDoor();finish(true);
  if(_stage!=2 || _room!=16 || _progress.campaign.get(1,9) || _progress.campaign.get(2,30) || _progress.campaign.get(3,17))return fail("Attic entry granted an unplayed event or mask");
  if(_pickups.size()!=(difficulty==kSupplyHard ? 1U:2U))return fail("Attic source difficulty item selection differs");
  for(const auto &p:_pickups)debug("HD attic binding: %u %u %u %u %u %u %u %.9g %.9g %.9g %.9g",difficulty,p.item,p.quantity,p.collectedBit,p.event,p.sourceFlags,p.sourceMask,p.position.x(),p.position.y(),p.position.z(),p.yaw);
  if(!difficulty){const auto pickups=_pickups;_pickups.resize(1);
   for(uint view=0;view<_cameras.size();++view){bool used=false;for(const auto &region:_cameraRegions)used |= region.enabled && region.cut==view;if(!used)continue;if(!loadBackground(view))return false;Graphics::Surface image;image.copyFrom(_background);auto z=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=view;drawPickups(image,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),z,flash);
    uint pixels=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)pixels+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));visible+=pixels;
    if(pixels && ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("attic-mask-%u.png",view))).createWriteStream());if(!out || !Image::writePNG(*out,image))return false;}
    image.free();
   }_pickups=pickups;if(!visible)return fail("Original attic mask is invisible");
  }
  if(!walk(Math::Vector3d(0,0,400)))return fail("Cannot walk out of the attic doorway");
  if(difficulty!=kSupplyHard){Math::Vector3d p;float heading;if(!stance(4,p,heading) || !walk(p))return fail("Cannot walk to original attic shells");_playerYaw=heading;interact();finish(false);if(_progress.campaign.get(3,20))return fail("Cancelled shells were collected");
   const uint ammo=_progress.inventory.count(18);interact();finish(true);if(!_progress.campaign.get(3,20) || _progress.inventory.count(18)!=ammo+6)return fail("Attic shells cannot be collected");
  }
  // Traverse the authored room floor; these are walking waypoints, not
  // teleporting Chris onto the take region or granting the mask.
  if(_roomRoutes.points.size()!=24)return fail("Original attic walking route points differ");
  for(uint point:{0U,1U,2U,3U,17U,4U})if(!walk(_roomRoutes.points[point].position))return fail("Authored west-side attic walking route is obstructed");
  Math::Vector3d p;float heading;if(!stance(0,p,heading) || !walk(p))return fail("Cannot walk to the attic Death Mask");_playerYaw=heading;
  const auto bag=_progress.inventory;while(_progress.inventory.add(34)){}interact();finish(true);if(_progress.campaign.get(3,17))return fail("Full inventory removed attic mask");_progress.inventory=bag;
  interact();if(!_pendingPickup || _dialogPages.empty())return fail("Attic mask question is absent at walked stance");finish(false);if(_progress.campaign.get(3,17))return fail("Cancelled mask was collected");interact();finish(true);
  if(!_progress.campaign.get(3,17) || _progress.inventory.count(127)!=1 || pickupAvailable(_pickups[0],_progress) || _progress.campaign.get(1,9) || _progress.campaign.get(2,30))return fail("Mask ownership changed intro/boss flags or failed pickup");
  const auto maskStance=_playerPosition;if(!saveProgress(prefix) || !loadProgress(prefix) || _progress.inventory.count(127)!=1 || pickupAvailable(_pickups[0],_progress) || (_playerPosition-maskStance).length()>.01f)return fail("Attic mask ownership or stance changed on disk reload");
  // The crypt entry is a fixture. The mask used here was actually picked up
  // in its original attic region, rather than injected into the inventory.
  _progress.campaign.set(1,49);const Math::Vector3d crypt(320,0,-4035);if(!loadRoom(1,11,&crypt))return false;
  if(!stance(11,p,heading))return fail("Cannot reach the attic mask's crypt face");_playerPosition=p;_playerYaw=heading;for(uint slot=0;slot<_progress.inventory.capacity;++slot)if(_progress.inventory.slots[slot].item==127)_inventorySelection=slot;
  _inventoryOpen=true;useInventoryItem();finish(true);skipCryptMask();if(_progress.inventory.count(127) || !_progress.campaign.get(1,51) || cryptMaskCount(_progress)!=1)return fail("Normally collected attic mask did not fit its crypt face");
  for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
  debug("HD attic items difficulty%u: PASS Shield door, actual walking, source pickups/full/cancel/disk and earned mask127 crypt placement; item-only proof; live Chris encounter has a separate native replay",difficulty);
 }
 debug("HD attic items: PASS all4 difficulties, %u floor movement updates, %u mask pixels; no intro/defeat flag grants",walks,visible);return true;
}
} }
