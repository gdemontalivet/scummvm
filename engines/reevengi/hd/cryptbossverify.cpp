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
bool ProbeEngine::verifyCryptBoss() {
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_automaticCamera=false;_roomMode=true;
 const auto fail=[&](const char *message){warning("HD crypt boss detail: %s",_status.c_str());_status=message;return false;};
 const auto capture=[&](const Common::String &name){
  if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();
  Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());const bool ok=out && Image::writePNG(*out,image);image.free();return ok;
 };
 for(uint difficulty=0;difficulty<4;++difficulty){
  _progress.startChris();_progress.supplyDifficulty=difficulty;_progress.campaign.set(1,49);_progress.campaign.set(3,106);
  for(uint bit=50;bit<=53;++bit)_progress.campaign.set(1,bit);
  if(!_progress.collectPickup(3,1,3) || !_progress.inventory.add(17,90,255) || !_progress.equipWeapon(3))return fail("Crypt fight fixture inventory failed");
  const Math::Vector3d spawn(-666,0,-3990);
  if(!loadRoom(1,11,&spawn,11,0))return false;
  if(!_enemies.actors.empty() || _progress.campaign.get(2,166) || _pickups.size()!=4 || pickupAvailable(_pickups[1],_progress))return fail("Crypt boss/reward appeared before the trigger");
  _playerPosition=Math::Vector3d(-40,0,-4100);
  if(!updateGraveyard(100) || !_graveyard.bossBusy() || _enemies.actors.size()!=1 || _enemies.models[0].name!="em1b" || _enemies.actors[0].persistentId!=166)return fail("Original automatic coffin trigger did not create the boss");
  const auto paused=_enemies.actors[0];_focusPaused=true;const bool focus=updateGraveyard(100),enemy=updateEnemies(100);_focusPaused=false;ProgressState illegal;
  if(focus || enemy || _enemies.actors[0].frame!=paused.frame || writeProgress(_progress,"openre-hd-crypt-boss-illegal-verify",illegal))return fail("Boss intro did not enforce focus/simulation/save gates");
  if(difficulty&1)skipCryptBoss();else for(uint tick=0;tick<50 && _graveyard.bossBusy();++tick)if(!updateGraveyard(100))return false;
  if(_graveyard.bossPhase!=3 || _enemies.actors[0].health!=_enemies.actors[0].maxHealth || _progress.campaign.get(2,166))return fail("Boss emergence did not enter live combat");
  const auto stairWalk=[&](){Math::Vector3d p(-666,0,-3990);for(uint step=0;step<100;++step)moveInRoom(_collisionMesh,p,Math::Vector3d(0,0,3));return p;};
  if(!_graveyard.gateClosed || stairWalk().z()>-3893.9f)return fail("Live crypt battle allowed walking out through the actual stair gate");
  if(writeProgress(_progress,"openre-hd-crypt-active-gate-verify",illegal))return fail("Live crypt fight was saved without its transient enemy owner");_status.clear();
  useDoor();if(_stage!=1 || _room!=11 || _doorTransition.active())return fail("Crypt exit did not lock during the live encounter");
  if(!difficulty){
   const auto oldPosition=_playerPosition;const float oldYaw=_playerYaw;
   _playerPosition=Math::Vector3d(-666,0,-3990);_playerYaw=0;memset(_keys,0,sizeof(_keys));_keys[0]=true;_running=true;
   for(uint tick=0;tick<100;++tick)updatePlayer(33);
   _keys[0]=false;_running=false;
   if(_playerPosition.z()>-3893.9f||_playerPosition.z()<-3970||fabsf(_playerPosition.y())>1)return fail("Animated running did not reach and stay inside the closed live crypt gate");
   debug("HD crypt live gate: actual running root stopped at %.2f/%.2f/%.2f",_playerPosition.x(),_playerPosition.y(),_playerPosition.z());
   _playerPosition=oldPosition;_playerYaw=oldYaw;
  }
  auto &actor=_enemies.actors[0];const auto &model=_enemies.models[0];const uint initial=actor.health;
  const auto origin=actor.position;for(uint tick=0;tick<8;++tick)updateEnemies(100);
  if((actor.position-origin).length()<5 || actor.position.y()>.1f || actor.position.y()<-.1f)return fail("Crypt boss pursuit is stuck or off the floor");
  // Prove real hand contact in the shared original attempt animation.
  const auto live=actor;const auto player=_playerPosition;const uint hp=_progress.health;
  actor.position=Math::Vector3d(-400,0,-4100);actor.yaw=0;actor.controller=15;actor.requestedParameter=0;actor.actionInitialized=false;
  _playerPosition=actor.position+Math::Vector3d(0,0,60);_playerYaw=float(M_PI);_playerDamage=PlayerDamageState();
  for(uint tick=0;tick<120 && _progress.health==hp;++tick)updateEnemies(34);
  const bool harmed=_progress.health<hp;actor=live;_playerPosition=player;_playerDamage=PlayerDamageState();if(!harmed)return fail("Original boss hand attack never harmed Chris");
  bool stance=false;for(uint i=0;i<32 && !stance;++i){const float angle=i*float(M_PI/16);auto point=actor.position-Math::Vector3d(sinf(angle)*300,0,cosf(angle)*300);float ground;
   if(!floorHeight(_collisionMesh,point.x(),point.z(),0,40,40,ground) || !roomSegmentClear(_collisionMesh,point+Math::Vector3d(0,100,0),actor.position+Math::Vector3d(0,100,0)))continue;
   point.y()=ground;_playerPosition=point;_playerYaw=angle+.5f;stance=true;
  }
  if(!stance || !updatePose())return fail("Crypt boss has no valid firing stance");
  _handgun=HandgunState();_knifeInput=KnifeInput();_knifeInput.ready=true;
  for(uint tick=0;tick<15;++tick)updatePlayer(100);
  if(_handgun.aimTarget!=0)return fail("Firearm autoaim does not acquire the crypt boss");
  uint hits=0,shots=0;_progress.handgunCriticalCounter=250; // Isolate finite ordinary packets; critical is tested separately.
  for(uint tick=0;tick<2500 && actor.combatPhase!=3 && _progress.health;++tick){
   const auto relative=actor.position-_playerPosition;_playerYaw=atan2f(relative.x(),relative.z());_knifeInput.ready=true;_knifeInput.height=actor.combatPhase==2 ? 2:1;
   KnifeTarget target;_knifeInput.attack=crimsonKnifeTarget(model,actor,target);_handgunReload=_progress.handgunRounds()==0;
   const uint before=actor.health,rounds=_progress.handgunRounds();updatePlayer(100);updateEnemies(100);updateGraveyard(100);
   hits+=actor.health<before;shots+=_progress.handgunRounds()<rounds;
  }
  _knifeInput=KnifeInput();_handgunReload=false;
  if(actor.health || actor.combatPhase!=3 || !hits || !shots || !_progress.health || !_progress.campaign.get(2,166) || _graveyard.bossPhase!=4 || !pickupAvailable(_pickups[1],_progress)){
   debug("HD crypt boss failed fight: diff%u initial%u player%u enemy%u phase%u motion%u controller%u frame%.2f recoil%u shots%u hits%u",difficulty,initial,_progress.health,actor.health,actor.combatPhase,actor.motion,actor.controller,actor.frame,actor.recoiling,shots,hits);capture("crypt-boss-failed.png");return fail("Live crypt battle did not finish through finite gun damage");
  }
  if(!capture(Common::String::format("crypt-boss-defeated-%u.png",difficulty)))return false;
  if(!_graveyard.gateClosed || _progress.campaign.get(4,85) || stairWalk().z()>-3893.9f)return fail("Boss death opened the stair gate before the coffin switch");
  const char *closedPrefix="openre-hd-crypt-closed-gate-verify";
  if(!saveProgress(closedPrefix) || !loadProgress(closedPrefix) || !_graveyard.gateClosed || _progress.campaign.get(4,85) || stairWalk().z()>-3893.9f)return fail("Defeated crypt gate failed actual saved reload before its switch");
  _handgun=HandgunState();_playerDamage=PlayerDamageState();_motionIndex=0;_motionFrame=0;updatePose();
  bool reachable=false;const auto &area=_events[19];
  for(uint angle=0;angle<32 && !reachable;++angle)for(uint radius:{0U,30U,60U}){Math::Vector3d center;for(const auto &v:area.polygon)center+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);const float yaw=angle*float(M_PI/16);const auto point=center-Math::Vector3d(sinf(yaw)*radius,0,cosf(yaw)*radius);float ground;
   if(!floorHeight(_collisionMesh,point.x(),point.z(),0,40,40,ground) || !canReachEvent(area,point,yaw))continue;_playerPosition=point;_playerYaw=yaw;reachable=true;break;
  }
  if(!reachable)return fail("Defeated crypt reward has no valid approach");
  interact();if(!_graveyard.bossRewardQuestion)return fail("Coffin switch prompt is missing");closeDialog(false);if(_progress.inventory.count(53) || _progress.campaign.get(3,107) || !_graveyard.gateClosed || _progress.campaign.get(4,85))return fail("Cancelled coffin switch changed its gate or reward");
  while(_progress.inventory.add(34,1,1)){}
  interact();while(!_dialogPages.empty())closeDialog(true);
  if(_progress.inventory.count(53) || _progress.campaign.get(3,107) || !pickupAvailable(_pickups[1],_progress))return fail("Full inventory consumed the crypt reward");
  if(_graveyard.gateClosed || !_progress.campaign.get(4,85) || stairWalk().z()<-3860)return fail("Accepted coffin switch did not open the real stair passage independently of a full bag");
  bool freed=false;for(uint slot=0;slot<_progress.inventory.capacity;++slot)if(_progress.inventory.slots[slot].item==34){_progress.inventory.remove(slot);_progress.inventory.compact();freed=true;break;}
  if(!freed)return fail("Full-inventory diagnostic could not free a slot");
  interact();while(!_dialogPages.empty())closeDialog(true);
  if(_progress.inventory.count(53)!=1 || !_progress.campaign.get(3,107) || pickupAvailable(_pickups[1],_progress) || !_events[22].enabled)return fail("Crypt reward did not collect exactly once");
  const char *prefix="openre-hd-crypt-boss-verify";
  if(!saveProgress(prefix) || !loadProgress(prefix) || !_enemies.actors.empty() || !_progress.campaign.get(2,166) || _progress.inventory.count(53)!=1 || pickupAvailable(_pickups[1],_progress))return fail("Defeated boss/reward failed actual disk reload");
  auto &manager=*_system->getSavefileManager();for(const char *suffix:{"-a.sav","-b.sav"}){manager.clearError();manager.removeSavefile(Common::String(prefix)+suffix);}
  debug("HD crypt boss difficulty%u: PASS health%u, %u finite gun hits/%u shots, live pursuit/contact, original em1b and reward53, disk reload",difficulty,initial,hits,shots);
 }
 debug("HD crypt boss: PASS all4 original health profiles, trigger, emergence/skip, live pursuit/hand contact/finite firearm damage/autoaim, actual stair collision locked through death until accepted coffin switch, cancelled/full-bag/confirmed reward107 and disk reload. Full intro presentation and enemy-attached chain remain separate.");return true;
}
} }
