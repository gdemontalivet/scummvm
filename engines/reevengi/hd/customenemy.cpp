/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/system.h"
#include "image/png.h"

namespace Reevengi {
namespace HD {
static EnemyActor officeCorpse() {
	EnemyActor actor;
	actor.position = Math::Vector3d(25,0,277);
	actor.yaw = float(M_PI); actor.motion = 10; actor.walkMotion = 5;
	actor.frozen = true; actor.scale = 1.05f; actor.controller = 7;
	return actor;
}

bool ProbeEngine::prepareCustomEnemies(const CustomRoom &room, EnemyScene &scene) {
	EnemyScene parsed;
	if (room.id != 2) { scene = parsed; return true; }
	Common::File file; ArcIndex archive; EnemyModel model;
	EnemySpawn source; source.type = 0; source.setting = 15; source.flags = 0x2000;
	ZombiePresentation presentation;
	if (!zombiePresentation(20,source,presentation) ||
	    !file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/"+presentation.archive+".arc"))) ||
	    !archive.load(file,_status) || !loadEnemyModel(file,archive,presentation.model,model,_status,&presentation.groups)) return false;
	EnemyActor actor = officeCorpse();
	if (model.motions.size() <= 118 || !model.motions[5].frames || !model.motions[111].frames ||
	    !model.motions[118].frames || !poseEnemy(model,actor,_status)) return false;
	Math::Vector3d safe = actor.position;
	moveInRoom(room.collision,safe,Math::Vector3d(),18);
	if ((safe-actor.position).length() > 0.1f) { _status = "Office zombie starts inside furniture"; return false; }
	parsed.models.push_back(model); parsed.actors.push_back(actor); scene = parsed;
	return true;
}

bool ProbeEngine::resetCustomEnemy() {
	_customZombieAwake = false; _customZombieWaypoint = 0;
	_customZombieVoiceMs = 0; _customZombieVoiceVariant = 0;
	if (_sound) _sound->stopCustomZombieVoice();
	if (_customData.id != 2 || _enemies.models.size() != 1 || _enemies.actors.size() != 1) return true;
	EnemyActor actor = officeCorpse();
	if (!poseEnemy(_enemies.models[0],actor,_status)) return false;
	_enemies.actors[0] = actor; return true;
}

bool ProbeEngine::updateCustomEnemy(uint32 elapsed) {
	if (_customData.id != 2 || _enemies.actors.size() != 1 || _enemies.models.size() != 1 || !elapsed || _paused) return false;
	EnemyActor &actor = _enemies.actors[0]; const EnemyModel &model = _enemies.models[0];
	if (!_customZombieAwake) {
		// Approach the desk from the entry lane, before the foreground camera cut.
		if (_playerPosition.x() >= -25 || _playerPosition.z() > 238) return false;
		EnemyActor next = actor;
		if (!startZombieWake(next,model.motions) || !poseEnemy(model,next,_status)) return false;
		actor = next; _customZombieAwake = true;
		if (_sound) _sound->customZombieVoice(_customZombieVoiceVariant++,(actor.position-_playerPosition).length());
		_customZombieVoiceMs = 6500;
		_notice = "Something stirs behind the desk."; _noticeUntil = _system->getMillis()+3000;
		debug("HD office zombie: wake behind desk, original get-up clip 118");
	}
	// Authored encounter timing, advanced only by unpaused gameplay. Camera
	// cuts retain this clock and the dedicated voice; no overlapping moans.
	const uint tick = MIN<uint32>(elapsed,100);
	if (_customZombieVoiceMs > tick) _customZombieVoiceMs -= tick;
	else if (_sound && _sound->customZombieVoice(_customZombieVoiceVariant,(actor.position-_playerPosition).length())) {
		++_customZombieVoiceVariant;
		_customZombieVoiceMs = 6500+(_customZombieVoiceVariant%3)*1000;
	} else _customZombieVoiceMs = 1000;
	EnemyActor next = actor;
	if (actor.waking) {
		// Anchored get-up: the authored office encounter keeps the root behind
		// the desk while using the source skeletal animation. Retail wake/root
		// behavior remains in the campaign controller.
		if (!advanceEnemyPresentation(next,model.motions,elapsed) || !poseEnemy(model,next,_status)) return false;
		actor = next; return true;
	}
	const Math::Vector3d route[] = {Math::Vector3d(-55,0,277),Math::Vector3d(-85,0,240)};
	Math::Vector3d target = _playerPosition;
	if (_customZombieWaypoint < ARRAYSIZE(route)) {
		target = route[_customZombieWaypoint];
		if ((target-actor.position).length() < 6) {
			++_customZombieWaypoint;
			target = _customZombieWaypoint < ARRAYSIZE(route) ? route[_customZombieWaypoint] : _playerPosition;
		}
	}
	const Math::Vector3d relative = target-actor.position;
	const float distance = relative.length();
	const bool nearPlayer = _customZombieWaypoint >= ARRAYSIZE(route) && distance <= 65;
	const Math::Vector3d eye(0,50,0);
	if (nearPlayer || distance < 0.01f || !roomSegmentClear(_collisionMesh,actor.position+eye,target+eye)) {
		if (next.motion != 111) { next.motion = 111; next.frame = 0; }
		advanceEnemyPresentation(next,model.motions,elapsed);
	} else {
		float angle = atan2f(relative.x(),relative.z())-actor.yaw;
		angle = fmodf(angle+float(M_PI),float(2*M_PI)); if (angle < 0) angle += float(2*M_PI); angle -= float(M_PI);
		const float seconds = MIN<uint32>(elapsed,100)*0.001f;
		next.yaw += CLIP(angle,-1.8f*seconds,1.8f*seconds);
		if (next.motion != next.walkMotion) { next.motion = next.walkMotion; next.frame = 0; }
		Math::Vector3d local; float frame;
		if (!loopedRootTranslation(model.motions[next.walkMotion],next.frame,seconds*30,local,frame)) return false;
		next.frame = frame;
		const float stride = MIN(distance,sqrtf(local.x()*local.x()+local.z()*local.z())*next.scale);
		// Use the original slow gait's stride, but steer along the safe authored
		// lane around the desk and wastebasket, through the same room collision.
		moveInRoom(_collisionMesh,next.position,relative*(stride/distance),18);
	}
	if (!poseEnemy(model,next,_status)) return false;
	actor = next; return true;
}

bool ProbeEngine::verifyCustomEnemy() {
	if (_enemies.actors.size() != 1 || _enemies.models.size() != 1 || !_enemies.actors[0].frozen || _enemies.actors[0].motion != 10) {
		_status = "Office dormant zombie is absent"; return false;
	}
	const Math::Vector3d player = _playerPosition; const float yaw = _playerYaw; const uint camera = _cameraIndex;
	const CampaignFlags campaign = _progress.campaign;
	const Common::String notice = _notice; const uint32 noticeUntil = _noticeUntil;
	const uint sleepingVoices = _sound ? _sound->customZombieVoicesPlayed() : 0;
	if (updateEnemies(100) || _customZombieAwake) { _status = "Office zombie wakes before the desk approach"; return false; }
	if (_sound && _sound->customZombieVoicesPlayed() != sleepingVoices) { _status = "Dormant office zombie produces a voice"; return false; }
	_playerPosition = Math::Vector3d(-100,0,230);
	if (!updateEnemies(100) || !_customZombieAwake || !_enemies.actors[0].waking) { _status = "Office approach did not wake the zombie"; return false; }
	if (_sound && (_sound->customZombieVoicesPlayed() != sleepingVoices+1 || !_sound->customZombieVoiceActive())) {
		_status = "Office wake did not start its original zombie groan"; return false;
	}
	const float pausedFrame = _enemies.actors[0].frame;
	const uint32 pausedVoiceClock = _customZombieVoiceMs;
	_inventoryOpen = true; const bool inventoryTick = updateEnemies(100); _inventoryOpen = false;
	_focusPaused = true; const bool focusTick = updateEnemies(100); _focusPaused = false;
	_doorTransition.start(); const bool doorTick = updateEnemies(100); _doorTransition.cancel();
	if (inventoryTick || focusTick || doorTick || _enemies.actors[0].frame != pausedFrame ||
	    _customZombieVoiceMs != pausedVoiceClock || (_sound && _sound->customZombieVoicesPlayed() != sleepingVoices+1)) {
		_status = "Office zombie animation or vocalization clock advances while paused"; return false;
	}
	const auto capture = [&](const char *name, uint cut) -> uint {
		loadBackground(cut); Graphics::Surface screen; screen.copyFrom(_background);
		Common::Array<float> depth = _roomDepth; ActorFlash light; light.baseColor = _customData.ambient;
		drawEnemies(screen,RoomProjection(_cameras[cut],kSceneWidth,kSceneHeight),depth,light);
		uint pixels = 0;
		for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)
			if (memcmp(screen.getBasePtr(x,y),_background.getBasePtr(x,y),4)) ++pixels;
		if (!ConfMan.get("hd_custom_capture").empty()) {
			Common::DumpFile out;
			if (out.open(ConfMan.getPath("hd_custom_capture").getParent().join(name))) Image::writePNG(out,screen);
		}
		screen.free(); return pixels;
	};
	for (uint i = 0; i < 7; ++i) updateEnemies(100);
	const uint rising = capture("chateau-office-zombie-rising.png",0);
	const float cutFrame = _enemies.actors[0].frame;
	const uint32 cutVoiceClock = _customZombieVoiceMs;
	const uint cutVoices = _sound ? _sound->customZombieVoicesPlayed() : 0;
	loadBackground(1); loadBackground(0);
	if (_enemies.actors[0].frame != cutFrame || !_enemies.actors[0].waking || _customZombieVoiceMs != cutVoiceClock ||
	    (_sound && _sound->customZombieVoicesPlayed() != cutVoices)) { _status = "Office camera cut restarted the get-up or voice"; return false; }
	for (uint i = 0; i < 30 && _enemies.actors[0].waking; ++i) updateEnemies(100);
	const uint standing = capture("chateau-office-zombie-awake.png",0);
	if (_enemies.actors[0].waking || standing < 100 || rising < 50) { _status = "Office zombie does not visibly rise behind the desk"; return false; }
	Graphics::Surface unoccluded; unoccluded.copyFrom(_background);
	Common::Array<float> clearDepth; clearDepth.resize(kScenePixels); for (uint i = 0; i < clearDepth.size(); ++i) clearDepth[i] = 1;
	drawEnemies(unoccluded,RoomProjection(_cameras[0],kSceneWidth,kSceneHeight),clearDepth,ActorFlash());
	uint fullBody = 0;
	for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)
		if (memcmp(unoccluded.getBasePtr(x,y),_background.getBasePtr(x,y),4)) ++fullBody;
	unoccluded.free();
	if (standing*10 >= fullBody*7) { _status = "Office desk does not hide the zombie's lower body"; return false; }
	const Math::Vector3d start = _enemies.actors[0].position;
	_playerPosition = Math::Vector3d(-100,0,150);
	for (uint i = 0; i < 400; ++i) updateEnemies(100);
	const EnemyActor &actor = _enemies.actors[0];
	const float traveled = (actor.position-start).length(), remaining = (actor.position-_playerPosition).length();
	const uint approaching = capture("chateau-office-zombie-approach.png",1);
	if (_customZombieWaypoint < 2 || traveled < 110 || remaining > 75 || remaining < 45 || approaching < 500 ||
	    memcmp(&campaign,&_progress.campaign,sizeof(campaign))) {
		debug("HD office zombie: failed route waypoint %u, distance %.1f, remaining %.1f, visible %u",_customZombieWaypoint,traveled,remaining,approaching);
		_status = "Office zombie cannot come around the desk without clipping furniture"; return false;
	}
	if (_sound) {
		// Replay runs faster than the audio device. Retire the first one-shot
		// before advancing the remaining authored cooldown to its next moan.
		_sound->stopCustomZombieVoice();
		const uint before = _sound->customZombieVoicesPlayed();
		const uint ticks = (_customZombieVoiceMs+99)/100;
		for (uint i = 0; i < ticks; ++i) updateEnemies(100);
		if (_sound->customZombieVoicesPlayed() != before+1 || !_sound->customZombieVoiceActive() ||
		    _sound->customZombieVoice(0,50) || _sound->customZombieVoicesPlayed() != before+1) {
			_status = "Office moan cooldown failed or allows overlapping vocalizations"; return false;
		}
	}
	if (!resetCustomEnemy()) return false;
	if (_customZombieVoiceMs || _customZombieVoiceVariant || (_sound && _sound->customZombieVoiceActive())) {
		_status = "Reset did not stop the zombie voice and clear its timer"; return false;
	}
	const uint dormant = capture("chateau-office-zombie-dormant.png",0);
	if (dormant*2 >= standing) { _status = "Office corpse is not concealed behind the desk before waking"; return false; }
	debug("HD office zombie: PASS: hidden corpse %u pixels, get-up %u, standing %u/%u through desk depth, safe route %.1f cm, stops %.1f cm from Chris; camera continuity, pause and reset retained",dormant,rising,standing,fullBody,traveled,remaining);
	debug("HD office zombie audio: PASS: original em10 vocal clips, silent before wake, one wake groan, periodic non-overlapping moans, camera continuity, menu/focus/door clock pause and reset stop");
	_playerPosition = player; _playerYaw = yaw; loadBackground(camera);
	_notice = notice; _noticeUntil = noticeUntil;
	return resetCustomEnemy();
}
} // namespace HD
} // namespace Reevengi
