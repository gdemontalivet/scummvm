/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/opening.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/system.h"
#include "image/png.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyKitchen(){
 const auto fail=[&](const char *message){warning("HD kitchen detail: %s; %s",message,_status.c_str());_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;
 const Math::Vector3d entry(-526.7700805664062f,0,-294.9191589355469f);
 const auto settle=[&](){while(!_dialogPages.empty())closeDialog(true);};
 const auto stance=[&](uint area){
  if(area>=_events.size())return false;const auto &event=_events[area];Math::Vector3d center;
  for(const auto &v:event.polygon)center+=Math::Vector3d(v.getX()/event.polygon.size(),0,v.getY()/event.polygon.size());
  for(uint heading=0;heading<32;++heading)for(float range:{0.f,35.f,65.f,95.f}){
   const float yaw=heading*float(M_PI/16);auto point=center-Math::Vector3d(sinf(yaw)*range,0,cosf(yaw)*range);float ground;
   if(!floorHeight(_collisionMesh,point.x(),point.z(),0,40,40,ground))continue;point.y()=ground;
   if(!canReachEvent(event,point,yaw))continue;_playerPosition=point;_playerYaw=yaw;return true;
  }return false;
 };
 const auto capture=[&](const Common::String &name){
  if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();
  Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());const bool ok=out && Image::writePNG(*out,image);image.free();return ok;
 };
 uint profiles=0,pickups=0;
 for(uint character=0;character<2;++character)for(uint difficulty=0;difficulty<4;++difficulty){
  if(character)_progress.startJill(difficulty);else _progress.startChris(difficulty);
  if(!loadRoom(2,0x1c,&entry,0,-1.047198057f))return fail("Kitchen room entry failed");
  const uint expected=character ? (difficulty==2 ? 0:difficulty==1 ? 1:2):(difficulty==2 ? 1:difficulty==1 ? 2:3);
  if(!_kitchen.loaded || _pickups.size()!=expected || _kitchen.insects.size()!=12 || _enemies.actors.size()!=(character ? 1U:2U))return fail("Kitchen initial pickups/actors/insects differ from source");
  for(const auto &a:_enemies.actors){const auto &model=_enemies.models[a.model];
   if(!ordinaryZombieProfile(2,0x1c,a.persistentId,model.name) || a.position!=_enemySpawns.spawns[a.source].position || a.pose.empty())return fail("Kitchen initial enemy identity or placement differs");
   if(a.persistentId==147 && (a.health || a.motion!=92 || a.frame!=9))return fail("Original kitchen body is not in its authored dead pose");
   if(a.persistentId==139 && (!a.health || !a.frozen || a.motion!=25))return fail("Under-table zombie was not held for event103");
  }
  for(uint i=0;i<_pickups.size();++i){const auto p=_pickups[i];
   if(!stance(p.event) || currentInteraction()!=int(p.event))return fail("Kitchen pickup has no reachable original interaction");
   const auto before=_progress;interact();if(!_pendingPickup)return fail("Kitchen pickup did not offer confirmation");
   while(!_dialogPages.empty())closeDialog(false);
   if(_progress.campaign.get(3,p.collectedBit) || _progress.inventory.count(p.item)!=before.inventory.count(p.item))return fail("Declined kitchen pickup changed ownership");
   if(p.item==44){const Inventory bag=_progress.inventory;while(_progress.inventory.add(34)){};interact();settle();
    if(_progress.campaign.get(3,p.collectedBit) || _progress.inventory.count(44))return fail("Full bag consumed the Old Key");_progress.inventory=bag;
   }
   interact();settle();
   if(!_progress.campaign.get(3,p.collectedBit) || pickupAvailable(p,_progress))return fail("Confirmed kitchen pickup was not collected");
   if(p.item==112 ? _progress.defensiveDaggers!=before.defensiveDaggers+1 : _progress.inventory.count(p.item)!=before.inventory.count(p.item)+p.quantity)return fail("Kitchen pickup quantity or defensive counter differs");++pickups;
  }
  ++profiles;
 }
 // Both complete source ambush branches, live controller release and disk state.
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();
  if(!loadRoom(2,0x1c,&entry,0,-1.047198057f))return false;
  const auto insects=_kitchen.insects;_focusPaused=true;updateKitchen(100);_focusPaused=false;
  if(_kitchen.insects[0].control.position.x!=insects[0].control.position.x)return fail("Kitchen ambient actors advanced without focus");
  for(uint cut=0;cut<7;++cut){if(!loadBackground(cut) || !capture(Common::String::format("kitchen-%s-initial-%u.png",character ? "jill":"chris",cut)))return false;}
  // First entry uses operation0/no2 (AEV1), enabled by the original callback.
  bool contacted=false;Math::Vector3d trigger;float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
  for(const auto &v:_events[1].polygon){left=MIN(left,v.getX());right=MAX(right,v.getX());top=MIN(top,v.getY());bottom=MAX(bottom,v.getY());}
  for(float x=left-19;x<=right+19 && !contacted;x+=5)for(float z=top-19;z<=bottom+19 && !contacted;z+=5){float ground;
   if(!floorHeight(_collisionMesh,x,z,0,40,40,ground))continue;trigger=Math::Vector3d(x,ground,z);contacted=kitchenAmbushContact(_events[1],trigger);
  }
  if(!contacted)return fail("Kitchen ambush contact has no supported player stance");_playerPosition=trigger;
  if(!updateKitchen(100) || !_kitchen.phase || _progress.campaign.get(1,40))return fail("Kitchen contact did not begin the original ambush");
  if(!capture(character ? "kitchen-jill-after-movie.png":"kitchen-chris-after-movie.png"))return false;
  const auto frozenPosition=_playerPosition;const float wait=_kitchen.wait;_keys[0]=true;updatePlayer(100);_keys[0]=false;
  if(_playerPosition!=frozenPosition)return fail("Kitchen scene accepted walking input");
  _focusPaused=true;updateKitchen(100);_focusPaused=false;if(_kitchen.wait!=wait)return fail("Kitchen scene advanced without focus");
  ProgressState saved;if(writeProgress(_progress,"hd-kitchen-busy",saved))return fail("Kitchen scene permitted a mid-event save");
  uint phases=0,last=0;
  for(uint tick=0;tick<300 && kitchenBusy();++tick){updateKitchen(100);if(_kitchen.phase!=last){last=_kitchen.phase;++phases;if(!capture(Common::String::format("kitchen-%s-phase-%u.png",character ? "jill":"chris",last)))return false;}}
  if(kitchenBusy() || !_progress.campaign.get(1,40) || _enemies.actors.size()!=(character ? 2U:3U))return fail("Kitchen ambush did not finish into original actor count");
  int target=-1;for(uint i=0;i<_enemies.actors.size();++i)if(_enemies.actors[i].persistentId==138)target=i;
  if(target<0 || !_enemies.actors[target].health || _enemies.actors[target].frozen)return fail("Kitchen ambush zombie did not enter live combat");
  // The source actor must actually leave its entrance placement during normal
  // pursuit; a decoded actor hidden behind the door is not an encounter.
  const auto appeared=_enemies.actors[target].position;
  for(uint tick=0;tick<25;++tick)updateEnemies(100);
  if((_enemies.actors[target].position-appeared).length()<5)return fail("Kitchen ambush actor cannot emerge into normal pursuit");
  if(!capture(character ? "kitchen-jill-live-emergence.png":"kitchen-chris-live-emergence.png"))return false;
  // Actual finite Shotgun action, using a supported floor stance and the normal
  // player/enemy updates. Fixtures isolate combat from earlier acquisition.
  if(!_progress.inventory.count(6) && !_progress.inventory.add(6,1))return fail("Cannot prepare owned Shotgun combat fixture");
  for(auto &slot:_progress.inventory.slots)if(slot.item==6)slot.ammunition=6;
  if(!_progress.equipWeapon(6) || !selectWeaponBank(6))return false;
  bool fighting=false;
  for(uint h=0;h<32 && !fighting;++h){const float yaw=h*float(M_PI/16);auto &a=_enemies.actors[target];
   auto point=a.position-Math::Vector3d(sinf(yaw)*150,0,cosf(yaw)*150);float floor;
   if(!floorHeight(_collisionMesh,point.x(),point.z(),0,40,40,floor) || !roomSegmentClear(_collisionMesh,point+Math::Vector3d(0,100,0),a.position+Math::Vector3d(0,100,0)))continue;
   point.y()=floor;_playerPosition=point;_playerYaw=yaw;_motionIndex=0;_motionFrame=0;updatePose();fighting=true;
  }
  if(!fighting)return fail("Kitchen ambush zombie has no combat stance");
  const uint hp=_enemies.actors[target].health;_knifeInput.ready=true;_knifeInput.attack=true;_knifeInput.height=1;
  for(uint tick=0;tick<120 && _enemies.actors[target].health==hp;++tick)updatePlayer(100);
  _knifeInput=KnifeInput();
  if(_enemies.actors[target].health>=hp || _progress.firearmRounds(6)>=6)return fail("Kitchen live Shotgun hit failed");
  auto &a=_enemies.actors[target];
  // Finish with finite actual firearm contacts; settled downed shots remain
  // governed by the existing low-aim volume and recovery policy.
  for(uint shots=0;shots<5 && a.health;++shots){
   for(uint tick=0;tick<150 && (a.combatPhase==1 || a.waking || a.hitInvulnerability>=1);++tick)updateEnemies(100);
   const auto d=a.position-_playerPosition;_playerYaw=atan2f(d.x(),d.z());_motionIndex=0;_motionFrame=0;updatePose();
   if(!_progress.firearmRounds(6))break;
   _knifeInput.ready=true;_knifeInput.attack=true;_knifeInput.height=a.combatPhase==2 ? 2:1;_handgun=HandgunState();
   const uint rounds=_progress.firearmRounds(6);for(uint tick=0;tick<60 && _progress.firearmRounds(6)==rounds;++tick)updatePlayer(100);_knifeInput=KnifeInput();
  }
  if(a.health)return fail("Kitchen zombie did not die under finite normal weapon actions");
  for(uint tick=0;tick<100 && a.combatPhase!=3;++tick)updateEnemies(100);
  if(!_progress.campaign.get(2,138))return fail("Kitchen combat death lost its persistent identity");
  if(!saveProgress("hd-kitchen-verify") || !loadProgress("hd-kitchen-verify"))return false;
  if(!_progress.campaign.get(1,40) || !_progress.campaign.get(2,138) || kitchenBusy())return fail("Kitchen save/load lost ambush/death state");
  if(!loadRoom(2,0x1c,&entry,0,-1.047198057f))return false;
  if(_enemies.actors.size()!=(character ? 2U:3U))return fail("Kitchen room return selected the wrong source profile");
  for(const auto &actor:_enemies.actors)if(actor.persistentId==138 && actor.health)return fail("Defeated kitchen zombie respawned alive");
  debug("HD kitchen branch: %s, %u source scene phases, live finite-ammo hit/death and saved return PASS",character ? "Jill":"Chris",phases);
 }
 // Elevator call: power refusal, cancel, original moving model/curve, pause,
 // arrival/return state, and the existing reciprocal doorway owner.
 _progress.startChris();_progress.campaign.set(1,40);
 if(!loadRoom(2,0x1c,&entry,0) || _kitchen.elevatorY!=500 || !stance(2))return fail("Original raised elevator or switch is absent");
 interact();if(_dialogPages.empty() || _kitchen.question)return fail("Unpowered kitchen elevator did not refuse through its message");settle();
 _progress.campaign.set(1,34);if(!stance(2))return false;interact();if(!_kitchen.question)return fail("Powered elevator did not offer its original question");while(!_dialogPages.empty())closeDialog(false);
 if(_kitchen.lowering || _progress.campaign.get(1,43))return fail("Declined elevator call changed the platform state");
 interact();settle();if(!_kitchen.lowering)return fail("Confirmed elevator call did not begin source motion");
 const float high=_kitchen.elevatorY;_focusPaused=true;updateKitchen(100);_focusPaused=false;if(_kitchen.elevatorY!=high)return fail("Elevator moved without focus");
 for(uint i=0;i<50;++i)updateKitchen(100);
 if(!loadBackground(6) || !capture("kitchen-elevator-moving.png"))return false;
 for(uint i=0;i<200 && _kitchen.lowering;++i)updateKitchen(100);
 if(_kitchen.lowering || _kitchen.elevatorY!=0 || !_doors[2].enabled || _events[2].enabled || !_progress.campaign.get(1,43))return fail("Elevator did not finish at its original lower stop and enable exit");
 if(!capture("kitchen-elevator-lowered.png") || !saveProgress("hd-kitchen-lift") || !loadProgress("hd-kitchen-lift") || _kitchen.elevatorY!=0)return fail("Elevator state did not survive disk reload");
 // Follow both real elevator destinations, with the original room200 contact
 // task selecting the opposite floor automatically rather than a door loop.
 const auto liftExit=_doors[2];
 if(!loadRoom(liftExit.stage,liftExit.room,&liftExit.destination,liftExit.cut,liftExit.yaw))return fail("Kitchen elevator room could not load");
 if(_room!=0 || !_kitchen.travelFromKitchen || !kitchenBusy())return fail("Kitchen elevator ride did not retain entry side");
 _focusPaused=true;const auto travelWait=_kitchen.wait;updateKitchen(100);_focusPaused=false;if(_kitchen.wait!=travelWait)return fail("Elevator ride advanced without focus");
 for(uint tick=0;tick<100 && _room==0;++tick)updateKitchen(100);
 if(_stage!=2 || _room!=0x13)return fail("Kitchen elevator looped to the same floor");
 int back=-1;for(uint i=0;i<_doors.size();++i)if(_doors[i].stage==2 && _doors[i].room==0)back=i;
 if(back<0)return fail("Upper elevator reciprocal door is absent");const auto upperExit=_doors[back];
 if(!loadRoom(upperExit.stage,upperExit.room,&upperExit.destination,upperExit.cut,upperExit.yaw))return false;
 for(uint tick=0;tick<100 && _room==0;++tick)updateKitchen(100);
 if(_stage!=2 || _room!=0x1c || _kitchen.elevatorY!=0 || !_progress.campaign.get(1,43))return fail("Upper elevator failed to return to lowered kitchen platform");
 debug("HD kitchen: PASS %u C/J/difficulty profiles, %u actual pickup/cancel/full-bag transactions, Old Key/dagger/ammunition, original movie/focus/skip, both source ambushes, normal weapon/death/return/save, twelve original em60 insects, powered elevator call/cancel/motion/focus/saved exit",profiles,pickups);return true;
}
} }
