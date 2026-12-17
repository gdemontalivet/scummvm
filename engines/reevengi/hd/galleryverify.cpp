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
bool ProbeEngine::verifyGallery(){
 const auto fail=[&](const char *text){warning("HD gallery detail: %s",_status.c_str());_status=text;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_gameMenuOpen=false;_roomMode=true;_automaticCamera=true;
 const auto finish=[&](bool accept){for(uint i=0;i<25 && !_dialogPages.empty();++i)closeDialog(accept);};
 const auto stance=[&](uint index,bool back){const auto &area=_events[index];
  if(index==4){float y;if(!floorHeight(_collisionMesh,-540,140,0,40,40,y))return false;_playerPosition=Math::Vector3d(-540,y,140);_playerYaw=float(-M_PI/2);return canReachEvent(area,_playerPosition,_playerYaw);}
  if(index>=1 && index<=3){const auto picture=galleryPicturePosition(index-1);float y;if(!floorHeight(_collisionMesh,picture.x(),back ? 85:-90,0,40,40,y))return false;_playerPosition=Math::Vector3d(picture.x(),y,back ? 85:-90);_playerYaw=back ? float(M_PI):0;return canReachEvent(area,_playerPosition,_playerYaw);}
  Math::Vector3d center;float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
  for(auto v:area.polygon){center+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);left=MIN(left,v.getX());right=MAX(right,v.getX());top=MIN(top,v.getY());bottom=MAX(bottom,v.getY());}
  for(float x=left-40;x<=right+40;x+=10)for(float z=top-60;z<=bottom+60;z+=10){if(index<=3 && (back ? z<80:z>-80))continue;float y;if(!floorHeight(_collisionMesh,x,z,0,40,40,y))continue;_playerPosition=Math::Vector3d(x,y,z);_playerYaw=atan2f(center.x()-x,center.z()-z);if(canReachEvent(area,_playerPosition,_playerYaw))return true;}return false;
 };
 const auto press=[&](uint index,bool back,bool accept){if(!stance(index,back))return false;interact();if(_gallery.dialog!=index || _dialogPages.empty())return false;finish(accept);return _dialogPages.empty();};
 const auto capture=[&](const char *name)->uint{Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=_cameraIndex;RoomProjection projection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight);drawGallery(image,projection,depth,flash);drawPickups(image,projection,depth,flash);uint changed=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)changed+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
  if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!out || !Image::writePNG(*out,image))changed=0;}image.free();return changed;};
 const auto walk=[&](const Math::Vector3d &target){for(uint step=0;step<1000;++step){auto delta=target-_playerPosition;delta.y()=0;const float distance=delta.length();if(distance<.01f)return true;delta*=MIN(5.f,distance)/distance;const auto old=_playerPosition;moveInRoom(_collisionMesh,_playerPosition,delta);if((_playerPosition-old).length()<.01f){debug("HD gallery walk blocked at%.1f/%.1f toward%.1f/%.1f",old.x(),old.z(),target.x(),target.z());return false;}}return false;};
 uint pixels=0;const Math::Vector3d entry(-500,0,-200);
 for(uint difficulty=0;difficulty<4;++difficulty){
  _progress.startChris(difficulty);if(!loadRoom(1,0x17,&entry))return false;
  if(!_gallery.loaded || _gallery.switches!=0x7e || _gallery.opened || _pickups.size()!=1 || _progress.inventory.count(128))return fail("Gallery initial state or original mask binding differs");
  Math::Vector3d blocked(-540,0,140);for(uint i=0;i<80;++i)moveInRoom(_collisionMesh,blocked,Math::Vector3d(-5,0,0));if(blocked.x()<-625)return fail("Unsolved gallery wall does not block passage");
  if(!press(1,false,false) || _gallery.switches!=0x7e)return fail("Cancel changed a gallery switch");
  if(!press(4,false,false) || _gallery.opened)return fail("Cancel opened the final wall");
  if(!press(4,false,true) || _gallery.opened || _progress.campaign.get(1,147))return fail("Wrong combination opened the wall");
  if(!press(1,false,true) || galleryColor(_gallery.switches,0)!=1)return fail("Front valiant switch did not turn orange");
  // Unsolved colors are event-local and reset on room entry, as4abe80.
  if(!loadRoom(1,0x17,&entry) || _gallery.switches!=0x7e)return fail("Unsolved gallery colors did not reset on entry");
  if(difficulty==0){for(uint cut:{0U,1U,3U,4U,5U}){if(!loadBackground(cut))return false;pixels+=capture(Common::String::format("gallery-before-%u.png",cut).c_str());}if(!pixels)return fail("Original gallery pictures are invisible");}
  // Walk both sides using the real room collision. Fixture stances alone
  // would miss switches accidentally approachable only through a wall.
  Math::Vector3d targets[3];float headings[3];for(uint i=0;i<3;++i){if(!stance(i+1,i!=0))return fail("Original picture switch stance is absent");targets[i]=_playerPosition;headings[i]=_playerYaw;}
  _playerPosition=entry;float ground;if(!floorHeight(_collisionMesh,entry.x(),entry.z(),0,40,40,ground))return false;_playerPosition.y()=ground;
  if(!walk(targets[0]))return fail("Cannot walk to the valiant's front switch");_playerYaw=headings[0];interact();finish(true);
  for(const auto &point:{Math::Vector3d(-200,0,-150),Math::Vector3d(550,0,-150),Math::Vector3d(550,0,160)})if(!walk(point))return fail("Cannot walk around the gallery partition");
  for(uint i:{2U,1U}){if(!walk(Math::Vector3d(targets[i].x(),0,160)) || !walk(targets[i]))return fail("Cannot walk to a rear picture switch");_playerYaw=headings[i];interact();finish(true);if(!walk(Math::Vector3d(targets[i].x(),0,160)))return fail("Cannot step back from a picture switch");}
  if(!gallerySolution(_gallery.switches) || !walk(Math::Vector3d(-540,0,140)))return fail("Original gallery solution or final switch walking route is unreachable");
  _playerYaw=float(-M_PI/2);interact();finish(true);
  if(!galleryBusy() || !_progress.campaign.get(1,147) || _progress.inventory.count(128))return fail("Correct final switch did not start wall movement without granting mask");
  if(difficulty==0){if(!capture("gallery-wall-start.png"))return fail("Gallery wall opening has no visible output");}
  const float time=_gallery.time;_focusPaused=true;if(updateGallery(100) || _gallery.time!=time || updatePlayer(100))return fail("Gallery wall or player moved while paused");_focusPaused=false;
  if(saveProgress("hd-gallery-busy-verify"))return fail("Gallery allowed saving a moving wall");
  for(uint i=0;i<25;++i)updateGallery(100);if(difficulty==0)capture("gallery-wall-middle.png");
  for(uint i=0;i<25;++i)updateGallery(100);if(galleryBusy())skipGallery();if(galleryBusy() || !_gallery.barrierRemoved)return fail("Original wall movement did not finish");
  Math::Vector3d crossed(-540,0,140);for(uint i=0;i<80;++i)moveInRoom(_collisionMesh,crossed,Math::Vector3d(-5,0,0));if(crossed.x()>-850)return fail("Solved gallery wall still blocks mask passage");
  if(difficulty==0){for(uint cut:{4U,5U,9U}){if(!loadBackground(cut))return false;capture(Common::String::format("gallery-open-%u.png",cut).c_str());}}
  if(!stance(7,false))return fail("Gallery Death Mask pickup is unreachable");interact();if(!_pendingPickup)return fail("Gallery Death Mask confirmation is missing");finish(false);if(_progress.campaign.get(3,323))return fail("Cancel removed the Death Mask");
  const auto bag=_progress.inventory;while(_progress.inventory.add(34)){}interact();finish(true);if(_progress.campaign.get(3,323))return fail("Full inventory removed the Death Mask");_progress.inventory=bag;
  const char *prefix="hd-gallery-verify";if(!saveProgress(prefix) || !loadProgress(prefix) || !_gallery.opened || _gallery.switches!=0x2c || !_gallery.barrierRemoved || _progress.inventory.count(128))return fail("Solved gallery changed on actual disk reload");
  if(!stance(7,false))return fail("Reloaded gallery mask is unreachable");interact();finish(true);if(_progress.inventory.count(128)!=1 || !_progress.campaign.get(3,323))return fail("Gallery mask was not acquired once");
  if(!saveProgress(prefix) || !loadProgress(prefix) || !_gallery.opened || pickupAvailable(_pickups[0],_progress) || _progress.inventory.count(128)!=1)return fail("Collected gallery mask respawned on reload");
  // Carry the normally acquired mask to its actual crypt face; other masks
  // are deliberately absent. This proves this route, not the full campaign.
  _progress.campaign.set(1,49);const Math::Vector3d crypt(320,0,-4035);if(!loadRoom(1,11,&crypt))return false;
  if(_pickups.size()!=4 || pickupAvailable(_pickups[3],_progress))return fail("Gallery-acquired mask reappeared on the graveyard side");
  if(!stance(12,false))return fail("Acquired gallery mask cannot reach its crypt face");
  for(uint slot=0;slot<_progress.inventory.capacity;++slot)if(_progress.inventory.slots[slot].item==128)_inventorySelection=slot;
  _inventoryOpen=true;useInventoryItem();finish(true);skipCryptMask();if(_progress.inventory.count(128) || !_progress.campaign.get(1,52) || cryptMaskCount(_progress)!=1)return fail("Gallery-acquired mask did not fit its original crypt face");
  for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
  debug("HD gallery: difficulty%u six-sided switches/cancel/wrong/reset, actual wall passage, mask pickup/full/disk and crypt placement PASS",difficulty);
 }
 debug("HD gallery: PASS all4 difficulties; %u original picture pixels. Wrong-answer crow flight/attack and source event scheduler remain unfinished.",pixels);return true;
}
} }
