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
bool ProbeEngine::verifyCorpseBurn(){
 const auto fail=[&](const char *text){warning("HD corpse burn detail: %s",_status.c_str());_status=text;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_gameMenuOpen=false;_automaticCamera=true;_roomMode=true;
 const auto capture=[&](const char *name){if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());const bool ok=out && Image::writePNG(*out,image);image.free();return ok;};
 const auto selectCan=[&](){_inventoryOpen=true;_inventoryHeader=_inventoryMenu=-1;for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==27){_inventorySelection=i;return true;}return false;};
 const auto useCan=[&](){if(!selectCan())return false;inventoryKey(Common::KEYCODE_RETURN);inventoryKey(Common::KEYCODE_RETURN);return corpseBurnBusy();};
 const auto stance=[&](){if(_enemies.actors.empty())return false;const auto &actor=_enemies.actors[0];
  for(uint distance:{80U,60U,40U,100U,20U})for(uint side=0;side<32;++side){const float angle=side*float(M_PI/16);auto feet=actor.position-Math::Vector3d(sinf(angle)*distance,0,cosf(angle)*distance);float floor;
   if(!floorHeight(_collisionMesh,feet.x(),feet.z(),actor.position.y(),40,40,floor))continue;feet.y()=floor;_playerPosition=feet;_playerYaw=angle;
   if(currentCorpseBurnTarget()==0){loadBackground(selectCamera(_cameraRegions,feet,_cameraIndex));updatePose();return true;}
  }return false;
 };
 const auto reset=[&](uint character){if(character)_progress.startJill();else _progress.startChris();_progress.campaign.set(1,3);_progress.campaign.set(0,3);_progress.campaign.set(2,18);
  if(!_progress.inventory.add(27))return false;_progress.fuelCanteenCharges=2;
  const Math::Vector3d arrival(-406.190002f,400.240112f,244.433f);
  return loadRoom(1,3,&arrival,0,0) && _enemies.actors.size()==1 && _enemies.actors[0].persistentId==18 && stance();
 };
 uint burns=0,firePixels=0;
 for(uint character=0;character<2;++character){
  if(!reset(character))return fail("Original defeated-body checkpoint or canteen stance unavailable");
  const auto body=_enemies.actors[0];const auto feet=_playerPosition;const float yaw=_playerYaw;
  _playerPosition+=Math::Vector3d(0,0,1000);if(useCan() || !_inventoryOpen || _progress.fuelCanteenCharges!=2)return fail("Distant use started a burn or consumed fuel");_inventoryOpen=false;_playerPosition=feet;
  _enemies.actors[0].health=_enemies.actors[0].maxHealth;_enemies.actors[0].combatPhase=0;
  if(useCan() || _progress.fuelCanteenCharges!=2)return fail("Standing target accepted canteen");_inventoryOpen=false;_enemies.actors[0]=body;
  _progress.fuelCanteenCharges=0;if(useCan() || _inventoryNotice!="The Fuel Canteen is empty.")return fail("Empty canteen started a burn");_inventoryOpen=false;_progress.fuelCanteenCharges=2;
  if(character){if(useCan() || _inventoryNotice!="You need a Lighter to burn the body." || _progress.fuelCanteenCharges!=2)return fail("Jill burned a corpse without a carried lighter");_inventoryOpen=false;if(!_progress.inventory.add(77))return false;}
  else if(_progress.personalItem!=77 || _progress.inventory.count(77))return fail("Chris built-in lighter was not isolated from carried bag");
  // Real inventory Use dispatch, not a direct mutation of the burned bit.
  if(!useCan() || _inventoryOpen || _motionIndex!=1 || _progress.fuelCanteenCharges!=2 || !_burningBodies.empty())return fail("Inventory Use did not start original common1 without spending fuel");
  if(_burnCanteenModel.resource!="model\\wep\\lh05\\lh05" || _burnPlayerCharacter!=character)return fail("Original held canteen/player mesh binding missing");
  const auto before=_motionFrame;_focusPaused=true;updatePlayer(100);_focusPaused=false;_gameMenuOpen=true;updatePlayer(100);_gameMenuOpen=false;_paused=true;updatePlayer(100);_paused=false;
  if(_motionFrame!=before || _progress.fuelCanteenCharges!=2)return fail("Focus/menu/gameplay pause advanced the canteen action");
  if(saveProgress("hd-corpse-burn-busy"))return fail("Saving during a pending pour was accepted");
  uint lastUpdate=_system->getMillis();Common::Event input;input.type=Common::EVENT_KEYDOWN;input.kbd.keycode=Common::KEYCODE_i;handleInputEvent(input,lastUpdate);
  if(_inventoryOpen || !corpseBurnBusy())return fail("Inventory interrupted the pending canteen action");
  for(uint step=0;step<100 && _corpseBurn.phase==1;++step){updatePlayer(100);if(_motionFrame>=24 && _motionFrame<=27 && !capture(character ? "corpse-burn-jill-pour.png":"corpse-burn-chris-pour.png"))return false;}
  if(_progress.fuelCanteenCharges!=1 || !_progress.zombieBurned(18) || _burningBodies.size()!=1 || !_progress.campaign.get(2,18))return fail("Ignition did not persist one burn and consume exactly one charge");++burns;
  if(_progress.inventory.count(27)!=1 || (character ? _progress.inventory.count(77)!=1:_progress.personalItem!=77))return fail("Ignition consumed the canteen or lighter");
  for(uint tick=0;tick<200 && corpseBurnBusy();++tick)updatePlayer(100);
  if(corpseBurnBusy() || _progress.fuelCanteenCharges!=1)return fail("Original recovery did not return to idle or consumed more fuel");
  for(uint tick=0;tick<100 && _burningBodies[0].frame<120;++tick)updateCorpseBurn(100);
  if(_burningBodies[0].frame<120 || corpseBurnShade(_enemies.actors[0])>=1)return fail("Burn timer did not start source effect/darkening");
  uint best=0,bestCut=_cameraIndex;bool used[256]={};for(const auto &region:_cameraRegions)if(region.enabled)used[region.cut]=true;
  for(uint cut=0;cut<_cameras.size();++cut)if(used[cut]){if(!loadBackground(cut))return false;Graphics::Surface a,b;a.copyFrom(_background);b.copyFrom(_background);auto depth=_roomDepth;const RoomProjection projection(_cameras[cut], kSceneWidth, kSceneHeight);
   drawEnemies(a,projection,depth,ActorFlash());b.copyFrom(a);drawCorpseBurnFire(b,projection,depth);uint pixels=0;
   for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)pixels+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(b.getBasePtr(x,y));a.free();b.free();if(pixels>best){best=pixels;bestCut=cut;}
  }
  firePixels+=best;debug("HD corpse fire raster: manual best cut%u pixels%u",bestCut,best);if(!best || !loadBackground(bestCut) || !capture(character ? "corpse-burn-jill-fire.png":"corpse-burn-chris-fire.png"))return fail("Original body fire is invisible through every actual room depth view");
  draw();Graphics::Surface rendered;rendered.copyFrom(*_system->lockScreen());_system->unlockScreen();
  const auto retainedBodies=_burningBodies;for(auto &fire:_burningBodies[0].fire)fire.particles.clear();draw();auto *without=_system->lockScreen();uint actualPixels=0,brightFire=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x){const uint32 a=READ_UINT32(rendered.getBasePtr(x,y)),b=READ_UINT32(without->getBasePtr(x,y));actualPixels+=a!=b;byte ar,ag,ab,br,bg,bb;rendered.format.colorToRGB(a,ar,ag,ab);without->format.colorToRGB(b,br,bg,bb);brightFire+=ar>80 && ag>35 && ar>uint(br)+30;}_system->unlockScreen();rendered.free();_burningBodies=retainedBodies;
  debug("HD corpse fire actual world: %u changed pixels, %u visibly bright fire pixels",actualPixels,brightFire);
  if(!actualPixels || brightFire<10)return fail("Burn atlas draws no visible flame in the actual supersampled room renderer");
  for(uint tick=0;tick<200;++tick)updateCorpseBurn(100);
  if(_burningBodies[0].frame!=255 || corpseBurnShade(_enemies.actors[0])!=0)return fail("Terminal source burn did not retain its blackened corpse at255");
  if(!capture(character ? "corpse-burn-jill-charred.png":"corpse-burn-chris-charred.png"))return false;
  _playerPosition=feet;_playerYaw=yaw;if(useCan() || _progress.fuelCanteenCharges!=1)return fail("Already burned body accepted a second charge");_inventoryOpen=false;
  const char *prefix="hd-corpse-burn-verify";if(!saveProgress(prefix) || !loadProgress(prefix))return fail("Burned-body native disk round trip failed");
  for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
  if(!_progress.zombieBurned(18) || _progress.fuelCanteenCharges!=1 || !_enemies.actors.empty())return fail("Native disk restore revived a burned body or restored consumed fuel");
  RoomDoor dining;for(const auto &door:_doors)if(door.stage==1 && door.room==5)dining=door;
  if(dining.stage!=1 || !loadRoom(1,5,&dining.destination,dining.cut,dining.yaw) || !loadRoom(1,3,&feet,0,yaw) || !_enemies.actors.empty())return fail("Room return recreated the burned corpse");
  debug("HD corpse burn: %s actual inventory Use, personal/carried lighter, original common1/2 and LH05, pause/input/save gates, one-charge ignition, visible ds01, charred corpse and disk/room-return persistence PASS",character ? "Jill":"Chris");
 }
 // Living-prone and stale target fixtures isolate the source abort branch.
 if(!reset(0))return false;auto dead=_enemies.actors[0];_enemies.actors[0].health=100;_enemies.actors[0].combatPhase=2;_enemies.actors[0].frozen=false;_enemies.actors[0].waking=false;_enemies.actors[0].downTimer=200;
 if(!useCan())return fail("Living prone source selection was rejected");for(uint tick=0;tick<100 && _corpseBurn.phase==1;++tick)updatePlayer(100);
 if(_corpseBurn.phase!=4 || _motionIndex!=63 || !_enemies.actors[0].health || _enemies.actors[0].combatPhase || _progress.fuelCanteenCharges!=2 || _progress.zombieBurned(18))return fail("Living prone did not wake/abort without fuel");
 for(uint tick=0;tick<100 && corpseBurnBusy();++tick)updatePlayer(100);if(corpseBurnBusy())return fail("Aborted original common63 never finished");
 _enemies.actors[0]=dead;if(!stance() || !useCan())return false;_enemies.actors.clear();updatePlayer(100);
 if(corpseBurnBusy() || _progress.fuelCanteenCharges!=2)return fail("Stale target spent fuel or locked player");
 if(!reset(0))return false;_enemies.actors[0].headDestroyed=true;if(currentCorpseBurnTarget()!=0)return fail("Headless defeated corpse failed source fallback");
 _progress.campaign.set(2,18,false);if(currentCorpseBurnTarget()!=0)return fail("Unburned authored dead body was incorrectly treated as spent");
 if(!useCan())return false;for(uint tick=0;tick<100 && _corpseBurn.phase==1;++tick)updatePlayer(100);
 if(!_progress.campaign.get(2,18) || !_progress.zombieBurned(18) || _progress.fuelCanteenCharges!=1)return fail("Authored dead body ignition did not atomically mark defeat/burn and spend one fuel");
 if(!_sound->verifyCorpseBurnAudio(_status))return fail("Original ignition/body-fire PCM verification failed");
 debug("HD corpse burn: PASS %u C/J actual inventory burns, %u visible original atlas pixels, live-prone wake/no-fuel abort, stale/headless/authored target policy, carried ownership/charges, source timers and saved terminal identity. Fire presentation uses bounded original atlas layers; full EFL emission/light execution remains pending.",burns,firePixels);return true;
}
} }
