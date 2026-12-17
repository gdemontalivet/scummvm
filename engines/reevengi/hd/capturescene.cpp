/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "common/debug.h"
#include "common/system.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::beginFrontCapture(uint index,EnemyActor &candidate) {
	if (_capture.active() || index>=_enemies.actors.size() || !_progress.health || _playerDamage.reaction>=0 || candidate.controller!=11 ||
	    !(candidate.actionSignals&1) || candidate.combatPhase || candidate.model>=_enemies.models.size()) return false;
	const EnemyModel &model=_enemies.models[candidate.model];
	if (!ordinaryZombieProfile(_stage,_room,candidate.persistentId,model.name)) return false;
	if (!zombieCaptureEligible(0,_playerDamage.invulnerability,0,0,false,0,false)) return false;
	// 0x572080's inclusive front half-plane chooses rear profile0. This
	// controller implements the complementary original profile1 only.
	const Math::Vector3d bearing=candidate.position-_playerPosition;
	float direction=fmodf(atan2f(bearing.x(),bearing.z())-_playerYaw+float(M_PI),float(2*M_PI));
	if (direction<0) direction+=float(2*M_PI); direction-=float(M_PI);
	if (direction>=-float(M_PI/2) && direction<=float(M_PI/2)) return false;
	ZombieCaptureShape shape;
	if (!zombieCaptureShape(candidate.position,candidate.yaw,shape) || !zombieCaptureClear(shape,_collisionMesh) ||
	    !zombieCaptureContact(shape,_playerPosition,40,170)) return false;
	for (uint i=0;i<5;++i) if (330+i>=_motions.size() || 56+i>=model.motions.size() || !_motions[330+i].frames || !model.motions[56+i].frames) return false;
	FrontCaptureState next; next.actor=index; next.origin=candidate.position;
	const Math::Vector3d target=_playerPosition-candidate.position; next.yaw=atan2f(target.x(),target.z());
	Math::Vector3d anchor; float yaw;
	if (!zombieCaptureAnchor(next.origin,next.yaw,true,anchor,yaw)) return false;
	float floor;
	if (!floorHeight(_collisionMesh,anchor.x(),anchor.z(),anchor.y(),40,40,floor) || fabsf(floor-anchor.y())>5) return false;
	cancelShelfPush();
	candidate.yaw=next.yaw; candidate.controller=2;
	_capture=next; _knife=KnifeState(); _knifeInput=KnifeInput(); _knifePose.clear(); _handgun=HandgunState(); _handgunPose.clear(); _handgunReload=false;
	memset(_keys,0,sizeof(_keys)); _running=false;
	_notice="Break free: press movement or attack keys repeatedly."; _noticeUntil=_system->getMillis()+3000;
	debug("HD front capture: original profile1 accepted, actor %u; player330/enemy56 queued",candidate.persistentId);
	return true;
}
bool ProbeEngine::captureKey(Common::KeyCode key,bool pressed,bool repeat) {
	if (!_capture.active() || !_capture.playerHeld || _paused || _focusPaused || !_roomMode || _inventoryOpen || _boxOpen ||
	    _examineOpen || _filesOpen || _saveMenuMode!=kSaveMenuNone || !_dialogPages.empty()) return false;
	const bool action=key==Common::KEYCODE_w || key==Common::KEYCODE_s || key==Common::KEYCODE_a || key==Common::KEYCODE_d ||
		key==Common::KEYCODE_q || key==Common::KEYCODE_e || key==Common::KEYCODE_SPACE || key==Common::KEYCODE_UP || key==Common::KEYCODE_DOWN ||
		key==Common::KEYCODE_LEFT || key==Common::KEYCODE_RIGHT || key==Common::KEYCODE_LCTRL || key==Common::KEYCODE_RCTRL || key==Common::KEYCODE_r;
	if (action && pressed && !repeat && _progress.health) _capture.input=true;
	return action;
}
bool ProbeEngine::updateFrontCapture(uint32 elapsed) {
	if (!_capture.active() || _paused || _focusPaused || !_roomMode || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen ||
	    _saveMenuMode!=kSaveMenuNone || !_dialogPages.empty() || _doorTransition.active()) return false;
	if (_capture.actor<0 || uint(_capture.actor)>=_enemies.actors.size()) { _capture=FrontCaptureState(); return false; }
	EnemyActor &actor=_enemies.actors[_capture.actor]; const EnemyModel &model=_enemies.models[actor.model];
	if (_capture.enemyActive && actor.combatPhase) { _capture.enemyActive=false; _capture.linked=false; }
	FrontCaptureState next=_capture; CampaignRandom random=_campaignRandom; FrontCaptureStep step;
	if (!advanceFrontCapture(next,_motions,model.motions,_progress,elapsed,random,step)) return false;
	EnemyActor posed=actor;
	if (_capture.enemyActive && !actor.combatPhase) {
		posed.motion=next.enemyMotion; posed.frame=next.enemyFrame; posed.secondaryWeight=0; posed.mirrored=false;
		if (!poseEnemy(model,posed,_status)) return false;
		if (step.enemyEnded) {
			posed.pursuitInitialized=false; posed.actionInitialized=false; posed.ordinaryBlend=0; posed.ordinaryFast=false;
			if (step.enemyFell) { posed.combatPhase=2; posed.downTimer=step.downTime; posed.downOrientation=0; }
			else posed.controller=next.phase==9 ? 6 : 1;
		}
	}
	Math::Vector3d playerPosition=_playerPosition; float playerYaw=_playerYaw;
	if (next.linked && next.playerHeld && !zombieCaptureAnchor(next.origin,next.yaw,true,playerPosition,playerYaw)) return false;
	if (_capture.playerHeld) {
		const uint motion=next.playerHeld ? next.playerMotion : 0; const float frame=next.playerHeld ? next.playerFrame : 0;
		Common::Array<Math::Vector3d> pose; Common::Array<Math::Matrix4> bones;
		if (!posePlayer(_playerMesh,_bones,&_motions[motion],frame,pose,_status,false,&bones)) return false;
		_pose=pose; _playerBonePose=bones; _motionIndex=motion; _motionFrame=frame;
	}
	actor=posed; _playerPosition=playerPosition; _playerYaw=playerYaw; _capture=next; _campaignRandom=random; _animate=true;
	for(uint cue:step.playerSounds)_sound->playerCombatCue(cue);
	const float soundDistance=(actor.position-_playerPosition).length();
	for(uint cue:step.zombieSounds){if(cue==0x29)_sound->zombieAttackCue(next.actor,cue,soundDistance);else _sound->zombieCue(next.actor,cue,soundDistance,true);}
	if (step.playerReleased) { memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _playerDamage=PlayerDamageState(); }
	if (_automaticCamera) { const uint cut=selectCamera(_cameraRegions,_playerPosition,_cameraIndex); if (cut!=_cameraIndex) loadBackground(cut); }
	return true;
}
} // namespace HD
} // namespace Reevengi
