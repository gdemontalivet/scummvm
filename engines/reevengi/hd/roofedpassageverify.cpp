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
bool ProbeEngine::verifyRoofedPassage(){
 const auto fail=[&](const char *message){
  const auto *n=_roofedPassage.get();
  warning("HD roofed passage detail: %s; %s; r%u%02x cut%u pos(%.2f,%.2f,%.2f) hp%u flags139=%u col320=%u mailbox%u global%x task100=%u/%u task101=%u/%u pending%d dialog%u",message,_status.c_str(),_stage,_room,_cameraIndex,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_progress.health,_progress.campaign.get(1,139),_progress.campaign.get(3,320),n?n->usedItem:0,n?n->global30:0,n?n->tasks[0].callback:0,n?n->tasks[0].phase:0,n?n->tasks[1].callback:0,n?n->tasks[1].phase:0,_pendingWorldPickup,_dialogPages.size());
  _status=message;return false;
 };
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth,kSceneHeight,&format);
 _wide=false;_roomMode=true;_automaticCamera=false;_paused=_focusPaused=_gameMenuOpen=false;
 uint32 input=_system->getMillis();
 const auto tap=[&](Common::KeyCode code){Common::Event e;e.type=Common::EVENT_KEYDOWN;e.kbd.keycode=code;handleInputEvent(e,input);e.type=Common::EVENT_KEYUP;handleInputEvent(e,input);};
 const auto finish=[&](bool accept){for(uint i=0;i<80 && !_dialogPages.empty();++i)tap(accept?Common::KEYCODE_RETURN:Common::KEYCODE_ESCAPE);return _dialogPages.empty();};
 const auto tick=[&](){_sound->update(100);updateRoofedPassage(100);updatePlayer(100);updateEnemies(100);updateCorpseMemory(100);return _roofedPassage && !_roofedPassage->failed && _progress.health;};
 const auto idle=[&](){for(uint i=0;i<200 && roofedPassageBusy() && _dialogPages.empty();++i)if(!tick())return false;return !roofedPassageBusy();};
 const auto capture=[&](const Common::String &name){
  if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();
  Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
  return out && Image::writePNG(*out,_scene);
 };
 const auto inspect=[&](){tap(Common::KEYCODE_RETURN);for(uint i=0;i<20 && _dialogPages.empty();++i)if(!tick())return false;return !_dialogPages.empty() && roofedPassageBusy() && _cameraIndex==5;};
 const auto pickupQuestion=[&](){
  if(!finish(true))return false;
  for(uint i=0;i<20 && _dialogPages.empty();++i)if(!tick())return false;
  return !_dialogPages.empty() && _pendingPickup && _pendingWorldPickup>=0;
 };
 const auto place=[&](){
  tap(Common::KEYCODE_i);if(!_inventoryOpen)return false;
  uint target=_progress.inventory.capacity;
  for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==53){target=i;break;}
  if(target==_progress.inventory.capacity)return false;
  if((_inventorySelection&1)!=(target&1))tap((target&1)?Common::KEYCODE_RIGHT:Common::KEYCODE_LEFT);
  for(uint i=0;i<8 && _inventorySelection!=target;++i)tap(_inventorySelection<target?Common::KEYCODE_DOWN:Common::KEYCODE_UP);
  if(_inventorySelection!=target)return false;
  tap(Common::KEYCODE_RETURN);tap(Common::KEYCODE_RETURN);
  if(_inventoryOpen || _progress.inventory.count(53) || !_roofedPassage || _roofedPassage->usedItem!=53)return false;
  bool closeup=false;
  for(uint i=0;i<200 && roofedPassageBusy();++i){
   if(!tick())return false;
   if(_cameraIndex==5 && (_roofedPassage->displayQuery&2) && !roofedPassagePlayerVisible()){
    if(!closeup && !capture("roofed-placement.png"))return false;closeup=true;
   }
  }
  return closeup && !roofedPassageBusy() && _progress.campaign.get(1,139) && _progress.campaign.get(4,81) && !_progress.campaign.get(3,320) && _doors[1].enabled && (_roofedPassage->displayQuery&2) && _roofedPassage->placedSounds && _roofedPassage->unlockSounds;
 };
 if(!_sound || !_sound->verifyDogAudio(_status))return fail("Native original dog PCM/mixer lifetime failed");
 const char *prefix="openre-hd-roofed-verify";
 uint cycles=0;
 for(uint character=0;character<2;++character)for(uint difficulty=0;difficulty<4;++difficulty){
  if(character)_progress.startJill(difficulty);else _progress.startChris(difficulty);
  // A declared post-crypt item fixture and independently supported socket
  // stance. This component replay does not claim an organic crypt reward
  // or a continuous walking route through the passage.
  if(!_progress.inventory.add(53))return fail("Post-crypt component fixture cannot carry earned object");
  const Math::Vector3d stance(120,0,-600);const float yaw=-1.9513027039f;
  if(!loadRoom(1,0x1a,&stance,4,yaw) || !_roofedPassage || _roofedPassage->failed || _doors[1].enabled || (_roofedPassage->displayQuery&2) || _progress.campaign.get(1,175))return fail("Original unplaced room initialization failed");
  float floor;
  if(!floorHeight(_collisionMesh,stance.x(),stance.z(),0,10,10,floor) || fabsf(floor)>1 || currentInteraction()!=1)return fail("Declared socket stance is not supported/reachable");
  _progress.health-=50;const uint health=_progress.health;
  if(!inspect() || roofedPassagePlayerVisible() || roofedPassageEnemiesVisible())return fail("Empty socket did not show its original camera/message with actor presentation disabled");
  const auto clock=_progress.corpses.clock;const auto ticks=_roofedPassage->nativeTicks;
  _focusPaused=true;updateRoofedPassage(100);_focusPaused=false;
  if(_roofedPassage->nativeTicks!=ticks || saveProgress(prefix))return fail("Transient inspection advanced while paused or allowed saving");
  for(uint i=0;i<10;++i)if(!tick())return fail("Inspection controller refused");
  if(_progress.health!=health || _progress.corpses.clock!=clock)return fail("Hidden player was healed/damaged or corpse time advanced during inspection");
  if(!finish(true) || !idle() || !_events[1].enabled || !roofedPassagePlayerVisible() || !roofedPassageEnemiesVisible() || _progress.inventory.count(53)!=1 || _doors[1].enabled || _progress.health!=health)return fail("Empty inspection cleanup changed item/health/door state");
  if(!place() || _progress.health!=health)return fail("Actual inventory Use failed original timed placement/door opening");
  if(character==0 && difficulty==0){
   const uint previousCut=_cameraIndex;const bool playerVisible=_showPlayer;_showPlayer=false;
   const auto sourceOrigin=_roofedPassage->displayPosition,sourceEuler=_roofedPassage->displayEuler;const auto sourcePose=_roofedPassage->displayPose;
   for(uint cut=0;cut<_cameras.size();++cut){
    if(!loadBackground(cut))return false;
    for(uint scale:{1U,2U}){
     RoomProjection projection(_cameras[cut],kSceneWidth*scale,kSceneHeight*scale);Math::Vector3d offset;
     if(!roofedPassageDisplayOffset(cut,projection,kSceneWidth*scale,kSceneHeight*scale,sourceOrigin,offset))return fail("Socket art registration failed");
     if(cut>=2 && cut<=4){const float landmarks[][2]={{350.5f,232.f},{304.f,229.5f},{170.5f,294.f}};ProjectedPoint before,after;
      if(!projection.project(sourceOrigin,before) || !projection.project(sourceOrigin+offset,after) || fabsf(after.x-landmarks[cut-2][0]*(kSceneWidth/800.f)*scale)>.02f || fabsf(after.y-landmarks[cut-2][1]*(kSceneHeight/600.f)*scale)>.02f || fabsf(after.z-before.z)>.001f)return fail("Socket centre/depth changed with camera or supersampling");
     }else if(offset.length()>.00001f)return fail("Socket art registration leaked into an authored cinematic view");
    }
    const uint32 query=_roofedPassage->displayQuery;_roofedPassage->displayQuery&=~2U;
    if(!capture(Common::String::format("socket-alignment-%u-empty.png",cut)))return false;
    _roofedPassage->displayQuery=query;
    if(!capture(Common::String::format("socket-alignment-%u-placed.png",cut)))return false;
   }
   if(_roofedPassage->displayPosition!=sourceOrigin || _roofedPassage->displayEuler!=sourceEuler || _roofedPassage->displayPose!=sourcePose || !_progress.campaign.get(1,139) || _progress.inventory.count(53))return fail("Socket drawing changed the source pose or item ownership");
   _showPlayer=playerVisible;if(!loadBackground(previousCut))return false;
   if(ConfMan.getBool("hd_verify_roofed_alignment_only")){debug("HD roofed alignment: PASS original Inventory Use and all9 camera captures");return true;}
  }
  if(!capture(Common::String::format("roofed-placed-%u-%u.png",character,difficulty)))return false;
  if(!saveProgress(prefix))return fail("Placed object failed actual disk write");
  _inventoryIcons.clear(); // Simulate a fresh process with no cached53 art.
  if(!loadProgress(prefix) || !_roofedPassage || !_doors[1].enabled || !(_roofedPassage->displayQuery&2) || _progress.inventory.count(53))return fail("Placed object did not survive actual disk reload");
  bool icon=false;for(const auto &i:_inventoryIcons)if(i.item==53 && i.texture.width && !i.texture.pixels.empty())icon=true;
  if(!icon)return fail("Placed-save cold cache lacks original removal item icon");
  if(!inspect() || !pickupQuestion() || !finish(false) || !idle() || !_doors[1].enabled || !_progress.campaign.get(1,139) || _progress.inventory.count(53))return fail("Canceling removal changed placed object/exit");
  // Fill only the unused bag slots in this explicit full-bag checkpoint.
  // The attempted original pickup must conserve the world and every slot.
  const auto beforeFill=_progress.inventory;
  for(uint i=0;i<_progress.inventory.capacity;++i)if(!_progress.inventory.slots[i].item){_progress.inventory.slots[i].item=43;_progress.inventory.slots[i].quantity=1;}
  const auto full=_progress.inventory;
  if(!inspect() || !pickupQuestion() || !finish(true) || !idle() || !_doors[1].enabled || !_progress.campaign.get(1,139) || _progress.campaign.get(3,320) || memcmp(&full,&_progress.inventory,sizeof(full)))return fail("Full-bag removal spent/lost the world object");
  _progress.inventory=beforeFill;
  if(!inspect() || !pickupQuestion() || !finish(true) || !idle())return fail("Accepted native removal failed");
  for(uint i=0;i<10 && !_roofedPassage->removedSounds;++i)if(!tick())return false;
  if(_progress.inventory.count(53)!=1 || _progress.campaign.get(1,139) || _progress.campaign.get(4,81) || !_progress.campaign.get(3,320) || _doors[1].enabled || (_roofedPassage->displayQuery&2) || !_roofedPassage->removedSounds)return fail("Accepted removal did not conserve object and close the exit");
  if(!saveProgress(prefix) || !loadProgress(prefix) || !_roofedPassage || _doors[1].enabled || (_roofedPassage->displayQuery&2) || _progress.inventory.count(53)!=1)return fail("Removed object failed disk restoration");
  if(!place() || _progress.inventory.count(53) || _progress.campaign.get(3,320))return fail("Reinsertion failed or left stale collected state");
  ++cycles;debug("HD roofed passage character%u difficulty%u: PASS actual Inventory Use/placement, original empty/placed messages/camera/actor presentation, cancel/full-bag/removal/reinsert, private disk restores",character,difficulty);
 }
 // Separate declared post-crypt checkpoint: enter through the real r10a
 // ADR and continuously walk with the ordinary player/collision/camera path.
 // Aim headings are diagnostic steering; positions and combat outcomes are
 // never injected. The original automatic area must create its own dog.
 uint routeCases=0;
 for(uint character=0;character<2;++character)for(uint difficulty=0;difficulty<4;++difficulty){
 if(character)_progress.startJill(difficulty);else _progress.startChris(difficulty);_automaticCamera=true;
 if(!_progress.inventory.add(53) || !_progress.inventory.add(6) || !_progress.inventory.add(18,18,255))return fail("Finite route loadout cannot fit");
 const Math::Vector3d approach(-384.613037109375f,.1118530035f,-377.1609191894531f);
 if(!loadRoom(1,0xa,&approach,4,-float(M_PI/2)) || facingDoor(_doors,_playerPosition,_playerYaw)!=4)return fail("Original r10a entrance ADR is unreachable");
 useDoor();
 if(_stage!=1 || _room!=0x1a || !_roofedPassage || _roofedPassage->sourcePrevious!=0x1000a || _progress.campaign.get(1,175) || !_enemies.actors.empty())return fail("Real early passage entry fabricated a dog/story state");
 uint gun=0;while(gun<_progress.inventory.capacity && _progress.inventory.slots[gun].item!=6)++gun;
 if(gun==_progress.inventory.capacity)return false;
 _inventoryOpen=true;_inventorySelection=gun;useInventoryItem();_inventoryOpen=false;
 const auto key=[&](Common::KeyCode code,bool pressed){Common::Event e;e.type=pressed?Common::EVENT_KEYDOWN:Common::EVENT_KEYUP;e.kbd.keycode=code;handleInputEvent(e,input);};
 const auto release=[&](){for(auto code:{Common::KEYCODE_w,Common::KEYCODE_LCTRL,Common::KEYCODE_SPACE,Common::KEYCODE_r})key(code,false);};
 const auto dog=[&]()->EnemyActor *{for(auto &a:_enemies.actors)if(a.persistentId==583)return &a;return nullptr;};
 uint walking=0,shots=0,hits=0,cameras=0;bool fought=false;
 const auto fight=[&](){
  if(!dog() || !dog()->health)return true;
  release();fought=true;
  for(uint frame=0;frame<800 && dog() && dog()->health && _progress.health;++frame){
   auto delta=dog()->position-_playerPosition;_playerYaw=atan2f(delta.x(),delta.z());
   key(Common::KEYCODE_LCTRL,true);key(Common::KEYCODE_SPACE,true);
   const bool reload=!_progress.firearmRounds(6) && _progress.inventory.count(18);if(reload)key(Common::KEYCODE_r,true);
   const uint before=_progress.firearmRounds(6)+_progress.inventory.count(18),hp=dog()->health;
   if(!tick()){release();return false;}
   shots+=before-(_progress.firearmRounds(6)+_progress.inventory.count(18));hits+=dog() && dog()->health<hp;
   if(reload)key(Common::KEYCODE_r,false);
  }
  release();return dog() && !dog()->health && _progress.campaign.get(2,583) && shots && hits;
 };
 const auto walk=[&](const Math::Vector3d &target){
  for(uint frame=0;frame<500;++frame){
   if(dog() && dog()->health && !fight())return false;
   auto delta=target-_playerPosition;delta.y()=0;
   if(delta.length()<9){key(Common::KEYCODE_w,false);return true;}
   _playerYaw=atan2f(delta.x(),delta.z());key(Common::KEYCODE_w,true);
   if(!tick())return false;++walking;if(_cameraIndex<32)cameras|=1U<<_cameraIndex;
  }
  key(Common::KEYCODE_w,false);return false;
 };
 for(const auto &p:{Math::Vector3d(-68.26606f,0,482.0570f),Math::Vector3d(-68.26606f,0,141.0285f),Math::Vector3d(-68.26606f,0,-200),
  Math::Vector3d(-28.70395f,0,-302.0911f),Math::Vector3d(-8.45415f,0,-337.0874f),Math::Vector3d(24.41174f,0,-368.7306f),Math::Vector3d(79.48980f,0,-442.8365f),Math::Vector3d(120.45466f,0,-469.4507f),Math::Vector3d(120,0,-600)})
  if(!walk(p))return fail("Continuous passage route/dog combat cannot reach the socket");
 release();_playerYaw=-1.9513027039f;
 if(!fought || !dog() || dog()->health || !_roofedPassage->dogSounds || !_progress.campaign.get(1,175) || !_progress.campaign.get(2,583) || currentInteraction()!=1 || !place())return fail("Actual automatic dog encounter or socket approach failed");
 if(!capture("roofed-continuous-socket.png"))return false;
 for(const auto &p:{Math::Vector3d(189.6751f,0,-519.8347f),Math::Vector3d(269.3790f,0,-524.0928f),Math::Vector3d(280.6715f,0,-536.0977f)})if(!walk(p))return fail("Opened exit cannot be physically reached");
 release();_playerYaw=float(M_PI/2);
 if(facingDoor(_doors,_playerPosition,_playerYaw)!=1)return fail("Opened exterior ADR has no reachable player stance");
 useDoor();if(_stage!=1 || _room!=0x1b || _roofedPassage)return fail("Actual opened exit failed to enter Garden Shed");
 if(!_sound->verifyGardenShedAudio(_status))return fail("Actual Garden Shed entry did not retain its original supported footsteps and wind music");
 _playerYaw=-float(M_PI/2);if(facingDoor(_doors,_playerPosition,_playerYaw)!=0)return fail("Garden Shed reciprocal ADR is unreachable");
 useDoor();if(_stage!=1 || _room!=0x1a || !_roofedPassage || dog() || !_doors[1].enabled || !_progress.campaign.get(2,583) || !_progress.campaign.get(1,139) || _progress.inventory.count(53))return fail("Actual room return lost the dead dog or placed object");
 if(!saveProgress(prefix) || !loadProgress(prefix) || !_roofedPassage || dog() || !_doors[1].enabled || _progress.inventory.count(53))return fail("Continuous route state failed private disk restore");
 ++routeCases;
 debug("HD roofed passage continuous route character%u difficulty%u: PASS %u walking frames cameraMask%x finite%u shots/%u hits, automatic107/dog583/original bark/defeat, original r10a ADR/socket/Garden Shed ADR/return/private disk restore",character,difficulty,walking,cameras,shots,hits);
 }
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 debug("HD roofed passage: PASS %u supported-stance component cycles and %u continuous early-route encounters; original dog PCM, real keyboard/dialog/inventory and disk persistence. Jill radio scene and ambient owners require separate proofs.",cycles,routeCases);
 return true;
}
} }
