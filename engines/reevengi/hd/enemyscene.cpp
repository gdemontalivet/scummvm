/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/opening.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/debug.h"
#include "common/savefile.h"
#include "common/system.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
void ProbeEngine::rememberRoomEnemies(ProgressState &progress) const {
	if(_customRoom)return;
	for(const auto &actor:_enemies.actors)if(actor.model<_enemies.models.size() &&
	   (ordinaryZombieModel(_enemies.models[actor.model].name) || crimsonZombieModel(_enemies.models[actor.model].name)))
		{rememberZombieAwareness(actor,progress);if(!actor.health && ordinaryZombieModel(_enemies.models[actor.model].name))refreshCorpse(progress.corpses,actor.persistentId,actor.position,actor.yaw,actor.activationFlags|0x8000);}
	if(_stage!=1 || _room!=3 || !progress.campaign.get(1,3))return;
	for(const EnemyActor &actor:_enemies.actors)if(actor.persistentId==18){
		OpeningZombieMemory &memory=progress.openingZombie;memory.present=true;memory.health=actor.health;memory.maxHealth=actor.maxHealth;memory.position=actor.position;memory.yaw=actor.yaw;
		// Native corpses remain dead if a door/save interrupts the fall animation.
		if(!actor.health)progress.campaign.set(2,18);
  if(!actor.health && actor.model<_enemies.models.size() && ordinaryZombieModel(_enemies.models[actor.model].name))refreshCorpse(progress.corpses,actor.persistentId,actor.position,actor.yaw,actor.activationFlags|0x8000);
		return;
	}
}
bool ProbeEngine::prepareEnemies(uint stage, uint room, const EnemySpawns &spawns, const ProgressState &progress, EnemyScene &scene, CampaignRandom &random, int patternOverride) {
	// Original4b0800 uses individual spawns, not one whole EMS pattern.
 if(stage==2 && room==7 && patternOverride<0) {
  EnemyScene combined;CampaignRandom rng=random;
  Common::Array<uint> patterns;stairwellEnemyPatterns(progress.campaign,progress.supplyDifficulty,patterns);
  for(uint pattern:patterns){EnemyScene part;
   if(!prepareEnemies(stage,room,spawns,progress,part,rng,pattern))return false;
   const uint offset=combined.models.size();for(const auto &model:part.models)combined.models.push_back(model);
   for(auto actor:part.actors){actor.model+=offset;combined.actors.push_back(actor);}
  }
  scene=combined;random=rng;return true;
 }
	// Only recovered room selectors consume the chosen difficulty here;
	// other profiles keep their bounded selector-0 encounter coverage.
	if (stage==2 && room==3 && patternOverride<0 && progress.campaign.get(1,337) && !progress.campaign.get(3,69) && !progress.campaign.get(3,341)) return prepareBalconyDogs(spawns,progress,scene,random,true);
	const bool expanded=(stage==1 && (room==7 || room==9 || room==10 || room==14)) || (stage==2 && (room==4 || room==8));
	const bool kitchen=stage==2 && room==0x1c;
 const int pattern=patternOverride>=0 ? patternOverride : kitchen ? (kitchenEncounterDone(progress) ? (progress.character ? 2:1) : (progress.character ? 3:0)) : enemyPattern(stage,room,progress.campaign,expanded ? progress.supplyDifficulty:0);
	EnemyScene parsed; CampaignRandom rng=random;
	if (pattern<0) { scene=parsed; return true; }
	if (uint(pattern)>=spawns.patterns.size()) { _status="Selected enemy pattern is absent"; return false; }
	EnemyPattern group=spawns.patterns[pattern];
 if(kitchen && patternOverride<0 && !kitchenEncounterDone(progress) && progress.character){++group.first;group.count=1;}
	if (group.first+group.count>spawns.spawns.size() || group.count>8) { _status="Enemy scene exceeds supported bounds"; return false; }
	for (uint i=0;i<group.count;++i) {
		const EnemySpawn &spawn=spawns.spawns[group.first+i]; ZombiePresentation presentation; DogPresentation dog;
		if (spawn.index>=4) { _status="Invalid enemy resource index"; return false; }
		const bool canine=dogPresentation(group.resources[spawn.index],spawn,dog);
		if (canine) { presentation.archive=dog.archive; presentation.model=dog.model; presentation.groups=dog.groups; presentation.initialMotion=dog.initialMotion; presentation.initialController=dog.initialController; presentation.scale=1; }
		EnemySpawn presentationSpawn=spawn;
		// r10e source2 is a separately owned prone entry; event101 controls
		// source16 until its release. Keep these settings out of other rooms.
		const bool keeperProne=stage==1 && room==14 && group.first+i==3 && spawn.type==2 && spawn.setting==9;
		const bool keeperCloset=stage==1 && room==14 && spawn.type==1 && spawn.setting==7 && !(spawn.flags&0x2000);
		const bool kitchenDead=kitchen && spawn.setting==9;
  const bool kitchenWaiting=kitchen && spawn.setting==14;
  const bool residenceBody=stage==4&&room==2&&spawn.setting==9;
  const bool residenceReturned=stage==4&&room==2&&spawn.setting==3;
  if(residenceBody){presentationSpawn.setting=0;presentationSpawn.flags&=~0x2000U;}
  if(residenceReturned)presentationSpawn.flags&=~0x2000U;
  if(keeperProne || keeperCloset || kitchenDead || kitchenWaiting)presentationSpawn.setting=0;
		if (!canine && !zombiePresentation(group.resources[spawn.index],presentationSpawn,presentation)) { _status="Enemy variant/controller is not supported"; return false; }
		uint persistentId;
		if (!enemyPersistentId(stage,room,spawn.number,persistentId)) { _status="Original room enemy identity map is not supported"; return false; }
		// r10a's constructor starts {132,521};4a6e20 replaces slot0
		// with the migrating bathroom/corridor actor according to its story bits.
		if(stage==1 && room==10 && spawn.number==0){
			if(!progress.campaign.get(1,142))persistentId=progress.campaign.get(1,36) && !progress.campaign.get(2,132) ? 132 :
				progress.campaign.get(1,35) && !progress.campaign.get(2,129) ? 129:0;
			else if(progress.campaign.get(1,173))persistentId=132;
			else if(progress.campaign.get(1,172))persistentId=129;
		}
		if(progress.zombieBurned(persistentId))continue;
		// Source47F340 restores pending bodies and due Crimson counterparts
  // from the persistent global corpse manager without clearing bank2.
		bool ordinary=ordinaryZombieProfile(stage,room,persistentId,presentation.model);
  const CorpseMemory *corpse=ordinary && progress.campaign.get(2,persistentId) ? findCorpse(progress.corpses,persistentId):nullptr;
  const uint restore=corpse ? corpseRestoreKind(*corpse,progress.corpses.clock,progress.campaign.get(1,47)):0;
  if(corpse && restore==2)continue;
  const bool converted=corpse && restore==1;
  EnemySpawn restoredSpawn=spawn;
  if(corpse){
   restoredSpawn.type=corpse->subtype;restoredSpawn.flags=corpse->flags;restoredSpawn.setting=converted ? 10:0;
   if(!converted || (corpse->flags&0x2000)){restoredSpawn.position=corpse->position;restoredSpawn.angles=Math::Vector3d(0,corpse->yaw,0);}
   // Pending records are ordinary main5 bodies. The resource constructor
   // uses the saved subtype; their final native death pose is applied below.
   auto appearance=restoredSpawn;if(!converted)appearance.flags&=~0x2000;
   if(!zombiePresentation(group.resources[spawn.index],appearance,presentation))return false;
  }
		if (progress.campaign.get(2,persistentId) && !ordinary) continue;
		if (converted) ordinary = false;
		// Each source actor retains its scene-local model. Scene-local
		// assets avoid evicting models still referenced by the loaded room.
		Common::File file; ArcIndex archive; EnemyModel model;
		if (!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/"+presentation.archive+".arc"))) ||
		    !archive.load(file,_status) || !loadEnemyModel(file,archive,presentation.model,model,_status,&presentation.groups)) return false;
		if (presentation.initialMotion>=model.motions.size() || !model.motions[presentation.initialMotion].frames) { _status="Enemy initial motion is absent"; return false; }
		EnemyActor actor; actor.source=group.first+i; actor.model=parsed.models.size(); actor.motion=presentation.initialMotion;
		actor.persistentId=persistentId;
		actor.headDestroyed=progress.zombieHeadDestroyed(persistentId);
		actor.activationFlags=restoredSpawn.flags;
		actor.position=restoredSpawn.position; actor.yaw=restoredSpawn.angles.y(); actor.frozen=presentation.frozen; actor.scale=presentation.scale;
		actor.controller=presentation.initialController; actor.walkMotion=presentation.walk;
		if (ordinary && progress.campaign.get(2,persistentId) && !converted) {
			// Hold the ordinary death pose until a subsequent room creation
   // finds the original absolute deadline due and bank1/47 enabled.
			actor.maxHealth=300; actor.health=0; actor.motion=23; actor.combatPhase=3;
			actor.physicalBody.initialize();
			actor.physicalBody.enter(OrdinaryZombieBody::kDown);
			actor.physicalBody.enter(OrdinaryZombieBody::kDead);
		} else if (canine) {
			if (!initializeDog(spawn,model,actor,rng,progress.supplyDifficulty)) return false;
		} else {
			if (ordinary) {
				if((spawn.setting<=1||spawn.setting==3||spawn.setting==4)&&!(spawn.flags&0x2000))actor.physicalBody.initialize();
				actor.turnRate=6.2831854820251465f/(270+rng.nextByte()); actor.behavior=rng.nextByte();
			} else if (!ordinary && converted && presentation.model!="em1b") {
				actor.physicalBody.initialize();
				if (actor.frozen) actor.physicalBody.enter(OrdinaryZombieBody::kDown);
			}
			if (!(presentation.model=="em1b" ? initializeCryptBossHealth(spawn.hpSetting,rng,actor,progress.supplyDifficulty) : initializeCrimsonHealth(spawn.hpSetting,rng,actor,progress.supplyDifficulty))) return false;
			if (ordinary) rng.nextByte(); // Common setup's initial shared vocal interval.
		}
		if(stage==1 && room==3 && persistentId==18 && progress.openingZombie.present && patternOverride<0 && !corpse){
			const OpeningZombieMemory &memory=progress.openingZombie;
			actor.position=memory.position;actor.yaw=memory.yaw;actor.maxHealth=memory.maxHealth;
			actor.health=progress.campaign.get(2,18) ? 0 : memory.health;
			if(!actor.health){actor.motion=23;actor.combatPhase=3;}
		}
		if(keeperProne && actor.health && !converted){actor.motion=23;actor.frame=9;actor.controller=7;actor.frozen=true;actor.downOrientation=1;actor.health=0;actor.combatPhase=3;}
		if(keeperCloset && actor.health && !converted)actor.controller=2;
  if(kitchenDead && actor.health && !converted){actor.health=0;actor.motion=92;actor.frame=9;actor.combatPhase=3;actor.frozen=true;}
  if(kitchenWaiting && actor.health && !converted){actor.motion=25;actor.frame=0;actor.controller=1;actor.requestedParameter=4;actor.frozen=true;}
		actor.revivedProne=converted && actor.frozen;
  if(residenceBody && !corpse){
   //5E72D0 setting9 starts primary5/sub0/phase1 at the authored
   // death pose9; it does not execute normal death-phase0's bank2 grant.
   actor.motion=23;actor.frame=9;actor.controller=0;actor.frozen=true;actor.downOrientation=1;rng.nextByte();
  }
  restoreZombieAwareness(actor,progress);
		if (!poseEnemy(model,actor,_status)) return false;
		if((ordinaryZombieModel(model.name) || crimsonZombieModel(model.name)) && (!_sound->prepareEnemyFootsteps(crimsonZombieModel(model.name),_status) || !_sound->prepareCombatAudio(crimsonZombieModel(model.name),_status)))return false;
		if(actor.dog.active && !_sound->prepareDogMotionAudio(model,_status))return false;
		parsed.models.push_back(model); parsed.actors.push_back(actor);
	}
	scene=parsed; random=rng; return true;
}

bool ProbeEngine::updateEnemies(uint32 elapsed) {
 const uint stage=_stage,room=_room;const auto before=_enemies.actors;
 const bool memoryChanged=updateCorpseMemory(elapsed);
 bool bodyFrame=false;bool changed=updateEnemySimulation(elapsed,&bodyFrame) || memoryChanged;
 if(bodyFrame&&_stage==stage&&_room==room){
  for(auto&actor:_enemies.actors)if(actor.physicalBody.bound&&actor.physicalBody.dimensions.updates){
   if(!actor.physicalBody.advance()){_status="Ordinary source body interpolation refused";return false;}changed=true;
  }
 }
 if(changed)rememberRoomEnemies(_progress);
 if(!changed || !elapsed || _customRoom || _stage!=stage || _room!=room)return changed;
 for(const auto &actor:_enemies.actors)if(actor.model<_enemies.models.size() &&
    (ordinaryZombieModel(_enemies.models[actor.model].name) || crimsonZombieModel(_enemies.models[actor.model].name)))
  rememberZombieAwareness(actor,_progress);
 for(uint i=0;i<_enemies.actors.size();++i){auto &actor=_enemies.actors[i];if(actor.model>=_enemies.models.size())continue;
  if(actor.dog.active){
   for(uint cue:actor.dog.soundCues)_sound->dogMotionCue(i,cue,(actor.position-_playerPosition).length());
   actor.dog.soundCues.clear();continue;
  }
  for(const auto &old:before)if(old.persistentId==actor.persistentId && old.source==actor.source){Common::Array<uint> cues;
   const auto &model=_enemies.models[actor.model];
   zombieFootstepCues(model,old,actor,elapsed,cues);
   if(crimsonZombieModel(model.name) && actor.controller==15 && actor.actionInitialized && (!old.actionInitialized || old.controller!=15))
    _sound->zombieAttackCue(i,0xaa,(actor.position-_playerPosition).length());
   for(uint cue:cues)_sound->enemyFootstepCue(i,cue,(actor.position-_playerPosition).length());break;
  }
 }
 return changed;
}
bool ProbeEngine::updateEnemySimulation(uint32 elapsed,bool *bodyFrame) {
 if(bodyFrame)*bodyFrame=false;
	if(!elapsed)return false;
	if(residenceBathBusy() || poolBusy() || kitchenBusy() || _gameMenuOpen || graveyardOpening() || specimenBusy() || yawnBusy() || !roofedPassageEnemiesUpdate() || armoryBusy() || galleryBusy() || crestTombsBusy() || windGateBusy() || tigerBusy() || greenhouseBusy() || artRoomBusy() || _gameOver.active || _searchedPickup>=0)return false;
	if (_paused || diningStatueBusy() || darkRoomBusy() || _focusPaused || !_roomMode || _doorTransition.active() || _boxOpen || _inventoryOpen || _examineOpen || _filesOpen || _mapOpen ||
	    _saveMenuMode!=kSaveMenuNone || !_dialogPages.empty()) return false;
	if (_customRoom) return updateCustomEnemy(elapsed);
 //5E2780 and5E29C0 gate both ordinary enemy phases on source bit1.
 //Player69DE60/69E010 use the distinct bit0 gate.
 if((_nativeControl.word30|_nativeControl.word34)&2)return false;
 if(bodyFrame)*bodyFrame=true;
	if (_hallReturnPending && _progress.health) {
		if (_system->getMillis()<_openingRetryAfter) return false;
		if (!beginHallReturn(ConfMan.getBool("hd_probe_headless"))) {
			_notice=_status; _noticeUntil=_system->getMillis()+5000; _openingRetryAfter=_noticeUntil;
		}
		return true;
	}
	if (_stage==1 && _room==3 && !_progress.campaign.get(1,3) && _cameraIndex==8 && _progress.health) {
		if (_system->getMillis()<_openingRetryAfter) return false;
		if (!beginOpeningEncounter(ConfMan.getBool("hd_probe_headless"))) {
			_notice=_status; _noticeUntil=_system->getMillis()+5000; _openingRetryAfter=_noticeUntil;
		}
		return true;
	}
	const SceneMesh &collision=enemyRoomCollision();
	const int captured=_capture.active() && _capture.enemyActive ? _capture.actor : -1;
	bool changed=updateCourtyardDogs(elapsed);
	changed|=updateMansionEncounters(elapsed);
 changed|=updateHallWindows(elapsed);
	changed|=updateDarkRoomAlcove(elapsed);
	changed|=updateFrontCapture(elapsed);
	changed|=updateBalcony(elapsed);
	if (mirrorWakeEligible(_stage,_room,_progress.campaign) && _events.size()>3 && _events[3].type==0 && _events[3].number==1 &&
	    insideAutomaticEvent(_events[3],_playerPosition) && _enemies.actors.size()==1) {
		EnemyActor next=_enemies.actors[0]; const EnemyModel &model=_enemies.models[next.model];
		if (crimsonZombieModel(model.name) && startZombieWake(next,model.motions) &&
		    poseEnemy(model,next,_status)) {
			_enemies.actors[0]=next; _progress.campaign.set(1,0x2f); changed=true;
			debug("HD enemy event: r214 event 100: wake signal, bank 1 bit 47 and original get-up clip 118");
		}
	}
	for (uint i=0;i<_enemies.actors.size();++i) {
		if (int(i)==captured || _progress.zombieBurned(_enemies.actors[i].persistentId)) continue;
		if(updateKeeperActor(i,elapsed)){changed=true;continue;}
		if(updateHallWindowActor(i,elapsed)){changed=true;continue;}
  if(updateBathroomAmbushActor(i,elapsed)){changed=true;continue;}
  if(updateRevivedZombie(i,elapsed)){changed=true;continue;}
		EnemyActor &actor=_enemies.actors[i]; const EnemyModel &model=_enemies.models[actor.model]; EnemyActor next=actor;
		if(_stage==2 && _room==15 && _darkRoom.cupboardEmerging && actor.persistentId==134 && (actor.combatPhase || !actor.health))_darkRoom.cupboardEmerging=false;
		if(_stage==2 && _room==15 && _darkRoom.cupboardEmerging && actor.persistentId==134){
			CupboardState control=_darkRoom.cupboardControl;control.flags|=actor.activationFlags;Math::Vector3d delta,position;
			if(!advanceCupboardActor(control,next,model,elapsed,delta) ||
			   !cupboardEntryMove(collision,actor.position,delta,20*actor.scale,position))continue;
			next.position=position;if(!poseEnemy(model,next,_status))continue;
			actor=next;_darkRoom.cupboardControl=control;_darkRoom.cupboardEmerging=control.primary==8;changed=true;continue;
		}
		if (actor.dog.active) {
			if (_paused) continue;
			// 57b8a0 courtyard notice: strict squared distance90000 or the
			// latched8000 flag. The current dog controller represents that
			// handoff with released; balcony whistle ownership stays separate.
			if(_stage==3 && _room==0 && _progress.health &&
			   ((_playerPosition-next.position).getSquareMagnitude()<90000 || (next.activationFlags&0x8000))){next.dog.released=true;next.activationFlags|=0x8000;}
			Math::Vector3d steering=_playerPosition,delta; CampaignRandom random=_campaignRandom;
			if (!actor.combatPhase && !routeWaypoint(_roomRoutes,collision,actor.position,_playerPosition,next.route,steering)) continue;
			const bool visible=roomSegmentClear(collision,actor.position+Math::Vector3d(0,25,0),_playerPosition+Math::Vector3d(0,100,0));
			if (!advanceDog(next,model,_playerPosition,steering,_playerYaw,visible,elapsed,random,delta,dogAttackAllowed(_dogGraze,_playerDamage))) continue;
			if(_progress.health)delta=dogPlayerClearance(actor,_playerPosition,delta);
			moveInRoom(collision,next.position,delta,30);
			if (!poseEnemy(model,next,_status,elapsed)) continue;
			checkDogGraze(next,random);
			actor=next; _campaignRandom=random; changed=true; continue;
		}
		if (ordinaryZombieProfile(_stage,_room,actor.persistentId,model.name)) {
			const SceneMesh &movement=_bathroomAmbush.loaded ? _bathroomAmbush.enemyCollision[_bathroomAmbush.phase==1 || _bathroomAmbush.phase==2 ? 1:0] : collision;
   Math::Vector3d steering=_playerPosition,delta; CampaignRandom random=_campaignRandom;
			if (_progress.health && !actor.combatPhase && !actor.recoiling && actor.controller==1 &&
			    !routeWaypoint(_roomRoutes,movement,actor.position,_playerPosition,next.route,steering)) continue;
			const Math::Vector3d eye(0,100,0);
			const bool visible=roomSegmentClear(movement,actor.position+eye,_playerPosition+eye);
			if (!advanceOpeningZombie(next,model,_playerPosition,steering,visible,_progress.health!=0,elapsed,random,delta)) continue;
			moveInRoom(movement,next.position,delta);
			if (!poseEnemy(model,next,_status)) continue;
			if (next.controller==11) beginFrontCapture(i,next);
			applyEnemyHandContact(actor,next,random);
			actor=next; _campaignRandom=random; changed=true; continue;
		}
  if(actor.recoiling && crimsonZombieModel(model.name)){
   Math::Vector3d delta;if(!advanceCrimsonRecoil(next,model,elapsed,delta))continue;moveInRoom(collision,next.position,delta);if(!poseEnemy(model,next,_status))continue;actor=next;changed=true;continue;
  }
		if (actor.controller==0 && !actor.frozen && !actor.combatPhase && _progress.health) {
			CampaignRandom random=_campaignRandom;
			// Source substate 0 uses its box without a wall ray. Only distant
			// weapon-action notice uses visibility; endpoints/masks are provisional.
			const bool visible=roomSegmentClear(collision,actor.position+Math::Vector3d(0,100,0),_playerPosition+Math::Vector3d(0,100,0));
			const bool weaponEntry=_knife.actionEntry && !_paused && _playerDamage.reaction<0;
			if (!advanceCrimsonIdle(next,model.motions,_playerPosition,weaponEntry,visible,elapsed,random) ||
			    !poseEnemy(model,next,_status)) continue;
			actor=next; _campaignRandom=random; changed=true; continue;
		}
		if (actor.combatPhase) {
			if (actor.combatPhase==3) {
				if (next.physicalBody.bound && next.physicalBody.enter(OrdinaryZombieBody::kDead)) { actor=next; changed=true; }
				continue;
			}
			if (next.physicalBody.bound) {
				if (next.combatPhase==2) next.physicalBody.enter(OrdinaryZombieBody::kDown);
				else if (next.combatPhase==1 && !next.headFallPending) next.physicalBody.enter(OrdinaryZombieBody::kFalling);
			}
			CampaignRandom random=_campaignRandom; Math::Vector3d delta;
			if (!advanceCrimsonFall(next,model,elapsed,random,delta)) continue;
			if (next.physicalBody.bound) {
				if (next.combatPhase==3) { next.physicalBody.enter(OrdinaryZombieBody::kDown); next.physicalBody.enter(OrdinaryZombieBody::kDead); }
				else if (next.combatPhase==2) next.physicalBody.enter(OrdinaryZombieBody::kDown);
				else if (next.waking) next.physicalBody.enter(OrdinaryZombieBody::kRecovering);
			}
			moveInRoom(collision,next.position,delta);
			if (!poseEnemy(model,next,_status)) continue;
			actor=next; _campaignRandom=random; changed=true; continue;
		}
		Math::Vector3d steering=_playerPosition;
		if ((actor.controller==1 || actor.waking) && !routeWaypoint(_roomRoutes,collision,actor.position,_playerPosition,next.route,steering)) continue;
		CampaignRandom random=_campaignRandom;
		if (actor.controller==1 && !actor.waking) {
			// Provisional visibility ray height until animated source joint
			// endpoints and its original collision masks are translated.
			const Math::Vector3d eye(0,100,0);
			const bool visible=roomSegmentClear(collision,actor.position+eye,_playerPosition+eye);
			Math::Vector3d delta;
			if (!advanceCrimsonPursuit(next,model.motions,_playerPosition,visible,elapsed,random,delta,&steering)) continue;
			moveInRoom(collision,next.position,delta);
			if (!poseEnemy(model,next,_status)) continue;
			if (next.controller!=1) debug("HD enemy pursuit: requested source substate %u parameter %u",next.controller,next.requestedParameter);
			actor=next; _campaignRandom=random; changed=true; continue;
		}
		if (actor.controller==15 || actor.controller==11) {
			Math::Vector3d delta;
			if (actor.controller==15 ? !advanceCrimsonGrab(next,model,elapsed,random,delta) :
			    !advanceCrimsonAttack(next,model,_playerPosition,elapsed,random,delta)) continue;
			moveInRoom(collision,next.position,delta);
			if (!poseEnemy(model,next,_status)) continue;
			if (actor.controller==15) applyEnemyHandContact(actor,next,random);
			actor=next; _campaignRandom=random; changed=true; continue;
		}
		if (actor.controller==13 || actor.controller==14) {
			Math::Vector3d delta;
			if (!advanceCrimsonTurn(next,model,_playerPosition,elapsed,random,delta)) continue;
			moveInRoom(collision,next.position,delta);
			if (!poseEnemy(model,next,_status)) continue;
			actor=next; _campaignRandom=random; changed=true; continue;
		}
		if (actor.waking && actor.motion<model.motions.size()) {
			Math::Vector3d delta; float yaw;
			if (!zombieGetUpMovement(actor,model.motions[actor.motion],steering,elapsed,yaw,delta)) continue;
			next.yaw=yaw;
			// Original SBC geometry with the existing native capsule/step
			// approximation. Original enemy contact resolution is still pending.
			moveInRoom(collision,next.position,delta);
		}
		if (!advanceEnemyPresentation(next,model.motions,elapsed) || !poseEnemy(model,next,_status)) continue;
		if (actor.waking && !next.waking && next.physicalBody.bound) next.physicalBody.enter(OrdinaryZombieBody::kStanding);
		actor=next; changed=true;
	}
	return changed;
}

void ProbeEngine::drawEnemies(Graphics::Surface &screen, const RoomProjection &projection, Common::Array<float> &depth, const ActorFlash &flash) {
 if(!roofedPassageEnemiesVisible())return;
	for (uint i=0;i<_enemies.actors.size();++i) {
		const EnemyActor &actor=_enemies.actors[i]; const EnemyModel &model=_enemies.models[actor.model];
		ActorFlash light = flash;
		if (_customRoom) {
			const float warm = MAX(0.0f,1-(actor.position+Math::Vector3d(0,90,0)-_customData.lampPosition).length()/_customData.lampRadius);
			light.baseColor = _customData.ambient+_customData.lampColor*(warm*warm);
		}
  const float burnShade=corpseBurnShade(actor);Common::Array<SceneMaterial> burnedMaterials;
  if(burnShade<1){burnedMaterials=model.materials;for(auto &material:burnedMaterials)for(float &channel:material.diffuse)channel*=burnShade;}
		drawPlayer(screen,model.mesh,projection,actor.position,actor.yaw,depth,
			_showTextures ? (burnShade<1 ? &burnedMaterials:&model.materials) : nullptr,_showTextures ? &model.textures : nullptr,&actor.pose,&light,&actor.normalPose,nullptr,
			ordinaryZombieModel(model.name) ? uint64(1)<<(actor.headDestroyed ? 1 : 2) : 0);
	}
}

bool ProbeEngine::verifyRoomEnemy() {
	const Math::Vector3d position=_playerPosition; const uint cut=_cameraIndex; const float yaw=_playerYaw;
	const ProgressState original=_progress; const bool wasFocused=_focusPaused;
	const CampaignRandom originalRandom=_campaignRandom;
	// Isolate the established pursuit/action replay from newly recovered
	// startup RNG calls such as health initialization. Ordinary play keeps
	// the live campaign stream; only this disposable verifier resets it.
	_campaignRandom=CampaignRandom();
	if (_stage!=2 || _room!=0x14 || _enemies.actors.size()!=1 || _enemies.models.size()!=1 ||
	    _enemies.models[0].name!="em50" || _enemies.actors[0].source!=8 || _enemies.actors[0].motion!=10 || !_enemies.actors[0].frozen) {
		_status="Original mirror-corridor dormant actor was not initialized"; return false;
	}
	if (_roomRoutes.points.size()!=11 || _roomRoutes.lines.size()!=20 || _roomRoutes.next.size()!=121) {
		_status="Mirror corridor original route graph was not loaded"; return false;
	}
	const Math::Vector3d dormantPosition=_enemies.actors[0].position; const float dormantYaw=_enemies.actors[0].yaw;
	// Traverse the authored route through the same floor/wall movement used
	// by actors. This isolates navigation from pending combat-state handlers.
	Math::Vector3d routePosition=dormantPosition; const Math::Vector3d routeTarget(0,0,235); RouteState routeState;
	uint routeMask=0, routeSteps=0;
	for (;routeSteps<2500 && (routeTarget-routePosition).length()>4;++routeSteps) {
		Math::Vector3d waypoint;
		if (!routeWaypoint(_roomRoutes,_collisionMesh,routePosition,routeTarget,routeState,waypoint)) return false;
		if (routeState.active) routeMask|=1U<<routeState.current;
		Math::Vector3d delta=waypoint-routePosition;
		const float distance=delta.length(); if (distance<0.01f) break;
		delta*=MIN(3.0f,distance)/distance;
		if (!moveInRoom(_collisionMesh,routePosition,delta)) break;
	}
	uint routedNodes=0; for (uint i=0;i<32;++i) if (routeMask&(1U<<i)) ++routedNodes;
	if ((routeTarget-routePosition).length()>4 || routedNodes<3) {
		warning("HD route traversal stopped at %.2f %.2f %.2f after %u steps; node %d/%d, visited %u",routePosition.x(),routePosition.y(),routePosition.z(),routeSteps,routeState.current,routeState.destination,routedNodes);
		_status="Original route graph could not guide collision traversal around corridor corners"; return false;
	}
	debug("HD route traversal: PASS: original r214 graph, %u waypoint nodes, %u collision steps from dormant actor to Arrow approach",routedNodes,routeSteps);
	const EnemyModel &sourceModel=_enemies.models[0]; Math::Vector3d authoredRoot;
	if (sourceModel.motions.size()<=118 || sourceModel.motions[118].frames!=54 ||
	    !rootTranslationDelta(sourceModel.motions[118],0,53,authoredRoot) ||
	    !(authoredRoot.z() < -54 && authoredRoot.z() > -55) || fabsf(_enemies.actors[0].scale-1.05f)>0.00001f) {
		_status="Original Crimson get-up root channel or actor scale is absent"; return false;
	}
	const float frame=_enemies.actors[0].frame;
	if (updateEnemies(100) || _enemies.actors[0].frame!=frame) { _status="Dormant Crimson Head unexpectedly advanced"; return false; }
	uint visible=0, best=0; Graphics::Surface capture;
	bool sampled[256]={};
	for (uint i=0;i<_cameraRegions.size();++i) {
		const CameraRegion &region=_cameraRegions[i]; if (!region.enabled || sampled[region.cut]) continue;
		sampled[region.cut]=true; if (!loadBackground(region.cut)) { capture.free(); return false; }
		Graphics::Surface screen; screen.copyFrom(_background); Common::Array<float> depth=_roomDepth;
		drawEnemies(screen,RoomProjection(_cameras[region.cut], kSceneWidth, kSceneHeight),depth,ActorFlash());
		uint pixels=0; for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x) if (memcmp(screen.getBasePtr(x,y),_background.getBasePtr(x,y),4)) ++pixels;
		if (pixels>best) { best=pixels; capture.free(); capture.copyFrom(screen); }
		visible+=pixels; screen.free();
	}
	if (!visible) { _status="Original room depth hides the dormant enemy in every walking view"; capture.free(); return false; }
	if (ConfMan.hasKey("hd_transition_capture")) {
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("r214-dormant-enemy.png")).createWriteStream());
		if (!out || !Image::writePNG(*out,capture)) { capture.free(); return false; }
	}
	capture.free();
	// Isolate the unreached Collar pickup (item 24, bank-3 bit 215).
	// Do not grant its collected bit
	// during normal exploration or leave verifier flags in the replay state.
	if (_events.size()<=3 || _events[3].type!=0 || _events[3].number!=1 || _events[3].polygon.size()!=4) {
		_status="Original mirror wake trigger is absent"; return false;
	}
	Math::Vector3d trigger;
	for (uint i=0;i<4;++i) { trigger.x()+=_events[3].polygon[i].getX()*0.25f; trigger.z()+=_events[3].polygon[i].getY()*0.25f; }
	float ground;
	if (!floorHeight(_collisionMesh,trigger.x(),trigger.z(),0,40,40,ground)) { _status="Wake trigger has no walkable floor"; return false; }
	trigger.y()=ground; _playerPosition=trigger; _focusPaused=false;
	if (updateEnemies(100) || !_enemies.actors[0].frozen || _progress.campaign.get(1,0x2f)) { _status="Wake ignored its Collar collection gate"; return false; }
	_progress.campaign.set(3,0xd7); _inventoryOpen=true;
	const bool menuAdvanced=updateEnemies(100); _inventoryOpen=false; _focusPaused=true;
	const bool unfocusedAdvanced=updateEnemies(100); _focusPaused=false;
	if (menuAdvanced || unfocusedAdvanced || !_enemies.actors[0].frozen || _progress.campaign.get(1,0x2f)) {
		_status="Wake event advanced while paused"; return false;
	}
	// Cross the actual AEV boundary through the room collision, with no
	// interaction key or heading requirement.
	_playerPosition=trigger; _playerPosition.x()-=60;
	if (!floorHeight(_collisionMesh,_playerPosition.x(),_playerPosition.z(),trigger.y(),40,40,ground)) { _status="Wake approach has no floor"; return false; }
	_playerPosition.y()=ground; _playerYaw=0;
	if (insideAutomaticEvent(_events[3],_playerPosition) || updateEnemies(100) || !_enemies.actors[0].frozen) {
		_status="Wake event triggered outside its AEV"; return false;
	}
	for (uint i=0;i<40 && _enemies.actors[0].frozen;++i) {
		if (!moveInRoom(_collisionMesh,_playerPosition,Math::Vector3d(3,0,0))) break;
		updateEnemies(100);
	}
	if (_enemies.actors[0].motion!=118 || !_enemies.actors[0].waking || !_progress.campaign.get(1,0x2f)) {
		_status="Collision approach failed to signal original get-up clip 118"; return false;
	}
	const EnemyActor pausedWake=_enemies.actors[0]; _inventoryOpen=true;
	const bool wakeMenuAdvanced=updateEnemies(100); _inventoryOpen=false; _focusPaused=true;
	const bool wakeFocusAdvanced=updateEnemies(100); _focusPaused=false;
	if (wakeMenuAdvanced || wakeFocusAdvanced || _enemies.actors[0].frame!=pausedWake.frame ||
	    (_enemies.actors[0].position-pausedWake.position).length()>0.00001f || _enemies.actors[0].yaw!=pausedWake.yaw) {
		_status="Get-up movement advanced while paused"; return false;
	}
	auto captureEnemy = [&](const char *name) -> bool {
		uint best=0; Graphics::Surface selected; bool sampled[256]={};
		for (uint i=0;i<_cameraRegions.size();++i) {
			const CameraRegion &region=_cameraRegions[i]; if (!region.enabled || sampled[region.cut]) continue;
			sampled[region.cut]=true; if (!loadBackground(region.cut)) { selected.free(); return false; }
			Graphics::Surface screen; screen.copyFrom(_background); Common::Array<float> depth=_roomDepth;
			drawEnemies(screen,RoomProjection(_cameras[region.cut], kSceneWidth, kSceneHeight),depth,ActorFlash());
			uint pixels=0; for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x) if (memcmp(screen.getBasePtr(x,y),_background.getBasePtr(x,y),4)) ++pixels;
			if (pixels>best) { best=pixels; selected.free(); selected.copyFrom(screen); }
			screen.free();
		}
		bool ok=best>0;
		if (ok && ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			ok=out && Image::writePNG(*out,selected);
		}
		selected.free(); return ok;
	};
	uint sourceSignals=0; for (const auto &motion:sourceModel.signals) sourceSignals+=motion.size();
	if (sourceSignals!=3281 || sourceModel.bones.size()!=30 || sourceModel.bones[7].mirror!=12 || sourceModel.bones[12].mirror!=7) {
		_status="Original zombie MSL commands or skeletal mirror pairs differ"; return false;
	}
	for (uint variant=0;variant<13;++variant) {
		const bool attack=variant>=6; const uint parameter=attack ? variant+4 : variant;
		EnemyActor grab; grab.controller=attack ? 11 : 15; grab.requestedParameter=parameter; grab.scale=1.05f;
		CampaignRandom random; Math::Vector3d delta; bool contact=false; float turn=0;
		for (uint tick=0;tick<100 && grab.controller==(attack ? 11U : 15U);++tick) {
			const float priorYaw=grab.yaw;
			if ((attack ? !advanceCrimsonAttack(grab,sourceModel,Math::Vector3d(0,0,10000),100,random,delta) :
			     !advanceCrimsonGrab(grab,sourceModel,100,random,delta)) || !poseEnemy(sourceModel,grab,_status)) return false;
			grab.position+=delta; turn+=grab.yaw-priorYaw; contact|=(grab.actionSignals&1)!=0;
		}
		if (grab.controller!=1 || !contact || grab.position.length()<5 ||
		    (!attack && parameter>=4 && fabsf(turn)<2.5f)) { _status="An installed Crimson attack/grab variant failed its motion, contact signal or recovery"; return false; }
		debug("HD enemy %s variant: PASS: parameter %u, clip %u, mirror %u, frame %.1f, %.2f units, %.3f radians",
			attack ? "attack" : "grab",parameter,grab.motion,grab.mirrored,grab.frame,grab.position.length(),turn);
	}
	uint turnClips=0, turnExits=0;
	for (uint seed=0;seed<32 && (turnClips!=3 || turnExits!=3);++seed) {
		EnemyActor turn; turn.controller=13; turn.scale=1.05f; CampaignRandom random; random.seed(seed);
		Math::Vector3d delta; const Math::Vector3d distant(0,0,10000);
		if (!advanceCrimsonTurn(turn,sourceModel,distant,100,random,delta) || !poseEnemy(sourceModel,turn,_status)) return false;
		const uint motion=turn.motion;
		if ((motion==129 && sourceModel.motions[motion].frames!=49) ||
		    (motion==139 && sourceModel.motions[motion].frames!=39)) { _status="Original turn motion frame count differs"; return false; }
		turnClips|=motion==129 ? 1 : motion==139 ? 2 : 0;
		turn.position+=delta;
		for (uint tick=0;tick<100 && turn.controller==13;++tick) {
			if (!advanceCrimsonTurn(turn,sourceModel,distant,100,random,delta)) return false;
			turn.position+=delta;
		}
		turnExits|=turn.controller==1 ? 1 : turn.controller==14 ? 2 : 0;
		if (turn.controller==14) {
			if (!advanceCrimsonTurn(turn,sourceModel,distant,100,random,delta) || turn.motion!=115 || turn.controller!=14 ||
			    !poseEnemy(sourceModel,turn,_status) || !advanceCrimsonTurn(turn,sourceModel,distant,100,random,delta)) return false;
		}
		if (turn.controller!=1 || turn.attackCooldown<=0 || fabsf(turn.yaw)<2.5f) { _status="An installed source turn failed its root heading/cooldown/exit"; return false; }
		debug("HD enemy turn variant: PASS: seed %u, clip %u, heading %.3f, cooldown %.2f, exit to pursuit",seed,motion,turn.yaw,turn.attackCooldown);
	}
	if (turnClips!=3 || turnExits!=3) { _status="Installed turn checks missed a source clip or completion branch"; return false; }
	const uint wakeFrames=_enemies.models[0].motions[118].frames;
	for (uint i=0;i<4096 && _enemies.actors[0].motion==118 && _enemies.actors[0].frame<wakeFrames*0.5f;++i) updateEnemies(100);
	if (_enemies.actors[0].motion!=118 || !captureEnemy("r214-enemy-get-up.png")) { _status="Original get-up has no visible midpoint"; return false; }
	for (uint i=0;i<4096 && _enemies.actors[0].waking;++i) updateEnemies(100);
	if (_enemies.actors[0].waking || _enemies.actors[0].motion!=111 || !_progress.campaign.get(1,0x2f) ||
	    !captureEnemy("r214-enemy-standing.png")) { _status="Get-up did not finish in visible Crimson idle"; return false; }
	const float moved=(_enemies.actors[0].position-dormantPosition).length();
	if (!(moved>15 && moved<80) || fabsf(_enemies.actors[0].yaw-dormantYaw)<0.05f ||
	    !floorHeight(_collisionMesh,_enemies.actors[0].position.x(),_enemies.actors[0].position.z(),0,40,40,ground) ||
	    fabsf(_enemies.actors[0].position.y()-ground)>0.01f) {
		_status="Get-up root movement, heading or floor contact failed"; return false;
	}
	// Exercise the installed walking root across several complete cycles,
	// without inventing speed or resetting its cumulative translation at wrap.
	EnemyActor stride=_enemies.actors[0]; CampaignRandom strideRandom=_campaignRandom;
	const Math::Vector3d strideStart=stride.position;
	const Math::Vector3d distant=strideStart+Math::Vector3d(sinf(stride.yaw)*10000,0,cosf(stride.yaw)*10000);
	uint wraps=0; float prior=0;
	for (uint i=0;i<30;++i) {
		Math::Vector3d delta;
		if (!advanceCrimsonPursuit(stride,_enemies.models[0].motions,distant,true,100,strideRandom,delta) || stride.controller!=1) {
			_status="Original walking controller could not advance a distant target"; return false;
		}
		if (stride.frame<prior) ++wraps; prior=stride.frame; stride.position+=delta;
	}
	if (wraps<3 || (stride.position-strideStart).length()<700 || stride.motion!=112) { _status="Looped original walking root lost its stride"; return false; }
	// Chris retreats to the already verified room-entry floor. The live
	// actor must walk, pause in menus, and retain its original action handoff.
	_playerPosition=position;
	const Math::Vector3d pursuitStart=_enemies.actors[0].position;
	for (uint i=0;i<4 && _enemies.actors[0].controller==1;++i) updateEnemies(100);
	if (_enemies.actors[0].controller!=1 || _enemies.actors[0].motion!=112 ||
	    (_enemies.actors[0].position-pursuitStart).length()<2 || !captureEnemy("r214-enemy-pursuit.png")) {
		_status="Original wake did not enter visible native pursuit"; return false;
	}
	const EnemyActor pausedPursuit=_enemies.actors[0]; const CampaignRandom pausedRandom=_campaignRandom;
	_inventoryOpen=true; const bool pursuitMenuAdvanced=updateEnemies(100); _inventoryOpen=false; _focusPaused=true;
	const bool pursuitFocusAdvanced=updateEnemies(100); _focusPaused=false;
	if (pursuitMenuAdvanced || pursuitFocusAdvanced || _enemies.actors[0].frame!=pausedPursuit.frame ||
	    _enemies.actors[0].pursuitClock!=pausedPursuit.pursuitClock || _enemies.actors[0].yaw!=pausedPursuit.yaw ||
	    (_enemies.actors[0].position-pausedPursuit.position).length()>0.00001f || memcmp(&_campaignRandom,&pausedRandom,sizeof(CampaignRandom))) {
		_status="Pursuit movement or randomness advanced while paused"; return false;
	}
	for (uint i=0;i<120 && _enemies.actors[0].controller==1;++i) updateEnemies(100);
	const uint requested=_enemies.actors[0].controller; const float pursued=(_enemies.actors[0].position-pursuitStart).length();
	if ((requested!=11 && requested!=13 && requested!=15) || pursued<10 || _enemies.actors[0].waking ||
	    !floorHeight(_collisionMesh,_enemies.actors[0].position.x(),_enemies.actors[0].position.z(),0,40,40,ground) ||
	    fabsf(_enemies.actors[0].position.y()-ground)>0.01f || !captureEnemy("r214-enemy-action-request.png")) {
		_status="Native pursuit lost floor contact or its original action handoff"; return false;
	}
	// The deterministic routed replay reaches the turning grab (15/4).
	// Exercise its real motion/root/mirror path, including pause and recovery.
	if (requested!=15 || _enemies.actors[0].requestedParameter!=4 || !updateEnemies(100) ||
	    _enemies.actors[0].motion!=122 || !_enemies.actors[0].mirrored || !_enemies.actors[0].actionInitialized) {
		_status="Routed Crimson request did not enter its original turning grab"; return false;
	}
	const EnemyActor pausedGrab=_enemies.actors[0]; const CampaignRandom grabRandom=_campaignRandom;
	_inventoryOpen=true; const bool grabMenu=updateEnemies(100); _inventoryOpen=false;
	_focusPaused=true; const bool grabFocus=updateEnemies(100); _focusPaused=false;
	if (grabMenu || grabFocus || _enemies.actors[0].frame!=pausedGrab.frame || _enemies.actors[0].yaw!=pausedGrab.yaw ||
	    (_enemies.actors[0].position-pausedGrab.position).length()>0.00001f || memcmp(&_campaignRandom,&grabRandom,sizeof(grabRandom))) {
		_status="Crimson grab advanced while paused"; return false;
	}
	bool contactSignal=false;
	for (uint i=0;i<8;++i) { updateEnemies(100); contactSignal|=(_enemies.actors[0].actionSignals&1)!=0; }
	if (!contactSignal || !captureEnemy("r214-enemy-turning-grab.png")) { _status="Turning grab lost its authored contact window or visible pose"; return false; }
	const Math::Vector3d grabStart=pausedGrab.position; const float grabYaw=pausedGrab.yaw;
	for (uint i=0;i<40 && _enemies.actors[0].controller==15;++i) updateEnemies(100);
	const EnemyActor recovered=_enemies.actors[0];
	if (recovered.controller!=1 || recovered.actionInitialized || recovered.pursuitInitialized ||
	    (recovered.position-grabStart).length()<5 || fabsf(recovered.yaw-grabYaw)<1 ||
	    !floorHeight(_collisionMesh,recovered.position.x(),recovered.position.z(),0,40,40,ground) || fabsf(recovered.position.y()-ground)>0.01f) {
		_status="Turning grab failed source recovery, root turn or room floor contact"; return false;
	}
	if (!updateEnemies(33) || _enemies.actors[0].motion!=112 || _enemies.actors[0].mirrored ||
	    !captureEnemy("r214-enemy-grab-recovered.png")) { _status="Crimson grab did not return to walking"; return false; }
	debug("HD room enemy grab: PASS: source 15/4, mirrored clip 122, contact signals, paused motion/RNG, %.2f room units, %.3f radians, recovery and resumed gait",
		(recovered.position-grabStart).length(),recovered.yaw-grabYaw);
	if (_enemies.actors[0].controller!=11 || !updateEnemies(100) || _enemies.actors[0].motion!=135 || !_enemies.actors[0].mirrored) {
		_status="Resumed pursuit did not enter its source swipe attack"; return false;
	}
	for (uint i=0;i<4;++i) updateEnemies(100);
	if (!(_enemies.actors[0].actionSignals&1) || !captureEnemy("r214-enemy-swipe.png")) { _status="Original swipe has no visible contact pose"; return false; }
	for (uint i=0;i<100 && _enemies.actors[0].controller==11;++i) updateEnemies(100);
	if (_enemies.actors[0].controller!=1 || _enemies.actors[0].actionInitialized) { _status="Original swipe could not recover to pursuit"; return false; }
	debug("HD room enemy attack: PASS: source swipe clip 135 mirrored, visible contact signal and recovery to pursuit; hit/player damage pending");
	// Put the same live actor on two authored corridor route nodes and face
	// it away from Chris. The pursuit gate, rather than a forced state number,
	// must request the source turn and then recover with its cooldown intact.
	_playerPosition=_roomRoutes.points[8].position;
	EnemyActor turning=_enemies.actors[0]; turning.position=_roomRoutes.points[9].position;
	const Math::Vector3d rearTarget=_playerPosition-turning.position;
	turning.yaw=atan2f(rearTarget.x(),rearTarget.z())+float(M_PI); turning.route=RouteState();
	turning.controller=1; turning.requestedParameter=0; turning.pursuitInitialized=false; turning.actionInitialized=false; turning.attackCooldown=0;
	_enemies.actors[0]=turning;
	if (!updateEnemies(33) || _enemies.actors[0].controller!=13 || !updateEnemies(100) ||
	    (_enemies.actors[0].motion!=129 && _enemies.actors[0].motion!=139) || _enemies.actors[0].attackCooldown<140) {
		_status="Rear-target pursuit failed to start its source turn-around"; return false;
	}
	const EnemyActor turnPause=_enemies.actors[0]; const CampaignRandom turnRandom=_campaignRandom;
	_inventoryOpen=true; const bool turnMenu=updateEnemies(100); _inventoryOpen=false;
	_focusPaused=true; const bool turnFocus=updateEnemies(100); _focusPaused=false;
	if (turnMenu || turnFocus || _enemies.actors[0].frame!=turnPause.frame || _enemies.actors[0].attackCooldown!=turnPause.attackCooldown ||
	    _enemies.actors[0].yaw!=turnPause.yaw || (_enemies.actors[0].position-turnPause.position).length()>0.00001f ||
	    memcmp(&_campaignRandom,&turnRandom,sizeof(turnRandom))) { _status="Source turn advances through a modal pause"; return false; }
	for (uint i=0;i<5;++i) updateEnemies(100);
	if (!captureEnemy("r214-enemy-turn-around.png")) { _status="Source turn has no visible midpoint"; return false; }
	bool followUp=false;
	for (uint i=0;i<100 && (_enemies.actors[0].controller==13 || _enemies.actors[0].controller==14);++i) {
		followUp|=_enemies.actors[0].controller==14; updateEnemies(100);
	}
	const EnemyActor turned=_enemies.actors[0];
	const float turnAngle=atan2f(sinf(turned.yaw-turnPause.yaw),cosf(turned.yaw-turnPause.yaw));
	if (turned.controller!=1 || turned.actionInitialized || turned.attackCooldown<=0 ||
	    fabsf(turnAngle)<2 || !floorHeight(_collisionMesh,turned.position.x(),turned.position.z(),0,40,40,ground) ||
	    fabsf(turned.position.y()-ground)>0.01f || !updateEnemies(33) || _enemies.actors[0].motion!=112) {
		_status="Turn-around did not retain floor/cooldown and resume pursuit"; return false;
	}
	debug("HD room enemy turn: PASS: rear-target request, original clip %u, modal pause/RNG, state-14 follow-up %u, %.3f radians, cooldown %.2f, walking resumed",
		turnPause.motion,followUp,turnAngle,turned.attackCooldown);
	if (!verifyEnemyContact() || !verifyKnifeContact()) return false;
	ProgressState later=_progress; EnemyScene next;
	CampaignRandom laterRandom=_campaignRandom;
	// The pursuit replay has already alerted this identity. Its normal room
	// reconstruction must retain that awareness, rather than starting idle.
	if (!later.zombieAlerted(175) || !prepareEnemies(2,0x14,_enemySpawns,later,next,laterRandom) ||
	    next.actors.size()!=1 || next.actors[0].source!=9 || next.actors[0].controller!=1) {
		_status="Previously observed Crimson did not retain pursuit on reconstruction"; return false;
	}
	// The following standing-idle regression deliberately owns an unseen
	// fixture. Clear only this copied identity; ordinary play retains it.
	later.alertedZombies[175/32]&=~(1U<<(175%32)); laterRandom=_campaignRandom;
	if (!prepareEnemies(2,0x14,_enemySpawns,later,next,laterRandom) || next.actors.size()!=1 || next.actors[0].source!=9 || next.actors[0].motion!=111 || next.actors[0].controller!=0 || next.actors[0].frozen) {
		_status="Original post-event enemy pattern was not selected"; return false;
	}
	// Exercise live animation/modal gates without committing the verifier-only flag.
	_enemies=next; _inventoryOpen=true;
	const bool blocked=updateEnemies(100); _inventoryOpen=false;
	const bool advanced=updateEnemies(100); _focusPaused=wasFocused;
	const bool valid=!blocked && advanced && _enemies.actors[0].frame>0;
	if (!valid) { _status="Enemy animation failed its modal pause/resume check"; return false; }
	ProgressState saved;
	Common::SaveFileManager &manager=*_system->getSavefileManager();
	manager.clearError(); manager.removeSavefile("openre-hd-enemy-verify-a.sav"); manager.clearError(); manager.removeSavefile("openre-hd-enemy-verify-b.sav");
	// Load with the live flag clear: room initialization must use the saved
	// wake event's flag before it publishes its replacement actor scene.
	_progress.campaign.set(1,0x2f,false);
	if (!writeProgress(later,"openre-hd-enemy-verify",saved) || !loadProgress("openre-hd-enemy-verify") ||
	    !_progress.campaign.get(1,0x2f) || _enemies.actors.size()!=1 || _enemies.actors[0].source!=9 || _enemies.actors[0].motion!=111 || _enemies.actors[0].controller!=0) {
		_status="Enemy room initialization used stale flags while loading a save"; return false;
	}
	if (!verifyEnemyIdle()) return false;
	_progress=original;
	if (!loadRoom(2,0x14,&position,cut,yaw,&original) || _enemies.actors.size()!=1 || _enemies.actors[0].source!=8) return false;
	_campaignRandom=originalRandom;
	manager.clearError(); manager.removeSavefile("openre-hd-enemy-verify-a.sav"); manager.clearError(); manager.removeSavefile("openre-hd-enemy-verify-b.sav");
	debug("HD room enemy: PASS: source pattern 18/19, em50 variant/groups/scale, dormant clip 10, %u visible room pixels; gated/paused/one-shot wake, get-up %.2f units, %u walking wraps, native pursuit %.2f units to source state %u; floor contact, paused motion/RNG and saved wake flag",visible,moved,wraps,pursued,requested);
	return true;
}
} // namespace HD
} // namespace Reevengi
