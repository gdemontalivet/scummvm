/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/residenceaqua.h"
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/roomcollision.h"
#include "engines/reevengi/hd/roomgeometry.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/file.h"
#include "common/fs.h"
#include <cmath>

namespace Reevengi {
namespace HD {

namespace {

bool isHexChar(char c) {
	return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
}

Common::String sanitizeMessageText(const Common::String &raw, bool choice) {
	Common::String out;
	for (uint i = 0; i < raw.size(); ++i) {
		if (raw[i] == '<') {
			uint end = i + 1;
			while (end < raw.size() && raw[end] != '>')
				++end;
			if (end >= raw.size())
				break;
			const Common::String tag(raw.c_str() + i + 1, raw.c_str() + end);
			bool keep = false;
			if (tag == "PAGE" || tag == "OC" || tag == "CNTR" || tag == "/CNTR" ||
			    tag.hasPrefix("CUT ") || tag.hasPrefix("F ")) {
				keep = true;
			} else if (tag.hasPrefix("COL ") && tag.size() == 12) {
				keep = true;
				for (uint c = 4; c < 12; ++c)
					if (!isHexChar(tag[c]))
						keep = false;
			}
			if (keep) {
				out += '<';
				out += tag;
				out += '>';
			}
			i = end;
		} else if (raw[i] != '\r') {
			out += raw[i];
		}
	}
	while (!out.empty() && (out.lastChar() == ' ' || out.lastChar() == '\n' || out.lastChar() == '\t'))
		out.deleteLastChar();
	if (choice)
		out += "<YN>";
	return out;
}

Math::Vector2d polygonCenter2D(const Common::Array<Math::Vector2d> &poly) {
	if (poly.empty())
		return Math::Vector2d();
	float sx = 0.0f, sz = 0.0f;
	for (uint i = 0; i < poly.size(); ++i) {
		sx += poly[i].getX();
		sz += poly[i].getY();
	}
	const float inv = 1.0f / float(poly.size());
	return Math::Vector2d(sx * inv, sz * inv);
}

float dist2DSq(const Math::Vector3d &p, float x, float z) {
	const float dx = p.x() - x;
	const float dz = p.z() - z;
	return dx * dx + dz * dz;
}

float wrapAnglePi(float a) {
	while (a > float(M_PI))
		a -= float(2.0 * M_PI);
	while (a < -float(M_PI))
		a += float(2.0 * M_PI);
	return a;
}

float turnTowardAngle(float current, float target, float maxDelta) {
	const float diff = wrapAnglePi(target - current);
	if (fabsf(diff) <= maxDelta)
		return target;
	return wrapAnglePi(current + (diff > 0.0f ? maxDelta : -maxDelta));
}

uint firstValidClip(const EnemyModel &model, uint preferred) {
	if (preferred < model.motions.size() && model.motions[preferred].frames > 0)
		return preferred;
	for (uint i = 0; i < model.motions.size(); ++i)
		if (model.motions[i].frames > 0)
			return i;
	return 0;
}

uint weaponDamageForZombie(uint weaponClass) {
	switch (weaponClass) {
	case 1: return 75;
	case 2: return 110;
	case 16: return 450;
	case 4:
	case 8: return 300;
	case 3: return 2500;
	default: return 160;
	}
}

uint weaponDamageForShark(uint weaponClass) {
	switch (weaponClass) {
	case 1: return 100;
	case 2: return 160;
	case 16: return 400;
	case 4:
	case 8: return 420;
	case 3: return 2500;
	default: return 250;
	}
}

} // namespace

ResidenceAquaOwner::ResidenceAquaOwner(ProbeEngine &e) : _e(e) {}

void ResidenceAquaOwner::resetState() {
	_room = 0;
	_drained = false;
	_failed = false;
	_actors.clear();
	_pendingPrompt = kPromptNone;

	_stallDoor = PropActor();
	_r407Aux4Bound = false;
	_r407Aux3Bound = false;
	_stallPhase = 0;
	_stallTimer = 0.0f;

	_shutterProp = PropActor();
	_firstAidPickup = RoomPickup();
	_aquaMapPickup = RoomPickup();
	_puzzleState = 0;
	_targetValve = 0;
	_emergencyActive = false;
	_emergencyStage = 0;
	_emergencyTicks = 0.0f;
	_alarmPulse = 0.0f;
	_valveMenuOpen = false;
	_valveCursor = 0;
	_savedCut = 0;

	for (uint i = 0; i < 3; ++i)
		_r412Props[i] = PropActor();
	_assaultShotgunPickup = RoomPickup();
	_galleryKeyPickup = RoomPickup();
	_r412Aux3Bound = false;
	_r412Aux6Bound = false;
	_pitDangerTicks = 0.0f;
	_pushBoxTicks = 0.0f;
	_electrocuteFlashTimer = 0.0f;
}

bool ResidenceAquaOwner::eligible(uint32 elapsed) const {
	const ProbeEngine &e = _e;
	return elapsed && !_failed && !e._customRoom && e._stage == 4 &&
		(_room == 0x07 || _room == 0x0e || _room == 0x10 || _room == 0x11 || _room == 0x12) &&
		e._room == _room && e._progress.health && !e._paused && !e._focusPaused &&
		!e._gameMenuOpen && !e._inventoryOpen && !e._examineOpen && !e._filesOpen &&
		!e._boxOpen && !e._mapOpen && e._saveMenuMode == ProbeEngine::kSaveMenuNone &&
		!e._doorTransition.active();
}

bool ResidenceAquaOwner::busy() const {
	if (_room == 0x07 && _stallPhase >= 2 && _stallPhase <= 4)
		return true;
	return _valveMenuOpen || _pendingPrompt != kPromptNone;
}

bool ResidenceAquaOwner::choicePending() const {
	return _pendingPrompt != kPromptNone &&
		_pendingPrompt != kPromptValveOpenMenu &&
		_pendingPrompt != kPromptR412RestoreCut;
}

const EnemyModel *ResidenceAquaOwner::modelForSlot(uint slot) const {
	if (slot == 0 && _zombieModelLoaded)
		return &_zombieModel;
	if (slot == 1 && _sharkModelLoaded)
		return &_sharkModel;
	if (slot == 2 && _neptuneModelLoaded)
		return &_neptuneModel;
	return nullptr;
}

bool ResidenceAquaOwner::ensureZombieModel() {
	if (_zombieModelLoaded)
		return true;
	Common::File f;
	ArcIndex arc;
	Common::Array<uint> groups;
	const uint rawGroups[] = {1, 10, 21, 23, 31, 33, 40, 41};
	for (uint i = 0; i < ARRAYSIZE(rawGroups); ++i)
		groups.push_back(rawGroups[i]);
	if (!f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em15.arc"))) ||
	    !arc.load(f, _e._status) ||
	    !loadEnemyModel(f, arc, "em15", _zombieModel, _e._status, &groups))
		return false;
	_zombieModelLoaded = true;
	return true;
}

bool ResidenceAquaOwner::ensureSharkModel() {
	if (_sharkModelLoaded)
		return true;
	Common::File f;
	ArcIndex arc;
	if (!f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em40.arc"))) ||
	    !arc.load(f, _e._status) ||
	    !loadEnemyModel(f, arc, "em40", _sharkModel, _e._status))
		return false;
	_sharkModelLoaded = true;
	return true;
}

bool ResidenceAquaOwner::ensureNeptuneModel() {
	if (_neptuneModelLoaded)
		return true;
	Common::File f;
	ArcIndex arc;
	if (!f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em41.arc"))) ||
	    !arc.load(f, _e._status) ||
	    !loadEnemyModel(f, arc, "em41", _neptuneModel, _e._status))
		return false;
	_neptuneModelLoaded = true;
	return true;
}

bool ResidenceAquaOwner::loadProp(PropActor &prop, const char *modelPath, const char *motionPath,
		const Math::Vector3d &pos, float yaw, const Common::Array<uint> *groups) {
	prop = PropActor();
	bool foundMod = false;
	for (uint i = 0; i < _e._archive.entries().size(); ++i) {
		if (_e._archive.entries()[i].type == 0x58a15856 && _e._archive.entries()[i].path == modelPath) {
			foundMod = true;
			break;
		}
	}
	if (!foundMod)
		return true;
	Common::String err;
	if (!loadSceneActorModel(_e._file, _e._archive, modelPath, prop.model, err, groups)) {
		_e._status = err;
		return false;
	}
	if (motionPath && *motionPath) {
		for (uint i = 0; i < _e._archive.entries().size(); ++i) {
			const ArcEntry &entry = _e._archive.entries()[i];
			if (entry.type == 0x76820d81 && entry.path == motionPath) {
				Common::Array<byte> bytes;
				if (!_e._archive.readEntry(_e._file, i, bytes, err) || !decodeMotions(bytes, prop.motions, err)) {
					_e._status = err;
					return false;
				}
				break;
			}
		}
	}
	prop.position = pos;
	prop.yaw = yaw;
	prop.loaded = true;
	prop.visible = true;
	return poseProp(prop);
}

bool ResidenceAquaOwner::poseProp(PropActor &prop) {
	if (!prop.loaded)
		return true;
	const MotionClip *clip = nullptr;
	float frame = 0.0f;
	if (prop.motion < prop.motions.size() && prop.motions[prop.motion].frames > 0) {
		clip = &prop.motions[prop.motion];
		frame = CLIP(prop.frame, 0.0f, float(clip->frames - 1));
	}
	Common::String err;
	if (!posePlayerWithNormals(prop.model.mesh, prop.model.bones, clip, frame, prop.pose, prop.normals, err)) {
		_e._status = err;
		return false;
	}
	return true;
}

bool ResidenceAquaOwner::poseOwnedEnemy(OwnedEnemy &oe) {
	const EnemyModel *m = modelForSlot(oe.modelSlot);
	if (!oe.present || !m)
		return false;
	oe.actor.motion = firstValidClip(*m, oe.actor.motion);
	const uint maxFrames = m->motions[oe.actor.motion].frames;
	if (maxFrames > 0)
		oe.actor.frame = CLIP(oe.actor.frame, 0.0f, float(maxFrames - 1));
	else
		oe.actor.frame = 0.0f;
	return poseEnemy(*m, oe.actor, _e._status);
}

bool ResidenceAquaOwner::showRoomMessage(uint id, bool choice) {
	const GameMessage *m = findMessageById(_e._roomMessages, id);
	if (!m)
		return false;
	const Common::String formatted = sanitizeMessageText(m->text, choice);
	if (formatted.empty())
		return false;
	return _e.showMessage(formatted, choice);
}

bool ResidenceAquaOwner::showCombinedRoomMessages(uint idFirst, uint idSecond) {
	const GameMessage *m0 = findMessageById(_e._roomMessages, idFirst);
	const GameMessage *m1 = findMessageById(_e._roomMessages, idSecond);
	if (!m0 && !m1)
		return false;
	Common::String combined;
	if (m0)
		combined = sanitizeMessageText(m0->text, false);
	if (m1) {
		const Common::String part2 = sanitizeMessageText(m1->text, false);
		if (!part2.empty()) {
			if (!combined.empty())
				combined += "<PAGE>";
			combined += part2;
		}
	}
	if (combined.empty())
		return false;
	return _e.showMessage(combined, false);
}

uint ResidenceAquaOwner::mapCamera(uint cut) const {
	if (_e._stage != 4)
		return cut;
	const bool drained = _drained || _e._progress.campaign.get(1, 320);
	if (_e._room == 0x11 && _room == 0x11) {
		if (drained || _puzzleState == 7) {
			if (cut <= 10)
				return cut + 25;
			if (cut >= 14 && cut <= 24)
				return (cut - 14) + 25;
			return cut;
		}
		if (_puzzleState >= 1 && _puzzleState <= 6) {
			if (cut <= 10)
				return cut + 14;
			if (cut >= 25 && cut <= 35)
				return (cut - 25) + 14;
			return cut;
		}
		if (cut >= 14 && cut <= 24)
			return cut - 14;
		if (cut >= 25 && cut <= 35)
			return cut - 25;
		return cut;
	}
	if (_e._room == 0x0e && _room == 0x0e) {
		if (drained && cut <= 10)
			return cut + 11;
		return cut;
	}
	return cut;
}

void ResidenceAquaOwner::remapRoomCameraRegions() {
	for (uint i = 0; i < _e._cameraRegions.size(); ++i)
		_e._cameraRegions[i].cut = mapCamera(_e._cameraRegions[i].cut);
	const uint mapped = mapCamera(_e._cameraIndex);
	if (mapped != _e._cameraIndex && mapped < _e._cameras.size())
		_e.loadBackground(mapped);
}

void ResidenceAquaOwner::restoreInspectCamera() {
	uint target = _savedCut;
	if (_e._automaticCamera)
		target = uint(selectCamera(_e._cameraRegions, _e._playerPosition, int(_savedCut)));
	target = mapCamera(target);
	if (target < _e._cameras.size() && target != _e._cameraIndex)
		_e.loadBackground(target);
}

void ResidenceAquaOwner::setTargetValveForVerify(uint valve) {
	_targetValve = valve % 3;
	if (_room == 0x11 && _e._events.size() >= 16) {
		for (uint i = 0; i < 3; ++i)
			_e._events[13 + i].enabled = (i == _targetValve);
	}
}

bool ResidenceAquaOwner::load(const ProgressState &p) {
	resetState();
	if (_e._stage != 4)
		return false;
	_room = _e._room;
	switch (_room) {
	case 0x07: return load407(p);
	case 0x0e: return load40e(p);
	case 0x10: return load410(p);
	case 0x11: return load411(p);
	case 0x12: return load412(p);
	default:
		_room = 0;
		return false;
	}
}

// ---------------------------------------------------------------------------
// 1. r407: Residence Bathroom (001 Key & Stall Zombie 575)
// ---------------------------------------------------------------------------
bool ResidenceAquaOwner::load407(const ProgressState &p) {
	if (_e._events.size() < 7 || _e._doors.empty() || !_e._roomCollision)
		return false;

	// Keep existing 001 Key (item 49, 3/366, AEV[6]) untouched!
	_e._events[1].enabled = p.campaign.get(3, 366);
	_e._doors[0].enabled = true;

	if (!loadProp(_stallDoor, "model\\ido\\ido126\\ido126", "motion\\ido\\ido126",
	              Math::Vector3d(-298.7f, 0.0f, -9.1f), 0.0f))
		return false;

	const bool burstDone = p.campaign.get(1, 177);
	if (_stallDoor.loaded && !_stallDoor.motions.empty() && _stallDoor.motions[0].frames > 0) {
		_stallDoor.motion = 0;
		_stallDoor.frame = burstDone ? float(_stallDoor.motions[0].frames - 1) : 0.0f;
		if (!poseProp(_stallDoor))
			return false;
	}

	if (!burstDone) {
		if (!bindRoomAuxiliaryCollision(_e._file, _e._archive, "room\\sbc\\st04\\r407\\r4074_no",
		                                4, 3, *_e._roomCollision, _e._status))
			return false;
		_r407Aux4Bound = true;
		rebuildRoomPlayerCollision(*_e._roomCollision, true, _e._collisionMesh);
	}

	const bool corridorConsumed = p.campaign.get(1, 184);
	const bool zombieDead = p.campaign.get(2, 575);
	if (!corridorConsumed && !zombieDead) {
		if (!ensureZombieModel())
			return false;
		OwnedEnemy z;
		z.present = true;
		z.kind = kActorZombie;
		z.modelSlot = 0;
		z.actor.persistentId = 575;
		z.actor.health = 450;
		z.actor.maxHealth = 450;
		z.actor.scale = 1.05f;
		if (!burstDone) {
			z.visible = false;
			z.targetable = false;
			z.actor.position = Math::Vector3d(-310.39f, 0.0f, 36.38f);
			z.actor.yaw = -3.7175f;
			z.actor.motion = firstValidClip(_zombieModel, 5);
			z.actor.frame = 0.0f;
			if (p.campaign.get(1, 176)) {
				_e._events[5].enabled = false;
				_stallPhase = 1;
				_stallTimer = 0.0f;
			} else {
				_e._events[5].enabled = true;
				_stallPhase = 0;
				_stallTimer = 100.0f;
			}
		} else {
			_e._events[5].enabled = false;
			z.visible = true;
			z.targetable = true;
			z.actor.position = Math::Vector3d(-147.41f, 0.0f, -149.35f);
			z.actor.yaw = -0.7854f;
			z.actor.motion = firstValidClip(_zombieModel, 5);
			z.actor.frame = 0.0f;
			_stallPhase = 5;
			_stallTimer = 0.0f;
		}
		if (!poseOwnedEnemy(z))
			return false;
		_actors.push_back(z);
	} else {
		_e._events[5].enabled = false;
		_stallPhase = 5;
	}
	return true;
}

bool ResidenceAquaOwner::update407(float units) {
	// Keep bathtub examination AEV[1] synced with 001 Key collection (3/366).
	if (_e._events.size() > 1)
		_e._events[1].enabled = _e._progress.campaign.get(3, 366);

	if (!_e._dialogPages.empty())
		return false;

	if (_actors.empty() || !_actors[0].present)
		return false;

	OwnedEnemy &z = _actors[0];
	const Math::Vector3d &pp = _e._playerPosition;

	if (_stallPhase == 0) {
		if (_e._events[5].enabled &&
		    (insideAutomaticEvent(_e._events[5], pp) || insidePolygon(_e._events[5].polygon, pp.x(), pp.z()))) {
			_e._progress.campaign.set(1, 176);
			_e._events[5].enabled = false;
			_stallPhase = 1;
			_stallTimer = 100.0f;
		}
		return false;
	}

	if (_stallPhase == 1) {
		if (_stallTimer > 0.0f) {
			_stallTimer = MAX(0.0f, _stallTimer - units);
			return false;
		}
		const bool inAev3 = _e._events.size() > 3 &&
			insidePolygon(_e._events[3].polygon, pp.x(), pp.z());
		if (_e._cameraIndex == 0 && !inAev3) {
			_e._progress.campaign.set(1, 177);
			if (_r407Aux4Bound && _e._roomCollision) {
				unbindRoomAuxiliaryCollision(4, *_e._roomCollision, _e._status);
				_r407Aux4Bound = false;
			}
			if (!_r407Aux3Bound && _e._roomCollision) {
				if (bindRoomAuxiliaryCollision(_e._file, _e._archive, "room\\sbc\\st04\\r407\\r4073_em",
				                               3, 1, *_e._roomCollision, _e._status))
					_r407Aux3Bound = true;
			}
			if (_e._roomCollision)
				rebuildRoomPlayerCollision(*_e._roomCollision, true, _e._collisionMesh);

			// Lock door during ~30-tick active stall door burst (Phases 2..4).
			_e._doors[0].enabled = false;
			memset(_e._keys, 0, sizeof(_e._keys));
			z.visible = true;
			z.targetable = true;
			z.actor.position = Math::Vector3d(-310.39f, 0.0f, 36.38f);
			z.actor.yaw = -3.7175f;
			z.actor.motion = firstValidClip(_zombieModel, 5);
			z.actor.frame = 0.0f;
			_stallPhase = 2;
			_stallTimer = 0.0f;
			if (_e._sound)
				_e._sound->cabinEncounterSound(1, 0x14, _e._status);
			poseOwnedEnemy(z);
			return true;
		}
		return false;
	}

	// Active stall door burst: Phases 2..4 (~30 ticks total), busy() == true.
	if (_stallPhase >= 2 && _stallPhase <= 4) {
		_stallTimer += units;
		const float t = CLIP(_stallTimer / 30.0f, 0.0f, 1.0f);
		if (_stallDoor.loaded && !_stallDoor.motions.empty() && _stallDoor.motions[0].frames > 0) {
			const float maxDoorFrame = float(_stallDoor.motions[0].frames - 1);
			_stallDoor.frame = MIN(maxDoorFrame, t * 1.5f * maxDoorFrame);
			poseProp(_stallDoor);
		}
		const Math::Vector3d startPos(-310.39f, 0.0f, 36.38f);
		const Math::Vector3d endPos(-220.0f, 0.0f, -40.0f);
		z.actor.position = startPos + (endPos - startPos) * t;
		z.actor.yaw = atan2f(endPos.x() - startPos.x(), endPos.z() - startPos.z());
		const uint walkFrames = _zombieModel.motions[z.actor.motion].frames;
		if (walkFrames > 1)
			z.actor.frame = fmodf(z.actor.frame + units, float(walkFrames - 1));
		poseOwnedEnemy(z);

		if (_stallTimer < 10.0f) {
			_stallPhase = 2;
		} else if (_stallTimer < 20.0f) {
			_stallPhase = 3;
		} else if (_stallTimer < 30.0f) {
			_stallPhase = 4;
		} else {
			// Phase 5: restore ADR[0] immediately and transition to live pursuit!
			if (_r407Aux3Bound && _e._roomCollision) {
				unbindRoomAuxiliaryCollision(3, *_e._roomCollision, _e._status);
				_r407Aux3Bound = false;
				rebuildRoomPlayerCollision(*_e._roomCollision, true, _e._collisionMesh);
			}
			_e._doors[0].enabled = true;
			z.attackCooldown = 25.0f;
			_stallPhase = 5;
		}
		return true;
	}

	// Phase 5: Live zombie pursuit/attack or death animation.
	if (z.actor.health == 0) {
		z.targetable = false;
		const uint deathClip = firstValidClip(_zombieModel, 22);
		if (z.actor.motion != deathClip) {
			z.actor.motion = deathClip;
			z.actor.frame = 0.0f;
		}
		const uint maxF = _zombieModel.motions[z.actor.motion].frames;
		if (maxF > 1 && z.actor.frame < float(maxF - 1)) {
			z.actor.frame = MIN(float(maxF - 1), z.actor.frame + units);
			poseOwnedEnemy(z);
			return true;
		}
		return false;
	}

	if (z.attackCooldown > 0.0f)
		z.attackCooldown = MAX(0.0f, z.attackCooldown - units);

	if (z.recoilTimer > 0.0f) {
		z.recoilTimer = MAX(0.0f, z.recoilTimer - units);
		const uint maxF = _zombieModel.motions[z.actor.motion].frames;
		if (maxF > 1)
			z.actor.frame = MIN(float(maxF - 1), z.actor.frame + units);
		poseOwnedEnemy(z);
		return true;
	}

	const float dx = pp.x() - z.actor.position.x();
	const float dz = pp.z() - z.actor.position.z();
	const float dist = sqrtf(dx * dx + dz * dz);
	const float desiredYaw = atan2f(dx, dz);
	z.actor.yaw = turnTowardAngle(z.actor.yaw, desiredYaw, units * 0.06f);

	const uint walkClip = firstValidClip(_zombieModel, 5);
	const uint atkClip = firstValidClip(_zombieModel, 20);
	if (z.actionTimer > 0.0f) {
		z.actionTimer = MAX(0.0f, z.actionTimer - units);
		const uint maxF = _zombieModel.motions[z.actor.motion].frames;
		if (maxF > 1)
			z.actor.frame = MIN(float(maxF - 1), z.actor.frame + units);
		poseOwnedEnemy(z);
		return true;
	}

	if (dist <= 75.0f && fabsf(pp.y() - z.actor.position.y()) <= 60.0f &&
	    z.attackCooldown <= 0.0f && _e._playerDamage.invulnerability <= 0.0f) {
		z.actor.motion = atkClip;
		z.actor.frame = 0.0f;
		z.actionTimer = 24.0f;
		z.attackCooldown = 60.0f;
		const uint dmg = 120;
		_e._progress.health = _e._progress.health > dmg ? (_e._progress.health - dmg) : 0;
		_e._playerDamage.invulnerability = 45.0f;
		if (_e._sound)
			_e._sound->playerCombatCue(0);
		poseOwnedEnemy(z);
		return true;
	}

	if (z.actor.motion != walkClip) {
		z.actor.motion = walkClip;
		z.actor.frame = 0.0f;
	}
	const uint walkFrames = _zombieModel.motions[walkClip].frames;
	if (walkFrames > 1)
		z.actor.frame = fmodf(z.actor.frame + units, float(walkFrames - 1));

	if (dist > 48.0f) {
		const float stepLen = units * 1.75f;
		const Math::Vector3d step(sinf(z.actor.yaw) * stepLen, 0.0f, cosf(z.actor.yaw) * stepLen);
		const SceneMesh &navMesh = _e._residenceEnemyCollision.triangles.empty() ? _e._collisionMesh : _e._residenceEnemyCollision;
		moveInRoom(navMesh, z.actor.position, step, 22.0f);
	}
	poseOwnedEnemy(z);
	return true;
}

bool ResidenceAquaOwner::interact407() {
	return false;
}

// ---------------------------------------------------------------------------
// 2. r411: Control Room (Diagonal Ladders, Pickups & 7-State Drainage Puzzle)
// ---------------------------------------------------------------------------
bool ResidenceAquaOwner::load411(const ProgressState &p) {
	if (_e._events.size() < 21 || _e._doors.size() < 2)
		return false;

	// Ensure item 132 (First Aid Box) runtime rule is registered for world collection.
	if (_e._itemRules.items.size() > 132 && !_e._itemRules.items[132].available()) {
		ItemDefinition def;
		def.name = 401;
		def.description = 28;
		def.flags = 0x8000;
		def.examineType = 2;
		def.examineDirection = 2;
		def.examineResult = 38;
		def.examineMessage = 403;
		_e._itemRules.items[132] = def;
	}

	// Disable unused overlapping dummy message areas AEV[19] & AEV[20] and AEV[9].
	_e._events[9].enabled = false;
	_e._events[19].enabled = false;
	_e._events[20].enabled = false;

	// Load pressure shelter shutter ido026 if present in r411.arc.
	Common::Array<uint> shutterGroups;
	shutterGroups.push_back(0);
	shutterGroups.push_back(1);
	if (!loadProp(_shutterProp, "model\\ido\\ido026\\ido026", "motion\\ido\\ido026",
	              Math::Vector3d(-487.481f, 641.152f, 402.595f), 0.0f, &shutterGroups))
		return false;

	// AEV[12]: First Aid Spray Box (item 132, qty 1, collectedBit 249, event 12, sourceFlags 0x11)
	_firstAidPickup = RoomPickup();
	_firstAidPickup.item = 132;
	_firstAidPickup.quantity = 1;
	_firstAidPickup.collectedBit = 249;
	_firstAidPickup.event = 12;
	_firstAidPickup.sourceMask = 0x33;
	_firstAidPickup.sourceFlags = 0x11;
	const Math::Vector2d c12 = polygonCenter2D(_e._events[12].polygon);
	_firstAidPickup.position = Math::Vector3d(c12.getX(), 300.0f, c12.getY());
	if (p.supplyDifficulty != 2) {
		_e._events[12].enabled = !p.campaign.get(3, 249);
		if (!p.campaign.get(3, 249))
			_e._pickups.push_back(_firstAidPickup);
	} else {
		_e._events[12].enabled = false;
	}

	// AEV[16]: Aqua Ring Map (item 308, qty 1, collectedBit 472, event 16, sourceFlags 4)
	_aquaMapPickup = RoomPickup();
	_aquaMapPickup.item = 308;
	_aquaMapPickup.quantity = 1;
	_aquaMapPickup.collectedBit = 472;
	_aquaMapPickup.event = 16;
	_aquaMapPickup.sourceFlags = 4;
	_aquaMapPickup.position = Math::Vector3d(-864.3f, 452.2f, -118.3f);
	_e._events[16].enabled = !p.campaign.get(3, 472);
	if (!p.campaign.get(3, 472))
		_e._pickups.push_back(_aquaMapPickup);

	if (!_e.loadPickupModels(_e._pickups))
		return false;

	const bool drained = p.campaign.get(1, 320);
	_drained = drained;
	if (!drained) {
		_puzzleState = 0;
		_emergencyActive = false;
		_emergencyStage = 0;
		_emergencyTicks = 0.0f;
		_targetValve = _e._campaignRandom.next() % 3;
		for (uint i = 0; i < 3; ++i)
			_e._events[13 + i].enabled = (i == _targetValve);

		_e._doors[0].enabled = false;
		_e._doors[1].enabled = true;
		_e._events[5].enabled = true;
		_e._events[7].enabled = true;

		if (_shutterProp.loaded && !_shutterProp.motions.empty()) {
			_shutterProp.motion = 0;
			_shutterProp.frame = 0.0f;
			poseProp(_shutterProp);
		}

		// Neptune 415 outside control room window while !(1, 320).
		if (!ensureNeptuneModel())
			return false;
		OwnedEnemy nep;
		nep.present = true;
		nep.visible = true;
		nep.targetable = false;
		nep.kind = kActorNeptune;
		nep.modelSlot = 2;
		nep.actor.persistentId = 415;
		nep.actor.health = 1200;
		nep.actor.maxHealth = 1200;
		nep.actor.scale = 1.0f;
		nep.actor.position = Math::Vector3d(14.74f, 690.2f, 895.28f);
		nep.actor.yaw = -3.0802f;
		nep.actor.motion = firstValidClip(_neptuneModel, 0);
		nep.actor.frame = 0.0f;
		if (!poseOwnedEnemy(nep))
			return false;
		_actors.push_back(nep);
	} else {
		_puzzleState = 7;
		_emergencyActive = false;
		_emergencyStage = 0;
		_emergencyTicks = 0.0f;
		_targetValve = 0;
		for (uint i = 0; i < 3; ++i)
			_e._events[13 + i].enabled = (i == 0);

		_e._doors[0].enabled = true;
		_e._doors[1].enabled = true;
		_e._events[5].enabled = false;
		_e._events[7].enabled = false;

		if (_shutterProp.loaded && !_shutterProp.motions.empty()) {
			const uint lastClip = _shutterProp.motions.size() - 1;
			_shutterProp.motion = lastClip;
			_shutterProp.frame = _shutterProp.motions[lastClip].frames > 0
				? float(_shutterProp.motions[lastClip].frames - 1) : 0.0f;
			poseProp(_shutterProp);
		}

		remapRoomCameraRegions();
	}
	return true;
}

bool ResidenceAquaOwner::update411(float units) {
	if (_e._progress.campaign.get(3, 249) && _e._events.size() > 12)
		_e._events[12].enabled = false;
	if (_e._progress.campaign.get(3, 472) && _e._events.size() > 16)
		_e._events[16].enabled = false;

	if (!_e._dialogPages.empty() || _valveMenuOpen)
		return false;

	bool changed = false;

	// Animate Neptune 415 outside control room window while undrained.
	if (!_actors.empty() && _actors[0].present && _actors[0].visible && _neptuneModelLoaded) {
		OwnedEnemy &nep = _actors[0];
		const uint desiredClip = _emergencyActive
			? firstValidClip(_neptuneModel, 6 + (_emergencyStage % 3))
			: firstValidClip(_neptuneModel, 0);
		if (nep.actor.motion != desiredClip) {
			nep.actor.motion = desiredClip;
			nep.actor.frame = 0.0f;
		}
		const uint maxF = _neptuneModel.motions[nep.actor.motion].frames;
		if (maxF > 1) {
			nep.actor.frame = fmodf(nep.actor.frame + units * (_emergencyActive ? 1.2f : 0.7f), float(maxF - 1));
			poseOwnedEnemy(nep);
			changed = true;
		}
	}

	// 5-stage x 299-tick glass-break countdown during emergency states 1..5.
	if (_emergencyActive && _puzzleState >= 1 && _puzzleState <= 5) {
		_alarmPulse += units * 0.15f;
		_emergencyTicks += units;
		while (_emergencyTicks >= 299.0f) {
			_emergencyTicks -= 299.0f;
			++_emergencyStage;
			if (_e._sound)
				_e._sound->cabinEncounterSound(1, 0x14, _e._status);
			if (_emergencyStage >= 5) {
				_e._progress.health = 0;
				_emergencyActive = false;
				return true;
			}
		}
		changed = true;
	}

	return changed;
}

bool ResidenceAquaOwner::interact411() {
	const Math::Vector3d &pp = _e._playerPosition;
	const float pyaw = _e._playerYaw;

	// Diagonal Ladder UP: AEV[0] (lower floor Y~300 -> upper floor Y~897..900)
	if (_e._events[0].enabled && canReachEvent(_e._events[0], pp, pyaw)) {
		const Math::Vector3d candidates[] = {
			Math::Vector3d(-764.4f, 897.0f, 267.0f),
			Math::Vector3d(-750.0f, 897.0f, 260.0f),
			Math::Vector3d(-768.2f, 897.0f, 263.6f)
		};
		Math::Vector3d dest = candidates[0];
		for (uint i = 0; i < ARRAYSIZE(candidates); ++i) {
			float g = 897.0f;
			if (floorHeight(_e._collisionMesh, candidates[i].x(), candidates[i].z(), 897.0f, 60.0f, 60.0f, g)) {
				dest = candidates[i];
				dest.y() = g;
				break;
			}
		}
		moveInRoom(_e._collisionMesh, dest, Math::Vector3d(0.0f, 0.0f, 0.0f));
		_e._playerPosition = dest;
		_e._playerYaw = 1.90240896f;
		if (_e._automaticCamera) {
			const uint cut = mapCamera(uint(selectCamera(_e._cameraRegions, _e._playerPosition, int(_e._cameraIndex))));
			if (cut != _e._cameraIndex && cut < _e._cameras.size())
				_e.loadBackground(cut);
		}
		return _e.updatePose();
	}

	// Diagonal Ladder DOWN: AEV[4] (upper floor Y~900 -> lower floor Y~297..300)
	if (_e._events[4].enabled && canReachEvent(_e._events[4], pp, pyaw)) {
		const Math::Vector3d candidates[] = {
			Math::Vector3d(-820.0f, 297.0f, 300.0f),
			Math::Vector3d(-826.5f, 300.0f, 293.2f),
			Math::Vector3d(-811.8f, 300.0f, 290.7f)
		};
		Math::Vector3d dest = candidates[0];
		for (uint i = 0; i < ARRAYSIZE(candidates); ++i) {
			float g = 300.0f;
			if (floorHeight(_e._collisionMesh, candidates[i].x(), candidates[i].z(), 300.0f, 60.0f, 60.0f, g)) {
				dest = candidates[i];
				dest.y() = g;
				break;
			}
		}
		moveInRoom(_e._collisionMesh, dest, Math::Vector3d(0.0f, 0.0f, 0.0f));
		_e._playerPosition = dest;
		_e._playerYaw = 5.04400158f;
		if (_e._automaticCamera) {
			const uint cut = mapCamera(uint(selectCamera(_e._cameraRegions, _e._playerPosition, int(_e._cameraIndex))));
			if (cut != _e._cameraIndex && cut < _e._cameras.size())
				_e.loadBackground(cut);
		}
		return _e.updatePose();
	}

	// AEV[16]: Aqua Ring Map (item 308, collectedBit 472)
	if (_e._events[16].enabled && !_e._progress.campaign.get(3, 472) &&
	    (canReachEvent(_e._events[16], pp, pyaw) || canReachWorldPickup(4, 0x11, _e._events[16], pp, pyaw))) {
		const GameMessage *q = findMessageById(_e._itemMessages, 56);
		const Common::String prompt = q ? sanitizeMessageText(q->text, true) : Common::String("Take the Aqua Ring Map?<YN>");
		if (!_e.showMessage(prompt, true))
			return false;
		_pendingPrompt = kPromptAquaMap;
		return true;
	}

	// AEV[1]: Main Drain Switch (states 0..7 -> RoomMes 7..15)
	if (_e._events[1].enabled && canReachEvent(_e._events[1], pp, pyaw)) {
		if (_puzzleState == 0) {
			if (!showRoomMessage(7, true))
				return false;
			_pendingPrompt = kPromptDrainStart;
			return true;
		}
		if (_puzzleState >= 1 && _puzzleState <= 5)
			return showRoomMessage(7 + _puzzleState, false);
		if (_puzzleState == 6) {
			if (!showRoomMessage(13, true))
				return false;
			_pendingPrompt = kPromptDrainFinish;
			return true;
		}
		return showRoomMessage(15, false);
	}

	// AEV[3]: Safety Terminal (states 0..7 -> RoomMes 25..32)
	if (_e._events[3].enabled && canReachEvent(_e._events[3], pp, pyaw)) {
		if (_puzzleState == 1) {
			if (!showRoomMessage(26, true))
				return false;
			_pendingPrompt = kPromptSafety1;
			return true;
		}
		if (_puzzleState == 4) {
			if (!showRoomMessage(29, true))
				return false;
			_pendingPrompt = kPromptSafety2;
			return true;
		}
		return showRoomMessage(25 + MIN<uint>(_puzzleState, 7), false);
	}

	// AEV[2]: Pressure Shelter Lever (states 0..7 -> RoomMes 16..24)
	if (_e._events[2].enabled && canReachEvent(_e._events[2], pp, pyaw)) {
		if (_puzzleState == 0)
			return showRoomMessage(16, false);
		if (_puzzleState == 1)
			return showRoomMessage(17, false);
		if (_puzzleState == 2) {
			if (!showRoomMessage(18, true))
				return false;
			_pendingPrompt = kPromptShelterJam;
			return true;
		}
		if (_puzzleState == 3)
			return showRoomMessage(20, false);
		if (_puzzleState == 4)
			return showRoomMessage(21, false);
		if (_puzzleState == 5) {
			if (!showRoomMessage(22, true))
				return false;
			_pendingPrompt = kPromptShelterClose;
			return true;
		}
		return showRoomMessage(_puzzleState == 6 ? 23 : 24, false);
	}

	// AEV[11]: Oil Pressure Valve Selector (states 0..7 -> RoomMes 33..41)
	if (_e._events[11].enabled && canReachEvent(_e._events[11], pp, pyaw)) {
		if (_puzzleState <= 2)
			return showRoomMessage(33 + _puzzleState, false);
		if (_puzzleState == 3) {
			if (!showRoomMessage(36, false))
				return false;
			_pendingPrompt = kPromptValveOpenMenu;
			return true;
		}
		return showRoomMessage(34 + MIN<uint>(_puzzleState, 7), false);
	}

	// AEV[10]: Warning Lamp on upper floor (RoomMes 42 + puzzleState)
	if (_e._events[10].enabled && canReachEvent(_e._events[10], pp, pyaw))
		return showRoomMessage(42 + MIN<uint>(_puzzleState, 7), false);

	// AEV[13..15]: Caution Plaque showing active targetValve (RoomMes 3/4/5)
	for (uint i = 0; i < 3; ++i) {
		if (_e._events[13 + i].enabled && canReachEvent(_e._events[13 + i], pp, pyaw))
			return showRoomMessage(3 + i, false);
	}

	// AEV[5] or water-locked ADR[0]: RoomMes 0 while !(1, 320)
	if (!_e._progress.campaign.get(1, 320)) {
		if (_e._events[5].enabled && canReachEvent(_e._events[5], pp, pyaw))
			return showRoomMessage(0, false);
		const Math::Vector3d probe = pp + Math::Vector3d(sinf(pyaw) * 55.0f, 0.0f, cosf(pyaw) * 55.0f);
		if (pp.y() < 450.0f && insidePolygon(_e._doors[0].polygon, probe.x(), probe.z()))
			return showRoomMessage(0, false);
		if (!_e._doors[1].enabled && pp.y() > 750.0f && insidePolygon(_e._doors[1].polygon, probe.x(), probe.z()))
			return showRoomMessage(1, false);
	}

	return false;
}

// ---------------------------------------------------------------------------
// 3. r40e: Aqua Ring (Flooded Sharks & Neptune vs Drained Beached Shark)
// ---------------------------------------------------------------------------
bool ResidenceAquaOwner::load40e(const ProgressState &p) {
	if (_e._events.size() < 4 || _e._doors.size() < 3)
		return false;

	const bool drained = p.campaign.get(1, 320);
	_drained = drained;
	if (!drained) {
		if (!p.campaign.get(1, 199)) {
			if (p.character == 0 && p.campaign.get(0, 98)) {
				_e._progress.campaign.set(1, 199);
				_e._events[2].enabled = false;
				_e._events[3].enabled = false;
			} else {
				_e._events[2].enabled = true;
				_e._events[3].enabled = true;
			}
		} else {
			_e._events[2].enabled = false;
			_e._events[3].enabled = false;
		}

		// Regular swimming sharks 645 & 646 (uEm40)
		const bool alive645 = !p.campaign.get(2, 645);
		const bool alive646 = !p.campaign.get(2, 646);
		if (alive645 || alive646) {
			if (!ensureSharkModel())
				return false;
		}
		if (alive645) {
			OwnedEnemy s;
			s.present = true;
			s.visible = true;
			s.targetable = true;
			s.kind = kActorSharkSwim;
			s.modelSlot = 1;
			s.setting = 0;
			s.waypoint = 1;
			s.actor.persistentId = 645;
			s.actor.health = 800;
			s.actor.maxHealth = 800;
			s.actor.scale = 1.0f;
			s.actor.position = Math::Vector3d(491.09f, 800.0f, -659.62f);
			s.actor.yaw = 0.7854f;
			s.actor.motion = firstValidClip(_sharkModel, 0);
			s.actor.frame = 0.0f;
			if (!poseOwnedEnemy(s))
				return false;
			_actors.push_back(s);
		}
		if (alive646) {
			OwnedEnemy s;
			s.present = true;
			s.visible = true;
			s.targetable = true;
			s.kind = kActorSharkSwim;
			s.modelSlot = 1;
			s.setting = 0;
			s.waypoint = 3;
			s.actor.persistentId = 646;
			s.actor.health = 800;
			s.actor.maxHealth = 800;
			s.actor.scale = 1.0f;
			s.actor.position = Math::Vector3d(801.60f, 800.0f, -238.94f);
			s.actor.yaw = 0.15f;
			s.actor.motion = firstValidClip(_sharkModel, 0);
			s.actor.frame = 0.0f;
			if (!poseOwnedEnemy(s))
				return false;
			_actors.push_back(s);
		}

		// Neptune 644 (uEm41) swimming deep in the tank at Y = 200
		if (!p.campaign.get(2, 644)) {
			if (!ensureNeptuneModel())
				return false;
			OwnedEnemy nep;
			nep.present = true;
			nep.visible = true;
			nep.targetable = false;
			nep.kind = kActorNeptune;
			nep.modelSlot = 2;
			nep.actor.persistentId = 644;
			nep.actor.health = 1200;
			nep.actor.maxHealth = 1200;
			nep.actor.scale = 1.0f;
			nep.actor.position = Math::Vector3d(690.41f, 200.0f, 501.23f);
			nep.actor.yaw = -1.5708f;
			nep.actor.motion = firstValidClip(_neptuneModel, 0);
			nep.actor.frame = 0.0f;
			if (!poseOwnedEnemy(nep))
				return false;
			_actors.push_back(nep);
		}
	} else {
		_e._events[2].enabled = false;
		_e._events[3].enabled = false;

		// Remap camera regions 0..10 -> 11..21 and reload background if needed.
		remapRoomCameraRegions();

		// Flopping harmless beached shark 645 (set = 1, 1-hit kill -> 2/645)
		if (!p.campaign.get(2, 645)) {
			if (!ensureSharkModel())
				return false;
			OwnedEnemy s;
			s.present = true;
			s.visible = true;
			s.targetable = true;
			s.kind = kActorSharkBeached;
			s.modelSlot = 1;
			s.setting = 1;
			s.actor.persistentId = 645;
			s.actor.health = 1;
			s.actor.maxHealth = 1;
			s.actor.scale = 1.0f;
			s.actor.position = Math::Vector3d(-216.68f, 800.0f, 599.32f);
			s.actor.yaw = 0.6807f;
			s.actor.motion = firstValidClip(_sharkModel, 3);
			s.actor.frame = 0.0f;
			if (!poseOwnedEnemy(s))
				return false;
			_actors.push_back(s);
		}
	}
	return true;
}

bool ResidenceAquaOwner::update40e(float units) {
	if (!_e._dialogPages.empty())
		return false;

	const Math::Vector3d &pp = _e._playerPosition;
	const bool drained = _e._progress.campaign.get(1, 320);

	if (!drained && !_e._progress.campaign.get(1, 199)) {
		for (uint evIdx = 2; evIdx <= 3; ++evIdx) {
			if (evIdx < _e._events.size() && _e._events[evIdx].enabled &&
			    (insideAutomaticEvent(_e._events[evIdx], pp) || insidePolygon(_e._events[evIdx].polygon, pp.x(), pp.z()))) {
				_e._progress.campaign.set(1, 199);
				_e._events[2].enabled = false;
				_e._events[3].enabled = false;
				break;
			}
		}
	}

	static const Math::Vector3d kRingWaypoints[] = {
		Math::Vector3d(28.3f, 800.0f, -850.0f),
		Math::Vector3d(491.09f, 800.0f, -659.62f),
		Math::Vector3d(801.60f, 800.0f, -238.94f),
		Math::Vector3d(834.7f, 800.0f, 150.0f),
		Math::Vector3d(620.0f, 800.0f, 590.0f),
		Math::Vector3d(257.7f, 800.0f, 790.0f),
		Math::Vector3d(620.0f, 800.0f, 590.0f),
		Math::Vector3d(834.7f, 800.0f, 150.0f),
		Math::Vector3d(801.60f, 800.0f, -238.94f),
		Math::Vector3d(491.09f, 800.0f, -659.62f)
	};
	static const uint kFlopClips[4] = {0, 3, 4, 5};

	bool changed = false;
	for (uint i = 0; i < _actors.size(); ++i) {
		OwnedEnemy &oe = _actors[i];
		if (!oe.present || !oe.visible)
			continue;

		if (oe.kind == kActorNeptune && _neptuneModelLoaded) {
			oe.actor.yaw = wrapAnglePi(oe.actor.yaw + units * 0.008f);
			const uint maxF = _neptuneModel.motions[oe.actor.motion].frames;
			if (maxF > 1)
				oe.actor.frame = fmodf(oe.actor.frame + units * 0.65f, float(maxF - 1));
			poseOwnedEnemy(oe);
			changed = true;
			continue;
		}

		if (oe.kind == kActorSharkBeached && _sharkModelLoaded) {
			if (oe.actor.health == 0) {
				oe.targetable = false;
				const uint deadClip = firstValidClip(_sharkModel, 6);
				if (oe.actor.motion != deadClip) {
					oe.actor.motion = deadClip;
					oe.actor.frame = 0.0f;
				}
				const uint maxF = _sharkModel.motions[oe.actor.motion].frames;
				if (maxF > 1 && oe.actor.frame < float(maxF - 1)) {
					oe.actor.frame = MIN(float(maxF - 1), oe.actor.frame + units);
					poseOwnedEnemy(oe);
					changed = true;
				}
				continue;
			}
			const uint maxF = _sharkModel.motions[oe.actor.motion].frames;
			oe.actor.frame += units * 0.7f;
			if (maxF <= 1 || oe.actor.frame >= float(maxF - 1)) {
				oe.waypoint = (oe.waypoint + 1) % 4;
				oe.actor.motion = firstValidClip(_sharkModel, kFlopClips[oe.waypoint]);
				oe.actor.frame = 0.0f;
			}
			poseOwnedEnemy(oe);
			changed = true;
			continue;
		}

		if (oe.kind == kActorSharkSwim && _sharkModelLoaded) {
			if (oe.actor.health == 0) {
				oe.targetable = false;
				const uint deadClip = firstValidClip(_sharkModel, 30);
				if (oe.actor.motion != deadClip) {
					oe.actor.motion = deadClip;
					oe.actor.frame = 0.0f;
				}
				const uint maxF = _sharkModel.motions[oe.actor.motion].frames;
				if (maxF > 1 && oe.actor.frame < float(maxF - 1)) {
					oe.actor.frame = MIN(float(maxF - 1), oe.actor.frame + units);
					poseOwnedEnemy(oe);
					changed = true;
				}
				continue;
			}

			if (oe.attackCooldown > 0.0f)
				oe.attackCooldown = MAX(0.0f, oe.attackCooldown - units);
			if (oe.recoilTimer > 0.0f)
				oe.recoilTimer = MAX(0.0f, oe.recoilTimer - units);

			const bool pursue = pp.y() <= 805.0f;
			Math::Vector3d goal = pursue
				? Math::Vector3d(pp.x(), 800.0f, pp.z())
				: kRingWaypoints[oe.waypoint % ARRAYSIZE(kRingWaypoints)];

			const float dx = goal.x() - oe.actor.position.x();
			const float dz = goal.z() - oe.actor.position.z();
			const float dist = sqrtf(dx * dx + dz * dz);

			if (!pursue && dist < 45.0f)
				oe.waypoint = (oe.waypoint + 1) % ARRAYSIZE(kRingWaypoints);

			if (dist > 1.0f) {
				const float desiredYaw = atan2f(dx, dz);
				oe.actor.yaw = turnTowardAngle(oe.actor.yaw, desiredYaw, units * 0.08f);
			}

			const float playerDist = sqrtf(dist2DSq(oe.actor.position, pp.x(), pp.z()));
			if (pursue && playerDist <= 150.0f && oe.attackCooldown <= 0.0f &&
			    _e._playerDamage.invulnerability <= 0.0f && _e._progress.health > 0) {
				oe.actor.motion = firstValidClip(_sharkModel, 15);
				oe.actor.frame = 0.0f;
				oe.actionTimer = 18.0f;
				oe.attackCooldown = 120.0f;
				const uint dmg = 90;
				_e._progress.health = _e._progress.health > dmg ? (_e._progress.health - dmg) : 0;
				_e._playerDamage.invulnerability = 65.0f;
				if (_e._sound)
					_e._sound->playerCombatCue(0);
			} else if (oe.actionTimer > 0.0f) {
				oe.actionTimer = MAX(0.0f, oe.actionTimer - units);
				if (oe.actionTimer <= 0.0f) {
					oe.actor.motion = firstValidClip(_sharkModel, 0);
					oe.actor.frame = 0.0f;
				}
			} else if (oe.recoilTimer <= 0.0f) {
				const uint swimClip = firstValidClip(_sharkModel, pursue ? 1 : 0);
				if (oe.actor.motion != swimClip) {
					oe.actor.motion = swimClip;
					oe.actor.frame = 0.0f;
				}
				const float speed = (pursue ? 4.2f : 3.0f) * units;
				if (!pursue || playerDist > 85.0f) {
					Math::Vector3d nextPos = oe.actor.position +
						Math::Vector3d(sinf(oe.actor.yaw) * speed, 0.0f, cosf(oe.actor.yaw) * speed);
					nextPos.y() = 800.0f;
					const float rad = sqrtf(nextPos.x() * nextPos.x() + nextPos.z() * nextPos.z());
					if (rad > 1.0f && rad < 560.0f) {
						nextPos.x() *= 560.0f / rad;
						nextPos.z() *= 560.0f / rad;
					} else if (rad > 1120.0f) {
						nextPos.x() *= 1120.0f / rad;
						nextPos.z() *= 1120.0f / rad;
					}
					oe.actor.position = nextPos;
				}
			}

			const uint maxF = _sharkModel.motions[oe.actor.motion].frames;
			if (maxF > 1)
				oe.actor.frame = fmodf(oe.actor.frame + units, float(maxF - 1));
			poseOwnedEnemy(oe);
			changed = true;
		}
	}
	return changed;
}

// ---------------------------------------------------------------------------
// 4. r410: Drained Lower Corridor (connects r411, r40d, r412)
// ---------------------------------------------------------------------------
bool ResidenceAquaOwner::load410(const ProgressState &p) {
	for (uint i = 0; i < _e._doors.size(); ++i)
		_e._doors[i].enabled = true;
	// Disable unbound item placeholders AEV[5] & AEV[6]; enable empty-shelf AEV[2] once shells collected.
	if (_e._events.size() >= 7) {
		_e._events[2].enabled = p.campaign.get(3, 358);
		_e._events[5].enabled = false;
		_e._events[6].enabled = false;
	}
	return true;
}

bool ResidenceAquaOwner::update410(float) {
	if (_e._events.size() >= 3)
		_e._events[2].enabled = _e._progress.campaign.get(3, 358);
	return false;
}

// ---------------------------------------------------------------------------
// 5. r412: Neptune Tank, Assault Shotgun (13), Electrical Puzzle & Gallery Key (30)
// ---------------------------------------------------------------------------
bool ResidenceAquaOwner::load412(const ProgressState &p) {
	if (_e._events.size() < 11 || _e._doors.empty() || !_e._roomCollision)
		return false;

	_e._doors[0].enabled = true;

	const bool keyRevealed = p.campaign.get(1, 192);
	const bool boxInWater = p.campaign.get(1, 193);
	const bool neptuneToasted = p.campaign.get(1, 195) || p.campaign.get(2, 640);

	// Props ido136, ido137, ido138
	if (!loadProp(_r412Props[0], "model\\ido\\ido136\\ido136", "motion\\ido\\ido136",
	              Math::Vector3d(-282.26f, 201.03f, 759.39f), -2.1991f) ||
	    !loadProp(_r412Props[1], "model\\ido\\ido137\\ido137", "",
	              Math::Vector3d(-377.343f, 258.163f, 678.108f), -0.652f) ||
	    !loadProp(_r412Props[2], "model\\ido\\ido138\\ido138", "motion\\ido\\ido138",
	              boxInWater ? Math::Vector3d(-279.1f, 100.0f, 887.5f) : Math::Vector3d(-390.16f, 202.543f, 846.299f),
	              -0.62f))
		return false;

	// Auxiliary SBCs: r4123_emseob while !(1, 193), r4126_emseob when (1, 193)
	if (!boxInWater) {
		if (!bindRoomAuxiliaryCollision(_e._file, _e._archive, "room\\sbc\\st04\\r412\\r4123_emseob",
		                                3, 0x23, *_e._roomCollision, _e._status))
			return false;
		_r412Aux3Bound = true;
	} else {
		if (!bindRoomAuxiliaryCollision(_e._file, _e._archive, "room\\sbc\\st04\\r412\\r4126_emseob",
		                                6, 0x23, *_e._roomCollision, _e._status))
			return false;
		_r412Aux6Bound = true;
	}
	rebuildRoomPlayerCollision(*_e._roomCollision, true, _e._collisionMesh);

	// Configure puzzle AEVs
	_e._events[1].enabled = !boxInWater;
	_e._events[2].enabled = !keyRevealed;
	_e._events[3].enabled = true;
	_e._events[4].enabled = !boxInWater;
	_e._events[6].enabled = false;

	// Gallery Key (item 30, qty 1, collectedBit 384, event 5, sourceFlags 8), gated on (1, 192)
	_galleryKeyPickup = RoomPickup();
	_galleryKeyPickup.item = 30;
	_galleryKeyPickup.quantity = 1;
	_galleryKeyPickup.collectedBit = 384;
	_galleryKeyPickup.event = 5;
	_galleryKeyPickup.sourceFlags = 8;
	_galleryKeyPickup.gateBank = 1;
	_galleryKeyPickup.gateBit = 192;
	_galleryKeyPickup.position = Math::Vector3d(-189.155f, 110.0f, 683.4775f);
	_e._events[5].enabled = keyRevealed && !p.campaign.get(3, 384);
	if (!p.campaign.get(3, 384))
		_e._pickups.push_back(_galleryKeyPickup);

	// Richard's Assault Shotgun (item 13, qty 10, collectedBit 401, event 7, sourceFlags 8)
	if (p.character == 0 && p.campaign.get(0, 98) && !p.campaign.get(3, 401)) {
		_assaultShotgunPickup = RoomPickup();
		_assaultShotgunPickup.item = 13;
		_assaultShotgunPickup.quantity = 10;
		_assaultShotgunPickup.collectedBit = 401;
		_assaultShotgunPickup.event = 7;
		_assaultShotgunPickup.sourceFlags = 8;
		_assaultShotgunPickup.position = Math::Vector3d(964.99f, 200.0f, -116.25f);
		_assaultShotgunPickup.yaw = 0.1745f;
		_e._events[7].enabled = true;
		_e._pickups.push_back(_assaultShotgunPickup);
	} else {
		_e._events[7].enabled = false;
	}

	if (!_e.loadPickupModels(_e._pickups))
		return false;

	// Beached Shark 646 (!(2, 646), em40 set = 1 harmless flopping, 1-hit kill -> 2/646)
	if (!p.campaign.get(2, 646)) {
		if (!ensureSharkModel())
			return false;
		OwnedEnemy s;
		s.present = true;
		s.visible = true;
		s.targetable = true;
		s.kind = kActorSharkBeached;
		s.modelSlot = 1;
		s.setting = 1;
		s.actor.persistentId = 646;
		s.actor.health = 1;
		s.actor.maxHealth = 1;
		s.actor.scale = 1.0f;
		s.actor.position = Math::Vector3d(833.94f, 220.0f, -168.11f);
		s.actor.yaw = -3.351f;
		s.actor.motion = firstValidClip(_sharkModel, 3);
		s.actor.frame = 0.0f;
		if (!poseOwnedEnemy(s))
			return false;
		_actors.push_back(s);
	}

	// Neptune 640 (em41)
	if (!ensureNeptuneModel())
		return false;
	OwnedEnemy nep;
	nep.present = true;
	nep.visible = true;
	nep.targetable = false;
	nep.kind = kActorNeptune;
	nep.modelSlot = 2;
	nep.actor.persistentId = 640;
	nep.actor.scale = 1.0f;
	nep.actor.yaw = -2.6f;
	if (!neptuneToasted) {
		nep.actor.health = 1200;
		nep.actor.maxHealth = 1200;
		nep.actor.position = keyRevealed
			? Math::Vector3d(-21.35f, 100.0f, 801.65f)
			: Math::Vector3d(-15.6f, 100.0f, 862.9f);
		nep.actor.motion = firstValidClip(_neptuneModel, keyRevealed ? 6 : 0);
		nep.actor.frame = 0.0f;
	} else {
		nep.actor.health = 0;
		nep.actor.maxHealth = 1200;
		nep.actor.position = Math::Vector3d(-15.6f, 100.0f, 862.9f);
		nep.actor.motion = firstValidClip(_neptuneModel, 17);
		const uint maxF = _neptuneModel.motions[nep.actor.motion].frames;
		nep.actor.frame = maxF > 0 ? float(maxF - 1) : 0.0f;
	}
	if (!poseOwnedEnemy(nep))
		return false;
	_actors.push_back(nep);

	return true;
}

bool ResidenceAquaOwner::triggerR412PushBox() {
	if (!_e._progress.campaign.get(1, 192) || _e._progress.campaign.get(1, 193))
		return false;

	_pushBoxTicks = 0.0f;

	// If (1, 194) (power ON): electric shock recoil (15 HP non-lethal + cut 8 RoomMes 2), refuses push!
	if (_e._progress.campaign.get(1, 194)) {
		if (_e._progress.health > 15)
			_e._progress.health -= 15;
		else if (_e._progress.health > 1)
			_e._progress.health = 1;
		_e._playerDamage.invulnerability = 30.0f;
		const Math::Vector3d back(-sinf(_e._playerYaw) * 18.0f, 0.0f, -cosf(_e._playerYaw) * 18.0f);
		moveInRoom(_e._collisionMesh, _e._playerPosition, back);
		_e.updatePose();
		if (_e._sound)
			_e._sound->playerCombatCue(0);
		_savedCut = _e._cameraIndex;
		if (8 < _e._cameras.size())
			_e.loadBackground(8);
		if (showRoomMessage(2, false))
			_pendingPrompt = kPromptR412RestoreCut;
		else
			restoreInspectCamera();
		return true;
	}

	// Power OFF (!(1, 194)): push control box into water!
	_e._progress.campaign.set(1, 193);
	if (_r412Aux3Bound && _e._roomCollision) {
		unbindRoomAuxiliaryCollision(3, *_e._roomCollision, _e._status);
		_r412Aux3Bound = false;
	}
	if (!_r412Aux6Bound && _e._roomCollision) {
		if (bindRoomAuxiliaryCollision(_e._file, _e._archive, "room\\sbc\\st04\\r412\\r4126_emseob",
		                               6, 0x23, *_e._roomCollision, _e._status))
			_r412Aux6Bound = true;
	}
	if (_e._roomCollision)
		rebuildRoomPlayerCollision(*_e._roomCollision, true, _e._collisionMesh);

	_r412Props[2].position = Math::Vector3d(-279.1f, 100.0f, 887.5f);
	poseProp(_r412Props[2]);
	_e._events[1].enabled = false;
	_e._events[4].enabled = false;
	if (_e._sound)
		_e._sound->cabinEncounterSound(1, 0x14, _e._status);
	return true;
}

bool ResidenceAquaOwner::update412(float units) {
	if (_e._progress.campaign.get(3, 384) && _e._events.size() > 5)
		_e._events[5].enabled = false;
	if (_e._progress.campaign.get(3, 401) && _e._events.size() > 7)
		_e._events[7].enabled = false;

	if (!_e._dialogPages.empty())
		return false;

	bool changed = false;

	if (_electrocuteFlashTimer > 0.0f) {
		_electrocuteFlashTimer = MAX(0.0f, _electrocuteFlashTimer - units);
		if (_electrocuteFlashTimer <= 0.0f)
			restoreInspectCamera();
		changed = true;
	}

	const Math::Vector3d &pp = _e._playerPosition;

	// Pushing forward into AEV[4] for >= 15 ticks while (1, 192) && !(1, 193)
	if (_e._progress.campaign.get(1, 192) && !_e._progress.campaign.get(1, 193) &&
	    _e._events.size() > 4 && _e._events[4].enabled) {
		if (_e._keys[0] && canReachEvent(_e._events[4], pp, _e._playerYaw, 55.0f)) {
			_pushBoxTicks += units;
			if (_pushBoxTicks >= 15.0f) {
				triggerR412PushBox();
				return true;
			}
		} else {
			_pushBoxTicks = 0.0f;
		}
	}

	static const uint kFlopClips[4] = {0, 3, 4, 5};
	for (uint i = 0; i < _actors.size(); ++i) {
		OwnedEnemy &oe = _actors[i];
		if (!oe.present || !oe.visible)
			continue;

		if (oe.kind == kActorSharkBeached && _sharkModelLoaded) {
			if (oe.actor.health == 0) {
				oe.targetable = false;
				const uint deadClip = firstValidClip(_sharkModel, 6);
				if (oe.actor.motion != deadClip) {
					oe.actor.motion = deadClip;
					oe.actor.frame = 0.0f;
				}
				const uint maxF = _sharkModel.motions[oe.actor.motion].frames;
				if (maxF > 1 && oe.actor.frame < float(maxF - 1)) {
					oe.actor.frame = MIN(float(maxF - 1), oe.actor.frame + units);
					poseOwnedEnemy(oe);
					changed = true;
				}
				continue;
			}
			const uint maxF = _sharkModel.motions[oe.actor.motion].frames;
			oe.actor.frame += units * 0.7f;
			if (maxF <= 1 || oe.actor.frame >= float(maxF - 1)) {
				oe.waypoint = (oe.waypoint + 1) % 4;
				oe.actor.motion = firstValidClip(_sharkModel, kFlopClips[oe.waypoint]);
				oe.actor.frame = 0.0f;
			}
			poseOwnedEnemy(oe);
			changed = true;
		} else if (oe.kind == kActorNeptune && _neptuneModelLoaded) {
			const bool neptuneDead = _e._progress.campaign.get(1, 195) ||
				_e._progress.campaign.get(2, 640) || oe.actor.health == 0;
			if (neptuneDead) {
				oe.actor.health = 0;
				continue;
			}

			const uint maxF = _neptuneModel.motions[oe.actor.motion].frames;
			if (maxF > 1) {
				oe.actor.frame = fmodf(oe.actor.frame + units * (_e._progress.campaign.get(1, 192) ? 1.15f : 0.65f),
				                       float(maxF - 1));
				poseOwnedEnemy(oe);
				changed = true;
			}

			// Pit instant-kill lunge if player stays at Y < 120 near pit water for > 20 ticks!
			const float dNep = sqrtf(dist2DSq(pp, oe.actor.position.x(), oe.actor.position.z()));
			const float dKey = sqrtf(dist2DSq(pp, -189.155f, 683.4775f));
			const bool inPitWater = pp.y() < 120.0f && (MIN(dNep, dKey) <= 220.0f || (pp.z() >= 560.0f && pp.x() >= -420.0f && pp.x() <= 240.0f));
			if (inPitWater) {
				_pitDangerTicks += units;
				if (_pitDangerTicks > 20.0f) {
					if (7 < _e._cameras.size())
						_e.loadBackground(7);
					oe.actor.motion = firstValidClip(_neptuneModel, 10);
					oe.actor.frame = 0.0f;
					oe.actor.position = Math::Vector3d(pp.x() + 45.0f, 100.0f, pp.z() + 45.0f);
					oe.actor.yaw = atan2f(pp.x() - oe.actor.position.x(), pp.z() - oe.actor.position.z());
					poseOwnedEnemy(oe);
					_e._progress.health = 0;
					return true;
				}
			} else {
				_pitDangerTicks = 0.0f;
			}
		}
	}
	return changed;
}

bool ResidenceAquaOwner::interact412() {
	const Math::Vector3d &pp = _e._playerPosition;
	const float pyaw = _e._playerYaw;

	// Let collected/available pickups (Gallery Key AEV[5], Assault Shotgun AEV[7]) run through ProbeEngine::interact()!
	for (uint p = 0; p < _e._pickups.size(); ++p) {
		const RoomPickup &pk = _e._pickups[p];
		if (pickupAvailable(pk, _e._progress) && pk.event < _e._events.size() &&
		    canReachWorldPickup(4, 0x12, _e._events[pk.event], pp, pyaw))
			return false;
	}

	// AEV[2] (!(1, 192)): sets (1, 192), disables AEV[2], moves Neptune, spawns/enables Gallery Key (30, 3/384) at AEV[5]!
	if (!_e._progress.campaign.get(1, 192) && _e._events[2].enabled && canReachEvent(_e._events[2], pp, pyaw)) {
		_e._progress.campaign.set(1, 192);
		_e._events[2].enabled = false;
		_e._events[5].enabled = !_e._progress.campaign.get(3, 384);
		_e._staticRaster.clear();
		for (uint i = 0; i < _actors.size(); ++i) {
			if (_actors[i].present && _actors[i].kind == kActorNeptune) {
				_actors[i].actor.position = Math::Vector3d(-21.35f, 100.0f, 801.65f);
				_actors[i].actor.motion = firstValidClip(_neptuneModel, 6);
				_actors[i].actor.frame = 0.0f;
				poseOwnedEnemy(_actors[i]);
			}
		}
		if (_e._sound)
			_e._sound->cabinEncounterSound(1, 0x14, _e._status);
		return true;
	}

	const auto runGeneratorLever = [&]() -> bool {
		_savedCut = _e._cameraIndex;
		if (10 < _e._cameras.size())
			_e.loadBackground(10);
		if (_e._progress.campaign.get(1, 195)) {
			if (!showRoomMessage(0, false)) {
				restoreInspectCamera();
				return false;
			}
			_pendingPrompt = kPromptR412RestoreCut;
			return true;
		}
		if (!_e._progress.campaign.get(1, 194)) {
			if (!showRoomMessage(3, true)) {
				restoreInspectCamera();
				return false;
			}
			_pendingPrompt = kPromptR412LeverDown;
			return true;
		}
		if (!_e._progress.campaign.get(1, 193)) {
			if (!showRoomMessage(4, true)) {
				restoreInspectCamera();
				return false;
			}
			_pendingPrompt = kPromptR412LeverUp;
			return true;
		}
		restoreInspectCamera();
		return false;
	};

	const auto runInspectBox = [&]() -> bool {
		_savedCut = _e._cameraIndex;
		if (8 < _e._cameras.size())
			_e.loadBackground(8);
		const bool pwr = _e._progress.campaign.get(1, 194);
		const bool rev = _e._progress.campaign.get(1, 192);
		const uint msgId = !pwr ? 1U : (!rev ? 5U : 2U);
		if (!showRoomMessage(msgId, false)) {
			restoreInspectCamera();
			return false;
		}
		_pendingPrompt = kPromptR412RestoreCut;
		return true;
	};

	// Disambiguate overlapping catwalk regions AEV[1], AEV[3], AEV[4] around (-387..-399, 838..847).
	const Math::Vector2d c1 = polygonCenter2D(_e._events[1].polygon);
	const Math::Vector2d c3 = polygonCenter2D(_e._events[3].polygon);
	const Math::Vector2d c4 = polygonCenter2D(_e._events[4].polygon);
	const float d1Sq = dist2DSq(pp, c1.getX(), c1.getY());
	const float d3Sq = dist2DSq(pp, c3.getX(), c3.getY());
	const float d4Sq = dist2DSq(pp, c4.getX(), c4.getY());

	RoomEvent leverReach = _e._events[3];
	leverReach.areaType = 17;
	const bool reach1 = _e._events[1].enabled && canReachEvent(_e._events[1], pp, pyaw);
	const bool reach3 = _e._events[3].enabled && (canReachEvent(_e._events[3], pp, pyaw) || canReachEvent(leverReach, pp, pyaw));
	const bool reach4 = _e._events[4].enabled && canReachEvent(_e._events[4], pp, pyaw, 55.0f);

	if (_e._progress.campaign.get(1, 193)) {
		if (reach3)
			return runGeneratorLever();
	} else if (reach1 || reach3 || reach4) {
		if (reach3 && d3Sq < 0.64f && d3Sq < d1Sq)
			return runGeneratorLever();
		if (reach1 && d1Sq < 0.64f && d1Sq <= d3Sq)
			return runInspectBox();
		if (reach4 && d4Sq < 36.0f && d4Sq < d1Sq && d4Sq < d3Sq) {
			if (_e._progress.campaign.get(1, 192))
				return triggerR412PushBox();
			return runInspectBox();
		}
		if (reach4 && _e._progress.campaign.get(1, 192) && !_e._progress.campaign.get(1, 194))
			return triggerR412PushBox();
		if (reach1)
			return runInspectBox();
		if (reach3)
			return runGeneratorLever();
	}

	// Physical 3D lever ido137 position fallback after (1, 192) disables AEV[2].
	if (_e._progress.campaign.get(1, 192)) {
		RoomEvent physLever = _e._events[2];
		physLever.enabled = true;
		if (canReachEvent(physLever, pp, pyaw))
			return runGeneratorLever();
	}

	// AEV[0]: step-down / step-up helper between catwalk Y=200 and pit edge Y=100
	if (pp.y() >= 150.0f && _e._events[0].enabled && canReachEvent(_e._events[0], pp, pyaw)) {
		const Math::Vector3d candidates[] = {
			Math::Vector3d(-235.0f, 100.0f, 700.0f),
			Math::Vector3d(-210.0f, 100.0f, 695.0f),
			Math::Vector3d(-185.0f, 100.0f, 690.0f)
		};
		Math::Vector3d dest = candidates[0];
		for (uint i = 0; i < ARRAYSIZE(candidates); ++i) {
			float g = 100.0f;
			if (floorHeight(_e._collisionMesh, candidates[i].x(), candidates[i].z(), 100.0f, 60.0f, 60.0f, g)) {
				dest = candidates[i];
				dest.y() = g;
				break;
			}
		}
		moveInRoom(_e._collisionMesh, dest, Math::Vector3d(0.0f, 0.0f, 0.0f));
		_e._playerPosition = dest;
		_e._playerYaw = 1.57079637f;
		if (_e._automaticCamera) {
			const uint cut = uint(selectCamera(_e._cameraRegions, _e._playerPosition, int(_e._cameraIndex)));
			if (cut != _e._cameraIndex && cut < _e._cameras.size())
				_e.loadBackground(cut);
		}
		return _e.updatePose();
	}
	if (pp.y() < 150.0f && _e._events[0].enabled) {
		RoomEvent pitStepUp = _e._events[0];
		pitStepUp.floor = 2;
		pitStepUp.height = 2;
		if (canReachEvent(pitStepUp, pp, pyaw, 65.0f)) {
			const Math::Vector3d candidates[] = {
				Math::Vector3d(-345.0f, 200.0f, 725.0f),
				Math::Vector3d(-331.8f, 200.0f, 736.3f)
			};
			Math::Vector3d dest = candidates[0];
			for (uint i = 0; i < ARRAYSIZE(candidates); ++i) {
				float g = 200.0f;
				if (floorHeight(_e._collisionMesh, candidates[i].x(), candidates[i].z(), 200.0f, 60.0f, 60.0f, g)) {
					dest = candidates[i];
					dest.y() = g;
					break;
				}
			}
			moveInRoom(_e._collisionMesh, dest, Math::Vector3d(0.0f, 0.0f, 0.0f));
			_e._playerPosition = dest;
			_e._playerYaw = -1.57079637f;
			if (_e._automaticCamera) {
				const uint cut = uint(selectCamera(_e._cameraRegions, _e._playerPosition, int(_e._cameraIndex)));
				if (cut != _e._cameraIndex && cut < _e._cameras.size())
					_e.loadBackground(cut);
			}
			return _e.updatePose();
		}
	}

	return false;
}

// ---------------------------------------------------------------------------
// Top-Level Dispatchers: update, interact, dialog, handleKey, draw, combat
// ---------------------------------------------------------------------------
bool ResidenceAquaOwner::update(uint32 elapsed) {
	if (!eligible(elapsed))
		return false;
	const float units = MIN<uint32>(elapsed, 100) * 0.03f;
	switch (_room) {
	case 0x07: return update407(units);
	case 0x0e: return update40e(units);
	case 0x10: return update410(units);
	case 0x11: return update411(units);
	case 0x12: return update412(units);
	default: return false;
	}
}

bool ResidenceAquaOwner::interact() {
	if (busy() || !_e._dialogPages.empty())
		return false;
	const int curEv = _e.currentInteraction();
	if (curEv >= 0) {
		for (uint pIdx = 0; pIdx < _e._pickups.size(); ++pIdx) {
			const RoomPickup &pk = _e._pickups[pIdx];
			if (pk.event == uint(curEv) && pk.item <= Inventory::kMaxItem && pickupAvailable(pk, _e._progress))
				return false;
		}
	}
	switch (_room) {
	case 0x07: return interact407();
	case 0x11: return interact411();
	case 0x12: return interact412();
	default: return false;
	}
}

bool ResidenceAquaOwner::dialog(bool accept) {
	if (_pendingPrompt == kPromptNone)
		return false;

	const PendingPrompt prompt = _pendingPrompt;
	_pendingPrompt = kPromptNone;
	_e._dialogPages.clear();
	_e._dialogPage = 0;

	switch (prompt) {
	case kPromptAquaMap: {
		if (!accept)
			return true;
		_e._progress.campaign.set(3, 472);
		_e._mapData.revealMapItem(308, _e._progress.campaign);
		if (_e._events.size() > 16)
			_e._events[16].enabled = false;
		_e._staticRaster.clear();
		if (_e._sound)
			_e._sound->pickup();
		const GameMessage *notice = findMessageById(_e._itemMessages, 57);
		if (notice)
			_e.showMessage(sanitizeMessageText(notice->text, false), false);
		return true;
	}

	case kPromptDrainStart: {
		if (!accept)
			return true;
		_puzzleState = 1;
		_emergencyActive = true;
		_emergencyStage = 0;
		_emergencyTicks = 0.0f;
		_e._progress.campaign.set(4, 42, false);
		if (_e._doors.size() > 1)
			_e._doors[1].enabled = false;
		remapRoomCameraRegions();
		showCombinedRoomMessages(50, 51);
		return true;
	}

	case kPromptSafety1: {
		if (!accept)
			return true;
		_puzzleState = 2;
		showRoomMessage(6, false);
		return true;
	}

	case kPromptShelterJam: {
		if (!accept)
			return true;
		_puzzleState = 3;
		if (_shutterProp.loaded && !_shutterProp.motions.empty()) {
			_shutterProp.motion = MIN<uint>(1, _shutterProp.motions.size() - 1);
			const uint maxF = _shutterProp.motions[_shutterProp.motion].frames;
			_shutterProp.frame = maxF > 1 ? float(maxF / 2) : 0.0f;
			poseProp(_shutterProp);
		}
		showRoomMessage(19, false);
		return true;
	}

	case kPromptValveOpenMenu: {
		_savedCut = _e._cameraIndex;
		_valveCursor = 0;
		_valveMenuOpen = true;
		return true;
	}

	case kPromptSafety2: {
		if (!accept)
			return true;
		_puzzleState = 5;
		showRoomMessage(6, false);
		return true;
	}

	case kPromptShelterClose: {
		if (!accept)
			return true;
		_puzzleState = 6;
		_emergencyActive = false;
		if (_shutterProp.loaded && !_shutterProp.motions.empty()) {
			const uint lastClip = _shutterProp.motions.size() - 1;
			_shutterProp.motion = lastClip;
			const uint maxF = _shutterProp.motions[lastClip].frames;
			_shutterProp.frame = maxF > 0 ? float(maxF - 1) : 0.0f;
			poseProp(_shutterProp);
		}
		if (_e._sound)
			_e._sound->cabinEncounterSound(1, 0x14, _e._status);
		return true;
	}

	case kPromptDrainFinish: {
		if (!accept)
			return true;
		_drained = true;
		_puzzleState = 7;
		_emergencyActive = false;
		_emergencyStage = 0;
		_emergencyTicks = 0.0f;
		_e._progress.campaign.set(1, 320);
		_e._progress.campaign.set(4, 73);
		_e._progress.campaign.set(4, 42);
		if (_e._doors.size() >= 2) {
			_e._doors[0].enabled = true;
			_e._doors[1].enabled = true;
		}
		if (_e._events.size() > 7) {
			_e._events[5].enabled = false;
			_e._events[7].enabled = false;
		}
		for (uint i = 0; i < _actors.size(); ++i)
			_actors[i].visible = false;
		remapRoomCameraRegions();
		_e.refreshCurrentRoomMapLayout();
		showRoomMessage(14, false);
		return true;
	}

	case kPromptR412RestoreCut: {
		restoreInspectCamera();
		return true;
	}

	case kPromptR412LeverDown: {
		if (!accept) {
			restoreInspectCamera();
			return true;
		}
		_e._progress.campaign.set(1, 194);
		if (_e._progress.campaign.get(1, 193)) {
			// Electrocute Neptune 640 in the flooded tank!
			_e._progress.campaign.set(2, 640);
			_e._progress.campaign.set(1, 195);
			for (uint i = 0; i < _actors.size(); ++i) {
				if (_actors[i].present && _actors[i].kind == kActorNeptune) {
					_actors[i].actor.health = 0;
					_actors[i].actor.position = Math::Vector3d(-15.6f, 100.0f, 862.9f);
					_actors[i].actor.motion = firstValidClip(_neptuneModel, 17);
					const uint maxF = _neptuneModel.motions[_actors[i].actor.motion].frames;
					_actors[i].actor.frame = maxF > 0 ? float(maxF - 1) : 0.0f;
					poseOwnedEnemy(_actors[i]);
				}
			}
			if (5 < _e._cameras.size())
				_e.loadBackground(5);
			_electrocuteFlashTimer = 30.0f;
			if (_e._sound)
				_e._sound->cabinEncounterSound(1, 0x14, _e._status);
		} else {
			restoreInspectCamera();
		}
		return true;
	}

	case kPromptR412LeverUp: {
		if (accept)
			_e._progress.campaign.set(1, 194, false);
		restoreInspectCamera();
		return true;
	}

	default:
		return false;
	}
}

bool ResidenceAquaOwner::handleKey(Common::KeyCode key, bool pressed, bool repeat) {
	if (!_valveMenuOpen)
		return false;
	if (!pressed || repeat)
		return true;

	if (key == Common::KEYCODE_ESCAPE || key == Common::KEYCODE_BACKSPACE) {
		_valveMenuOpen = false;
		return true;
	}
	if (key == Common::KEYCODE_UP || key == Common::KEYCODE_w ||
	    key == Common::KEYCODE_LEFT || key == Common::KEYCODE_a) {
		_valveCursor = (_valveCursor + 3) % 4;
		return true;
	}
	if (key == Common::KEYCODE_DOWN || key == Common::KEYCODE_s ||
	    key == Common::KEYCODE_RIGHT || key == Common::KEYCODE_d) {
		_valveCursor = (_valveCursor + 1) % 4;
		return true;
	}
	if (key >= Common::KEYCODE_0 && key <= Common::KEYCODE_3) {
		_valveCursor = uint(key - Common::KEYCODE_0);
		return true;
	}
	if (key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER || key == Common::KEYCODE_SPACE) {
		_valveMenuOpen = false;
		if (_valveCursor == 0)
			return true;
		if (_valveCursor == _targetValve + 1) {
			_puzzleState = 4;
			if (_e._sound)
				_e._sound->cabinEncounterSound(1, 0x14, _e._status);
		} else {
			showRoomMessage(37, false);
		}
		return true;
	}
	return true;
}

void ResidenceAquaOwner::draw(Graphics::Surface &surface, const RoomProjection &projection,
		Common::Array<float> &depth, const ActorFlash &flash) {
	if (_e._customRoom || _e._stage != 4 || _e._room != _room)
		return;

	RoomDiffuseLighting lighting;
	const bool hasLight = !_e._roomGeometry.lights.empty() &&
		prepareRoomDiffuseLighting(_e._roomGeometry, flash.roomCut, flash.lightGroup, lighting, _e._status);

	const auto drawProp = [&](const PropActor &prop) {
		if (!prop.loaded || !prop.visible || prop.pose.empty())
			return;
		if (hasLight) {
			drawRoomModelBanded(surface, prop.model, projection, prop.position, prop.yaw,
			                    depth, prop.pose, prop.normals, lighting, flash);
		} else {
			drawPlayer(surface, prop.model.mesh, projection, prop.position, prop.yaw, depth,
			           _e._showTextures ? &prop.model.materials : nullptr,
			           _e._showTextures ? &prop.model.textures : nullptr,
			           &prop.pose, &flash, &prop.normals);
		}
	};

	if (_room == 0x07)
		drawProp(_stallDoor);
	else if (_room == 0x11)
		drawProp(_shutterProp);
	else if (_room == 0x12) {
		for (uint i = 0; i < 3; ++i)
			drawProp(_r412Props[i]);
	}

	for (uint i = 0; i < _actors.size(); ++i) {
		const OwnedEnemy &oe = _actors[i];
		if (!oe.present || !oe.visible || oe.actor.pose.empty())
			continue;
		const EnemyModel *m = modelForSlot(oe.modelSlot);
		if (!m)
			continue;
		if (oe.kind == kActorZombie) {
			drawPlayer(surface, m->mesh, projection, oe.actor.position, oe.actor.yaw, depth,
			           _e._showTextures ? &m->materials : nullptr,
			           _e._showTextures ? &m->textures : nullptr,
			           &oe.actor.pose, &flash, &oe.actor.normalPose, nullptr,
			           uint64(1) << 2, hasLight ? &lighting : nullptr);
		} else if (hasLight) {
			SceneActorModel wrap;
			wrap.mesh = m->mesh;
			wrap.materials = m->materials;
			wrap.textures = m->textures;
			drawRoomModelBanded(surface, wrap, projection, oe.actor.position, oe.actor.yaw,
			                    depth, oe.actor.pose, oe.actor.normalPose, lighting, flash);
		} else {
			drawPlayer(surface, m->mesh, projection, oe.actor.position, oe.actor.yaw, depth,
			           _e._showTextures ? &m->materials : nullptr,
			           _e._showTextures ? &m->textures : nullptr,
			           &oe.actor.pose, &flash, &oe.actor.normalPose);
		}
	}
}

void ResidenceAquaOwner::drawOverlay(Graphics::Surface &screen) const {
	if (_e._customRoom || _e._stage != 4 || _e._room != _room)
		return;

	// Emergency red alarm tint in r411 while Neptune countdown is active
	if (_room == 0x11 && _emergencyActive && _puzzleState >= 1 && _puzzleState <= 5) {
		const float pulse = 0.5f + 0.5f * sinf(_alarmPulse);
		const int boost = 14 + int(_emergencyStage * 6) + int(pulse * 18.0f);
		for (int y = 0; y < screen.h; ++y) {
			for (int x = 0; x < screen.w; ++x) {
				byte r, g, b;
				screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(x, y)), r, g, b);
				const int nr = MIN<int>(255, int(r) + boost);
				const int ng = int(g) * 232 / 255;
				const int nb = int(b) * 232 / 255;
				WRITE_UINT32(screen.getBasePtr(x, y), screen.format.RGBToColor(nr, ng, nb));
			}
		}
	}

	// Electrocution blue-white flash in r412
	if (_room == 0x12 && _electrocuteFlashTimer > 16.0f) {
		const int boost = int((_electrocuteFlashTimer - 16.0f) * 5.0f);
		for (int y = 0; y < screen.h; ++y) {
			for (int x = 0; x < screen.w; ++x) {
				byte r, g, b;
				screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(x, y)), r, g, b);
				WRITE_UINT32(screen.getBasePtr(x, y), screen.format.RGBToColor(
					MIN<int>(255, int(r) + boost / 2),
					MIN<int>(255, int(g) + boost),
					MIN<int>(255, int(b) + boost)));
			}
		}
	}

	if (!_valveMenuOpen)
		return;

	const float uiScale = screen.w / 800.0f;
	const auto sc = [&](int v) { return int(roundf(v * uiScale)); };
	const int boxW = sc(480), boxH = sc(195);
	const int left = (screen.w - boxW) / 2, top = (screen.h - boxH) / 2;
	for (int y = MAX(0, top); y < MIN<int>(screen.h, top + boxH); ++y) {
		for (int x = MAX(0, left); x < MIN<int>(screen.w, left + boxW); ++x) {
			byte r, g, b;
			screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(x, y)), r, g, b);
			WRITE_UINT32(screen.getBasePtr(x, y), screen.format.RGBToColor(r * 65 / 255, g * 70 / 255, b * 76 / 255));
		}
	}

	const uint32 white = screen.format.RGBToColor(215, 220, 224);
	const uint32 green = screen.format.RGBToColor(115, 225, 170);
	const uint32 amber = screen.format.RGBToColor(240, 195, 95);
	_e._dialogFont.drawString(&screen, Common::U32String("OIL PRESSURE VALVE SELECTOR"),
	                          left + sc(24), top + sc(16), boxW - sc(48), white);

	static const char *const kOptions[4] = {
		"Cancel",
		"Valve 1",
		"Valve 2",
		"Valve 3"
	};
	for (uint i = 0; i < 4; ++i) {
		const Common::String line = Common::String::format("%s %s", _valveCursor == i ? ">" : " ", kOptions[i]);
		_e._dialogFont.drawString(&screen, Common::U32String(line),
		                          left + sc(44), top + sc(50 + int(i) * 26), boxW - sc(88),
		                          _valveCursor == i ? amber : white);
	}
	_e._dialogFont.drawString(&screen, Common::U32String("Up/Down or 0-3: select   Enter: confirm   Esc: cancel"),
	                          left + sc(20), top + sc(162), boxW - sc(40), green);
}

uint ResidenceAquaOwner::targetCount() const {
	return _actors.size();
}

void ResidenceAquaOwner::collectTargets(Common::Array<KnifeTarget> &targets, uint baseActor) const {
	if (_e._customRoom || _e._stage != 4 || _e._room != _room)
		return;
	for (uint i = 0; i < _actors.size(); ++i) {
		const OwnedEnemy &oe = _actors[i];
		if (!oe.present || !oe.visible || !oe.targetable || oe.actor.health == 0)
			continue;
		KnifeTarget t;
		t.actor = baseActor + i;
		t.position = oe.actor.position;
		if (oe.kind == kActorZombie) {
			KnifeCapsule cap;
			cap.bottom = oe.actor.position + Math::Vector3d(0.0f, 15.0f, 0.0f);
			cap.radius = 36.0f;
			cap.height = 155.0f;
			t.capsules.push_back(cap);
		} else {
			KnifeCapsule lowCap;
			lowCap.bottom = oe.actor.position + Math::Vector3d(0.0f, 12.0f, 0.0f);
			lowCap.radius = 58.0f;
			lowCap.height = 56.0f;
			t.capsules.push_back(lowCap);

			KnifeCapsule midCap;
			midCap.bottom = oe.actor.position + Math::Vector3d(0.0f, 35.0f, 0.0f);
			midCap.radius = 55.0f;
			midCap.height = 85.0f;
			t.capsules.push_back(midCap);
		}
		targets.push_back(t);
	}
}

bool ResidenceAquaOwner::hitTarget(uint relativeIndex, uint weaponClass) {
	if (relativeIndex >= _actors.size())
		return false;
	OwnedEnemy &oe = _actors[relativeIndex];
	if (!oe.present || !oe.visible || !oe.targetable || oe.actor.health == 0)
		return false;

	if (oe.kind == kActorSharkBeached) {
		oe.actor.health = 0;
		oe.targetable = false;
		if (oe.actor.persistentId < 1024)
			_e._progress.campaign.set(2, oe.actor.persistentId);
		if (_sharkModelLoaded) {
			oe.actor.motion = firstValidClip(_sharkModel, 6);
			oe.actor.frame = 0.0f;
			poseOwnedEnemy(oe);
		}
		return true;
	}

	const uint dmg = (oe.kind == kActorZombie)
		? weaponDamageForZombie(weaponClass)
		: weaponDamageForShark(weaponClass);

	if (oe.actor.health <= dmg) {
		oe.actor.health = 0;
		oe.targetable = false;
		if (oe.actor.persistentId < 1024)
			_e._progress.campaign.set(2, oe.actor.persistentId);
		if (oe.kind == kActorZombie && _zombieModelLoaded) {
			oe.actor.motion = firstValidClip(_zombieModel, 22);
			oe.actor.frame = 0.0f;
		} else if (_sharkModelLoaded) {
			oe.actor.motion = firstValidClip(_sharkModel, 30);
			oe.actor.frame = 0.0f;
		}
	} else {
		oe.actor.health -= dmg;
		oe.recoilTimer = 12.0f;
		if (oe.kind == kActorZombie && _zombieModelLoaded) {
			oe.actor.motion = firstValidClip(_zombieModel, 30);
			oe.actor.frame = 0.0f;
		}
	}
	poseOwnedEnemy(oe);
	return true;
}

} // namespace HD
} // namespace Reevengi
