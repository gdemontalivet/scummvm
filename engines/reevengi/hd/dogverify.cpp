/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLiveDogCombat(){
 if(_stage!=2 || _room!=3 || _enemies.actors.empty())return false;
 const ProgressState progress=_progress;const EnemyScene enemies=_enemies;const CampaignRandom random=_campaignRandom;
 const Math::Vector3d position=_playerPosition;const float yaw=_playerYaw;
 const auto restore=[&](){_progress=progress;_enemies=enemies;_campaignRandom=random;_playerPosition=position;_playerYaw=yaw;
  _playerDamage=PlayerDamageState();_dogGraze=DogGraze();_handgun=HandgunState();_knifeInput=KnifeInput();_knife=KnifeState();memset(_keys,0,sizeof(_keys));_motionIndex=0;_motionFrame=0;updatePose();};
 const auto fail=[&](const char *message){warning("HD live dog failure: %s; %s",message,_status.c_str());restore();_status=message;return false;};
 // Authored spawn, source AI and actual room collision. No attack-state,
 // motion-frame, damage or death injection in either replay.
 for(uint i=1;i<_enemies.actors.size();++i)_enemies.actors[i].frozen=true;
 EnemyActor &dog=_enemies.actors[0];dog.dog.released=true;
 bool placed=false;
 for(uint angle=0;angle<32 && !placed;++angle){
  const float heading=angle*float(M_PI/16);Math::Vector3d feet=dog.position-Math::Vector3d(sinf(heading)*180,0,cosf(heading)*180);float floor;
  if(!floorHeight(_collisionMesh,feet.x(),feet.z(),dog.position.y(),40,40,floor))continue;feet.y()=floor;
  if(!roomSegmentClear(_collisionMesh,dog.position+Math::Vector3d(0,50,0),feet+Math::Vector3d(0,90,0)))continue;
  _playerPosition=feet;_playerYaw=heading;placed=true;
 }
 if(!placed)return fail("No supported live dog combat stance");
 _progress.health=_progress.maxHealth;_playerDamage=PlayerDamageState();_knifeInput=KnifeInput();
 const Math::Vector3d combatPosition=_playerPosition;const float combatYaw=_playerYaw;const EnemyScene liveStart=_enemies;
 const uint hp=_progress.health;uint controllers[12]={};
 for(uint tick=0;tick<2400 && _progress.health==hp;++tick){
  updatePlayer(33);updateEnemies(33);if(dog.controller<12)++controllers[dog.controller];
 }
 if(_progress.health>=hp){warning("HD dog AI witness: position%.2f %.2f %.2f, state%u/%u, motion%u frame%.2f, visits5=%u6=%u7=%u; player%.2f %.2f %.2f",dog.position.x(),dog.position.y(),dog.position.z(),dog.controller,dog.dog.substate,dog.motion,dog.frame,controllers[5],controllers[6],controllers[7],_playerPosition.x(),_playerPosition.y(),_playerPosition.z());return fail("Unmodified roaming dog never damaged the stationary player");}
 const uint damage=hp-_progress.health;
 _enemies=liveStart;_playerPosition=combatPosition;_playerYaw=combatYaw;_progress.health=hp;
 _playerDamage=PlayerDamageState();_dogGraze=DogGraze();_handgun=HandgunState();_knifeInput=KnifeInput();
 _progress.inventory=Inventory();
 if(!_progress.inventory.addHandgun(15) || !_progress.inventory.add(17,90,999) || !_progress.equipWeapon(3))return fail("Cannot prepare live handgun ownership fixture");
 _knifeInput.ready=true;_knifeInput.attack=true;_knifeInput.height=1;
 uint shots=0,oldRounds=_progress.handgunRounds();const uint dogHp=_enemies.actors[0].health;
 for(uint tick=0;tick<4000 && _enemies.actors[0].health && _progress.health;++tick){
  const Math::Vector3d toward=_enemies.actors[0].position-_playerPosition;
  const float difference=atan2f(sinf(atan2f(toward.x(),toward.z())-_playerYaw),cosf(atan2f(toward.x(),toward.z())-_playerYaw));
  // A player must turn when a dog runs behind them. Exercise the actual
  // turn keys, then release/re-enter ready to restore automatic targeting.
  const bool turning=fabsf(difference)>.6f;
  _keys[2]=turning && difference>0;_keys[3]=turning && difference<0;
  _knifeInput.ready=!turning;_knifeInput.attack=!turning;
  if(!_progress.handgunRounds())_handgunReload=true;
  updatePlayer(33);updateEnemies(33);
  const uint rounds=_progress.handgunRounds();if(rounds<oldRounds)shots+=oldRounds-rounds;oldRounds=rounds;
 }
 if(_enemies.actors[0].health || !shots || !_progress.campaign.get(2,_enemies.actors[0].persistentId)){
  warning("HD dog live gun witness: HP%u/%u, playerHP%u, shots%u, dog state%u/%u position%.2f %.2f %.2f, aim%d height%u phase%u",_enemies.actors[0].health,dogHp,_progress.health,shots,_enemies.actors[0].controller,_enemies.actors[0].dog.substate,_enemies.actors[0].position.x(),_enemies.actors[0].position.y(),_enemies.actors[0].position.z(),_handgun.aimTarget,_handgun.height,uint(_handgun.phase));
  return fail("Moving dog survived the normal handgun/auto-aim replay");
 }
 const auto &solved=_enemies.actors[0];const auto &model=_enemies.models[solved.model];
 if(!model.chain.nodes.empty()){
  if(solved.chainPoints.size()!=9 || solved.chainFrames.size()!=9)return fail("Live collar chain was not simulated");
  const float fall=solved.chainPoints[0].position.y()-solved.chainPoints.back().position.y();
  if(fall<10)return fail("Live collar chain remained vertically extended above its anchor");
  EnemyActor paused=solved;const auto before=paused.chainPoints;
  if(!poseEnemy(model,paused,_status))return false;
  for(uint n=0;n<before.size();++n)if(before[n].position!=paused.chainPoints[n].position || before[n].previous!=paused.chainPoints[n].previous)return fail("Drawing a dog advanced chain physics");
 }
 debug("HD live dog combat: PASS: original AI caused%u damage; moving dog%uHP defeated with%u real normal-aim handgun shots; original death bit, animated target bones and solved/skinned collar chain",damage,dogHp,shots);
 // Controlled accepted packets on the installed normal/collar models.
 // Character rules must select a playable reaction as well as different HP.
 uint characterPackets=0;
 for(const auto &original:liveStart.actors)for(uint character:{0U,1U})for(uint weapon:{0U,1U}){
  EnemyActor actor=original;actor.frozen=false;actor.health=actor.maxHealth=1300;actor.combatPhase=0;actor.hitInvulnerability=0;
  const auto &bank=liveStart.models[actor.model];CampaignRandom rng=random,expected=random;
  const Math::Vector3d attacker=actor.position+Math::Vector3d(0,0,weapon ? 300 : 50);
  if(!applyDogWeapon(actor,bank,attacker,weapon!=0,rng,weapon!=0,weapon!=0,character))return fail("Installed dog rejected a character-specific weapon packet");
  const uint remaining=weapon ? (character ? 550:750) : (character ? 1192:1120);
  expected.next();
  if(actor.health!=remaining || memcmp(rng.words,expected.words,sizeof(rng.words)) || (weapon && (actor.combatPhase==1)!=(character==1)))return fail("Installed dog character damage/range or random-word boundary changed");
  if(!poseEnemy(bank,actor,_status))return fail("Installed character-specific dog reaction could not be posed");
  for(uint tick=0;tick<300 && actor.combatPhase;++tick){Math::Vector3d delta;
   if(!advanceDog(actor,bank,attacker,attacker,0,true,100,rng,delta) || !poseEnemy(bank,actor,_status))return fail("Installed character-specific dog reaction froze");
  }
  if(actor.combatPhase || actor.health!=remaining)return fail("Installed character-specific dog reaction did not recover alive");
  ++characterPackets;
 }
 debug("HD dog character rules: PASS %u installed normal/collar Chris/Jill knife and300-unit head Shotgun packets, unchanged random consumption and animated recovery",characterPackets);
 // Real dog motion banks must also recover after a nonlethal strong
 // Shotgun reaction, including both mirrored side falls.
 uint strongFalls=0;
 for(const auto &original:liveStart.actors)for(uint direction=0;direction<4;++direction){
  EnemyActor actor=original;actor.frozen=false;actor.health=actor.maxHealth=1300;actor.combatPhase=0;actor.hitInvulnerability=0;
  const auto &bank=liveStart.models[actor.model];CampaignRandom rng=random;
  const float angle=actor.yaw+(direction==0 ? 0 : direction==1 ? float(M_PI) : direction==2 ? float(M_PI/2) : -float(M_PI/2));
  const Math::Vector3d attacker=actor.position+Math::Vector3d(sinf(angle)*50,0,cosf(angle)*50);
  if(!applyDogWeapon(actor,bank,attacker,true,rng,true,true) || actor.health!=550 || actor.combatPhase!=1)return fail("Installed strong Shotgun reaction did not start its nonlethal fall");
  for(uint tick=0;tick<300 && actor.combatPhase;++tick){Math::Vector3d delta;
   if(!advanceDog(actor,bank,attacker,attacker,0,true,100,rng,delta) || !poseEnemy(bank,actor,_status))return fail("Installed strong dog fall/get-up froze");
  }
  if(actor.combatPhase || actor.health!=550)return fail("Installed strong dog fall did not recover alive");
  if(!applyDogWeapon(actor,bank,attacker,true,rng,true))return fail("Installed recovered dog refused the finishing shell");
  for(uint tick=0;tick<300 && actor.combatPhase!=3;++tick){Math::Vector3d delta;
   if(!advanceDog(actor,bank,attacker,attacker,0,true,100,rng,delta) || !poseEnemy(bank,actor,_status))return fail("Installed finishing dog fall froze");
  }
  if(actor.health || actor.combatPhase!=3)return fail("Installed dog finishing shell did not settle its corpse");++strongFalls;
 }
 debug("HD dog strong reactions: PASS %u original normal/collar directional fall, living get-up and finishing-death sequences",strongFalls);
 // Repeat with the real Shotgun controller/autoaim and authored collar
 // spawns. Count registered hits separately from shells that miss a running dog.
 for(uint difficulty:{0U,3U}){
  _progress=progress;_progress.supplyDifficulty=difficulty;_progress.health=_progress.maxHealth;
  CampaignRandom rng=random;EnemyScene shotgunDogs;
  if(!prepareBalconyDogs(_enemySpawns,_progress,shotgunDogs,rng,true) || shotgunDogs.actors.empty())return fail("Shotgun dog source initialization failed");
  _enemies=shotgunDogs;_campaignRandom=rng;for(uint i=1;i<_enemies.actors.size();++i)_enemies.actors[i].frozen=true;
  bool closeStance=false;
  for(uint angle=0;angle<32 && !closeStance;++angle){
   const auto &enemy=_enemies.actors[0];const float heading=angle*float(M_PI/16);auto feet=enemy.position-Math::Vector3d(sinf(heading)*180,0,cosf(heading)*180);float floor;
   if(!floorHeight(_collisionMesh,feet.x(),feet.z(),enemy.position.y(),40,40,floor))continue;feet.y()=floor;
   if(!roomSegmentClear(_collisionMesh,enemy.position+Math::Vector3d(0,50,0),feet+Math::Vector3d(0,90,0)))continue;
   _playerPosition=feet;_playerYaw=heading;closeStance=true;
  }
  if(!closeStance)return fail("No supported close Shotgun dog stance");
  _playerDamage=PlayerDamageState();_dogGraze=DogGraze();_handgun=HandgunState();_knifeInput=KnifeInput();memset(_keys,0,sizeof(_keys));
  _progress.inventory=Inventory();if(!_progress.inventory.add(6))return fail("Cannot prepare Shotgun ownership fixture");
  _progress.inventory.slots[0].ammunition=6;if(!_progress.equipWeapon(6))return fail("Cannot equip Shotgun ownership fixture");
  uint hits=0,shells=0;const uint initial=_enemies.actors[0].health;bool fell=false;
  for(uint tick=0;tick<3000 && _enemies.actors[0].combatPhase!=3 && _progress.health;++tick){
   const auto &enemy=_enemies.actors[0];const Math::Vector3d toward=enemy.position-_playerPosition;
   const float difference=atan2f(sinf(atan2f(toward.x(),toward.z())-_playerYaw),cosf(atan2f(toward.x(),toward.z())-_playerYaw));
   const bool turning=fabsf(difference)>.08f;_keys[2]=turning && difference>0;_keys[3]=turning && difference<0;
   _knifeInput.ready=!turning;_knifeInput.attack=!turning && enemy.health && enemy.hitInvulnerability<1;
   const uint health=enemy.health,rounds=_progress.firearmRounds(6);
   updatePlayer(33);
   if(_progress.firearmRounds(6)<rounds && _enemies.actors[0].health==health)debug("HD dog Shotgun miss: height%u aim%d manual%u distance%.2f difference%.3f dogmotion%u player%.1f,%.1f,%.1f dog%.1f,%.1f,%.1f",_handgun.height,_handgun.aimTarget,_handgun.manualAim,toward.length(),difference,enemy.motion,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),enemy.position.x(),enemy.position.y(),enemy.position.z());
   updateEnemies(33);hits+=_enemies.actors[0].health<health;shells+=_progress.firearmRounds(6)<rounds;
   fell|=_enemies.actors[0].combatPhase==1;
  }
  if(_enemies.actors[0].health || _enemies.actors[0].combatPhase!=3 || !fell || !hits || hits>3 || !_progress.campaign.get(2,_enemies.actors[0].persistentId)){
   warning("HD live dog Shotgun witness: difficulty%u HP%u/%u phase%u motion%u frame%.2f hits%u shells%u player%u",difficulty,_enemies.actors[0].health,initial,_enemies.actors[0].combatPhase,_enemies.actors[0].motion,_enemies.actors[0].frame,hits,shells,_progress.health);
   return fail("Live Shotgun dog fight failed to reach an animated corpse within source damage bounds");
  }
  if(difficulty==3 && (initial>650 || hits>2))return fail("Very Easy Shotgun dog exceeded original health/hit bounds");
  debug("HD live dog Shotgun: PASS difficulty%u %uHP, %u hits/%u shells, animated fall and settled corpse",difficulty,initial,hits,shells);
 }
 restore();return true;
}
} }
