/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/weaponvisibility.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::applyKnifeContact(uint height, const Math::Vector3d *queryFeet, float queryYaw, const Common::Array<Math::Matrix4> *queryBones) {
	const Math::Vector3d feet=queryFeet ? *queryFeet : _playerPosition;
	const float heading=queryFeet ? queryYaw : _playerYaw;
	const Common::Array<Math::Matrix4> &jointPose=queryBones ? *queryBones : _playerBonePose;
	if (_customRoom || height>2 || !_progress.health || _playerDamage.reaction>=0 || (_progress.equippedWeapon!=1 && _progress.equippedWeapon!=2) ||
	    jointPose.size()!=_bones.size()) return false;
	if(!_roomCollision)return false;
	WeaponSceneVisibility visibility(_roomCollision->lineScene,sourceCollisionLineConfig());
	Math::Vector3d root; float handHeight=150;
	if(!prepareWeaponVisibilityOrigin(feet,2,_bones,jointPose,root))return false;
	for (uint b=0;b<_bones.size();++b) {
		if (_bones[b].animationId==9) { Math::Vector3d hand; jointPose[b].transform(&hand,true); handHeight=hand.y(); }
	}
	Common::Array<KnifeTarget> targets;
	for (uint i=0;i<_enemies.actors.size();++i) {
		const EnemyActor &actor=_enemies.actors[i]; KnifeTarget target;
		if (actor.dog.active && actor.model<_enemies.models.size() && dogWeaponTarget(_enemies.models[actor.model],actor,target)) { target.actor=i; targets.push_back(target); }
		else if (actor.model<_enemies.models.size() && (crimsonZombieModel(_enemies.models[actor.model].name) ||
		    ordinaryZombieProfile(_stage,_room,actor.persistentId,_enemies.models[actor.model].name)) &&
		    crimsonKnifeTarget(_enemies.models[actor.model],actor,target)) { target.actor=i; targets.push_back(target); }
	}
	KnifeTarget beeTarget;if(specimenBeeTarget(beeTarget))targets.push_back(beeTarget);
 KnifeTarget yawnTarget;if(yawnWeaponTarget(yawnTarget))targets.push_back(yawnTarget);
 KnifeTarget lisaTarget;if(cabinEncounterTarget(lisaTarget))targets.push_back(lisaTarget);
 collectResidenceBeeTargets(targets,_enemies.actors.size()+3);
	Common::Array<uint> selected;
	if (!selectKnifeTargets(height,feet,heading,root,visibility,targets,selected) || selected.empty()) return false;
	const uint id=selected[0];if(id>=_enemies.actors.size()+3)return hitResidenceBeeTarget(id-(_enemies.actors.size()+3),1);if(id==_enemies.actors.size()+2)return hitCabinEncounter(1,feet);if(id==_enemies.actors.size()+1)return hitYawn(1,height,feet,heading,jointPose);if(id==_enemies.actors.size())return hitSpecimenBee(1); EnemyActor next=_enemies.actors[id]; const EnemyModel &model=_enemies.models[next.model];
	const Math::Vector3d relative=next.position-feet;
	const float distance=sqrtf(relative.x()*relative.x()+relative.z()*relative.z());
	// 0x6aa1ea: hand's world height plus tan(+/-30 degrees) times
	// horizontal distance, expressed above the target's actor origin.
	const float pitch=height==0 ? 0.5235987901687622f : height==2 ? -0.5235987901687622f : 0;
	const float hitHeight=feet.y()+handHeight+tanf(pitch)*distance-next.position.y();
	CampaignRandom random=_campaignRandom; const uint prior=next.health;
	const bool ordinary=ordinaryZombieProfile(_stage,_room,next.persistentId,model.name);
	if (!(next.dog.active ? applyDogWeapon(next,model,feet,false,random,false,false,_progress.character) : ordinary ? applyOpeningZombieKnife(next,model,hitHeight,random) : applyCrimsonKnife(next,model,hitHeight,random)) || !poseEnemy(model,next,_status)) return false;
	ProgressState progress=_progress;CampaignFlags &flags=progress.campaign;
	if (!next.health && !((ordinary || next.dog.active) ? flags.set(2,next.persistentId) : markCrimsonDeath(next,flags))) return false;
	if(!rememberCorpseDeath(progress,random,next,model))return false;
	_enemies.actors[id]=next; _campaignRandom=random; _progress=progress;
	if(!next.dog.active && next.health<prior)_sound->zombieCue(id,crimsonZombieModel(model.name) ? 0x92 : 0x12,(next.position-_playerPosition).length(),true);
	debug("HD knife contact: actor %u, aim %u, height %.2f, health %u -> %u, combat phase %u motion %u",next.source,height,hitHeight,prior,next.health,next.combatPhase,next.motion);
	return true;
}

bool ProbeEngine::applyHandgunContact(uint height,const Math::Vector3d &feet,float yaw,const Common::Array<Math::Matrix4> &bones) {
	if (_customRoom || height>2 || !_progress.health || _playerDamage.reaction>=0 || !firearmItem(_progress.equippedWeapon) || bones.size()!=_bones.size()) return false;
	if(!_roomCollision)return false;
	WeaponSceneVisibility visibility(_roomCollision->lineScene,sourceCollisionLineConfig());
	Math::Vector3d root;float handHeight=150;
	if(!prepareWeaponVisibilityOrigin(feet,2,_bones,bones,root))return false;
	for (uint b=0;b<_bones.size();++b){
		if (_bones[b].animationId==9) {Math::Vector3d hand;bones[b].transform(&hand,true);handHeight=hand.y();}
	}
	Common::Array<KnifeTarget> targets;
	for (uint i=0;i<_enemies.actors.size();++i) {
		const EnemyActor &actor=_enemies.actors[i]; KnifeTarget target;
		if (actor.dog.active && actor.model<_enemies.models.size() && dogWeaponTarget(_enemies.models[actor.model],actor,target)) { target.actor=i; targets.push_back(target); }
		else if (actor.model<_enemies.models.size() &&
		    (crimsonZombieModel(_enemies.models[actor.model].name) || ordinaryZombieProfile(_stage,_room,actor.persistentId,_enemies.models[actor.model].name)) &&
		    crimsonKnifeTarget(_enemies.models[actor.model],actor,target)) { target.actor=i; targets.push_back(target); }
	}
	KnifeTarget beeTarget;if(specimenBeeTarget(beeTarget))targets.push_back(beeTarget);
 KnifeTarget yawnTarget;if(yawnWeaponTarget(yawnTarget))targets.push_back(yawnTarget);
 KnifeTarget lisaTarget;if(cabinEncounterTarget(lisaTarget))targets.push_back(lisaTarget);
 collectResidenceBeeTargets(targets,_enemies.actors.size()+3);
	const uint eq=_progress.equippedWeapon;
	const bool shotgun=(eq==6 || eq==13 || (eq>=7 && eq<=10) || eq==12 || eq==14),magnum=(eq==11 || eq==15);
	Common::Array<uint> selected;
	if(!(shotgun ? selectShotgunTargets(height,feet,yaw,root,visibility,targets,selected) : selectHandgunTargets(height,feet,yaw,root,visibility,targets,selected)) || selected.empty())return false;
	if(selected[0]>=_enemies.actors.size()+3){bool critical=false;if((eq==3 || eq==5) && !advanceHandgunCritical(_progress.handgunCriticalCounter,_progress.supplyDifficulty,_campaignRandom,critical,_progress.character))return false;const uint wClass=critical?16:firearmClass(eq);return hitResidenceBeeTarget(selected[0]-(_enemies.actors.size()+3),wClass?wClass:2);}
	if(selected[0]==_enemies.actors.size()+2){bool critical=false;if(!shotgun && !magnum && !advanceHandgunCritical(_progress.handgunCriticalCounter,_progress.supplyDifficulty,_campaignRandom,critical,_progress.character))return false;return hitCabinEncounter(magnum?3:shotgun?4:critical?16:2,feet);}
	if(selected[0]==_enemies.actors.size()+1){bool critical=false;if(!shotgun && !magnum && !advanceHandgunCritical(_progress.handgunCriticalCounter,_progress.supplyDifficulty,_campaignRandom,critical,_progress.character))return false;return hitYawn(magnum ? 3:shotgun ? 4:critical ? 16:2,height,feet,yaw,bones);}
	if(selected[0]==_enemies.actors.size()){bool critical=false;if(!shotgun && !magnum && !advanceHandgunCritical(_progress.handgunCriticalCounter,_progress.supplyDifficulty,_campaignRandom,critical,_specimenNormal.player1580))return false;return hitSpecimenBee(magnum ? 3:shotgun ? 4:critical ? 16:2);}
	// Magnum class3 publishes up to three ordered contacts; each later
 // segment must cross the preceding actual body. Shotgun collateral remains separate.
	Common::Array<EnemyActor> changed;ProgressState progress=_progress;CampaignRandom random=_campaignRandom;
	for(uint hit=0;hit<MIN<uint>(magnum ? 3:1,selected.size());++hit){
 if(hit){const KnifeTarget *previous=nullptr,*nextTarget=nullptr;for(const auto &target:targets){if(target.actor==selected[hit-1])previous=&target;if(target.actor==selected[hit])nextTarget=&target;}
  if(!previous || !nextTarget || !magnumPenetrates(*previous,*nextTarget,root))break;
 }
 if(selected[hit]>=_enemies.actors.size())break;
	const uint id=selected[hit]; EnemyActor next=_enemies.actors[id]; const EnemyModel &model=_enemies.models[next.model];
		const uint before=next.health;bool critical=false;
		if(!shotgun && !magnum && !advanceHandgunCritical(progress.handgunCriticalCounter,progress.supplyDifficulty,random,critical))return false;
		const Math::Vector3d relative=next.position-feet;
		const float distance=sqrtf(relative.x()*relative.x()+relative.z()*relative.z());
		const float pitch=height==0 ? 0.5235987901687622f : height==2 ? -0.5235987901687622f : 0;
		const float hitHeight=feet.y()+handHeight+tanf(pitch)*distance-next.position.y();
		const Math::Vector3d bearing=feet-next.position;
		const bool front=bearing.x()*sinf(next.yaw)+bearing.z()*cosf(next.yaw)>=0;
		bool headContact=false;
		for(uint b=0;b<model.bones.size();++b)if(model.bones[b].animationId==(next.dog.active ? 5 : 4) && b<next.bonePose.size()){
			Math::Vector3d head;next.bonePose[b].transform(&head,true);head*=next.scale;
			KnifeCapsule point;point.bottom=next.position+Math::Vector3d(head.x()*cosf(next.yaw)+head.z()*sinf(next.yaw),head.y(),head.z()*cosf(next.yaw)-head.x()*sinf(next.yaw));
			// Use the original weapon volume for the animated head point. The
			// retail per-part candidate ranking remains a separate translation.
			headContact=shotgun ? shotgunVolumeContact(height,feet,yaw,point) : handgunVolumeContact(height,feet,yaw,point);
	}
	if (!(next.dog.active ? applyDogWeapon(next,model,feet,true,random,shotgun,headContact,progress.character,magnum) :
     magnum ? applyZombieMagnum(next,model,hitHeight,random,relative.getSquareMagnitude(),headContact,front,hit==0) :
	    crimsonZombieModel(model.name) ? applyCrimsonFirearm(next,model,hitHeight,random,shotgun,critical,relative.getSquareMagnitude(),front) :
	    shotgun ? applyOpeningZombieShotgun(next,model,hitHeight,random,relative.getSquareMagnitude(),headContact,front,progress.shotgunHeadCounter,progress.supplyDifficulty) : applyOpeningZombieHandgun(next,model,hitHeight,random,critical,relative.getSquareMagnitude(),headContact,front)) || !poseEnemy(model,next,_status)) return false;
	if(!next.health && !progress.campaign.set(2,next.persistentId))return false;
	if(next.headDestroyed && !progress.markZombieHeadDestroyed(next.persistentId))return false;
 if(!rememberCorpseDeath(progress,random,next,model))return false;
	changed.push_back(next);
	debug("HD firearm contact: actor %u, aim %u, health %u -> %u, phase %u, critical%u head destroyed%u next interval%u",next.source,height,before,next.health,next.combatPhase,critical,next.headDestroyed,progress.handgunCriticalCounter);
	}
	for(uint hit=0;hit<changed.size();++hit){
		const uint id=selected[hit];const EnemyActor &next=changed[hit];
		if(next.headDestroyed)_sound->zombieCue(id,0x17,(next.position-_playerPosition).length(),true);
		else if(!next.dog.active && next.health<_enemies.actors[id].health)_sound->zombieCue(id,crimsonZombieModel(_enemies.models[next.model].name) ? 0x93:0x13,(next.position-_playerPosition).length(),true);
		_enemies.actors[id]=next;
	}
	_campaignRandom=random;_progress=progress;
	return true;
}

bool ProbeEngine::verifyKnifeContact() {
	if (_enemies.actors.size()!=1 || _roomRoutes.points.size()<10) return false;
	const EnemyScene enemies=_enemies; const ProgressState progress=_progress; const CampaignRandom random=_campaignRandom;
	const KnifeState knife=_knife; const KnifeInput input=_knifeInput; const PlayerDamageState damage=_playerDamage;
	const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw, frame=_motionFrame;
	const uint motion=_motionIndex, cut=_cameraIndex; const bool paused=_paused, automatic=_automaticCamera;
	const Common::String notice=_notice; const uint32 noticeUntil=_noticeUntil;
	bool keys[6]; memcpy(keys,_keys,sizeof(keys));
	// Exercise both real knockdown orientations independently of whether
	// this encounter's current MSL marker permits a random knockdown.
	const EnemyModel &source=_enemies.models[0];
	for (uint orientation=0;orientation<2;++orientation) {
		EnemyActor fallen=_enemies.actors[0]; fallen.position=_roomRoutes.points[9].position;
		fallen.health=fallen.maxHealth; fallen.frozen=false; fallen.waking=false; fallen.combatPhase=1;
		fallen.downOrientation=orientation; fallen.motion=orientation ? 19 : 82; fallen.frame=0; fallen.mirrored=false;
		CampaignRandom recovery;
		for (uint i=0;i<200 && fallen.combatPhase;++i) {
			Math::Vector3d delta;
			if (!advanceCrimsonFall(fallen,source,100,recovery,delta)) { _status="Installed knockdown/wait could not advance"; return false; }
			moveInRoom(enemyRoomCollision(),fallen.position,delta);
			if (!poseEnemy(source,fallen,_status)) return false;
		}
		if (!fallen.waking || fallen.motion!=(orientation ? 118U : 117U)) { _status="Installed knockdown chose the wrong get-up orientation"; return false; }
		for (uint i=0;i<100 && fallen.waking;++i) {
			Math::Vector3d delta; float heading;
			if (!zombieGetUpMovement(fallen,source.motions[fallen.motion],_playerPosition,100,heading,delta)) { _status="Installed get-up root transform is unsupported"; return false; }
			fallen.yaw=heading; moveInRoom(enemyRoomCollision(),fallen.position,delta);
			if (!advanceEnemyPresentation(fallen,source.motions,100) || !poseEnemy(source,fallen,_status)) return false;
		}
		if (fallen.waking || fallen.controller!=1 || fallen.motion!=111) { _status="Installed knockdown did not recover to pursuit"; return false; }
	}
	_progress.startChris(); _progress.campaign=progress.campaign; _progress.campaign.set(3,0x84,false);
	_progress.equipWeapon(2); _playerDamage=PlayerDamageState(); _knife=KnifeState(); _knifeInput=KnifeInput();
	_knifeInput.ready=true; _knifeInput.attack=true; _paused=false; _automaticCamera=false; memset(_keys,0,sizeof(_keys));
	EnemyActor &actor=_enemies.actors[0]; actor.position=_roomRoutes.points[9].position; actor.yaw=float(M_PI);
	actor.motion=111; actor.frame=0; actor.controller=0; actor.waking=false; actor.frozen=false;
	actor.combatPhase=0; actor.hitInvulnerability=0; actor.mirrored=false;
	if (!poseEnemy(_enemies.models[actor.model],actor,_status) || !actor.health) return false;
	_playerPosition=actor.position-Math::Vector3d(0,0,85); _playerYaw=0;
	float ground;
	if (!floorHeight(_collisionMesh,_playerPosition.x(),_playerPosition.z(),actor.position.y(),40,40,ground)) { _status="Knife encounter approach has no floor"; return false; }
	_playerPosition.y()=ground; _motionIndex=0; _motionFrame=0; if (!updatePose()) return false;
	const auto capture=[&](const char *name)->bool {
		if (!loadBackground(selectCamera(_cameraRegions,_playerPosition,_cameraIndex))) return false;
		Graphics::Surface screen; screen.copyFrom(_background); Common::Array<float> depth=_roomDepth;
		const RoomProjection camera(_cameras[_cameraIndex], kSceneWidth, kSceneHeight); ActorFlash flash;
		drawEnemies(screen,camera,depth,flash);
		drawPlayer(screen,_playerMesh,camera,_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose,&flash);
		drawKnife(screen,camera,depth,flash);
		bool ok=true;
		if (ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			ok=out && Image::writePNG(*out,screen);
		}
		screen.free(); return ok;
	};
	const uint initial=actor.health;
	_playerYaw=float(M_PI); const CampaignRandom miss=_campaignRandom;
	if (applyKnifeContact(1) || actor.health!=initial || memcmp(&miss,&_campaignRandom,sizeof(miss))) { _status="Knife damaged an enemy behind Chris"; return false; }
	_playerYaw=0;
	if(!_roomCollision){_status="Knife wall fixture lost the owned collision scene";return false;}
	const CollisionStaticRegistry unblocked=_roomCollision->registry;
	const float wallZ=(_playerPosition.z()+actor.position.z())*.5f;SbcCollision blocker;
	blocker.mesh.vertices.push_back(Math::Vector3d(_playerPosition.x()-1000,-1000,wallZ));
	blocker.mesh.vertices.push_back(Math::Vector3d(_playerPosition.x(),2000,wallZ));
	blocker.mesh.vertices.push_back(Math::Vector3d(_playerPosition.x()+1000,-1000,wallZ));
	blocker.mesh.minimum=Math::Vector3d(_playerPosition.x()-1000,-1000,wallZ);blocker.mesh.maximum=Math::Vector3d(_playerPosition.x()+1000,2000,wallZ);
	SceneTriangle wall;wall.vertex[0]=0;wall.vertex[1]=1;wall.vertex[2]=2;wall.surfaceNormal=Math::Vector3d(0,0,-1);blocker.mesh.triangles.push_back(wall);
	CollisionPair pair;pair.face[1]=65535;pair.category=0x400;blocker.pairs.push_back(pair);
	blocker.objectBounds={blocker.mesh.minimum,blocker.mesh.maximum};blocker.trees[0].bounds=blocker.objectBounds;blocker.trees[0].nodes.resize(1);
	blocker.trees[0].nodes[0].flags=0x10;blocker.trees[0].nodes[0].bounds[0]=blocker.objectBounds;
	CollisionStaticProxy proxy;proxy.identity=0x7ffffe01;proxy.objectIdentity=0x7ffffe02;proxy.resource=&blocker;proxy.enabled=proxy.objectEnabled=true;proxy.groupMask=2;proxy.bucketMask=1;uint handle;
	if(!addCollisionProxy(_roomCollision->registry,proxy,0,handle)){_roomCollision->registry=unblocked;_status="Knife source-profile blocker could not register";return false;}
	const bool throughWall=applyKnifeContact(1);_roomCollision->registry=unblocked;
	if (throughWall || actor.health!=initial || memcmp(&miss,&_campaignRandom,sizeof(miss))) { _status="Knife damaged an enemy through a wall"; return false; }
	for (uint i=0;i<100 && actor.health==initial;++i) updatePlayer(100);
	if (actor.health>=initial || !_knife.hitChecked || !capture("r214-knife-hand-hit.png")) { _status="Native knife swing did not damage its original candidate"; return false; }
	const uint wounded=actor.health; const CampaignRandom hitRandom=_campaignRandom; const KnifeState hitKnife=_knife;
	_inventoryOpen=true; const bool menu=updatePlayer(100) || updateEnemies(100); _inventoryOpen=false;
	_focusPaused=true; const bool focus=updatePlayer(100) || updateEnemies(100); _focusPaused=false;
	if (menu || focus || actor.health!=wounded || _knife.frame!=hitKnife.frame || memcmp(&hitRandom,&_campaignRandom,sizeof(hitRandom))) { _status="Paused knife encounter changed combat state"; return false; }
	// Fixed target presentation isolates player contact from its already
	// independently tested pursuit/attack controllers. Falls still use the
	// real scene update and installed root/pose data.
	bool falling=false;
	for (uint i=0;i<2000 && actor.combatPhase!=3;++i) {
		updatePlayer(100);
		if (actor.combatPhase || actor.waking) updateEnemies(100);
		if (!actor.health && actor.combatPhase==1 && !falling) {
			falling=true; for (uint f=0;f<4;++f) updateEnemies(100);
			if (!capture("r214-knife-enemy-fall.png")) return false;
		}
	}
	if (actor.health || actor.combatPhase!=3 || actor.motion!=23 || !falling || !capture("r214-knife-enemy-dead.png")) { _status="Native knife damage did not finish the original Crimson death path"; return false; }
	const CampaignRandom deadRandom=_campaignRandom; const Math::Vector3d deadPosition=actor.position;
	for (uint i=0;i<30;++i) { updatePlayer(100); updateEnemies(100); }
	if (actor.health || actor.combatPhase!=3 || (actor.position-deadPosition).length()>0.00001f || memcmp(&deadRandom,&_campaignRandom,sizeof(deadRandom))) {
		_status="Dead Crimson Head moved or remained a knife target"; return false;
	}
	if (!_progress.campaign.get(2,175) || !verifyEnemyPersistence()) { if (_status.empty()) _status="Crimson death did not persist its original identity"; return false; }
	_enemies=enemies; _progress=progress; _campaignRandom=random; _knife=knife; _knifeInput=input; _playerDamage=damage;
	_playerPosition=position; _playerYaw=yaw; _motionIndex=motion; _motionFrame=frame; _paused=paused; _automaticCamera=automatic;
	_notice=notice; _noticeUntil=noticeUntil; memcpy(_keys,keys,sizeof(keys));
	if (!loadBackground(cut) || !updatePose()) return false;
	debug("HD knife combat: PASS: original frame-8 candidate/hand-height damage, %u -> %u first hit, pause/RNG, repeated swings, source death clip 127 and held corpse 23; scene restored",initial,wounded);
	return true;
}
} // namespace HD
} // namespace Reevengi
