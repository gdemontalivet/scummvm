/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "common/debug.h"
#include "common/system.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "engines/reevengi/hd/render.h"
#include "image/png.h"
#include "engines/reevengi/hd/motionframeevent.h"
#include "engines/reevengi/hd/cabinplayercontrol.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::applyEnemyHandContact(const EnemyActor &before, const EnemyActor &after, CampaignRandom &random) {
	if ((_capture.active() && _capture.playerHeld) || after.controller!=15 || !(after.actionSignals&1) || after.requestedParameter>5 ||
	    !before.handsValid || !after.handsValid || !_progress.health || _playerDamage.reaction>=0 || _playerDamage.invulnerability>0) return false;
	const uint side=after.requestedParameter&1;
	const Math::Vector3d current=after.hands[side], previous=before.hands[side];
	const int direction=zombieHandContact(current,previous,_playerPosition,_playerYaw);
	if (direction<0 || _playerBonePose.size()!=_bones.size()) return false;
	Math::Vector3d torso; bool root=false;
	for (uint b=0;b<_bones.size();++b) if (_bones[b].animationId==0) { _playerBonePose[b].transform(&torso,true); root=true; break; }
	if (!root) return false;
	const float s=sinf(_playerYaw), c=cosf(_playerYaw);
	torso=_playerPosition+Math::Vector3d(torso.x()*c+torso.z()*s,torso.y(),torso.z()*c-torso.x()*s);
	// Source 0x474b40 checks the player root-to-current-hand segment
	// before the two endpoint spheres. Native SBC masks remain provisional.
	if (!roomSegmentClear(_collisionMesh,torso,current+Math::Vector3d(0,1,0))) return false;
	ProgressState progress=_progress; PlayerDamageState damage=_playerDamage; CampaignRandom rng=random;
	if (!applyZombieHandHit(progress,damage,direction,rng)) return false;
	const uint motion=damageMotion(damage.reaction);
	if (motion>=_motions.size() || !_motions[motion].frames) return false;
	Common::Array<Math::Vector3d> pose; Common::Array<Math::Matrix4> bones;
	if (!posePlayer(_playerMesh,_bones,&_motions[motion],0,pose,_status,false,&bones)) return false;
	const uint pain=playerPainCue(rng);
	cancelShelfPush();
	_progress=progress; _playerDamage=damage; random=rng;
	_knife=KnifeState(); _knifeInput=KnifeInput(); _knifePose.clear();
	_handgun=HandgunState(); _handgunPose.clear(); _handgunReload=false;
	_motionIndex=motion; _motionFrame=0; _pose=pose; _playerBonePose=bones; _animate=true; _paused=false;
	_sound->playerCombatCue(pain);
	if(after.model<_enemies.models.size() && crimsonZombieModel(_enemies.models[after.model].name))
		for(uint i=0;i<_enemies.actors.size();++i)if(_enemies.actors[i].persistentId==after.persistentId){_sound->zombieAttackCue(i,0xaf,(after.position-_playerPosition).length());break;}
	_notice=Common::String::format("Health: %u / %u",_progress.health,_progress.maxHealth); _noticeUntil=_system->getMillis()+3000;
	debug("HD hand contact: source actor %u hand %u, reaction %u clip %u, health %u/%u",after.source,side ? 14 : 9,direction,motion,_progress.health,_progress.maxHealth);
	return true;
}

bool ProbeEngine::updatePlayerDamage(uint32 elapsed) {
	if (!elapsed) return false;
	PlayerDamageState next=_playerDamage;
	if (!_progress.health && next.reaction<0) { next.reaction=6; next.frame=0; next.invulnerability=18000; }
	if (next.reaction<0) return false;
	const bool side=sideDamageReaction(uint(next.reaction));
 const uint priorMotion=damageMotion(next.reaction);
	if (next.reaction==6 && priorMotion<_motions.size() && next.frame>=_motions[priorMotion].frames-1) return false;
	bool input=false; for (bool key:_keys) input|=key;
	Math::Vector3d local;
	if (!advanceDamageReaction(next,_motions,elapsed,input,local)) return false;
	Math::Vector3d position=_playerPosition;
	const float s=sinf(_playerYaw), c=cosf(_playerYaw);
	moveInRoom(_collisionMesh,position,Math::Vector3d(local.x()*c+local.z()*s,local.y(),local.z()*c-local.x()*s));
	const uint motion=next.reaction<0 ? 0 : priorMotion; const float frame=next.reaction<0 ? 0 : next.frame;
	Common::Array<Math::Vector3d> pose; Common::Array<Math::Matrix4> bones;
	if (!posePlayer(_playerMesh,_bones,&_motions[motion],frame,pose,_status,false,&bones)) return false;
 // Original487770(1) is a frame-crossing query, not an MSL flag.
 // Side pain is requested at that edge rather than at packet receipt.
 if(side){
  MotionFrameEventState edge;edge.previousInteger1C=uint32(_playerDamage.frame);edge.currentFrame18=next.frame;edge.frameCount14=_motions[priorMotion].frames;edge.flags4C=0x10;bool crossed=false;
  if(!crossedMotionFrame(edge,1,crossed))return false;
  CabinPlayerScriptFields fields;fields.motionSource15EC=_nativePlayer.motionSource15EC;fields.motionSource15F0=_nativePlayer.motionSource15F0;fields.motionSource15F4=_nativePlayer.motionSource15F4;
  if(crossed){cabinPlayerMotionSource4FBBD0(fields,2);if(!_sound || !_sound->playerCombatCue(playerPainCue(_campaignRandom)))return false;}
  if(next.reaction<0){
   cabinPlayerMotionSource4FBBD0(fields,0);_nativePlayer.life.query|=0xc;
   _nativePlayer.ingress.latch=0;_nativePlayer.ingress.invulnerability=0;_nativePlayer.ingress.primary=1;_nativePlayer.ingress.action=_nativePlayer.ingress.phase=0;_nativePlayer.ingress.parameter=1;
  }
  _nativePlayer.motionSource15EC=fields.motionSource15EC;_nativePlayer.motionSource15F0=fields.motionSource15F0;_nativePlayer.motionSource15F4=fields.motionSource15F4;
 }
	if(next.reaction==6 && _playerDamage.frame==0)_sound->playerCombatCue(0);
	_playerDamage=next; _playerPosition=position; _motionIndex=motion; _motionFrame=frame; _pose=pose; _playerBonePose=bones;
	return true;
}

bool ProbeEngine::verifyEnemyContact() {
	if (_enemies.models.size()!=1 || _enemies.actors.size()!=1 || _roomRoutes.points.size()<10) return false;
	const EnemyScene scene=_enemies; const ProgressState progress=_progress; const PlayerDamageState damage=_playerDamage;
	const CampaignRandom random=_campaignRandom; const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw;
	const uint cut=_cameraIndex, motion=_motionIndex; const float frame=_motionFrame;
	const bool automatic=_automaticCamera, running=_running; bool keys[6]; memcpy(keys,_keys,sizeof(keys));
	const Common::String notice=_notice; const uint32 noticeUntil=_noticeUntil;
	const auto capture=[&](const char *name)->bool {
		const int view=selectCamera(_cameraRegions,_playerPosition,_cameraIndex);
		if (!loadBackground(view)) return false;
		Graphics::Surface screen; screen.copyFrom(_background); Common::Array<float> depth=_roomDepth;
		const RoomProjection camera(_cameras[view], kSceneWidth, kSceneHeight); ActorFlash light;
		drawEnemies(screen,camera,depth,light);
		drawPlayer(screen,_playerMesh,camera,_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose,&light);
		bool ok=true;
		if (ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			ok=out && Image::writePNG(*out,screen);
		}
		screen.free(); return ok;
	};
	_automaticCamera=false; memset(_keys,0,sizeof(_keys)); _running=false;
	EnemyActor before=scene.actors[0]; before.position=_roomRoutes.points[9].position; before.yaw=0;
	before.controller=15; before.requestedParameter=2; before.motion=120; before.frame=11;
	before.actionInitialized=true; before.mirrored=false; before.waking=false; before.frozen=false;
	if (!poseEnemy(scene.models[0],before,_status) || !before.handsValid) return false;
	EnemyActor after=before; CampaignRandom preview; Math::Vector3d delta;
	if (!advanceCrimsonGrab(after,scene.models[0],100,preview,delta)) return false;
	moveInRoom(_collisionMesh,after.position,delta);
	if (!poseEnemy(scene.models[0],after,_status)) return false;
	Math::Vector3d target(after.hands[0].x(),0,after.hands[0].z());
	moveInRoom(_collisionMesh,target,Math::Vector3d());
	if (zombieHandContact(after.hands[0],before.hands[0],target,0)<0) { _status="Original hand cannot reach a safe player floor position"; return false; }
	const auto prepare=[&](uint health)->bool {
		_enemies=scene; _enemies.actors[0]=before; _progress.health=health; _playerDamage=PlayerDamageState(); _campaignRandom=CampaignRandom();
		_playerPosition=target; _playerYaw=0; _motionIndex=0; _motionFrame=0;
		return updatePose();
	};
	const uint painBefore=_sound->playerCombatSoundsPlayed();
	if (!prepare(1400) || !updateEnemies(100) || _progress.health!=1200 || _playerDamage.reaction<0 || _playerDamage.reaction>5 ||
	    _motionIndex!=damageMotion(_playerDamage.reaction)) { _status="Live original hand contact did not damage Chris and start a reaction"; return false; }
	if(_sound->playerCombatSoundsPlayed()!=painBefore+1){_status="Accepted hand contact did not play Chris pain once";return false;}
	preview.next(); preview.next(); preview.next();
	if (memcmp(&_campaignRandom,&preview,sizeof(preview))) { _status="Hand damage consumed the wrong source random words"; return false; }
	const PlayerDamageState paused=_playerDamage; const Math::Vector3d pausedPosition=_playerPosition; const CampaignRandom pausedRandom=_campaignRandom;
	_inventoryOpen=true; const bool menu=updatePlayer(100) || updateEnemies(100); _inventoryOpen=false;
	_focusPaused=true; const bool focus=updatePlayer(100) || updateEnemies(100); _focusPaused=false;
	if (menu || focus || _playerDamage.frame!=paused.frame || _playerDamage.invulnerability!=paused.invulnerability ||
	    (_playerPosition-pausedPosition).length()>0.00001f || memcmp(&_campaignRandom,&pausedRandom,sizeof(pausedRandom))) {
		_status="Damage reaction/timer/RNG advances through pause"; return false;
	}
	for (uint i=0;i<3;++i) updateEnemies(100);
	if (_progress.health!=1200 || !updatePlayer(100) || !capture("r214-player-hand-hit.png")) { _status="A held contact repeated damage or lost the player reaction"; return false; }
	for (uint i=0;i<100 && _playerDamage.reaction>=0;++i) updatePlayer(100);
	if (_playerDamage.reaction>=0 || _playerDamage.invulnerability!=0 || _progress.health!=1200 || _motionIndex!=0) {
		_status="Original hit reaction cannot recover to idle"; return false;
	}
	// Keep the same animation endpoints, but insert a blocker across the
	// player-root/hand segment: the real scene gate must reject the contact.
	const SceneMesh collision=_collisionMesh;
	if (!prepare(1400)) return false;
	Math::Vector3d torso; for (uint b=0;b<_bones.size();++b) if (_bones[b].animationId==0) { _playerBonePose[b].transform(&torso,true); break; }
	torso+=_playerPosition;
	const Math::Vector3d hand=after.hands[0]+Math::Vector3d(0,1,0), middle=(torso+hand)*0.5f;
	Math::Vector3d axis=hand-torso; axis.normalize();
	Math::Vector3d u=Math::Vector3d::crossProduct(axis,Math::Vector3d(0,1,0));
	if (u.length()<0.01f) u=Math::Vector3d(1,0,0); u.normalize();
	const Math::Vector3d v=Math::Vector3d::crossProduct(axis,u);
	const uint first=_collisionMesh.vertices.size();
	_collisionMesh.vertices.push_back(middle+u*200+v*200); _collisionMesh.vertices.push_back(middle-u*200+v*200); _collisionMesh.vertices.push_back(middle-v*200);
	SceneTriangle wall; wall.vertex[0]=first; wall.vertex[1]=first+1; wall.vertex[2]=first+2; _collisionMesh.triangles.push_back(wall);
	CampaignRandom blockedRandom=_campaignRandom;
	const bool blocked=applyEnemyHandContact(before,after,_campaignRandom); _collisionMesh=collision;
	if (blocked || _progress.health!=1400 || memcmp(&_campaignRandom,&blockedRandom,sizeof(blockedRandom))) { _status="Hand damage passed through a wall"; return false; }
	if (!prepare(1400)) return false;
	_playerDamage.invulnerability=10;
	if (applyEnemyHandContact(before,after,_campaignRandom) || _progress.health!=1400) { _status="Hand damage ignored invulnerability"; return false; }
	// Save a wounded state and load it while alive and after the death clip.
	_progress.health=1200; _playerDamage=PlayerDamageState(); ProgressState saved;
	if (!writeProgress(_progress,"openre-hd-health-verify",saved)) return false;
	_progress.health=1400;
	if (!loadProgress("openre-hd-health-verify") || _progress.health!=1200 || _playerDamage.reaction>=0) { _status="Wounded health was lost on disk reload"; return false; }
	if (!prepare(200) || !updateEnemies(100) || _progress.health || _playerDamage.reaction!=6 || _motionIndex!=36) { _status="Lethal hand contact did not enter the original death clip"; return false; }
	_keys[0]=true;
	for (uint i=0;i<100 && _playerDamage.frame<_motions[36].frames-1;++i) updatePlayer(100);
	const Math::Vector3d deadPosition=_playerPosition;
	if (_playerDamage.frame!=_motions[36].frames-1 || updatePlayer(100) || (_playerPosition-deadPosition).length()>0.00001f ||
	    !capture("r214-player-hand-death.png") || !loadProgress("openre-hd-health-verify") || _progress.health!=1200 || _playerDamage.reaction>=0) {
		_status="Death clip/input hold or wounded reload failed"; return false;
	}
	Common::SaveFileManager &manager=*_system->getSavefileManager();
	manager.clearError(); manager.removeSavefile("openre-hd-health-verify-a.sav"); manager.clearError(); manager.removeSavefile("openre-hd-health-verify-b.sav");
	_enemies=scene; _progress=progress; _playerDamage=damage; _campaignRandom=random; _playerPosition=position; _playerYaw=yaw;
	_motionIndex=motion; _motionFrame=frame; _automaticCamera=automatic; _running=running; memcpy(_keys,keys,sizeof(keys));
	_notice=notice; _noticeUntil=noticeUntil;
	if (!loadBackground(cut) || !updatePose()) return false;
	debug("HD hand damage: PASS: original animated hand/capsule, 200 damage, source reaction/root, pause, repeated-hit/wall/invulnerability refusal, lethal clip 36, v8 wounded reload and prior scene restored");
	return true;
}
} // namespace HD
} // namespace Reevengi
