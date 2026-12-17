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
bool ProbeEngine::verifyOutside(){
 const auto fail=[&](const char *text){warning("HD outside detail: %s",_status.c_str());_status=text;return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_gameMenuOpen=false;_automaticCamera=true;_roomMode=true;
 uint rooms=0,counts[4]={},bindings=0,boxes=0,taken=0,boxPixels=0;
 Common::Array<uint> supplyRooms,ordinaryBits;
 // Independently open every installed outside-area AEV, including rooms with
 // no current native pickup bindings. No script flags or door locks are forced.
 for(uint stage=3;stage<=5;++stage)for(uint room=0;room<256;++room){
  const auto stem=Common::String::format("r%u%02x",stage,room);
  const auto path=ConfMan.getPath("path").join(Common::String::format("nativePC/arc/room/st%02u/%s.arc",stage,stem.c_str()));
  if(!Common::FSNode(path).exists())continue;
  Common::File file;ArcIndex arc;Common::Array<RoomEvent> events;Common::Array<RoomCamera> cameras;Common::Array<byte> cameraRegions;
  if(!file.open(Common::FSNode(path)) || !arc.load(file,_status))return false;
  for(uint i=0;i<arc.entries().size();++i){const auto &entry=arc.entries()[i];Common::Array<byte> data;
   if(entry.path=="room\\aev\\"+stem){if(!arc.readEntry(file,i,data,_status) || !decodeRoomEvents(data,events,_status))return false;}
   if(entry.path=="room\\cci\\"+stem){if(!arc.readEntry(file,i,data,_status) || !decodeCameras(data,cameras,_status))return false;}
   if(entry.path=="room\\cch\\"+stem){if(!arc.readEntry(file,i,cameraRegions,_status))return false;}
   if(entry.path=="room\\adr\\"+stem){Common::Array<RoomDoor> doors;if(!arc.readEntry(file,i,data,_status) || !decodeDoors(data,doors,_status))return false;}
  }
  Common::Array<CameraRegion> regions;if(cameras.empty() || !decodeOutsideCameraRegions(cameraRegions,stage,room,cameras.size(),regions,_status))return false;
  uint local=0;
  for(uint difficulty=0;difficulty<4;++difficulty){Common::Array<RoomPickup> pickups;if(!bindRoomPickups(stage,room,events,pickups,_status,difficulty) || !loadPickupModels(pickups))return false;
   // Cabin world FileMes29/map and r407 001 Key are verified by verifyCabinGameplay
   // and verifyResidenceControl / verifyResidenceCampaign respectively.
   const bool cabin=(stage==3&&room==0x14)||(stage==4&&room==7);
   if(!cabin){counts[difficulty]+=pickups.size();local+=pickups.size();if(!difficulty)for(const auto &p:pickups)ordinaryBits.push_back(p.collectedBit);}
   for(const auto &pickup:pickups){ProgressState state;state.startChris();state.supplyDifficulty=difficulty;
    if(!pickupAvailable(pickup,state))return fail("Later-room supply is unavailable in its original difficulty");
    if(cabin)continue;
    const uint limit=(pickup.item==17 || pickup.item==18 || pickup.item==25) ? 255 : pickup.item==68 ? Inventory::kMaxQuantity : 1;
    if(!state.collectPickup(pickup.item,pickup.quantity,pickup.collectedBit,limit) || pickupAvailable(pickup,state) || state.collectPickup(pickup.item,pickup.quantity,pickup.collectedBit,limit)){debug("HD outside identity detail: %s difficulty%u item%u quantity%u bit%u flags%x mask%x",stem.c_str(),difficulty,pickup.item,pickup.quantity,pickup.collectedBit,pickup.sourceFlags,pickup.sourceMask);return fail("Later-room source identity did not collect exactly once");}
   }
  }
  if(local){supplyRooms.push_back(stage*256+room);++bindings;}
  ++rooms;
 }
 if(rooms!=66 || counts[0]!=45 || counts[1]!=34 || counts[2]!=20 || counts[3]!=45 || bindings!=23)return fail("Outside supply corpus or difficulty totals differ");
 debug("HD outside: %u installed rooms, %u supply rooms; Easy%u Normal%u Hard%u VeryEasy%u source bindings and original meshes",rooms,bindings,counts[0],counts[1],counts[2],counts[3]);
 const auto enter=[&](uint stage,uint room){Common::File file;ArcIndex arc;SceneMesh collision;const auto stem=Common::String::format("r%u%02x",stage,room);
  if(!file.open(Common::FSNode(ConfMan.getPath("path").join(Common::String::format("nativePC/arc/room/st%02u/%s.arc",stage,stem.c_str())))) || !arc.load(file,_status))return false;
  for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==Common::String::format("room\\sbc\\st%02u\\%s\\%s",stage,stem.c_str(),stem.c_str())){Common::Array<byte> data;if(!arc.readEntry(file,i,data,_status) || !decodeCollisionMesh(data,collision,_status))return false;}
  for(const auto &face:collision.triangles){const auto p=(collision.vertices[face.vertex[0]]+collision.vertices[face.vertex[1]]+collision.vertices[face.vertex[2]])/3;float y;if(floorHeight(collision,p.x(),p.z(),p.y(),40,40,y)){Math::Vector3d feet(p.x(),y,p.z());return loadRoom(stage,room,&feet);}}return false;
 };
 const auto stance=[&](uint event){if(event>=_events.size())return false;const auto &area=_events[event];
  float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;Math::Vector3d center;for(const auto &p:area.polygon){left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY());center+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);}
  const int first=area.height?area.floor:int(floorf(_collisionMesh.minimum.y()/50)),end=area.height?area.floor+area.height:int(ceilf(_collisionMesh.maximum.y()/50))+1;
  for(int band=first;band<end;++band)for(float x=left-70;x<=right+70;x+=10)for(float z=top-70;z<=bottom+70;z+=10){float y;if(!floorHeight(_collisionMesh,x,z,band*50,50,50,y))continue;_playerPosition=Math::Vector3d(x,y,z);_playerYaw=atan2f(center.x()-x,center.z()-z);if((area.type==6?currentTypewriter():currentInteraction())==int(event))return true;}return false;
 };
 // Supply fixtures verify ordinary interaction/confirmation, rather than
 // claiming these room entries were reached through unfinished story puzzles.
 for(uint location:supplyRooms){const uint stage=location/256,room=location%256;_progress.startChris();if(!enter(stage,room))return false;
  const auto pickups=_pickups;
  for(uint index=0;index<pickups.size();++index){const auto &pickup=pickups[index];
   bool isOrdinary=false;for(uint b:ordinaryBits)if(b==pickup.collectedBit)isOrdinary=true;
   if(!isOrdinary)continue;
   _progress.inventory=Inventory();_progress.inventory.capacity=6;_progress.defensiveDaggers=0;
   if(!stance(pickup.event)){debug("HD outside unreachable: r%u%02x item%u AEV%u",stage,room,pickup.item,pickup.event);return fail("Outside supply has no supported interaction stance");}
   interact();if(!_pendingPickup || _pendingWorldPickup!=int(index))return fail("Original outside pickup did not offer its take confirmation");
   _dialogRevealAll=true;while(!_dialogPages.empty())closeDialog(true);
   if(!_progress.campaign.get(3,pickup.collectedBit) || (pickup.item==112 ? _progress.defensiveDaggers!=1 : _progress.inventory.count(pickup.item)!=pickup.quantity))return fail("Outside pickup confirmation did not transfer the source quantity");++taken;
  }
  debug("HD outside live: r%u%02x %u supplies taken through original regions",stage,room,pickups.size());
 }
 for(uint location:{0x307U,0x314U,0x31aU,0x403U,0x502U}){
  // Decimal stage is encoded in the high hex byte only for these fixtures.
  const uint stage=location>>8,room=location&255;_progress.startChris();if(!enter(stage,room) || !_itemBoxScene.loaded)return fail("Original outside item box failed to load");
  uint visible=0;
  for(uint cut=0;cut<_cameras.size();++cut){bool used=false;for(const auto &region:_cameraRegions)used|=region.enabled && region.cut==cut;if(!used)continue;
   if(!loadBackground(cut))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=cut;
   drawWorldItemBox(image,RoomProjection(_cameras[cut], kSceneWidth, kSceneHeight),depth,flash);uint pixels=0;for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x)pixels+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));visible+=pixels;
   if(pixels && ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("outside-box-r%u%02x-%u.png",stage,room,cut))).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();return false;}}image.free();
  }
  if(visible<50)return fail("Original outside item box is invisible in walking views");boxPixels+=visible;
  int box=-1,writer=-1;for(uint i=0;i<_events.size();++i){if(_events[i].type==8)box=i;if(_events[i].type==6)writer=i;}
  if(box<0 || !stance(box))return fail("Outside item box cannot be reached");interact();if(!_boxOpen)return fail("Outside chest did not open");for(uint tick=0;tick<24;++tick)updateItemBox(100);
  _boxPane=false;_bagSelection=0;itemBoxKey(Common::KEYCODE_RETURN);for(uint i=0;i<4;++i)updateItemBox(100);itemBoxKey(Common::KEYCODE_ESCAPE);
  if(_progress.inventory.count(2) || _progress.itemBox.count(2)!=1)return fail("Outside chest transfer failed");
  // The original r307/r403 ribbon region overlaps its typewriter exactly.
  // Take that bundle first through normal interaction priority. The other
  // fixtures bring an owned ribbon bundle; none of their story flags are set.
  for(uint i=0;i<_pickups.size();++i)if(_pickups[i].item==68 && pickupAvailable(_pickups[i],_progress)){
   if(!stance(_pickups[i].event))return fail("Outside save-room ribbon cannot be reached");interact();
   if(!_pendingPickup || _pendingWorldPickup!=int(i))return fail("Outside save-room ribbon did not offer pickup");
   while(!_dialogPages.empty())closeDialog(true);
  }
  if(!_progress.inventory.count(68) && !_progress.inventory.add(68,3,Inventory::kMaxQuantity))return fail("Cannot prepare owned ribbons for outside typewriter fixture");
  if(writer<0 || !stance(writer) || currentTypewriter()!=writer)return fail("Outside typewriter cannot be reached");
  _saveFamily="hd-outside-verify";openSaveMenu(kSaveMenuWrite);_saveSelection=0;completeSaveSlot();
  if(_saveMenuMode!=kSaveMenuNone || _progress.inventory.count(68)!=2 || _progress.saveCount!=1 || !loadProgress("hd-outside-verify-1") || _progress.itemBox.count(2)!=1 || _progress.inventory.count(68)!=2)return fail("Outside typewriter save/load did not preserve storage and consume one ribbon");
  for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String("hd-outside-verify-1")+suffix);
  debug("HD outside storage: r%u%02x %u visible box pixels, reachable chest/typewriter, stored knife and ribbon save/load",stage,room,visible);++boxes;
 }
 if(taken!=45 || boxes!=5)return fail("Outside live verification coverage differs");
 if(!verifyCabinGameplay())return false;
 debug("HD outside: PASS %u installed-room audit, four supply difficulties, %u live bag takes plus dedicated Cabin file/map/crank replay, %u original boxes/%u visible pixels, real typewriter ribbon saves. Campaign puzzle/boss traversal is not verified.",rooms,taken,boxes,boxPixels);return true;
}
} }
