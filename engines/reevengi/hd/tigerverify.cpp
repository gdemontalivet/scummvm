/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/debug.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyTiger(){
 const auto fail=[&](const char *text){warning("HD tiger detail: %s",_status.c_str());_status=text;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_gameMenuOpen=false;_automaticCamera=true;_roomMode=true;
 const auto finish=[&](bool accept){for(uint i=0;i<20 && !_dialogPages.empty();++i)closeDialog(accept);};
 const auto stance=[&](uint index){const auto &area=_events[index];Math::Vector3d center;float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
  for(auto v:area.polygon){center+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);left=MIN(left,v.getX());right=MAX(right,v.getX());top=MIN(top,v.getY());bottom=MAX(bottom,v.getY());}
  for(float x=left-70;x<=right+70;x+=10)for(float z=top-70;z<=bottom+70;z+=10){float y;if(!floorHeight(_collisionMesh,x,z,0,40,40,y))continue;_playerPosition=Math::Vector3d(x,y,z);_playerYaw=atan2f(center.x()-x,center.z()-z);if(canReachEvent(area,_playerPosition,_playerYaw) && (index<4 || currentInteraction()==int(index)))return true;}return false;
 };
 const auto capture=[&](const char *name)->uint{Graphics::Surface frame;frame.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=_cameraIndex;RoomProjection projection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight);drawTiger(frame,projection,depth,flash);drawPickups(frame,projection,depth,flash);uint changed=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)changed+=READ_UINT32(frame.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
  if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!out || !Image::writePNG(*out,frame))changed=0;}frame.free();return changed;};
 const auto settle=[&](){for(uint i=0;i<120 && tigerBusy();++i)updateTiger(100);return !tigerBusy();};
 uint pixels=0;const Math::Vector3d entry(85.42099f,0,89.567276f);
 for(uint difficulty=0;difficulty<4;++difficulty){_progress.startChris(difficulty);_progress.campaign.set(1,69);if(!_progress.collectPickup(73,1,130) || !loadRoom(1,13,&entry))return false;
  if(!_tiger.loaded || _pickups.size()!=2 || tigerOpenSide(_progress) || _events[4].enabled)return fail("Original tiger statue or reward gates are absent");
  if(difficulty==0){for(uint cut=0;cut<2;++cut){if(!loadBackground(cut))return false;pixels+=capture(Common::String::format("tiger-before-%u.png",cut).c_str());}if(!pixels)return fail("Tiger statue has no visible pixels");}
  if(!stance(3))return fail("Tiger inscription is unreachable");interact();if(!_tiger.inspect || _dialogPages.empty())return fail("Tiger inscription did not open");finish(true);if(!_progress.campaign.get(1,0))return fail("Tiger inspection flag was not retained");
  for(uint gem:{73U,74U}){
   if(gem==74 && !_progress.inventory.add(74))return fail("Cannot prepare isolated Yellow Gemstone fixture");
   const uint area=gem==73 ? 1:2,collected=gem==73 ? 321:345,reward=gem==73 ? 18:93,quantity=gem==73 ? 6:1;
   if(!stance(area))return fail("Tiger gemstone region is unreachable");_inventoryOpen=true;for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==gem)_inventorySelection=i;
   useInventoryItem();if(_tiger.pendingGem!=gem)return fail("Gemstone did not open original eye use confirmation");finish(false);if(_progress.inventory.count(gem)!=1)return fail("Cancel consumed gemstone");
   _inventoryOpen=true;useInventoryItem();finish(true);if(_progress.inventory.count(gem) || !tigerBusy())return fail("Gemstone insertion did not start statue turn");
   const float frame=_tiger.frame;_focusPaused=true;if(updateTiger(100) || _tiger.frame!=frame || updatePlayer(100))return fail("Turning statue advanced while focus-paused");_focusPaused=false;
   if(!settle() || tigerOpenSide(_progress)!=gem || !pickupAvailable(_pickups[gem==73 ? 0:1],_progress))return fail("Statue turn did not reveal correct reward");
   if(difficulty==0 && (!loadBackground(1) || !capture(gem==73 ? "tiger-blue-open.png":"tiger-yellow-open.png")))return fail("Open statue or reward is invisible");
   if(!stance(gem==73 ? 4:7))return fail("Tiger reward is unreachable");interact();if(!_pendingPickup)return fail("Tiger reward did not open take confirmation");finish(false);if(_progress.campaign.get(3,collected))return fail("Decline consumed reward");
   const auto bag=_progress.inventory;while(_progress.inventory.add(34)){}interact();finish(true);if(_progress.campaign.get(3,collected))return fail("Full inventory consumed reward");_progress.inventory=bag;
   const char *prefix="hd-tiger-verify";if(!saveProgress(prefix) || !loadProgress(prefix) || tigerOpenSide(_progress)!=gem)return fail("Uncollected open reward did not survive disk reload");
   if(!stance(gem==73 ? 4:7))return fail("Reloaded tiger reward is unreachable");interact();finish(true);if(_progress.inventory.count(reward)!=quantity || !_progress.campaign.get(3,collected))return fail("Tiger reward was not collected exactly once");
   updateTiger(1);if(!settle() || tigerOpenSide(_progress) || _tiger.yaw!=0)return fail("Tiger failed to return after reward collection");
   if(!saveProgress(prefix) || !loadProgress(prefix) || tigerOpenSide(_progress) || _progress.inventory.count(gem) || _progress.inventory.count(reward)!=quantity)return fail("Closed statue/consumed gem/reward changed on reload");
   for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
  }
  debug("HD tiger: difficulty%u source Blue/shells6, Yellow/MO Disk1, statue turn/return, inspect/cancel/full/selected use and actual disk reload PASS",difficulty);
 }
 debug("HD tiger: PASS all4 difficulties; %u visible original statue pixels. Later Yellow Gemstone uses an isolated inventory fixture; Red/snake trap remains unimplemented.",pixels);return true;
}
} }
