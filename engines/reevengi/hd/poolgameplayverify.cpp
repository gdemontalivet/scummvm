/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/poolnative.h"
#include "engines/reevengi/hd/playerscript.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyPoolGameplay(){
 const auto fail=[&](const char*text){warning("HD courtyard pool detail: %s",_status.c_str());_status=text;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
 _wide=false;_roomMode=true;_customRoom=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=false;
 const auto dismiss=[&](){for(uint i=0;i<30&&!_dialogPages.empty();++i){_dialogRevealAll=true;closeDialog(true);}};
 // Stage a supported approach, then use the ordinary door owner and ADR
 // arrival. This checks room teardown/re-entry, not continuous route walking.
 const auto travel=[&](uint stage,uint room){
  for(uint i=0;i<_doors.size();++i){const auto door=_doors[i];debug("HD courtyard travel: r%u%02x ADR%u to r%u%02x floor%u enabled%u key%u page%u",_stage,_room,i,door.stage,door.room,door.floor,door.enabled,door.key,door.page);if(door.stage!=stage||door.room!=room)continue;
   float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;for(const auto&p:door.polygon){left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY());}
   const int first=door.height?door.floor:int(floorf(_collisionMesh.minimum.y()/50));
   const int end=door.height?door.floor+door.height:int(ceilf(_collisionMesh.maximum.y()/50))+1;
   for(int band=first;band<end;++band)for(float x=left-120;x<=right+120;x+=10)for(float z=top-120;z<=bottom+120;z+=10){float y;if(!floorHeight(_collisionMesh,x,z,band*50,80,80,y))continue;
    for(uint h=0;h<32;++h){_playerPosition=Math::Vector3d(x,y,z);_playerYaw=h*float(M_PI)/16;if(facingDoor(_doors,_playerPosition,_playerYaw)==int(i)){useDoor();debug("HD courtyard travel result: r%u%02x pool%u dialog%u notice=%s",_stage,_room,bool(_poolNative),_dialogPages.size(),_notice.c_str());return _stage==stage&&_room==room;}}
   }
  }return false;
 };
 const auto stance=[&](){
  const auto&a=_events[4];float minx=1e6f,maxx=-1e6f,minz=1e6f,maxz=-1e6f;
  for(const auto&p:a.polygon){minx=MIN(minx,p.getX());maxx=MAX(maxx,p.getX());minz=MIN(minz,p.getY());maxz=MAX(maxz,p.getY());}
  for(float x=minx-50;x<=maxx+50;x+=10)for(float z=minz-50;z<=maxz+50;z+=10){float y;if(!floorHeight(_collisionMesh,x,z,500,60,60,y))continue;
   for(uint h=0;h<32;++h){_playerPosition=Math::Vector3d(x,y,z);_playerYaw=h*float(M_PI)/16;if(canReachEvent(a,_playerPosition,_playerYaw))return true;}}
  return false;
 };
 const auto capture=[&](uint cut,const char*name,uint&pixels){
  if(!loadBackground(cut))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;Graphics::Surface base;base.copyFrom(image);
  // Measure the production water pass itself. drawPool now also submits
  // the original lift, whose visible pixels remain when the water drains.
  RoomProjection projection(_cameras[cut], kSceneWidth, kSceneHeight);_poolNative->drawWater(image,projection,depth);
  pixels=0;for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x)pixels+=READ_UINT32(base.getBasePtr(x,y))!=READ_UINT32(image.getBasePtr(x,y));base.free();
  bool ok=true;if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out&&Image::writePNG(*out,image);}image.free();return ok;
 };
 uint cycles=0,visibleViews=0;
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();
  if(!character){if(!_progress.inventory.add(6))return false;_progress.equippedWeapon=6;}else _progress.equippedWeapon=0;
  if(!_progress.inventory.add(60))return fail("Cannot prepare a carried square crank");
  // Actual r300 ADR1 arrival into the courtyard.
  const Math::Vector3d entry(1704.6666259765625f,500,-333.6502380371094f);
  if(!loadRoom(3,1,&entry,1,0)||!_poolNative)return fail("Ordinary courtyard room did not initialize");
  debug("HD courtyard water mesh: %u vertices/%u triangles",_poolNative->_water.vertices.size(),_poolNative->_water.triangles.size());
  for(const auto&p:_poolNative->_water.vertices)debug("HD courtyard water vertex: %.4f %.4f %.4f",p.x(),p.y(),p.z());
  const uint filledTriangles=_collisionMesh.triangles.size();
  if(_progress.campaign.get(1,44)||_poolNative->_viewDrained)return fail("Fresh courtyard starts drained");
  const uint beforeViews=visibleViews;
  for(uint cut:{0U,1U,2U,3U,7U}){uint pixels=0;const auto name=Common::String::format("pool-c%u-filled-%u.png",character,cut);if(!capture(cut,name.c_str(),pixels))return false;debug("HD courtyard water cut%u: %u pixels",cut,pixels);visibleViews+=pixels>50;}
  if(visibleViews==beforeViews)return fail("Filled pool has no visible original water surface");
  if(!stance())return fail("Crank has no supported ordinary interaction stance");
  if(!loadBackground(selectCamera(_cameraRegions,_playerPosition,_cameraIndex)))return false;
  if(!_sound->roomCue(0x40)||!_sound->roomCue(0x14))return fail("Original courtyard crank/refill sounds are unavailable");
  const auto bag=_progress.inventory;const uint health=_progress.health;const auto rng=_campaignRandom;
  if(usePoolCrank(61)||poolBusy())return fail("Wrong crank operated the pool");
  uint slot=0;while(slot<_progress.inventory.capacity&&_progress.inventory.slots[slot].item!=60)++slot;
  _inventoryOpen=true;_inventorySelection=slot;useInventoryItem();
  if(!poolBusy()||!playerScriptOwned()||_inventoryOpen)return fail("Actual inventory Use did not start the courtyard crank");
  const auto clock=_playerScript->motion.clockSteps;_focusPaused=true;updateGameplayStep(100);_focusPaused=false;
  if(_playerScript->motion.clockSteps!=clock||_progress.campaign.get(1,44))return fail("Crank advanced while focus-paused");
  if(saveProgress("openre-pool-mid-action"))return fail("Transient crank action was saved");
  uint ticks=0;while(poolBusy()&&ticks++<1200){updateGameplayStep(33);
   if(ticks==20&&ConfMan.hasKey("hd_transition_capture")){
    draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("pool-c%u-cranking.png",character))).createWriteStream());const bool ok=out&&Image::writePNG(*out,image);image.free();if(!ok)return false;
   }
  }
  if(poolBusy()||playerScriptOwned()||_poolNative->_failed||!_progress.campaign.get(1,44)||_collisionMesh.triangles.size()>=filledTriangles){debug("HD courtyard stop: ticks%u phase%u action%u repeats%d busy%d script%d failed%d water%d collision%u/%u clock%.3f",ticks,_poolNative->_phase,_poolNative->_action.script.phase1438,_poolNative->_action.repeats1D60,poolBusy(),playerScriptOwned(),_poolNative->_failed,_progress.campaign.get(1,44),_collisionMesh.triangles.size(),filledTriangles,_poolNative->_clock);if(_playerScript)debug("HD courtyard motion: %u %.3f/%.3f clock%llu",_playerScript->motion.controller.motion,_playerScript->motion.controller.frame,_playerScript->motion.controller.end,(unsigned long long)_playerScript->motion.clockSteps);return fail("Crank did not drain the real room and restore control");}
  ++cycles;dismiss();
  if(_progress.health!=health||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||memcmp(rng.words,_campaignRandom.words,sizeof(rng.words)))return fail("Draining changed health, inventory or combat RNG");
  if(_poolNative->_equipment.size()||_nativeExecution.count754500(19))return fail("Courtyard retained a crank prop after control returned");
  const auto drainedFeet=_playerPosition;_keys[0]=true;for(uint i=0;i<8;++i)updatePlayer(33);_keys[0]=false;if((_playerPosition-drainedFeet).length()<1)return fail("Player remained stuck after draining");
  uint dryPixels=0;if(!capture(1,"pool-drained.png",dryPixels)||dryPixels)return fail("Water remains after draining");
  const char*prefix="openre-pool-gameplay-verify";
  if(!saveProgress(prefix)||!loadProgress(prefix)||!_poolNative||!_progress.campaign.get(1,44)||!_poolNative->_viewDrained||poolSourceCut(1)!=8)return fail("Saved drained pool did not restore its collision and camera state");
  if(!travel(3,0))return fail("Ordinary courtyard exit failed");
  if(_poolNative)return fail("Courtyard owner remained in r300");
  if(!travel(3,1))return fail("Ordinary courtyard re-entry failed");
  if(!_poolNative||!_poolNative->_viewDrained||!_progress.campaign.get(1,44)||poolSourceCut(1)!=8)return fail("Ordinary courtyard exit/re-entry lost the drained state");
  if(!stance())return fail("Refill crank interaction became unreachable");
  // The actual r300 return now constructs its original dogs and consumes
  // their startup RNG. Isolate the refill action from that room creation.
  const auto refillRandom=_campaignRandom;
  _inventoryOpen=true;_inventorySelection=slot;useInventoryItem();ticks=0;
  while(poolBusy()&&ticks++<1400)updateGameplayStep(33);
  if(poolBusy()||playerScriptOwned()||_poolNative->_failed||_progress.campaign.get(1,44)||_poolNative->_equipment.size()!=0)return fail("Reverse crank did not refill and restore control");
  ++cycles;dismiss();
  if(_progress.health!=health||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||memcmp(refillRandom.words,_campaignRandom.words,sizeof(refillRandom.words)))return fail("Refilling changed health, inventory or combat RNG");
  const auto feet=_playerPosition;_keys[0]=true;for(uint i=0;i<8;++i)updatePlayer(33);_keys[0]=false;if((_playerPosition-feet).length()<1)return fail("Player remained stuck after crank control returned");
  for(char generation:{'a','b'})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+Common::String::format("-%c.sav",generation));
 }
 debug("HD courtyard pool: PASS %u actual drain/refill actions, %u visible water views, carried-item Use, wrong-item rejection, actual shared player/prop clocks, pause/save guard, original drain movie, control return, ordinary r300 door roundtrip and disk-reloaded water/camera/collision state",cycles,visibleViews);return true;
}
} }
