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
bool ProbeEngine::verifyArmory(){
 const auto fail=[&](const char *text){warning("HD armory detail: %s",_status.c_str());_status=text;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_roomMode=true;_paused=false;_focusPaused=false;_automaticCamera=true;
 const auto finish=[&](bool accept){for(uint i=0;i<30 && !_dialogPages.empty();++i)closeDialog(accept);};
 const auto capture=[&](const char *name,bool box=false)->bool{Graphics::Surface image;image.create(kSceneWidth, kSceneHeight,format);image.fillRect(image.getRect(),0);if(box)drawItemExamination(image);else{image.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=_cameraIndex;RoomProjection projection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight);drawArmory(image,projection,depth,flash);drawPickups(image,projection,depth,flash);}
  bool ok=true;if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out && Image::writePNG(*out,image);}image.free();return ok;};
 const auto button=[&](bool accept){float y;if(!floorHeight(_collisionMesh,0,-46,0,40,40,y))return false;_playerPosition=Math::Vector3d(0,y,-46);_playerYaw=float(M_PI/2);interact();if(!_armory.dialog)return false;finish(accept);return true;};
 const auto boxStance=[&](){float y;if(!floorHeight(_collisionMesh,-330,-46,0,40,40,y))return false;_playerPosition=Math::Vector3d(-330,y,-46);_playerYaw=float(-M_PI/2);return canReachEvent(_events[17],_playerPosition,_playerYaw);};
 const auto walk=[&](const Math::Vector3d &target){for(uint n=0;n<1000;++n){auto delta=target-_playerPosition;delta.y()=0;const float distance=delta.length();if(distance<.01f)return true;delta*=MIN(5.f,distance)/distance;const auto old=_playerPosition;moveInRoom(_collisionMesh,_playerPosition,delta);if((_playerPosition-old).length()<.001f){debug("HD armory walk blocked at%.2f/%.2f toward%.2f/%.2f",old.x(),old.z(),target.x(),target.z());return false;}}return false;};
 const auto push=[&](uint knight){const auto b=armoryKnightBody(knight);const float sign=knight==0 || knight==2 ? 1.f:-1.f;const auto center=_armory.positions[knight]+b.center;float y;
  if(!floorHeight(_collisionMesh,center.x(),center.z()-sign*(b.halfZ+30),0,40,40,y))return false;
  if(knight==3){if(!walk(Math::Vector3d(300,0,-130)))return false;}
  if(knight==2){if(!walk(Math::Vector3d(_playerPosition.x(),0,-130)) || !walk(Math::Vector3d(300,0,-130)) || !walk(Math::Vector3d(300,0,40)))return false;}
  if(knight==1){if(!walk(Math::Vector3d(300,0,_playerPosition.z())) || !walk(Math::Vector3d(300,0,-130)))return false;}
  if(!walk(Math::Vector3d(center.x(),y,center.z()-sign*(b.halfZ+30))))return false;_playerYaw=sign>0 ? 0:float(M_PI);memset(_keys,0,sizeof(_keys));_keys[0]=true;
  for(uint i=0;i<300 && !armoryBusy();++i)updatePlayer(100);
  _keys[0]=false;if(!armoryBusy()){debug("HD armory push failed: knight%u pos%.2f player%.2f phase%u selected%d",knight,_armory.positions[knight].z(),_playerPosition.z(),_armory.pushing.phase,_armory.selected);return false;}
  skipArmory();return !armoryBusy();};
 const auto inspect=[&](float yaw,bool accept){_examinePitch=0;_examineYaw=yaw;examinationKey(Common::KEYCODE_RETURN);if(_jewelryQuestion<0)return false;finish(accept);return true;};
 const Math::Vector3d entry(450,0,-46);
 for(uint difficulty=0;difficulty<4;++difficulty){
  _progress.startChris(difficulty);if(!loadRoom(2,5,&entry) || !selectWeaponBank(2))return false;
  if(!_armory.loaded || !armoryBusy() || _pickups.size()!=1 || pickupAvailable(_pickups[0],_progress))return fail("Original armory models, intro or reward gate are absent");
  _focusPaused=true;const float start=_armory.time;if(updateArmory(100) || _armory.time!=start || updatePlayer(100))return fail("Armory intro advanced without focus");_focusPaused=false;skipArmory();
  if(armoryBusy() || _armory.mask || _progress.inventory.count(103))return fail("Armory intro did not extend all four knights");
  if(difficulty==0)for(uint cut=0;cut<5;++cut){if(!loadBackground(cut) || !capture(Common::String::format("armory-before-%u.png",cut).c_str()))return false;}
  if(!button(false) || _armory.gas || _progress.campaign.get(1,134))return fail("Cancel activated the armory trap");
  if(!button(true) || !_armory.gas || _progress.campaign.get(1,134))return fail("Wrong statue configuration did not activate gas");
  const uint health=_progress.health;for(uint i=0;i<23;++i)updateArmory(100);if(_progress.health!=health)return fail("Gas damage arrived before its source marker");updateArmory(100);if(_progress.health+200!=health)return fail("Original gas damage200 was not applied");
  if(!loadRoom(2,5,&entry))return false;skipArmory();if(_armory.gas || _armory.mask)return fail("Unsolved room entry did not reset the trap/statues");
  uint mask=0;for(uint knight:{3U,2U,1U}){mask=armoryPushResult(mask,knight);if(!push(knight) || _armory.mask!=mask)return fail("Physical knight push did not apply the original linked movement");}
  if(mask!=15 || _progress.campaign.get(1,134) || pickupAvailable(_pickups[0],_progress))return fail("Armory granted the reward before pressing the center switch");
  if(!button(true) || !armoryBusy())return fail("Solved statue configuration did not raise the grate");
  if(saveProgress("hd-armory-busy-verify"))return fail("Moving armory grate was saved");skipArmory();
  if(!_armory.solved || !_progress.campaign.get(1,134) || !pickupAvailable(_pickups[0],_progress))return fail("Grate did not reveal the original Jewelry Box");
  if(difficulty==0){if(!loadBackground(3) || !capture("armory-grate-open.png"))return false;}
  if(!boxStance())return fail("Exposed Jewelry Box cannot be reached");interact();if(!_pendingPickup)return fail("Jewelry Box take confirmation is absent");finish(false);if(_progress.campaign.get(3,322))return fail("Cancel removed the box");
  const auto bag=_progress.inventory;while(_progress.inventory.add(34)){}interact();finish(true);if(_progress.campaign.get(3,322))return fail("Full inventory removed the box");_progress.inventory=bag;
  const char *prefix="hd-armory-verify";if(!saveProgress(prefix) || !loadProgress(prefix) || !_armory.solved || armoryBusy() || !boxStance())return fail("Solved grate or box changed on disk reload");
  interact();finish(true);if(_progress.inventory.count(103)!=1 || !_progress.campaign.get(3,322))return fail("Original Jewelry Box was not collected once");
  for(uint slot=0;slot<_progress.inventory.capacity;++slot)if(_progress.inventory.slots[slot].item==103)_inventorySelection=slot;
  _inventoryOpen=true;openItemExamination();if(!_examineOpen || _examineModel.bones.size()!=3 || _examineModel.motions.size()!=1 || _examineModel.motions[0].frames!=31)return fail("Original Jewelry Box examination animation is absent");
  if(difficulty==0 && !capture("jewelry-box-closed.png",true))return false;
  _examinePitch=float(M_PI/2);examinationKey(Common::KEYCODE_RETURN);if(_jewelryQuestion!=-2 || _dialogPages.empty())return fail("Original sun/moon plate clue is missing");finish(true);
  if(!inspect(0,false) || _jewelryButtons)return fail("Cancelled box button was pressed");
  if(!inspect(0,true) || _jewelryButtons!=1 || !inspect(0,true) || _jewelryButtons!=1)return fail("Box switch cannot be pressed once");
  if(!inspect(float(M_PI/2),true) || !inspect(float(M_PI),true) || _jewelryButtons || _progress.inventory.count(125))return fail("Third box button did not reset the failed attempt");
  if(!inspect(0,true) || !inspect(float(M_PI),true) || _itemTransform!=103 || !_progress.inventory.count(103) || _progress.inventory.count(125))return fail("Correct two-face box solution did not start its original animation");
  _focusPaused=true;if(updateItemTransform(100) || _itemTransformFrame)return fail("Box opening advanced without focus");_focusPaused=false;
  for(uint i=0;i<5;++i)updateItemTransform(100);if(difficulty==0 && !capture("jewelry-box-opening.png",true))return false;
  for(uint i=0;i<20 && _itemTransform;++i)updateItemTransform(100);finish(true);
  if(_itemTransform || _progress.inventory.count(103) || _progress.inventory.count(125)!=1 || _examineItem!=125)return fail("Box opening did not replace its owned slot with one Death Mask");
  _examineOpen=false;_inventoryOpen=false;if(!saveProgress(prefix) || !loadProgress(prefix) || _progress.inventory.count(125)!=1 || pickupAvailable(_pickups[0],_progress))return fail("Opened box/mask or collected bit changed on disk reload");
  // Only the crypt entrance is a fixture here; the fitted mask itself was
  // earned through the armory, actual pickup and owned-box examination.
  _progress.campaign.set(1,49);const Math::Vector3d crypt(320,0,-4035);if(!loadRoom(1,11,&crypt))return false;
  const auto &face=_events[13];Math::Vector3d faceCenter;float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;for(auto v:face.polygon){faceCenter+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);left=MIN(left,v.getX());right=MAX(right,v.getX());top=MIN(top,v.getY());bottom=MAX(bottom,v.getY());}
  bool reachable=false;for(float x=left-60;x<=right+60 && !reachable;x+=10)for(float z=top-60;z<=bottom+60 && !reachable;z+=10){float ground;if(!floorHeight(_collisionMesh,x,z,0,40,40,ground))continue;_playerPosition=Math::Vector3d(x,ground,z);_playerYaw=atan2f(faceCenter.x()-x,faceCenter.z()-z);reachable=canReachEvent(face,_playerPosition,_playerYaw);}
  if(!reachable)return fail("Armory mask cannot reach its original crypt face");for(uint slot=0;slot<_progress.inventory.capacity;++slot)if(_progress.inventory.slots[slot].item==125)_inventorySelection=slot;
  _inventoryOpen=true;useInventoryItem();finish(true);skipCryptMask();if(_progress.inventory.count(125) || !_progress.campaign.get(1,53) || cryptMaskCount(_progress)!=1)return fail("Normally acquired armory mask did not fit the crypt face");
  for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
  debug("HD armory difficulty%u: PASS original linked physical pushes3/2/1, center switch, gas200, grate, box pickup/full/cancel, four-face examination/reset, original31frame opening and actual disk reload",difficulty);
 }
 debug("HD armory: PASS all4 difficulties. Full original event scheduling, gas particles/cough choreography and actor collision-query backend remain bounded/pending.");return true;
}
} }
