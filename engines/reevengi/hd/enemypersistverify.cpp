/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/opening.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::verifyZombieAwareness() {
	const ProgressState previous=_progress;const CampaignRandom rng=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
	const auto fail=[&](const char *text){_status=text;return false;};
	const char *prefix="openre-hd-awareness-verify";
	auto &manager=*_system->getSavefileManager();
	const auto cleanup=[&](){for(const char *suffix:{"-a.sav","-b.sav"})manager.removeSavefile(Common::String(prefix)+suffix);};cleanup();
	_progress.startChris();
	const Math::Vector3d stair(-140.072617f,.001486f,-405.881683f);
	if(!loadRoom(2,7,&stair,3,0) || _enemies.actors.size()!=2)return fail("Awareness replay has no original two-zombie stairwell profile");
	const EnemyScene initial=_enemies;const uint id=initial.actors[0].persistentId,other=initial.actors[1].persistentId;
	// Controlled target/idle entry isolates detection using the installed model.
	// The room/spawn IDs, serializer, reconstruction and later simulation are real.
	EnemyActor &seen=_enemies.actors[0];seen.controller=0;seen.motion=0;seen.frame=0;seen.activationFlags&=~0x80000000U;
	Math::Vector3d delta;const Math::Vector3d target=seen.position+Math::Vector3d(sinf(seen.yaw)*300,0,cosf(seen.yaw)*300);
	if(!advanceOpeningZombie(seen,_enemies.models[seen.model],target,target,true,true,33,_campaignRandom,delta) ||
	   seen.controller!=1 || !(seen.activationFlags&0x80000000U))return fail("Installed ordinary zombie did not latch detection");
	ProgressState departure=_progress;rememberRoomEnemies(departure);
	if(!departure.zombieAlerted(id))return fail("Outgoing room forgot the detected global enemy identity");
	const bool otherAware=departure.zombieAlerted(other);
	if(!loadRoom(1,6,nullptr,7,float(M_PI),&departure))return false;_progress=departure;
	if(!saveProgress(prefix))return false;
	_progress.startChris();if(!loadProgress(prefix) || !_progress.zombieAlerted(id) || _progress.zombieAlerted(other)!=otherAware)return fail("Saved awareness was lost or leaked to another enemy identity");
	if(!loadRoom(2,7,&stair,3,0) || _enemies.actors.size()!=2)return false;
	const auto &returned=_enemies.actors[0];
	if(returned.persistentId!=id || returned.controller!=1 || !(returned.activationFlags&0x80000000U) ||
	   (!otherAware && _enemies.actors[1].controller!=initial.actors[1].controller))return fail("Stairwell reconstruction reset awareness or alerted an unseen neighbour");
	const Math::Vector3d before=returned.position;
	_focusPaused=true;updateEnemies(33);_focusPaused=false;
	if(_enemies.actors[0].position!=before)return fail("Alerted room-entry zombie bypassed focus pause");
	updateEnemies(33);
	if(!_enemies.actors[0].pursuitInitialized || (_enemies.actors[0].position-before).length()<=.001f)return fail("Alerted stairwell zombie did not walk on its first live update");
	const ProgressState retained=_progress;
	if(loadRoom(9,255) || memcmp(retained.alertedZombies,_progress.alertedZombies,sizeof(retained.alertedZombies)))return fail("Failed room load changed awareness memory");
	_progress.startChris();for(uint word:_progress.alertedZombies)if(word)return fail("New Game retained prior zombie awareness");
	if(!loadRoom(stage,room,&feet,cut,yaw,&previous))return false;
	_progress=previous;_campaignRandom=rng;cleanup();
	debug("HD zombie awareness: PASS: installed stairwell detection/global identities, outgoing snapshot, intervening-room disk save/load, unseen-neighbour isolation, first-update pursuit, focus pause, failed-load conservation and New Game reset");
	return true;
}

bool ProbeEngine::verifyEnemyPersistence() {
	if (_stage!=2 || _room!=0x14 || _enemies.actors.size()!=1 || _enemies.actors[0].persistentId!=175 ||
	    _enemies.actors[0].health || !_progress.campaign.get(2,175)) { _status="Persistence check has no source-identified Crimson death"; return false; }
	const EnemyScene enemies=_enemies; const ProgressState progress=_progress; const CampaignRandom random=_campaignRandom;
	const KnifeState knife=_knife; const KnifeInput input=_knifeInput; const PlayerDamageState damage=_playerDamage;
	const Math::Vector3d position=_playerPosition, spawn=_spawnPosition; const float yaw=_playerYaw, spawnYaw=_spawnYaw, frame=_motionFrame;
	const uint motion=_motionIndex, cut=_cameraIndex; const bool paused=_paused, automatic=_automaticCamera, animate=_animate, running=_running;
	const WidescreenPan pan=_cameraPan; const Common::String notice=_notice; const uint32 noticeUntil=_noticeUntil;
	bool keys[6]; memcpy(keys,_keys,sizeof(keys));
	Common::SaveFileManager &manager=*_system->getSavefileManager();
	const char *deadPrefix="openre-hd-dead-enemy-verify", *alivePrefix="openre-hd-live-enemy-verify";
	const auto cleanup=[&]() {
		for (const char *prefix:{deadPrefix,alivePrefix}) for (const char *suffix:{"-a.sav","-b.sav"}) {
			manager.clearError(); manager.removeSavefile(Common::String(prefix)+suffix);
		}
	};
	cleanup(); ProgressState deadSaved, aliveSaved;
	if (!writeProgress(progress,deadPrefix,deadSaved) || !deadSaved.campaign.get(2,175)) return false;
	_knife=KnifeState(); _knifeInput=KnifeInput(); _knifePose.clear(); _paused=false;
	ProgressState alive=progress; alive.campaign.set(2,175,false); alive.campaign.set(1,0x2f);
	if (!loadRoom(2,0x14,&position,cut,yaw,&alive)) return false;
	_progress=alive;
	if (_enemies.actors.size()!=1 || _enemies.actors[0].source!=9 || _enemies.actors[0].persistentId!=175 || !_enemies.actors[0].health ||
	    !writeProgress(alive,alivePrefix,aliveSaved)) { _status="Pre-death fixture did not retain the original later-spawn identity"; return false; }
	// Incoming dead flags must win over a currently live actor and flags.
	const CampaignRandom beforeDeadLoad=_campaignRandom;
	if (!loadProgress(deadPrefix) || !_progress.campaign.get(2,175) || !_enemies.actors.empty() || !_enemies.models.empty() ||
	    memcmp(&beforeDeadLoad,&_campaignRandom,sizeof(beforeDeadLoad))) { _status="Saved permanent death respawned an enemy or consumed a health roll"; return false; }
	// Raw records 8 and 9 share mNumber 2 -> ID 175. Both source
	// patterns must respect the same bit, independently of the wake flag.
	for (uint later=0;later<2;++later) {
		ProgressState candidate=_progress; candidate.campaign.set(1,0x2f,later!=0);
		const CampaignRandom before=_campaignRandom;
		if (!loadRoom(2,0x14,&position,cut,yaw,&candidate) || !_enemies.actors.empty() || !_enemies.models.empty() ||
		    memcmp(&before,&_campaignRandom,sizeof(before))) { _status="A different EMS pattern bypassed the shared permanent-death identity"; return false; }
		_progress=candidate;
	}
	// Rejecting a room load must leave this death, scene and random stream intact.
	const CampaignRandom beforeFailure=_campaignRandom;
	if (loadRoom(9,0xff) || _stage!=2 || _room!=0x14 || !_enemies.actors.empty() || !_progress.campaign.get(2,175) ||
	    memcmp(&beforeFailure,&_campaignRandom,sizeof(beforeFailure))) { _status="Failed room load changed permanent enemy progress"; return false; }
	const auto enterDoor=[&](uint index)->bool {
		const RoomDoor door=_doors[index];
		float left=100000, right=-100000, top=100000, bottom=-100000;
		for (const Math::Vector2d &p:door.polygon) { left=MIN(left,p.getX()); right=MAX(right,p.getX()); top=MIN(top,p.getY()); bottom=MAX(bottom,p.getY()); }
		const int first=door.height ? door.floor : int(floorf(_collisionMesh.minimum.y()/50));
		const int end=door.height ? door.floor+door.height : int(ceilf(_collisionMesh.maximum.y()/50))+1;
		for (int band=first;band<end;++band) for (float x=left-55;x<=right+55;x+=10) for (float z=top-55;z<=bottom+55;z+=10) {
			float y; if (!floorHeight(_collisionMesh,x,z,band*50+2,40,40,y)) continue;
			Math::Vector3d contact(x,y,z); moveInRoom(_collisionMesh,contact,Math::Vector3d());
			for (uint heading=0;heading<8;++heading) {
				_playerYaw=heading*float(M_PI/4);
				if (facingDoor(_doors,contact,_playerYaw)!=int(index)) continue;
				_playerPosition=contact; useDoor();
				return _stage==door.stage && _room==door.room && _progress.campaign.get(2,175);
			}
		}
		return false;
	};
	bool leftRoom=false;
	for (uint d=0;d<_doors.size();++d) {
		const RoomDoor &door=_doors[d];
		if (!door.enabled || (door.stage==2 && door.room==0x14) || _itemRules.door(door.key,door.page,_progress).action!=kDoorOpen) continue;
		leftRoom=enterDoor(d); break;
	}
	if (!leftRoom) { _status="Permanent-death replay could not leave through an original unlocked door"; return false; }
	bool returned=false;
	for (uint d=0;d<_doors.size();++d) {
		const RoomDoor &door=_doors[d];
		if (!door.enabled || door.stage!=2 || door.room!=0x14 || _itemRules.door(door.key,door.page,_progress).action!=kDoorOpen) continue;
		returned=enterDoor(d); break;
	}
	if (!returned || !_enemies.actors.empty()) { _status="The killed Crimson Head respawned on an original door round trip"; return false; }
	// Loading a save made before the kill must undo it, even when the live
	// campaign has the death bit. Loading the later save reapplies the kill.
	if (!loadProgress(alivePrefix) || _progress.campaign.get(2,175) || _enemies.actors.size()!=1 || !_enemies.actors[0].health ||
	    !loadProgress(deadPrefix) || !_progress.campaign.get(2,175) || !_enemies.actors.empty()) { _status="Incoming pre/post-kill saves did not replace the live death state"; return false; }
	if (!loadBackground(selectCamera(_cameraRegions,_playerPosition,_cameraIndex))) return false;
	if (ConfMan.hasKey("hd_transition_capture")) {
		Graphics::Surface screen; screen.copyFrom(_background); Common::Array<float> depth=_roomDepth;
		drawPlayer(screen,_playerMesh,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose);
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("r214-after-permanent-death.png")).createWriteStream());
		const bool captured=out && Image::writePNG(*out,screen); screen.free(); if (!captured) return false;
	}
	if (!loadRoom(2,0x14,&position,cut,yaw,&progress)) return false;
	_enemies=enemies; _progress=progress; _campaignRandom=random; _knife=knife; _knifeInput=input; _playerDamage=damage;
	_playerPosition=position; _playerYaw=yaw; _spawnPosition=spawn; _spawnYaw=spawnYaw; _motionIndex=motion; _motionFrame=frame;
	_paused=paused; _automaticCamera=automatic; _animate=animate; _running=running; _cameraPan=pan; _notice=notice; _noticeUntil=noticeUntil; memcpy(_keys,keys,sizeof(keys));
	if (!updatePose() || (_knife.phase!=KnifeState::kLowered && !attachKnife(_knifeMesh,_bones,_playerBonePose,_knifePose))) return false;
	cleanup();
	debug("HD enemy persistence: PASS: r214 local 2 -> global 175, source bank-2 death; both EMS patterns, no health reroll, original door round trip, incoming live/dead disk saves and failed-load preservation; scene/RNG restored");
	return true;
}
} // namespace HD
} // namespace Reevengi
