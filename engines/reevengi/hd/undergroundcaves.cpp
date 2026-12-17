/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "engines/reevengi/hd/undergroundcaves.h"
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "engines/reevengi/hd/collision.h"
#include "engines/reevengi/hd/combat.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/roomgeometry.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/system.h"
#include "math/quat.h"
#include <cmath>

namespace Reevengi {
namespace HD {

namespace {

enum {
	kFlagR307WallOpen        = 270,
	kFlagR309ShaftInserted   = 271,
	kFlagR309PowerRestored   = 272,
	kFlagR30aEnricoSceneDone = 274,
	kFlagCaveHuntersArmed    = 275,
	kFlagR30bFlamethrowerOff = 276,
	kFlagR30bBoulderRolled   = 277,
	kFlagR30cWebsCleared     = 278,
	kFlagR30dFlamethrowerSet = 279,
	kFlagR30fTurntableBit0   = 280,
	kFlagR30fTurntableBit1   = 281,
	kFlagR30fBoulderRolled   = 282,
	kFlagR306StatueSolved    = 283,
	kFlagR318CrateSent       = 284,
	kFlagR316CrateCompacted  = 285,
	kFlagR317DoorUnlocked    = 286,
	kFlagR319HatchUnlocked   = 287,
	kFlagR106CrestFirst      = 288,
	kFlagR106CrestSecond     = 289,
	kFlagR315EntrySceneDone  = 290,
	kFlagR315Pillar0         = 291,
	kFlagR315Pillar1         = 292,
	kFlagR315Pillar2         = 293,
	kFlagR315Pillar3         = 294,
	kFlagR315CoffinOpened    = 295
};

float wrapAngle(float angle) {
	while (angle > float(M_PI))
		angle -= float(M_PI * 2.0);
	while (angle < -float(M_PI))
		angle += float(M_PI * 2.0);
	return angle;
}

float stepTowardAngle(float current, float target, float maxStep) {
	const float diff = wrapAngle(target - current);
	if (fabsf(diff) <= maxStep)
		return target;
	return wrapAngle(current + (diff > 0.f ? maxStep : -maxStep));
}

Math::Vector3d eventCenter(const RoomEvent &ev, float yOffset = 0.f) {
	Math::Vector3d c(0.f, ev.floor * 50.f + yOffset, 0.f);
	if (!ev.polygon.empty()) {
		const float inv = 1.f / float(ev.polygon.size());
		for (uint i = 0; i < ev.polygon.size(); ++i) {
			c.x() += ev.polygon[i].getX() * inv;
			c.z() += ev.polygon[i].getY() * inv;
		}
	}
	return c;
}

bool nearEventOrInside(const RoomEvent &ev, const Math::Vector3d &pos, float yaw, float reach = 70.f) {
	if (!ev.enabled)
		return false;
	if (canReachEvent(ev, pos, yaw, reach))
		return true;
	if (!ev.polygon.empty() && insidePolygon(ev.polygon, pos.x(), pos.z())) {
		if (!ev.height)
			return true;
		const int band = int(pos.y() * 0.02f + 0.125f);
		if (band >= ev.floor - 1 && band <= ev.floor + int(ev.height) + 1)
			return true;
	}
	return false;
}

bool validHexTag(const Common::String &tag) {
	if (!tag.hasPrefix("COL ") || tag.size() != 12)
		return false;
	for (uint i = 4; i < tag.size(); ++i) {
		const char c = tag[i];
		if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')))
			return false;
	}
	return true;
}

Common::String sanitizeRoomMessage(const Common::String &raw, bool keepChoice) {
	Common::String out;
	for (uint i = 0; i < raw.size(); ++i) {
		if (raw[i] == '<') {
			uint end = i + 1;
			while (end < raw.size() && raw[end] != '>')
				++end;
			if (end >= raw.size())
				break;
			const Common::String tag(raw.c_str() + i + 1, raw.c_str() + end);
			if (tag == "PAGE" || tag == "OC" || tag == "CNTR" || tag == "/CNTR" ||
			    tag.hasPrefix("CUT ") || tag.hasPrefix("F ") || validHexTag(tag)) {
				out += '<';
				out += tag;
				out += '>';
			}
			i = end;
		} else if (raw[i] != '\r') {
			out += raw[i];
		}
	}
	out.trim();
	if (out.empty())
		out = "...";
	if (keepChoice)
		out += "<YN>";
	return out;
}

bool readArcEntry(Common::SeekableReadStream &file, const ArcIndex &arc, const Common::String &path, uint32 type, Common::Array<byte> &data, Common::String &error) {
	for (uint i = 0; i < arc.entries().size(); ++i) {
		if (arc.entries()[i].path == path && (!type || arc.entries()[i].type == type))
			return arc.readEntry(file, i, data, error);
	}
	error = "Missing archive entry: " + path;
	return false;
}

bool poseCaveProp(Common::SeekableReadStream *file, const ArcIndex *arc, const char *resource, bool externalArc, const char *arcPath, UndergroundCavesOwner::PropActor &out, Common::String &error) {
	if (resource) {
		if (externalArc && arcPath) {
			Common::File extFile;
			ArcIndex extArc;
			if (!extFile.open(Common::FSNode(ConfMan.getPath("path").join(arcPath))) || !extArc.load(extFile, error))
				return false;
			if (!loadSceneActorModel(extFile, extArc, resource, out.model, error))
				return false;
		} else if (file && arc) {
			if (!loadSceneActorModel(*file, *arc, resource, out.model, error))
				return false;
		}
	}
	if (out.model.mesh.vertices.empty())
		return true;
	SceneActorTransform xf;
	xf.position = out.position;
	const float sx = sinf(out.euler.x()), cx = cosf(out.euler.x());
	const float sy = sinf(out.euler.y()), cy = cosf(out.euler.y());
	const float sz = sinf(out.euler.z()), cz = cosf(out.euler.z());
	Math::Matrix4 rot;
	rot.setToIdentity();
	rot(0, 0) = cy * cz + sy * sx * sz; rot(0, 1) = -cy * sz + sy * sx * cz; rot(0, 2) = sy * cx;
	rot(1, 0) = cx * sz;                rot(1, 1) = cx * cz;                 rot(1, 2) = -sx;
	rot(2, 0) = -sy * cz + cy * sx * sz; rot(2, 1) = sy * sz + cy * sx * cz; rot(2, 2) = cy * cx;
	const Math::Quaternion q(rot);
	xf.rotation = Math::Vector4d(q.x(), q.y(), q.z(), q.w());
	SceneActorRoot root;
	MotionClip absent;
	if (!poseSceneActor(out.model, absent, 0.f, root, xf, out.pose, error, nullptr, &out.normals))
		return false;
	out.loaded = true;
	return true;
}

uint caveWeaponDamage(uint weaponClass, UndergroundCavesOwner::EnemyKind kind) {
	const bool spider = (kind == UndergroundCavesOwner::kCaveEnemyWebSpinner || kind == UndergroundCavesOwner::kCaveEnemyBlackTiger);
	switch (weaponClass) {
	case 1: return 115;
	case 2: return 155;
	case 3: return 1250;
	case 4: return 460;
	case 5:
	case 6: return spider ? 340 : 210;
	case 7: return 5000;
	case 8: return 620;
	case 9: return 920;
	case 10: return spider ? 1550 : 1150;
	case 11: return kind == UndergroundCavesOwner::kCaveEnemyHunter ? 1450 : 950;
	case 12: return 2500;
	case 13: return 210;
	case 14: return 2500;
	case 16: return 650;
	default: return 180;
	}
}

uint r30fTurntableStep(const CampaignFlags &flags) {
	return (flags.get(1, kFlagR30fTurntableBit0) ? 1U : 0U) |
	       (flags.get(1, kFlagR30fTurntableBit1) ? 2U : 0U);
}

void setR30fTurntableStep(CampaignFlags &flags, uint step) {
	flags.set(1, kFlagR30fTurntableBit0, (step & 1U) != 0);
	flags.set(1, kFlagR30fTurntableBit1, (step & 2U) != 0);
}

} // namespace

UndergroundCavesOwner::UndergroundCavesOwner(ProbeEngine &e) : _e(e) {}

UndergroundCavesOwner::~UndergroundCavesOwner() {}

bool UndergroundCavesOwner::handlesRoom(uint stage, uint room) {
	if (stage == 1)
		return room == 0x06;
	if (stage == 3) {
		return room == 0x05 || room == 0x06 || room == 0x07 || room == 0x08 || room == 0x09 ||
		       room == 0x0a || room == 0x0b || room == 0x0c || room == 0x0d || room == 0x0f ||
		       room == 0x15 || room == 0x16 || room == 0x17 || room == 0x18 || room == 0x19 ||
		       room == 0x1a;
	}
	return false;
}

bool UndergroundCavesOwner::eligible(uint32 elapsed) const {
	const ProbeEngine &e = _e;
	return elapsed && _loaded && !_failed && !e._customRoom && e._stage == _stage && e._room == _room &&
	       e._progress.health && !e._paused && !e._focusPaused && !e._gameMenuOpen &&
	       !e._inventoryOpen && !e._examineOpen && !e._filesOpen && !e._boxOpen && !e._mapOpen &&
	       e._saveMenuMode == ProbeEngine::kSaveMenuNone && !e._doorTransition.active();
}

bool UndergroundCavesOwner::consumeInventoryItem(uint item) {
	for (uint i = 0; i < _e._progress.inventory.capacity; ++i) {
		if (_e._progress.inventory.slots[i].item == item) {
			if (!_e._progress.inventory.remove(i, 1))
				return false;
			if (_e._progress.equippedWeapon == item && !_e._progress.inventory.count(item))
				_e._progress.equippedWeapon = 0;
			return true;
		}
	}
	return false;
}

int UndergroundCavesOwner::findDoorToRoom(uint dstStage, uint dstRoom) const {
	for (uint i = 0; i < _e._doors.size(); ++i) {
		if (_e._doors[i].stage == dstStage && _e._doors[i].room == dstRoom)
			return int(i);
	}
	return -1;
}

void UndergroundCavesOwner::setDoorEnabledToRoom(uint dstStage, uint dstRoom, bool enabled) {
	for (uint i = 0; i < _e._doors.size(); ++i) {
		if (_e._doors[i].stage == dstStage && _e._doors[i].room == dstRoom)
			_e._doors[i].enabled = enabled;
	}
}

void UndergroundCavesOwner::rebuildAuxCollision(const char *auxSbcPath, bool includeAux) {
	SceneMesh next = _baseCollision;
	next.triangles.clear();
	for (uint i = 0; i < _baseCollision.triangles.size(); ++i) {
		if (collisionAttributeMatches(0x200, _baseCollision.triangles[i].collisionFlags))
			next.triangles.push_back(_baseCollision.triangles[i]);
	}
	if (includeAux && auxSbcPath) {
		Common::Array<byte> data;
		SceneMesh aux;
		if (readArcEntry(_e._file, _e._archive, auxSbcPath, 0x51fc779f, data, _e._status) &&
		    decodeCollisionMesh(data, aux, _e._status)) {
			const uint base = next.vertices.size();
			for (uint i = 0; i < aux.vertices.size(); ++i)
				next.vertices.push_back(aux.vertices[i]);
			for (uint i = 0; i < aux.triangles.size(); ++i) {
				SceneTriangle tri = aux.triangles[i];
				if (!collisionAttributeMatches(0x200, tri.collisionFlags))
					continue;
				for (uint v = 0; v < 3; ++v)
					tri.vertex[v] += base;
				next.triangles.push_back(tri);
			}
			for (uint a = 0; a < 3; ++a) {
				next.minimum.getData()[a] = MIN(next.minimum.getData()[a], aux.minimum.getData()[a]);
				next.maximum.getData()[a] = MAX(next.maximum.getData()[a], aux.maximum.getData()[a]);
			}
		}
	}
	_e._collisionMesh = next;
}

int UndergroundCavesOwner::ensureEnemyModel(const char *arcPath, const char *modelPath, const char *motionPath, const Common::Array<uint> &groups) {
	for (uint i = 0; i < _enemyModels.size(); ++i) {
		if (_enemyModels[i].name == modelPath)
			return int(i);
	}
	Common::File f;
	ArcIndex arc;
	if (!f.open(Common::FSNode(ConfMan.getPath("path").join(arcPath))) || !arc.load(f, _e._status))
		return -1;
	Common::Array<byte> modelBytes, motionBytes;
	if (!readArcEntry(f, arc, modelPath, 0x58a15856, modelBytes, _e._status))
		return -1;
	if (!readArcEntry(f, arc, motionPath, 0x76820d81, motionBytes, _e._status))
		return -1;
	EnemyModel parsed;
	parsed.name = modelPath;
	const Common::Array<uint> *groupPtr = groups.empty() ? nullptr : &groups;
	if (!decodePlayerMesh(modelBytes, parsed.mesh, _e._status, groupPtr) ||
	    !decodeSkeleton(modelBytes, parsed.bones, _e._status) ||
	    !decodeMotions(motionBytes, parsed.motions, _e._status) ||
	    !loadModelMaterials(f, arc, modelPath, parsed.mesh.materialNames, parsed.materials, parsed.textures, _e._status))
		return -1;
	_enemyModels.push_back(parsed);
	return int(_enemyModels.size() - 1);
}

bool UndergroundCavesOwner::spawnEnemy(EnemyKind kind, int modelIdx, uint persistentId, const Math::Vector3d &pos, float yaw, float scale, uint hp, bool invulnerable) {
	if (modelIdx < 0 || uint(modelIdx) >= _enemyModels.size())
		return false;
	const ProgressState &st = _loading ? *_loading : _e._progress;
	if (!invulnerable && persistentId < 1024 && st.campaign.get(2, persistentId))
		return true;
	CustomEnemy ce;
	ce.kind = kind;
	ce.modelIndex = uint(modelIdx);
	ce.persistentId = persistentId;
	ce.health = ce.maxHealth = hp;
	ce.invulnerable = invulnerable;
	ce.position = pos;
	float fy = pos.y();
	if (floorHeight(_e._collisionMesh, pos.x(), pos.z(), pos.y(), 90.f, 140.f, fy))
		ce.position.y() = fy;
	ce.yaw = yaw;
	ce.scale = scale;
	ce.motion = 0;
	ce.frame = 0.f;
	ce.state = 0;
	ce.active = true;

	EnemyActor scratch;
	scratch.model = ce.modelIndex;
	scratch.motion = ce.motion;
	scratch.frame = ce.frame;
	scratch.scale = ce.scale;
	if (!poseEnemy(_enemyModels[ce.modelIndex], scratch, _e._status))
		return false;
	ce.pose = scratch.pose;
	ce.normals = scratch.normalPose;
	_customEnemies.push_back(ce);
	return true;
}

void UndergroundCavesOwner::damagePlayer(uint amount, bool tryPoison50, bool tryPoison35) {
	if (!_e._progress.health || _e._playerDamage.invulnerability > 0.f)
		return;
	if (amount >= _e._progress.health)
		_e._progress.health = 0;
	else
		_e._progress.health -= amount;
	if (_e._progress.health > 0) {
		if (tryPoison50 && !(_e._progress.poisonFlags & 1)) {
			if ((_e._campaignRandom.next() & 1) != 0)
				_e._progress.poisonFlags |= 1;
		} else if (tryPoison35 && !(_e._progress.poisonFlags & 1)) {
			if ((_e._campaignRandom.next() % 100) < 35)
				_e._progress.poisonFlags |= 1;
		}
		_e._playerDamage.reaction = 0;
		_e._playerDamage.frame = 0.f;
		_e._playerDamage.invulnerability = 42.f;
	}
	if (_e._sound)
		_e._sound->playerCombatCue(playerPainCue(_e._campaignRandom));
}

void UndergroundCavesOwner::updateCustomEnemies(float units, uint32 elapsed) {
	if (!elapsed || _customEnemies.empty() || !_e._dialogPages.empty() || _r309KeypadOpen)
		return;
	for (uint i = 0; i < _customEnemies.size(); ++i) {
		CustomEnemy &ce = _customEnemies[i];
		if (!ce.active || ce.state == 6 || ce.modelIndex >= _enemyModels.size())
			continue;
		const EnemyModel &mdl = _enemyModels[ce.modelIndex];
		if (mdl.motions.empty())
			continue;

		if (ce.attackCooldown > 0.f)
			ce.attackCooldown = MAX(0.f, ce.attackCooldown - units);

		const Math::Vector3d toPlayer = _e._playerPosition - ce.position;
		const float distXZ = sqrtf(toPlayer.x() * toPlayer.x() + toPlayer.z() * toPlayer.z());
		const float dy = fabsf(toPlayer.y() - ce.position.y());
		const float desiredYaw = atan2f(toPlayer.x(), toPlayer.z());

		uint idleClip = 0, moveClip = 1, attackClip = 4, leapClip = 6, recoilClip = 8, deathClip = 10;
		float moveSpeed = 3.2f, radius = 24.f, attackRange = 98.f;
		if (ce.kind == kCaveEnemyAdder) {
			idleClip = 0; moveClip = 1; attackClip = 4; recoilClip = 10; deathClip = 12;
			moveSpeed = 3.9f; radius = 14.f; attackRange = 80.f;
		} else if (ce.kind == kCaveEnemyHunter) {
			idleClip = 0; moveClip = 2; attackClip = 4; leapClip = 6; recoilClip = 8; deathClip = 10;
			moveSpeed = 4.9f; radius = 26.f; attackRange = 112.f;
		} else if (ce.kind == kCaveEnemyWebSpinner) {
			idleClip = 0; moveClip = 1; attackClip = 7; recoilClip = 10; deathClip = 12;
			moveSpeed = 2.8f; radius = 28.f; attackRange = 108.f;
		} else if (ce.kind == kCaveEnemyBlackTiger) {
			idleClip = 0; moveClip = 1; attackClip = 7; recoilClip = 10; deathClip = 12;
			moveSpeed = 3.3f; radius = 44.f; attackRange = 150.f;
		} else if (ce.kind == kCaveEnemyLisa) {
			idleClip = 0; moveClip = 4; attackClip = 6; recoilClip = 8; deathClip = 8;
			moveSpeed = 2.45f; radius = 28.f; attackRange = 122.f;
		}
		if (moveClip >= mdl.motions.size() || !mdl.motions[moveClip].frames) moveClip = 0;
		if (attackClip >= mdl.motions.size() || !mdl.motions[attackClip].frames) attackClip = moveClip;
		if (leapClip >= mdl.motions.size() || !mdl.motions[leapClip].frames) leapClip = attackClip;
		if (recoilClip >= mdl.motions.size() || !mdl.motions[recoilClip].frames) recoilClip = idleClip;
		if (deathClip >= mdl.motions.size() || !mdl.motions[deathClip].frames) deathClip = recoilClip;

		if (ce.state == 5) {
			const float maxFrames = float(MAX<uint>(1, mdl.motions[ce.motion].frames));
			ce.frame += units;
			if (ce.frame >= maxFrames - 1.f) {
				ce.frame = maxFrames - 1.f;
				ce.state = 6;
			}
		} else if (ce.state == 4) {
			// Recoil / Lisa heavy-hit stun
			const float maxFrames = float(MAX<uint>(1, mdl.motions[ce.motion].frames));
			ce.frame = MIN(maxFrames - 1.f, ce.frame + units);
			if (ce.stateTimer > 0.f)
				ce.stateTimer -= units;
			if (ce.frame >= maxFrames - 1.f && ce.stateTimer <= 0.f) {
				ce.state = 1;
				ce.motion = moveClip;
				ce.frame = 0.f;
			}
		} else if (ce.state == 2 || ce.state == 3) {
			const bool isLeap = (ce.state == 3);
			const float maxFrames = float(MAX<uint>(1, mdl.motions[ce.motion].frames));
			ce.frame += units * (ce.kind == kCaveEnemyAdder ? 1.25f : 1.02f);
			if (isLeap && ce.frame < maxFrames * 0.6f) {
				const Math::Vector3d step(sinf(ce.yaw) * units * 7.2f, 0.f, cosf(ce.yaw) * units * 7.2f);
				moveInRoom(_e._collisionMesh, ce.position, step, radius);
			}
			const float hitStart = maxFrames * 0.34f, hitEnd = maxFrames * 0.66f;
			if (!ce.dealtHit && ce.frame >= hitStart && ce.frame <= hitEnd) {
				const Math::Vector3d curDelta = _e._playerPosition - ce.position;
				const float curDist = sqrtf(curDelta.x() * curDelta.x() + curDelta.z() * curDelta.z());
				const float reach = isLeap ? 138.f : (attackRange + 24.f);
				if (curDist <= reach && fabsf(curDelta.y()) < 115.f) {
					ce.dealtHit = true;
					if (ce.kind == kCaveEnemyAdder)
						damagePlayer(60, true, false);
					else if (ce.kind == kCaveEnemyHunter)
						damagePlayer(isLeap ? 260 : 180, false, false);
					else if (ce.kind == kCaveEnemyWebSpinner)
						damagePlayer(85, false, true);
					else if (ce.kind == kCaveEnemyBlackTiger)
						damagePlayer(135, true, false);
					else
						damagePlayer(190, false, false);
				}
			}
			if (ce.frame >= maxFrames - 1.f) {
				ce.state = 1;
				ce.motion = moveClip;
				ce.frame = 0.f;
				ce.attackCooldown = (ce.kind == kCaveEnemyLisa) ? 42.f : 32.f;
			}
		} else {
			if (ce.state == 0 && (distXZ < 1200.f && dy < 170.f)) {
				ce.state = 1;
				ce.motion = moveClip;
				ce.frame = 0.f;
			}
			if (ce.state == 0) {
				ce.motion = idleClip;
				const float maxFrames = float(MAX<uint>(1, mdl.motions[ce.motion].frames));
				ce.frame = fmodf(ce.frame + units, maxFrames);
			} else {
				Math::Vector3d steerTarget = _e._playerPosition;
				if (!_e._roomRoutes.points.empty()) {
					Math::Vector3d wp;
					if (routeWaypoint(_e._roomRoutes, _e._collisionMesh, ce.position, _e._playerPosition, ce.route, wp))
						steerTarget = wp;
				}
				const float steerYaw = atan2f(steerTarget.x() - ce.position.x(), steerTarget.z() - ce.position.z());
				ce.yaw = stepTowardAngle(ce.yaw, steerYaw, units * (ce.kind == kCaveEnemyLisa ? 0.055f : 0.095f));

				if (ce.kind == kCaveEnemyHunter && ce.attackCooldown <= 0.f && distXZ >= 165.f && distXZ <= 310.f &&
				    dy < 90.f && fabsf(wrapAngle(desiredYaw - ce.yaw)) < 0.45f &&
				    roomSegmentClear(_e._collisionMesh, ce.position + Math::Vector3d(0, 50, 0), _e._playerPosition + Math::Vector3d(0, 50, 0))) {
					ce.state = 3;
					ce.motion = leapClip;
					ce.frame = 0.f;
					ce.dealtHit = false;
				} else if (ce.attackCooldown <= 0.f && distXZ <= attackRange && dy < 105.f &&
				           fabsf(wrapAngle(desiredYaw - ce.yaw)) < 0.75f) {
					ce.state = 2;
					ce.motion = attackClip;
					ce.frame = 0.f;
					ce.dealtHit = false;
				} else {
					ce.motion = moveClip;
					const float maxFrames = float(MAX<uint>(1, mdl.motions[ce.motion].frames));
					ce.frame = fmodf(ce.frame + units, maxFrames);
					float wobble = 0.f;
					if (ce.kind == kCaveEnemyAdder) {
						ce.stateTimer += units * 0.22f;
						wobble = sinf(ce.stateTimer) * 0.35f;
					}
					const float moveYaw = ce.yaw + wobble;
					const Math::Vector3d step(sinf(moveYaw) * moveSpeed * units, 0.f, cosf(moveYaw) * moveSpeed * units);
					moveInRoom(_e._collisionMesh, ce.position, step, radius);
				}
			}
		}

		EnemyActor scratch;
		scratch.model = ce.modelIndex;
		scratch.motion = ce.motion;
		scratch.frame = ce.frame;
		scratch.scale = ce.scale;
		if (poseEnemy(mdl, scratch, _e._status)) {
			ce.pose = scratch.pose;
			ce.normals = scratch.normalPose;
		}
	}
}

void UndergroundCavesOwner::collectTargets(Common::Array<KnifeTarget> &targets, uint baseActor) const {
	for (uint i = 0; i < _customEnemies.size(); ++i) {
		const CustomEnemy &ce = _customEnemies[i];
		if (!ce.active || (!ce.invulnerable && !ce.health) || ce.state == 5 || ce.state == 6)
			continue;
		KnifeTarget t;
		t.actor = baseActor + i;
		t.position = ce.position;
		KnifeCapsule body;
		body.bottom = ce.position;
		if (ce.kind == kCaveEnemyAdder) {
			body.radius = 34.f;
			body.height = 75.f;
		} else if (ce.kind == kCaveEnemyHunter) {
			body.radius = 44.f;
			body.height = 145.f;
		} else if (ce.kind == kCaveEnemyWebSpinner) {
			body.radius = 52.f;
			body.height = 95.f;
		} else if (ce.kind == kCaveEnemyBlackTiger) {
			body.radius = 85.f;
			body.height = 140.f;
		} else {
			body.radius = 44.f;
			body.height = 175.f;
		}
		t.capsules.push_back(body);
		targets.push_back(t);
	}
	// r30c Webbed Door target capsule for Knife / Flamethrower / Flame Rounds
	if (_stage == 3 && _room == 0x0c && !_e._progress.campaign.get(1, kFlagR30cWebsCleared)) {
		KnifeTarget web;
		web.actor = baseActor + _customEnemies.size();
		web.position = _r30cWebCenter;
		KnifeCapsule cap;
		cap.bottom = _r30cWebCenter;
		cap.radius = 65.f;
		cap.height = 175.f;
		web.capsules.push_back(cap);
		targets.push_back(web);
	}
}

uint UndergroundCavesOwner::targetCount() const {
	uint count = _customEnemies.size();
	if (_stage == 3 && _room == 0x0c && !_e._progress.campaign.get(1, kFlagR30cWebsCleared))
		++count;
	return count;
}

void UndergroundCavesOwner::clearR30cWebs() {
	_e._progress.campaign.set(1, kFlagR30cWebsCleared);
	if (_propCount > 0)
		_props[0].visible = false;
	setDoorEnabledToRoom(3, 0x0d, true);
	if (_e._sound)
		_e._sound->corpseBurnCue();
	_e._notice = "The spider webs blocking the door have been cleared!";
	_e._noticeUntil = _e._system->getMillis() + 4500;
}

bool UndergroundCavesOwner::hitTarget(uint relativeIndex, uint weaponClass) {
	// Webbed door capsule in r30c
	if (_stage == 3 && _room == 0x0c && relativeIndex == _customEnemies.size() &&
	    !_e._progress.campaign.get(1, kFlagR30cWebsCleared)) {
		if (weaponClass == 5 || weaponClass == 6 || weaponClass == 10) {
			clearR30cWebs();
			return true;
		}
		if (weaponClass == 1) {
			++_r30cWebHits;
			if (_r30cWebHits >= 5) {
				clearR30cWebs();
			} else {
				_e._notice = Common::String::format("Slashed the thick webbing (%u / 5)...", _r30cWebHits);
				_e._noticeUntil = _e._system->getMillis() + 2500;
			}
			return true;
		}
		return false;
	}

	if (relativeIndex >= _customEnemies.size())
		return false;
	CustomEnemy &ce = _customEnemies[relativeIndex];
	if (!ce.active || ce.state == 5 || ce.state == 6)
		return false;

	const uint dmg = caveWeaponDamage(weaponClass, ce.kind);

	// Invulnerable Lisa Trevor: knockback & stun on heavy hits, never dies
	if (ce.invulnerable) {
		ce.staggerAccum += dmg;
		if (ce.staggerAccum >= 380 || dmg >= 420) {
			ce.staggerAccum = 0;
			const EnemyModel &mdl = _enemyModels[ce.modelIndex];
			const uint stunClip = (8 < mdl.motions.size() && mdl.motions[8].frames) ? 8 : 0;
			ce.state = 4;
			ce.motion = stunClip;
			ce.frame = 0.f;
			ce.stateTimer = 75.f;
			const Math::Vector3d pushBack(-sinf(ce.yaw) * 42.f, 0.f, -cosf(ce.yaw) * 42.f);
			moveInRoom(_e._collisionMesh, ce.position, pushBack, 28.f);
		}
		return true;
	}

	if (!ce.health)
		return false;

	if (dmg >= ce.health) {
		ce.health = 0;
		ce.state = 5;
		ce.frame = 0.f;
		const EnemyModel &mdl = _enemyModels[ce.modelIndex];
		uint deathClip = (ce.kind == kCaveEnemyHunter) ? 10 : 12;
		if (deathClip >= mdl.motions.size() || !mdl.motions[deathClip].frames)
			deathClip = 0;
		ce.motion = deathClip;
		if (ce.persistentId < 1024)
			_e._progress.campaign.set(2, ce.persistentId);
		if (ce.kind == kCaveEnemyBlackTiger)
			_e._progress.campaign.set(2, 164);
	} else {
		ce.health -= dmg;
		if (dmg >= 220 || ce.kind == kCaveEnemyAdder) {
			const EnemyModel &mdl = _enemyModels[ce.modelIndex];
			uint recoilClip = (ce.kind == kCaveEnemyHunter) ? 8 : 10;
			if (recoilClip < mdl.motions.size() && mdl.motions[recoilClip].frames) {
				ce.state = 4;
				ce.motion = recoilClip;
				ce.frame = 0.f;
				ce.stateTimer = 0.f;
			}
		}
	}
	return true;
}

bool UndergroundCavesOwner::loadCaveHunters(const ProgressState &p, uint basePid) {
	const bool armed = p.campaign.get(1, kFlagCaveHuntersArmed) || p.campaign.get(3, 456) ||
	                   p.inventory.count(61) != 0 || p.itemBox.count(61) != 0;
	if (!armed)
		return true;
	Common::Array<uint> groups;
	groups.push_back(0);
	groups.push_back(1);
	const int mdl = ensureEnemyModel("nativePC/arc/em/em06b.arc", "model\\em\\em06\\em06b", "motion\\em\\em06\\em06_000", groups);
	if (mdl < 0)
		return false;
	const uint count = (_room == 0x0a) ? 1U : 2U;
	for (uint i = 0; i < count; ++i) {
		Math::Vector3d pos = (i < _e._enemySpawns.spawns.size())
		                     ? _e._enemySpawns.spawns[i].position
		                     : Math::Vector3d(-160.f + float(i) * 260.f, 0.f, 180.f - float(i) * 220.f);
		float yaw = (i < _e._enemySpawns.spawns.size()) ? _e._enemySpawns.spawns[i].angles.y() : 0.f;
		if (!spawnEnemy(kCaveEnemyHunter, mdl, basePid + i, pos, yaw, 1.f, 850))
			return false;
	}
	return true;
}

bool UndergroundCavesOwner::loadCaveAdders(const ProgressState &, uint basePid, uint maxCount) {
	Common::Array<uint> groups;
	groups.push_back(0);
	const int mdl = ensureEnemyModel("nativePC/arc/em/em02b.arc", "model\\em\\em02\\em02b", "motion\\em\\em02\\em02_000", groups);
	if (mdl < 0)
		return false;
	uint spawned = 0;
	for (uint i = 0; i < _e._enemySpawns.spawns.size() && spawned < maxCount; ++i) {
		const EnemySpawn &sp = _e._enemySpawns.spawns[i];
		if (sp.position.y() < -1000.f)
			continue;
		float fy = sp.position.y();
		if (!floorHeight(_e._collisionMesh, sp.position.x(), sp.position.z(), sp.position.y(), 90.f, 160.f, fy))
			continue;
		Math::Vector3d pos = sp.position;
		pos.y() = fy;
		if (!spawnEnemy(kCaveEnemyAdder, mdl, basePid + spawned, pos, sp.angles.y(), 1.f, 120))
			return false;
		++spawned;
	}
	if (!spawned && maxCount > 0 && !_e._doors.empty()) {
		Math::Vector3d pos = _e._doors[0].destination;
		float fy = pos.y();
		if (floorHeight(_e._collisionMesh, pos.x(), pos.z(), pos.y(), 90.f, 160.f, fy)) {
			pos.y() = fy;
			if (!spawnEnemy(kCaveEnemyAdder, mdl, basePid, pos, 0.f, 1.f, 120))
				return false;
		}
	}
	return true;
}

// ---------------------------------------------------------------------------
// Room Loaders
// ---------------------------------------------------------------------------

bool UndergroundCavesOwner::load(const ProgressState &p) {
	_stage = _e._stage;
	_room = _e._room;
	_loading = &p;
	_loaded = false;
	_failed = false;
	_pendingDialog = kDialogNone;
	_customEnemies.clear();
	_baseCollision = _e._collisionMesh;
	_propCount = 0;
	for (uint i = 0; i < ARRAYSIZE(_props); ++i)
		_props[i] = PropActor();
	_r309KeypadOpen = false;
	_r309Cursor = 0;
	_r309EnteredCount = 0;
	_boulderRolling = false;
	_boulderHitPlayer = false;
	_boulderProgress = 0.f;
	_r30cWebHits = 0;
	_r306WallExtended = false;
	_r306StatueTurned = false;
	_cratePositioned = false;
	_r317LeverTimer = 0.f;

	bool ok = true;
	if (_stage == 1 && _room == 0x06) {
		ok = loadR106(p);
	} else if (_stage == 3) {
		switch (_room) {
		case 0x05: ok = loadR305(p); break;
		case 0x06: ok = loadR306(p); break;
		case 0x07: ok = loadR307(p); break;
		case 0x08: ok = loadR308(p); break;
		case 0x09: ok = loadR309(p); break;
		case 0x0a: ok = loadR30a(p); break;
		case 0x0b: ok = loadR30b(p); break;
		case 0x0c: ok = loadR30c(p); break;
		case 0x0d: ok = loadR30d(p); break;
		case 0x0f: ok = loadR30f(p); break;
		case 0x15: ok = loadR315(p); break;
		case 0x16: ok = loadR316(p); break;
		case 0x17: ok = loadR317(p); break;
		case 0x18: ok = loadR318(p); break;
		case 0x19: ok = loadR319(p); break;
		case 0x1a: ok = loadR31a(p); break;
		default: break;
		}
	}

	_loading = nullptr;
	_loaded = ok;
	return ok;
}

bool UndergroundCavesOwner::loadR307(const ProgressState &p) {
	const bool wallOpen = p.campaign.get(1, kFlagR307WallOpen);
	setDoorEnabledToRoom(3, 0x0b, wallOpen);
	rebuildAuxCollision("room\\sbc\\st03\\r307\\r3071_no", !wallOpen);

	_propCount = 1;
	_props[0].position = (0 < _e._events.size()) ? eventCenter(_e._events[0]) : Math::Vector3d(-247.f, 0.f, -832.f);
	_props[0].euler = Math::Vector3d(0.f, wallOpen ? float(M_PI * 0.5) : 0.f, 0.f);
	poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido133\\ido133", false, nullptr, _props[0], _e._status);
	return true;
}

bool UndergroundCavesOwner::loadR308(const ProgressState &p) {
	if (2 < _e._events.size() && !p.campaign.get(3, 451)) {
		RoomPickup am;
		am.item = p.character ? 19 : 18; // Jill Acid Rounds (19), Chris Shotgun Shells (18)
		am.quantity = 6;
		am.collectedBit = 451;
		am.event = 2;
		am.sourceFlags = 0x08;
		am.position = eventCenter(_e._events[2], 12.f);
		_e._events[2].enabled = true;
		_e._pickups.push_back(am);
		if (!_e.loadPickupModels(_e._pickups))
			return false;
	}
	return loadCaveHunters(p, 660);
}

bool UndergroundCavesOwner::loadR309(const ProgressState &p) {
	const bool powered = p.campaign.get(1, kFlagR309PowerRestored);
	setDoorEnabledToRoom(3, 0x16, powered);

	const uint supEv[3] = {11, 12, 13};
	const uint supIt[3] = {17, 34, 34};
	const uint supQt[3] = {15, 1, 1};
	const uint supBt[3] = {453, 454, 455};
	for (uint i = 0; i < 3; ++i) {
		if (supEv[i] < _e._events.size() && !p.campaign.get(3, supBt[i])) {
			RoomPickup sp;
			sp.item = supIt[i]; sp.quantity = supQt[i]; sp.collectedBit = supBt[i]; sp.event = supEv[i]; sp.sourceFlags = 0x08;
			sp.position = eventCenter(_e._events[supEv[i]], supIt[i] == 34 ? 2.f : 65.f);
			_e._events[supEv[i]].enabled = true;
			_e._pickups.push_back(sp);
		}
	}
	return _e.loadPickupModels(_e._pickups);
}

bool UndergroundCavesOwner::loadR30a(const ProgressState &p) {
	// Hex Crank (item 61, bit 456) on Enrico's corpse AEV[3]
	if (3 < _e._events.size())
		_e._events[3].enabled = !p.campaign.get(3, 456);
	return loadCaveHunters(p, 662);
}

bool UndergroundCavesOwner::loadR30b(const ProgressState &p) {
	const bool flamethrowerOff = p.campaign.get(1, kFlagR30bFlamethrowerOff);
	const bool boulderRolled = p.campaign.get(1, kFlagR30bBoulderRolled);

	// Taking Flamethrower disables door to r307; Boulder 1 unlocks door to r30c
	setDoorEnabledToRoom(3, 0x07, !flamethrowerOff);
	setDoorEnabledToRoom(3, 0x0c, boulderRolled);
	rebuildAuxCollision("room\\sbc\\st03\\r30b\\r30b2_no", !boulderRolled);

	// Prop 0: Flamethrower on wall bracket while not taken
	_propCount = 2;
	_props[0].visible = !flamethrowerOff;
	_props[0].position = (0 < _e._events.size()) ? eventCenter(_e._events[0], 105.f) : Math::Vector3d(-270.f, 105.f, -93.6f);
	poseCaveProp(nullptr, nullptr, "model\\item\\i012\\i012p", true, "nativePC/arc/model/item/i012p.arc", _props[0], _e._status);

	// Prop 1: Boulder 1 (ido044 / ido043)
	const int doorToC = findDoorToRoom(3, 0x0c);
	_boulderStart = (3 < _e._events.size()) ? (eventCenter(_e._events[3]) + Math::Vector3d(0.f, 0.f, -380.f)) : Math::Vector3d(-930.f, 0.f, -240.f);
	_boulderEnd = (doorToC >= 0 && !_e._doors[doorToC].polygon.empty())
	              ? Math::Vector3d(_e._doors[doorToC].polygon[0].getX(), 0.f, _e._doors[doorToC].polygon[0].getY())
	              : Math::Vector3d(156.f, 0.f, 610.f);
	_props[1].visible = !boulderRolled;
	_props[1].position = boulderRolled ? _boulderEnd : _boulderStart;
	if (!poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido044\\ido044", false, nullptr, _props[1], _e._status))
		poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido043\\ido043", false, nullptr, _props[1], _e._status);

	return loadCaveHunters(p, 663);
}

bool UndergroundCavesOwner::loadR30c(const ProgressState &p) {
	const bool websCleared = p.campaign.get(1, kFlagR30cWebsCleared);
	setDoorEnabledToRoom(3, 0x0d, websCleared);

	const int doorToD = findDoorToRoom(3, 0x0d);
	if (1 < _e._events.size() && !_e._events[1].polygon.empty()) {
		_r30cWebCenter = eventCenter(_e._events[1]);
	} else if (doorToD >= 0 && !_e._doors[doorToD].polygon.empty()) {
		_r30cWebCenter = Math::Vector3d(_e._doors[doorToD].polygon[0].getX(), _e._doors[doorToD].floor * 50.f, _e._doors[doorToD].polygon[0].getY());
	}

	// Prop 0: 3D spider web mesh ido045 covering door to r30d
	_propCount = 1;
	_props[0].visible = !websCleared;
	_props[0].position = _r30cWebCenter;
	if (!poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido045\\ido045", false, nullptr, _props[0], _e._status))
		poseCaveProp(nullptr, nullptr, "model\\ido\\ido045\\ido045", true, "nativePC/arc/em/em21.arc", _props[0], _e._status);

	// Black Tiger (em21.arc, scale 1.0f, HP 1800) + 2 Web Spinners (em20.arc, scale 0.6f, HP 380)
	Common::Array<uint> spiderGroups;
	spiderGroups.push_back(0); spiderGroups.push_back(1);
	spiderGroups.push_back(3); spiderGroups.push_back(4);
	spiderGroups.push_back(5); spiderGroups.push_back(6);
	const int tigerMdl = ensureEnemyModel("nativePC/arc/em/em21.arc", "model\\em\\em21\\em21", "motion\\em\\em21\\em21_000", spiderGroups);
	const int spinnerMdl = ensureEnemyModel("nativePC/arc/em/em20.arc", "model\\em\\em20\\em20", "motion\\em\\em21\\em21_000", spiderGroups);
	if (tigerMdl < 0 || spinnerMdl < 0)
		return false;

	const Math::Vector3d tigerPos = !_e._enemySpawns.spawns.empty() ? _e._enemySpawns.spawns[0].position : Math::Vector3d(40.f, 0.f, -120.f);
	const float tigerYaw = !_e._enemySpawns.spawns.empty() ? _e._enemySpawns.spawns[0].angles.y() : 0.f;
	if (!spawnEnemy(kCaveEnemyBlackTiger, tigerMdl, 666, tigerPos, tigerYaw, 1.0f, 1800))
		return false;

	for (uint i = 0; i < 2; ++i) {
		const Math::Vector3d spPos = (1 + i < _e._enemySpawns.spawns.size())
		                             ? _e._enemySpawns.spawns[1 + i].position
		                             : Math::Vector3d(-240.f + float(i) * 440.f, 0.f, 160.f - float(i) * 240.f);
		if (!spawnEnemy(kCaveEnemyWebSpinner, spinnerMdl, 667 + i, spPos, 0.f, 0.6f, 380))
			return false;
	}

	// Dagger 112 on AEV[0]
	if (0 < _e._events.size() && !p.campaign.get(3, 457)) {
		RoomPickup dg;
		dg.item = 112; dg.quantity = 1; dg.collectedBit = 457; dg.event = 0; dg.sourceFlags = 0x08;
		dg.position = eventCenter(_e._events[0], 8.f);
		_e._events[0].enabled = true;
		_e._pickups.push_back(dg);
	}
	return _e.loadPickupModels(_e._pickups);
}

bool UndergroundCavesOwner::loadR30d(const ProgressState &p) {
	const bool mounted = p.campaign.get(1, kFlagR30dFlamethrowerSet);
	setDoorEnabledToRoom(3, 0x0f, mounted);

	_propCount = 2;
	// Prop 0: Mounted Flamethrower on hook AEV[1]
	_props[0].visible = mounted;
	_props[0].position = (1 < _e._events.size()) ? eventCenter(_e._events[1], 105.f) : Math::Vector3d(-1021.1f, 105.f, 1671.6f);
	poseCaveProp(nullptr, nullptr, "model\\item\\i012\\i012p", true, "nativePC/arc/model/item/i012p.arc", _props[0], _e._status);

	// Prop 1: Courtyard B1 Map (m05.arc) on wall AEV[3] (rendered directly to preserve outsideverify _pickups)
	_props[1].visible = !p.campaign.get(3, 469);
	const uint mapEv = (3 < _e._events.size()) ? 3 : 0;
	_props[1].position = (mapEv < _e._events.size()) ? eventCenter(_e._events[mapEv], 125.f) : Math::Vector3d(26.5f, 125.f, 1664.3f);
	poseCaveProp(nullptr, nullptr, "model\\item\\m05\\m05", true, "nativePC/arc/model/item/m05.arc", _props[1], _e._status);
	return true;
}

bool UndergroundCavesOwner::loadR30f(const ProgressState &p) {
	const uint step = r30fTurntableStep(p.campaign);
	const bool boulderRolled = p.campaign.get(1, kFlagR30fBoulderRolled);

	setDoorEnabledToRoom(3, 0x06, boulderRolled);
	rebuildAuxCollision("room\\sbc\\st03\\r30f\\r30f3_no", !boulderRolled);

	_propCount = 2;
	// Prop 0: Turntable ido134
	_props[0].position = (1 < _e._events.size()) ? eventCenter(_e._events[1]) : Math::Vector3d(61.3f, 0.f, 7.1f);
	_props[0].euler = Math::Vector3d(0.f, float(step) * float(M_PI * 0.5), 0.f);
	poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido134\\ido134", false, nullptr, _props[0], _e._status);

	// Prop 1: Rolling Boulder 2 (ido043)
	_boulderStart = (3 < _e._events.size()) ? (eventCenter(_e._events[3]) + Math::Vector3d(380.f, 0.f, 0.f)) : Math::Vector3d(420.f, 0.f, -145.f);
	_boulderEnd = (5 < _e._events.size()) ? eventCenter(_e._events[5]) : Math::Vector3d(-1137.3f, 0.f, 21.6f);
	_props[1].visible = !boulderRolled;
	_props[1].position = boulderRolled ? _boulderEnd : _boulderStart;
	poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido043\\ido043", false, nullptr, _props[1], _e._status);

	// First Aid Box (item 101, bit 458) at AEV[5] exposed once Boulder 2 smashes wall
	if (5 < _e._events.size() && !p.campaign.get(3, 458)) {
		RoomPickup box;
		box.item = 101;
		box.quantity = 1;
		box.collectedBit = 458;
		box.event = 5;
		box.gateBank = 1;
		box.gateBit = kFlagR30fBoulderRolled;
		box.sourceFlags = 0x08;
		box.position = eventCenter(_e._events[5], 12.f);
		_e._events[5].enabled = boulderRolled;
		_e._pickups.push_back(box);
	}
	return _e.loadPickupModels(_e._pickups);
}

bool UndergroundCavesOwner::loadR306(const ProgressState &p) {
	const bool solved = p.campaign.get(1, kFlagR306StatueSolved);
	rebuildAuxCollision("room\\sbc\\st03\\r306\\r3064_no", !solved);

	_r306TurntablePos = (1 < _e._events.size()) ? eventCenter(_e._events[1]) : Math::Vector3d(-1.1f, 0.f, 2.5f);
	_r306AlcovePos = (5 < _e._events.size()) ? (eventCenter(_e._events[5]) + Math::Vector3d(-110.f, 0.f, -60.f)) : Math::Vector3d(-115.f, 0.f, 315.f);
	const Math::Vector3d cornerStart = (3 < _e._events.size()) ? (eventCenter(_e._events[3]) + Math::Vector3d(0.f, 0.f, 95.f)) : Math::Vector3d(248.f, 0.f, -15.f);

	_r306WallExtended = solved;
	_r306StatueTurned = solved;

	_propCount = 3;
	// Prop 0: Pushable Goddess Statue (ido046)
	_props[0].position = solved ? _r306AlcovePos : cornerStart;
	_props[0].euler = Math::Vector3d(0.f, solved ? float(M_PI) : 0.f, 0.f);
	poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido046\\ido046", false, nullptr, _props[0], _e._status);

	// Prop 1: Hex Crank pushing wall (ido047)
	_props[1].position = cornerStart + Math::Vector3d(_r306WallExtended ? -75.f : 0.f, 0.f, 0.f);
	poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido047\\ido047", false, nullptr, _props[1], _e._status);

	// Prop 2: Cylinder niche cover (ido049)
	_props[2].visible = !solved;
	_props[2].position = (5 < _e._events.size()) ? eventCenter(_e._events[5]) : Math::Vector3d(4.4f, 0.f, 374.5f);
	poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido049\\ido049", false, nullptr, _props[2], _e._status);

	// Cylinder (item 123, bit 459) at AEV[5] gated on kFlagR306StatueSolved
	if (5 < _e._events.size() && !p.campaign.get(3, 459)) {
		RoomPickup cyl;
		cyl.item = 123;
		cyl.quantity = 1;
		cyl.collectedBit = 459;
		cyl.event = 5;
		cyl.gateBank = 1;
		cyl.gateBit = kFlagR306StatueSolved;
		cyl.sourceFlags = 0x08;
		cyl.position = eventCenter(_e._events[5], 78.f);
		_e._events[5].enabled = solved;
		_e._pickups.push_back(cyl);
	}
	return _e.loadPickupModels(_e._pickups);
}

bool UndergroundCavesOwner::loadR318(const ProgressState &p) {
	const bool crateSent = p.campaign.get(1, kFlagR318CrateSent);
	_crateTargetPos = (1 < _e._events.size()) ? eventCenter(_e._events[1]) : Math::Vector3d(1973.7f, 400.f, 539.5f);
	_cratePositioned = crateSent;

	_propCount = 1;
	_props[0].visible = !crateSent;
	_props[0].position = crateSent ? _crateTargetPos : (_crateTargetPos + Math::Vector3d(-155.f, 0.f, -120.f));
	if (!poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido068\\ido068", false, nullptr, _props[0], _e._status))
		poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido055\\ido055", false, nullptr, _props[0], _e._status);
	return true;
}

bool UndergroundCavesOwner::loadR316(const ProgressState &p) {
	const bool crateArrived = p.campaign.get(1, kFlagR318CrateSent);
	const bool compacted = p.campaign.get(1, kFlagR316CrateCompacted);

	_crateTargetPos = (2 < _e._events.size()) ? eventCenter(_e._events[2]) : Math::Vector3d(43.3f, 100.f, 330.7f);
	_cratePositioned = compacted;

	_propCount = 2;
	// Prop 0: Arrived wooden crate on lower catacomb walkable floor (y = 100)
	_props[0].visible = crateArrived && !compacted;
	_props[0].position = compacted ? _crateTargetPos : (_crateTargetPos + Math::Vector3d(-95.f, 0.f, 180.f));
	poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido055\\ido055", false, nullptr, _props[0], _e._status);

	// Prop 1: Compactor press (ido053)
	_props[1].position = _crateTargetPos;
	poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido053\\ido053", false, nullptr, _props[1], _e._status);

	// Handgun Magazine (17 x 15, bit 460) on AEV[15]
	if (15 < _e._events.size() && !p.campaign.get(3, 460)) {
		RoomPickup mag;
		mag.item = 17; mag.quantity = 15; mag.collectedBit = 460; mag.event = 15; mag.sourceFlags = 0x08;
		mag.position = eventCenter(_e._events[15], 12.f);
		_e._events[15].enabled = true;
		_e._pickups.push_back(mag);
	}
	// Broken Flamethrower (item 107, bit 461) at AEV[4] gated on kFlagR316CrateCompacted
	if (4 < _e._events.size() && !p.campaign.get(3, 461)) {
		RoomPickup bf;
		bf.item = 107;
		bf.quantity = 1;
		bf.collectedBit = 461;
		bf.event = 4;
		bf.gateBank = 1;
		bf.gateBit = kFlagR316CrateCompacted;
		bf.sourceFlags = 0x08;
		bf.position = eventCenter(_e._events[4], 15.f);
		_e._events[4].enabled = compacted;
		_e._pickups.push_back(bf);
	}
	return _e.loadPickupModels(_e._pickups);
}

bool UndergroundCavesOwner::loadR317(const ProgressState &p) {
	const bool unlocked = p.campaign.get(1, kFlagR317DoorUnlocked);
	setDoorEnabledToRoom(3, 0x19, unlocked);

	_propCount = 1;
	_props[0].position = (6 < _e._events.size()) ? eventCenter(_e._events[6]) : Math::Vector3d(96.5f, 0.f, 398.4f);
	poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido052\\ido052", false, nullptr, _props[0], _e._status);

	// Invulnerable stalking Lisa Trevor (em0a.arc, exact motion\em\em0a\em0a_000, groups {0, 1})
	Common::Array<uint> lisaGroups;
	lisaGroups.push_back(0);
	lisaGroups.push_back(1);
	const int lisaMdl = ensureEnemyModel("nativePC/arc/em/em0a.arc", "model\\em\\em0a\\em0a", "motion\\em\\em0a\\em0a_000", lisaGroups);
	if (lisaMdl < 0)
		return false;
	const Math::Vector3d lisaPos = !_e._enemySpawns.spawns.empty()
	                               ? _e._enemySpawns.spawns[0].position
	                               : Math::Vector3d(-320.f, 0.f, -260.f);
	if (!spawnEnemy(kCaveEnemyLisa, lisaMdl, 1024, lisaPos, 0.f, 1.f, 5000, true))
		return false;

	return loadCaveAdders(p, 670, 3);
}

bool UndergroundCavesOwner::loadR319(const ProgressState &p) {
	const bool hatchOpen = p.campaign.get(1, kFlagR319HatchUnlocked);
	setDoorEnabledToRoom(3, 0x14, hatchOpen);

	// Jewelry Box (item 99 -> examines into Stone Ring 64) on AEV[3] (aligned to walkable stone basin AEV[12])
	if (3 < _e._events.size() && !p.campaign.get(3, 462)) {
		if (12 < _e._events.size() && !_e._events[12].polygon.empty()) {
			_e._events[3].polygon = _e._events[12].polygon;
			_e._events[3].floor = _e._events[12].floor;
			_e._events[3].height = _e._events[12].height;
			_e._events[3].areaType = 1;
		}
		RoomPickup jb;
		jb.item = 99;
		jb.quantity = 1;
		jb.collectedBit = 462;
		jb.event = 3;
		jb.sourceFlags = 0x08;
		jb.position = eventCenter(_e._events[3], 64.f);
		_e._events[3].enabled = true;
		_e._pickups.push_back(jb);
		if (!_e.loadPickupModels(_e._pickups))
			return false;
	}
	return loadCaveAdders(p, 674, 3);
}

bool UndergroundCavesOwner::loadR106(const ProgressState &p) {
	const bool bothPlaced = p.campaign.get(1, kFlagR106CrestFirst) && p.campaign.get(1, kFlagR106CrestSecond);
	setDoorEnabledToRoom(3, 0x1a, bothPlaced);

	_propCount = 1;
	_props[0].visible = !bothPlaced;
	_props[0].position = (26 < _e._events.size()) ? eventCenter(_e._events[26]) : Math::Vector3d(-16.f, 0.f, -476.6f);
	poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido078\\ido078", false, nullptr, _props[0], _e._status);
	return true;
}

bool UndergroundCavesOwner::loadR31a(const ProgressState &) {
	setDoorEnabledToRoom(1, 0x06, true);
	setDoorEnabledToRoom(3, 0x15, true);
	return true;
}

bool UndergroundCavesOwner::loadR315(const ProgressState &p) {
	const bool coffinOpen = p.campaign.get(1, kFlagR315CoffinOpened);
	setDoorEnabledToRoom(3, 0x05, coffinOpen);

	// 4 corner stone pillars (ido147) + central Jessica sarcophagus lid (ido071) centered on altar AEV[12]
	Math::Vector3d center = (12 < _e._events.size() && !_e._events[12].polygon.empty())
	                        ? eventCenter(_e._events[12], 1.2f)
	                        : Math::Vector3d(-1593.5f, 301.2f, -1297.4f);
	float cfy = center.y();
	if (floorHeight(_e._collisionMesh, center.x(), center.z(), center.y(), 80.f, 80.f, cfy))
		center.y() = cfy;
	static const float offsets[4][2] = {
		{-210.f, -210.f},
		{ 210.f, -210.f},
		{-210.f,  210.f},
		{ 210.f,  210.f}
	};
	_propCount = 6;
	for (uint i = 0; i < 4; ++i) {
		_r315PillarStart[i] = center + Math::Vector3d(offsets[i][0], 0.f, offsets[i][1]);
		_r315PillarEdge[i] = center + Math::Vector3d(offsets[i][0] * 1.45f, -420.f, offsets[i][1] * 1.45f);
		const bool pushed = p.campaign.get(1, kFlagR315Pillar0 + i);
		_props[i].visible = !pushed;
		_props[i].position = pushed ? _r315PillarEdge[i] : _r315PillarStart[i];
		poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido147\\ido147", false, nullptr, _props[i], _e._status);
	}
	// Prop 4: Sarcophagus lid ido071
	_props[4].position = center + Math::Vector3d(coffinOpen ? 85.f : 0.f, 0.f, 0.f);
	poseCaveProp(&_e._file, &_e._archive, "model\\ido\\ido071\\ido071", false, nullptr, _props[4], _e._status);

	// Prop 5: Family Photo File (f24.arc, bit 497) inside sarcophagus once opened
	const uint photoEv = (12 < _e._events.size()) ? 12 : (5 < _e._events.size() ? 5 : 0);
	_props[5].visible = coffinOpen && !p.campaign.get(3, 497);
	_props[5].position = (photoEv < _e._events.size()) ? eventCenter(_e._events[photoEv], 42.f) : (center + Math::Vector3d(0.f, 42.f, 0.f));
	poseCaveProp(nullptr, nullptr, "model\\item\\f24\\f24", true, "nativePC/arc/model/item/f24.arc", _props[5], _e._status);

	if (photoEv < _e._events.size() && !p.campaign.get(3, 497)) {
		RoomPickup fp;
		fp.item = 223; // 223 - 200 = 23 -> FileMes 23 (Family Picture & Notes)
		fp.quantity = 1;
		fp.collectedBit = 497;
		fp.event = photoEv;
		fp.hasModel = false;
		fp.gateBank = 1;
		fp.gateBit = kFlagR315CoffinOpened;
		fp.position = _props[5].position;
		_e._events[photoEv].enabled = coffinOpen;
		_e._pickups.push_back(fp);
	}

	// If Jill previously declined giving Barry his gun, keep Barry's 44 Magnum (15) available if uncollected
	if (p.character == 1 && p.campaign.get(1, kFlagR315EntrySceneDone) &&
	    !p.campaign.get(0, 37) && !p.campaign.get(3, 415) && 2 < _e._events.size()) {
		Math::Vector3d dropPos = center + Math::Vector3d(55.f, 0.f, 120.f);
		float dfy = dropPos.y();
		if (floorHeight(_e._collisionMesh, dropPos.x(), dropPos.z(), dropPos.y(), 80.f, 80.f, dfy))
			dropPos.y() = dfy;
		RoomPickup mag;
		mag.item = 15;
		mag.quantity = MIN<uint>(6, firearmCapacity(15));
		mag.collectedBit = 415;
		mag.event = 2;
		mag.sourceFlags = 0x08;
		mag.position = dropPos + Math::Vector3d(0.f, 4.f, 0.f);
		_e._events[2].enabled = true;
		_e._events[2].areaType = 1;
		_e._events[2].type = 4;
		_e._events[2].floor = int(floorf(dropPos.y() / 50.f)) - 1;
		_e._events[2].height = 4;
		_e._events[2].polygon.clear();
		_e._events[2].polygon.push_back(Math::Vector2d(dropPos.x() - 40.f, dropPos.z() - 40.f));
		_e._events[2].polygon.push_back(Math::Vector2d(dropPos.x() + 40.f, dropPos.z() - 40.f));
		_e._events[2].polygon.push_back(Math::Vector2d(dropPos.x() + 40.f, dropPos.z() + 40.f));
		_e._events[2].polygon.push_back(Math::Vector2d(dropPos.x() - 40.f, dropPos.z() + 40.f));
		_e._pickups.push_back(mag);
	}

	// Stalking Lisa Trevor on the altar while sarcophagus is sealed
	if (!coffinOpen) {
		Common::Array<uint> lisaGroups;
		lisaGroups.push_back(0);
		lisaGroups.push_back(1);
		const int lisaMdl = ensureEnemyModel("nativePC/arc/em/em0a.arc", "model\\em\\em0a\\em0a", "motion\\em\\em0a\\em0a_000", lisaGroups);
		if (lisaMdl < 0)
			return false;
		const Math::Vector3d lpos = !_e._enemySpawns.spawns.empty()
		                            ? _e._enemySpawns.spawns[0].position
		                            : (center + Math::Vector3d(-80.f, 0.f, -220.f));
		if (!spawnEnemy(kCaveEnemyLisa, lisaMdl, 1024, lpos, 0.f, 1.f, 5000, true))
			return false;
	}
	return _e.loadPickupModels(_e._pickups);
}

void UndergroundCavesOwner::updateR305FountainState() {
	const bool drained = _e._progress.campaign.get(1, 203) && _e._progress.campaign.get(1, 204);
	setDoorEnabledToRoom(5, 0x00, drained);
	rebuildAuxCollision("room\\sbc\\st03\\r305\\r3055_emob", !drained);
	if (_propCount > 0)
		_props[0].visible = !drained;
}

bool UndergroundCavesOwner::loadR305(const ProgressState &p) {
	_propCount = 1;
	_props[0].visible = !(p.campaign.get(1, 203) && p.campaign.get(1, 204));
	_props[0].position = Math::Vector3d(0.f, 0.f, 0.f);
	poseCaveProp(&_e._file, &_e._archive, "model\\ido\\suimen\\suimen", false, nullptr, _props[0], _e._status);
	updateR305FountainState();
	return true;
}

void UndergroundCavesOwner::checkR315PillarsComplete() {
	for (uint i = 0; i < 4; ++i) {
		if (!_e._progress.campaign.get(1, kFlagR315Pillar0 + i))
			return;
	}
	if (_e._progress.campaign.get(1, kFlagR315CoffinOpened))
		return;
	_e._progress.campaign.set(1, kFlagR315CoffinOpened);
	_e._progress.campaign.set(2, 167);
	_props[4].position += Math::Vector3d(85.f, 0.f, 0.f);
	poseCaveProp(nullptr, nullptr, nullptr, false, nullptr, _props[4], _e._status);
	_props[5].visible = !_e._progress.campaign.get(3, 497);
	const uint photoEv = (12 < _e._events.size()) ? 12 : (5 < _e._events.size() ? 5 : 0);
	if (photoEv < _e._events.size())
		_e._events[photoEv].enabled = true;

	// Lisa cries out for her mother and leaps off the cliff; unlock ADR[1] -> r305!
	_customEnemies.clear();
	setDoorEnabledToRoom(3, 0x05, true);
	const GameMessage *m6 = findMessageById(_e._roomMessages, 6);
	_e.showMessage(m6 ? sanitizeRoomMessage(m6->text, false)
	                  : Common::String("The stone coffin opened! Clutching her mother's skull, Lisa wailed and leaped into the abyss!"));
}

// ---------------------------------------------------------------------------
// Runtime Update
// ---------------------------------------------------------------------------

bool UndergroundCavesOwner::update(uint32 elapsed) {
	if (!eligible(elapsed))
		return false;
	const float units = MIN<uint32>(elapsed, 100) * 0.03f;
	const Math::Vector3d &pp = _e._playerPosition;

	// r30a Enrico cutscene trigger on entry / walking forward
	if (_stage == 3 && _room == 0x0a && !_e._progress.campaign.get(1, kFlagR30aEnricoSceneDone) && _e._dialogPages.empty()) {
		_e._progress.campaign.set(1, kFlagR30aEnricoSceneDone);
		_e._progress.campaign.set(1, kFlagCaveHuntersArmed);
		if (_e._sound)
			_e._sound->handgunCue(0);
		_e.showMessage("Enrico: Stay back! Someone in S.T.A.R.S. is a traitor... Umbrella is behind everything!<PAGE>A single gunshot echoes from the dark! Enrico collapses!");
		return true;
	}

	// r315 Lisa Altar entry confrontation (Jill: Barry gun choice <YN>; Chris: Wesker/Rebecca)
	if (_stage == 3 && _room == 0x15 && !_e._progress.campaign.get(1, kFlagR315EntrySceneDone) &&
	    pp.y() >= 250.f && _e._dialogPages.empty()) {
		_e._progress.campaign.set(1, kFlagR315EntrySceneDone);
		if (_e._progress.character == 1) {
			const GameMessage *m7 = findMessageById(_e._roomMessages, 7);
			const Common::String prompt = m7 ? sanitizeRoomMessage(m7->text, true)
			                                 : Common::String("Barry drops his .44 Magnum as the creature approaches! Give him back his gun?<YN>");
			if (_e.showMessage(prompt, true)) {
				_pendingDialog = kDialogR315BarryGunChoice;
				return true;
			}
		} else {
			if (!_e._progress.campaign.get(0, 35))
				_e._progress.campaign.set(0, 34); // Rebecca alive
			_e.showMessage("Wesker: So you made it this far, Chris! Push the four stone pillars off the altar edge to break the seal!");
			return true;
		}
	}

	// r30b & r30f Rolling Boulders
	if (_stage == 3 && (_room == 0x0b || _room == 0x0f)) {
		const uint doneBit = (_room == 0x0b) ? kFlagR30bBoulderRolled : kFlagR30fBoulderRolled;
		if (!_e._progress.campaign.get(1, doneBit)) {
			if (!_boulderRolling) {
				if (3 < _e._events.size() && !_e._events[3].polygon.empty() &&
				    insidePolygon(_e._events[3].polygon, pp.x(), pp.z())) {
					_boulderRolling = true;
					_boulderHitPlayer = false;
					_boulderProgress = 0.f;
					if (_e._sound)
						_e._sound->roomCue(0x15);
				}
			} else {
				_boulderProgress = MIN(1.f, _boulderProgress + units * 0.016f);
				_props[1].position = _boulderStart * (1.f - _boulderProgress) + _boulderEnd * _boulderProgress;
				_props[1].euler.x() += units * 0.14f;
				poseCaveProp(nullptr, nullptr, nullptr, false, nullptr, _props[1], _e._status);

				const Math::Vector3d delta = pp - _props[1].position;
				const float dist = sqrtf(delta.x() * delta.x() + delta.z() * delta.z());
				// In r30f, step == 3 aligns the turntable dodge recess
				const bool inRecess = (_room == 0x0f && r30fTurntableStep(_e._progress.campaign) == 3 && dist > 92.f);
				if (!_boulderHitPlayer && !inRecess && dist < 88.f) {
					_boulderHitPlayer = true;
					damagePlayer(120, false, false);
				}

				if (_boulderProgress >= 1.f) {
					_boulderRolling = false;
					_props[1].visible = false;
					_e._progress.campaign.set(1, doneBit);
					if (_room == 0x0b) {
						rebuildAuxCollision("room\\sbc\\st03\\r30b\\r30b2_no", false);
						setDoorEnabledToRoom(3, 0x0c, true);
					} else {
						rebuildAuxCollision("room\\sbc\\st03\\r30f\\r30f3_no", false);
						setDoorEnabledToRoom(3, 0x06, true);
						if (5 < _e._events.size())
							_e._events[5].enabled = true;
					}
					if (_e._sound)
						_e._sound->roomCue(0x16);
				}
				return true;
			}
		}
	}

	// r306 pushable Goddess Statue (ido046)
	if (_stage == 3 && _room == 0x06 && !_e._progress.campaign.get(1, kFlagR306StatueSolved) &&
	    (_e._keys[0] || _e._keys[1]) && _e._dialogPages.empty()) {
		const Math::Vector3d diff = _props[0].position - pp;
		const float dist = sqrtf(diff.x() * diff.x() + diff.z() * diff.z());
		if (dist < 82.f && dist > 1.f) {
			const Math::Vector3d target = _r306StatueTurned ? _r306AlcovePos : _r306TurntablePos;
			const Math::Vector3d toT = target - _props[0].position;
			const float rem = sqrtf(toT.x() * toT.x() + toT.z() * toT.z());
			if (rem <= units * 3.f + 6.f) {
				_props[0].position = target;
				if (!_r306StatueTurned) {
					_r306StatueTurned = true;
					_props[0].euler.y() = float(M_PI);
				} else {
					_e._progress.campaign.set(1, kFlagR306StatueSolved);
					_props[2].visible = false;
					rebuildAuxCollision("room\\sbc\\st03\\r306\\r3064_no", false);
					if (5 < _e._events.size())
						_e._events[5].enabled = true;
					_e._notice = "The Goddess Statue locked into the alcove, opening a secret niche!";
					_e._noticeUntil = _e._system->getMillis() + 4500;
				}
			} else {
				_props[0].position += (toT / rem) * (units * 2.7f);
			}
			poseCaveProp(nullptr, nullptr, nullptr, false, nullptr, _props[0], _e._status);
		}
	}

	// r318 & r316 pushable wooden crate
	if (_stage == 3 && (_room == 0x18 || (_room == 0x16 && _e._progress.campaign.get(1, kFlagR318CrateSent))) &&
	    !_cratePositioned && _props[0].visible && (_e._keys[0] || _e._keys[1]) && _e._dialogPages.empty()) {
		const Math::Vector3d diff = _props[0].position - pp;
		const float dist = sqrtf(diff.x() * diff.x() + diff.z() * diff.z());
		if (dist < 88.f && dist > 1.f) {
			const Math::Vector3d toT = _crateTargetPos - _props[0].position;
			const float rem = sqrtf(toT.x() * toT.x() + toT.z() * toT.z());
			if (rem <= units * 3.2f + 6.f) {
				_props[0].position = _crateTargetPos;
				_cratePositioned = true;
				_e._notice = (_room == 0x18) ? "Crate loaded onto the freight lift." : "Crate loaded into the compactor.";
				_e._noticeUntil = _e._system->getMillis() + 3500;
			} else {
				_props[0].position += (toT / rem) * (units * 2.8f);
			}
			poseCaveProp(nullptr, nullptr, nullptr, false, nullptr, _props[0], _e._status);
		}
	}

	// r317 45-second timed hook lever countdown
	if (_stage == 3 && _room == 0x17 && _r317LeverTimer > 0.f && !_e._progress.campaign.get(1, kFlagR317DoorUnlocked)) {
		_r317LeverTimer = MAX(0.f, _r317LeverTimer - units);
		if (_r317LeverTimer <= 0.f) {
			_e._notice = "A heavy clank echoes - the hook retracted back into the wall!";
			_e._noticeUntil = _e._system->getMillis() + 4000;
		}
	}

	// r315 pushing the 4 corner stone pillars by walking against them
	if (_stage == 3 && _room == 0x15 && !_e._progress.campaign.get(1, kFlagR315CoffinOpened) &&
	    (_e._keys[0] || _e._keys[1]) && _e._dialogPages.empty()) {
		for (uint i = 0; i < 4; ++i) {
			if (_e._progress.campaign.get(1, kFlagR315Pillar0 + i))
				continue;
			const Math::Vector3d diff = _props[i].position - pp;
			if (sqrtf(diff.x() * diff.x() + diff.z() * diff.z()) < 78.f) {
				_e._progress.campaign.set(1, kFlagR315Pillar0 + i);
				_props[i].visible = false;
				if (_e._sound)
					_e._sound->roomCue(0x16);
				checkR315PillarsComplete();
				break;
			}
		}
	}

	if (_stage == 3 && _room == 0x15 && _props[5].visible && _e._progress.campaign.get(3, 497))
		_props[5].visible = false;

	updateCustomEnemies(units, elapsed);
	return !_customEnemies.empty() || _boulderRolling || _r317LeverTimer > 0.f;
}

// ---------------------------------------------------------------------------
// Interact
// ---------------------------------------------------------------------------

bool UndergroundCavesOwner::interact() {
	if (!_loaded || _failed || busy() || !_e._dialogPages.empty())
		return false;

	const Math::Vector3d &pp = _e._playerPosition;
	const float pyaw = _e._playerYaw;

	// Active world pickups take priority over overlapping room examination/ladder regions.
	const int curEv = _e.currentInteraction();
	if (curEv >= 0) {
		for (uint pIdx = 0; pIdx < _e._pickups.size(); ++pIdx) {
			const RoomPickup &pk = _e._pickups[pIdx];
			if (pk.event == uint(curEv) && pickupAvailable(pk, _e._progress))
				return false;
		}
	}

	// r106 Main Hall rear stairway gate AEV[26] / AEV[24]
	if (_stage == 1 && _room == 0x06) {
		const bool both = _e._progress.campaign.get(1, kFlagR106CrestFirst) && _e._progress.campaign.get(1, kFlagR106CrestSecond);
		if (!both) {
			const bool atGate = (26 < _e._events.size() && nearEventOrInside(_e._events[26], pp, pyaw, 80.f)) ||
			                    (24 < _e._events.size() && nearEventOrInside(_e._events[24], pp, pyaw, 80.f));
			if (atGate) {
				const bool one = _e._progress.campaign.get(1, kFlagR106CrestFirst);
				return _e.showMessage(one ? "One Stone & Metal Object is set in the iron gate. One octagonal recess remains."
				                          : "An iron gate bars the stairway down. There are two octagonal recesses in the frame.");
			}
		}
		return false;
	}

	// r307 Cave Entrance hexagonal hole AEV[0]
	if (_stage == 3 && _room == 0x07) {
		if (0 < _e._events.size() && nearEventOrInside(_e._events[0], pp, pyaw, 75.f)) {
			const GameMessage *m0 = findMessageById(_e._roomMessages, 0);
			return _e.showMessage(m0 ? sanitizeRoomMessage(m0->text, false)
			                         : Common::String("There is a hexagonal hole in the rock wall."));
		}
		return false;
	}

	// r308 bloodstain AEV[0]
	if (_stage == 3 && _room == 0x08) {
		if (0 < _e._events.size() && nearEventOrInside(_e._events[0], pp, pyaw, 75.f)) {
			const GameMessage *m0 = findMessageById(_e._roomMessages, 0);
			return _e.showMessage(m0 ? sanitizeRoomMessage(m0->text, false)
			                         : Common::String("Fresh bloodstains lead deeper into the tunnel..."));
		}
		return false;
	}

	// r309 Elevator Power Hub: panel AEV[4/7/8/9] (Shaft 122 -> Cylinder Shaft 124 -> 4-2-3-1) & freight elevator AEV[0]
	if (_stage == 3 && _room == 0x09) {
		bool atPanel = false;
		const uint panelEvs[4] = {4, 7, 8, 9};
		for (uint i = 0; i < 4; ++i) {
			if (panelEvs[i] < _e._events.size() && nearEventOrInside(_e._events[panelEvs[i]], pp, pyaw, 85.f))
				atPanel = true;
		}
		if (atPanel) {
			if (!_e._progress.campaign.get(3, 452)) {
				if (_e.showMessage("The elevator power panel is missing a cylinder. A loose Shaft is sticking out. Take the Shaft?<YN>", true)) {
					_pendingDialog = kDialogR309TakeShaft;
					return true;
				}
			}
			if (!_e._progress.campaign.get(1, kFlagR309ShaftInserted))
				return _e.showMessage("A cylindrical shaft mechanism is missing from the elevator power unit.");
			if (!_e._progress.campaign.get(1, kFlagR309PowerRestored)) {
				if (_e.showMessage("The Cylinder Shaft markings read IV - II - III - I. Press the four switches?<YN>", true)) {
					_pendingDialog = kDialogR309OpenPanel;
					return true;
				}
			}
			return _e.showMessage("The elevator power generator is running at full output.");
		}
		if (0 < _e._events.size() && nearEventOrInside(_e._events[0], pp, pyaw, 85.f)) {
			if (!_e._progress.campaign.get(1, kFlagR309PowerRestored)) {
				const GameMessage *m1 = findMessageById(_e._roomMessages, 1);
				return _e.showMessage(m1 ? sanitizeRoomMessage(m1->text, false)
				                         : Common::String("The freight elevator has no power."));
			}
			if (_e.showMessage("Ride the freight elevator down?<YN>", true)) {
				_pendingDialog = kDialogR309RideElevator;
				return true;
			}
		}
		return false;
	}

	// r30a Enrico's corpse AEV[3] -> Hex Crank (item 61)
	if (_stage == 3 && _room == 0x0a) {
		if (3 < _e._events.size() && nearEventOrInside(_e._events[3], pp, pyaw, 85.f)) {
			if (!_e._progress.campaign.get(3, 456)) {
				if (_e.showMessage("Enrico is dead. Something metallic lies beside his hand — a Crank. Take the Hex Crank?<YN>", true)) {
					_pendingDialog = kDialogR30aTakeHexCrank;
					return true;
				}
			}
			return _e.showMessage("Enrico Marini's lifeless body...");
		}
		return false;
	}

	// r30b Wall bracket AEV[0] / AEV[7]: Take / Return Flamethrower (item 12)
	if (_stage == 3 && _room == 0x0b) {
		const bool atBracket = (0 < _e._events.size() && nearEventOrInside(_e._events[0], pp, pyaw, 80.f)) ||
		                       (7 < _e._events.size() && nearEventOrInside(_e._events[7], pp, pyaw, 80.f));
		if (atBracket) {
			if (!_e._progress.campaign.get(1, kFlagR30bFlamethrowerOff)) {
				if (_e.showMessage("A Flamethrower rests on a spring-loaded wall bracket. Take the Flamethrower?<YN>", true)) {
					_pendingDialog = kDialogR30bTakeFlamethrower;
					return true;
				}
			} else if (_e._progress.inventory.count(12)) {
				if (_e.showMessage("Place the Flamethrower back onto the wall bracket?<YN>", true)) {
					_pendingDialog = kDialogR30bReturnFlamethrower;
					return true;
				}
			} else {
				return _e.showMessage("An empty spring-loaded bracket. Removing its weight locked the entry door.");
			}
		}
		return false;
	}

	// r30c Webbed Door AEV[1]
	if (_stage == 3 && _room == 0x0c) {
		if (!_e._progress.campaign.get(1, kFlagR30cWebsCleared)) {
			const int fd = facingDoor(_e._doors, pp, pyaw);
			const bool atWebDoor = (1 < _e._events.size() && nearEventOrInside(_e._events[1], pp, pyaw, 85.f)) ||
			                       ((pp - _r30cWebCenter).length() < 100.f) ||
			                       (fd >= 0 && _e._doors[fd].room == 0x0d);
			if (atWebDoor) {
				const GameMessage *m0 = findMessageById(_e._roomMessages, 0);
				return _e.showMessage(m0 ? sanitizeRoomMessage(m0->text, false)
				                         : Common::String("Spider webs prevent the door from opening."));
			}
		}
		return false;
	}

	// r30d Flamethrower Hook AEV[1] & Courtyard B1 Map AEV[3] / AEV[0]
	if (_stage == 3 && _room == 0x0d) {
		if (!_e._progress.campaign.get(1, kFlagR30dFlamethrowerSet) &&
		    1 < _e._events.size() && nearEventOrInside(_e._events[1], pp, pyaw, 80.f)) {
			return _e.showMessage("There is a lever hook beside the stone door, shaped to hold a long weapon barrel.");
		}
		const uint mapEv = (3 < _e._events.size()) ? 3 : 0;
		if (!_e._progress.campaign.get(3, 469) && mapEv < _e._events.size() && nearEventOrInside(_e._events[mapEv], pp, pyaw, 85.f)) {
			if (_e.showMessage("Take the Courtyard B1 Map?<YN>", true)) {
				_pendingDialog = kDialogR30dMapConfirm;
				return true;
			}
		}
		return false;
	}

	// r30f Hex Crank socket AEV[1]
	if (_stage == 3 && _room == 0x0f) {
		if (1 < _e._events.size() && nearEventOrInside(_e._events[1], pp, pyaw, 80.f)) {
			return _e.showMessage("There is a hexagonal crank socket linked to the circular floor turntable.");
		}
		return false;
	}

	// r306 Hex Crank socket AEV[3] & Turntable AEV[1]
	if (_stage == 3 && _room == 0x06) {
		if (3 < _e._events.size() && nearEventOrInside(_e._events[3], pp, pyaw, 80.f))
			return _e.showMessage("There is a hexagonal hole beside the protruding stone wall.");
		if (!_e._progress.campaign.get(1, kFlagR306StatueSolved) &&
		    1 < _e._events.size() && nearEventOrInside(_e._events[1], pp, pyaw, 80.f) &&
		    (_props[0].position - _r306TurntablePos).length() < 45.f) {
			_r306StatueTurned = !_r306StatueTurned;
			_props[0].euler.y() = _r306StatueTurned ? float(M_PI) : 0.f;
			poseCaveProp(nullptr, nullptr, nullptr, false, nullptr, _props[0], _e._status);
			return _e.showMessage("The floor turntable rotated the Goddess Statue 180 degrees.");
		}
		return false;
	}

	// r318 Conveyor Switch AEV[0]
	if (_stage == 3 && _room == 0x18) {
		if (0 < _e._events.size() && nearEventOrInside(_e._events[0], pp, pyaw, 80.f)) {
			if (_e._progress.campaign.get(1, kFlagR318CrateSent))
				return _e.showMessage("The freight conveyor has already transported the crate below.");
			if (!_cratePositioned)
				return _e.showMessage("The freight lift platform is empty. Push the wooden crate onto the lift first.");
			if (_e.showMessage("Operate the freight conveyor switch?<YN>", true)) {
				_pendingDialog = kDialogR318ConveyorSwitch;
				return true;
			}
		}
		return false;
	}

	const auto snapLadderLanding = [&](const RoomEvent &ev) {
		Math::Vector3d pt = eventCenter(ev);
		float fy = pt.y();
		if (floorHeight(_e._collisionMesh, pt.x(), pt.z(), pt.y(), 95.f, 95.f, fy)) {
			pt.y() = fy;
			_e._playerPosition = pt;
		} else {
			const float radii[3] = {38.f, 68.f, 98.f};
			bool found = false;
			for (uint r = 0; r < 3 && !found; ++r) {
				for (uint d = 0; d < 8 && !found; ++d) {
					const float ang = d * float(M_PI * 0.25);
					const float tx = pt.x() + sinf(ang) * radii[r];
					const float tz = pt.z() + cosf(ang) * radii[r];
					if (floorHeight(_e._collisionMesh, tx, tz, pt.y(), 95.f, 95.f, fy)) {
						_e._playerPosition = Math::Vector3d(tx, fy, tz);
						found = true;
					}
				}
			}
			if (!found)
				_e._playerPosition = pt;
		}
		_e.updatePose();
		const int cam = selectCamera(_e._cameraRegions, _e._playerPosition, int(_e._cameraIndex));
		if (cam >= 0 && uint(cam) < _e._cameras.size())
			_e.loadBackground(uint(cam));
	};

	// r316 Ladder AEV[0] <-> AEV[1], Compactor Switch AEV[3], Freight Elevator AEV[5]
	if (_stage == 3 && _room == 0x16) {
		if (0 < _e._events.size() && 1 < _e._events.size()) {
			if (pp.y() > 400.f && nearEventOrInside(_e._events[0], pp, pyaw, 85.f)) {
				snapLadderLanding(_e._events[1]);
				return true;
			}
			if (pp.y() <= 400.f && nearEventOrInside(_e._events[1], pp, pyaw, 85.f)) {
				snapLadderLanding(_e._events[0]);
				return true;
			}
		}
		if (3 < _e._events.size() && nearEventOrInside(_e._events[3], pp, pyaw, 85.f)) {
			if (_e._progress.campaign.get(1, kFlagR316CrateCompacted))
				return _e.showMessage("The crushed crate shattered inside the disposal press.");
			if (!_e._progress.campaign.get(1, kFlagR318CrateSent) || !_cratePositioned)
				return _e.showMessage("A heavy disposal press. There is nothing loaded inside it.");
			if (_e.showMessage("Activate the disposal compactor press?<YN>", true)) {
				_pendingDialog = kDialogR316CompactorSwitch;
				return true;
			}
		}
		if (5 < _e._events.size() && nearEventOrInside(_e._events[5], pp, pyaw, 85.f)) {
			if (_e.showMessage("Take the freight elevator back up to the cave power room?<YN>", true)) {
				_pendingDialog = kDialogR316RideElevator;
				return true;
			}
		}
		return false;
	}

	// r317 Timed Lever AEV[6] (45s timer) & Hook Slot AEV[5]
	if (_stage == 3 && _room == 0x17) {
		if (6 < _e._events.size() && nearEventOrInside(_e._events[6], pp, pyaw, 85.f)) {
			if (_e._progress.campaign.get(1, kFlagR317DoorUnlocked))
				return _e.showMessage("The stone door mechanism is already locked open.");
			if (_e.showMessage("There is an iron lever. Pull it?<YN>", true)) {
				_pendingDialog = kDialogR317PullLever;
				return true;
			}
		}
		const bool atHook = (5 < _e._events.size() && nearEventOrInside(_e._events[5], pp, pyaw, 85.f)) ||
		                    (1 < _e._events.size() && nearEventOrInside(_e._events[1], pp, pyaw, 85.f));
		if (atHook && !_e._progress.campaign.get(1, kFlagR317DoorUnlocked)) {
			return _e.showMessage(_r317LeverTimer > 0.f
			                      ? "A mounting hook has protruded beside the sealed stone door!"
			                      : "A recessed slot beside the sealed stone door. The hook inside is retracted.");
		}
		return false;
	}

	// r319 Ladder AEV[0..2] & Hatch AEV[4] -> r314 Cabin
	if (_stage == 3 && _room == 0x19) {
		if (0 < _e._events.size() && 2 < _e._events.size()) {
			if (pp.y() < 300.f && (nearEventOrInside(_e._events[0], pp, pyaw, 85.f) || nearEventOrInside(_e._events[1], pp, pyaw, 85.f))) {
				snapLadderLanding(_e._events[2]);
				return true;
			}
			if (pp.y() >= 300.f && nearEventOrInside(_e._events[2], pp, pyaw, 85.f)) {
				snapLadderLanding(_e._events[0]);
				return true;
			}
		}
		if (4 < _e._events.size() && nearEventOrInside(_e._events[4], pp, pyaw, 85.f) &&
		    !_e._progress.campaign.get(1, kFlagR319HatchUnlocked)) {
			if (_e.showMessage("Unlatch the ladder hatch leading up to the cabin?<YN>", true)) {
				_pendingDialog = kDialogR319OpenHatch;
				return true;
			}
		}
		return false;
	}

	// r315 Ladder AEV[13] <-> AEV[1] & 4 Corner Pillars interact push
	if (_stage == 3 && _room == 0x15) {
		if (13 < _e._events.size() && 1 < _e._events.size()) {
			if (pp.y() > 500.f && nearEventOrInside(_e._events[13], pp, pyaw, 85.f)) {
				snapLadderLanding(_e._events[1]);
				return true;
			}
			if (pp.y() <= 500.f && nearEventOrInside(_e._events[1], pp, pyaw, 85.f)) {
				snapLadderLanding(_e._events[13]);
				return true;
			}
		}
		if (!_e._progress.campaign.get(1, kFlagR315CoffinOpened)) {
			for (uint i = 0; i < 4; ++i) {
				if (_e._progress.campaign.get(1, kFlagR315Pillar0 + i))
					continue;
				if ((pp - _props[i].position).length() < 95.f) {
					_e._progress.campaign.set(1, kFlagR315Pillar0 + i);
					_props[i].visible = false;
					if (_e._sound)
						_e._sound->roomCue(0x16);
					checkR315PillarsComplete();
					return true;
				}
			}
		}
		return false;
	}

	// r305 Courtyard Fountain sockets AEV[6] (Wolf), AEV[7] (Eagle) & Lab Elevator AEV[1..4]
	if (_stage == 3 && _room == 0x05) {
		const bool eagleSet = _e._progress.campaign.get(1, 203);
		const bool wolfSet = _e._progress.campaign.get(1, 204);
		if (6 < _e._events.size() && nearEventOrInside(_e._events[6], pp, pyaw, 85.f) && !wolfSet) {
			const GameMessage *m4 = findMessageById(_e._roomMessages, 4);
			return _e.showMessage(m4 ? sanitizeRoomMessage(m4->text, false)
			                         : Common::String("There is a round hollow with a wolf relief carved beside it."));
		}
		if (7 < _e._events.size() && nearEventOrInside(_e._events[7], pp, pyaw, 85.f) && !eagleSet) {
			const GameMessage *m1 = findMessageById(_e._roomMessages, 1);
			return _e.showMessage(m1 ? sanitizeRoomMessage(m1->text, false)
			                         : Common::String("There is a round hollow with an eagle relief carved beside it."));
		}
		if (eagleSet && wolfSet) {
			for (uint ev = 1; ev <= 4 && ev < _e._events.size(); ++ev) {
				if (nearEventOrInside(_e._events[ev], pp, pyaw, 90.f)) {
					if (_e.showMessage("Descend on the hidden fountain elevator?<YN>", true)) {
						_pendingDialog = kDialogR305RideLabElevator;
						return true;
					}
				}
			}
		}
		return false;
	}

	return false;
}

// ---------------------------------------------------------------------------
// Dialog
// ---------------------------------------------------------------------------

bool UndergroundCavesOwner::dialog(bool accept) {
	if (_pendingDialog == kDialogNone)
		return false;

	if (accept && _e._dialogPage + 1 < _e._dialogPages.size()) {
		++_e._dialogPage;
		_e._dialogRevealMs = 0;
		_e._dialogRevealAll = false;
		return true;
	}

	const PendingDialog action = _pendingDialog;
	_pendingDialog = kDialogNone;
	_e._dialogPages.clear();
	_e._dialogPage = 0;

	switch (action) {
	case kDialogR309TakeShaft:
		if (accept) {
			if (_e.loadInventoryIcon(122) && _e._progress.collectPickup(122, 1, 452, 1)) {
				if (_e._sound)
					_e._sound->pickup();
				_e.showMessage("Obtained the Shaft.");
			} else {
				_e._notice = "There is no room in your inventory.";
				_e._noticeUntil = _e._system->getMillis() + 4000;
			}
		}
		return true;

	case kDialogR309OpenPanel:
		if (accept) {
			_r309KeypadOpen = true;
			_r309Cursor = 0;
			_r309EnteredCount = 0;
		}
		return true;

	case kDialogR309RideElevator:
		if (accept) {
			const int d = findDoorToRoom(3, 0x16);
			if (d >= 0) {
				_e._doors[d].enabled = true;
				_e.useDoor(-1, d);
			}
		}
		return true;

	case kDialogR30aTakeHexCrank:
		if (accept) {
			if (_e.loadInventoryIcon(61) && _e._progress.collectPickup(61, 1, 456, 1)) {
				_e._progress.campaign.set(1, kFlagCaveHuntersArmed);
				if (3 < _e._events.size())
					_e._events[3].enabled = false;
				if (_e._sound)
					_e._sound->pickup();
				_e.showMessage("Obtained the Hex Crank! Rapid footsteps echo from the cavern passages!");
			} else {
				_e._notice = "There is no room in your inventory.";
				_e._noticeUntil = _e._system->getMillis() + 4000;
			}
		}
		return true;

	case kDialogR30bTakeFlamethrower:
		if (accept) {
			Inventory next = _e._progress.inventory;
			bool placed = false;
			const uint rounds = MIN<uint>(240, firearmCapacity(12));
			for (uint i = 0; i < next.capacity; ++i) {
				if (!next.slots[i].item) {
					next.slots[i].item = 12;
					next.slots[i].quantity = 1;
					next.slots[i].ammunition = rounds;
					placed = true;
					break;
				}
			}
			if (placed && next.valid() && _e.loadInventoryIcon(12)) {
				_e._progress.inventory = next;
				_e._progress.campaign.set(1, kFlagR30bFlamethrowerOff);
				if (_propCount > 0)
					_props[0].visible = false;
				setDoorEnabledToRoom(3, 0x07, false);
				if (_e._sound)
					_e._sound->pickup();
				_e.showMessage("Taken the Flamethrower. A heavy bolt locked the tunnel exit behind you!");
			} else {
				_e._notice = "There is no room in your inventory.";
				_e._noticeUntil = _e._system->getMillis() + 4000;
			}
		}
		return true;

	case kDialogR30bReturnFlamethrower:
		if (accept && consumeInventoryItem(12)) {
			_e._progress.campaign.set(1, kFlagR30bFlamethrowerOff, false);
			if (_propCount > 0)
				_props[0].visible = true;
			setDoorEnabledToRoom(3, 0x07, true);
			if (_e._sound)
				_e._sound->confirm();
			_e.showMessage("Placed the Flamethrower back on the bracket. The exit lock disengaged.");
		}
		return true;

	case kDialogR30dMapConfirm:
		if (accept) {
			_e._progress.campaign.set(3, 469);
			_e._mapData.revealMapItem(305, _e._progress.campaign);
			if (_propCount > 1)
				_props[1].visible = false;
			if (_e._sound)
				_e._sound->pickup();
			_e.showMessage("Obtained the Courtyard B1 Map.");
		}
		return true;

	case kDialogR318ConveyorSwitch:
		if (accept) {
			_e._progress.campaign.set(1, kFlagR318CrateSent);
			if (_propCount > 0)
				_props[0].visible = false;
			if (_e._sound)
				_e._sound->roomCue(0x14);
			_e.showMessage("The conveyor lift lowered the wooden crate down to the lower catacombs!");
		}
		return true;

	case kDialogR316CompactorSwitch:
		if (accept) {
			_e._progress.campaign.set(1, kFlagR316CrateCompacted);
			if (_propCount > 0)
				_props[0].visible = false;
			if (4 < _e._events.size())
				_e._events[4].enabled = true;
			if (_e._sound)
				_e._sound->roomCue(0x16);
			_e.showMessage("The press crushed the wooden crate, revealing a Broken Flamethrower inside!");
		}
		return true;

	case kDialogR316RideElevator:
		if (accept) {
			const int d = findDoorToRoom(3, 0x09);
			if (d >= 0) {
				_e._doors[d].enabled = true;
				_e.useDoor(-1, d);
			}
		}
		return true;

	case kDialogR317PullLever:
		if (accept) {
			_r317LeverTimer = 1350.f; // 45 seconds @ 30Hz
			if (_e._sound)
				_e._sound->roomCue(0x14);
			_e._notice = "The wall hook raised! Place a counterweight before the 45s timer expires!";
			_e._noticeUntil = _e._system->getMillis() + 5000;
		}
		return true;

	case kDialogR319OpenHatch:
		if (accept) {
			_e._progress.campaign.set(1, kFlagR319HatchUnlocked);
			setDoorEnabledToRoom(3, 0x14, true);
			const int d = findDoorToRoom(3, 0x14);
			if (d >= 0)
				_e.useDoor(-1, d);
		}
		return true;

	case kDialogR315BarryGunChoice:
		if (accept) {
			// Yes -> Barry survives! Set (0, 37)
			_e._progress.campaign.set(0, 37);
			_e.showMessage("Barry: Thanks, Jill! Stand back — push those four corner pillars off the cliff to open the coffin!");
		} else {
			// No -> Clear (0, 37) and drop Barry's 44 Magnum (item 15, qty 6) on walkable altar floor
			_e._progress.campaign.set(0, 37, false);
			if (2 < _e._events.size() && !_e._progress.campaign.get(3, 415)) {
				Math::Vector3d center = (12 < _e._events.size() && !_e._events[12].polygon.empty())
				                        ? eventCenter(_e._events[12], 1.2f)
				                        : Math::Vector3d(-1593.5f, 301.2f, -1297.4f);
				Math::Vector3d dropPos = center + Math::Vector3d(55.f, 0.f, 120.f);
				float dfy = dropPos.y();
				if (floorHeight(_e._collisionMesh, dropPos.x(), dropPos.z(), dropPos.y(), 80.f, 80.f, dfy))
					dropPos.y() = dfy;
				RoomPickup mag;
				mag.item = 15;
				mag.quantity = MIN<uint>(6, firearmCapacity(15));
				mag.collectedBit = 415;
				mag.event = 2;
				mag.sourceFlags = 0x08;
				mag.position = dropPos + Math::Vector3d(0.f, 4.f, 0.f);
				_e._events[2].enabled = true;
				_e._events[2].areaType = 1;
				_e._events[2].type = 4;
				_e._events[2].floor = int(floorf(dropPos.y() / 50.f)) - 1;
				_e._events[2].height = 4;
				_e._events[2].polygon.clear();
				_e._events[2].polygon.push_back(Math::Vector2d(dropPos.x() - 40.f, dropPos.z() - 40.f));
				_e._events[2].polygon.push_back(Math::Vector2d(dropPos.x() + 40.f, dropPos.z() - 40.f));
				_e._events[2].polygon.push_back(Math::Vector2d(dropPos.x() + 40.f, dropPos.z() + 40.f));
				_e._events[2].polygon.push_back(Math::Vector2d(dropPos.x() - 40.f, dropPos.z() + 40.f));
				_e._pickups.push_back(mag);
				_e.loadPickupModels(_e._pickups);
			}
			_e.showMessage("Lisa's shackles slam into Barry, knocking him into the chasm! Barry's .44 Magnum lies at your feet!");
		}
		return true;

	case kDialogR305RideLabElevator:
		if (accept) {
			const int d = findDoorToRoom(5, 0x00);
			if (d >= 0) {
				_e._doors[d].enabled = true;
				_e.useDoor(-1, d);
			}
		}
		return true;

	default:
		break;
	}
	return false;
}

// ---------------------------------------------------------------------------
// Use Item
// ---------------------------------------------------------------------------

bool UndergroundCavesOwner::useItem(uint item) {
	if (!_loaded || _failed || busy())
		return false;

	const Math::Vector3d &pp = _e._playerPosition;
	const float pyaw = _e._playerYaw;

	// r106: Use Stone & Metal Object (item 53) x2 on AEV[26] / AEV[24] -> unlocks ADR[7] -> r31a
	if (_stage == 1 && _room == 0x06 && item == 53) {
		const bool both = _e._progress.campaign.get(1, kFlagR106CrestFirst) && _e._progress.campaign.get(1, kFlagR106CrestSecond);
		if (both)
			return false;
		const bool atGate = (26 < _e._events.size() && nearEventOrInside(_e._events[26], pp, pyaw, 85.f)) ||
		                    (24 < _e._events.size() && nearEventOrInside(_e._events[24], pp, pyaw, 85.f));
		if (!atGate || !consumeInventoryItem(53))
			return false;
		_e._inventoryOpen = false;
		_e._inventoryMenu = _e._inventoryHeader = -1;
		if (!_e._progress.campaign.get(1, kFlagR106CrestFirst)) {
			_e._progress.campaign.set(1, kFlagR106CrestFirst);
			if (_e._sound)
				_e._sound->confirm();
			_e.showMessage("Fitted the first Stone & Metal Object into the gate. One octagonal recess remains.");
		} else {
			_e._progress.campaign.set(1, kFlagR106CrestSecond);
			if (_propCount > 0)
				_props[0].visible = false;
			setDoorEnabledToRoom(3, 0x1a, true);
			if (_e._sound)
				_e._sound->pianoGateCue(0);
			_e.showMessage("Fitted the second Stone & Metal Object! The iron gate unlocked, opening the passage underground!");
		}
		return true;
	}

	// r307: Use Hex Crank (item 61) on AEV[0] -> toggles rotating wall ido133 & r3071_no, unlocking ADR[2] -> r30b
	if (_stage == 3 && _room == 0x07 && item == 61) {
		if (!(0 < _e._events.size() && nearEventOrInside(_e._events[0], pp, pyaw, 85.f)))
			return false;
		const bool nextOpen = !_e._progress.campaign.get(1, kFlagR307WallOpen);
		_e._progress.campaign.set(1, kFlagR307WallOpen, nextOpen);
		setDoorEnabledToRoom(3, 0x0b, nextOpen);
		rebuildAuxCollision("room\\sbc\\st03\\r307\\r3071_no", !nextOpen);
		if (_propCount > 0) {
			_props[0].euler.y() = nextOpen ? float(M_PI * 0.5) : 0.f;
			poseCaveProp(nullptr, nullptr, nullptr, false, nullptr, _props[0], _e._status);
		}
		_e._inventoryOpen = false;
		_e._inventoryMenu = _e._inventoryHeader = -1;
		if (_e._sound)
			_e._sound->roomCue(0x40);
		_e.showMessage(nextOpen ? "Turned the Hex Crank. A section of the cave wall rotated open!"
		                        : "Turned the Hex Crank. The rotating cave wall closed.");
		return true;
	}

	// r309: Use Cylinder Shaft (item 124) on AEV[4/7/8/9] -> consumes 124 and opens 4-2-3-1 Roman numeral keypad
	if (_stage == 3 && _room == 0x09 && item == 124 && !_e._progress.campaign.get(1, kFlagR309ShaftInserted)) {
		bool atPanel = false;
		const uint panelEvs[4] = {4, 7, 8, 9};
		for (uint i = 0; i < 4; ++i) {
			if (panelEvs[i] < _e._events.size() && nearEventOrInside(_e._events[panelEvs[i]], pp, pyaw, 90.f))
				atPanel = true;
		}
		if (!atPanel || !consumeInventoryItem(124))
			return false;
		_e._progress.campaign.set(1, kFlagR309ShaftInserted);
		_e._inventoryOpen = false;
		_e._inventoryMenu = _e._inventoryHeader = -1;
		if (_e._sound)
			_e._sound->confirm();
		_r309KeypadOpen = true;
		_r309Cursor = 0;
		_r309EnteredCount = 0;
		return true;
	}

	// r30b: Use Flamethrower (item 12) on bracket AEV[0]/AEV[7] to put it back & re-enable ADR -> r307
	if (_stage == 3 && _room == 0x0b && item == 12 && _e._progress.campaign.get(1, kFlagR30bFlamethrowerOff)) {
		const bool atBracket = (0 < _e._events.size() && nearEventOrInside(_e._events[0], pp, pyaw, 85.f)) ||
		                       (7 < _e._events.size() && nearEventOrInside(_e._events[7], pp, pyaw, 85.f));
		if (!atBracket || !consumeInventoryItem(12))
			return false;
		_e._progress.campaign.set(1, kFlagR30bFlamethrowerOff, false);
		if (_propCount > 0)
			_props[0].visible = true;
		setDoorEnabledToRoom(3, 0x07, true);
		_e._inventoryOpen = false;
		_e._inventoryMenu = _e._inventoryHeader = -1;
		if (_e._sound)
			_e._sound->confirm();
		_e.showMessage("Returned the Flamethrower to the bracket, unlocking the tunnel door.");
		return true;
	}

	// r30c: Use Flamethrower (item 12) or Knife (1 / 2) near Webbed Door AEV[1] -> clears webs & enables ADR[1] -> r30d
	if (_stage == 3 && _room == 0x0c && (item == 12 || item == 1 || item == 2) &&
	    !_e._progress.campaign.get(1, kFlagR30cWebsCleared)) {
		const bool atWeb = (1 < _e._events.size() && nearEventOrInside(_e._events[1], pp, pyaw, 100.f)) ||
		                   ((pp - _r30cWebCenter).length() < 120.f);
		if (!atWeb)
			return false;
		_e._inventoryOpen = false;
		_e._inventoryMenu = _e._inventoryHeader = -1;
		clearR30cWebs();
		return true;
	}

	// r30d: Use Flamethrower (item 12) on Hook AEV[1] -> permanently mounts 12 and unlocks ADR[1] -> r30f
	if (_stage == 3 && _room == 0x0d && item == 12 && !_e._progress.campaign.get(1, kFlagR30dFlamethrowerSet)) {
		if (!(1 < _e._events.size() && nearEventOrInside(_e._events[1], pp, pyaw, 90.f)))
			return false;
		if (!consumeInventoryItem(12))
			return false;
		_e._progress.campaign.set(1, kFlagR30dFlamethrowerSet);
		if (_propCount > 0)
			_props[0].visible = true;
		setDoorEnabledToRoom(3, 0x0f, true);
		_e._inventoryOpen = false;
		_e._inventoryMenu = _e._inventoryHeader = -1;
		if (_e._sound)
			_e._sound->confirm();
		_e.showMessage("Hooked the Flamethrower onto the stone lever! The sealed door to the next tunnel unlocked!");
		return true;
	}

	// r30f: Use Hex Crank (item 61) on AEV[1] -> rotates turntable ido134 (0..3 steps; 3 aligns dodge recess)
	if (_stage == 3 && _room == 0x0f && item == 61) {
		if (!(1 < _e._events.size() && nearEventOrInside(_e._events[1], pp, pyaw, 85.f)))
			return false;
		const uint nextStep = (r30fTurntableStep(_e._progress.campaign) + 1) & 3U;
		setR30fTurntableStep(_e._progress.campaign, nextStep);
		if (_propCount > 0) {
			_props[0].euler.y() = float(nextStep) * float(M_PI * 0.5);
			poseCaveProp(nullptr, nullptr, nullptr, false, nullptr, _props[0], _e._status);
		}
		_e._inventoryOpen = false;
		_e._inventoryMenu = _e._inventoryHeader = -1;
		if (_e._sound)
			_e._sound->roomCue(0x40);
		_e.showMessage(nextStep == 3
		               ? "Turned the Hex Crank (3/3). The side recess in the wall is now aligned!"
		               : Common::String::format("Turned the Hex Crank. The floor turntable rotated (%u/3).", nextStep));
		return true;
	}

	// r306: Use Hex Crank (item 61) on AEV[3] -> extends wall ido047 pushing Goddess Statue onto floor
	if (_stage == 3 && _room == 0x06 && item == 61) {
		if (!(3 < _e._events.size() && nearEventOrInside(_e._events[3], pp, pyaw, 85.f)))
			return false;
		_r306WallExtended = !_r306WallExtended;
		if (_propCount > 1) {
			_props[1].position.x() += _r306WallExtended ? -75.f : 75.f;
			poseCaveProp(nullptr, nullptr, nullptr, false, nullptr, _props[1], _e._status);
		}
		if (_r306WallExtended && !_e._progress.campaign.get(1, kFlagR306StatueSolved) && _propCount > 0) {
			_props[0].position = (_props[0].position + _r306TurntablePos) * 0.5f;
			poseCaveProp(nullptr, nullptr, nullptr, false, nullptr, _props[0], _e._status);
		}
		_e._inventoryOpen = false;
		_e._inventoryMenu = _e._inventoryHeader = -1;
		if (_e._sound)
			_e._sound->roomCue(0x40);
		_e.showMessage("Turned the Hex Crank. The stone wall thrust outward, pushing the Goddess Statue clear of the corner!");
		return true;
	}

	// r317: Use Broken Flamethrower (item 107) on Hook AEV[5]/AEV[1] while 45s lever timer is active -> unlocks ADR -> r319
	if (_stage == 3 && _room == 0x17 && item == 107 && !_e._progress.campaign.get(1, kFlagR317DoorUnlocked)) {
		const bool atHook = (5 < _e._events.size() && nearEventOrInside(_e._events[5], pp, pyaw, 95.f)) ||
		                    (1 < _e._events.size() && nearEventOrInside(_e._events[1], pp, pyaw, 95.f));
		if (!atHook)
			return false;
		_e._inventoryOpen = false;
		_e._inventoryMenu = _e._inventoryHeader = -1;
		if (_r317LeverTimer <= 0.f) {
			_e.showMessage("The mounting hook is retracted inside the wall. Pull the lever first!");
			return true;
		}
		if (!consumeInventoryItem(107))
			return false;
		_r317LeverTimer = 0.f;
		_e._progress.campaign.set(1, kFlagR317DoorUnlocked);
		setDoorEnabledToRoom(3, 0x19, true);
		if (_e._sound)
			_e._sound->confirm();
		_e.showMessage("Hung the Broken Flamethrower on the raised hook! The heavy stone door unlocked!");
		return true;
	}

	// r305 Courtyard Fountain: Wolf Medal (52) on AEV[6] -> (1, 204); Eagle Medal (51) on AEV[7] -> (1, 203)
	if (_stage == 3 && _room == 0x05 && (item == 51 || item == 52)) {
		const bool isEagle = (item == 51);
		const uint targetEv = isEagle ? 7 : 6;
		const uint otherEv = isEagle ? 6 : 7;
		const uint flagBit = isEagle ? 203 : 204;
		if (_e._progress.campaign.get(1, flagBit))
			return false;
		const uint altEv = isEagle ? 2 : 1;
		const bool atSocket = (targetEv < _e._events.size() && nearEventOrInside(_e._events[targetEv], pp, pyaw, 95.f)) ||
		                      (altEv < _e._events.size() && nearEventOrInside(_e._events[altEv], pp, pyaw, 95.f)) ||
		                      (otherEv < _e._events.size() && nearEventOrInside(_e._events[otherEv], pp, pyaw, 65.f));
		if (!atSocket || !consumeInventoryItem(item))
			return false;
		_e._progress.campaign.set(1, flagBit);
		_e._inventoryOpen = false;
		_e._inventoryMenu = _e._inventoryHeader = -1;
		updateR305FountainState();
		if (_e._sound)
			_e._sound->confirm();
		const bool both = _e._progress.campaign.get(1, 203) && _e._progress.campaign.get(1, 204);
		if (both) {
			_e.showMessage(isEagle
			               ? "Fitted the Eagle Medal! Both medals are in place — the fountain water drained away, revealing a hidden elevator to the Laboratory!"
			               : "Fitted the Wolf Medal! Both medals are in place — the fountain water drained away, revealing a hidden elevator to the Laboratory!");
		} else {
			const GameMessage *m = findMessageById(_e._roomMessages, isEagle ? 2 : 5);
			_e.showMessage(m ? sanitizeRoomMessage(m->text, false)
			                 : Common::String(isEagle ? "Fitted the Eagle Medal into the hollow." : "Fitted the Wolf Medal into the hollow."));
		}
		return true;
	}

	return false;
}

// ---------------------------------------------------------------------------
// Handle Key (r309 4-button Roman numeral sequence: 4 - 2 - 3 - 1 / IV - II - III - I)
// ---------------------------------------------------------------------------

bool UndergroundCavesOwner::handleKey(Common::KeyCode key, bool pressed, bool repeat) {
	if (!_r309KeypadOpen)
		return false;
	if (!pressed || repeat)
		return true;

	if (key == Common::KEYCODE_ESCAPE || key == Common::KEYCODE_BACKSPACE) {
		_r309KeypadOpen = false;
		return true;
	}

	uint chosenButton = 0;
	if (key == Common::KEYCODE_LEFT || key == Common::KEYCODE_a) {
		_r309Cursor = (_r309Cursor + 3) & 3U;
		return true;
	} else if (key == Common::KEYCODE_RIGHT || key == Common::KEYCODE_d) {
		_r309Cursor = (_r309Cursor + 1) & 3U;
		return true;
	} else if (key >= Common::KEYCODE_1 && key <= Common::KEYCODE_4) {
		chosenButton = uint(key - Common::KEYCODE_0);
		_r309Cursor = chosenButton - 1;
	} else if (key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER || key == Common::KEYCODE_SPACE) {
		chosenButton = _r309Cursor + 1;
	}

	if (chosenButton >= 1 && chosenButton <= 4 && _r309EnteredCount < 4) {
		_r309Entered[_r309EnteredCount++] = chosenButton;
		if (_e._sound)
			_e._sound->confirm();
		if (_r309EnteredCount == 4) {
			if (_r309Entered[0] == 4 && _r309Entered[1] == 2 && _r309Entered[2] == 3 && _r309Entered[3] == 1) {
				_r309KeypadOpen = false;
				_e._progress.campaign.set(1, kFlagR309PowerRestored);
				setDoorEnabledToRoom(3, 0x16, true);
				if (_e._sound)
					_e._sound->roomCue(0x14);
				const GameMessage *m0 = findMessageById(_e._roomMessages, 0);
				_e.showMessage(m0 ? sanitizeRoomMessage(m0->text, false)
				                  : Common::String("Entered IV - II - III - I! The generator roared to life, powering the freight elevator!"));
			} else {
				_r309EnteredCount = 0;
				_e._notice = "Wrong switch sequence! Resetting panel (Hint: IV - II - III - I).";
				_e._noticeUntil = _e._system->getMillis() + 3500;
			}
		}
	}
	return true;
}

// ---------------------------------------------------------------------------
// Draw & Overlay
// ---------------------------------------------------------------------------

void UndergroundCavesOwner::draw(Graphics::Surface &surface, const RoomProjection &projection, Common::Array<float> &depth, const ActorFlash &flash) {
	if (!_loaded || _e._customRoom || _e._stage != _stage || _e._room != _room)
		return;

	RoomDiffuseLighting lighting;
	const bool hasLight = prepareRoomDiffuseLighting(_e._roomGeometry, flash.roomCut, flash.lightGroup, lighting, _e._status);

	for (uint i = 0; i < _propCount; ++i) {
		const PropActor &p = _props[i];
		if (!p.loaded || !p.visible || p.pose.empty())
			continue;
		if (hasLight)
			drawRoomModelBanded(surface, p.model, projection, Math::Vector3d(), 0.f, depth, p.pose, p.normals, lighting, flash);
		else
			drawPlayer(surface, p.model.mesh, projection, Math::Vector3d(), 0.f, depth, &p.model.materials, &p.model.textures, &p.pose, &flash, &p.normals);
	}

	for (uint i = 0; i < _customEnemies.size(); ++i) {
		const CustomEnemy &ce = _customEnemies[i];
		if (!ce.active || ce.pose.empty() || ce.modelIndex >= _enemyModels.size())
			continue;
		const EnemyModel &em = _enemyModels[ce.modelIndex];
		SceneActorModel actorModel;
		actorModel.mesh = em.mesh;
		actorModel.materials = em.materials;
		actorModel.textures = em.textures;
		if (hasLight)
			drawRoomModelBanded(surface, actorModel, projection, ce.position, ce.yaw, depth, ce.pose, ce.normals, lighting, flash);
		else
			drawPlayer(surface, em.mesh, projection, ce.position, ce.yaw, depth, &em.materials, &em.textures, &ce.pose, &flash, &ce.normals);
	}
}

void UndergroundCavesOwner::drawOverlay(Graphics::Surface &screen) const {
	const float uiScale = screen.w / 800.0f;

	// r317 45-second timed hook HUD indicator
	if (_stage == 3 && _room == 0x17 && _r317LeverTimer > 0.f && !_e._progress.campaign.get(1, kFlagR317DoorUnlocked)) {
		const uint secs = uint(ceilf(_r317LeverTimer / 30.f));
		const Common::String hud = Common::String::format("HOOK RAISED: %02us", secs);
		const uint32 amber = screen.format.RGBToColor(245, 200, 90);
		_e._dialogFont.drawString(&screen, Common::U32String(hud), int(24 * uiScale), int(24 * uiScale), int(300 * uiScale), amber);
	}

	if (!_r309KeypadOpen)
		return;

	const int boxW = int(roundf(500 * uiScale));
	const int boxH = int(roundf(165 * uiScale));
	const int left = (screen.w - boxW) / 2;
	const int top = (screen.h - boxH) / 2;
	for (int y = MAX(0, top); y < MIN<int>(screen.h, top + boxH); ++y) {
		for (int x = MAX(0, left); x < MIN<int>(screen.w, left + boxW); ++x) {
			byte r, g, b;
			screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(x, y)), r, g, b);
			WRITE_UINT32(screen.getBasePtr(x, y), screen.format.RGBToColor(r * 65 / 255, g * 70 / 255, b * 78 / 255));
		}
	}
	const uint32 white = screen.format.RGBToColor(220, 224, 228);
	const uint32 amber = screen.format.RGBToColor(245, 200, 95);
	const uint32 green = screen.format.RGBToColor(120, 228, 175);

	_e._dialogFont.drawString(&screen, Common::U32String("ELEVATOR POWER PANEL  (Cylinder: IV - II - III - I)"),
	                          left + int(20 * uiScale), top + int(16 * uiScale), boxW - int(40 * uiScale), white);

	static const char *const romans[4] = {"I (1)", "II (2)", "III (3)", "IV (4)"};
	for (uint i = 0; i < 4; ++i) {
		const Common::String label = (_r309Cursor == i)
		                             ? Common::String::format("[%s]", romans[i])
		                             : Common::String::format(" %s ", romans[i]);
		_e._dialogFont.drawString(&screen, Common::U32String(label),
		                          left + int((24 + i * 98) * uiScale), top + int(54 * uiScale),
		                          int(94 * uiScale), _r309Cursor == i ? amber : white);
	}

	Common::String progress = "Entered: ";
	for (uint i = 0; i < 4; ++i) {
		if (i > 0)
			progress += " - ";
		if (i < _r309EnteredCount) {
			const uint v = _r309Entered[i];
			progress += (v == 1 ? "I" : v == 2 ? "II" : v == 3 ? "III" : "IV");
		} else {
			progress += "_";
		}
	}
	_e._dialogFont.drawString(&screen, Common::U32String(progress),
	                          left + int(24 * uiScale), top + int(94 * uiScale), boxW - int(48 * uiScale), amber);
	_e._dialogFont.drawString(&screen, Common::U32String("Left/Right + Enter or 1-4: press switch   Esc: close"),
	                          left + int(20 * uiScale), top + int(130 * uiScale), boxW - int(40 * uiScale), green);
}

bool UndergroundCavesOwner::busy() const {
	return _r309KeypadOpen || _boulderRolling;
}

bool UndergroundCavesOwner::dialogChoice() const {
	return _pendingDialog != kDialogNone;
}

uint UndergroundCavesOwner::mapCamera(uint cut) const {
	return cut;
}

} // namespace HD
} // namespace Reevengi
