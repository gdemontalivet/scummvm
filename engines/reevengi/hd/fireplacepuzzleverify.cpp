/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyFireplacePuzzle(){
 const auto fail=[&](const char *message){warning("HD Wooden Mount detail: %s",_status.c_str());_status=message;return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
 _progress.startChris();_paused=false;_automaticCamera=true;
 const auto stance=[&](uint index)->bool{
  if(index>=_events.size())return false;Math::Vector3d center;for(const auto &v:_events[index].polygon)center+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);
  for(uint heading=0;heading<32;++heading)for(uint radius:{0U,35U,65U,90U,120U}){
   const float yaw=heading*float(M_PI/16);auto feet=center-Math::Vector3d(sinf(yaw)*radius,0,cosf(yaw)*radius);float floor;
   if(!floorHeight(_collisionMesh,feet.x(),feet.z(),0,40,40,floor))continue;feet.y()=floor;
   if(!canReachEvent(_events[index],feet,yaw))continue;_playerPosition=feet;_playerYaw=yaw;return true;
  }
  return false;
 };
 const auto finish=[&](bool accept){for(uint i=0;i<20 && !_dialogPages.empty();++i)closeDialog(accept);};
 const auto slot=[&]()->uint{for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==108)return i;return ~0U;};
 const auto settle=[&]()->bool{for(uint i=0;i<100 && fireplaceBusy();++i)updateFireplace(100);return !fireplaceBusy();};
 const auto capture=[&](const char *name)->uint{
  Graphics::Surface layer;layer.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=fireplaceScreen(_cameraIndex,_fireplace.lit);
  if(_room==4)drawPickups(layer,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),depth,flash);else drawFireplaceMount(layer,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),depth,flash);
  uint changed=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)changed+=READ_UINT32(layer.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
  if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!out || !Image::writePNG(*out,layer))changed=0;}
  layer.free();return changed;
 };
 const Math::Vector3d corridor(100,0,-300),study(239.9546356f,.000006f,-159.877884f);
 if(!loadRoom(2,4,&corridor,0,0) || _pickups.size()!=1 || _pickups[0].item!=108 || _pickups[0].collectedBit!=38 || !stance(5))return fail("Original Wooden Mount pickup is absent or unreachable");
 uint pickupPixels=0;bool seen[256]={};for(const auto &area:_cameraRegions)if(area.enabled && area.cut<256 && !seen[area.cut]){seen[area.cut]=true;if(!loadBackground(area.cut))return false;pickupPixels+=capture(Common::String::format("wooden-mount-pickup-%u.png",area.cut).c_str());}
 if(pickupPixels<10)return fail("Original world Wooden Mount is invisible");
 interact();if(!_pendingPickup)return fail("Wooden Mount interaction has no pickup offer");finish(false);if(_progress.campaign.get(3,38) || slot()!=~0U)return fail("Cancelled Wooden Mount pickup changed ownership");
 for(uint i=0;i<5;++i)if(!_progress.inventory.add(34))return false;
 interact();finish(true);if(_progress.campaign.get(3,38) || slot()!=~0U)return fail("Full bag accepted or consumed Wooden Mount");
 _progress.inventory.remove(5);interact();finish(true);if(slot()==~0U || !_progress.campaign.get(3,38))return fail("Confirmed actual Wooden Mount pickup failed");
 const ProgressState acquired=_progress;
 if(!loadRoom(1,6) || !loadRoom(2,4,&corridor,0,0) || pickupAvailable(_pickups[0],_progress))return fail("Collected Wooden Mount respawned on return");
 const char *prefix="openre-hd-mount-puzzle-verify";auto *saves=_system->getSavefileManager();
 const auto clean=[&](){for(const char *name:{"openre-hd-mount-puzzle-verify-a.sav","openre-hd-mount-puzzle-verify-b.sav"}){saves->clearError();saves->removeSavefile(name);}};
 clean();uint mountedPixels=0;
 for(uint order=0;order<2;++order){
  _progress=acquired;if(!loadRoom(2,11,&study,0,-.15708f))return false;
  if(_pickups.size()!=3)return fail("Study's three Easy herbs are absent");
  _inventoryOpen=true;_inventorySelection=slot();useInventoryItem();
  if(_progress.campaign.get(1,144) || _progress.inventory.count(108)!=1 || !_inventoryOpen)return fail("Distant mount use consumed its item");_inventoryOpen=false;
  const auto light=[&]()->bool{if(!stance(3))return false;_inventoryOpen=true;inventoryKey(Common::KEYCODE_p);return fireplaceBusy() && settle() && _fireplace.lit;};
  if(order && !light())return fail("Fire-first puzzle could not ignite");
  if(!stance(4))return fail("Wooden Mount placement region is unreachable");
  const uint effects=_sound->effectsPlayed();
  _inventoryOpen=true;_inventorySelection=slot();useInventoryItem();
  if(!_progress.campaign.get(1,144) || _progress.inventory.count(108) || _inventoryOpen || _sound->effectsPlayed()<=effects)return fail("Actual inventory use failed to place exactly one mount with its original sound");
  if(!order){
   if(fireplaceMapAvailable(_progress) || fireplaceBusy())return fail("Unlit mount exposed a map");
   if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(1,144) || _fireplace.lit || _events[4].enabled)return fail("Unlit mounted checkpoint failed disk reload");
   if(!light())return fail("Mount-first puzzle could not ignite");
  }else{
   const float clock=_fireplaceMapClock;ProgressState ignored;if(writeProgress(_progress,"openre-hd-mount-transient",ignored))return fail("Burning mount allowed transient save");
   _focusPaused=true;updateFireplace(100);_focusPaused=false;_gameMenuOpen=true;updateFireplace(100);_gameMenuOpen=false;
   if(_fireplaceMapClock!=clock || !settle())return fail("Mount reveal ignored pause or failed to finish");
  }
  if(!fireplaceMapAvailable(_progress) || !_events[7].enabled || _events[5].enabled || _events[6].enabled || _events[4].enabled || !stance(7))return fail("Both completed actions did not expose the original map region");
  for(uint cut=0;cut<3;++cut){if(!loadBackground(cut))return false;mountedPixels+=capture(Common::String::format("wooden-mount-placed-%u-%u.png",order,cut).c_str());}
  interact();if(!_pendingFireplaceMap || !dialogChoice())return fail("Original map choice is absent");finish(false);
  if(_progress.campaign.get(3,466))return fail("Declined map was collected");for(const auto &room:_mapData.rooms)if(_progress.campaign.get(7,room.flag))return fail("Declining map granted unearned outlines");
  interact();_playerPosition=study;finish(true);if(_progress.campaign.get(3,466))return fail("Stale distant map confirmation granted ownership");if(!stance(7))return false;
  // Maps are special inventory-independent acquisitions, even with a full bag.
  for(uint i=0;i<_progress.inventory.capacity;++i)if(!_progress.inventory.slots[i].item)_progress.inventory.add(34);
  const Inventory full=_progress.inventory;interact();finish(true);
  if(!_progress.campaign.get(3,466) || !_mapOpen || _mapRegion!=0 || _mapFloor!=1 || memcmp(full.slots,_progress.inventory.slots,sizeof(full.slots)))return fail("Map did not grant its floor plan independently of bag capacity");
  uint revealed=0;for(const auto &room:_mapData.rooms){const bool owned=_progress.campaign.get(7,room.flag);if(owned!=bool(room.acquisitionMask&4))return fail("Map reward revealed the wrong source room mask");revealed+=owned;}
  if(revealed!=26)return fail("Original Mansion2F map mask differs");
  if(ConfMan.hasKey("hd_transition_capture")){Graphics::Surface image;image.create(kSceneWidth, kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());drawMap(image);Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("wooden-mount-map-%u.png",order))).createWriteStream());bool ok=out && Image::writePNG(*out,image);image.free();if(!ok)return false;}
  mapKey(Common::KEYCODE_ESCAPE);if(!saveProgress(prefix))return false;_progress.startChris();
  if(!loadProgress(prefix) || !_progress.campaign.get(3,466) || !_progress.campaign.get(1,144) || _events[7].enabled || fireplaceMapAvailable(_progress))return fail("Completed map reward did not persist through disk reload");
  if(!loadRoom(1,6) || !loadRoom(2,11,&study,0,0) || capture("wooden-mount-collected.png") || interactFireplaceMap())return fail("Map or placed mount respawned after collection");
 }
 if(mountedPixels<20)return fail("Original placed mount mesh is invisible");
 for(uint difficulty=0;difficulty<4;++difficulty){_progress.startChris(difficulty);if(!loadRoom(2,11,&study,0,0) || _pickups.size()!=(difficulty==0 || difficulty==3 ? 3U : 1U))return fail("Study herbs ignore original difficulty masks");}
 clean();debug("HD Wooden Mount puzzle: PASS: actual r204pickup/fullbag/cancel/revisit (%u pixels), both item108/lighter orders, source i130p placement (%u pixels), saved unlit mount,120-unit reveal pause/save gate, original map choice/cancel/stale refusal, fullbag special item302, exact26-room bank7mask, automatic map and complete disk/revisit persistence, four study herb profiles; room arrivals/reserve bag filler are isolated fixtures, not complete campaign traversal",pickupPixels,mountedPixels);return true;
}
} }
