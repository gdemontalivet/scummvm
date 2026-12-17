/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/fuelrefill.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyFuelRefills(){
 const auto fail=[&](const char *text){warning("HD kerosene detail: %s",_status.c_str());_status=text;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_gameMenuOpen=false;_automaticCamera=true;_roomMode=true;
 const auto finish=[&](bool accept){for(uint i=0;i<32 && !_dialogPages.empty();++i)closeDialog(accept);};
 const auto enter=[&](uint stage,uint room){Common::File file;ArcIndex arc;SceneMesh collision;const auto stem=Common::String::format("r%u%02x",stage,room);
  if(!file.open(Common::FSNode(ConfMan.getPath("path").join(Common::String::format("nativePC/arc/room/st%02u/%s.arc",stage,stem.c_str())))) || !arc.load(file,_status))return false;
  for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==Common::String::format("room\\sbc\\st%02u\\%s\\%s",stage,stem.c_str(),stem.c_str())){Common::Array<byte> data;if(!arc.readEntry(file,i,data,_status) || !decodeCollisionMesh(data,collision,_status))return false;}
  for(const auto &face:collision.triangles){const auto p=(collision.vertices[face.vertex[0]]+collision.vertices[face.vertex[1]]+collision.vertices[face.vertex[2]])/3;float y;if(floorHeight(collision,p.x(),p.z(),p.y(),40,40,y)){Math::Vector3d feet(p.x(),y,p.z());return loadRoom(stage,room,&feet);}}return false;
 };
 const auto stance=[&](uint event){if(event>=_events.size())return false;const auto &area=_events[event];Math::Vector3d center;float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
  for(const auto &p:area.polygon){left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY());center+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);}
  for(float x=left-70;x<=right+70;x+=10)for(float z=top-70;z<=bottom+70;z+=10){float y;if(!floorHeight(_collisionMesh,x,z,area.floor*50,50,50,y))continue;_playerPosition=Math::Vector3d(x,y,z);_playerYaw=atan2f(center.x()-x,center.z()-z);if(currentFuelRefill()==int(event))return true;}return false;
 };
 const uint stages[]={1,1,1,4,5},rooms[]={2,20,24,3,3},events[]={5,0,10,7,6};uint transfers=0,visible=0;
 for(uint tank=0;tank<5;++tank){
  _progress.startChris();if(!enter(stages[tank],rooms[tank]))return fail("Could not load the original fuel room");
  if(!_fuelSupplyScene.loaded || _fuelSupplyScene.model.resource!="model\\item\\i134\\i134p")return fail("Original kerosene model is absent");
  uint bestPixels=0;Graphics::Surface best;
  for(uint cut=0;cut<_cameras.size();++cut){bool used=false;for(const auto &region:_cameraRegions)used|=region.enabled && region.cut==cut;if(!used)continue;
   if(!loadBackground(cut))return false;Graphics::Surface frame;frame.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=cut;
   drawFuelSupply(frame,RoomProjection(_cameras[cut], kSceneWidth, kSceneHeight),depth,flash);uint pixels=0;
   for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)pixels+=READ_UINT32(frame.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
   if(pixels>bestPixels){bestPixels=pixels;best.copyFrom(frame);}frame.free();
  }
  if(!bestPixels)return fail("Original kerosene can is invisible in every room view");visible+=bestPixels;
  if(ConfMan.hasKey("hd_transition_capture")){const auto name=Common::String::format("fuel-supply-r%u%02x.png",_stage,_room);Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!out || !Image::writePNG(*out,best)){best.free();return false;}}best.free();
  if(!stance(events[tank]) || currentInteraction()!=int(events[tank]))return fail("Original kerosene interaction is unreachable");
  interact();if(_dialogPages.empty() || _pendingFuelRefill>=0)return fail("Missing-canteen message was not shown");finish(true);
  if(!_progress.inventory.add(27))return false;
  interact();if(_pendingFuelRefill!=int(tank) || !dialogChoice())return fail("Fuel refill question was not shown");finish(false);
  if(_progress.fuelCanteenCharges || _progress.fuelTaken[tank])return fail("Cancelled refill changed fuel");
  interact();finish(true);if(_progress.fuelCanteenCharges!=2 || _progress.fuelTaken[tank]!=2)return fail("Empty canteen did not take two charges");++transfers;
  interact();if(_pendingFuelRefill>=0 || _dialogPages.empty())return fail("Full canteen did not show its original message");finish(true);
  if(_progress.fuelTaken[tank]!=2)return fail("Full canteen consumed more fuel");
  uint carriedSlot=0;while(carriedSlot<_progress.inventory.capacity && _progress.inventory.slots[carriedSlot].item!=27)++carriedSlot;
  if(!_progress.storeItem(carriedSlot))return fail("Charged canteen could not enter storage");
  interact();if(_pendingFuelRefill>=0 || _dialogPages.empty())return fail("Stored canteen was treated as carried");finish(true);
  if(_progress.fuelCanteenCharges!=2 || _progress.fuelTaken[tank]!=2 || !_progress.retrieveItem(0))return fail("Stored canteen lost its fuel or drained the tank");
  Common::Array<byte> bytes;ProgressState restored;if(!encodeProgress(_progress,bytes,_status) || !decodeProgress(bytes,restored,_status) || restored.fuelTaken[tank]!=2 || restored.fuelCanteenCharges!=2)return fail("Fuel refill did not survive native persistence");
  const auto feet=_playerPosition;const auto yaw=_playerYaw;if(!loadRoom(_stage,_room,&feet,_cameraIndex,yaw) || _progress.fuelTaken[tank]!=2 || !stance(events[tank]))return fail("Room return replenished the tank");
  // Explicit consumed-fuel fixtures stand in for the separate corpse-burning
  // system, which is not enabled by restoring these refill interactions.
  _progress.fuelCanteenCharges=1;interact();finish(true);if(_progress.fuelCanteenCharges!=2 || _progress.fuelTaken[tank]!=3)return fail("Half-full canteen did not take exactly one charge");++transfers;
  _progress.fuelCanteenCharges=0;interact();finish(true);if(_progress.fuelCanteenCharges!=2 || _progress.fuelTaken[tank]!=5)return fail("Final fuel was not conserved");++transfers;
  _progress.fuelCanteenCharges=0;interact();if(_pendingFuelRefill>=0 || _dialogPages.empty())return fail("Empty container did not remain inspectable");finish(true);
  if(_progress.fuelTaken[tank]!=5 || _progress.fuelCanteenCharges)return fail("Empty container refilled itself");
  for(uint other=0;other<5;++other)if(other!=tank && _progress.fuelTaken[other])return fail("One tank changed another tank's stock");
  debug("HD kerosene: r%u%02x original AEV%u, missing/full/cancel/two/one/final/empty and return/save conservation PASS",_stage,_room,events[tank]);
 }
 debug("HD fuel refill: PASS five original i134p containers/AEVs, %u visible original model pixels, %u actual confirmed transfers, source common messages96..108, conserved five independent saved stocks; corpse burning remains separate",visible,transfers);return true;
}
} }
