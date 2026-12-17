/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "common/debug.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyCabinEncounter(){
 const auto fail=[&](const char*message){warning("HD Cabin encounter detail: %s",_status.c_str());_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_focusPaused=false;_gameMenuOpen=false;
 const auto finish=[&](bool yes){for(uint i=0;i<30&&!_dialogPages.empty();++i)closeDialog(yes);};
 const auto stance=[&](uint index){const auto&a=_events[index];Math::Vector3d center;for(const auto&v:a.polygon)center+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);
  for(int x=-100;x<=100;x+=10)for(int z=-100;z<=100;z+=10){float y;const float px=center.x()+x,pz=center.z()+z;if(!floorHeight(_collisionMesh,px,pz,a.floor*50.f,30,30,y))continue;
   _playerPosition=Math::Vector3d(px,y,pz);_playerYaw=atan2f(-float(x),-float(z));if(currentInteraction()==int(index))return true;}return false;};
 const auto capture=[&](uint character,uint phase){if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();const auto name=Common::String::format("cabin-encounter-%u-phase%u.png",character,phase);Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());return out&&Image::writePNG(*out,_scene);};
 for(uint profile=0;profile<6;++profile){
  const uint character=profile&1,weapon=profile<2?(character?1:2):profile<4?6:11;
  if(character)_progress.startJill();else _progress.startChris();_progress.health=750;_progress.supplyDifficulty=0;
  if(!_progress.inventory.count(weapon)&&!_progress.inventory.add(weapon))return fail("Equipped intro weapon fixture did not fit inventory");
  if(!_progress.equipWeapon(weapon))return fail("Intro equipped weapon fixture failed");
  const Math::Vector3d entry(-150,100,-220);if(!loadRoom(3,0x14,&entry))return fail("Cabin original assets failed to load");
  for(uint n=0;n<3;++n)updateGameplayStep(33);if(_cabinEncounter||lisaModelsPresent())return fail("Encounter spawned before Crank collection");
  if(!stance(6))return fail("Crank cannot be selected on the actual floor");interact();finish(false);updateGameplayStep(33);
  if(_progress.inventory.count(60)||_progress.campaign.get(3,96)||_cabinEncounter)return fail("Declined Crank triggered encounter");
  const auto initialBag=_progress.inventory;while(_progress.inventory.add(6,1,1)){}const auto full=_progress.inventory;
  interact();finish(true);updateGameplayStep(33);if(_progress.inventory.count(60)||_progress.campaign.get(3,96)||_cabinEncounter||memcmp(full.slots,_progress.inventory.slots,sizeof(full.slots)))return fail("Full bag consumed Crank or started Lisa");
  _progress.inventory=initialBag;
  interact();finish(true);if(_progress.inventory.count(60)!=1||!_progress.campaign.get(3,96))return fail("Normal Crank pickup failed");
  if(character){const auto pending=_progress.campaign;
   if(!saveProgress("cabin-crank-pending-intro")||!loadProgress("cabin-crank-pending-intro")||_progress.campaign.get(1,45)||!_progress.campaign.get(3,96)||_progress.inventory.count(60)!=1)return fail("Previously collected Crank save failed its pending intro recovery");
   if(memcmp(pending.words,_progress.campaign.words,sizeof(pending.words)))return fail("Pending intro reload changed campaign flags");}
  // This fixture isolates the original return-path AEV. Separate cabin walking
  // proofs establish collision/ledge reachability; no campaign bit is injected.
  auto area=_events[5];area.enabled=true;Math::Vector3d trigger;for(const auto&p:area.polygon)trigger+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);trigger.y()=area.floor*50.f;
  debug("HD Cabin encounter trigger: area type%u floor%u height%u center%.2f,%.2f,%.2f",area.areaType,area.floor,area.height,trigger.x(),trigger.y(),trigger.z());
  _playerPosition=trigger;if(!insideAutomaticEvent(area,_playerPosition))return fail("Original AEV5 fixture is outside its volume");
  const auto bag=_progress.inventory;const uint health=_progress.health,equipped=_progress.equippedWeapon;
  updateGameplayStep(33);if(!_cabinEncounter||!cabinEncounterBusy()||!lisaModelsPresent())return fail("Collected Crank and original AEV5 did not start Lisa");
  uint last=~0U;uint ticks=0;
  for(;ticks<2400&&cabinEncounterBusy();++ticks){
   auto scene=_cabinEncounter;if(scene->failed)return fail("Actual intro operation refused");
   if(scene->intro.phase!=last){last=scene->intro.phase;if(!capture(profile,last))return fail("Intro capture failed");}
   if(_progress.campaign.get(1,45))return fail("Intro completion bit set before scene finishes");
   if(ticks==10){const uint phase=scene->intro.phase;const float remain=scene->intro.remaining,frame=_lisaNative[0]->_motion.controller.frame;
    _focusPaused=true;updateGameplayStep(100);_focusPaused=false;_inventoryOpen=true;updateGameplayStep(100);_inventoryOpen=false;
    if(phase!=scene->intro.phase||remain!=scene->intro.remaining||frame!=_lisaNative[0]->_motion.controller.frame)return fail("Pause/menu advanced Cabin intro");
    ProgressState rejected;if(writeProgress(_progress,"cabin-active-must-refuse",rejected))return fail("Save accepted during intro");_status.clear();
    const uint room=_room;useDoor();if(_room!=room)return fail("Player escaped scripted intro through a door");}
   updateGameplayStep(33);
  }
  if(cabinEncounterBusy()||!_cabinEncounter||_cabinEncounter->failed||!_cabinEncounter->completed||!_progress.campaign.get(1,45)||playerScriptOwned()||!_showPlayer)return fail("Lisa intro did not restore control and commit phase25");
  if(_progress.health!=health||_progress.equippedWeapon!=equipped||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots)))return fail("Intro healed/hurt player or changed inventory/equipment");
  if(!capture(profile,26))return fail("Live Lisa capture failed");
  const auto before=_playerPosition;for(uint heading=0;heading<8&&(_playerPosition-before).length()<1;++heading){_playerYaw=heading*float(M_PI)/4;_keys[0]=true;for(uint n=0;n<10;++n)updateGameplayStep(33);_keys[0]=false;}
  if((_playerPosition-before).length()<1)return fail("Normal walking remained locked after intro");
  KnifeTarget target;if(!cabinEncounterTarget(target))return fail("Lisa has no actual weapon target after intro");
  // Ordinary update path must produce real animated-joint contact, damage,
  // recovery and subsequent attacks, not a queued fixture-only hit.
  const uint startHealth=_progress.health;const auto actor=_lisaNative[0];uint combatTicks=0;
  for(;combatTicks<1500&&_progress.health==startHealth;++combatTicks){updateGameplayStep(33);if(_cabinEncounter->failed)return fail("Live Lisa model failed after intro");}
  if(_progress.health==startHealth||!_cabinEncounter->playerHits||_nativePlayer.receivedDirect!=1||_nativePlayer.receivedContact!=1)return fail("Lisa ordinary pursuit/attack failed to damage current player");
  if(startHealth-_progress.health!=_cabinEncounter->damage||_playerDamage.reaction<0)return fail("Lisa source hit did not select actual source damage/reaction");
  if(!capture(profile,27))return fail("Real contact capture failed");
  for(uint n=0;n<400&&_playerDamage.reaction>=0;++n){updatePlayer(33);}
  if(_playerDamage.reaction>=0)return fail("Actual Lisa hit did not return player control");
  // Exercise real world target selection/visibility and weapon dispatch.
  const auto priorWeapon=_progress.equippedWeapon;
  _progress.equippedWeapon=character?1:2;if(!selectWeaponBank(2))return fail("Knife model bank failed");
  const uint knifeHits=_cabinEncounter->weaponHits;bool knife=false;
  for(uint h=0;h<32&&!knife;++h){_playerYaw=h*float(M_PI)/16;if(!updatePose())return false;knife=applyKnifeContact(1);}
  if(!knife||_cabinEncounter->weaponHits!=knifeHits+1)return fail("Actual knife selector/visibility did not reach Lisa");
  _progress.equippedWeapon=6;if(!selectWeaponBank(6))return fail("Shotgun model bank failed");
  bool shot=false;for(uint h=0;h<32&&!shot;++h){_playerYaw=h*float(M_PI)/16;if(!updatePose())return false;shot=applyHandgunContact(1,_playerPosition,_playerYaw,_playerBonePose);}
  if(!shot||_cabinEncounter->stun!=300)return fail("Actual close Shotgun selector did not knock Lisa down");
  _progress.equippedWeapon=priorWeapon;if(!selectWeaponBank(firearmItem(priorWeapon)?priorWeapon:2))return false;

  const uint knockedHealth=_progress.health,knockedWeapons=_progress.equippedWeapon;
  uint downTicks=0;for(;downTicks<1200&&_cabinEncounter->actorPhase!=0;++downTicks)updateGameplayStep(33);
  if(_cabinEncounter->actorPhase!=0||_cabinEncounter->stun||_progress.health!=knockedHealth||_progress.equippedWeapon!=knockedWeapons)return fail("Lisa failed to get up without dying or changing player bag");
  ProgressState saved;if(!writeProgress(_progress,"cabin-encounter-finished",saved))return fail("Completed Cabin encounter could not save safely");
  const auto exit=_doors[0];if(!loadRoom(exit.stage,exit.room,&exit.destination,exit.cut,exit.yaw)||_cabinEncounter||lisaModelsPresent())return fail("Cabin exit leaked Lisa scene/model");
  if(!loadProgress("cabin-encounter-finished")||_stage!=3||_room!=0x14)return fail("Completed Cabin save did not restore");
  updateGameplayStep(33);if(!_cabinEncounter||!_cabinEncounter->completed||_cabinEncounter->active||!lisaModelsPresent()||_progress.inventory.count(60)!=1)return fail("Completed Cabin save replayed intro or lost its Crank/actor");
  if(_progress.health!=knockedHealth||_progress.equippedWeapon!=knockedWeapons)return fail("Restored encounter changed health/equipment");
  debug("HD Cabin encounter profile%u intro%u ticks; actor %.2f,%.2f,%.2f player %.2f,%.2f,%.2f target%u",character,ticks,_lisaNative[0]->position().x(),_lisaNative[0]->position().y(),_lisaNative[0]->position().z(),_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),target.actor);
 }
 if(!verifyCabinWalking(true))return fail("Natural Cabin entrance/pickup/ledge/encounter/escape/re-entry route failed");
 debug("HD Cabin encounter: PASS six Chris/Jill knife/Shotgun/Magnum profiles: actual Crank interaction, AEV5 admission, original26-phase event100, actual Lisa/children/chain/player models, pause/door/save locking, phase25 persistence, normal player movement, natural animated-joint hit and source damage/recovery, shotgun down/get-up, safe save/exit/restore without intro replay; all eight character/difficulty entrance-to-pickup-to-AEV5-to-escape walking routes");_status.clear();return true;
}
} }
