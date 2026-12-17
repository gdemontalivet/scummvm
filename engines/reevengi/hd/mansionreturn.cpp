/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "engines/reevengi/hd/mansionreturn.h"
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
	kFlagR215LightsOff = 260,
	kFlagR119RebeccaScream = 261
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

bool nearEventOrInside(const RoomEvent &ev, const Math::Vector3d &pos, float yaw, float reach = 65.f) {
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

Common::String sanitizeRoomMessage(const Common::String &raw, bool keepChoice, bool *hadYnOut = nullptr) {
	Common::String out;
	bool sawYn = false;
	for (uint i = 0; i < raw.size(); ++i) {
		if (raw[i] == '<') {
			uint end = i + 1;
			while (end < raw.size() && raw[end] != '>')
				++end;
			if (end >= raw.size())
				break;
			const Common::String tag(raw.c_str() + i + 1, raw.c_str() + end);
			if (tag == "YN") {
				sawYn = true;
			} else if (tag == "PAGE" || tag == "OC" || tag == "CNTR" || tag == "/CNTR" ||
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
	if (hadYnOut)
		*hadYnOut = sawYn;
	out.trim();
	if (out.empty())
		out = "...";
	if (keepChoice)
		out += "<YN>";
	return out;
}

int findFileIdForBit(const ItemRules &rules, uint collectedBit) {
	for (uint i = 0; i < rules.fileMenu.size(); ++i) {
		if (rules.fileMenu[i].collectedBit == collectedBit) {
			const uint id = rules.fileMenu[i].group * 5 + rules.fileMenu[i].slot;
			if (id == 13 && collectedBit == 497)
				return 23;
			return int(id);
		}
	}
	if (collectedBit == 500)
		return 3;
	if (collectedBit == 486)
		return 7;
	if (collectedBit == 498)
		return 19;
	if (collectedBit == 497)
		return 23;
	return -1;
}

bool readArcEntry(Common::SeekableReadStream &file, const ArcIndex &arc, const Common::String &path, uint32 type, Common::Array<byte> &data, Common::String &error) {
	for (uint i = 0; i < arc.entries().size(); ++i) {
		if (arc.entries()[i].path == path && (!type || arc.entries()[i].type == type))
			return arc.readEntry(file, i, data, error);
	}
	error = "Missing archive entry: " + path;
	return false;
}

void appendMeshFiltered(SceneMesh &dst, const SceneMesh &src, uint32 queryMask) {
	const uint base = dst.vertices.size();
	for (uint i = 0; i < src.vertices.size(); ++i)
		dst.vertices.push_back(src.vertices[i]);
	for (uint i = 0; i < src.triangles.size(); ++i) {
		SceneTriangle tri = src.triangles[i];
		if (!collisionAttributeMatches(queryMask, tri.collisionFlags))
			continue;
		for (uint v = 0; v < 3; ++v)
			tri.vertex[v] += base;
		dst.triangles.push_back(tri);
	}
	if (!src.vertices.empty()) {
		for (uint a = 0; a < 3; ++a) {
			dst.minimum.getData()[a] = MIN(dst.minimum.getData()[a], src.minimum.getData()[a]);
			dst.maximum.getData()[a] = MAX(dst.maximum.getData()[a], src.maximum.getData()[a]);
		}
	}
}

void appendWallBoxBlocker(SceneMesh &dst, const Math::Vector3d &center, float halfX, float halfZ, float minY, float maxY) {
	const uint base = dst.vertices.size();
	const float x0 = center.x() - halfX, x1 = center.x() + halfX;
	const float z0 = center.z() - halfZ, z1 = center.z() + halfZ;
	dst.vertices.push_back(Math::Vector3d(x0, minY, z0));
	dst.vertices.push_back(Math::Vector3d(x1, minY, z0));
	dst.vertices.push_back(Math::Vector3d(x1, minY, z1));
	dst.vertices.push_back(Math::Vector3d(x0, minY, z1));
	dst.vertices.push_back(Math::Vector3d(x0, maxY, z0));
	dst.vertices.push_back(Math::Vector3d(x1, maxY, z0));
	dst.vertices.push_back(Math::Vector3d(x1, maxY, z1));
	dst.vertices.push_back(Math::Vector3d(x0, maxY, z1));
	static const uint quads[4][4] = {
		{0, 1, 5, 4},
		{1, 2, 6, 5},
		{2, 3, 7, 6},
		{3, 0, 4, 7}
	};
	static const float normals[4][3] = {
		{0.f, 0.f, -1.f},
		{1.f, 0.f, 0.f},
		{0.f, 0.f, 1.f},
		{-1.f, 0.f, 0.f}
	};
	for (uint q = 0; q < 4; ++q) {
		SceneTriangle t0, t1;
		t0.vertex[0] = base + quads[q][0];
		t0.vertex[1] = base + quads[q][1];
		t0.vertex[2] = base + quads[q][2];
		t1.vertex[0] = base + quads[q][0];
		t1.vertex[1] = base + quads[q][2];
		t1.vertex[2] = base + quads[q][3];
		t0.surfaceNormal = t1.surfaceNormal = Math::Vector3d(normals[q][0], normals[q][1], normals[q][2]);
		t0.collisionFlags = t1.collisionFlags = 0x300;
		dst.triangles.push_back(t0);
		dst.triangles.push_back(t1);
	}
	dst.minimum.x() = MIN(dst.minimum.x(), x0);
	dst.minimum.y() = MIN(dst.minimum.y(), minY);
	dst.minimum.z() = MIN(dst.minimum.z(), z0);
	dst.maximum.x() = MAX(dst.maximum.x(), x1);
	dst.maximum.y() = MAX(dst.maximum.y(), maxY);
	dst.maximum.z() = MAX(dst.maximum.z(), z1);
}

uint damageForWeaponClass(uint weaponClass, MansionReturnOwner::EnemyKind kind) {
	switch (weaponClass) {
	case 1: return 115; // Knife
	case 2: return 155; // Handgun
	case 3: return 1250; // Magnum
	case 4: return 460; // Shotgun
	case 5:
	case 6: return kind == MansionReturnOwner::kEnemyWebSpinner ? 280 : 200; // Flamethrower
	case 7: return 5000; // Rocket Launcher
	case 8: return 620; // Assault Shotgun
	case 9: return 920; // Grenade Rounds
	case 10: return kind == MansionReturnOwner::kEnemyWebSpinner ? 1400 : 1150; // Flame Rounds
	case 11: return kind == MansionReturnOwner::kEnemyHunter ? 1450 : 950; // Acid Rounds
	case 12: return 2500; // Self-Defense Gun
	case 13: return 210; // Samurai Edge
	case 14: return 2500; // Barry's 44 Magnum
	case 16: return 650; // Handgun critical
	default: return 180;
	}
}

const char *r20cPropModelPath(uint32 type) {
	switch (type) {
	case 0x10: return "model\\ido\\ido017\\ido017";
	case 0x11: return "model\\ido\\ido018\\ido018";
	case 0x1f: return "model\\ido\\ido034\\ido034";
	case 0x20: return "model\\ido\\ido032\\ido032";
	case 0x21: return "model\\ido\\ido033\\ido033";
	case 0x56: return "model\\ido\\ido088\\ido088";
	case 0x76: return "model\\ido\\ido120\\ido120";
	default: return nullptr;
	}
}

const char *r20cAuxSbcPath(uint32 region) {
	switch (region) {
	case 7: return "room\\sbc\\st02\\r20c\\r20c7_empl";
	case 8: return "room\\sbc\\st02\\r20c\\r20c8_no";
	case 9: return "room\\sbc\\st02\\r20c\\r20c9_no";
	case 10: return "room\\sbc\\st02\\r20c\\r20c10_ob";
	case 13: return "room\\sbc\\st02\\r20c\\r20c13_empl";
	default: return nullptr;
	}
}

} // namespace

MansionReturnOwner::MansionReturnOwner(ProbeEngine &e) : _e(e) {}

MansionReturnOwner::~MansionReturnOwner() {}

bool MansionReturnOwner::handlesRoom(uint stage, uint room) {
	if (stage == 1) {
		return room == 0x01 || room == 0x03 || room == 0x09 || room == 0x0a || room == 0x11 || room == 0x19;
	}
	if (stage == 2) {
		return room == 0x02 || room == 0x03 || room == 0x06 || room == 0x07 || room == 0x0c ||
		       room == 0x12 || room == 0x13 || room == 0x15 || room == 0x19 ||
		       room == 0x1a || room == 0x1b;
	}
	if (stage == 3) {
		return room == 0x00 || room == 0x01 || room == 0x02 || room == 0x04;
	}
	return false;
}

bool MansionReturnOwner::combineRedJewelryBox(ProgressState &state, int sourceSlot, int targetSlot) {
	if (!state.inventory.valid())
		return false;
	if (sourceSlot < 0 || targetSlot < 0 || sourceSlot == targetSlot)
		return false;
	if (uint(sourceSlot) >= state.inventory.capacity || uint(targetSlot) >= state.inventory.capacity)
		return false;
	const uint a = state.inventory.slots[sourceSlot].item;
	const uint b = state.inventory.slots[targetSlot].item;
	if (!((a == 102 && b == 72) || (a == 72 && b == 102)))
		return false;
	const uint boxSlot = (a == 102) ? uint(sourceSlot) : uint(targetSlot);
	const uint gemSlot = (a == 72) ? uint(sourceSlot) : uint(targetSlot);
	Inventory next = state.inventory;
	next.slots[boxSlot] = InventorySlot();
	next.slots[boxSlot].item = 26; // Broach (examines into Emblem Key 63)
	next.slots[boxSlot].quantity = 1;
	if (!next.remove(gemSlot, 1) || !next.valid())
		return false;
	state.inventory = next;
	return true;
}

bool MansionReturnOwner::combineRedJewelryBox(ProgressState &state) {
	int boxSlot = -1, gemSlot = -1;
	for (uint i = 0; i < state.inventory.capacity; ++i) {
		if (state.inventory.slots[i].item == 102 && boxSlot < 0)
			boxSlot = int(i);
		else if (state.inventory.slots[i].item == 72 && gemSlot < 0)
			gemSlot = int(i);
	}
	if (boxSlot < 0 || gemSlot < 0)
		return false;
	return combineRedJewelryBox(state, boxSlot, gemSlot);
}

bool MansionReturnOwner::eligible(uint32 elapsed) const {
	const ProbeEngine &e = _e;
	return elapsed && _loaded && !_failed && !e._customRoom && e._stage == _stage && e._room == _room &&
	       e._progress.health && !e._paused && !e._focusPaused && !e._gameMenuOpen &&
	       !e._inventoryOpen && !e._examineOpen && !e._filesOpen && !e._boxOpen && !e._mapOpen &&
	       e._saveMenuMode == ProbeEngine::kSaveMenuNone && !e._doorTransition.active();
}

int MansionReturnOwner::ensureEnemyModel(const char *arcPath, const char *modelPath, const char *motionPath, const Common::Array<uint> &groups) {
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

bool MansionReturnOwner::spawnEnemy(EnemyKind kind, int modelIdx, uint persistentId, const Math::Vector3d &pos, float yaw, float scale, uint hp, bool dormant, uint triggerAev) {
	if (modelIdx < 0 || uint(modelIdx) >= _enemyModels.size())
		return false;
	const ProgressState &st = _loading ? *_loading : _e._progress;
	if (persistentId < 1024 && st.campaign.get(2, persistentId))
		return true;
	CustomEnemy ce;
	ce.kind = kind;
	ce.modelIndex = uint(modelIdx);
	ce.persistentId = persistentId;
	ce.health = ce.maxHealth = hp;
	ce.position = pos;
	float fy = pos.y();
	if (!dormant && floorHeight(_e._collisionMesh, pos.x(), pos.z(), pos.y(), 80.f, 120.f, fy))
		ce.position.y() = fy;
	if (dormant) {
		ce.dropTargetY = fy;
		ce.position.y() = fy + 250.f;
	}
	ce.yaw = yaw;
	ce.scale = scale;
	ce.motion = 0;
	ce.frame = 0.f;
	ce.state = dormant ? 7 : 0;
	ce.triggerAev = triggerAev;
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

void MansionReturnOwner::damagePlayer(uint amount, bool tryPoison50, bool tryPoison35) {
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

void MansionReturnOwner::updateCustomEnemies(float units, uint32 elapsed) {
	if (!elapsed || _customEnemies.empty() || !_e._dialogPages.empty() || _jewelryOverlayOpen)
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
		float moveSpeed = 3.2f, radius = 22.f, attackRange = 95.f;
		if (ce.kind == kEnemyAdder) {
			idleClip = 0; moveClip = 1; attackClip = 4; recoilClip = 10; deathClip = 12;
			moveSpeed = 1.85f; radius = 14.f; attackRange = 56.f;
		} else if (ce.kind == kEnemyHunter) {
			idleClip = 0; moveClip = 2; attackClip = 4; leapClip = 6; recoilClip = 8; deathClip = 10;
			moveSpeed = 4.9f; radius = 26.f; attackRange = 112.f;
		} else if (ce.kind == kEnemyWebSpinner) {
			idleClip = 0; moveClip = 1; attackClip = 7; recoilClip = 10; deathClip = 12;
			moveSpeed = 2.8f; radius = 28.f; attackRange = 108.f;
		} else if (ce.kind == kEnemyForest) {
			idleClip = 0; moveClip = 5; attackClip = 9; recoilClip = 16; deathClip = 19;
			moveSpeed = 3.5f; radius = 22.f; attackRange = 92.f;
		}
		if (moveClip >= mdl.motions.size() || !mdl.motions[moveClip].frames)
			moveClip = 0;
		if (attackClip >= mdl.motions.size() || !mdl.motions[attackClip].frames)
			attackClip = moveClip;
		if (leapClip >= mdl.motions.size() || !mdl.motions[leapClip].frames)
			leapClip = attackClip;
		if (recoilClip >= mdl.motions.size() || !mdl.motions[recoilClip].frames)
			recoilClip = idleClip;
		if (deathClip >= mdl.motions.size() || !mdl.motions[deathClip].frames)
			deathClip = recoilClip;

		if (ce.state == 7) {
			// Dormant / tree-drop or Forest ambush wait
			bool wake = false;
			if (ce.kind == kEnemyForest) {
				if (_e._progress.campaign.get(3, 443) || distXZ < 260.f)
					wake = true;
				for (uint a = 0; a < _e._events.size(); ++a) {
					if ((a == 4 || a == 9) && !_e._events[a].polygon.empty() &&
					    insidePolygon(_e._events[a].polygon, _e._playerPosition.x(), _e._playerPosition.z()))
						wake = true;
				}
				if (wake) {
					ce.position.y() = ce.dropTargetY;
					ce.state = 1;
					ce.motion = moveClip;
					ce.frame = 0.f;
				}
			} else {
				// Tree-dropping Adder in r304
				if (ce.stateTimer > 0.f) {
					wake = true;
				} else if (ce.triggerAev < _e._events.size() && !_e._events[ce.triggerAev].polygon.empty() &&
				           insidePolygon(_e._events[ce.triggerAev].polygon, _e._playerPosition.x(), _e._playerPosition.z())) {
					wake = true;
				} else if (distXZ < 170.f) {
					wake = true;
				}
				if (wake) {
					ce.stateTimer = 1.f;
					ce.position.y() -= units * 10.f;
					if (ce.position.y() <= ce.dropTargetY) {
						ce.position.y() = ce.dropTargetY;
						ce.state = 1;
						ce.stateTimer = 0.f;
						ce.attackCooldown = 45.f;
						ce.motion = moveClip;
						ce.frame = 0.f;
					}
				}
			}
			if (ce.state == 7)
				continue;
		} else if (ce.state == 5) {
			// Dying clip
			const float maxFrames = float(MAX<uint>(1, mdl.motions[ce.motion].frames));
			ce.frame += units;
			if (ce.frame >= maxFrames - 1.f) {
				ce.frame = maxFrames - 1.f;
				ce.state = 6;
			}
		} else if (ce.state == 4) {
			// Hit recoil
			const float maxFrames = float(MAX<uint>(1, mdl.motions[ce.motion].frames));
			ce.frame += units * 1.15f;
			if (ce.frame >= maxFrames - 1.f) {
				ce.state = 1;
				ce.motion = moveClip;
				ce.frame = 0.f;
			}
		} else if (ce.state == 2 || ce.state == 3) {
			// Attack or Hunter leaping slash
			const bool isLeap = (ce.state == 3);
			const float maxFrames = float(MAX<uint>(1, mdl.motions[ce.motion].frames));
			ce.frame += units * (ce.kind == kEnemyAdder ? 1.25f : 1.05f);
			if (isLeap && ce.frame < maxFrames * 0.6f) {
				const Math::Vector3d step(sinf(ce.yaw) * units * 7.2f, 0.f, cosf(ce.yaw) * units * 7.2f);
				moveInRoom(_e._collisionMesh, ce.position, step, radius);
			}
			const float hitStart = maxFrames * 0.34f, hitEnd = maxFrames * 0.65f;
			if (!ce.dealtHit && ce.frame >= hitStart && ce.frame <= hitEnd) {
				const Math::Vector3d curDelta = _e._playerPosition - ce.position;
				const float curDist = sqrtf(curDelta.x() * curDelta.x() + curDelta.z() * curDelta.z());
				const float reach = isLeap ? 135.f : (ce.kind == kEnemyAdder ? (attackRange + 10.f) : (attackRange + 22.f));
				if (curDist <= reach && fabsf(curDelta.y()) < 110.f) {
					ce.dealtHit = true;
					if (ce.kind == kEnemyAdder)
						damagePlayer(60, true, false);
					else if (ce.kind == kEnemyHunter)
						damagePlayer(isLeap ? 260 : 180, false, false);
					else if (ce.kind == kEnemyWebSpinner)
						damagePlayer(85, false, true);
					else
						damagePlayer(140, false, false);
				}
			}
			if (ce.frame >= maxFrames - 1.f) {
				ce.state = 1;
				ce.motion = moveClip;
				ce.frame = 0.f;
				ce.attackCooldown = (ce.kind == kEnemyAdder) ? 75.f : 34.f;
			}
		} else {
			// Idle / Patrol / Pursuit
			if (ce.state == 0 && (distXZ < 950.f && dy < 160.f)) {
				ce.state = 1;
				ce.motion = moveClip;
				ce.frame = 0.f;
			}
			if (ce.state == 0) {
				ce.motion = idleClip;
				const float maxFrames = float(MAX<uint>(1, mdl.motions[ce.motion].frames));
				ce.frame = fmodf(ce.frame + units, maxFrames);
			} else {
				// Pursuit steering with route graph fallback
				Math::Vector3d steerTarget = _e._playerPosition;
				if (!_e._roomRoutes.points.empty()) {
					Math::Vector3d wp;
					if (routeWaypoint(_e._roomRoutes, _e._collisionMesh, ce.position, _e._playerPosition, ce.route, wp))
						steerTarget = wp;
				}
				const float steerYaw = atan2f(steerTarget.x() - ce.position.x(), steerTarget.z() - ce.position.z());
				ce.yaw = stepTowardAngle(ce.yaw, steerYaw, units * 0.095f);

				if (ce.kind == kEnemyHunter && ce.attackCooldown <= 0.f && distXZ >= 165.f && distXZ <= 310.f &&
				    dy < 90.f && fabsf(wrapAngle(desiredYaw - ce.yaw)) < 0.45f &&
				    roomSegmentClear(_e._collisionMesh, ce.position + Math::Vector3d(0, 50, 0), _e._playerPosition + Math::Vector3d(0, 50, 0))) {
					ce.state = 3;
					ce.motion = leapClip;
					ce.frame = 0.f;
					ce.dealtHit = false;
				} else if (ce.attackCooldown <= 0.f && distXZ <= attackRange && dy < 95.f &&
				           fabsf(wrapAngle(desiredYaw - ce.yaw)) < 0.7f) {
					ce.state = 2;
					ce.motion = attackClip;
					ce.frame = 0.f;
					ce.dealtHit = false;
				} else {
					ce.motion = moveClip;
					const float maxFrames = float(MAX<uint>(1, mdl.motions[ce.motion].frames));
					ce.frame = fmodf(ce.frame + units * (ce.kind == kEnemyHunter ? 1.15f : 1.f), maxFrames);
					float wobble = 0.f;
					if (ce.kind == kEnemyAdder) {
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

void MansionReturnOwner::collectTargets(Common::Array<KnifeTarget> &targets, uint baseActor) const {
	for (uint i = 0; i < _customEnemies.size(); ++i) {
		const CustomEnemy &ce = _customEnemies[i];
		if (!ce.active || !ce.health || ce.state == 5 || ce.state == 6 || ce.state == 7)
			continue;
		KnifeTarget t;
		t.actor = baseActor + i;
		t.position = ce.position;
		KnifeCapsule body;
		body.bottom = ce.position;
		if (ce.kind == kEnemyAdder) {
			body.radius = 34.f;
			body.height = 75.f;
		} else if (ce.kind == kEnemyHunter) {
			body.radius = 44.f;
			body.height = 145.f;
		} else if (ce.kind == kEnemyWebSpinner) {
			body.radius = 52.f;
			body.height = 95.f;
		} else {
			body.radius = 36.f;
			body.height = 165.f;
		}
		t.capsules.push_back(body);
		targets.push_back(t);
	}
}

uint MansionReturnOwner::targetCount() const {
	return _customEnemies.size();
}

bool MansionReturnOwner::hitTarget(uint relativeIndex, uint weaponClass) {
	if (relativeIndex >= _customEnemies.size())
		return false;
	CustomEnemy &ce = _customEnemies[relativeIndex];
	if (!ce.active || !ce.health || ce.state == 5 || ce.state == 6 || ce.state == 7)
		return false;
	const uint dmg = damageForWeaponClass(weaponClass, ce.kind);
	if (dmg >= ce.health) {
		ce.health = 0;
		ce.state = 5;
		ce.frame = 0.f;
		const EnemyModel &mdl = _enemyModels[ce.modelIndex];
		uint deathClip = (ce.kind == kEnemyAdder || ce.kind == kEnemyWebSpinner) ? 12 : (ce.kind == kEnemyForest ? 19 : 10);
		if (deathClip >= mdl.motions.size() || !mdl.motions[deathClip].frames)
			deathClip = 0;
		ce.motion = deathClip;
		if (ce.persistentId < 1024)
			_e._progress.campaign.set(2, ce.persistentId);

		// Chris saving Rebecca from the Hunter in r206
		if (_stage == 2 && _room == 0x06 && ce.kind == kEnemyHunter &&
		    !_e._progress.character && _e._progress.campaign.get(1, kFlagR119RebeccaScream)) {
			bool allDead = true;
			for (uint i = 0; i < _customEnemies.size(); ++i) {
				if (_customEnemies[i].active && _customEnemies[i].kind == kEnemyHunter && _customEnemies[i].health > 0)
					allDead = false;
			}
			if (allDead) {
				_e._progress.campaign.set(0, 34); // Rebecca alive!
				_e._progress.campaign.set(1, kFlagR119RebeccaScream, false);
				_e._notice = "Rebecca: Thank you, Chris! That creature cornered me!";
				_e._noticeUntil = _e._system->getMillis() + 5000;
			}
		}
	} else {
		ce.health -= dmg;
		if (dmg >= 200 || ce.kind == kEnemyAdder) {
			const EnemyModel &mdl = _enemyModels[ce.modelIndex];
			uint recoilClip = (ce.kind == kEnemyAdder || ce.kind == kEnemyWebSpinner) ? 10 : (ce.kind == kEnemyForest ? 16 : 8);
			if (recoilClip < mdl.motions.size() && mdl.motions[recoilClip].frames) {
				ce.state = 4;
				ce.motion = recoilClip;
				ce.frame = 0.f;
			}
		}
	}
	return true;
}

bool MansionReturnOwner::loadMansionHunters(const ProgressState &p) {
	if (!p.campaign.get(3, 69))
		return true;
	Common::Array<uint> groups;
	groups.push_back(0);
	groups.push_back(1);
	const char *arcPath = (_stage == 2 && (_room == 0x06 || _room == 0x07)) ? "nativePC/arc/em/em06b.arc" : "nativePC/arc/em/em06a.arc";
	const char *mdlPath = (_stage == 2 && (_room == 0x06 || _room == 0x07)) ? "model\\em\\em06\\em06b" : "model\\em\\em06\\em06a";
	const int modelIdx = ensureEnemyModel(arcPath, mdlPath, "motion\\em\\em06\\em06_000", groups);
	if (modelIdx < 0)
		return false;

	// Retire early zombies in replaced Mansion return corridors so Hunters own the room cleanly
	_e._enemies.actors.clear();

	uint basePid = 620;
	if (_stage == 1) {
		basePid = (_room == 0x01) ? 620 : (_room == 0x03) ? 623 : (_room == 0x09) ? 626 : (_room == 0x0a) ? 629 : 632;
	} else {
		basePid = (_room == 0x02) ? 635 : (_room == 0x03) ? 638 : (_room == 0x06) ? 641 : 644;
	}

	uint spawned = 0;
	Math::Vector3d chosenPos[2];
	const auto alreadyChosen = [&](const Math::Vector3d &pt) {
		for (uint c = 0; c < spawned; ++c) {
			const float dx = pt.x() - chosenPos[c].x();
			const float dz = pt.z() - chosenPos[c].z();
			if (dx * dx + dz * dz < 625.f)
				return true;
		}
		return false;
	};
	const auto trySpawnFromRecord = [&](const EnemySpawn &sp) -> bool {
		float fy = sp.position.y();
		if (!floorHeight(_e._collisionMesh, sp.position.x(), sp.position.z(), sp.position.y(), 80.f, 120.f, fy))
			return true;
		if (alreadyChosen(sp.position))
			return true;
		uint pid = basePid + spawned;
		if (sp.number >= 0) {
			uint mapped = 0;
			if (enemyPersistentId(_stage, _room, sp.number, mapped) && mapped < 1024)
				pid = mapped;
		}
		Math::Vector3d pos = sp.position;
		pos.y() = fy;
		if (!spawnEnemy(kEnemyHunter, modelIdx, pid, pos, sp.angles.y(), 1.f, 850))
			return false;
		chosenPos[spawned++] = pos;
		return true;
	};

	// First pass: authored Hunter patterns (resource family 15 = uEm06) on walkable floors
	for (uint pIdx = 0; pIdx < _e._enemySpawns.patterns.size() && spawned < 2; ++pIdx) {
		const EnemyPattern &pat = _e._enemySpawns.patterns[pIdx];
		for (uint k = 0; k < pat.count && spawned < 2; ++k) {
			const uint sIdx = pat.first + k;
			if (sIdx >= _e._enemySpawns.spawns.size())
				break;
			const EnemySpawn &sp = _e._enemySpawns.spawns[sIdx];
			if (sp.index < pat.resourceCount && pat.resources[sp.index] == 15) {
				if (!trySpawnFromRecord(sp))
					return false;
			}
		}
	}
	// Second pass: any EMS spawn record located on a walkable floor
	for (uint i = 0; i < _e._enemySpawns.spawns.size() && spawned < 2; ++i) {
		if (!trySpawnFromRecord(_e._enemySpawns.spawns[i]))
			return false;
	}
	if (!spawned && !_e._doors.empty()) {
		const RoomDoor &farDoor = _e._doors[_e._doors.size() - 1];
		Math::Vector3d pos = eventCenter(_e._events.empty() ? RoomEvent() : _e._events[0]);
		if (!farDoor.polygon.empty()) {
			pos = Math::Vector3d(0.f, farDoor.floor * 50.f, 0.f);
			for (uint i = 0; i < farDoor.polygon.size(); ++i) {
				pos.x() += farDoor.polygon[i].getX() / float(farDoor.polygon.size());
				pos.z() += farDoor.polygon[i].getY() / float(farDoor.polygon.size());
			}
		}
		float fy = pos.y();
		if (floorHeight(_e._collisionMesh, pos.x(), pos.z(), pos.y(), 80.f, 120.f, fy))
			pos.y() = fy;
		if (!spawnEnemy(kEnemyHunter, modelIdx, basePid, pos, 0.f, 1.f, 850))
			return false;
	}
	return true;
}

bool MansionReturnOwner::load(const ProgressState &p) {
	_stage = _e._stage;
	_room = _e._room;
	_loading = &p;
	_loaded = false;
	_failed = false;
	_pendingDialog = kDialogNone;
	_jewelryOverlayOpen = false;
	_customEnemies.clear();
	_extraModel = PropActor();
	_baseCollision = _e._collisionMesh;

	bool ok = true;
	if (_stage == 1) {
		if (_room == 0x01 || _room == 0x03 || _room == 0x09 || _room == 0x0a)
			ok = loadMansionHunters(p);
		else if (_room == 0x11)
			ok = loadR111(p) && loadMansionHunters(p);
		else if (_room == 0x19)
			ok = loadR119(p);
	} else if (_stage == 2) {
		if (_room == 0x02 || _room == 0x03 || _room == 0x06 || _room == 0x07)
			ok = loadMansionHunters(p);
		else if (_room == 0x0c)
			ok = loadR20c(p);
		else if (_room == 0x12)
			ok = loadR212(p);
		else if (_room == 0x13)
			ok = loadR213(p);
		else if (_room == 0x15)
			ok = loadR215(p);
		else if (_room == 0x16)
			ok = loadR216(p);
		else if (_room == 0x19)
			ok = loadR219(p);
		else if (_room == 0x1a)
			ok = loadR21a(p);
		else if (_room == 0x1b)
			ok = loadR21b(p);
	} else if (_stage == 3) {
		if (_room == 0x00)
			ok = loadR300(p);
		else if (_room == 0x01)
			ok = loadR301(p);
		else if (_room == 0x02)
			ok = loadR302(p);
		else if (_room == 0x04)
			ok = loadR304(p);
	}

	_loading = nullptr;
	_loaded = ok;
	return ok;
}

// ---------------------------------------------------------------------------
// r20c: Moving Walls, Pushable Statue & Trevor's Grave (StatueR20cHost)
// ---------------------------------------------------------------------------

static bool posePropActor(Common::SeekableReadStream *file, const ArcIndex *arc, const char *resource, bool externalArc, const char *arcPath, MansionReturnOwner::PropActor &out, Common::String &error) {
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

bool MansionReturnOwner::startR20cTask(uint32 event, uint32 deathSide) {
	if (event < 100 || event > 107)
		return false;
	const uint idx = event - 100;
	_r20cTasks[idx] = StatueR20cTask();
	if (!initializeStatueR20cTask(event, _r20cTasks[idx], deathSide))
		return false;
	_r20cTaskActive[idx] = true;
	return true;
}

void MansionReturnOwner::rebuildR20cCollision() {
	SceneMesh next = _baseCollision;
	next.triangles.clear();
	for (uint i = 0; i < _baseCollision.triangles.size(); ++i) {
		if (collisionAttributeMatches(0x200, _baseCollision.triangles[i].collisionFlags))
			next.triangles.push_back(_baseCollision.triangles[i]);
	}
	for (uint reg = 0; reg < 16; ++reg) {
		if (!_r20cAuxBound[reg])
			continue;
		const char *path = r20cAuxSbcPath(reg);
		if (!path)
			continue;
		Common::Array<byte> data;
		SceneMesh aux;
		if (readArcEntry(_e._file, _e._archive, path, 0x51fc779f, data, _e._status) &&
		    decodeCollisionMesh(data, aux, _e._status)) {
			appendMeshFiltered(next, aux, 0x200);
		}
	}
	// Live dynamic blockers for moving walls (14, 15), statue (11), alcove cover (12), gravestone (10)
	if (_r20cSlots[14] && (_r20cSlots[14]->query & 2))
		appendWallBoxBlocker(next, _r20cSlots[14]->position, 32.f, 220.f, 395.f, 650.f);
	if (_r20cSlots[15] && (_r20cSlots[15]->query & 2))
		appendWallBoxBlocker(next, _r20cSlots[15]->position, 32.f, 220.f, 395.f, 650.f);
	if (_r20cSlots[11] && (_r20cSlots[11]->query & 2))
		appendWallBoxBlocker(next, _r20cSlots[11]->position, 44.f, 44.f, 395.f, 610.f);
	if (_r20cSlots[12] && _r20cSlots[12]->position.y() < 520.f)
		appendWallBoxBlocker(next, _r20cSlots[12]->position, 65.f, 40.f, 395.f, 610.f);
	if (_r20cSlots[10] && _r20cSlots[10]->position.x() > 640.f)
		appendWallBoxBlocker(next, _r20cSlots[10]->position, 48.f, 48.f, -5.f, 120.f);
	_e._collisionMesh = next;
}

bool MansionReturnOwner::call(const StatueR20cCall &r, StatueR20cReply &reply) {
	const ProgressState &st = _loading ? *_loading : _e._progress;
	switch (r.operation) {
	case kStatuePauseWords:
		reply.a = _r20cWord2c;
		reply.b = _r20cWord30;
		return true;
	case kStatueStageBind:
	case kStatueAmbientSpawn:
		return true;
	case kStatuePickup481e80: {
		if (!originalPickupAllowed(r.a, st.supplyDifficulty, st.character) || st.campaign.get(3, r.d)) {
			reply.actor = nullptr;
			return true;
		}
		if (_r20cActorCount >= ARRAYSIZE(_r20cActors))
			return false;
		PropActor &act = _r20cActors[_r20cActorCount++];
		act = PropActor();
		act.isPickup = true;
		act.position = r.p;
		act.euler = Math::Vector3d(0.f, r.x, 0.f);
		act.query = 0x202;
		RoomPickup pu;
		pu.item = (r.b == 113) ? 112 : r.b;
		pu.quantity = r.c;
		pu.collectedBit = r.d;
		pu.event = r.e;
		pu.sourceMask = r.a;
		pu.sourceFlags = r.f;
		pu.position = r.p;
		pu.yaw = r.x;
		_e._pickups.push_back(pu);
		reply.actor = &act;
		return true;
	}
	case kStatueDisplay481f10: {
		if (st.campaign.get(3, 500)) {
			reply.actor = nullptr;
			return true;
		}
		if (_r20cActorCount >= ARRAYSIZE(_r20cActors))
			return false;
		PropActor &act = _r20cActors[_r20cActorCount++];
		act = PropActor();
		act.type = r.a;
		act.position = r.p;
		act.euler = r.q;
		act.query = 0x202;
		Common::String arcPath, resPath;
		if (cabinSpecialItemModel(r.a, arcPath, resPath))
			posePropActor(nullptr, nullptr, resPath.c_str(), true, arcPath.c_str(), act, _e._status);
		reply.actor = &act;
		return true;
	}
	case kStatueFactory: {
		if (_r20cActorCount >= ARRAYSIZE(_r20cActors))
			return false;
		PropActor &act = _r20cActors[_r20cActorCount++];
		act = PropActor();
		act.type = r.a;
		act.position = r.p;
		act.query = 0x202;
		reply.actor = &act;
		return true;
	}
	case kStatueActorCreate: {
		PropActor *act = static_cast<PropActor *>(r.actor);
		if (!act || act->isPickup)
			return true;
		const char *res = r20cPropModelPath(act->type);
		if (!res)
			return true;
		return posePropActor(&_e._file, &_e._archive, res, false, nullptr, *act, _e._status);
	}
	case kStatueActorRotate: {
		PropActor *act = static_cast<PropActor *>(r.actor);
		if (act) {
			act->euler = r.p;
			if (!act->isPickup && !act->model.mesh.vertices.empty())
				posePropActor(nullptr, nullptr, nullptr, false, nullptr, *act, _e._status);
		}
		return true;
	}
	case kStatueActorQuery: {
		PropActor *act = static_cast<PropActor *>(r.actor);
		if (act) {
			if (r.b)
				act->query |= r.a;
			else
				act->query &= ~r.a;
		}
		return true;
	}
	case kStatueActorRawWrite:
	case kStatueActorPost:
		return true;
	case kStatueBindItem:
		if (r.a < ARRAYSIZE(_r20cSlots))
			_r20cSlots[r.a] = static_cast<PropActor *>(r.actor);
		return true;
	case kStatueActorLock: {
		PropActor *act = static_cast<PropActor *>(r.actor);
		if (act)
			act->locked = (r.a != 0);
		return true;
	}
	case kStatueItem:
		reply.actor = (r.a < ARRAYSIZE(_r20cSlots)) ? _r20cSlots[r.a] : nullptr;
		return true;
	case kStatuePlayer:
		reply.actor = &_e._playerPosition;
		return true;
	case kStatuePositionRead:
		if (r.actor == &_e._playerPosition) {
			reply.p = _e._playerPosition;
		} else if (r.actor) {
			reply.p = static_cast<PropActor *>(r.actor)->position;
		}
		return true;
	case kStatuePositionWrite:
		if (r.actor == &_e._playerPosition) {
			_e._playerPosition = r.p;
		} else if (r.actor) {
			PropActor *act = static_cast<PropActor *>(r.actor);
			act->position = r.p;
			if (!act->isPickup && !act->model.mesh.vertices.empty())
				posePropActor(nullptr, nullptr, nullptr, false, nullptr, *act, _e._status);
		}
		return true;
	case kStatueAuxRestore:
		if (r.a < ARRAYSIZE(_r20cAuxBound))
			_r20cAuxBound[r.a] = true;
		return true;
	case kStatueAuxRemove:
		if (r.a < ARRAYSIZE(_r20cAuxBound))
			_r20cAuxBound[r.a] = false;
		return true;
	case kStatueRegisterCallback:
		if (r.a < ARRAYSIZE(_r20cStaticCallbacks))
			_r20cStaticCallbacks[r.a] = r.b;
		return true;
	case kStatueDynamicCallback:
		if (r.a < ARRAYSIZE(_r20cDynamicCallbacks)) {
			_r20cDynamicCallbacks[r.a] = r.b;
			reply.a = (r.a == 1) ? 0 : 1;
		}
		return true;
	case kStatueRemoveCallback:
		if (r.a == 0)
			_r20cDynamicCallbacks[1] = 0;
		else if (r.a == 1)
			_r20cDynamicCallbacks[3] = 0;
		return true;
	case kStatueQueueTask:
		return startR20cTask(r.b, r.c ? r.d : 0);
	case kStatueRoomWordRead:
		reply.a = (r.a == 0x668) ? _r20cWord668 : (r.a == 0x66c) ? _r20cWord66c : (r.a == 0x670) ? _r20cWord670 : _r20cWord674;
		return true;
	case kStatueRoomWordWrite:
		if (r.a == 0x668) _r20cWord668 = r.b;
		else if (r.a == 0x66c) _r20cWord66c = r.b;
		else if (r.a == 0x670) _r20cWord670 = r.b;
		else if (r.a == 0x674) _r20cWord674 = r.b;
		return true;
	case kStatueCampaignRead:
		reply.a = st.campaign.get(r.a, r.b) ? 1 : 0;
		return true;
	case kStatueCampaignSet:
		_e._progress.campaign.set(r.a, r.b);
		return true;
	case kStatueSceneFlagRead:
		reply.a = (r.a < ARRAYSIZE(_r20cSceneFlags) && _r20cSceneFlags[r.a]) ? 1 : 0;
		return true;
	case kStatueSceneFlagWrite:
		if (r.a < ARRAYSIZE(_r20cSceneFlags))
			_r20cSceneFlags[r.a] = (r.b != 0);
		return true;
	case kStatueSceneContext:
		reply.actor = nullptr;
		return true;
	case kStatueAevEnabled:
		if (r.a < _e._events.size())
			_e._events[r.a].enabled = (r.b != 0);
		return true;
	case kStatueAdrEnabled:
		if (r.a < _e._doors.size())
			_e._doors[r.a].enabled = (r.b != 0);
		return true;
	case kStatueProbeStatueAev:
		if (_r20cSlots[11]) {
			const Math::Vector3d &sp = _r20cSlots[11]->position;
			_r20cSceneFlags[0x82] = (11 < _e._events.size() && !_e._events[11].polygon.empty()) &&
			                        insidePolygon(_e._events[11].polygon, sp.x(), sp.z());
			bool inAlcove = (14 < _e._events.size() && !_e._events[14].polygon.empty() &&
			                 insidePolygon(_e._events[14].polygon, sp.x(), sp.z()));
			if (!inAlcove && sp.x() >= 1515.f && sp.z() >= -565.f)
				inAlcove = true;
			_r20cSceneFlags[0x84] = inAlcove;
		}
		return true;
	case kStatueCurrentCamera:
		reply.a = _e._cameraIndex;
		return true;
	case kStatueCutRemap:
		if (r.a < ARRAYSIZE(_r20cCutMap))
			_r20cCutMap[r.a] = r.b;
		return true;
	case kStatueSelectCamera: {
		const uint mapped = (r.a < ARRAYSIZE(_r20cCutMap)) ? _r20cCutMap[r.a] : r.a;
		if (mapped < _e._cameras.size())
			_e.loadBackground(mapped);
		return true;
	}
	case kStatueCameraNotification:
		_r20cCameraWaiting = (r.a != 0);
		return true;
	case kStatueCameraSettled:
		reply.a = 1;
		return true;
	case kStatueGlobalBit: {
		uint32 &word = (r.a == 0x2c) ? _r20cWord2c : _r20cWord30;
		if (r.b < 32) {
			if (r.c)
				word |= (1U << r.b);
			else
				word &= ~(1U << r.b);
		}
		return true;
	}
	case kStatueRoomPresentation:
		return true;
	case kStatueRoomMessage: {
		const GameMessage *m = findMessageById(_e._roomMessages, r.a);
		bool hasYn = false;
		Common::String text = m ? sanitizeRoomMessage(m->text, false, &hasYn) : Common::String("Push it?");
		if (hasYn)
			text = sanitizeRoomMessage(m->text, true);
		_r20cChoiceAnswer = 0;
		if (_e.showMessage(text, hasYn)) {
			_r20cPendingMessage = true;
			_pendingDialog = kDialogR20cModal;
		} else {
			_r20cPendingMessage = false;
		}
		return true;
	}
	case kStatueMessageSettled:
		reply.a = (!_r20cPendingMessage && _e._dialogPages.empty()) ? 1 : 0;
		return true;
	case kStatueChoiceAnswer:
		reply.a = _r20cChoiceAnswer;
		return true;
	case kStatueFileAcquireBegin: {
		_e._progress.campaign.set(3, r.b);
		if (_r20cSlots[2])
			_r20cSlots[2]->query &= ~2U;
		const int fid = findFileIdForBit(_e._itemRules, r.b);
		Common::String text;
		if (fid >= 0 && _e.originalFileText(uint(fid), _e._progress.campaign, text) && _e.openFileDocument(uint(fid), text, 0)) {
			_r20cPendingFile = true;
			_pendingDialog = kDialogR20cModal;
		} else {
			_r20cPendingFile = false;
		}
		return true;
	}
	case kStatueFileAcquireSettled:
		reply.a = (!_r20cPendingFile && _e._dialogPages.empty()) ? 1 : 0;
		return true;
	case kStatueFade:
		_r20cFade = r.a ? 1.f : 0.f;
		return true;
	case kStatuePlayerSuspend:
		_r20cPlayerSuspended = true;
		memset(_e._keys, 0, sizeof(_e._keys));
		return true;
	case kStatuePlayerResume:
		_r20cPlayerSuspended = false;
		return true;
	case kStatuePlayerWeaponRead:
	case kStatueMotion571e20:
		return true;
	case kStatuePlayerMode:
		reply.a = 0;
		return true;
	case kStatueAlignBase:
	case kStatueAlignPlayer: {
		_e._playerPosition = r.p;
		if (r.operation == kStatueAlignBase)
			_e._playerYaw = r.x;
		_e.updatePose();
		const int cam = selectCamera(_e._cameraRegions, _e._playerPosition, int(_e._cameraIndex));
		if (cam >= 0 && uint(cam) != _e._cameraIndex && uint(cam) < _e._cameras.size())
			_e.loadBackground(uint(cam));
		return true;
	}
	case kStatueCrushPlayer:
		_e._progress.health = 0;
		_r20cPlayerSuspended = false;
		return true;
	case kStatueCharacter:
		reply.a = st.character;
		return true;
	case kStatueRandomWord:
		reply.a = _e._campaignRandom.next();
		return true;
	case kStatueRoomSound:
		if (_e._sound)
			_e._sound->roomCue(r.b);
		return true;
	case kStatueStopRoomSound:
	case kStatueBoundSound:
		if (r.operation == kStatueBoundSound && _e._sound)
			_e._sound->roomCue(r.b);
		return true;
	case kStatueRumbleStart:
	case kStatueEffectAttach:
	case kStatueEffectRelease:
	case kStatueEffectPosition:
	case kStatueRumbleStop:
		return true;
	case kStatueRemoveEvent:
		if (r.sourceEvent >= 100 && r.sourceEvent <= 107)
			_r20cTaskActive[r.sourceEvent - 100] = false;
		return true;
	}
	return true;
}

bool MansionReturnOwner::loadR20c(const ProgressState &p) {
	_r20cRoom = StatueR20cRoomState();
	_r20cActorCount = 0;
	for (uint i = 0; i < 8; ++i) {
		_r20cTasks[i] = StatueR20cTask();
		_r20cTaskActive[i] = false;
		_r20cStaticCallbacks[i] = 0;
		_r20cDynamicCallbacks[i] = 0;
	}
	for (uint i = 0; i < 16; ++i) {
		_r20cActors[i] = PropActor();
		_r20cSlots[i] = nullptr;
		_r20cAuxBound[i] = false;
		_r20cCutMap[i] = i;
	}
	memset(_r20cSceneFlags, 0, sizeof(_r20cSceneFlags));
	_r20cWord2c = _r20cWord30 = _r20cWord668 = _r20cWord66c = 0;
	_r20cWord670 = _r20cWord674 = 16;
	_r20cPendingMessage = _r20cPendingFile = _r20cCameraWaiting = _r20cPlayerSuspended = false;
	_r20cChoiceAnswer = 0;
	_r20cFade = 1.f;

	if (!initializeStatueR20cRoom(0x20c, _r20cRoom, this))
		return false;
	if (_r20cSlots[11] && !p.campaign.get(1, 15)) {
		if (!posePropActor(&_e._file, &_e._archive, r20cPropModelPath(0x20), false, nullptr, *_r20cSlots[11], _e._status))
			return false;
	}
	if (!_e.loadPickupModels(_e._pickups))
		return false;
	rebuildR20cCollision();
	return true;
}

void MansionReturnOwner::updateR20c(float units) {
	const Math::Vector3d &pp = _e._playerPosition;
	_r20cSceneFlags[0x80] = (4 < _e._events.size() && !_e._events[4].polygon.empty() && pp.y() > 250.f &&
	                         insidePolygon(_e._events[4].polygon, pp.x(), pp.z()));
	_r20cSceneFlags[0x81] = (5 < _e._events.size() && !_e._events[5].polygon.empty() && pp.y() > 250.f &&
	                         insidePolygon(_e._events[5].polygon, pp.x(), pp.z()));
	_r20cSceneFlags[0x83] = (12 < _e._events.size() && !_e._events[12].polygon.empty() && pp.y() > 250.f &&
	                         insidePolygon(_e._events[12].polygon, pp.x(), pp.z()));

	// Automatic walk-in trigger for static callback 4 -> 106 (start moving walls)
	if (_r20cStaticCallbacks[4] && !_e._progress.campaign.get(1, 15) && pp.y() > 250.f) {
		bool triggered = false;
		for (uint i = 0; i < _e._events.size(); ++i) {
			if (_e._events[i].enabled && _e._events[i].areaType == 0 && _e._events[i].number == 4 &&
			    insideAutomaticEvent(_e._events[i], pp)) {
				_e._events[i].enabled = false;
				triggered = true;
				break;
			}
		}
		if (!triggered && _r20cSceneFlags[0x83] && _r20cWord66c == 0)
			triggered = true;
		if (triggered) {
			const uint32 ev = _r20cStaticCallbacks[4];
			_r20cStaticCallbacks[4] = 0;
			startR20cTask(ev);
		}
	}

	// Pushable statue (slot 11, ido032) when player walks into it before (1, 15)
	if (_r20cSlots[11] && !_r20cSlots[11]->locked && !_e._progress.campaign.get(1, 15) &&
	    !busy() && pp.y() > 250.f && (_e._keys[0] || _e._keys[1])) {
		PropActor &st = *_r20cSlots[11];
		const float dx = st.position.x() - pp.x();
		const float dz = st.position.z() - pp.z();
		const float dist = sqrtf(dx * dx + dz * dz);
		if (dist < 78.f && dist > 1.f) {
			const float facing = sinf(_e._playerYaw) * (dx / dist) + cosf(_e._playerYaw) * (dz / dist);
			if (facing > 0.45f) {
				Math::Vector3d pushDir(0.f, 0.f, 0.f);
				if (fabsf(dx) > fabsf(dz))
					pushDir.x() = (dx > 0.f) ? 1.f : -1.f;
				else
					pushDir.z() = (dz > 0.f) ? 1.f : -1.f;
				Math::Vector3d nextPos = st.position + pushDir * (units * 1.65f);
				float leftBound = 1195.f, rightBound = 1650.f;
				if (_r20cSlots[14] && nextPos.z() > -1040.f && nextPos.z() < -580.f)
					leftBound = MAX(leftBound, _r20cSlots[14]->position.x() + 52.f);
				if (_r20cSlots[15] && nextPos.z() > -1040.f && nextPos.z() < -580.f)
					rightBound = MIN(rightBound, _r20cSlots[15]->position.x() - 52.f);
				nextPos.x() = CLIP(nextPos.x(), leftBound, rightBound);
				nextPos.z() = CLIP(nextPos.z(), -1310.f, -470.f);
				st.position = nextPos;
				posePropActor(nullptr, nullptr, nullptr, false, nullptr, st, _e._status);
				if (_e._sound && !_e._sound->shelfCueActive())
					_e._sound->shelfCue();
			}
		}
	}

	for (uint i = 0; i < 8; ++i) {
		if (!_r20cTaskActive[i])
			continue;
		if (!advanceStatueR20cTask(_r20cTasks[i], units, this)) {
			_failed = true;
			return;
		}
		if (_r20cTasks[i].removed)
			_r20cTaskActive[i] = false;
	}
	rebuildR20cCollision();
}

// ---------------------------------------------------------------------------
// r216: Broken handle message on ADR[0] (r216 -> r213)
// ---------------------------------------------------------------------------

bool MansionReturnOwner::loadR216(const ProgressState &) {
	// Keep ADR[0] (r216 -> r213) closed from library side when broken handle triggers
	for (uint i = 0; i < _e._doors.size(); ++i) {
		if (_e._doors[i].stage == 2 && _e._doors[i].room == 0x13 && _e._progress.campaign.get(4, 0xf3))
			_e._doors[i].enabled = false;
	}
	return true;
}

// ---------------------------------------------------------------------------
// r215: 2F Trophy Room (Light Switch, Eagle, Cabinets, Red & Yellow Gemstones)
// ---------------------------------------------------------------------------

void MansionReturnOwner::applyPairedLightingCamera(bool alternate) {
	if (_stage == 2 && _room == 0x15) {
		const uint cur = _e._cameraIndex;
		uint target = cur;
		if (alternate && cur < 5 && cur + 5 < _e._cameras.size())
			target = cur + 5;
		else if (!alternate && cur >= 5 && cur < 10)
			target = cur - 5;
		if (target != cur && target < _e._cameras.size())
			_e.loadBackground(target);
	} else if (_stage == 1 && _room == 0x19) {
		const uint cur = _e._cameraIndex;
		uint target = cur;
		if (alternate && (cur % 2) == 0 && cur + 1 < _e._cameras.size())
			target = cur + 1;
		else if (!alternate && (cur % 2) == 1)
			target = cur - 1;
		if (target != cur && target < _e._cameras.size())
			_e.loadBackground(target);
	}
}

bool MansionReturnOwner::loadR215(const ProgressState &p) {
	_r215LightsOff = p.campaign.get(1, kFlagR215LightsOff);
	_r215Eagle = PropActor();
	_r215EagleSwoop = 0.f;
	_r215EagleHome = Math::Vector3d(-15.f, 225.f, 0.f);
	_r215Eagle.position = _r215EagleHome;
	posePropActor(&_e._file, &_e._archive, "model\\ido\\ido015\\ido015", false, nullptr, _r215Eagle, _e._status);

	// 2 pushable step-cabinets (ido035) for buffalo head (AEV 2) & deer head (AEV 3)
	const Math::Vector3d targets[2] = {
		(2 < _e._events.size()) ? eventCenter(_e._events[2]) : Math::Vector3d(-19.9f, 0.f, -308.3f),
		(3 < _e._events.size()) ? eventCenter(_e._events[3]) : Math::Vector3d(-21.1f, 0.f, 266.3f)
	};
	for (uint i = 0; i < 2; ++i) {
		_r215Cabinets[i] = PropActor();
		const bool gemTaken = p.campaign.get(3, i == 0 ? 420 : 421);
		_r215CabinetPositioned[i] = gemTaken;
		_r215Cabinets[i].position = gemTaken ? targets[i] : (targets[i] + Math::Vector3d(135.f, 0.f, i == 0 ? 40.f : -40.f));
		_r215Cabinets[i].euler = Math::Vector3d(0.f, float(M_PI * 0.5), 0.f);
		posePropActor(&_e._file, &_e._archive, "model\\ido\\ido035\\ido035", false, nullptr, _r215Cabinets[i], _e._status);
	}

	// File 207 (Orders / Researcher Mail, bit 486) on AEV 7 (or AEV 5)
	const uint fileEv = (7 < _e._events.size()) ? 7 : (5 < _e._events.size() ? 5 : 0);
	if (!p.campaign.get(3, 486) && fileEv < _e._events.size()) {
		RoomPickup fp;
		fp.item = 207;
		fp.quantity = 1;
		fp.collectedBit = 486;
		fp.event = fileEv;
		fp.sourceFlags = 0x10;
		fp.position = eventCenter(_e._events[fileEv], 78.f);
		_e._events[fileEv].enabled = true;
		_e._pickups.push_back(fp);
	}
	// Supplies on AEV 0 & AEV 1
	if (0 < _e._events.size() && !p.campaign.get(3, 422)) {
		RoomPickup s0;
		s0.item = 18; s0.quantity = 6; s0.collectedBit = 422; s0.event = 0; s0.sourceFlags = 0x08;
		s0.position = eventCenter(_e._events[0], 72.f);
		_e._events[0].enabled = true;
		_e._pickups.push_back(s0);
	}
	if (1 < _e._events.size() && !p.campaign.get(3, 423)) {
		RoomPickup s1;
		s1.item = 17; s1.quantity = 15; s1.collectedBit = 423; s1.event = 1; s1.sourceFlags = 0x08;
		s1.position = eventCenter(_e._events[1], 72.f);
		_e._events[1].enabled = true;
		_e._pickups.push_back(s1);
	}
	return _e.loadPickupModels(_e._pickups);
}

void MansionReturnOwner::updateR215(float units) {
	// Push step-cabinets toward animal heads when player walks into them
	const Math::Vector3d targets[2] = {
		(2 < _e._events.size()) ? eventCenter(_e._events[2]) : Math::Vector3d(-19.9f, 0.f, -308.3f),
		(3 < _e._events.size()) ? eventCenter(_e._events[3]) : Math::Vector3d(-21.1f, 0.f, 266.3f)
	};
	if ((_e._keys[0] || _e._keys[1]) && _e._dialogPages.empty()) {
		for (uint i = 0; i < 2; ++i) {
			if (_r215CabinetPositioned[i])
				continue;
			const Math::Vector3d diff = _r215Cabinets[i].position - _e._playerPosition;
			const float dist = sqrtf(diff.x() * diff.x() + diff.z() * diff.z());
			if (dist < 80.f && dist > 1.f) {
				const Math::Vector3d toTarget = targets[i] - _r215Cabinets[i].position;
				const float rem = sqrtf(toTarget.x() * toTarget.x() + toTarget.z() * toTarget.z());
				if (rem <= units * 3.2f + 4.f) {
					_r215Cabinets[i].position = targets[i];
					_r215CabinetPositioned[i] = true;
					if (_e._sound)
						_e._sound->stopShelfCue();
				} else {
					_r215Cabinets[i].position += (toTarget / rem) * (units * 2.8f);
					if (_e._sound && !_e._sound->shelfCueActive())
						_e._sound->shelfCue();
				}
				posePropActor(nullptr, nullptr, nullptr, false, nullptr, _r215Cabinets[i], _e._status);
			}
		}
	}

	// Eagle tracks player while lights are ON, or executes blocking swoop
	if (_r215EagleSwoop > 0.f) {
		_r215EagleSwoop = MAX(0.f, _r215EagleSwoop - units);
		const float t = sinf((1.f - _r215EagleSwoop / 36.f) * float(M_PI));
		_r215Eagle.position = _r215EagleHome * (1.f - t) + _r215EagleTarget * t;
		posePropActor(nullptr, nullptr, nullptr, false, nullptr, _r215Eagle, _e._status);
	} else if (!_r215LightsOff && _r215Eagle.loaded) {
		const float lookYaw = atan2f(_e._playerPosition.x() - _r215Eagle.position.x(),
		                             _e._playerPosition.z() - _r215Eagle.position.z());
		_r215Eagle.euler.y() = stepTowardAngle(_r215Eagle.euler.y(), lookYaw, units * 0.06f);
		posePropActor(nullptr, nullptr, nullptr, false, nullptr, _r215Eagle, _e._status);
	}
}

// ---------------------------------------------------------------------------
// r111: 1F Mirror Room (Jewelry Box 102, File f19, Supplies)
// ---------------------------------------------------------------------------

bool MansionReturnOwner::loadR111(const ProgressState &p) {
	// Jewelry Box (item 102, qty 1, bit 424) on AEV 4
	if (4 < _e._events.size() && !p.campaign.get(3, 424)) {
		RoomPickup jb;
		jb.item = 102; jb.quantity = 1; jb.collectedBit = 424; jb.event = 4; jb.sourceFlags = 0x08;
		jb.position = eventCenter(_e._events[4], 76.f);
		_e._events[4].enabled = true;
		_e._pickups.push_back(jb);
	}
	// Observation Note File (f19.arc, bit 498) on AEV 1
	if (1 < _e._events.size() && !p.campaign.get(3, 498)) {
		const int fid = findFileIdForBit(_e._itemRules, 498);
		const uint worldItem = (fid >= 0) ? (200 + uint(fid)) : 219;
		Common::String dummyA, dummyR;
		RoomPickup fp;
		fp.item = worldItem;
		fp.quantity = 1;
		fp.collectedBit = 498;
		fp.event = 1;
		fp.hasModel = cabinSpecialItemModel(worldItem, dummyA, dummyR);
		fp.position = eventCenter(_e._events[1], 78.f);
		_e._events[1].enabled = true;
		_e._pickups.push_back(fp);
		if (!fp.hasModel) {
			_extraModel = PropActor();
			_extraModel.position = fp.position;
			posePropActor(nullptr, nullptr, "model\\item\\f19\\f19", true, "nativePC/arc/model/item/f19.arc", _extraModel, _e._status);
		}
	}
	// Supplies on AEV 2, 7, 8
	const uint supEv[3] = {2, 7, 8};
	const uint supIt[3] = {34, 112, 18};
	const uint supQt[3] = {1, 1, 6};
	const uint supBt[3] = {425, 426, 427};
	for (uint i = 0; i < 3; ++i) {
		if (supEv[i] < _e._events.size() && !p.campaign.get(3, supBt[i])) {
			RoomPickup sp;
			sp.item = supIt[i]; sp.quantity = supQt[i]; sp.collectedBit = supBt[i]; sp.event = supEv[i]; sp.sourceFlags = 0x08;
			sp.position = eventCenter(_e._events[supEv[i]], supIt[i] == 34 ? 2.f : 70.f);
			_e._events[supEv[i]].enabled = true;
			_e._pickups.push_back(sp);
		}
	}
	return _e.loadPickupModels(_e._pickups);
}

// ---------------------------------------------------------------------------
// r119: 1F Spencer's Study (Desk Lamp, Metal Object 65, Rebecca Scream)
// ---------------------------------------------------------------------------

bool MansionReturnOwner::loadR119(const ProgressState &p) {
	_r119LampLit = p.campaign.get(4, 0x47);
	// Metal Object (item 65, qty 1, bit 428) on AEV 4
	if (4 < _e._events.size() && !p.campaign.get(3, 428)) {
		RoomPickup mo;
		mo.item = 65; mo.quantity = 1; mo.collectedBit = 428; mo.event = 4; mo.sourceFlags = 0x08;
		mo.position = eventCenter(_e._events[4], 75.f);
		_e._events[4].enabled = true;
		_e._pickups.push_back(mo);
	}
	if (0 < _e._events.size() && !p.campaign.get(3, 429)) {
		RoomPickup s0;
		s0.item = 17; s0.quantity = 15; s0.collectedBit = 429; s0.event = 0; s0.sourceFlags = 0x08;
		s0.position = eventCenter(_e._events[0], 72.f);
		_e._events[0].enabled = true;
		_e._pickups.push_back(s0);
	}
	if (5 < _e._events.size() && !p.campaign.get(3, 430)) {
		RoomPickup s1;
		s1.item = 33; s1.quantity = 1; s1.collectedBit = 430; s1.event = 5; s1.sourceFlags = 0x08;
		s1.position = eventCenter(_e._events[5], 72.f);
		_e._events[5].enabled = true;
		_e._pickups.push_back(s1);
	}
	return _e.loadPickupModels(_e._pickups);
}

// ---------------------------------------------------------------------------
// Basement Chain: r21a -> r21b -> r21c -> r200 -> r213 -> r219
// ---------------------------------------------------------------------------

bool MansionReturnOwner::loadR21a(const ProgressState &p) {
	// 2 Basement Web Spinners (em20.arc, scale 0.6f)
	Common::Array<uint> spiderGroups;
	spiderGroups.push_back(0); spiderGroups.push_back(1);
	spiderGroups.push_back(3); spiderGroups.push_back(4);
	spiderGroups.push_back(5); spiderGroups.push_back(6);
	const int spiderMdl = ensureEnemyModel("nativePC/arc/em/em20.arc", "model\\em\\em20\\em20", "motion\\em\\em21\\em21_000", spiderGroups);
	if (spiderMdl < 0)
		return false;
	for (uint i = 0; i < 2; ++i) {
		Math::Vector3d pos = (i < _e._enemySpawns.spawns.size())
		                     ? _e._enemySpawns.spawns[i].position
		                     : Math::Vector3d(-420.f + float(i) * 320.f, 0.f, -240.f + float(i) * 180.f);
		float fy = pos.y();
		if (floorHeight(_e._collisionMesh, pos.x(), pos.z(), pos.y(), 80.f, 300.f, fy))
			pos.y() = fy;
		float yaw = (i < _e._enemySpawns.spawns.size()) ? _e._enemySpawns.spawns[i].angles.y() : 0.f;
		if (!spawnEnemy(kEnemyWebSpinner, spiderMdl, 656 + i, pos, yaw, 0.6f, 380))
			return false;
	}

	// Mansion B1 Map visual prop (m03.arc) on AEV 2
	if (2 < _e._events.size() && !p.campaign.get(3, 467)) {
		_extraModel = PropActor();
		_extraModel.position = eventCenter(_e._events[2], 125.f);
		posePropActor(nullptr, nullptr, "model\\item\\m03\\m03", true, "nativePC/arc/model/item/m03.arc", _extraModel, _e._status);
	}
	// Shotgun Shells (18 x 6) on AEV 0
	if (0 < _e._events.size() && !p.campaign.get(3, 431)) {
		RoomPickup sh;
		sh.item = 18; sh.quantity = 6; sh.collectedBit = 431; sh.event = 0; sh.sourceFlags = 0x08;
		sh.position = eventCenter(_e._events[0], 65.f);
		_e._events[0].enabled = true;
		_e._pickups.push_back(sh);
	}
	return _e.loadPickupModels(_e._pickups);
}

bool MansionReturnOwner::loadR21b(const ProgressState &p) {
	const uint supEv[4] = {2, 3, 4, 5};
	const uint supIt[4] = {18, 17, 34, 36};
	const uint supQt[4] = {6, 15, 1, 1};
	const uint supBt[4] = {432, 433, 434, 435};
	for (uint i = 0; i < 4; ++i) {
		if (supEv[i] < _e._events.size() && !p.campaign.get(3, supBt[i])) {
			RoomPickup sp;
			sp.item = supIt[i]; sp.quantity = supQt[i]; sp.collectedBit = supBt[i]; sp.event = supEv[i]; sp.sourceFlags = 0x08;
			sp.position = eventCenter(_e._events[supEv[i]], supIt[i] >= 34 ? 2.f : 68.f);
			_e._events[supEv[i]].enabled = true;
			_e._pickups.push_back(sp);
		}
	}
	return _e.loadPickupModels(_e._pickups);
}

bool MansionReturnOwner::loadR213(const ProgressState &p) {
	const bool powered = p.campaign.get(1, 34);
	for (uint i = 0; i < _e._doors.size(); ++i) {
		if (_e._doors[i].stage == 2 && _e._doors[i].room == 0x00)
			_e._doors[i].enabled = powered;
		if (_e._doors[i].stage == 2 && _e._doors[i].room == 0x16)
			_e._doors[i].enabled = false; // Broken handle door to r216
	}
	const uint supEv[3] = {2, 4, 5};
	const uint supIt[3] = {34, 34, 17};
	const uint supQt[3] = {1, 1, 15};
	const uint supBt[3] = {436, 437, 438};
	for (uint i = 0; i < 3; ++i) {
		if (supEv[i] < _e._events.size() && !p.campaign.get(3, supBt[i])) {
			RoomPickup sp;
			sp.item = supIt[i]; sp.quantity = supQt[i]; sp.collectedBit = supBt[i]; sp.event = supEv[i]; sp.sourceFlags = 0x08;
			sp.position = eventCenter(_e._events[supEv[i]], supIt[i] == 34 ? 2.f : 72.f);
			_e._events[supEv[i]].enabled = true;
			_e._pickups.push_back(sp);
		}
	}
	return _e.loadPickupModels(_e._pickups);
}

bool MansionReturnOwner::loadR219(const ProgressState &p) {
	// Battery (item 67, qty 1, bit 439) on AEV 0 + supplies on AEV 1..3
	const uint evs[4] = {0, 1, 2, 3};
	const uint its[4] = {67, 16, 17, 112};
	const uint qts[4] = {1, 6, 15, 1};
	const uint bts[4] = {439, 440, 441, 442};
	for (uint i = 0; i < 4; ++i) {
		if (evs[i] < _e._events.size() && !p.campaign.get(3, bts[i])) {
			RoomPickup sp;
			sp.item = its[i]; sp.quantity = qts[i]; sp.collectedBit = bts[i]; sp.event = evs[i]; sp.sourceFlags = 0x08;
			sp.position = eventCenter(_e._events[evs[i]], 74.f);
			_e._events[evs[i]].enabled = true;
			_e._pickups.push_back(sp);
		}
	}
	return _e.loadPickupModels(_e._pickups);
}

// ---------------------------------------------------------------------------
// r212: 2F Forest Balcony (Grenade Launcher 7 + Forest Speyer Zombie Ambush)
// ---------------------------------------------------------------------------

bool MansionReturnOwner::loadR212(const ProgressState &p) {
	// Forest Speyer zombie (em13.arc, intact part groups {11, 21, 23, 31, 33, 40})
	Common::Array<uint> forestGroups;
	forestGroups.push_back(11); forestGroups.push_back(21); forestGroups.push_back(23);
	forestGroups.push_back(31); forestGroups.push_back(33); forestGroups.push_back(40);
	const int forestMdl = ensureEnemyModel("nativePC/arc/em/em13.arc", "model\\em\\em13\\em13", "motion\\em\\em10\\em10_000", forestGroups);
	if (forestMdl >= 0 && !p.campaign.get(2, 658)) {
		Math::Vector3d fpos = !_e._enemySpawns.spawns.empty()
		                      ? _e._enemySpawns.spawns[0].position
		                      : ((0 < _e._events.size()) ? eventCenter(_e._events[0]) : Math::Vector3d(420.f, 0.f, -520.f));
		float fy = fpos.y();
		if (floorHeight(_e._collisionMesh, fpos.x(), fpos.z(), fpos.y(), 60.f, 100.f, fy))
			fpos.y() = fy;
		CustomEnemy ce;
		ce.kind = kEnemyForest;
		ce.modelIndex = uint(forestMdl);
		ce.persistentId = 658;
		ce.health = ce.maxHealth = 460;
		ce.position = fpos;
		ce.dropTargetY = fpos.y();
		ce.yaw = !_e._enemySpawns.spawns.empty() ? _e._enemySpawns.spawns[0].angles.y() : 0.f;
		ce.scale = 1.04f;
		ce.motion = 0;
		ce.frame = 0.f;
		ce.state = 7; // Dormant until player approaches or takes Grenade Launcher
		ce.active = true;
		EnemyActor scratch;
		scratch.model = ce.modelIndex; scratch.motion = 0; scratch.frame = 0.f; scratch.scale = ce.scale;
		if (poseEnemy(_enemyModels[ce.modelIndex], scratch, _e._status)) {
			ce.pose = scratch.pose;
			ce.normals = scratch.normalPose;
			_customEnemies.push_back(ce);
		}
	}

	// Grenade Launcher (item 7, qty 6, bit 443) on AEV 11 (or AEV 0 fallback)
	const uint glEv = (11 < _e._events.size()) ? 11 : 0;
	if (glEv < _e._events.size() && !p.campaign.get(3, 443)) {
		RoomPickup gl;
		gl.item = 7; gl.quantity = MIN<uint>(6, firearmCapacity(7)); gl.collectedBit = 443; gl.event = glEv; gl.sourceFlags = 0x08;
		gl.position = eventCenter(_e._events[glEv], 32.f);
		_e._events[glEv].enabled = true;
		_e._pickups.push_back(gl);
	}
	const uint supEv[3] = {1, 3, 14};
	const uint supIt[3] = {112, 34, 34};
	const uint supBt[3] = {444, 445, 446};
	for (uint i = 0; i < 3; ++i) {
		if (supEv[i] < _e._events.size() && !p.campaign.get(3, supBt[i])) {
			RoomPickup sp;
			sp.item = supIt[i]; sp.quantity = 1; sp.collectedBit = supBt[i]; sp.event = supEv[i]; sp.sourceFlags = 0x08;
			sp.position = eventCenter(_e._events[supEv[i]], supIt[i] == 34 ? 2.f : 42.f);
			_e._events[supEv[i]].enabled = true;
			_e._pickups.push_back(sp);
		}
	}
	return _e.loadPickupModels(_e._pickups);
}

// ---------------------------------------------------------------------------
// Courtyard Return Adders & Second Battery (67) Elevator (r300, r301, r302, r304)
// ---------------------------------------------------------------------------

bool MansionReturnOwner::loadR300(const ProgressState &p) {
	const bool batteryInstalled = p.campaign.get(1, 45);
	for (uint i = 0; i < _e._doors.size(); ++i) {
		if (_e._doors[i].stage == 3 && _e._doors[i].room == 0x02)
			_e._doors[i].enabled = batteryInstalled;
	}
	_r300Platform = PropActor();
	_r300Platform.position = (0 < _e._events.size()) ? eventCenter(_e._events[0]) : Math::Vector3d(-1134.9f, 100.f, 347.3f);
	posePropActor(&_e._file, &_e._archive, "model\\ido\\ido036\\ido036", false, nullptr, _r300Platform, _e._status);

	const uint herbEv[2] = {1, 2};
	const uint herbBt[2] = {447, 448};
	for (uint i = 0; i < 2; ++i) {
		if (herbEv[i] < _e._events.size() && _e._events[herbEv[i]].type == 4 && !p.campaign.get(3, herbBt[i])) {
			RoomPickup hp;
			hp.item = 34; hp.quantity = 1; hp.collectedBit = herbBt[i]; hp.event = herbEv[i]; hp.sourceFlags = 0x01;
			hp.position = eventCenter(_e._events[herbEv[i]], 2.f);
			_e._events[herbEv[i]].enabled = true;
			_e._pickups.push_back(hp);
		}
	}
	return _e.loadPickupModels(_e._pickups);
}

bool MansionReturnOwner::loadR301(const ProgressState &p) {
	if (!p.campaign.get(3, 69))
		return true;
	Common::Array<uint> groups;
	groups.push_back(0);
	const int adderMdl = ensureEnemyModel("nativePC/arc/em/em02a.arc", "model\\em\\em02\\em02a", "motion\\em\\em02\\em02_000", groups);
	if (adderMdl < 0)
		return false;

	const uint count = MIN<uint>(10, MAX<uint>(4, _e._enemySpawns.spawns.size()));
	for (uint i = 0; i < count && (153 + i) <= 162; ++i) {
		Math::Vector3d pos = (i < _e._enemySpawns.spawns.size())
		                     ? _e._enemySpawns.spawns[i].position
		                     : Math::Vector3d(820.f - float(i) * 180.f, 500.f, -850.f + float(i % 3) * 260.f);
		float yaw = (i < _e._enemySpawns.spawns.size()) ? _e._enemySpawns.spawns[i].angles.y() : 0.f;
		if (!spawnEnemy(kEnemyAdder, adderMdl, 153 + i, pos, yaw, 1.f, 120))
			return false;
	}
	return true;
}

bool MansionReturnOwner::loadR302(const ProgressState &p) {
	const bool batteryInstalled = p.campaign.get(1, 45);
	for (uint i = 0; i < _e._doors.size(); ++i) {
		if (_e._doors[i].stage == 3 && _e._doors[i].room == 0x00)
			_e._doors[i].enabled = batteryInstalled;
		if (_e._doors[i].stage == 3 && _e._doors[i].room == 0x07 && _e._doors[i].destination.z() > -85.f) {
			_e._doors[i].destination.y() = -11.3f;
			_e._doors[i].destination.z() = -108.f;
		}
	}
	return true;
}

bool MansionReturnOwner::loadR304(const ProgressState &p) {
	// Tree-dropping Adders on AEV[0..2] (first Residence trip or post-Helmet Key 3/69)
	Common::Array<uint> groups;
	groups.push_back(0);
	const int adderMdl = ensureEnemyModel("nativePC/arc/em/em02a.arc", "model\\em\\em02\\em02a", "motion\\em\\em02\\em02_000", groups);
	if (adderMdl < 0)
		return false;

	const uint count = p.campaign.get(3, 69) ? 4U : 3U;
	for (uint i = 0; i < count; ++i) {
		const uint trig = i % 3;
		Math::Vector3d pos = (i < _e._enemySpawns.spawns.size())
		                     ? _e._enemySpawns.spawns[i].position
		                     : ((trig < _e._events.size()) ? eventCenter(_e._events[trig]) : Math::Vector3d(120.f * float(i), 0.f, -200.f * float(i)));
		if (!spawnEnemy(kEnemyAdder, adderMdl, 610 + i, pos, float(i) * 1.4f, 1.f, 120, true, trig))
			return false;
	}
	return true;
}

// ---------------------------------------------------------------------------
//Runtime Update, Interaction, Dialog, UseItem, Keys, Draw
// ---------------------------------------------------------------------------

bool MansionReturnOwner::update(uint32 elapsed) {
	if (!eligible(elapsed))
		return false;
	const float units = MIN<uint32>(elapsed, 100) * 0.03f;

	// Check Chris collecting Metal Object (65, bit 428) in r119 -> arm Rebecca scream in r206
	if (_stage == 1 && _room == 0x19 && !_e._progress.character &&
	    _e._progress.campaign.get(3, 428) && !_e._progress.campaign.get(0, 34) &&
	    !_e._progress.campaign.get(1, kFlagR119RebeccaScream)) {
		_e._progress.campaign.set(1, kFlagR119RebeccaScream);
		_e._notice = "A piercing scream echoes from the second floor!";
		_e._noticeUntil = _e._system->getMillis() + 5000;
	}

	if (_stage == 2 && _room == 0x0c) {
		updateR20c(units);
		return true;
	}
	if (_stage == 2 && _room == 0x15)
		updateR215(units);

	updateCustomEnemies(units, elapsed);
	return !_customEnemies.empty() || (_stage == 2 && _room == 0x15);
}

bool MansionReturnOwner::interact() {
	if (!_loaded || _failed || busy() || !_e._dialogPages.empty())
		return false;

	const Math::Vector3d &pp = _e._playerPosition;
	const float pyaw = _e._playerYaw;

	// r20c interactive callbacks (wall switch 3->102, jump pit 0->105, grave/diary 1/5->103)
	if (_stage == 2 && _room == 0x0c) {
		if (_r20cDynamicCallbacks[3] && 3 < _e._events.size() && nearEventOrInside(_e._events[3], pp, pyaw)) {
			_e._events[3].enabled = false;
			return startR20cTask(_r20cDynamicCallbacks[3]);
		}
		if ((_r20cDynamicCallbacks[1] || _e._progress.campaign.get(1, 15)) && pp.y() > 250.f &&
		    0 < _e._events.size() && nearEventOrInside(_e._events[0], pp, pyaw, 85.f)) {
			_e._events[0].enabled = false;
			return startR20cTask(_r20cDynamicCallbacks[1] ? _r20cDynamicCallbacks[1] : 105);
		}
		if (!_e._progress.campaign.get(1, 14) && pp.y() < 120.f) {
			const bool nearGrave = (1 < _e._events.size() && nearEventOrInside(_e._events[1], pp, pyaw, 85.f)) ||
			                       (5 < _e._events.size() && nearEventOrInside(_e._events[5], pp, pyaw, 85.f)) ||
			                       ((pp - Math::Vector3d(688.3f, 0.f, -372.3f)).length() < 115.f);
			if (nearGrave) {
				if (1 < _e._events.size())
					_e._events[1].enabled = false;
				return startR20cTask(_r20cStaticCallbacks[2] ? _r20cStaticCallbacks[2] : 103);
			}
		}
		return false;
	}

	// r216 broken handle on ADR[0] -> r213 (AEV 6)
	if (_stage == 2 && _room == 0x16) {
		const int fd = facingDoor(_e._doors, pp, pyaw);
		const bool atBrokenDoor = (6 < _e._events.size() && nearEventOrInside(_e._events[6], pp, pyaw)) ||
		                          (fd >= 0 && _e._doors[fd].stage == 2 && _e._doors[fd].room == 0x13);
		if (atBrokenDoor) {
			_e._progress.campaign.set(4, 0xf3);
			for (uint i = 0; i < _e._doors.size(); ++i) {
				if (_e._doors[i].stage == 2 && _e._doors[i].room == 0x13)
					_e._doors[i].enabled = false;
			}
			const GameMessage *m = findMessageById(_e._roomMessages, 1);
			return _e.showMessage(m ? sanitizeRoomMessage(m->text, false)
			                        : Common::String("The knob is broken. It won't open from this side."));
		}
		return false;
	}

	// r215 Trophy Room: light switch AEV[4] + Yellow Gem AEV[2] + Red Gem AEV[3]
	if (_stage == 2 && _room == 0x15) {
		if (4 < _e._events.size() && nearEventOrInside(_e._events[4], pp, pyaw)) {
			const GameMessage *m = findMessageById(_e._roomMessages, 0);
			const Common::String prompt = m ? sanitizeRoomMessage(m->text, true)
			                                : Common::String("There is a light switch. Flip it?<YN>");
			if (_e.showMessage(prompt, true)) {
				_pendingDialog = kDialogR215LightSwitch;
				return true;
			}
		}
		for (uint g = 0; g < 2; ++g) {
			const uint evIdx = 2 + g;
			const uint bit = (g == 0) ? 420 : 421;
			if (_e._progress.campaign.get(3, bit) || evIdx >= _e._events.size())
				continue;
			const Math::Vector3d cabDist = _r215Cabinets[g].position - pp;
			const bool atHead = nearEventOrInside(_e._events[evIdx], pp, pyaw, 85.f) ||
			                    (_r215CabinetPositioned[g] && sqrtf(cabDist.x() * cabDist.x() + cabDist.z() * cabDist.z()) < 85.f);
			if (!atHead)
				continue;
			if (!_r215CabinetPositioned[g])
				return _e.showMessage("Something glitters high up in the mounted head's eye, out of reach.");
			if (!_r215LightsOff) {
				_r215EagleTarget = _r215Cabinets[g].position + Math::Vector3d(0.f, 150.f, 0.f);
				_r215EagleSwoop = 36.f;
				const GameMessage *m = findMessageById(_e._roomMessages, g == 0 ? 1 : 2);
				return _e.showMessage(m ? sanitizeRoomMessage(m->text, false)
				                        : Common::String("The stuffed eagle swoops down! It's watching every move in the light!"));
			}
			const uint gemItem = (g == 0) ? 74 : 72;
			const GameMessage *itemName = _e.itemMessage(gemItem);
			const Common::String q = Common::String("Take the ") + (itemName ? itemName->text : (g == 0 ? "Yellow Gemstone" : "Red Gemstone")) + "?<YN>";
			if (_e.showMessage(q, true)) {
				_pendingDialog = (g == 0) ? kDialogR215YellowGem : kDialogR215RedGem;
				return true;
			}
		}
		return false;
	}

	// r119 Spencer's Study: desk lamp switch AEV[1]
	if (_stage == 1 && _room == 0x19) {
		if (1 < _e._events.size() && nearEventOrInside(_e._events[1], pp, pyaw)) {
			const GameMessage *m = findMessageById(_e._roomMessages, 4);
			bool hasYn = false;
			Common::String text = m ? sanitizeRoomMessage(m->text, false, &hasYn) : Common::String();
			if (hasYn) {
				if (_e.showMessage(sanitizeRoomMessage(m->text, true), true)) {
					_pendingDialog = kDialogR119LampSwitch;
					return true;
				}
			} else {
				_r119LampLit = !_r119LampLit;
				_e._progress.campaign.set(4, 0x47, _r119LampLit);
				applyPairedLightingCamera(_r119LampLit);
				return _e.showMessage(text.empty() ? Common::String(_r119LampLit ? "Turned on the desk lamp." : "Turned off the desk lamp.") : text);
			}
		}
		return false;
	}

	// r21a Mansion B1 Map on AEV[2]
	if (_stage == 2 && _room == 0x1a) {
		if (!_e._progress.campaign.get(3, 467) && 2 < _e._events.size() && nearEventOrInside(_e._events[2], pp, pyaw, 80.f)) {
			if (_e.showMessage("Take the Mansion B1 Map?<YN>", true)) {
				_pendingDialog = kDialogR21aMapConfirm;
				return true;
			}
		}
		return false;
	}

	// r21b Elevator Power Control Panel on AEV[0] -> sets (1, 34)
	if (_stage == 2 && _room == 0x1b) {
		if (0 < _e._events.size() && nearEventOrInside(_e._events[0], pp, pyaw, 80.f)) {
			if (_e._progress.campaign.get(1, 34)) {
				const GameMessage *m2 = findMessageById(_e._roomMessages, 2);
				return _e.showMessage(m2 ? sanitizeRoomMessage(m2->text, false)
				                         : Common::String("The elevator power supply is already active."));
			}
			const GameMessage *m0 = findMessageById(_e._roomMessages, 0);
			const Common::String prompt = m0 ? sanitizeRoomMessage(m0->text, true)
			                                 : Common::String("Elevator power control panel. Activate the power supply?<YN>");
			if (_e.showMessage(prompt, true)) {
				_pendingDialog = kDialogR21bPowerSwitch;
				return true;
			}
		}
		return false;
	}

	// r213 Elevator call button AEV[3] gated on (1, 34) + broken knob AEV[7]
	if (_stage == 2 && _room == 0x13) {
		if (3 < _e._events.size() && nearEventOrInside(_e._events[3], pp, pyaw, 80.f)) {
			if (!_e._progress.campaign.get(1, 34)) {
				const GameMessage *m3 = findMessageById(_e._roomMessages, 3);
				return _e.showMessage(m3 ? sanitizeRoomMessage(m3->text, false)
				                         : Common::String("The elevator is not receiving any power."));
			}
			const GameMessage *m4 = findMessageById(_e._roomMessages, 4);
			const Common::String prompt = m4 ? sanitizeRoomMessage(m4->text, true)
			                                 : Common::String("Activate the elevator?<YN>");
			if (_e.showMessage(prompt, true)) {
				_pendingDialog = kDialogR213ElevatorCall;
				return true;
			}
		}
		if (7 < _e._events.size() && nearEventOrInside(_e._events[7], pp, pyaw, 75.f)) {
			_e._progress.campaign.set(4, 0xf2);
			const GameMessage *m5 = findMessageById(_e._roomMessages, 5);
			return _e.showMessage(m5 ? sanitizeRoomMessage(m5->text, false)
			                         : Common::String("The doorknob is broken."));
		}
		return false;
	}

	// r212 Forest's corpse inspection AEV[0] (let Grenade Launcher pickup AEV[11] take priority while uncollected)
	if (_stage == 2 && _room == 0x12) {
		if (!_e._progress.campaign.get(3, 443) && 11 < _e._events.size() &&
		    canReachWorldPickup(2, 0x12, _e._events[11], pp, pyaw))
			return false;
		if (0 < _e._events.size() && nearEventOrInside(_e._events[0], pp, pyaw, 75.f)) {
			_e._progress.campaign.set(1, 0x80);
			const GameMessage *m0 = findMessageById(_e._roomMessages, 0);
			return _e.showMessage(m0 ? sanitizeRoomMessage(m0->text, false)
			                         : Common::String("It's Forest! He's been pecked to death by crows..."));
		}
		return false;
	}

	// r302 Lower Second Courtyard Battery Elevator (AEV[1] shaft, AEV[0]/AEV[5] lift)
	if (_stage == 3 && _room == 0x02) {
		const bool hasBattery = _e._progress.campaign.get(1, 45);
		if (!hasBattery && 1 < _e._events.size() && nearEventOrInside(_e._events[1], pp, pyaw, 75.f)) {
			const GameMessage *m0 = findMessageById(_e._roomMessages, 0);
			return _e.showMessage(m0 ? sanitizeRoomMessage(m0->text, false)
			                         : Common::String("The battery is missing from the elevator power slot."));
		}
		const bool atLift = (5 < _e._events.size() && nearEventOrInside(_e._events[5], pp, pyaw, 85.f)) ||
		                    (0 < _e._events.size() && nearEventOrInside(_e._events[0], pp, pyaw, 85.f));
		if (atLift) {
			if (!hasBattery) {
				const GameMessage *m2 = findMessageById(_e._roomMessages, 2);
				return _e.showMessage(m2 ? sanitizeRoomMessage(m2->text, false)
				                         : Common::String("The elevator doesn't seem to have any power."));
			}
			const GameMessage *m3 = findMessageById(_e._roomMessages, 3);
			const Common::String prompt = m3 ? sanitizeRoomMessage(m3->text, true)
			                                 : Common::String("Ride the elevator up to the courtyard?<YN>");
			if (_e.showMessage(prompt, true)) {
				_pendingDialog = kDialogR302RideLift;
				return true;
			}
		}
		return false;
	}

	// r300 Upper Second Courtyard Battery Elevator (ido036 at AEV[0])
	if (_stage == 3 && _room == 0x00) {
		const bool atLift = (0 < _e._events.size() && nearEventOrInside(_e._events[0], pp, pyaw, 90.f)) ||
		                    ((pp - _r300Platform.position).length() < 105.f);
		if (atLift) {
			if (!_e._progress.campaign.get(1, 45)) {
				const GameMessage *m = findMessageById(_e._roomMessages, 1);
				if (!m)
					m = findMessageById(_e._roomMessages, 0);
				return _e.showMessage(m ? sanitizeRoomMessage(m->text, false)
				                        : Common::String("The power seems to be turned off."));
			}
			const GameMessage *m0 = findMessageById(_e._roomMessages, 0);
			const Common::String prompt = m0 ? sanitizeRoomMessage(m0->text, true)
			                                 : Common::String("Get on the elevator?<YN>");
			if (_e.showMessage(prompt, true)) {
				_pendingDialog = kDialogR300RideLift;
				return true;
			}
		}
		return false;
	}

	return false;
}

bool MansionReturnOwner::dialog(bool accept) {
	if (_pendingDialog == kDialogNone)
		return false;

	if (accept && _e._dialogPage + 1 < _e._dialogPages.size()) {
		++_e._dialogPage;
		_e._dialogRevealMs = 0;
		_e._dialogRevealAll = (_e._bookRead == 3);
		return true;
	}

	const PendingDialog action = _pendingDialog;
	_pendingDialog = kDialogNone;
	_e._dialogPages.clear();
	_e._dialogPage = 0;

	switch (action) {
	case kDialogR20cModal:
		if (_e._bookRead == 3) {
			_e._bookRead = 0;
			_e._readingFileId = -1;
		}
		_r20cChoiceAnswer = accept ? 0 : 1; // 4f66f0: 0 = Yes, 1 = No
		_r20cPendingMessage = false;
		_r20cPendingFile = false;
		return true;

	case kDialogR215LightSwitch:
		if (accept) {
			_r215LightsOff = !_r215LightsOff;
			_e._progress.campaign.set(1, kFlagR215LightsOff, _r215LightsOff);
			if (_e._sound)
				_e._sound->confirm();
			applyPairedLightingCamera(_r215LightsOff);
		}
		return true;

	case kDialogR215YellowGem:
	case kDialogR215RedGem: {
		if (!accept)
			return true;
		const uint item = (action == kDialogR215YellowGem) ? 74 : 72;
		const uint bit = (action == kDialogR215YellowGem) ? 420 : 421;
		if (_e.loadInventoryIcon(item) && _e._progress.collectPickup(item, 1, bit, 1)) {
			if (_e._sound)
				_e._sound->pickup();
			const GameMessage *nm = _e.itemMessage(item);
			_e._notice = "Taken: " + (nm ? nm->text : Common::String("Gemstone"));
			_e._noticeUntil = _e._system->getMillis() + 4500;
		} else {
			_e._notice = "There is no room in your inventory.";
			_e._noticeUntil = _e._system->getMillis() + 4000;
		}
		return true;
	}

	case kDialogR119LampSwitch:
		if (accept) {
			_r119LampLit = !_r119LampLit;
			_e._progress.campaign.set(4, 0x47, _r119LampLit);
			applyPairedLightingCamera(_r119LampLit);
		}
		return true;

	case kDialogR21aMapConfirm:
		if (accept) {
			_e._progress.campaign.set(3, 467);
			_e._mapData.revealMapItem(303, _e._progress.campaign);
			_e._mapData.revealMapItem(302, _e._progress.campaign);
			_extraModel = PropActor();
			if (_e._sound)
				_e._sound->pickup();
			_e.showMessage("Obtained the Mansion B1 Map.");
		}
		return true;

	case kDialogR21bPowerSwitch:
		if (accept) {
			_e._progress.campaign.set(1, 34);
			if (_e._sound)
				_e._sound->roomCue(0x14);
			const GameMessage *m1 = findMessageById(_e._roomMessages, 1);
			_e.showMessage(m1 ? sanitizeRoomMessage(m1->text, false)
			                  : Common::String("The elevator power supply has been restored!"));
		}
		return true;

	case kDialogR213ElevatorCall:
		if (accept) {
			for (uint i = 0; i < _e._doors.size(); ++i) {
				if (_e._doors[i].stage == 2 && (_e._doors[i].room == 0x00 || _e._doors[i].room == 0x1c)) {
					_e._doors[i].enabled = true;
					_e.useDoor(-1, int(i));
					return true;
				}
			}
		}
		return true;

	case kDialogR302RideLift:
		if (accept) {
			for (uint i = 0; i < _e._doors.size(); ++i) {
				if (_e._doors[i].stage == 3 && _e._doors[i].room == 0x00) {
					_e._doors[i].enabled = true;
					_e.useDoor(-1, int(i));
					return true;
				}
			}
		}
		return true;

	case kDialogR300RideLift:
		if (accept) {
			for (uint i = 0; i < _e._doors.size(); ++i) {
				if (_e._doors[i].stage == 3 && _e._doors[i].room == 0x02) {
					_e._doors[i].enabled = true;
					_e.useDoor(-1, int(i));
					return true;
				}
			}
		}
		return true;

	case kDialogRedJewelryCombine:
		if (accept && combineRedJewelryBox(_e._progress)) {
			_e.loadInventoryIcon(26);
			if (_e._sound)
				_e._sound->confirm();
			_e.showMessage("Fitted the Red Gemstone into the Jewelry Box. It transformed into a Broach!");
		}
		return true;

	default:
		break;
	}
	return false;
}

bool MansionReturnOwner::useItem(uint item) {
	if (!_loaded || _failed || busy())
		return false;

	// Support solving Red Gemstone (72) + Jewelry Box (102) -> Broach (26) via Use as well as Combine
	if ((item == 72 || item == 102) && _e._progress.inventory.count(72) && _e._progress.inventory.count(102)) {
		_e._inventoryOpen = false;
		_e._inventoryMenu = _e._inventoryHeader = -1;
		_jewelryOverlayOpen = true;
		return true;
	}

	// r302: Use Battery (item 67) on AEV[1] elevator battery niche
	if (_stage == 3 && _room == 0x02 && item == 67 && !_e._progress.campaign.get(1, 45)) {
		const bool atSlot = (1 < _e._events.size() && nearEventOrInside(_e._events[1], _e._playerPosition, _e._playerYaw, 85.f)) ||
		                    (5 < _e._events.size() && nearEventOrInside(_e._events[5], _e._playerPosition, _e._playerYaw, 85.f));
		if (!atSlot)
			return false;
		for (uint i = 0; i < _e._progress.inventory.capacity; ++i) {
			if (_e._progress.inventory.slots[i].item == 67) {
				_e._progress.inventory.remove(i, 1);
				break;
			}
		}
		_e._progress.campaign.set(1, 45);
		_e._progress.campaign.set(4, 0xd2);
		for (uint i = 0; i < _e._doors.size(); ++i) {
			if (_e._doors[i].stage == 3 && _e._doors[i].room == 0x00)
				_e._doors[i].enabled = true;
		}
		_e._inventoryOpen = false;
		_e._inventoryMenu = _e._inventoryHeader = -1;
		if (_e._sound)
			_e._sound->confirm();
		const GameMessage *m1 = findMessageById(_e._roomMessages, 1);
		_e.showMessage(m1 ? sanitizeRoomMessage(m1->text, false)
		                  : Common::String("Installed the Battery. Power has been restored to the courtyard elevator!"));
		return true;
	}

	return false;
}

bool MansionReturnOwner::handleKey(Common::KeyCode key, bool pressed, bool repeat) {
	if (!_jewelryOverlayOpen)
		return false;
	if (!pressed || repeat)
		return true;
	if (key == Common::KEYCODE_ESCAPE || key == Common::KEYCODE_BACKSPACE) {
		_jewelryOverlayOpen = false;
		return true;
	}
	if (key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER || key == Common::KEYCODE_SPACE) {
		_jewelryOverlayOpen = false;
		if (combineRedJewelryBox(_e._progress)) {
			_e.loadInventoryIcon(26);
			if (_e._sound)
				_e._sound->confirm();
			_e.showMessage("Fitted the Red Gemstone into the lid recess. The box clicked open, revealing a Broach!");
		}
		return true;
	}
	return true;
}

void MansionReturnOwner::draw(Graphics::Surface &surface, const RoomProjection &projection, Common::Array<float> &depth, const ActorFlash &flash) {
	if (!_loaded || _e._customRoom || _e._stage != _stage || _e._room != _room)
		return;

	RoomDiffuseLighting lighting;
	const bool hasLight = prepareRoomDiffuseLighting(_e._roomGeometry, flash.roomCut, flash.lightGroup, lighting, _e._status);

	const auto drawProp = [&](const PropActor &p) {
		if (!p.loaded || !(p.query & 2) || p.pose.empty())
			return;
		if (hasLight)
			drawRoomModelBanded(surface, p.model, projection, Math::Vector3d(), 0.f, depth, p.pose, p.normals, lighting, flash);
		else
			drawPlayer(surface, p.model.mesh, projection, Math::Vector3d(), 0.f, depth, &p.model.materials, &p.model.textures, &p.pose, &flash, &p.normals);
	};

	if (_stage == 2 && _room == 0x0c) {
		for (uint i = 0; i < _r20cActorCount; ++i) {
			if (!_r20cActors[i].isPickup)
				drawProp(_r20cActors[i]);
		}
	} else if (_stage == 2 && _room == 0x15) {
		drawProp(_r215Eagle);
		drawProp(_r215Cabinets[0]);
		drawProp(_r215Cabinets[1]);
	} else if (_stage == 3 && _room == 0x00) {
		drawProp(_r300Platform);
	}

	if (_extraModel.loaded) {
		if (_stage == 1 && _room == 0x11 && _e._progress.campaign.get(3, 498))
			_extraModel.loaded = false;
		else
			drawProp(_extraModel);
	}

	for (uint i = 0; i < _customEnemies.size(); ++i) {
		const CustomEnemy &ce = _customEnemies[i];
		if (!ce.active || ce.pose.empty() || ce.modelIndex >= _enemyModels.size() || ce.state == 7)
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

void MansionReturnOwner::drawOverlay(Graphics::Surface &screen) const {
	if (_stage == 2 && _room == 0x0c && _r20cFade < 0.99f) {
		const int keep = CLIP<int>(int(_r20cFade * 255.f), 0, 255);
		for (int y = 0; y < screen.h; ++y) {
			for (int x = 0; x < screen.w; ++x) {
				byte r, g, b;
				screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(x, y)), r, g, b);
				WRITE_UINT32(screen.getBasePtr(x, y), screen.format.RGBToColor(r * keep / 255, g * keep / 255, b * keep / 255));
			}
		}
	}
	if (!_jewelryOverlayOpen)
		return;
	const float uiScale = screen.w / 800.0f;
	const int boxW = int(roundf(400 * uiScale));
	const int boxH = int(roundf(135 * uiScale));
	const int left = (screen.w - boxW) / 2;
	const int top = (screen.h - boxH) / 2;
	for (int y = MAX(0, top); y < MIN<int>(screen.h, top + boxH); ++y) {
		for (int x = MAX(0, left); x < MIN<int>(screen.w, left + boxW); ++x) {
			byte r, g, b;
			screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(x, y)), r, g, b);
			WRITE_UINT32(screen.getBasePtr(x, y), screen.format.RGBToColor(r * 65 / 255, g * 68 / 255, b * 76 / 255));
		}
	}
	const uint32 white = screen.format.RGBToColor(220, 224, 228);
	const uint32 ruby = screen.format.RGBToColor(238, 105, 110);
	const uint32 green = screen.format.RGBToColor(120, 225, 172);
	_e._dialogFont.drawString(&screen, Common::U32String("JEWELRY BOX - RED GEMSTONE RECESS"), left + int(22 * uiScale), top + int(18 * uiScale), boxW - int(44 * uiScale), ruby);
	_e._dialogFont.drawString(&screen, Common::U32String("Fit the Red Gemstone into the lid recess?"), left + int(22 * uiScale), top + int(54 * uiScale), boxW - int(44 * uiScale), white);
	_e._dialogFont.drawString(&screen, Common::U32String("Enter: Insert Red Gemstone   Esc: Cancel"), left + int(22 * uiScale), top + int(94 * uiScale), boxW - int(44 * uiScale), green);
}

bool MansionReturnOwner::busy() const {
	if (_jewelryOverlayOpen)
		return true;
	if (_stage == 2 && _room == 0x0c) {
		if (_r20cPlayerSuspended || _r20cPendingMessage || _r20cPendingFile || ((_r20cWord30 & (1U << 8)) != 0))
			return true;
		for (uint i = 2; i <= 7; ++i) {
			if (_r20cTaskActive[i])
				return true;
		}
	}
	return false;
}

bool MansionReturnOwner::dialogChoice() const {
	if (_pendingDialog == kDialogNone)
		return false;
	if (_pendingDialog == kDialogR20cModal)
		return _r20cPendingMessage && !_r20cPendingFile;
	return true;
}

uint MansionReturnOwner::mapCamera(uint cut) const {
	if (_stage == 2 && _room == 0x0c && cut < ARRAYSIZE(_r20cCutMap))
		return _r20cCutMap[cut];
	if (_stage == 2 && _room == 0x15 && _r215LightsOff && cut < 5)
		return cut + 5;
	if (_stage == 1 && _room == 0x19 && _r119LampLit && (cut % 2) == 0)
		return cut + 1;
	return cut;
}

} // namespace HD
} // namespace Reevengi
