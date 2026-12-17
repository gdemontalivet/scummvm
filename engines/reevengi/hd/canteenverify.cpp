/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyStorageSupplies(){
 const auto fail=[&](const char *text){warning("HD storage supplies detail: %s",_status.c_str());_status=text;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_gameMenuOpen=false;_automaticCamera=true;_roomMode=true;
 const auto finish=[&](bool accept){for(uint i=0;i<32 && !_dialogPages.empty();++i)closeDialog(accept);};
 const auto stance=[&](uint index){const auto &area=_events[index];Math::Vector3d center;float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
  for(const auto &p:area.polygon){center+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY());}
  for(float x=left-70;x<=right+70;x+=10)for(float z=top-70;z<=bottom+70;z+=10){float y;if(!floorHeight(_collisionMesh,x,z,area.floor*50,40,40,y))continue;_playerPosition=Math::Vector3d(x,y,z);_playerYaw=atan2f(center.x()-x,center.z()-z);if(currentInteraction()==int(index))return true;}return false;
 };
 const auto capture=[&](const char *name,bool menu)->bool{Graphics::Surface frame;frame.create(kSceneWidth, kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
  if(menu)drawItemBox(frame);else{frame.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=_cameraIndex;drawPickups(frame,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),depth,flash);}
  bool ok=true;if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out && Image::writePNG(*out,frame);}frame.free();return ok;
 };
 const auto settled=[&](){for(uint i=0;i<4;++i)updateItemBox(100);};
 const Math::Vector3d entry(40.2122765f,0,-192.410294f);uint visible=0;
 for(uint difficulty=0;difficulty<4;++difficulty){_progress.startChris(difficulty);if(!loadRoom(1,24,&entry))return false;
  int index=-1;for(uint i=0;i<_pickups.size();++i)if(_pickups[i].item==27)index=i;
  if(index<0 || _pickups[index].quantity || _pickups[index].event || _pickups[index].collectedBit!=68 || !stance(0))return fail("Original empty canteen binding or floor interaction differs");
  if(difficulty==0){for(uint view=0;view<_cameras.size();++view){bool used=false;for(const auto &region:_cameraRegions)used|=region.enabled && region.cut==view;if(!used)continue;
   if(!loadBackground(view))return false;Graphics::Surface a,b;a.copyFrom(_background);b.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=view;
   const auto pickups=_pickups;const auto state=_progress;for(const auto &p:_pickups)if(p.item!=27)_progress.campaign.set(3,p.collectedBit);
   drawPickups(a,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),depth,flash);_progress.campaign.set(3,68);depth=_roomDepth;drawPickups(b,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),depth,flash);_progress=state;
   uint changed=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)changed+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(b.getBasePtr(x,y));visible+=changed;a.free();b.free();
   if(changed && !capture("canteen-r118-world.png",false))return false;
  }if(!visible)return fail("Original Fuel Canteen is invisible");}
  interact();if(!_pendingPickup || _pendingWorldPickup!=index || _dialogPages.empty() || _dialogPages[0].contains("0 x"))return fail("Canteen did not offer a single-object take confirmation");finish(false);
  if(_progress.inventory.count(27) || _progress.campaign.get(3,68))return fail("Declining consumed the canteen");
  const Inventory bag=_progress.inventory;while(_progress.inventory.add(34)){}interact();finish(true);
  if(_progress.inventory.count(27) || _progress.campaign.get(3,68))return fail("Full bag consumed the canteen");_progress.inventory=bag;
  interact();finish(true);if(_progress.inventory.count(27)!=1 || _progress.fuelCanteenCharges || !_progress.campaign.get(3,68))return fail("Taking empty canteen lost ownership or invented fuel");
  if(!stance(1))return fail("Storage chest is unreachable after taking canteen");interact();if(!_boxOpen || !_progress.startingStorageInitialized)return fail("Chest did not initialize original starting supplies");
  for(uint tick=0;tick<24;++tick)updateItemBox(100);
  const uint magazines=difficulty==0 || difficulty==3 ? 15:0,ribbons=difficulty==2 ? 0:3;
  if(_progress.itemBox.count(33)!=1 || _progress.itemBox.count(17)!=magazines || _progress.itemBox.count(68)!=ribbons)return fail("Starting chest contents differ from4ee840");
  if(difficulty==0 && !capture("starting-storage-easy.png",true))return false;
  _boxPane=true;_boxSelection=0;itemBoxKey(Common::KEYCODE_RETURN);settled();itemBoxKey(Common::KEYCODE_ESCAPE);
  if(_progress.inventory.count(33)!=1 || _progress.itemBox.count(33))return fail("Starting spray could not be retrieved");
  _progress.health=100;_inventoryOpen=true;for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==33)_inventorySelection=i;useInventoryItem();_inventoryOpen=false;
  if(_progress.health!=_progress.maxHealth || _progress.inventory.count(33))return fail("Starting First Aid Spray did not fully heal and consume itself");
  openItemBox();if(!_boxOpen || _progress.itemBox.count(33))return fail("Reopening replenished the starting spray");for(uint tick=0;tick<24;++tick)updateItemBox(100);
  _boxPane=false;for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==27)_bagSelection=i;itemBoxKey(Common::KEYCODE_RETURN);settled();itemBoxKey(Common::KEYCODE_ESCAPE);
  if(_progress.inventory.count(27) || _progress.itemBox.count(27)!=1 || _progress.fuelCanteenCharges)return fail("Storage lost the empty canteen");
  const char *prefix="hd-storage-supplies-verify";
  if(!saveProgress(prefix) || !loadProgress(prefix))return false;
  for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
  if(!_progress.startingStorageInitialized || _progress.itemBox.count(33) || _progress.itemBox.count(27)!=1 || !_progress.campaign.get(3,68))return fail("Save/load duplicated spray or lost canteen");
  if(!_progress.initializeStartingStorage() || _progress.itemBox.count(33))return fail("Reload replenished the consumed spray");
  debug("HD storage supplies: difficulty%u source spray1/magazine%u/ribbons%u; live empty canteen/cancel/full/take, spray retrieval/healing, stored canteen and saved no-restock marker",difficulty,magazines,ribbons);
 }
 debug("HD storage supplies: PASS all4 source starter layouts, %u visible original canteen pixels, normal pickup/box/healing callbacks and saved ownership. Refill and corpse-burning have separate native interaction replays.",visible);return true;
}
} }
