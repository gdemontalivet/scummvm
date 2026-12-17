/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::verifyEnemyIdle() {
	if (_stage!=2 || _room!=0x14 || _enemies.actors.size()!=1 || _enemies.actors[0].source!=9 ||
	    _enemies.actors[0].controller!=0 || _enemies.actors[0].idleInitialized) {
		_status="Idle replay did not start from the saved original standing spawn"; return false;
	}
	const EnemyScene enemies=_enemies; const CampaignRandom random=_campaignRandom;
	const Math::Vector3d player=_playerPosition; const float yaw=_playerYaw;
	const uint cut=_cameraIndex; const WidescreenPan pan=_cameraPan;
	const KnifeState knife=_knife; const bool focused=_focusPaused;
	_knife=KnifeState(); _focusPaused=false;
	const EnemyActor initial=_enemies.actors[0];
	float farthest=0;
	for (const RoutePoint &point:_roomRoutes.points) {
		const float distance=(point.position-initial.position).length();
		if (distance>farthest && !crimsonIdleDetects(initial.position,initial.yaw,point.position,initial.activationFlags)) {
			_playerPosition=point.position; farthest=distance;
		}
	}
	if (!farthest || !updateEnemies(100) || !_enemies.actors[0].idleInitialized || _enemies.actors[0].controller!=0 ||
	    _enemies.actors[0].motion!=111 || _enemies.actors[0].frame<=0) {
		_status="Original standing idle failed entry or detected Chris outside its source bounds"; return false;
	}
	const EnemyActor idle=_enemies.actors[0]; const CampaignRandom pausedRandom=_campaignRandom;
	_inventoryOpen=true; const bool menu=updateEnemies(100); _inventoryOpen=false;
	_focusPaused=true; const bool focus=updateEnemies(100); _focusPaused=false;
	if (menu || focus || _enemies.actors[0].frame!=idle.frame || _enemies.actors[0].activationFlags!=idle.activationFlags ||
	    memcmp(&_campaignRandom,&pausedRandom,sizeof(pausedRandom))) { _status="Idle activation or randomness advanced while paused"; return false; }
	const auto capture=[&](const char *name)->bool {
		uint best=0; Graphics::Surface selected; bool sampled[256]={};
		for (const CameraRegion &region:_cameraRegions) {
			if (!region.enabled || sampled[region.cut]) continue;
			sampled[region.cut]=true; if (!loadBackground(region.cut)) { selected.free(); return false; }
			Graphics::Surface screen; screen.copyFrom(_background); Common::Array<float> depth=_roomDepth;
			drawEnemies(screen,RoomProjection(_cameras[region.cut], kSceneWidth, kSceneHeight),depth,ActorFlash());
			uint pixels=0; for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)
				if (memcmp(screen.getBasePtr(x,y),_background.getBasePtr(x,y),4)) ++pixels;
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
	if (!capture("r214-reentry-idle.png")) return false;
	RouteState route; uint steps=0; bool detected=false;
	for (;steps<2500 && _enemies.actors[0].controller==0;++steps) {
		Math::Vector3d waypoint;
		if (!routeWaypoint(_roomRoutes,_collisionMesh,_playerPosition,initial.position,route,waypoint)) break;
		Math::Vector3d delta=waypoint-_playerPosition; const float distance=delta.length(); if (distance<0.01f) break;
		delta*=MIN(3.0f,distance)/distance;
		if (!moveInRoom(_collisionMesh,_playerPosition,delta)) break;
		detected=crimsonIdleDetects(initial.position,initial.yaw,_playerPosition,initial.activationFlags);
		if (!updateEnemies(33) || (_enemies.actors[0].controller==1)!=detected) {
			_status="Standing idle activation disagreed with the source volume during collision approach"; return false;
		}
	}
	if (!steps || !detected || _enemies.actors[0].controller!=1 || _enemies.actors[0].pursuitInitialized ||
	    !(_enemies.actors[0].activationFlags&0x80000000U) || (_enemies.actors[0].position-initial.position).length()>0.00001f) {
		_status=Common::String::format("Standing idle did not activate on a collision approach (%u steps, %.2f %.2f %.2f)",steps,_playerPosition.x(),_playerPosition.y(),_playerPosition.z()); return false;
	}
	if (!updateEnemies(100) || !_enemies.actors[0].pursuitInitialized || _enemies.actors[0].motion!=112 ||
	    (_enemies.actors[0].position-initial.position).length()<1 || !capture("r214-reentry-pursuit.png")) {
		_status="Standing spawn noticed Chris but did not enter the original walking controller"; return false;
	}
	const float moved=(_enemies.actors[0].position-initial.position).length();
	_enemies=enemies; _campaignRandom=random; _playerPosition=player; _playerYaw=yaw; _knife=knife; _focusPaused=focused;
	if (!loadBackground(cut)) return false; _cameraPan=pan;
	debug("HD enemy idle: PASS: saved source record 9, original idle entry/111, modal/focus/RNG pause, %u collision approach steps, source detection flag and pursuit/112 (%.2f units); scene/RNG restored",steps,moved);
	return true;
}
} // namespace HD
} // namespace Reevengi
