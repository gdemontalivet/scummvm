/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/system.h"
#include "common/savefile.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyCryptMasks() {
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_automaticCamera=false;_roomMode=true;
 const auto fail=[&](const char *message){_status=message;return false;};
 _progress.startChris();_progress.campaign.set(1,49);_progress.campaign.set(3,106);
 for(uint item:{126U,127U,128U,125U})if(!_progress.inventory.add(item))return fail("Crypt diagnostic inventory setup failed");
 const Math::Vector3d spawn(-657,0,-4000);
 if(!loadRoom(1,11,&spawn,10,0))return false;
 const auto capture=[&](const Common::String &name,uint cut){
  if(!loadBackground(cut))return false;
  Graphics::Surface screen;screen.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=cut;
  const RoomProjection projection(_cameras[cut], kSceneWidth, kSceneHeight);drawGraveyard(screen,projection,depth,flash);
  Graphics::Surface direct;direct.copyFrom(_background);auto liveDepth=_roomDepth;
  _staticRaster.enabled=false;drawGraveyard(direct,projection,liveDepth,flash);_staticRaster.enabled=true;
  for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)if(READ_UINT32(screen.getBasePtr(x,y))!=READ_UINT32(direct.getBasePtr(x,y)) || depth[y * kSceneWidth + x]!=liveDepth[y * kSceneWidth + x]){screen.free();direct.free();return fail("Cached crypt mask/coffin differs from live colour/depth");}
  direct.free();uint changed=0;for(uint i=0;i<depth.size();++i)changed+=depth[i]<_roomDepth[i];
  if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!out || !Image::writePNG(*out,screen)){screen.free();return false;}}
  screen.free();debug("HD crypt mask capture: %s, %u object depth pixels",name.c_str(),changed);return changed>0;
 };
 const uint frames[]={60,210,50,230};for(uint i=0;i<4;++i)if(_graveyard.coffinMotions[i].frames!=frames[i])return fail("Original coffin clip lengths differ");
 const auto initial=_graveyard.coffinPosition;
 if((initial-Math::Vector3d(-44.079f,442.769f,-4168.98f)).length()>.02f || !capture("crypt-masks-initial.png",12))return fail("Original initial suspended coffin pose differs");
 if(!_graveyard.suspension.initialized || _graveyard.chainLink.resource!="model\\ido\\ido148\\ido148")return fail("Original coffin suspension model/owner is absent");
 for(uint c=0;c<4;++c)for(uint n=0;n<9;++n)if(_graveyard.suspension.segments[c][n].pose.size()!=_graveyard.chainLink.mesh.vertices.size())return fail("One of the36 original suspension segments has no world pose");
 Graphics::Surface withChains;withChains.copyFrom(_background);auto chainDepth=_roomDepth;ActorFlash chainFlash;chainFlash.roomLights=&_roomGeometry;chainFlash.roomCut=12;
 drawGraveyard(withChains,RoomProjection(_cameras[12], kSceneWidth, kSceneHeight),chainDepth,chainFlash);
 const auto chainMesh=_graveyard.chainLink.mesh;_graveyard.chainLink.mesh=SceneMesh();
 Graphics::Surface withoutChains;withoutChains.copyFrom(_background);auto noChainDepth=_roomDepth;
 drawGraveyard(withoutChains,RoomProjection(_cameras[12], kSceneWidth, kSceneHeight),noChainDepth,chainFlash);_graveyard.chainLink.mesh=chainMesh;
 uint chainPixels=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)chainPixels+=READ_UINT32(withChains.getBasePtr(x,y))!=READ_UINT32(withoutChains.getBasePtr(x,y));
 withChains.free();withoutChains.free();if(chainPixels<100)return fail("Original coffin suspension segments produced no visible chain coverage");
 const auto beforeChains=_graveyard.suspension;const auto beforeRandom=_campaignRandom;
 _focusPaused=true;updateGraveyard(33);_focusPaused=false;
 if(_graveyard.suspension.clock!=beforeChains.clock || _graveyard.suspension.nodes[0][0]!=beforeChains.nodes[0][0])return fail("Coffin suspension advanced while focus-paused");
 if(!updateGraveyard(33) || memcmp(&_campaignRandom,&beforeRandom,sizeof(beforeRandom)))return fail("Coffin suspension did not run independently of campaign RNG");
 debug("HD crypt suspension: original ido148, four physical bone attachments/36 visible segments, %u chain pixels, focus pause and normal source clock PASS",chainPixels);
 const char *savePrefix="openre-hd-crypt-masks-verify";
 const auto cleanup=[&](){auto &manager=*_system->getSavefileManager();for(const char *suffix:{"-a.sav","-b.sav"}){manager.clearError();manager.removeSavefile(Common::String(savePrefix)+suffix);}};
 cleanup();uint stage=0;
 for(uint item:{128U,126U,125U,127U}){
  const auto *mask=cryptMaskProfile(item);const auto &area=_events[mask->useArea];bool reachable=false;
  float left=10000,right=-10000,top=10000,bottom=-10000;for(const auto &v:area.polygon){left=MIN(left,v.getX());right=MAX(right,v.getX());top=MIN(top,v.getY());bottom=MAX(bottom,v.getY());}
  for(float x=left-30;x<=right+30 && !reachable;x+=5)for(float z=top-30;z<=bottom+30 && !reachable;z+=5){
   float y;if(!floorHeight(_collisionMesh,x,z,area.floor*50+1,40,40,y))continue;
   for(uint heading=0;heading<16 && !reachable;++heading){_playerPosition=Math::Vector3d(x,y,z);_playerYaw=heading*float(M_PI/8);reachable=canReachEvent(area,_playerPosition,_playerYaw);}
  }
  if(!reachable)return fail("Crypt mask has no collision-safe item-use approach");
  uint slot=0;while(slot<_progress.inventory.capacity && _progress.inventory.slots[slot].item!=item)++slot;
  if(slot==_progress.inventory.capacity)return fail("Crypt mask disappeared before placement");
  _inventorySelection=slot;
  interact();if(_dialogPages.empty() || _cameraIndex!=mask->cut || _graveyard.mask.inspectReturn<0)return fail("Stone-face inspection uses the wrong text or camera");
  while(!_dialogPages.empty())closeDialog(true);
  const uint previous=_cameraIndex;_inventoryOpen=true;useInventoryItem();
  if(_graveyard.mask.pending!=item || _dialogPages.empty())return fail("Selected mask did not offer placement");
  closeDialog(false);if(cryptMaskCount(_progress)!=stage || _progress.inventory.count(item)!=1)return fail("Cancelled mask placement altered progress");
  _inventoryOpen=true;useInventoryItem();closeDialog(true);++stage;
  if(!_graveyard.mask.active() || cryptMaskCount(_progress)!=stage || _progress.inventory.count(item) || _cameraIndex!=mask->cut || _events[mask->useArea].enabled)return fail("Mask transaction, region gating or cut differs");
  const auto standing=_playerPosition;_keys[0]=true;const bool moved=updatePlayer(100);_keys[0]=false;
  const auto sequence=_graveyard.mask;_focusPaused=true;const bool focus=updateGraveyard(100);_focusPaused=false;
  ProgressState illegal;if(moved || focus || (standing-_playerPosition).length()>.001f || _graveyard.mask.time!=sequence.time || writeProgress(_progress,"openre-hd-crypt-mask-illegal-verify",illegal))return fail("Mask cinematic failed movement, focus or save gates");
  if(stage==2)skipCryptMask();else for(uint tick=0;tick<120 && graveyardOpening();++tick)if(!updateGraveyard(100))return false;
  if(graveyardOpening() || _cameraIndex!=previous)return fail("Coffin sequence did not settle and restore the view");
  if(!capture(Common::String::format("crypt-mask-%u-fitted.png",item),mask->cut))return false;
  uint coffinPixels=0;
  for(uint check=0;check<(stage==4 ? 4U:1U);++check){const uint view=stage==4 ? 9+check:20;
   if(!loadBackground(view))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;RoomDiffuseLighting lighting;
   if(!prepareRoomDiffuseLighting(_roomGeometry,view,0x13,lighting,_status))return false;
   drawPlayer(image,_graveyard.coffin.mesh,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),_graveyard.coffinPosition,0,depth,&_graveyard.coffin.materials,&_graveyard.coffin.textures,&_graveyard.coffinPose,nullptr,&_graveyard.coffinNormals,nullptr,0,&lighting);
   uint pixels=0;for(uint i=0;i<depth.size();++i)pixels+=depth[i]<_roomDepth[i];coffinPixels+=pixels;
   if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("crypt-coffin-stage-%u-cut-%u.png",stage,view))).createWriteStream());if(!out || !Image::writePNG(*out,image))return false;}
   image.free();debug("HD crypt coffin visibility: stage%u cut%u, %u coffin-only depth pixels",stage,view,pixels);
  }
  if(!coffinPixels)return fail("Coffin stage is invisible in its original views");
  if(stage==4 && !capture("crypt-coffin-landed-cached.png",12))return false;
  const auto settled=_graveyard.coffinPosition;const auto vertices=_graveyard.coffinPose;
  Common::Array<byte> bytes;Common::String error;ProgressState loaded;
  if(!encodeProgress(_progress,bytes,error) || !decodeProgress(bytes,loaded,error) || cryptMaskCount(loaded)!=stage)return fail("Mask flags failed the existing save schema");
  if(!saveProgress(savePrefix) || !loadProgress(savePrefix))return false;
  if((_graveyard.coffinPosition-settled).length()>.001f || vertices.size()!=_graveyard.coffinPose.size())return fail("Coffin stage changed after re-entry");
  for(uint i=0;i<vertices.size();++i)if((vertices[i]-_graveyard.coffinPose[i]).length()>.001f)return fail("Coffin bones changed after re-entry");
  auto duplicate=_progress;if(!duplicate.inventory.add(item))return fail("Duplicate-mask diagnostic setup failed");
  for(uint i=0;i<duplicate.inventory.capacity;++i)if(duplicate.inventory.slots[i].item==item && placeCryptMask(duplicate,i))return fail("Consumed mask could be placed twice");
  debug("HD crypt mask stage%u: item%u, source flag%u, coffin position %.4f %.4f %.4f",stage,item,mask->bit,settled.x(),settled.y(),settled.z());
 }
 if((_graveyard.coffinPosition-initial).length()<300 || _progress.inventory.count(53) || _progress.campaign.get(2,166) || _progress.campaign.get(3,107))return fail("Coffin did not descend or masks fabricated a boss/reward");
 cleanup();debug("HD crypt masks: PASS: all4 original item/face/flag/cut mappings, cancellation, conservation, modal/focus/save gates, clip lengths60/210/50/230, skip, fitted models, staged world-root animation and actual disk save/re-entry. Boss/reward unchanged.");return true;
}
} }
