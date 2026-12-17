/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyCorridorCabinets(){
 const auto fail=[&](const char *text){warning("HD corridor cabinet failure: %s; %s",text,_status.c_str());_status=text;return false;};
 const ProgressState original=_progress;const CampaignRandom random=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const auto feet=_playerPosition;const float yaw=_playerYaw;
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;
 const auto capture=[&](const char *name){if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());return out && Image::writePNG(*out,_scene);};
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String("openre-corridor-moving-verify")+suffix);
 _progress.startChris();const Math::Vector3d entry(-759.0000610351562f,0,474.4494323730469f);
 if(!loadRoom(1,8,&entry,0,0) || !_corridor.loaded || _pickups.size()!=2 || _pickups[0].item!=17 || _pickups[1].item!=112)return fail("Original corridor cabinet/hidden pickup bindings are absent");
 if(_collisionMesh.triangles.size()!=_corridor.baseCollision.triangles.size()+20)return fail("Two cupboard collision bodies were not installed");
 if(_corridor.opaque.triangles.empty() || _corridor.glass.triangles.empty() || _corridor.opaque.triangles.size()+_corridor.glass.triangles.size()!=_corridor.cabinet.mesh.triangles.size())return fail("Original cupboard glass/wood partitions are absent");
 uint authoredBlend=0,partialTexels=0,normalMaps=0,specularMaps=0,reflectionMaps=0;for(const auto &material:_corridor.cabinet.materials){
  const bool originalBlend=(material.definition.blendState>>12)==0x23baf;if(material.sourceAlphaBlend!=originalBlend)return fail("Cupboard blend selection differs from its original MRL");authoredBlend+=originalBlend;
  normalMaps+=material.normalMap>=0;specularMaps+=material.specularMap>=0;reflectionMaps+=material.environmentMap>=0;
  if(originalBlend && material.opacityScale!=.3f)return fail("Cabinet thin-glass profile is absent");
 }
 for(uint t=0;t<_corridor.cabinet.textures.size();++t){bool glass=false;for(const auto &material:_corridor.cabinet.materials)glass|=material.sourceAlphaBlend && material.texture==int(t);if(glass)for(uint32 pixel:_corridor.cabinet.textures[t].pixels)partialTexels+=(pixel>>24)>0 && (pixel>>24)<255;}
 if(normalMaps<4 || specularMaps<4 || !reflectionMaps)return fail("Cabinet authored normal/mask/reflection textures are unbound");
 debug("HD cabinet surface: PASS %u normal/%u BC4 mask/%u reflection material bindings; original maps, native polished response and thin tint",normalMaps,specularMaps,reflectionMaps);
 if(!authoredBlend || !partialTexels)return fail("Original cupboard alpha materials/texels are absent");
 for(const auto &pickup:_pickups)if(corridorPickupVisible(pickup))return fail("Covered item is already exposed");
 const uint views=_cameras.size();uint pixels=0,witnessCut=0,witnessPixels=0,glassPixels=0,partialPixels=0,opaqueCacheHits=0;for(uint view=0;view<views;++view){
  if(!loadBackground(view))return false;Graphics::Surface layer;layer.copyFrom(_background);auto depth=_roomDepth;
  const RoomProjection projection(_cameras[view], kSceneWidth, kSceneHeight);ActorFlash flash;
  // Opaque furniture stays cacheable; its cached colour/depth must match the
  // live path exactly even though the same model also contains glass.
  Graphics::Surface opaque;opaque.copyFrom(_background);auto opaqueZ=_roomDepth;_staticRaster.enabled=false;drawCorridorCabinets(opaque,projection,opaqueZ,flash,kCabinetOpaque);_staticRaster.enabled=true;
  drawCorridorCabinets(layer,projection,depth,flash,kCabinetOpaque);const uint hits=_staticRaster.hits;
  layer.copyFrom(_background);depth=_roomDepth;drawCorridorCabinets(layer,projection,depth,flash,kCabinetOpaque);opaqueCacheHits+=_staticRaster.hits-hits;
  for(uint i=0;i<depth.size();++i)if(depth[i]!=opaqueZ[i] || READ_UINT32(layer.getBasePtr(i % kSceneWidth,i / kSceneWidth))!=READ_UINT32(opaque.getBasePtr(i % kSceneWidth,i / kSceneWidth)))return fail("Cached cupboard wood differs from its live raster");
  drawCorridorCabinets(layer,projection,depth,flash,kCabinetGlass);
  uint visibleGlass=0;for(uint i=0;i<depth.size();++i)if(READ_UINT32(layer.getBasePtr(i % kSceneWidth,i / kSceneWidth))!=READ_UINT32(opaque.getBasePtr(i % kSceneWidth,i / kSceneWidth))){++visibleGlass;partialPixels+=depth[i]==opaqueZ[i];}glassPixels+=visibleGlass;
  // An actor/foreground plane in front of the panes must survive unchanged.
  Graphics::Surface foreground;foreground.copyFrom(layer);auto foregroundZ=depth;for(float &z:foregroundZ)z=0;drawCorridorCabinets(foreground,projection,foregroundZ,flash,kCabinetGlass);
  for(uint i=0;i<depth.size();++i)if(foregroundZ[i]!=0 || READ_UINT32(foreground.getBasePtr(i % kSceneWidth,i / kSceneWidth))!=READ_UINT32(layer.getBasePtr(i % kSceneWidth,i / kSceneWidth)))return fail("Cupboard glass covers nearer actors/foreground");foreground.free();opaque.free();
  if(!capture(Common::String::format("corridor-glass-cut%u.png",view).c_str()))return false;
  uint visible=0;for (int y = 0; y < int(kSceneHeight); ++y)for (int x = 0; x < int(kSceneWidth); ++x)visible+=READ_UINT32(layer.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));pixels+=visible;if(visible>witnessPixels){witnessPixels=visible;witnessCut=view;}layer.free();
 }
 if(!glassPixels || !partialPixels || !opaqueCacheHits)return fail("Cupboard glass blending or opaque raster reuse was not exercised");
 debug("HD corridor glass: PASS %u original alpha materials/%u partial texture texels, %u wood/%u glass triangles; %u glass pixels/%u preserve background depth across %u views; %u opaque cache hits, nearer foreground preserved",authoredBlend,partialTexels,_corridor.opaque.triangles.size(),_corridor.glass.triangles.size(),glassPixels,partialPixels,views,opaqueCacheHits);
 if(!pixels || !loadBackground(witnessCut) || !capture("corridor-cabinets-before.png"))return fail("Original cabinet meshes are not visible");
 while(_progress.inventory.add(34)){}
 uint updates=0;
 for(uint index=0;index<2;++index){
  const uint pickupIndex=index ? 0 : 1;const auto pickup=_pickups[pickupIndex];const auto start=_corridor.positions[index];const auto b=corridorCabinetBody(index);
  bool moved=false;
  const uint directions[2][4]={{1,3,2,4},{2,4,1,3}};
  for(uint trial=0;trial<4 && !moved;++trial){
   cancelShelfPush();_corridor.positions[index]=start;buildCorridorCollision(_corridor,_collisionMesh);
   const uint direction=directions[index][trial];const Math::Vector3d normal=direction==1 ? Math::Vector3d(1,0,0) : direction==2 ? Math::Vector3d(0,0,1) : direction==3 ? Math::Vector3d(-1,0,0) : Math::Vector3d(0,0,-1);
   _playerPosition=start+b.center+normal*((direction==1 || direction==3 ? b.halfX : b.halfZ)+30);_playerPosition.y()=0;
   float ground;if(!floorHeight(_corridor.baseCollision,_playerPosition.x(),_playerPosition.z(),0,10,10,ground))continue;_playerPosition.y()=ground;
   const float headings[]={0,float(-M_PI/2),float(M_PI),float(M_PI/2),0};_playerYaw=headings[direction];_motionIndex=0;_motionFrame=0;_knife=KnifeState();_knifeInput=KnifeInput();_handgun=HandgunState();memset(_keys,0,sizeof(_keys));
   if(corridorCabinetContact(index,start,_playerPosition,_playerYaw)!=direction)continue;
   uint floors=0;const auto center=start+b.center;
   for(float x:{-b.halfX*.8f,b.halfX*.8f})for(float z:{-b.halfZ*.8f,b.halfZ*.8f}){float y;if(floorHeight(_corridor.baseCollision,center.x()+x,center.z()+z,0,10,10,y))++floors;}
   debug("HD corridor trial%u/%u: direction%u, floor corners%u, clear%d, player%.2f %.2f",index,trial,direction,floors,corridorCabinetStepClear(_corridor,index,normal*-1),_playerPosition.x(),_playerPosition.z());
   // Press against the actual cabinet and use the normal player updater.
   _keys[0]=true;
   for(uint tick=0;tick<700 && (_corridor.positions[index]-start).length()<125;++tick){
    updatePlayer(33);++updates;
    if(tick==70){
     const auto position=_corridor.positions[index];_inventoryOpen=true;updatePlayer(100);_inventoryOpen=false;_focusPaused=true;updatePlayer(100);_focusPaused=false;
     if(_corridor.positions[index]!=position)return fail("Cabinet moved through modal/focus pause");
     ProgressState saved;if(_corridor.pushing.active() && writeProgress(_progress,"openre-corridor-moving-verify",saved))return fail("An active cabinet push was saved without its transient state");
    }
   }
   _keys[0]=false;for(uint tick=0;tick<150 && _corridor.pushing.active();++tick)updatePlayer(33);
   debug("HD corridor trial result: moved%.3f, exposed%d",(_corridor.positions[index]-start).length(),corridorPickupVisible(pickup));
   moved=(_corridor.positions[index]-start).length()>90 && corridorPickupVisible(pickup);
  }
  if(!moved){warning("HD corridor push detail: cabinet%u start%.2f %.2f now%.2f %.2f, player%.2f %.2f, contact%u phase%u",index,start.x(),start.z(),_corridor.positions[index].x(),_corridor.positions[index].z(),_playerPosition.x(),_playerPosition.z(),corridorCabinetContact(index,_corridor.positions[index],_playerPosition,_playerYaw),_corridor.pushing.phase);return fail("Normal push controls could not uncover the hidden item");}
  if(!capture(index ? "corridor-ammo-uncovered.png" : "corridor-dagger-uncovered.png"))return false;
  // Walk back into the vacated floor pickup region through normal collision.
  _knifeInput=KnifeInput();memset(_keys,0,sizeof(_keys));
  for(uint tick=0;tick<400 && !canReachEvent(_events[pickup.event],_playerPosition,_playerYaw);++tick){
   const auto toward=pickup.position-_playerPosition;_playerYaw=atan2f(toward.x(),toward.z());_keys[0]=true;updatePlayer(33);
  }_keys[0]=false;
  if(!canReachEvent(_events[pickup.event],_playerPosition,_playerYaw))return fail("Player cannot walk into the uncovered pickup area");
  interact();if(!_pendingPickup || _pendingWorldPickup!=int(pickupIndex))return fail("Uncovered item cannot be inspected");closeDialog(false);if(_progress.campaign.get(3,pickup.collectedBit))return fail("Declining collected a hidden item");
  interact();closeDialog(true);
  if(index){
   if(_progress.campaign.get(3,192) || _progress.inventory.count(17))return fail("Full inventory accepted hidden ammunition");
   closeDialog(false);bool removed=false;for(uint slot=0;slot<_progress.inventory.capacity && !removed;++slot)if(_progress.inventory.slots[slot].item==34)removed=_progress.inventory.remove(slot,1);
   if(!removed)return fail("Cannot free temporary inventory slot");interact();closeDialog(true);
   if(!_progress.campaign.get(3,192) || _progress.inventory.count(17)!=15)return fail("Hidden handgun ammunition did not transfer exactly15 rounds");
  }else if(!_progress.campaign.get(3,193) || _progress.defensiveDaggers!=1 || _progress.inventory.count(112))return fail("Hidden dagger did not enter the defensive counter with a full bag");
 }
 for(uint difficulty=0;difficulty<4;++difficulty){ProgressState profile=_progress;profile.campaign.set(3,192,false);profile.campaign.set(3,193,false);profile.supplyDifficulty=difficulty;
  if(pickupAvailable(_pickups[0],profile)!=(difficulty!=2) || !pickupAvailable(_pickups[1],profile))return fail("Hidden-item difficulty mask differs from original33/unconditional");
 }
 const char *prefix="openre-corridor-cabinet-verify";
 if(!saveProgress(prefix) || !loadProgress(prefix) || _progress.defensiveDaggers!=1 || _progress.inventory.count(17)!=15 || !_progress.campaign.get(3,192) || !_progress.campaign.get(3,193))return fail("Hidden-item progress was not restored from disk");
 for(const auto &pickup:_pickups)if(pickupAvailable(pickup,_progress))return fail("Collected hidden item respawned on room reconstruction");
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 if(!loadRoom(stage,room,&feet,cut,yaw,&original))return false;_progress=original;_campaignRandom=random;
 debug("HD corridor cabinets: PASS: original two ido011 bodies/20 collision triangles, %u views/%u changed pixels, %u actual push updates, covered/exposed items, player walk into vacated floor regions, pause/transient-save guard, cancel/full-bag dagger and ammunition, all four difficulty profiles, disk/re-entry no respawn",views,pixels,updates);return true;
}
} }
