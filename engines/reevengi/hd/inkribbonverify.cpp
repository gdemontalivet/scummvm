/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyInkRibbons(){
 const auto fail=[&](const char *text){warning("HD Ink Ribbons detail: %s",_status.c_str());_status=text;return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_gameMenuOpen=false;_automaticCamera=true;_roomMode=true;
 const auto enter=[&](uint stage,uint room){Common::File file;ArcIndex archive;SceneMesh collision;const Common::String stem=Common::String::format("r%u%02x",stage,room);
  if(!file.open(Common::FSNode(ConfMan.getPath("path").join(Common::String::format("nativePC/arc/room/st%02u/%s.arc",stage,stem.c_str())))) || !archive.load(file,_status))return false;
  for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==Common::String::format("room\\sbc\\st%02u\\%s\\%s",stage,stem.c_str(),stem.c_str())){Common::Array<byte> data;if(!archive.readEntry(file,i,data,_status) || !decodeCollisionMesh(data,collision,_status))return false;break;}
  for(const auto &face:collision.triangles){auto center=(collision.vertices[face.vertex[0]]+collision.vertices[face.vertex[1]]+collision.vertices[face.vertex[2]])/3;float ground;if(floorHeight(collision,center.x(),center.z(),center.y(),40,40,ground)){const Math::Vector3d feet(center.x(),ground,center.z());return loadRoom(stage,room,&feet);}}return false;
 };
 const auto finish=[&](bool accept){for(uint i=0;i<32 && !_dialogPages.empty();++i)closeDialog(accept);};
 const uint rooms[]={15,22,9,2,17},bits[]={178,211,187,67,201};uint totalPixels=0;
 const char *prefix="openre-hd-ink-ribbon-verify";auto *saves=_system->getSavefileManager();const auto cleanup=[&](){for(const char *name:{"openre-hd-ink-ribbon-verify-a.sav","openre-hd-ink-ribbon-verify-b.sav"}){saves->clearError();saves->removeSavefile(name);}};cleanup();
 for(uint profile=0;profile<5;++profile){const uint stage=profile==2 ? 2:1,room=rooms[profile];_progress.startChris();if(!enter(stage,room))return false;
  int selected=-1;for(uint i=0;i<_pickups.size();++i)if(_pickups[i].item==68 && _pickups[i].collectedBit==bits[profile])selected=i;if(selected<0)return fail("Recovered mansion ribbon bundle absent");const auto ribbon=_pickups[selected];
  for(uint difficulty=0;difficulty<4;++difficulty){Common::Array<RoomPickup> sample;if(!appendInkRibbonPickups(stage,room,_events,difficulty,sample,_status))return false;const bool expected=profile==0 ? (difficulty==0 || difficulty==3):profile==1 ? difficulty!=2:true;if(sample.size()!=(expected ? 1U:0U))return fail("Ink Ribbon difficulty mask differs");}
  uint pixels=0;bool used[256]={};for(const auto &region:_cameraRegions)if(region.enabled)used[region.cut]=true;
  for(uint cut=0;cut<_cameras.size();++cut)if(used[cut] || int(cut)==ribbon.searchCut){_searchedPickup=int(cut)==ribbon.searchCut ? selected:-1;if(!loadBackground(cut))return false;Graphics::Surface before,after;before.copyFrom(_background);after.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=cut;
   const auto state=_progress;for(const auto &p:_pickups)if(p.item!=68)_progress.campaign.set(3,p.collectedBit);drawPickups(before,RoomProjection(_cameras[cut], kSceneWidth, kSceneHeight),depth,flash);_progress.campaign.set(3,ribbon.collectedBit);depth=_roomDepth;drawPickups(after,RoomProjection(_cameras[cut], kSceneWidth, kSceneHeight),depth,flash);_progress=state;
   uint changed=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)changed+=READ_UINT32(before.getBasePtr(x,y))!=READ_UINT32(after.getBasePtr(x,y));if(ribbon.searchCut>=0 && int(cut)!=ribbon.searchCut && changed)return fail("Searched ribbon leaked into a walking view");pixels+=changed;
   if(changed && ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("ink-ribbon-r%u%02x-%02u.png",stage,room,cut))).createWriteStream());if(!out || !Image::writePNG(*out,before)){before.free();after.free();return false;}}
   before.free();after.free();
  }
  _searchedPickup=-1;
  if(!pixels)return fail("Ink Ribbon model is invisible in all of its allowed views");totalPixels+=pixels;
  const auto &area=_events[ribbon.event];float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;for(const auto &p:area.polygon){left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY());}bool reached=false;
  for(float x=left-40;x<=right+40 && !reached;x+=10)for(float z=top-40;z<=bottom+40 && !reached;z+=10){float y;if(!floorHeight(_collisionMesh,x,z,area.floor*50,40,40,y))continue;Math::Vector3d feet(x,y,z);moveInRoom(_collisionMesh,feet,Math::Vector3d());_playerPosition=feet;_playerYaw=atan2f(ribbon.position.x()-feet.x(),ribbon.position.z()-feet.z());reached=currentInteraction()==int(ribbon.event);}
  if(!reached)return fail("Ink Ribbon interaction has no supported floor stance");
  if(!loadBackground(selectCamera(_cameraRegions,_playerPosition,_cameraIndex)))return false;
  const auto inspect=[&](){const uint beforeCut=_cameraIndex,effects=_sound->effectsPlayed();interact();if(ribbon.searchCut<0)return _pendingPickup && _pendingWorldPickup==selected;
   if(_searchedPickup!=selected || _cameraIndex!=uint(ribbon.searchCut) || !_dialogPages.empty() || _pendingPickup || _sound->effectsPlayed()!=effects+1)return false;
   const auto position=_playerPosition;const float timer=_searchedTimer;_keys[0]=true;
   const bool locked=updatePlayer(100) || updateEnemies(100) || updateCameraPan(100);_keys[0]=false;
   Common::Event key;key.type=Common::EVENT_KEYDOWN;key.kbd.keycode=Common::KEYCODE_i;uint32 last=_system->getMillis();handleInputEvent(key,last);
   if(locked || _inventoryOpen || (position-_playerPosition).length()>.001f)return false;
   _paused=true;const bool pauseChanged=updateSearchedPickup(100);_paused=false;if(pauseChanged || _searchedTimer!=timer)return false;
   _keys[0]=true;_focusPaused=true;const bool frozen=updateSearchedPickup(100) || updatePlayer(100) || updateEnemies(100) || updateCameraPan(100);_focusPaused=false;_keys[0]=false;
   if(frozen || _searchedTimer!=timer || (position-_playerPosition).length()>.001f)return false;
   for(uint tick=0;tick<6;++tick)updateSearchedPickup(100);if(_pendingPickup || !_dialogPages.empty())return false;
   updateSearchedPickup(100);return _searchedReturnCut==int(beforeCut) && _pendingPickup && _pendingWorldPickup==selected && !_dialogPages.empty();};
  const uint returnCut=_cameraIndex;
  if(ribbon.searchCut>=0){const uint effects=_sound->effectsPlayed();_pickups[selected].searchCut=_cameras.size();const bool started=beginSearchedPickup(selected);_pickups[selected].searchCut=ribbon.searchCut;
   if(started || _searchedPickup>=0 || _cameraIndex!=returnCut || _sound->effectsPlayed()!=effects || _progress.inventory.count(68))return fail("Invalid search camera changed live state");}

  if(!inspect())return fail("Search close-up, cue, wait20 or pickup prompt differs");finish(false);if(_searchedPickup>=0 || _cameraIndex!=returnCut)return fail("Cancelled search did not restore walking camera");if(_progress.inventory.count(68) || _progress.campaign.get(3,ribbon.collectedBit))return fail("Declining consumed ribbon bundle");
  const auto initial=_progress;for(uint item:{3U,6U,17U,18U,34U})_progress.inventory.add(item);if(!inspect())return fail("Repeated pickup search failed");finish(true);if(_progress.inventory.count(68) || _progress.campaign.get(3,ribbon.collectedBit))return fail("Full bag consumed ribbon bundle");
  _progress=initial;if(!inspect())return fail("Repeated pickup search failed");finish(true);if(_progress.inventory.count(68)!=3 || !_progress.campaign.get(3,ribbon.collectedBit))return fail("Ribbon bundle did not grant exactly three");
  if(!_progress.useInkRibbon() || _progress.inventory.count(68)!=2 || _progress.saveCount!=1)return fail("Acquired ribbon was unusable for saving");
  if(!saveProgress(prefix) || !loadProgress(prefix)){cleanup();return false;}cleanup();if(_progress.inventory.count(68)!=2 || pickupAvailable(ribbon,_progress) || _progress.saveCount!=1)return fail("Consumed bundle respawned on save/load");
  debug("HD Ink Ribbon room: r%u%02x %u visible pixels, collected%u,3 acquired/1 spent/2 saved; all4 difficulty masks",stage,room,pixels,ribbon.collectedBit);
 }
 debug("HD Ink Ribbons: PASS five original mansion bundles/20 difficulty profiles, %u visible model pixels, floor reach/cancel/fullbag/take/spend/disk/no respawn; two original open-drawer close-ups/cue3a/wait20/gameplay locks/pause/focus/invalid-camera refusal/return",totalPixels);return true;
}
} }
