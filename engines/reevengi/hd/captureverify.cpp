/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "common/savefile.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::verifyCaptureAssets() {
	if (_enemies.actors.size()!=1 || _enemies.actors[0].model>=_enemies.models.size()) return false;
	EnemyActor &actor=_enemies.actors[0]; const EnemyActor original=actor;
	const EnemyModel &model=_enemies.models[actor.model];
	const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw,frame=_motionFrame;
	const uint motion=_motionIndex; const bool animate=_animate; const uint32 notice=_noticeUntil;
	const CampaignRandom random=_campaignRandom; const ProgressState progress=_progress;
	Common::String error; float deformation=0; uint poses=0;
	_noticeUntil=0; _animate=true;
	for (uint phase=0;phase<5 && error.empty();++phase) {
		const uint playerClip=0x14a+phase,enemyClip=56+phase;
		if (playerClip>=_motions.size() || enemyClip>=model.motions.size() || _motions[playerClip].frames<2 || model.motions[enemyClip].frames<2) { error="Original front capture motion mapping is missing"; break; }
		Common::Array<Math::Vector3d> first;
		for (uint sample=0;sample<3 && error.empty();++sample) {
			actor=original; actor.motion=enemyClip; actor.frame=(model.motions[enemyClip].frames-1)*(sample*0.5f); actor.secondaryWeight=0; actor.mirrored=false;
			if (!poseEnemy(model,actor,_status) || !zombieCaptureAnchor(original.position,original.yaw,true,_playerPosition,_playerYaw)) { error=_status; break; }
			_motionIndex=playerClip; _motionFrame=(_motions[playerClip].frames-1)*(sample*0.5f);
			if (!updatePose()) { error=_status; break; }
			if (!sample) first=_pose;
			else for (uint v=0;v<_pose.size();++v) deformation=MAX(deformation,(_pose[v]-first[v]).length());
			++poses;
			if (sample==1 && ConfMan.hasKey("hd_transition_capture")) {
				draw(); Graphics::Surface screen; screen.copyFrom(*_system->lockScreen()); _system->unlockScreen();
				const Common::String name=Common::String::format("capture-source-front-%u.png",phase);
				Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
				if (!out || !Image::writePNG(*out,screen)) error="Cannot write capture asset diagnostic";
				screen.free();
			}
		}
		debug("HD capture pair data: Chris clip %u/%u frames, zombie clip %u/%u frames; independent start/middle/end pose samples",playerClip,_motions[playerClip].frames,enemyClip,model.motions[enemyClip].frames);
	}
	actor=original; _playerPosition=position; _playerYaw=yaw; _motionIndex=motion; _motionFrame=frame; _noticeUntil=notice;
	const bool restored=updatePose(); _animate=animate;
	if (!restored || !error.empty() || deformation<1 || poses!=15 || memcmp(&random,&_campaignRandom,sizeof(random)) || _progress.health!=progress.health || _progress.poisonFlags!=progress.poisonFlags) {
		_status=error.empty() ? "Capture asset diagnostic changed state or had no changing poses" : error; return false;
	}
	debug("HD capture data: PASS: source player offset bank, front clips330..334 paired with enemy56..60, 15 independently sampled poses, %.3f vertex deformation, source65-unit anchor/angle; campaign actor/HP/RNG restored; asset sampling is separate from the live capture replay",deformation);
	return true;
}

bool ProbeEngine::verifyFrontCaptureGameplay() {
	if (_enemies.actors.size()!=1 || _enemies.actors[0].model>=_enemies.models.size() ||
	    !ordinaryZombieProfile(_stage,_room,_enemies.actors[0].persistentId,_enemies.models[_enemies.actors[0].model].name)) return false;
	const EnemyScene scene=_enemies; const ProgressState progress=_progress; const CampaignRandom random=_campaignRandom;
	const PlayerDamageState damage=_playerDamage; const FrontCaptureState captureState=_capture;
	const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw,frame=_motionFrame;
	const uint motion=_motionIndex,cut=_cameraIndex; const bool automatic=_automaticCamera,animate=_animate;
	const Common::String notice=_notice; const uint32 noticeUntil=_noticeUntil;
	const EnemyModel &model=scene.models[scene.actors[0].model];
	const auto fail=[&](const char *message) { _status=message; warning("HD live capture: %s",message); return false; };
	const auto capture=[&](const char *name)->bool {
		if (!ConfMan.hasKey("hd_transition_capture")) return true;
		draw(); Graphics::Surface screen; screen.copyFrom(*_system->lockScreen()); _system->unlockScreen();
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
		const bool ok=out && Image::writePNG(*out,screen); screen.free(); return ok;
	};
	// Controlled contact fixture: retain an actual MSL bit-1 marker and the
	// installed attack's root delta. Normal updateEnemies must accept it.
	EnemyActor before,after; Math::Vector3d target; bool found=false;
	if (model.signals.size()<=131) return fail("Missing installed swipe signals");
	for (uint point=0;point<=_roomRoutes.points.size() && !found;++point) for (uint angle=0;angle<8 && !found;++angle) {
		for (const EnemyModel::Signal &signal:model.signals[131]) {
			if (!(signal.flags&1) || !signal.frame) continue;
			before=scene.actors[0]; before.position=point ? _roomRoutes.points[point-1].position : before.position;
			before.yaw=angle*float(M_PI/4); before.controller=11; before.requestedParameter=14;
			before.motion=131; before.frame=signal.frame-1; before.secondaryWeight=0; before.combatPhase=0;
			before.actionInitialized=true; before.actionCanRecover=false; before.mirrored=false; before.actionRoot=Math::Vector3d();
			after=before; CampaignRandom preview=random; Math::Vector3d delta;
			if (!advanceCrimsonAttack(after,model,after.position+Math::Vector3d(0,0,10000),100,preview,delta)) continue;
			moveInRoom(_collisionMesh,after.position,delta);
			ZombieCaptureShape shape; if (!zombieCaptureShape(after.position,after.yaw,shape) || !zombieCaptureClear(shape,_collisionMesh)) continue;
			target=Math::Vector3d(shape.center.x(),after.position.y(),shape.center.z()); float floor;
			if (!floorHeight(_collisionMesh,target.x(),target.z(),target.y(),40,40,floor) || fabsf(floor-target.y())>5) continue;
			target.y()=floor;
			Math::Vector3d anchor; float anchorYaw;
			if (!zombieCaptureAnchor(after.position,after.yaw,true,anchor,anchorYaw) ||
			    !floorHeight(_collisionMesh,anchor.x(),anchor.z(),anchor.y(),40,40,floor) || fabsf(floor-anchor.y())>5) continue;
			found=true; break;
		}
	}
	if (!found) return fail("No installed flat-floor swipe contact fixture");
	_automaticCamera=false; _animate=true; memset(_keys,0,sizeof(_keys)); _running=false;
	const auto prepare=[&](uint health)->bool {
		_enemies=scene; _enemies.actors[0]=before; _progress=progress; _progress.health=health;
		_capture=FrontCaptureState(); _playerDamage=PlayerDamageState(); _campaignRandom=random;
		_knife=KnifeState(); _knifeInput=KnifeInput(); _handgun=HandgunState(); _handgunReload=false;
		_playerPosition=target; _playerYaw=after.yaw; _motionIndex=0; _motionFrame=0;
		memset(_keys,0,sizeof(_keys));
		return updatePose() && loadBackground(selectCamera(_cameraRegions,target,cut));
	};
	if (!prepare(1400)) return false;
	// Refusal paths must not spend RNG, damage HP, or acquire ownership.
	EnemyActor refused=after; _playerDamage.invulnerability=1;
	if (beginFrontCapture(0,refused) || _capture.active()) return fail("Invulnerability did not refuse capture");
	_playerDamage=PlayerDamageState(); _playerPosition+=Math::Vector3d(10000,0,0); refused=after;
	if (beginFrontCapture(0,refused) || memcmp(&_campaignRandom,&random,sizeof(random))) return fail("Missed capture changed ownership or RNG");
	if (!prepare(1400)) return false;
	const SceneMesh collision=_collisionMesh; ZombieCaptureShape shape;
	if (!zombieCaptureShape(after.position,after.yaw,shape)) return false;
	const Math::Vector3d middle=(shape.start[0]+shape.end[0])*0.5f;
	Math::Vector3d axis=shape.end[0]-shape.start[0]; axis.normalize();
	Math::Vector3d u=Math::Vector3d::crossProduct(axis,Math::Vector3d(0,1,0)); u.normalize();
	const Math::Vector3d v=Math::Vector3d::crossProduct(axis,u); const uint first=_collisionMesh.vertices.size();
	_collisionMesh.vertices.push_back(middle+u*200+v*200); _collisionMesh.vertices.push_back(middle-u*200+v*200); _collisionMesh.vertices.push_back(middle-v*200);
	SceneTriangle wall; wall.vertex[0]=first; wall.vertex[1]=first+1; wall.vertex[2]=first+2; _collisionMesh.triangles.push_back(wall);
	refused=after; const bool blocked=beginFrontCapture(0,refused); _collisionMesh=collision;
	if (blocked || _capture.active() || _progress.health!=1400 || memcmp(&_campaignRandom,&random,sizeof(random))) return fail("Capture passed through a static wall");
	if (!prepare(1400)) return false;
	const bool shelfRoom=_stage==2 && _room==15;
	if (shelfRoom) { _darkRoom.pushing.phase=3; _darkRoom.pushing.motion=4; _sound->shelfCue(); }
	if (!updateEnemies(100) || !_capture.active() || !_capture.playerHeld || _enemies.actors[0].controller!=2 || _progress.health!=1400 ||
	    (shelfRoom && (_darkRoom.pushing.active() || _sound->shelfCueActive())))
		return fail("Normal installed swipe did not hand off to front capture");
	refused=after; if (beginFrontCapture(0,refused)) return fail("Capture accepted a second owner");
	const char *prefix="hd-front-capture-verification";
	ProgressState saved;
	if (writeProgress(_progress,prefix,saved)) return fail("Capture allowed a partial-state save");
	if (!updateEnemies(100) || _motionIndex!=330 || !capture("capture-live-front-entry.png")) return fail("Capture entry lost original paired motions");
	const FrontCaptureState paused=_capture; const CampaignRandom pausedRandom=_campaignRandom;
	_inventoryOpen=true; const bool menu=updatePlayer(100) || updateEnemies(100) || captureKey(Common::KEYCODE_UP,true,false); _inventoryOpen=false;
	_saveMenuMode=kSaveMenuLoad; const bool loadMenu=captureKey(Common::KEYCODE_UP,true,false); _saveMenuMode=kSaveMenuNone;
	_focusPaused=true; const bool focus=updatePlayer(100) || updateEnemies(100); _focusPaused=false;
	_paused=true; const bool pause=updatePlayer(100) || updateEnemies(100); _paused=false;
	if (menu || loadMenu || focus || pause || _capture.input || _capture.enemyFrame!=paused.enemyFrame || _capture.playerFrame!=paused.playerFrame ||
	    memcmp(&_campaignRandom,&pausedRandom,sizeof(pausedRandom))) return fail("Capture animation/RNG advanced through pause");
	const uint painBefore=_sound->playerCombatSoundsPlayed(),biteBefore=_sound->zombieAttackSoundsPlayed();
	uint requests=0,total=0; bool biteImage=false;
	for (uint i=0;i<200 && _capture.active();++i) {
		const uint hp=_progress.health,queued=_capture.pendingDamage;
		if (queued) { ++requests; total+=queued; }
		updatePlayer(100);
		if (_progress.health!=hp-queued || (queued && _capture.pendingDamage)) return fail("Queued bite was not applied at the next player update");
		updateEnemies(100);
		if (_capture.phase==2 && _capture.entered && !biteImage) { biteImage=capture("capture-live-front-bite.png"); }
	}
	if (_capture.active() || _capture.playerHeld || requests!=2 || total<340 || total>480 || _progress.health!=1400-total || !biteImage)
		return fail("No-struggle capture did not queue two bites and release both actors");
	if(_sound->playerCombatSoundsPlayed()<painBefore+2 || _sound->zombieAttackSoundsPlayed()!=biteBefore+1)return fail("Live grab lost Chris pain or the original bite impact marker");
	// Use the same key handler as the live event loop, rather than setting
	// the count directly. Chris releases before the 134-frame enemy recoil.
	if (!prepare(1400) || !updateEnemies(100)) return false;
	for (uint i=0;i<250 && _capture.playerHeld;++i) {
		captureKey(Common::KEYCODE_w,true,false); captureKey(Common::KEYCODE_w,false,false);
		updatePlayer(33); updateEnemies(33);
	}
	if (_capture.phase!=4 || _capture.playerHeld || !_capture.enemyActive || _capture.enemyFrame>=60 ||
	    !capture("capture-live-front-escape.png")) return fail("Struggle did not release Chris before the enemy recoil ended");
	Common::Event attack;attack.type=Common::EVENT_KEYDOWN;attack.kbd.keycode=Common::KEYCODE_SPACE;uint32 last=_system->getMillis();handleInputEvent(attack,last);
	if(_paused)return fail("Attack after escaping capture reached the preview pause shortcut");
	const Math::Vector3d released=_playerPosition; _keys[0]=true; updatePlayer(100); _keys[0]=false;
	if ((_playerPosition-released).length()<0.1f) return fail("Movement did not resume during enemy recoil");
	for (uint i=0;i<150 && _capture.active();++i) { updatePlayer(100); updateEnemies(100); }
	if (_capture.active()) return fail("Enemy recoil retained capture ownership");
	if (!prepare(1000) || !saveProgress(prefix)) return fail("Cannot write pre-capture restore fixture");
	_progress.health=100;
	if (!updateEnemies(100) || !_capture.active()) return fail("Lethal capture did not start");
	for (uint i=0;i<120;++i) { updatePlayer(100); updateEnemies(100); }
	if (_progress.health || _capture.phase!=9 || _motionIndex!=334 || _capture.playerFrame!=62 || !_capture.playerHeld ||
	    _capture.enemyActive || !capture("capture-live-front-death.png")) return fail("Lethal capture did not hold its paired death pose");
	if(!updateGameOver(100) || !_gameOver.active)return fail("Paired capture death did not reach the death presentation");
	_gameOver.milliseconds=3000;if(!capture("capture-you-are-dead.png"))return false;
	const Math::Vector3d dead=_playerPosition; _keys[0]=true; updatePlayer(100); _keys[0]=false;
	if ((_playerPosition-dead).length()>0.001f || !loadProgress(prefix) || _gameOver.active || _capture.active() || _progress.health!=1000)
		return fail("Death input hold or pre-capture disk restoration failed");
	for (uint i=0;i<2;++i) _system->getSavefileManager()->removeSavefile(Common::String(prefix)+(i ? "-b.sav" : "-a.sav"));
	_enemies=scene; _progress=progress; _campaignRandom=random; _playerDamage=damage; _capture=captureState;
	_playerPosition=position; _playerYaw=yaw; _motionIndex=motion; _motionFrame=frame;
	_automaticCamera=automatic; _notice=notice; _noticeUntil=noticeUntil;
	if (!loadBackground(cut) || !updatePose()) return false; _animate=animate;
	debug("HD live front capture: PASS: installed MSL swipe acceptance, owner/invulnerability/miss/wall refusal, independent paired clocks, queued percentage+200 bites, modal/focus/pause freeze, key-driven escape and movement during recoil, paired death hold, save refusal and pre-capture disk restore; controlled fixture restored");
	return true;
}
} // namespace HD
} // namespace Reevengi
