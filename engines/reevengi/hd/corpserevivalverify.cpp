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
bool ProbeEngine::verifyCorpseRevival(){
 const auto fail=[&](const char *message){warning("HD corpse revival detail: %s",_status.c_str());_status=message;warning("HD corpse revival: %s",message);return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;_roomMode=_automaticCamera=true;
 _progress.startChris();_progress.campaign.set(1,3);_progress.campaign.set(0,3);if(!_progress.equipWeapon(2))return fail("Original personal knife missing");
 const Math::Vector3d entry(-406.190002f,400.240112f,244.433f);
 if(!loadRoom(1,3,&entry,0,0) || _enemies.actors.size()!=1)return fail("Original ordinary opening zombie unavailable");
 const auto capture=[&](const char *name){
  if(!ConfMan.hasKey("hd_transition_capture"))return true;
  if(_enemies.actors.empty())return false;
  // Show the actor's actual camera region, not the remote test player's
  // approach view. Reject screenshots that hide the model behind scenery.
  if(!loadBackground(selectCamera(_cameraRegions,_enemies.actors[0].position,_cameraIndex)))return false;
  draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();
  Common::Array<EnemyActor> hidden;_enemies.actors.swap(hidden);draw();auto *empty=_system->lockScreen();uint visible=0;
  for(int y=0;y<image.h-24;++y)for(int x=0;x<image.w;++x)visible+=image.getPixel(x,y)!=empty->getPixel(x,y);
  _system->unlockScreen();_enemies.actors.swap(hidden);
  Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
  const bool ok=visible>100 && out && Image::writePNG(*out,image);image.free();
  debug("HD corpse revival actual raster: %s cut%u visible%u",name,_cameraIndex,visible);return ok;
 };
 // Exercise the actual finite knife-contact/damage transaction and complete
 // original recovery/fall clips, with fixture player approaches on real SBC.
 // No enemy HP, lethal bits, deadline or elapsed-time scale is granted.
 const auto defeat=[&](){uint hits=0;for(uint attack=0;attack<300 && _enemies.actors[0].health;++attack){
  bool hit=false;auto &actor=_enemies.actors[0];
  for(uint side=0;side<16 && !hit;++side)for(uint distance:{80U,60U,40U,100U}){
   const float angle=side*float(M_PI/8);auto feet=actor.position-Math::Vector3d(sinf(angle)*distance,0,cosf(angle)*distance);float floor;
   if(!floorHeight(_collisionMesh,feet.x(),feet.z(),actor.position.y(),40,40,floor))continue;
   feet.y()=floor;_playerPosition=feet;_playerYaw=angle;_motionIndex=0;_motionFrame=0;if(!updatePose())return false;
   if(applyKnifeContact(actor.combatPhase==2 ? 2:1)){hit=true;++hits;break;}
  }
  _playerPosition=actor.position+Math::Vector3d(0,0,10000);
  for(uint frame=0;frame<30;++frame)updateEnemies(100);
  if(!hit && attack>5){debug("HD corpse revival contact stalled HP%u phase%u motion%u frame%.2f inv%.2f",actor.health,actor.combatPhase,actor.motion,actor.frame,actor.hitInvulnerability);return false;}
 }
 for(uint frame=0;frame<100 && _enemies.actors[0].combatPhase!=3;++frame)updateEnemies(100);
 debug("HD corpse revival finite knife transaction: hits%u HP%u phase%u",hits,_enemies.actors[0].health,_enemies.actors[0].combatPhase);
 return hits && !_enemies.actors[0].health && _enemies.actors[0].combatPhase==3;};
 if(!defeat())return fail("Ordinary finite knife damage did not produce an actual settled corpse");
 const auto *record=findCorpse(_progress.corpses,18);
 if(!record || record->deadline<=_progress.corpses.clock || _progress.zombieHeadDestroyed(18) || !_progress.campaign.get(2,18))return fail("First lethal transaction did not arm the original timer");
 const float deadline=record->deadline;const auto body=_enemies.actors[0];const auto savedRecord=*record;
 if((savedRecord.position-body.position).length()>.01f)return fail("Settled death transform was not retained");
 _playerPosition=entry;if(!loadBackground(0) || !capture("corpse-ordinary-held.png"))return false;
 const float prior=_progress.corpses.clock;const auto rng=_campaignRandom;
 for(bool *pause:{&_paused,&_focusPaused,&_gameMenuOpen,&_inventoryOpen,&_boxOpen,&_examineOpen,&_filesOpen}){*pause=true;updateCorpseMemory(100);*pause=false;}
 _saveMenuMode=kSaveMenuLoad;updateCorpseMemory(100);_saveMenuMode=kSaveMenuNone;updateCorpseMemory(0);
 if(_progress.corpses.clock!=prior || memcmp(rng.words,_campaignRandom.words,sizeof(rng.words)))return fail("Paused or zero-time update consumed gameplay time/RNG");
 const char *prefix="hd-corpse-revival-verify";
 if(!saveProgress(prefix) || !loadProgress(prefix))return fail("Pending original corpse failed native disk roundtrip");
 if(_progress.corpses.clock!=prior || !findCorpse(_progress.corpses,18) || findCorpse(_progress.corpses,18)->deadline!=deadline || _enemies.actors[0].health)return fail("Pending save reset corpse lifetime or resurrected early");
 // Advance unchanged production100ms gameplay admission repeatedly. Never
 // shorten the retail minute table, set a deadline due or use wall-clock time.
 uint ticks=0;while(_progress.corpses.clock<deadline && ticks<100000){updateCorpseMemory(100);++ticks;}
 if(_progress.corpses.clock<deadline || _enemies.actors[0].health || findCorpse(_progress.corpses,18)->deadline!=deadline)return fail("Timer did not expire while retaining its watched corpse");
 if(!loadRoom(1,3,&entry,0,0) || _enemies.actors[0].health || crimsonZombieModel(_enemies.models[0].name))return fail("Unset source bank1/47 allowed revival");
 // Isolate the source story gate; its authored r214 awakening has its own
 // unchanged end-to-end verifier. No permanent-death flag is cleared here.
 _progress.campaign.set(1,47);
 const ProgressState due=_progress;const auto retained=_enemies;const auto retainedRng=_campaignRandom;const auto path=ConfMan.getPath("path");
 ConfMan.setPath("path",Common::Path("/private/tmp/openre-missing-corpse-assets"));const bool bad=loadRoom(1,3,&entry,0,0);ConfMan.setPath("path",path);
 if(bad || _enemies.models[0].name!=retained.models[0].name || memcmp(retainedRng.words,_campaignRandom.words,sizeof(retainedRng.words)) || findCorpse(_progress.corpses,18)->deadline!=deadline)return fail("Failed Crimson asset preflight changed committed scene/timer/RNG");
 if(!loadRoom(1,3,&entry,0,0) || _enemies.actors.size()!=1 || !crimsonZombieModel(_enemies.models[0].name) || !_enemies.actors[0].health || !_progress.campaign.get(2,18))return fail("Due intact body did not recreate its Crimson counterpart");
 if(!capture("corpse-crimson-return.png"))return false;
 // Both source placement branches share the same real deadline and retained
 // subtype. Toggle only the source pose flag in isolated constructor fixtures.
 for(bool prone:{false,true}){
  ProgressState branch=due;for(auto &row:branch.corpses.records)if(row.id==18){if(prone)row.flags|=0x2000;else row.flags&=~0x2000;}
  if(!loadRoom(1,3,&entry,0,0,&branch))return false;_progress=branch;
  _enemies.actors.reserve(2);auto &actor=_enemies.actors[0];
  if(actor.revivedProne!=prone || actor.frozen!=prone || (prone && (actor.position-savedRecord.position).length()>.01f))return fail("Crimson saved/authored placement branch differs");
  if(prone){
   _playerPosition=actor.position+Math::Vector3d(0,0,10);
   auto blocker=actor;blocker.persistentId=900;blocker.revivedProne=false;blocker.frozen=false;blocker.controller=1;blocker.position+=Math::Vector3d(0,0,150);_enemies.actors.push_back(blocker);
   updateRevivedZombie(0,100);updateRevivedZombie(0,100);
   if(!actor.frozen || !(findCorpse(_progress.corpses,18)->flags&0x2000))return fail("Nearby active zombie did not block corpse get-up");
   _enemies.actors[1].combatPhase=1;updateRevivedZombie(0,100);_enemies.actors.pop_back();
   if(actor.frozen || !actor.waking || actor.motion!=118)return fail("Revived corpse did not start original proximity get-up118");
   _playerPosition=entry;for(uint frame=0;frame<4 && actor.waking;++frame)updateEnemySimulation(100);
   if(!capture("corpse-crimson-get-up.png"))return false;
   _playerPosition=entry;for(uint frame=0;frame<100 && actor.waking;++frame)updateEnemySimulation(100);
   if(actor.waking || actor.controller!=1 || actor.motion!=111)return fail("Crimson get-up never returned to live pursuit");
   if((actor.activationFlags&0x2000) || (findCorpse(_progress.corpses,18)->flags&0x2000))return fail("Get-up failed to clear live/persistent dormancy together");
   if(!saveProgress(prefix) || !loadProgress(prefix) || _enemies.actors[0].frozen || _enemies.actors[0].revivedProne || !crimsonZombieModel(_enemies.models[0].name))return fail("A risen Crimson returned prone after disk/room recreation");
  }
 }
 if(!defeat() || !findCorpse(_progress.corpses,18) || findCorpse(_progress.corpses,18)->deadline)return fail("Second finite death did not make the Crimson permanently dead");
 _playerPosition=entry;if(!saveProgress(prefix) || !loadProgress(prefix) || !_enemies.actors.empty())return fail("Dead Crimson returned after native save/load");
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 // Real installed variants/masks, not aliases to a single em50 asset.
 for(uint type:{0U,1U,2U,5U}){
  EnemySpawn spawn;spawn.type=type;spawn.setting=10;spawn.flags=0x2000;ZombiePresentation presentation;
  if(!zombiePresentation(type==5 ? 32:20,spawn,presentation))return fail("Crimson variant selector refused");
  Common::File file;ArcIndex archive;EnemyModel model;
  if(!file.open(Common::FSNode(path.join("nativePC/arc/em/"+presentation.archive+".arc"))) || !archive.load(file,_status) || !loadEnemyModel(file,archive,presentation.model,model,_status,&presentation.groups))return false;
  EnemyActor actor;actor.model=0;actor.motion=10;actor.frozen=true;actor.position=savedRecord.position;actor.yaw=savedRecord.yaw;actor.scale=presentation.scale;
  if(!initializeCrimsonHealth(0,_campaignRandom,actor,_progress.supplyDifficulty) || !poseEnemy(model,actor,_status) || !crimsonZombieModel(model.name))return fail("Original Crimson mesh/motion/HP failed");
  _enemies.models.clear();_enemies.actors.clear();_enemies.models.push_back(model);_enemies.actors.push_back(actor);
  if(!capture(Common::String::format("corpse-variant-%s.png",model.name.c_str()).c_str()))return false;
 }
 // Constructor-only fixtures cover the two authored Keeper subclasses.
 // Their setting9/setting7 entry behavior must not overwrite setting10.
 ProgressState keeper;keeper.startChris();keeper.campaign.set(1,47);keeper.corpses.clock=100;
 const Math::Vector3d keeperEntry(166.260071f,.149521f,-191.17894f);
 if(!loadRoom(1,14,&keeperEntry,0,0,&keeper))return false;_progress=keeper;updateCorpseMemory(100);
 if(!_progress.corpses.records.empty())return fail("Authored floor body without a real defeat flag armed a revival");
 for(uint pattern:{2U,16U})for(bool prone:{false,true}){
  const auto &spawn=_enemySpawns.spawns[_enemySpawns.patterns[pattern].first];uint id;
  if(!enemyPersistentId(1,14,spawn.number,id))return false;
  auto branch=keeper;branch.campaign.set(2,id);CorpseMemory row;row.id=id;row.position=spawn.position;row.yaw=spawn.angles.y();row.subtype=spawn.type;row.flags=0x8000|(prone ? 0x2000:0);row.deadline=branch.corpses.clock;branch.corpses.records.push_back(row);
  EnemyScene scene;auto random=_campaignRandom;
  if(!prepareEnemies(1,14,_enemySpawns,branch,scene,random,pattern) || scene.actors.size()!=1 || !scene.actors[0].health || !crimsonZombieModel(scene.models[0].name) ||
     scene.actors[0].revivedProne!=prone || scene.actors[0].controller!=(prone ? 7U:0U))return fail("Authored Keeper entry setting overwrote its restored Crimson state");
 }
 // Actual old native save compatibility: an eligible body gets one new
 // deadline on first admitted gameplay, and subsequent visits preserve it.
 ProgressState legacy;legacy.startChris();legacy.campaign.set(1,3);legacy.campaign.set(0,3);legacy.campaign.set(2,18);
 if(!loadRoom(1,3,&entry,0,0,&legacy))return false;_progress=legacy;updateCorpseMemory(100);
 const auto *adopted=findCorpse(_progress.corpses,18);if(!adopted || adopted->deadline<=_progress.corpses.clock)return fail("Legacy intact body failed one-time manager migration");
 const float migrated=adopted->deadline;const auto migratedRandom=_campaignRandom;updateCorpseMemory(100);
 if(findCorpse(_progress.corpses,18)->deadline!=migrated || memcmp(migratedRandom.words,_campaignRandom.words,sizeof(migratedRandom.words)) ||
    !loadRoom(1,3,&entry,0,0) || findCorpse(_progress.corpses,18)->deadline!=migrated)return fail("Legacy migration re-armed the deadline or consumed extra RNG");
 debug("HD corpse revival: PASS actual finite ordinary/Crimson knife deaths; original deadline %g/%u unshortened gameplay ticks, pause gates, no watched-body revival, source story gate, room recreation, standing/prone get-up118, four original Crimson assets, permanent second death, transactional asset failure and native Save24 preservation. Legacy saves start eligible missing deadlines once; ordinary corpse pose and full campaign RNG call-order remain bounded.",deadline,ticks);return true;
}
} }
