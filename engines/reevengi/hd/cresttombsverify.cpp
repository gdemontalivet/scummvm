/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyCrestTombs(){
 const auto fail=[&](const char *text){warning("HD crest tombs detail: %s",_status.c_str());_status=text;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
 _wide=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=false;_roomMode=true;
 const Math::Vector3d entry(0,0,-200);
 const auto finish=[&](bool accept){for(uint i=0;i<24 && !_dialogPages.empty();++i){const bool last=_dialogPage+1>=_dialogPages.size();closeDialog(accept);if(last)break;}};
 const auto stance=[&](uint index){
  const auto &a=_events[index];float x0=1e6f,x1=-1e6f,z0=1e6f,z1=-1e6f;
  for(const auto &v:a.polygon){x0=MIN(x0,v.getX());x1=MAX(x1,v.getX());z0=MIN(z0,v.getY());z1=MAX(z1,v.getY());}
  for(float x=x0-70;x<=x1+70;x+=5)for(float z=z0-70;z<=z1+70;z+=5){float y;if(!floorHeight(_collisionMesh,x,z,a.floor*50,80,80,y))continue;
   for(uint h=0;h<32;++h){_playerPosition=Math::Vector3d(x,y,z);_playerYaw=h*float(M_PI)/16;if(canReachEvent(a,_playerPosition,_playerYaw))return true;}}
  return false;
 };
 const auto select=[&](uint item){for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==item){_inventorySelection=i;return true;}return false;};
 const auto settle=[&](){
  const auto rng=_campaignRandom;
  for(uint i=0;i<1200 && crestTombsBusy();++i){
   const auto previous=_crestTombs;
   updateCrestTombs(34);
   for(uint panel=0;panel<2;++panel){
    const float before=previous.pitch[panel],after=_crestTombs.pitch[panel];
    if(after<kCrestTombClosedPitch || after>kCrestTombOpenPitch || fabsf(after-before)>.035f)return false;
    if(previous.action==4 ? after>before:after<before)return false;
   }
  }
  if(crestTombsBusy() || memcmp(&rng,&_campaignRandom,sizeof(rng)))return false;
  for(uint panel=0;panel<2;++panel){
   const float expected=_progress.campaign.get(1,panel ? 56:57) ? kCrestTombOpenPitch:kCrestTombClosedPitch;
   if(_crestTombs.pitch[panel]!=expected)return false;
  }
  return true;
 };
 const auto persist=[&](){
  const float before[]={_crestTombs.pitch[0],_crestTombs.pitch[1]};
  for(uint i=0;i<30;++i)updateCrestTombs(100);
  if(_crestTombs.pitch[0]!=before[0] || _crestTombs.pitch[1]!=before[1])return false;
  return saveProgress("openre-hd-crest-private") && loadProgress("openre-hd-crest-private") && _crestTombs.loaded && !crestTombsBusy() && _crestTombs.pitch[0]==before[0] && _crestTombs.pitch[1]==before[1];
 };
 uint pixels=0,profiles=0,buttons=0;
 const auto capture=[&](const char *name,uint cut,bool requireCoverage=true){
  if(!loadBackground(cut))return false;Graphics::Surface frame;frame.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;RoomProjection projection(_cameras[cut], kSceneWidth, kSceneHeight);
  if(_roomGeometry.loaded && !renderRoomGeometry(_roomGeometry,cut,true,frame,projection,depth,_status,&flash)){frame.free();return false;}
  Graphics::Surface base;base.copyFrom(frame);drawCrestTombs(frame,projection,depth,flash);uint changed=0;
  for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)changed+=READ_UINT32(frame.getBasePtr(x,y))!=READ_UINT32(base.getBasePtr(x,y));
  debug("HD crest tomb capture: %s %ux%u cut%u pixels%u",name,frame.w,frame.h,cut,changed);
  bool ok=true;if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=ok && out && Image::writePNG(*out,frame);}
  pixels+=changed;frame.free();base.free();return ok && (!requireCoverage || changed>20);
 };
 for(uint fixture=0;fixture<9;++fixture){
  const bool imported=fixture==0;const uint character=imported ? 0:(fixture-1)/4,difficulty=imported ? 0:(fixture-1)%4;
  if(imported){
   if(!loadProgress("openre-hd-crest-user"))return fail("Copied user save did not load through the real native decoder");
   if(_progress.inventory.count(57) || _progress.itemBox.count(57)!=1 || !_progress.campaign.get(3,138))return fail("Copied user Wind Crest ownership differs");
   // Real owned-item transfers create bag space; no quest flags or items are granted.
   for(uint slot=0;slot<_progress.inventory.capacity;++slot)if(_progress.inventory.slots[slot].item && !_progress.storeItem(slot))return false;
   bool got=false;for(uint i=0;i<ItemBox::kSlots;++i)if(_progress.itemBox.slots[i].item==57){got=_progress.retrieveItem(i);break;}if(!got)return false;
  }else{if(character)_progress.startJill(difficulty);else _progress.startChris(difficulty);if(!_progress.inventory.add(57))return false;}
  if(!loadRoom(3,0x12,&entry,3,0) || !_crestTombs.loaded)return fail("Original graveyard panels/child models failed to load");
  const uint hp=_progress.health;
  if(imported && !capture("crest-tombs-closed.png",3))return fail("Original panels have no visible rendered coverage");
  if(!stance(3) || !select(57))return fail("Original Wind Crest socket is not reachable");
  _inventoryOpen=true;useInventoryItem();if(_crestTombs.dialog!=1)return fail("Owned Wind Crest did not offer placement");finish(false);
  if(!_progress.inventory.count(57) || _progress.campaign.get(1,61) || crestTombsBusy())return fail("Declining Wind Crest changed ownership");
  _inventoryOpen=true;useInventoryItem();_playerPosition=Math::Vector3d(2000,0,2000);finish(true);
  if(!_progress.inventory.count(57) || _progress.campaign.get(1,61) || crestTombsBusy())return fail("Stale Wind Crest confirmation consumed the item");
  if(!stance(3) || !select(57))return false;
  _inventoryOpen=true;useInventoryItem();finish(true);
  if(!crestTombsBusy() || _progress.inventory.count(57) || !_progress.campaign.get(1,61) || _progress.campaign.get(1,56))return fail("Wind insertion skipped panel movement or consumption");
  const auto pos=_playerPosition;_keys[0]=true;updatePlayer(100);_keys[0]=false;if(_playerPosition!=pos)return fail("Player escaped while tomb was moving");
  const auto state=_crestTombs;_focusPaused=true;updateCrestTombs(100);_focusPaused=false;if(_crestTombs.frame!=state.frame || _crestTombs.clock!=state.clock)return fail("Focus pause advanced the tomb");
  if(saveProgress("openre-hd-crest-while-moving"))return fail("A moving panel was saved before its completion flags");
  if(!settle() || !_progress.campaign.get(1,56) || !persist())return fail("Wind tomb failed completion/private save reload");
  if(imported && !capture("crest-tombs-released.png",6))return false;
  // Full bag refusal, and cancellation, must preserve the physical crests.
  const auto inventory=_progress.inventory;while(_progress.inventory.add(34)){}
  if(!stance(8))return false;interact();finish(true);if(_progress.campaign.get(3,111))return fail("Full bag consumed the Moon Crest");_progress.inventory=inventory;
  for(uint item:{59U,56U,58U}){
   if(!stance(8))return false;interact();if(_crestTombs.dialog!=2 || _crestTombs.item!=item)return fail("Tomb pickup order differs from original Moon/Star/Sun");finish(false);
   if(_progress.inventory.count(item))return false;interact();finish(true);
   debug("HD crest pickup replay: wanted%u actual%u dialog%u count%u flag%u",item,_crestTombs.item,_crestTombs.dialog,_progress.inventory.count(item),_progress.campaign.get(3,crestProfile(item)->collected));
   if(_progress.inventory.count(item)!=1 || !_progress.campaign.get(3,crestProfile(item)->collected))return fail("Real crest pickup failed");
   if(!persist())return fail("Collected crest respawned across private save reload");
  }
  if(!stance(0) || !select(56))return false;_inventoryOpen=true;useInventoryItem();finish(true);_inventoryOpen=false;
  if(_progress.inventory.count(56)!=1 || fittedTombCrests(_progress))return fail("Unpressed crest fitted the weapon tomb");
  // The left sockets allow returning a collected crest, preserving its pickup flag semantics.
  if(!stance(9) || !select(56))return false;_inventoryOpen=true;useInventoryItem();finish(true);
  if(!settle() || _progress.inventory.count(56) || _progress.campaign.get(3,110))return fail("Returning crest did not restore its original physical pickup");
  if(!stance(8))return false;interact();finish(true);if(_progress.inventory.count(56)!=1)return fail("Returned crest could not be taken again");
  for(uint item:{56U,59U,58U}){
   if(!select(item))return false;_inventoryOpen=true;openItemExamination();if(!_examineOpen)return fail("Original crest examination model failed");
   Common::Array<Math::Vector3d> startPose,endPose;
   if(!posePlayer(_examineModel.mesh,_examineModel.bones,&_examineModel.motions[0],0,startPose,_status) || !posePlayer(_examineModel.mesh,_examineModel.bones,&_examineModel.motions[0],_examineModel.motions[0].frames-1,endPose,_status))return false;
   uint moving=0;for(uint v=0;v<startPose.size();++v)moving+=(startPose[v]-endPose[v]).length()>.001f;
   if(!moving)return fail("Original crest button clip does not move its rods");
   examinationKey(Common::KEYCODE_RETURN);if(_pendingExamineItem)return fail("Front face admitted a back button");
   for(uint n=0;n<6;++n)examinationKey(Common::KEYCODE_RIGHT);examinationKey(Common::KEYCODE_RETURN);
   if(_pendingExamineItem!=item)return fail("Back-facing original crest button question is missing");finish(false);
   if(_progress.campaign.get(6,item))return fail("Declined button altered crest");
   examinationKey(Common::KEYCODE_RETURN);finish(true);if(_itemTransform!=item || _progress.campaign.get(6,item))return fail("Crest rods skipped their original motion");
   _focusPaused=true;const float frame=_itemTransformFrame;updateItemTransform(100);_focusPaused=false;if(_itemTransformFrame!=frame)return false;
   for(uint n=0;n<20 && _itemTransform;++n)updateItemTransform(100);
   if(_itemTransform || !_progress.campaign.get(6,item) || _progress.inventory.count(item)!=1)return fail("Original crest rod motion did not commit its button flag");++buttons;
   _examineOpen=_inventoryOpen=false;
   const uint area=item==56 ? 0:item==58 ? 1:2;if(!stance(area) || !select(item))return false;
   _inventoryOpen=true;useInventoryItem();finish(true);if(!crestTombsBusy() || _progress.inventory.count(item))return fail("Pressed crest did not enter its socket");
   if(!settle() || !persist())return fail("Fitted crest failed native room/save restoration");
  }
  if(fittedTombCrests(_progress)!=3 || !_progress.campaign.get(1,57))return fail("Third fitted crest did not open the weapon tomb");
  if(imported && !capture("crest-tombs-weapon-open.png",5))return false;
  if(imported)for(uint cut=0;cut<_cameras.size();++cut)
   if(!capture(Common::String::format("tomb-alignment-open-cut%u.png",cut).c_str(),cut,false))return false;
  if(!stance(15))return false;interact();if(_crestTombs.item!=11)return fail("Weapon tomb did not offer the original Magnum");finish(true);
  uint rounds=0;for(const auto &slot:_progress.inventory.slots)if(slot.item==11)rounds=slot.ammunition;
  if(_progress.inventory.count(11)!=1 || rounds!=6 || !_progress.campaign.get(3,109) || !persist())return fail("Original six-round Magnum reward failed native save");
  if(!stance(15))return false;interact();if(_crestTombs.dialog!=3)return fail("Collected Magnum respawned");finish(true);
  if(_progress.health!=hp)return fail("Puzzle changed health");
  if(!stance(8))return false;interact();if(_crestTombs.item!=57)return fail("Inserted Wind Crest could not be recovered");finish(true);
  if(!settle() || _progress.inventory.count(57)!=1 || _progress.campaign.get(1,56) || _progress.campaign.get(1,61) || !persist())return fail("Recovering Wind Crest did not close and persist the emptied tomb");
  ++profiles;debug("HD crest tomb profile: imported%u character%u difficulty%u; actual pickups/buttons/panel movement/private save PASS",imported,character,difficulty);
 }
 debug("HD crest tombs: PASS %u profiles including actual copied user save, %u original button motions, %u visible panel/prop pixels; cancellation/full bag/wrong side/return/socket order/pause/control/save/reentry, monotonic aligned panel endpoints and six-round Magnum ownership. Magnum combat is checked separately.",profiles,buttons,pixels);return true;
}
} }
