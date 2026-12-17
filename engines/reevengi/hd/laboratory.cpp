/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/laboratory.h"
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/file.h"
#include <cmath>

namespace Reevengi {
namespace HD {

namespace {

float wrapAngle(float a) {
	a = fmodf(a + float(M_PI), float(2.0 * M_PI));
	if (a < 0.0f)
		a += float(2.0 * M_PI);
	return a - float(M_PI);
}

Common::String sanitizeLabMessage(const Common::String &raw, bool choice) {
	Common::String out;
	for (uint i = 0; i < raw.size(); ++i) {
		if (raw[i] == '<') {
			uint end = i + 1;
			while (end < raw.size() && raw[end] != '>')
				++end;
			if (end < raw.size()) {
				const Common::String tag(raw.c_str() + i + 1, raw.c_str() + end);
				if (tag == "PAGE" || tag.hasPrefix("COL ") || tag == "CNTR" || tag == "/CNTR" || tag == "OC" || tag.hasPrefix("CUT ") || tag.hasPrefix("F ")) {
					out += '<';
					out += tag;
					out += '>';
				}
				i = end;
				continue;
			}
		}
		if (raw[i] != '\r')
			out += raw[i];
	}
	out.trim();
	if (out.empty())
		out = "...";
	if (choice) {
		out += "\n<YN>";
	}
	return out;
}

bool pickupAlreadyBound(const Common::Array<RoomPickup> &pickups, uint event, uint collectedBit) {
	for (uint i = 0; i < pickups.size(); ++i) {
		if (pickups[i].event == event || pickups[i].collectedBit == collectedBit)
			return true;
	}
	return false;
}

Math::Vector3d eventCentroidPosition(const RoomEvent &ev, float extraY) {
	Math::Vector3d pos(0.0f, float(ev.floor) * 50.0f + extraY, 0.0f);
	if (!ev.polygon.empty()) {
		const float inv = 1.0f / float(ev.polygon.size());
		for (uint i = 0; i < ev.polygon.size(); ++i) {
			pos.x() += ev.polygon[i].getX() * inv;
			pos.z() += ev.polygon[i].getY() * inv;
		}
	}
	return pos;
}

void setQuadPolygon(Common::Array<Math::Vector2d> &poly, float x0, float z0, float x1, float z1) {
	poly.clear();
	poly.push_back(Math::Vector2d(x0, z0));
	poly.push_back(Math::Vector2d(x0, z1));
	poly.push_back(Math::Vector2d(x1, z1));
	poly.push_back(Math::Vector2d(x1, z0));
}

bool playerReachesEvent(const RoomEvent &ev, const Math::Vector3d &pos, float yaw) {
	if (ev.polygon.empty())
		return false;
	RoomEvent probe = ev;
	probe.enabled = true;
	if (probe.areaType == 0x51)
		probe.areaType = 17;
	if (canReachEvent(probe, pos, yaw, 65.0f) || canReachWorldPickup(5, 0, ev, pos, yaw))
		return true;
	if (insidePolygon(probe.polygon, pos.x(), pos.z()))
		return true;
	const Math::Vector3d fwd = pos + Math::Vector3d(sinf(yaw) * 55.0f, 0.0f, cosf(yaw) * 55.0f);
	return insidePolygon(probe.polygon, fwd.x(), fwd.z());
}

bool loadCustomEnemyArchive(const char *arcPath, const char *modelResource, const char *motionPrefix,
		const uint *groupList, uint groupCount, EnemyModel &out, Common::String &error) {
	Common::File f;
	ArcIndex arc;
	if (!f.open(Common::FSNode(ConfMan.getPath("path").join(arcPath))) || !arc.load(f, error))
		return false;
	Common::Array<uint> groups;
	for (uint i = 0; i < groupCount; ++i)
		groups.push_back(groupList[i]);
	const Common::Array<uint> *grpPtr = groupCount ? &groups : nullptr;
	EnemyModel parsed;
	parsed.name = modelResource;
	for (uint i = 0; i < arc.entries().size(); ++i) {
		const ArcEntry &entry = arc.entries()[i];
		if (entry.type == 0x58a15856 && entry.path == modelResource) {
			Common::Array<byte> data;
			if (!parsed.mesh.vertices.empty() || !arc.readEntry(f, i, data, error) ||
			    !decodePlayerMesh(data, parsed.mesh, error, grpPtr) || !decodeSkeleton(data, parsed.bones, error))
				return false;
		} else if (entry.type == 0x76820d81 && entry.path.hasPrefix(motionPrefix)) {
			Common::Array<byte> data;
			if (!parsed.motions.empty() || !arc.readEntry(f, i, data, error) || !decodeMotions(data, parsed.motions, error))
				return false;
		}
	}
	if (parsed.mesh.vertices.empty() || parsed.bones.empty() || parsed.motions.empty()) {
		error = "Laboratory enemy mesh, skeleton, or motion bank missing";
		return false;
	}
	if (!loadModelMaterials(f, arc, modelResource, parsed.mesh.materialNames, parsed.materials, parsed.textures, error))
		return false;
	out = parsed;
	error.clear();
	return true;
}

bool loadCompanionNpcAsset(uint plIndex, LaboratoryOwner::CompanionNpc &npc, Common::String &error) {
	Common::File f;
	ArcIndex arc;
	const Common::String name = Common::String::format("pl%02u", plIndex);
	if (!f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/pl/" + name + ".arc"))) || !arc.load(f, error))
		return false;
	Common::Array<uint> groups;
	groups.push_back(0);
	if (plIndex == 4)
		groups.push_back(1);
	groups.push_back(10);
	groups.push_back(30);
	if (!loadSceneActorModel(f, arc, "model\\pl\\" + name + "\\" + name, npc.model, error, &groups))
		return false;
	const Common::String cmn = (plIndex == 1 || plIndex == 3) ? "motion\\pl\\pl01\\pl01_0cmn" : "motion\\pl\\pl00\\pl00_0cmn";
	for (uint i = 0; i < arc.entries().size(); ++i) {
		if (arc.entries()[i].type == 0x76820d81 && arc.entries()[i].path == cmn) {
			Common::Array<byte> data;
			if (!arc.readEntry(f, i, data, error) || !decodeMotions(data, npc.motions, error))
				return false;
			break;
		}
	}
	if (npc.motions.empty())
		return false;
	npc.motion = 0;
	npc.frame = 0.0f;
	Common::Array<Math::Matrix4> joints;
	return posePlayer(npc.model.mesh, npc.model.bones, &npc.motions[0], 0.0f, npc.pose, error, false, &joints) &&
		poseNormals(npc.model.mesh, npc.model.bones, joints, npc.normals);
}

uint weaponHitDamage(uint weaponClass, uint equippedWeapon, bool isBoss) {
	if (equippedWeapon == 14 || equippedWeapon == 10 || weaponClass == 7 || weaponClass == 6 || weaponClass == 99)
		return 9999U;
	if (weaponClass == 3 || equippedWeapon == 11) // Magnum
		return isBoss ? 650U : 1200U;
	if (weaponClass == 4 || equippedWeapon == 6 || equippedWeapon == 13) // Shotgun
		return isBoss ? 320U : 460U;
	if (weaponClass == 16) // Handgun critical
		return isBoss ? 260U : 950U;
	if (weaponClass == 1 || equippedWeapon == 1 || equippedWeapon == 2) // Knife
		return isBoss ? 95U : 140U;
	return isBoss ? 150U : 190U; // Handgun / other firearm
}

bool consumeInventoryItem(Inventory &inv, uint item) {
	for (uint i = 0; i < inv.capacity; ++i) {
		if (inv.slots[i].item == item)
			return inv.remove(i, 1);
	}
	return false;
}

const char *xrayTitle(uint id) {
	switch (id) {
	case 1: return "ALEX BECHET";
	case 2: return "CLARK DAVID";
	case 3: return "ED FISHER";
	case 4: return "GAIL HOLLAND";
	default: return "(EMPTY SLOT)";
	}
}

const char *xrayOrganLetter(uint id) {
	switch (id) {
	case 1: return "C  (Colon)";
	case 2: return "E  (Esophagus)";
	case 3: return "L  (Liver)";
	case 4: return "L  (Lungs)";
	default: return "-";
	}
}

static const char *const kPcVkbLayout = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

} // namespace

bool LaboratoryOwner::eligible(uint32 elapsed) const {
	const ProbeEngine &e = _e;
	return elapsed && !_failed && !e._customRoom && e._stage == 5 && e._progress.health &&
		!e._paused && !e._focusPaused && !e._gameMenuOpen && !e._inventoryOpen &&
		!e._examineOpen && !e._filesOpen && !e._boxOpen && !e._mapOpen &&
		e._saveMenuMode == ProbeEngine::kSaveMenuNone && !e._doorTransition.active();
}

bool LaboratoryOwner::tyrantAlive() const {
	for (uint i = 0; i < _enemies.size(); ++i) {
		if (_enemies[i].active && !_enemies[i].dying && _enemies[i].kind == kLabTyrant1 && _enemies[i].health > 0)
			return true;
	}
	return false;
}

bool LaboratoryOwner::ensureEnemyModel(EnemyKind kind) {
	if (kind == kLabZombieCoat) {
		if (_em16Loaded)
			return true;
		static const uint groups[] = {1, 10, 23, 31, 33, 40, 41};
		_em16Loaded = loadCustomEnemyArchive("nativePC/arc/em/em16.arc", "model\\em\\em16\\em16",
			"motion\\em\\em10\\em10_000", groups, ARRAYSIZE(groups), _em16Model, _e._status);
		return _em16Loaded;
	}
	if (kind == kLabZombieNaked) {
		if (_em17Loaded)
			return true;
		static const uint groups[] = {1, 10, 23, 33, 40};
		_em17Loaded = loadCustomEnemyArchive("nativePC/arc/em/em17.arc", "model\\em\\em17\\em17",
			"motion\\em\\em10\\em10_000", groups, ARRAYSIZE(groups), _em17Model, _e._status);
		return _em17Loaded;
	}
	if (kind == kLabChimera) {
		if (_em07Loaded)
			return true;
		static const uint groups[] = {0, 1, 2, 3, 4, 5, 6, 7};
		_em07Loaded = loadCustomEnemyArchive("nativePC/arc/em/em07.arc", "model\\em\\em07\\em07",
			"motion\\em\\em07\\em07_000", groups, ARRAYSIZE(groups), _em07Model, _e._status);
		return _em07Loaded;
	}
	if (kind == kLabTyrant1) {
		if (_em0bLoaded)
			return true;
		static const uint groups[] = {0, 1};
		_em0bLoaded = loadCustomEnemyArchive("nativePC/arc/em/em0b.arc", "model\\em\\em0b\\em0b",
			"motion\\em\\em09\\em09_000", groups, ARRAYSIZE(groups), _em0bModel, _e._status);
		return _em0bLoaded;
	}
	return false;
}

const EnemyModel *LaboratoryOwner::modelFor(EnemyKind kind) const {
	switch (kind) {
	case kLabZombieCoat: return _em16Loaded ? &_em16Model : nullptr;
	case kLabZombieNaked: return _em17Loaded ? &_em17Model : nullptr;
	case kLabChimera: return _em07Loaded ? &_em07Model : nullptr;
	case kLabTyrant1: return _em0bLoaded ? &_em0bModel : nullptr;
	}
	return nullptr;
}

void LaboratoryOwner::poseLabEnemy(LabEnemy &enemy) {
	const EnemyModel *m = modelFor(enemy.kind);
	if (!m || m->motions.empty())
		return;
	EnemyActor scratch;
	uint clip = enemy.motion < m->motions.size() ? enemy.motion : 0;
	if (!m->motions[clip].frames)
		clip = 0;
	const uint maxF = m->motions[clip].frames ? m->motions[clip].frames - 1 : 0;
	scratch.motion = clip;
	scratch.frame = CLIP(enemy.frame, 0.0f, float(maxF));
	scratch.scale = 1.0f;
	scratch.position = enemy.position;
	scratch.yaw = enemy.yaw;
	if (poseEnemy(*m, scratch, _e._status)) {
		enemy.pose = scratch.pose;
		enemy.normals = scratch.normalPose;
	}
}

bool LaboratoryOwner::spawnLabEnemy(EnemyKind kind, uint persistentId, uint hp,
		const Math::Vector3d &pos, float yaw, bool ceiling) {
	if (!ensureEnemyModel(kind))
		return false;
	LabEnemy en;
	en.kind = kind;
	en.persistentId = persistentId;
	en.health = hp;
	en.maxHealth = hp;
	en.active = true;
	en.dying = false;
	en.onCeiling = ceiling;
	en.dropping = false;
	en.position = pos;
	if (!ceiling) {
		float ground = pos.y();
		if (floorHeight(_e._collisionMesh, pos.x(), pos.z(), pos.y(), 60.0f, 120.0f, ground))
			en.position.y() = ground;
	}
	en.yaw = yaw;
	en.motion = (kind == kLabZombieCoat || kind == kLabZombieNaked) ? 5U : (kind == kLabChimera ? (ceiling ? 18U : 3U) : 1U);
	en.frame = 0.0f;
	poseLabEnemy(en);
	_enemies.push_back(en);
	return true;
}

void LaboratoryOwner::syncXraySlotsFromFlags(const CampaignFlags &flags) {
	const bool has119 = flags.get(1, 205);
	const bool has120 = flags.get(1, 206);
	const bool ordered = flags.get(1, 207) || flags.get(1, 208);
	_xraySlots[0] = 1; // ALEX BECHET
	_xraySlots[2] = 3; // ED FISHER
	if (ordered && has119 && has120) {
		_xraySlots[1] = 2; // CLARK DAVID
		_xraySlots[3] = 4; // GAIL HOLLAND
	} else {
		_xraySlots[1] = has119 ? 2U : 0U;
		_xraySlots[3] = has120 ? 4U : 0U;
	}
}

bool LaboratoryOwner::xraysInAlphabeticalOrder() const {
	return _xraySlots[0] == 1 && _xraySlots[1] == 2 && _xraySlots[2] == 3 && _xraySlots[3] == 4;
}

void LaboratoryOwner::bindMissingPickups(const ProgressState &p) {
	ProbeEngine &e = _e;
	struct Spec {
		uint room, event, item, qty, bit, mask;
		float extraY;
		bool hasModel;
		uint gateBank, gateBit;
	};
	const uint defItem = (p.character == 1) ? 121U : 113U;
	const Spec table[] = {
		// r501
		{ 1,  1,  97,  1, 241, 0x37,  5.0f, true,  ~0U,   0 },
		{ 1,  5, 104,  1, 243, 0x37,  5.0f, true,  ~0U,   0 },
		{ 1,  6, 101,  1, 244, 0x31,  5.0f, true,  ~0U,   0 },
		{ 1,  7,  18,  6, 242, 0x33,  5.0f, true,  ~0U,   0 },
		// r503
		{ 3,  0,  94,  1, 385, 0x37, 78.0f, true,  ~0U,   0 },
		// r504
		{ 4,  2,  95,  1, 406, 0x37, 78.0f, true,  ~0U,   0 },
		{ 4,  5,  54,  2, 400, 0x37, 82.0f, true,   1U, 214 },
		{ 4, 11, 309,  1, 473, 0x37, 95.0f, true,  ~0U,   0 },
		{ 4, 10, 218,  1, 487, 0x37, 78.0f, true,  ~0U,   0 },
		// r505
		{ 5,  0, 112,  1, 118, 0x37, 76.0f, true,  ~0U,   0 },
		{ 5,  2,  17, 15, 409, 0x31, 76.0f, true,  ~0U,   0 },
		// r506
		{ 6,  0, defItem, 1, 171, 0x37, 78.0f, true, ~0U, 0 },
		{ 6,  9, 104,  1, 162, 0x37, 78.0f, true,  ~0U,   0 },
		{ 6, 11, 216,  1, 508, 0x37, 78.0f, true,  ~0U,   0 },
		// r507
		{ 7, 15, defItem, 1, 236, 0x37, 78.0f, true, ~0U, 0 },
		{ 7, 16,  18,  6, 251, 0x37, 78.0f, true,  ~0U,   0 },
		// r508
		{ 8,  4, 104,  1, 127, 0x37,  5.0f, true,  ~0U,   0 },
		// r509
		{ 9, 12, 119,  1, 392, 0x37, 48.0f, true,  ~0U,   0 },
		{ 9, 13, 120,  1, 393, 0x37, 76.0f, true,  ~0U,   0 },
		{ 9,  7, 215,  1, 488, 0x37, 76.0f, true,  ~0U,   0 },
		// r50a
		{10,  3, 109,  1, 247, 0x37, 78.0f, true,  ~0U,   0 },
		{10,  0, 217,  1, 489, 0x37, 82.0f, true,  ~0U,   0 },
		// r50e
		{14,  0,  18,  6, 237, 0x37,  5.0f, true,  ~0U,   0 },
		{14,  2,  25,  6, 238, 0x37, 76.0f, true,  ~0U,   0 },
		{14,  1,  68,  3, 239, 0x37, 76.0f, true,  ~0U,   0 },
		{14,  5,  33,  1, 240, 0x37, 76.0f, true,  ~0U,   0 },
		// r50f
		{15,  1, 111,  1, 114, 0x37, 42.0f, true,  ~0U,   0 },
		// r510
		{16,  4, defItem, 1, 175, 0x37,  8.0f, true, ~0U, 0 },
		// r513
		{19, 11, 219,  1, 498, 0x37, 74.0f, false, ~0U,   0 }
	};

	// Relocate off-room parked static AEV boxes onto their walkable in-room tables/consoles
	if (_room == 9) {
		if (12 < e._events.size())
			setQuadPolygon(e._events[12].polygon, 245.0f, 60.0f, 325.0f, 145.0f);
		if (13 < e._events.size())
			setQuadPolygon(e._events[13].polygon, -105.0f, 190.0f, -35.0f, 255.0f);
		if (7 < e._events.size())
			setQuadPolygon(e._events[7].polygon, -10.0f, -310.0f, 55.0f, -235.0f);
	} else if (_room == 15) {
		if (1 < e._events.size())
			setQuadPolygon(e._events[1].polygon, -655.0f, -90.0f, -565.0f, -10.0f);
	} else if (_room == 19) {
		if (11 < e._events.size())
			setQuadPolygon(e._events[11].polygon, -485.0f, -240.0f, -395.0f, -150.0f);
	}

	for (uint i = 0; i < ARRAYSIZE(table); ++i) {
		const Spec &s = table[i];
		if (s.room != _room || s.event >= e._events.size())
			continue;
		if (pickupAlreadyBound(e._pickups, s.event, s.bit))
			continue;
		if (!originalPickupAllowed(s.mask, p.supplyDifficulty, p.character))
			continue;
		RoomPickup pk;
		pk.item = s.item;
		pk.quantity = s.qty;
		pk.collectedBit = s.bit;
		pk.event = s.event;
		pk.sourceMask = s.mask;
		pk.sourceFlags = 0x18;
		pk.hasModel = s.hasModel;
		pk.gateBank = s.gateBank;
		pk.gateBit = s.gateBit;
		pk.position = eventCentroidPosition(e._events[s.event], s.extraY);
		const bool gatedOk = (s.gateBank == ~0U) || p.campaign.get(s.gateBank, s.gateBit);
		RoomEvent &ev = e._events[s.event];
		if (ev.floor > 0 && ev.floor <= 3) {
			const int topBand = ev.floor + int(MAX<uint>(1, ev.height));
			ev.floor = 0;
			ev.height = uint(topBand);
		}
		ev.areaType = (ev.polygon.size() == 4) ? 0x51U : 17U;
		ev.enabled = gatedOk && !p.campaign.get(3, s.bit);
		e._pickups.push_back(pk);
	}

	// r513 Master Key (55, AEV 12, 3/405, uses = 2, enabled after Tyrant 1 (2, 657) when Wesker didn't escape!)
	if (_room == 19 && 12 < e._events.size() && !pickupAlreadyBound(e._pickups, 12, 405)) {
		const bool weskerEscaped = (p.character == 1) && (p.campaign.get(1, 217) || (!p.campaign.get(2, 657) && p.campaign.get(0, 37)));
		if (!weskerEscaped) {
			RoomPickup mk;
			mk.item = 55;
			mk.quantity = 2; // trackedKey(55): uses = 2
			mk.collectedBit = 405;
			mk.event = 12;
			mk.sourceMask = 0x37;
			mk.sourceFlags = 0x18;
			mk.gateBank = 2;
			mk.gateBit = 657;
			mk.position = eventCentroidPosition(e._events[12], 8.0f);
			RoomEvent &ev12 = e._events[12];
			if (ev12.floor > 0 && ev12.floor <= 3) {
				const int topBand = ev12.floor + int(MAX<uint>(1, ev12.height));
				ev12.floor = 0;
				ev12.height = uint(topBand);
			}
			ev12.areaType = (ev12.polygon.size() == 4) ? 0x51U : 17U;
			ev12.enabled = p.campaign.get(2, 657) && !p.campaign.get(3, 405);
			e._pickups.push_back(mk);
		} else {
			e._events[12].enabled = false;
		}
	}
}

bool LaboratoryOwner::load(const ProgressState &p) {
	ProbeEngine &e = _e;
	if (e._customRoom || e._stage != 5)
		return false;

	_room = e._room;
	if (_room != 21 && _room != 13)
		_lastNonElevatorRoom = _room;
	_failed = false;
	_enemies.clear();
	_barryCompanion = CompanionNpc();
	_prisonPartner = CompanionNpc();
	_pendingDialog = kDialogNone;
	_pcOpen = false;
	_pcPhase = 0;
	_pcInput.clear();
	_pcBanner.clear();
	_keypadOpen = false;
	_slideViewerOpen = false;
	_xrayOverlayOpen = false;
	_xraySelectedSlot = -1;
	_xrayPendingSwapTarget = -1;
	_elevatorTransitTimer = 0.0f;

	bindMissingPickups(p);
	if (!e.loadPickupModels(e._pickups))
		return false;

	const EnemySpawns &ems = e._enemySpawns;

	// Room-specific doors, puzzle props, events & enemies
	if (_room == 0) {
		// r500: ADR[2] -> r305 disabled once self-destruct (1, 215) is active;
		// swaps ADR[0] (Master Key 55) / ADR[3] (KeyCode 19 Elec Lock) when (1, 218) or (0, 192) is set.
		const bool selfDestruct = p.campaign.get(1, 215);
		const bool elecReleased = p.campaign.get(1, 218) || p.campaign.get(0, 192);
		if (e._doors.size() >= 4) {
			e._doors[2].enabled = !selfDestruct;
			e._doors[0].enabled = !elecReleased;
			e._doors[3].enabled = elecReleased;
			if (elecReleased)
				e._doors[3].floor = 0;
		}
		if (e._events.size() >= 2)
			e._events[1].enabled = selfDestruct;
	} else if (_room == 3) {
		// r503: ADR[2] -> r504 enabled ONLY when (1, 88) is set
		const bool b2Unlocked = p.campaign.get(1, 88);
		if (e._doors.size() >= 3)
			e._doors[2].enabled = b2Unlocked;
		if (e._events.size() >= 3)
			e._events[2].enabled = !b2Unlocked;

		// Spawn Lab Zombies (em16, HP = 900, Pattern 0: spawns 0..2)
		for (uint i = 0; i < 3 && i < ems.spawns.size(); ++i) {
			const uint pid = 620U + uint(MAX(0, ems.spawns[i].number));
			if (p.campaign.get(2, pid))
				continue;
			if (!spawnLabEnemy(kLabZombieCoat, pid, 900, ems.spawns[i].position, ems.spawns[i].angles.y()))
				return false;
		}
	} else if (_room == 4) {
		// r504: Projector, Slide Filter (109 -> (1, 213)), 8462 Keypad (AEV 1 -> (1, 214) -> ido072 + Lab Key 54)
		const bool hasFilter = p.campaign.get(1, 213);
		const bool keypadSolved = p.campaign.get(1, 214);
		if (e._events.size() >= 17) {
			e._events[4].enabled = hasFilter;
			e._events[1].enabled = !keypadSolved;
			e._events[5].enabled = keypadSolved && !p.campaign.get(3, 400);
		}
		_r504PanelOffset = keypadSolved ? 65.0f : 0.0f;
		if (!_r504PanelLoaded) {
			if (loadSceneActorModel(e._file, e._archive, "model\\ido\\ido072\\ido072", _r504PanelModel, e._status) &&
			    posePlayerWithNormals(_r504PanelModel.mesh, _r504PanelModel.bones, nullptr, 0, _r504PanelPose, _r504PanelNormals, e._status)) {
				_r504PanelLoaded = true;
			}
		}
	} else if (_room == 5) {
		// r505: Lab Zombies before power; Chimeras after power (1, 270)/(1, 271);
		// Rebecca self-destruct trigger on return to B3 after Tyrant 1 (2, 657)!
		if (p.character == 0 && p.campaign.get(0, 34) && p.campaign.get(2, 657) && !p.campaign.get(1, 215)) {
			e._progress.campaign.set(1, 215);
			e._progress.campaign.set(1, 273);
			e.showMessage("EMERGENCY ALERT: The self-destruct system has been activated by Rebecca!<PAGE>All personnel must evacuate immediately. Deactivating and releasing all locks.", false);
		}
		const bool powered = p.campaign.get(1, 270) || p.campaign.get(1, 271);
		if (!powered) {
			for (uint i = 0; i < 2 && i < ems.spawns.size(); ++i) {
				const uint pid = 624U + uint(MAX(0, ems.spawns[i].number));
				if (p.campaign.get(2, pid))
					continue;
				if (!spawnLabEnemy(kLabZombieCoat, pid, 900, ems.spawns[i].position, ems.spawns[i].angles.y()))
					return false;
			}
		} else {
			for (uint i = 8; i < 10 && i < ems.spawns.size(); ++i) {
				const uint pid = 624U + uint(MAX(0, ems.spawns[i].number));
				if (p.campaign.get(2, pid))
					continue;
				if (!spawnLabEnemy(kLabChimera, pid, 1100, ems.spawns[i].position, ems.spawns[i].angles.y()))
					return false;
			}
		}
	} else if (_room == 7) {
		// r507: Chimeras (HP = 1100) + MO Disk Pass Code 01 terminal
		const uint indices[] = {0, 7};
		for (uint k = 0; k < ARRAYSIZE(indices); ++k) {
			const uint idx = indices[k];
			if (idx >= ems.spawns.size())
				continue;
			const uint pid = 630U + k;
			if (p.campaign.get(2, pid))
				continue;
			const bool ceiling = (k == 1);
			Math::Vector3d spPos = ems.spawns[idx].position;
			if (ceiling)
				spPos.y() = 285.0f;
			if (!spawnLabEnemy(kLabChimera, pid, 1100, spPos, ems.spawns[idx].angles.y(), ceiling))
				return false;
		}
	} else if (_room == 8) {
		// r508: ADR[3] -> r509 gated by (1, 89); ADR[1] -> r50b gated by all 3 levers (4, 78)
		const bool b3Unlocked = p.campaign.get(1, 89);
		const bool allLevers = p.campaign.get(4, 78) ||
			(p.campaign.get(1, 259) && p.campaign.get(1, 261) && p.campaign.get(1, 263));
		if (allLevers)
			e._progress.campaign.set(4, 78);
		if (e._doors.size() >= 4) {
			e._doors[3].enabled = b3Unlocked;
			e._doors[1].enabled = allLevers;
		}
		if (e._events.size() >= 4) {
			e._events[2].enabled = !allLevers;
			e._events[3].enabled = !b3Unlocked;
		}
	} else if (_room == 9) {
		// r509: X-Ray viewer state
		syncXraySlotsFromFlags(p.campaign);
	} else if (_room == 10) {
		// r50a: Disable debug ADR[0] -> r106, spawn Naked/Lab Zombies
		if (e._doors.size() >= 2)
			e._doors[0].enabled = false;
		if (!ems.spawns.empty() && !p.campaign.get(2, 634)) {
			if (!spawnLabEnemy(kLabZombieNaked, 634, 900, ems.spawns[0].position, ems.spawns[0].angles.y()))
				return false;
		}
		if (ems.spawns.size() >= 2 && p.supplyDifficulty >= kSupplyNormal && !p.campaign.get(2, 635)) {
			if (!spawnLabEnemy(kLabZombieCoat, 635, 900, ems.spawns[1].position, ems.spawns[1].angles.y()))
				return false;
		}
	} else if (_room == 11) {
		// r50b: Prison corridor -> r512 unlocked by Master Key 55 (ADR[1]) or Electronic Lock (ADR[2])
		const bool elecReleased = p.campaign.get(1, 218) || p.campaign.get(0, 192);
		if (e._doors.size() >= 3) {
			e._doors[1].enabled = !elecReleased;
			e._doors[2].enabled = elecReleased;
		}
		if (!e._events.empty())
			e._events[0].enabled = false;
	} else if (_room == 12) {
		// r50c: Elevator switch AEV 0 -> ADR[2] -> r515; Naked Zombies (em17); Rebecca self-destruct trigger
		if (p.character == 0 && p.campaign.get(0, 34) && p.campaign.get(2, 657) && !p.campaign.get(1, 215)) {
			e._progress.campaign.set(1, 215);
			e._progress.campaign.set(1, 273);
			e.showMessage("Rebecca: Chris! I found a file on the Tyrant Virus — I've activated the self-destruct system! Meet me at the heliport!", false);
		}
		const bool elevReady = p.campaign.get(1, 323) || p.campaign.get(4, 79);
		if (e._doors.size() >= 3)
			e._doors[2].enabled = elevReady;
		for (uint i = 0; i < 2 && i < ems.spawns.size(); ++i) {
			const uint pid = 636U + i;
			if (p.campaign.get(2, pid))
				continue;
			if (!spawnLabEnemy(kLabZombieNaked, pid, 900, ems.spawns[i].position, ems.spawns[i].angles.y()))
				return false;
		}
	} else if (_room == 15) {
		// r50f: Chimeras (including ceiling drop Spawn[1] at y=316!) + Fuel Supplying Device AEV 0
		static const Math::Vector3d r50fSpawns[3] = {
			Math::Vector3d(-468.9f, 0.0f, -121.8f),
			Math::Vector3d(350.0f, 316.0f, 120.0f),
			Math::Vector3d(-520.0f, 0.0f, -260.0f)
		};
		for (uint i = 0; i < 3 && i < ems.spawns.size(); ++i) {
			const uint pid = 640U + i;
			if (p.campaign.get(2, pid))
				continue;
			const bool ceiling = r50fSpawns[i].y() > 150.0f;
			if (!spawnLabEnemy(kLabChimera, pid, 1100, r50fSpawns[i], ems.spawns[i].angles.y(), ceiling))
				return false;
		}
	} else if (_room == 16) {
		// r510: Chimeras (corridor ceiling vents + floor) + MO Disk Pass Code 03
		static const Math::Vector3d r510Spawns[3] = {
			Math::Vector3d(340.0f, 295.0f, 260.0f),
			Math::Vector3d(-316.0f, 282.0f, 580.0f),
			Math::Vector3d(-117.5f, 0.0f, 520.0f)
		};
		for (uint i = 0; i < 3 && i < ems.spawns.size(); ++i) {
			const uint pid = 644U + i;
			if (p.campaign.get(2, pid))
				continue;
			const bool ceiling = r510Spawns[i].y() > 150.0f;
			if (!spawnLabEnemy(kLabChimera, pid, 1100, r510Spawns[i], ems.spawns[i].angles.y(), ceiling))
				return false;
		}
	} else if (_room == 17) {
		// r511: Power Room Chimeras + Main Elevator Power AEV 2 + Self-Destruct Console AEV 3..5
		if (p.character == 0 && p.campaign.get(0, 34) && p.campaign.get(2, 657) && !p.campaign.get(1, 215)) {
			e._progress.campaign.set(1, 215);
			e._progress.campaign.set(1, 273);
			e.showMessage("Rebecca is arming the self-destruct mechanism!<PAGE>The self-destruct sequence has been initiated!", false);
		}
		if (e._events.size() >= 6) {
			e._events[3].enabled = true;
			e._events[5].enabled = true;
		}
		static const Math::Vector3d r511Spawns[3] = {
			Math::Vector3d(-243.0f, 292.0f, -180.0f),
			Math::Vector3d(350.0f, 400.0f, 28.0f),
			Math::Vector3d(-280.0f, 0.0f, -85.1f)
		};
		for (uint i = 0; i < 3 && i < ems.spawns.size(); ++i) {
			const uint pid = 650U + i;
			if (p.campaign.get(2, pid))
				continue;
			const bool ceiling = r511Spawns[i].y() > 150.0f;
			if (!spawnLabEnemy(kLabChimera, pid, 1100, r511Spawns[i], ems.spawns[i].angles.y(), ceiling))
				return false;
		}
	} else if (_room == 18) {
		// r512: Prison Cell — entering rescues Jill/Chris, setting (1, 332)!
		const bool alreadyRescued = p.campaign.get(1, 332);
		e._progress.campaign.set(1, 332);
		const uint partnerModel = (p.character == 0) ? 1U : 0U;
		if (loadCompanionNpcAsset(partnerModel, _prisonPartner, e._status)) {
			_prisonPartner.active = true;
			_prisonPartner.npcId = partnerModel;
			_prisonPartner.health = 1000;
			_prisonPartner.maxHealth = 1000;
			_prisonPartner.position = Math::Vector3d(15.0f, 0.0f, 95.0f);
			_prisonPartner.yaw = float(M_PI);
		}
		if (!alreadyRescued) {
			if (p.character == 0) {
				e.showMessage("Chris: Jill, sorry I made you wait!<PAGE>Jill: I knew you'd come. Chris, it's Wesker —<PAGE>Chris: I know. First, let's get out of here!", false);
			} else {
				e.showMessage("Jill: Chris! You're OK!<PAGE>Chris: Glad to see you are, too. Well, let's get the hell out of here!", false);
			}
		}
	} else if (_room == 19) {
		// r513: Tyrant 1 Boss (uEm0b, HP = 2200), Wesker confrontation, Barry companion, Elec Lock Panel
		const bool tyrantDead = p.campaign.get(2, 657);
		const bool lockReleased = p.campaign.get(4, 80) || p.campaign.get(1, 218) || p.campaign.get(0, 192);
		if (!e._doors.empty()) {
			// Relocate static off-map ADR[0] onto the actual southwest r513 <-> r514 exit doorway
			setQuadPolygon(e._doors[0].polygon, -535.0f, -575.0f, -425.0f, -505.0f);
			e._doors[0].floor = 0;
			e._doors[0].height = 0;
			e._doors[0].enabled = tyrantDead && lockReleased;
		}

		if (!_r513FileLoaded) {
			Common::File ff;
			ArcIndex farc;
			if (ff.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/model/item/f18.arc"))) &&
			    farc.load(ff, e._status) &&
			    loadSceneActorModel(ff, farc, "model\\item\\f18\\f18", _r513FileModel, e._status) &&
			    posePlayerWithNormals(_r513FileModel.mesh, _r513FileModel.bones, nullptr, 0, _r513FilePose, _r513FileNormals, e._status)) {
				_r513FileLoaded = true;
			}
		}

		if (!tyrantDead) {
			const Math::Vector3d bossPos = !ems.spawns.empty() ? ems.spawns[0].position : Math::Vector3d(31.14f, 2.0f, 566.16f);
			const float bossYaw = !ems.spawns.empty() ? ems.spawns[0].angles.y() : -2.14675f;
			if (!spawnLabEnemy(kLabTyrant1, 657, 2200, bossPos, bossYaw))
				return false;

			if (p.character == 0) {
				if (p.campaign.get(0, 34)) {
					e.showMessage("Wesker: So you've come, Chris. I've always been with Umbrella!<PAGE>Wesker fires at Rebecca — her bulletproof vest stops the round — and releases the ultimate life-form: TYRANT!<PAGE>Tyrant turns on Wesker and impales him! Defeat Tyrant!", false);
				} else {
					e.showMessage("Wesker: So you've come, Chris. Behold the ultimate life-form — TYRANT!<PAGE>Tyrant breaks free from its capsule and impales Wesker! Defeat Tyrant!", false);
				}
			} else if (p.campaign.get(0, 37)) {
				// Jill + Barry: Wesker flees (record (1, 217)), Barry fights alongside Jill with HP = 600!
				e._progress.campaign.set(1, 217);
				if (loadCompanionNpcAsset(2, _barryCompanion, e._status)) {
					_barryCompanion.active = true;
					_barryCompanion.npcId = 2;
					_barryCompanion.health = 600;
					_barryCompanion.maxHealth = 600;
					_barryCompanion.position = Math::Vector3d(-380.0f, 2.0f, -360.0f);
					_barryCompanion.yaw = 0.1f;
					_barryCompanion.shotCooldown = 45.0f;
				}
				e.showMessage("Barry: Forgive me, Jill... I couldn't turn my back on my friends!<PAGE>Wesker unleashes TYRANT and flees the lab! Protect Barry and defeat Tyrant!", false);
			} else {
				// Jill solo: Wesker impaled -> drops Master Key 55!
				e._progress.campaign.set(1, 217, false);
				e.showMessage("Wesker: Behold the ultimate life-form — TYRANT!<PAGE>Tyrant shatters the glass and impales Wesker! Defeat Tyrant!", false);
			}
		}
	} else if (_room == 20) {
		// r514: Entering after Tyrant 1 (2, 657) triggers self-destruct (1, 215) for Jill+Barry or Chris+Rebecca!
		if (p.campaign.get(2, 657) && !p.campaign.get(1, 215)) {
			if (p.character == 1 && p.campaign.get(0, 37)) {
				e._progress.campaign.set(1, 215);
				e._progress.campaign.set(1, 217);
				e.showMessage("The self-destruct system has been activated.<PAGE>All personnel must evacuate immediately. Deactivating and releasing all locks.<PAGE>Barry: Wesker must have set it off. Let's hurry!", false);
			} else if (p.character == 0 && p.campaign.get(0, 34)) {
				e._progress.campaign.set(1, 215);
				e._progress.campaign.set(1, 273);
				e.showMessage("The self-destruct system has been activated.<PAGE>All personnel must evacuate immediately. Deactivating and releasing all locks.", false);
			}
		}
	} else if (_room == 21) {
		// r515: Smooth transit between r50c (ADR[0], arrival x=-8.58 from r514) and r514 (ADR[1], arrival x=-13.35 from r50c)
		_elevatorTargetDoor = (e._playerPosition.x() > -11.0f) ? 0U : 1U;
		if (e._doors.size() >= 2) {
			e._doors[0].enabled = (_elevatorTargetDoor == 0);
			e._doors[1].enabled = (_elevatorTargetDoor == 1);
		}
		_elevatorTransitTimer = 24.0f;
	}

	return true;
}

bool LaboratoryOwner::checkVolatileCapsule(bool tookDamage, bool isRunning) {
	if (!_e._progress.health)
		return false;
	if (!_e._progress.inventory.count(31) && !_e._progress.inventory.count(98))
		return false;
	if (tookDamage || (isRunning && (_e._campaignRandom.next() & 0xFU) < 4U)) {
		_e._progress.health = 0;
		if (_e._sound)
			_e._sound->firearmCue(6, 0);
		_e._notice = "The volatile fuel capsule exploded!";
		return true;
	}
	return false;
}

void LaboratoryOwner::onTyrant1Defeated() {
	ProbeEngine &e = _e;
	e._progress.campaign.set(2, 657);
	e._progress.campaign.set(1, 216);
	const bool weskerEscaped = (e._progress.character == 1) && e._progress.campaign.get(1, 217);
	if (!weskerEscaped && 12 < e._events.size() && !e._progress.campaign.get(3, 405)) {
		if (!pickupAlreadyBound(e._pickups, 12, 405)) {
			RoomPickup mk;
			mk.item = 55;
			mk.quantity = 2;
			mk.collectedBit = 405;
			mk.event = 12;
			mk.sourceMask = 0x37;
			mk.sourceFlags = 0x18;
			mk.gateBank = 2;
			mk.gateBit = 657;
			mk.position = eventCentroidPosition(e._events[12], 8.0f);
			RoomEvent &ev12 = e._events[12];
			if (ev12.floor > 0 && ev12.floor <= 3) {
				const int topBand = ev12.floor + int(MAX<uint>(1, ev12.height));
				ev12.floor = 0;
				ev12.height = uint(topBand);
			}
			ev12.areaType = (ev12.polygon.size() == 4) ? 0x51U : 17U;
			e._pickups.push_back(mk);
			e.loadPickupModels(e._pickups);
		}
		e._events[12].areaType = (e._events[12].polygon.size() == 4) ? 0x51U : 17U;
		e._events[12].floor = 0;
		e._events[12].enabled = true;
		e._staticRaster.clear();
	}
	e._notice = "Tyrant collapsed! Release the emergency electronic lock on the terminal.";
}

void LaboratoryOwner::updateLabEnemy(LabEnemy &enemy, float units) {
	ProbeEngine &e = _e;
	const EnemyModel *m = modelFor(enemy.kind);
	if (!m || !enemy.active)
		return;

	if (enemy.dying) {
		const uint clip = enemy.motion < m->motions.size() ? enemy.motion : 0;
		const uint maxF = (clip < m->motions.size() && m->motions[clip].frames) ? m->motions[clip].frames : 40;
		enemy.frame += units;
		if (enemy.frame >= float(maxF - 1)) {
			enemy.frame = float(maxF - 1);
			enemy.active = false;
			enemy.phase = 4;
		}
		poseLabEnemy(enemy);
		return;
	}

	if (enemy.attackCooldown > 0.0f)
		enemy.attackCooldown = MAX(0.0f, enemy.attackCooldown - units);

	// Choose target: in r513, Tyrant 1 can target Barry if Barry is alive and closer than Jill
	Math::Vector3d targetPos = e._playerPosition;
	bool targetingBarry = false;
	if (enemy.kind == kLabTyrant1 && _barryCompanion.active && _barryCompanion.health > 0) {
		const float dPlayerSq = (e._playerPosition - enemy.position).getSquareMagnitude();
		const float dBarrySq = (_barryCompanion.position - enemy.position).getSquareMagnitude();
		if (dBarrySq < dPlayerSq) {
			targetPos = _barryCompanion.position;
			targetingBarry = true;
		}
	}

	const float dx = targetPos.x() - enemy.position.x();
	const float dz = targetPos.z() - enemy.position.z();
	const float distXZ = sqrtf(dx * dx + dz * dz);
	const float desiredYaw = atan2f(dx, dz);

	// Chimera ceiling ambush drop attack!
	if (enemy.kind == kLabChimera && enemy.onCeiling) {
		enemy.frame = fmodf(enemy.frame + units, 179.0f);
		if (!enemy.dropping && distXZ <= 250.0f) {
			enemy.dropping = true;
			enemy.dealtAttackHit = false;
			enemy.motion = 21;
			enemy.frame = 0.0f;
			enemy.yaw = desiredYaw;
		}
		if (enemy.dropping) {
			float floorY = 0.0f;
			if (!floorHeight(e._collisionMesh, enemy.position.x(), enemy.position.z(), 0.0f, 80.0f, 120.0f, floorY))
				floorY = 0.0f;
			enemy.position.y() = MAX(floorY, enemy.position.y() - units * 16.0f);
			if (enemy.position.y() <= floorY + 2.0f) {
				enemy.position.y() = floorY;
				enemy.onCeiling = false;
				enemy.dropping = false;
				enemy.motion = 3;
				enemy.frame = 0.0f;
				enemy.attackCooldown = 28.0f;
				if (!enemy.dealtAttackHit && distXZ <= 115.0f && e._playerDamage.invulnerability <= 0.0f && e._progress.health > 0) {
					const uint dmg = 170U;
					e._progress.health = (e._progress.health > dmg) ? (e._progress.health - dmg) : 0U;
					e._playerDamage.invulnerability = 35.0f;
					if (e._sound)
						e._sound->playerCombatCue(playerPainCue(e._campaignRandom));
					checkVolatileCapsule(true, false);
					enemy.dealtAttackHit = true;
				}
			}
		}
		poseLabEnemy(enemy);
		return;
	}

	// Hit recoil stagger
	if (enemy.phase == 3) {
		enemy.timer -= units;
		enemy.frame += units;
		if (enemy.timer <= 0.0f) {
			enemy.phase = 0;
			enemy.motion = (enemy.kind == kLabZombieCoat || enemy.kind == kLabZombieNaked) ? 5U : (enemy.kind == kLabChimera ? 3U : 1U);
			enemy.frame = 0.0f;
		}
		poseLabEnemy(enemy);
		return;
	}

	// Active melee attack phase (1: bite / claw slash, 2: Tyrant rushing impale)
	if (enemy.phase == 1 || enemy.phase == 2) {
		const uint clip = enemy.motion < m->motions.size() ? enemy.motion : 0;
		const uint maxF = (clip < m->motions.size() && m->motions[clip].frames) ? m->motions[clip].frames : 45;
		enemy.frame += units * (enemy.kind == kLabChimera ? 1.25f : 1.0f);
		if (enemy.phase == 2 && enemy.kind == kLabTyrant1 && enemy.frame < 32.0f) {
			moveInRoom(e._collisionMesh, enemy.position, enemy.rushDir * (units * 7.5f), 28.0f);
		}
		const float hitWindowStart = (enemy.kind == kLabChimera) ? 9.0f : (enemy.phase == 2 ? 18.0f : 15.0f);
		const float hitReach = (enemy.kind == kLabTyrant1) ? (enemy.phase == 2 ? 145.0f : 130.0f) : (enemy.kind == kLabChimera ? 110.0f : 88.0f);
		if (!enemy.dealtAttackHit && enemy.frame >= hitWindowStart) {
			const float curDx = targetPos.x() - enemy.position.x();
			const float curDz = targetPos.z() - enemy.position.z();
			const float curDist = sqrtf(curDx * curDx + curDz * curDz);
			if (curDist <= hitReach) {
				const uint dmg = (enemy.kind == kLabTyrant1) ? (enemy.phase == 2 ? 320U : 220U) :
					(enemy.kind == kLabChimera ? 170U : 160U);
				if (targetingBarry) {
					if (_barryCompanion.health <= dmg) {
						_barryCompanion.health = 0;
						_barryCompanion.active = false;
						e._progress.campaign.set(0, 37, false);
						e._notice = "Barry was struck down by Tyrant!";
					} else {
						_barryCompanion.health -= dmg;
					}
					enemy.dealtAttackHit = true;
				} else if (e._playerDamage.invulnerability <= 0.0f && e._progress.health > 0) {
					e._progress.health = (e._progress.health > dmg) ? (e._progress.health - dmg) : 0U;
					e._playerDamage.invulnerability = 38.0f;
					if (e._sound)
						e._sound->playerCombatCue(playerPainCue(e._campaignRandom));
					checkVolatileCapsule(true, false);
					enemy.dealtAttackHit = true;
				}
			}
		}
		if (enemy.frame >= float(maxF - 1)) {
			enemy.phase = 0;
			enemy.motion = (enemy.kind == kLabZombieCoat || enemy.kind == kLabZombieNaked) ? 5U : (enemy.kind == kLabChimera ? 3U : 1U);
			enemy.frame = 0.0f;
			enemy.attackCooldown = (enemy.kind == kLabChimera) ? 24.0f : 34.0f;
		}
		poseLabEnemy(enemy);
		return;
	}

	// Phase 0: Turn and pursue target
	const float turnLimit = units * (enemy.kind == kLabChimera ? 0.11f : (enemy.kind == kLabTyrant1 ? 0.08f : 0.055f));
	const float diff = wrapAngle(desiredYaw - enemy.yaw);
	enemy.yaw = wrapAngle(enemy.yaw + CLIP(diff, -turnLimit, turnLimit));

	if (enemy.attackCooldown <= 0.0f && fabsf(diff) < 0.85f) {
		if (enemy.kind == kLabTyrant1 && distXZ > 135.0f && distXZ <= 310.0f) {
			enemy.phase = 2; // Rushing impale (320 HP)
			enemy.motion = 10;
			enemy.frame = 0.0f;
			enemy.dealtAttackHit = false;
			enemy.rushDir = Math::Vector3d(sinf(enemy.yaw), 0.0f, cosf(enemy.yaw));
			poseLabEnemy(enemy);
			return;
		}
		const float engageDist = (enemy.kind == kLabTyrant1) ? 120.0f : (enemy.kind == kLabChimera ? 98.0f : 78.0f);
		if (distXZ <= engageDist) {
			enemy.phase = 1; // Bite / Fast claw slash
			enemy.motion = (enemy.kind == kLabZombieCoat || enemy.kind == kLabZombieNaked) ? 16U : (enemy.kind == kLabChimera ? 9U : 4U);
			enemy.frame = 0.0f;
			enemy.dealtAttackHit = false;
			poseLabEnemy(enemy);
			return;
		}
	}

	const float moveSpeed = (enemy.kind == kLabChimera) ? 4.4f : (enemy.kind == kLabTyrant1 ? 3.2f : 1.55f);
	if (distXZ > 52.0f) {
		const Math::Vector3d step(sinf(enemy.yaw) * moveSpeed * units, 0.0f, cosf(enemy.yaw) * moveSpeed * units);
		moveInRoom(e._collisionMesh, enemy.position, step, 24.0f);
	}
	const uint walkClip = (enemy.kind == kLabZombieCoat || enemy.kind == kLabZombieNaked) ? 5U : (enemy.kind == kLabChimera ? 3U : 1U);
	enemy.motion = walkClip;
	const uint walkFrames = (walkClip < m->motions.size() && m->motions[walkClip].frames) ? m->motions[walkClip].frames : 60;
	enemy.frame = fmodf(enemy.frame + units, float(MAX(1U, walkFrames - 1)));
	poseLabEnemy(enemy);
}

bool LaboratoryOwner::update(uint32 elapsed) {
	ProbeEngine &e = _e;
	if (!eligible(elapsed))
		return false;

	const float units = MIN<uint32>(elapsed, 100) * 0.03f;

	// Running while carrying volatile fuel capsule (31 / 98) risks instant detonation!
	if (e._dialogPages.empty() && !busy() && e._running && (e._keys[0] || e._keys[1])) {
		if (checkVolatileCapsule(false, true))
			return true;
	}

	// Animate r504 sliding panel ido072 when 8462 keypad is solved
	if (_room == 4 && e._progress.campaign.get(1, 214) && _r504PanelOffset < 65.0f) {
		_r504PanelOffset = MIN(65.0f, _r504PanelOffset + units * 3.5f);
	}

	// r515 Main Lab Elevator automatic floor transit between r50c and r514
	if (_room == 21 && e._dialogPages.empty() && !busy() && _elevatorTransitTimer > 0.0f) {
		_elevatorTransitTimer -= units;
		if (_elevatorTransitTimer <= 0.0f && _elevatorTargetDoor < e._doors.size()) {
			const RoomDoor dest = e._doors[_elevatorTargetDoor];
			ProgressState dep = e._progress;
			e.loadRoom(dest.stage, dest.room, &dest.destination, dest.cut, dest.yaw, &dep, false, (5U << 8) | 21U);
			return true;
		}
	}

	if (!e._dialogPages.empty() || busy())
		return false;

	bool anyUpdated = false;
	for (uint i = 0; i < _enemies.size(); ++i) {
		if (!_enemies[i].active)
			continue;
		updateLabEnemy(_enemies[i], units);
		anyUpdated = true;
	}

	// Barry AI support fire against Tyrant 1 in r513
	if (_room == 19 && _barryCompanion.active && _barryCompanion.health > 0 && tyrantAlive()) {
		for (uint i = 0; i < _enemies.size(); ++i) {
			if (!_enemies[i].active || _enemies[i].dying || _enemies[i].kind != kLabTyrant1)
				continue;
			_barryCompanion.yaw = atan2f(_enemies[i].position.x() - _barryCompanion.position.x(),
				_enemies[i].position.z() - _barryCompanion.position.z());
			_barryCompanion.shotCooldown -= units;
			if (_barryCompanion.shotCooldown <= 0.0f) {
				_barryCompanion.shotCooldown = 65.0f;
				if (e._sound)
					e._sound->firearmCue(11, 0);
				// Barry deals chipping support damage down to 200 HP so Jill lands the finisher (or Barry assists)
				if (_enemies[i].health > 240)
					_enemies[i].health -= 120;
			}
			break;
		}
		anyUpdated = true;
	}

	return anyUpdated;
}

bool LaboratoryOwner::interact() {
	ProbeEngine &e = _e;
	if (e._customRoom || e._stage != 5 || busy() || !e._dialogPages.empty())
		return false;

	const Math::Vector3d &pos = e._playerPosition;
	const float yaw = e._playerYaw;

	// Active bag pickups (1..132) take priority over overlapping room examination/file/map regions.
	const int curEv = e.currentInteraction();
	if (curEv >= 0) {
		for (uint pIdx = 0; pIdx < e._pickups.size(); ++pIdx) {
			const RoomPickup &pk = e._pickups[pIdx];
			if (pk.event == uint(curEv) && pk.item <= Inventory::kMaxItem && pickupAvailable(pk, e._progress))
				return false;
		}
	}

	// World Files 215..219 and Lab Map 309 direct handling
	if (_room == 4 && 11 < e._events.size() && e._events[11].enabled && !e._progress.campaign.get(3, 473) &&
	    playerReachesEvent(e._events[11], pos, yaw)) {
		e._progress.campaign.set(3, 473);
		e._mapData.revealMapItem(309, e._progress.campaign);
		e._events[11].enabled = false;
		e._staticRaster.clear();
		e.showMessage("You took the Laboratory Map.", false);
		return true;
	}

	struct FileSpot { uint room, event, fileId, bit; };
	static const FileSpot files[] = {
		{  4, 10, 18, 487 }, // File 218: Security Protocols
		{  6, 11, 16, 508 }, // File 216: V-ACT Note
		{  9,  7, 15, 488 }, // File 215: Researcher's Letter
		{ 10,  0, 17, 489 }, // File 217: FAX
		{ 19, 11, 19, 498 }  // File 219: Observation Note
	};
	for (uint i = 0; i < ARRAYSIZE(files); ++i) {
		const FileSpot &fs = files[i];
		if (_room != fs.room || fs.event >= e._events.size() || e._progress.campaign.get(3, fs.bit))
			continue;
		if (!playerReachesEvent(e._events[fs.event], pos, yaw))
			continue;
		CampaignFlags nextFlags = e._progress.campaign;
		nextFlags.set(3, fs.bit);
		Common::String text;
		if (e.originalFileText(fs.fileId, nextFlags, text) && e.openFileDocument(fs.fileId, sanitizeLabMessage(text, false), 0)) {
			e._progress.campaign = nextFlags;
			e._events[fs.event].enabled = false;
			e._staticRaster.clear();
			return true;
		}
	}

	if (_room == 0) {
		if (e._progress.campaign.get(1, 215) && 1 < e._events.size() && playerReachesEvent(e._events[1], pos, yaw)) {
			const GameMessage *m = findMessageById(e._roomMessages, 1);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("There's no need to go back."), false);
		}
		return false;
	}

	if (_room == 3) {
		if (!e._progress.campaign.get(1, 88) && 2 < e._events.size() && playerReachesEvent(e._events[2], pos, yaw)) {
			const GameMessage *m = findMessageById(e._roomMessages, 0);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("It's locked electronically."), false);
		}
		return false;
	}

	if (_room == 4) {
		// AEV 4: Slide viewer once Slide Filter (109 -> (1, 213)) is placed
		if (e._progress.campaign.get(1, 213) && 4 < e._events.size() && playerReachesEvent(e._events[4], pos, yaw)) {
			_slideViewerOpen = true;
			_slidePage = 0;
			return true;
		}
		// AEV 0: Projector equipment
		if (!e._events.empty() && playerReachesEvent(e._events[0], pos, yaw)) {
			if (e._progress.inventory.count(108) && !e._progress.campaign.get(1, 212)) {
				const GameMessage *m = findMessageById(e._roomMessages, 13);
				if (e.showMessage(m ? sanitizeLabMessage(m->text, true) : Common::String("View Kenneth's film?\n<YN>"), true)) {
					_pendingDialog = kDialogR504Film;
					return true;
				}
			}
			const GameMessage *m = findMessageById(e._roomMessages, 1);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("Image editing and slide projection equipment."), false);
		}
		// AEV 1: 4-digit passcode entry terminal (8462)
		if (!e._progress.campaign.get(1, 214) && 1 < e._events.size() && playerReachesEvent(e._events[1], pos, yaw)) {
			const GameMessage *m = findMessageById(e._roomMessages, 2);
			if (e.showMessage(m ? sanitizeLabMessage(m->text, true) : Common::String("A passcode entry terminal.<PAGE>Use it?\n<YN>"), true)) {
				_pendingDialog = kDialogR504Keypad;
				return true;
			}
		}
		return false;
	}

	if (_room == 6) {
		// AEV 2: Lab PC Terminal (JOHN / ADA -> B2F [CELL -> (1, 88)] & B3F [(1, 89)])
		if (2 < e._events.size() && playerReachesEvent(e._events[2], pos, yaw)) {
			_pcOpen = true;
			_pcPhase = 1;
			_pcMenuCursor = 0;
			_pcVkbCursor = 0;
			_pcInput.clear();
			_pcBanner = "UMBRELLA BIO-RESEARCH NETWORK — ENTER LOGIN ID";
			memset(e._keys, 0, sizeof(e._keys));
			e._running = false;
			return true;
		}
		return false;
	}

	if (_room == 7) {
		// AEV 11: MO Disk Pass Code 01 terminal
		if (11 < e._events.size() && playerReachesEvent(e._events[11], pos, yaw)) {
			if (e._progress.campaign.get(1, 328)) {
				const GameMessage *m = findMessageById(e._roomMessages, 6);
				return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("Pass code 01 has already been transmitted."), false);
			}
			const GameMessage *m = findMessageById(e._roomMessages, 5);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("A security system passcode transmission device. Use an MO Disk."), false);
		}
		return false;
	}

	if (_room == 8) {
		// AEV 0: Three Pass Code Levers -> (4, 78) & ADR[1] -> r50b
		if (!e._events.empty() && playerReachesEvent(e._events[0], pos, yaw)) {
			const CampaignFlags &cf = e._progress.campaign;
			const bool hasUsable = (cf.get(1, 258) && !cf.get(1, 259)) ||
				(cf.get(1, 260) && !cf.get(1, 261)) ||
				(cf.get(1, 262) && !cf.get(1, 263));
			if (hasUsable) {
				const GameMessage *m = findMessageById(e._roomMessages, 1);
				if (e.showMessage(m ? sanitizeLabMessage(m->text, true) : Common::String("Levers for releasing the door locks. Pull it?\n<YN>"), true)) {
					_pendingDialog = kDialogR508Levers;
					return true;
				}
			}
			if (cf.get(4, 78) || (cf.get(1, 259) && cf.get(1, 261) && cf.get(1, 263))) {
				const GameMessage *m = findMessageById(e._roomMessages, 4);
				return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The locks have been released."), false);
			}
			const GameMessage *m = findMessageById(e._roomMessages, 0);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("Levers for releasing the door locks. Release the locks on the levers first."), false);
		}
		// Locked B3F electronic door to r509 before (1, 89)
		if (!e._progress.campaign.get(1, 89) && 3 < e._doors.size() && insidePolygon(e._doors[3].polygon, pos.x() + sinf(yaw) * 55.0f, pos.z() + cosf(yaw) * 55.0f)) {
			return e.showMessage("It's locked electronically.", false);
		}
		return false;
	}

	if (_room == 9) {
		// AEV 0: Red Backlight Switch -> reveals C - E - L - L when ordered [ALEX, CLARK, ED, GAIL]
		if (!e._events.empty() && playerReachesEvent(e._events[0], pos, yaw)) {
			const GameMessage *m = findMessageById(e._roomMessages, 7);
			if (e.showMessage(m ? sanitizeLabMessage(m->text, true) : Common::String("There's some kind of switch. Press it?\n<YN>"), true)) {
				_pendingDialog = kDialogR509Switch;
				return true;
			}
		}
		// AEV 1..4: X-Ray Wall Viewer Slots (select closest reachable slot along west wall)
		int bestSlot = -1;
		float bestDistSq = 1e18f;
		const Math::Vector3d fwdProbe = pos + Math::Vector3d(sinf(yaw) * 35.0f, 0.0f, cosf(yaw) * 35.0f);
		for (uint s = 0; s < 4; ++s) {
			const uint evIdx = 1 + s;
			if (evIdx >= e._events.size() || !playerReachesEvent(e._events[evIdx], pos, yaw))
				continue;
			const Math::Vector3d sc = eventCentroidPosition(e._events[evIdx], 0.0f);
			const float dx = sc.x() - fwdProbe.x(), dz = sc.z() - fwdProbe.z();
			const float d2 = dx * dx + dz * dz;
			if (d2 < bestDistSq) {
				bestDistSq = d2;
				bestSlot = int(s);
			}
		}
		if (bestSlot >= 0) {
			const uint s = uint(bestSlot);
			const uint xid = _xraySlots[s];
			if (xid == 0) {
				const GameMessage *m = findMessageById(e._roomMessages, 8);
				return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("There's a space to put up an X-ray photograph..."), false);
			}
			// If both 119 and 120 are placed, allow swapping slots!
			if (e._progress.campaign.get(1, 205) && e._progress.campaign.get(1, 206) && !e._progress.campaign.get(1, 208)) {
				if (_xraySelectedSlot < 0) {
					_xraySelectedSlot = int(s);
					return e.showMessage(Common::String::format("X-Ray Slot %u: %s.<PAGE>Select another X-ray slot to exchange positions.", s + 1, xrayTitle(xid)), false);
				} else if (_xraySelectedSlot != int(s)) {
					_xrayPendingSwapTarget = int(s);
					const GameMessage *m = findMessageById(e._roomMessages, 10);
					if (e.showMessage(m ? sanitizeLabMessage(m->text, true) : Common::String("Exchange the positions of the X-ray photo?\n<YN>"), true)) {
						_pendingDialog = kDialogR509Swap;
						return true;
					}
				} else {
					_xraySelectedSlot = -1;
				}
			}
			if (e._progress.campaign.get(1, 208) && xraysInAlphabeticalOrder()) {
				_xrayOverlayOpen = true;
				return true;
			}
			const GameMessage *m = findMessageById(e._roomMessages, xid);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String(xrayTitle(xid)), false);
		}
		// AEV 5: Message board (...JOHN......ADA...)
		if (5 < e._events.size() && playerReachesEvent(e._events[5], pos, yaw)) {
			return e.showMessage("A memo on the message board catches your attention:<PAGE>...JOHN......ADA...", false);
		}
		// AEV 17: Notepad hint
		if (17 < e._events.size() && playerReachesEvent(e._events[17], pos, yaw)) {
			const GameMessage *m = findMessageById(e._roomMessages, 0);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("To use the electronic door, place the initials in alphabetical order."), false);
		}
		return false;
	}

	if (_room == 10) {
		// AEV 6: MO Disk Pass Code 02 terminal
		if (6 < e._events.size() && playerReachesEvent(e._events[6], pos, yaw)) {
			const GameMessage *m = findMessageById(e._roomMessages, e._progress.campaign.get(1, 329) ? 8 : 7);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("A security system passcode transmission device."), false);
		}
		// AEV 11: Volatile Fuel Supply Capsule Refueling Device (111 -> 31)
		if (11 < e._events.size() && playerReachesEvent(e._events[11], pos, yaw)) {
			if (e._progress.inventory.count(111))
				return useItem(111);
			if (e._progress.campaign.get(1, 339)) {
				const GameMessage *m = findMessageById(e._roomMessages, 13);
				return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("It doesn't seem to need refueling."), false);
			}
			const GameMessage *m = findMessageById(e._roomMessages, 10);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("WARNING: Fuel may explode if shaken or jarred. It looks like a refueling device."), false);
		}
		return false;
	}

	if (_room == 12) {
		// r50c AEV 0: Main Lab Elevator Switch
		if (!e._events.empty() && playerReachesEvent(e._events[0], pos, yaw)) {
			if (!e._progress.campaign.get(1, 271)) {
				const GameMessage *m = findMessageById(e._roomMessages, 4);
				return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("It doesn't seem to be getting any power."), false);
			}
			if (e._progress.campaign.get(1, 323)) {
				const GameMessage *m = findMessageById(e._roomMessages, 3);
				return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The elevator is working."), false);
			}
			const GameMessage *m = findMessageById(e._roomMessages, 2);
			if (e.showMessage(m ? sanitizeLabMessage(m->text, true) : Common::String("Control panel for the elevator. Press the switch?\n<YN>"), true)) {
				_pendingDialog = kDialogR50cElevator;
				return true;
			}
		}
		return false;
	}

	if (_room == 15) {
		// r50f AEV 0: Fuel Supplying Device (consumes Full Capsule 31 -> sets (1, 270))
		if (!e._events.empty() && playerReachesEvent(e._events[0], pos, yaw)) {
			if (e._progress.inventory.count(31))
				return useItem(31);
			if (e._progress.campaign.get(1, 270)) {
				const GameMessage *m = findMessageById(e._roomMessages, 4);
				return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("Fuel seems to have been supplied to the power room."), false);
			}
			const uint msgId = e._progress.campaign.get(3, 114) ? 1U : 0U;
			const GameMessage *m = findMessageById(e._roomMessages, msgId);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("A refueling device for the power room. There's no fuel."), false);
		}
		return false;
	}

	if (_room == 16) {
		// r510 AEV 3: MO Disk Pass Code 03 terminal
		if (3 < e._events.size() && playerReachesEvent(e._events[3], pos, yaw)) {
			const GameMessage *m = findMessageById(e._roomMessages, e._progress.campaign.get(1, 330) ? 1 : 0);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("A security system passcode transmission device."), false);
		}
		return false;
	}

	if (_room == 17) {
		// r511 AEV 2: Main Elevator Power Terminal
		if (2 < e._events.size() && playerReachesEvent(e._events[2], pos, yaw)) {
			if (!e._progress.campaign.get(1, 270)) {
				const GameMessage *m = findMessageById(e._roomMessages, 3);
				return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The system won't initialize. It needs fuel to get started."), false);
			}
			if (!e._progress.campaign.get(1, 271)) {
				const GameMessage *m = findMessageById(e._roomMessages, 1);
				if (e.showMessage(m ? sanitizeLabMessage(m->text, true) : Common::String("There's no power to the main elevator. Start it up?\n<YN>"), true)) {
					_pendingDialog = kDialogR511Power;
					return true;
				}
			}
			const GameMessage *m = findMessageById(e._roomMessages, 2);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The main elevator is getting plenty of power."), false);
		}
		// r511 AEV 3..5: Self-Destruct Console (manual activation for solo runs after Tyrant 1 (2, 657)!)
		for (uint ev = 3; ev <= 5 && ev < e._events.size(); ++ev) {
			if (!playerReachesEvent(e._events[ev], pos, yaw))
				continue;
			if (e._progress.campaign.get(1, 215)) {
				const GameMessage *m = findMessageById(e._roomMessages, 7);
				return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The self-destruct sequence has been initiated."), false);
			}
			const bool soloRun = (e._progress.character == 0) ? !e._progress.campaign.get(0, 34) : !e._progress.campaign.get(0, 37);
			if (e._progress.campaign.get(2, 657) && soloRun) {
				if (e.showMessage("The laboratory's master self-destruct console.<PAGE>Initiate the self-destruct sequence?\n<YN>", true)) {
					_pendingDialog = kDialogR511SelfDestruct;
					return true;
				}
			}
			const GameMessage *m = findMessageById(e._roomMessages, 4);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The lab's self-destruct mechanism. It's huge..."), false);
		}
		return false;
	}

	if (_room == 19) {
		// r513 AEV 9 / 10: Emergency Electronic Lock Panel
		for (uint ev = 9; ev <= 10 && ev < e._events.size(); ++ev) {
			if (!playerReachesEvent(e._events[ev], pos, yaw))
				continue;
			if (!e._progress.campaign.get(2, 657) || tyrantAlive()) {
				const GameMessage *m = findMessageById(e._roomMessages, 5);
				return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("This is no time for that!"), false);
			}
			const bool released = e._progress.campaign.get(4, 80) || e._progress.campaign.get(1, 218) || e._progress.campaign.get(0, 192);
			if (released) {
				if (facingDoor(e._doors, pos, yaw) == 0)
					return false;
				const GameMessage *m = findMessageById(e._roomMessages, 8);
				return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The electronic lock has been deactivated."), false);
			}
			const GameMessage *m = findMessageById(e._roomMessages, 6);
			if (e.showMessage(m ? sanitizeLabMessage(m->text, true) : Common::String("A panel used to release the emergency electronic lock.<PAGE>Release the lock?\n<YN>"), true)) {
				_pendingDialog = kDialogR513ElecLock;
				return true;
			}
		}
		// Locked door check before electronic lock panel is released
		if (!e._doors.empty() && !e._doors[0].enabled &&
		    insidePolygon(e._doors[0].polygon, pos.x() + sinf(yaw) * 55.0f, pos.z() + cosf(yaw) * 55.0f)) {
			const GameMessage *m = findMessageById(e._roomMessages, 13);
			return e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The door is electronically locked."), false);
		}
		return false;
	}

	return false;
}

bool LaboratoryOwner::dialog(bool accept) {
	if (_pendingDialog == kDialogNone)
		return false;

	ProbeEngine &e = _e;
	const PendingDialog action = _pendingDialog;
	_pendingDialog = kDialogNone;
	e._dialogPages.clear();
	e._dialogPage = 0;

	if (!accept) {
		if (action == kDialogR509Swap) {
			_xraySelectedSlot = -1;
			_xrayPendingSwapTarget = -1;
		}
		return true;
	}

	switch (action) {
	case kDialogR504Film:
		e._progress.campaign.set(1, 212);
		e.showMessage("Kenneth's combat footage plays on the monitor — Cerberus pack breach, timestamped just before Bravo Team went dark.", false);
		return true;

	case kDialogR504Keypad:
		_keypadDigits[0] = _keypadDigits[1] = _keypadDigits[2] = _keypadDigits[3] = 0;
		_keypadCursor = 0;
		_keypadOpen = true;
		return true;

	case kDialogR508Levers: {
		CampaignFlags &cf = e._progress.campaign;
		if (cf.get(1, 258))
			cf.set(1, 259);
		if (cf.get(1, 260))
			cf.set(1, 261);
		if (cf.get(1, 262))
			cf.set(1, 263);
		if (cf.get(1, 259) && cf.get(1, 261) && cf.get(1, 263)) {
			cf.set(4, 78);
			if (1 < e._doors.size())
				e._doors[1].enabled = true;
			if (2 < e._events.size())
				e._events[2].enabled = false;
			const GameMessage *m = findMessageById(e._roomMessages, 4);
			e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The locks have been released."), false);
		} else {
			uint pulled = uint(cf.get(1, 259)) + uint(cf.get(1, 261)) + uint(cf.get(1, 263));
			e.showMessage(Common::String::format("Pulled %u of 3 security levers. Transmit the remaining MO Disk pass codes.", pulled), false);
		}
		return true;
	}

	case kDialogR509Switch:
		if (xraysInAlphabeticalOrder()) {
			e._progress.campaign.set(1, 207);
			e._progress.campaign.set(1, 208);
			_xrayOverlayOpen = true;
		} else {
			const GameMessage *m = findMessageById(e._roomMessages, 6);
			e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("There's no change. Place all four X-rays in alphabetical order first."), false);
		}
		return true;

	case kDialogR509Swap:
		if (_xraySelectedSlot >= 0 && _xraySelectedSlot < 4 && _xrayPendingSwapTarget >= 0 && _xrayPendingSwapTarget < 4) {
			const uint tmp = _xraySlots[_xraySelectedSlot];
			_xraySlots[_xraySelectedSlot] = _xraySlots[_xrayPendingSwapTarget];
			_xraySlots[_xrayPendingSwapTarget] = tmp;
			e._progress.campaign.set(1, 207, xraysInAlphabeticalOrder());
			_xraySelectedSlot = -1;
			_xrayPendingSwapTarget = -1;
			const GameMessage *m = findMessageById(e._roomMessages, 11);
			e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The two photographs' positions have been exchanged."), false);
		}
		return true;

	case kDialogR511Power:
		e._progress.campaign.set(1, 271);
		{
			const GameMessage *m = findMessageById(e._roomMessages, 2);
			e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The main elevator is getting plenty of power."), false);
		}
		return true;

	case kDialogR511SelfDestruct:
		e._progress.campaign.set(1, 215);
		{
			const GameMessage *m = findMessageById(e._roomMessages, 7);
			e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The self-destruct sequence has been initiated!"), false);
		}
		return true;

	case kDialogR50cElevator: {
		e._progress.campaign.set(1, 323);
		e._progress.campaign.set(4, 79);
		const bool companionAlive = (e._progress.character == 0) ? e._progress.campaign.get(0, 34) : e._progress.campaign.get(0, 37);
		if (companionAlive)
			e._progress.campaign.set(1, 334);
		if (2 < e._doors.size())
			e._doors[2].enabled = true;
		if (companionAlive) {
			if (e._progress.character == 0)
				e.showMessage("The elevator is working!<PAGE>Rebecca: Chris! I finally caught up. Let's head down together!", false);
			else
				e.showMessage("The elevator is working!<PAGE>Barry: Jill! You could have at least waited up for me. Let's go!", false);
		} else {
			const GameMessage *m = findMessageById(e._roomMessages, 5);
			e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The elevator is working."), false);
		}
		return true;
	}

	case kDialogR513ElecLock:
		if (e._progress.character == 0)
			e._progress.campaign.set(1, 218);
		else
			e._progress.campaign.set(0, 192);
		e._progress.campaign.set(4, 80);
		if (!e._doors.empty())
			e._doors[0].enabled = true;
		{
			const GameMessage *m = findMessageById(e._roomMessages, 7);
			e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("The electronic lock has been released."), false);
		}
		return true;

	default:
		break;
	}
	return true;
}

bool LaboratoryOwner::useItem(uint item) {
	ProbeEngine &e = _e;
	if (e._customRoom || e._stage != 5)
		return false;

	const Math::Vector3d &pos = e._playerPosition;
	const float yaw = e._playerYaw;

	// r504: Kenneth's Film (108) on AEV 0/7 -> (1, 212)
	if (_room == 4 && item == 108 && !e._progress.campaign.get(1, 212)) {
		if ((0 < e._events.size() && playerReachesEvent(e._events[0], pos, yaw)) ||
		    (7 < e._events.size() && playerReachesEvent(e._events[7], pos, yaw))) {
			e._inventoryOpen = false;
			e._progress.campaign.set(1, 212);
			e.showMessage("Kenneth's film plays on the viewer: Bravo Team was ambushed by Cerberus B.O.W.s.", false);
			return true;
		}
	}

	// r504: Slide Filter (109) on AEV 16 / AEV 0 -> consumes 109, sets (1, 213), enables AEV 4 showing slides + 8462
	if (_room == 4 && item == 109 && !e._progress.campaign.get(1, 213)) {
		if ((16 < e._events.size() && playerReachesEvent(e._events[16], pos, yaw)) ||
		    (0 < e._events.size() && playerReachesEvent(e._events[0], pos, yaw))) {
			if (!consumeInventoryItem(e._progress.inventory, 109))
				return false;
			e._inventoryOpen = false;
			e._progress.campaign.set(1, 213);
			if (4 < e._events.size())
				e._events[4].enabled = true;
			_slideViewerOpen = true;
			_slidePage = 0;
			return true;
		}
	}

	// r509: X-Ray CLARK DAVID (119) & GAIL HOLLAND (120) on wall viewer (AEV 8..11 / AEV 1..4)
	if (_room == 9 && (item == 119 || item == 120)) {
		bool nearViewer = false;
		int preferredSlot = -1;
		float bestSlotDistSq = 1e18f;
		const Math::Vector3d fwdProbe = pos + Math::Vector3d(sinf(yaw) * 35.0f, 0.0f, cosf(yaw) * 35.0f);
		for (uint ev = 1; ev <= 4 && ev < e._events.size(); ++ev) {
			if (playerReachesEvent(e._events[ev], pos, yaw)) {
				nearViewer = true;
				if (_xraySlots[ev - 1] == 0) {
					const Math::Vector3d sc = eventCentroidPosition(e._events[ev], 0.0f);
					const float dx = sc.x() - fwdProbe.x(), dz = sc.z() - fwdProbe.z();
					const float d2 = dx * dx + dz * dz;
					if (d2 < bestSlotDistSq) {
						bestSlotDistSq = d2;
						preferredSlot = int(ev - 1);
					}
				}
			}
		}
		for (uint ev = 8; ev <= 11 && ev < e._events.size(); ++ev) {
			if (playerReachesEvent(e._events[ev], pos, yaw))
				nearViewer = true;
		}
		if (!nearViewer)
			return false;
		if (preferredSlot < 0) {
			for (int s = 0; s < 4; ++s) {
				if (_xraySlots[s] == 0) {
					preferredSlot = s;
					break;
				}
			}
		}
		if (preferredSlot < 0 || !consumeInventoryItem(e._progress.inventory, item))
			return false;
		e._inventoryOpen = false;
		const uint xid = (item == 119) ? 2U : 4U;
		_xraySlots[preferredSlot] = xid;
		e._progress.campaign.set(1, item == 119 ? 205U : 206U);
		if (xraysInAlphabeticalOrder())
			e._progress.campaign.set(1, 207);
		e.showMessage(Common::String::format("Placed %s on the X-ray wall viewer.", xrayTitle(xid)), false);
		return true;
	}

	// 3 MO Disk Pass Code Terminals (93, 94, or 95) in r507, r50a, r510
	if (item == 93 || item == 94 || item == 95) {
		if (_room == 7 && !e._progress.campaign.get(1, 328)) {
			bool reach = false;
			const uint evs[] = {7, 8, 9, 11};
			for (uint i = 0; i < ARRAYSIZE(evs); ++i)
				if (evs[i] < e._events.size() && playerReachesEvent(e._events[evs[i]], pos, yaw))
					reach = true;
			if (reach && consumeInventoryItem(e._progress.inventory, item)) {
				e._inventoryOpen = false;
				e._progress.campaign.set(1, 328);
				e._progress.campaign.set(1, 258);
				const GameMessage *m = findMessageById(e._roomMessages, 6);
				e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("Pass Code 01 transmitted!"), false);
				return true;
			}
		}
		if (_room == 10 && !e._progress.campaign.get(1, 329)) {
			bool reach = false;
			const uint evs[] = {5, 6, 9, 10};
			for (uint i = 0; i < ARRAYSIZE(evs); ++i)
				if (evs[i] < e._events.size() && playerReachesEvent(e._events[evs[i]], pos, yaw))
					reach = true;
			if (reach && consumeInventoryItem(e._progress.inventory, item)) {
				e._inventoryOpen = false;
				e._progress.campaign.set(1, 329);
				e._progress.campaign.set(1, 260);
				const GameMessage *m = findMessageById(e._roomMessages, 8);
				e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("Pass Code 02 transmitted!"), false);
				return true;
			}
		}
		if (_room == 16 && !e._progress.campaign.get(1, 330)) {
			bool reach = false;
			for (uint ev = 0; ev <= 3 && ev < e._events.size(); ++ev)
				if (playerReachesEvent(e._events[ev], pos, yaw))
					reach = true;
			if (reach && consumeInventoryItem(e._progress.inventory, item)) {
				e._inventoryOpen = false;
				e._progress.campaign.set(1, 330);
				e._progress.campaign.set(1, 262);
				const GameMessage *m = findMessageById(e._roomMessages, 1);
				e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("Pass Code 03 transmitted!"), false);
				return true;
			}
		}
	}

	// r50a AEV 11: Empty Fuel Supply Capsule (111) -> Full Fuel Supply Capsule (31), sets (1, 339)
	if (_room == 10 && item == 111 && 11 < e._events.size() && playerReachesEvent(e._events[11], pos, yaw)) {
		for (uint i = 0; i < e._progress.inventory.capacity; ++i) {
			if (e._progress.inventory.slots[i].item == 111) {
				e.loadInventoryIcon(31);
				e._progress.inventory.slots[i].item = 31;
				e._progress.inventory.slots[i].quantity = 1;
				e._inventoryOpen = false;
				e._progress.campaign.set(1, 339);
				e.showMessage("Filled the Fuel Supply Capsule with volatile nitro fuel!<PAGE>WARNING: Do NOT run or take any damage while carrying the capsule, or it will explode!", false);
				return true;
			}
		}
	}

	// r50f AEV 0: Full Fuel Supply Capsule (31) -> consumes 31, sets (1, 270) (Fuel Supplied!)
	if (_room == 15 && item == 31 && !e._events.empty() && playerReachesEvent(e._events[0], pos, yaw)) {
		if (!consumeInventoryItem(e._progress.inventory, 31))
			return false;
		e._inventoryOpen = false;
		e._progress.campaign.set(1, 270);
		const GameMessage *m = findMessageById(e._roomMessages, 4);
		e.showMessage(m ? sanitizeLabMessage(m->text, false) : Common::String("Fuel seems to have been supplied to the power room."), false);
		return true;
	}

	return false;
}

void LaboratoryOwner::submitPcInput() {
	ProbeEngine &e = _e;
	Common::String entered = _pcInput;
	entered.toUppercase();
	entered.trim();

	if (_pcPhase == 1) {
		if (entered == "JOHN") {
			_pcPhase = 2;
			_pcInput.clear();
			_pcBanner = "LOGIN ACCEPTED — ENTER MASTER PASSWORD";
			if (e._sound)
				e._sound->confirm();
		} else {
			_pcInput.clear();
			_pcBanner = "INVALID USER ID — TRY AGAIN";
		}
	} else if (_pcPhase == 2) {
		if (entered == "ADA") {
			_pcPhase = 3;
			_pcMenuCursor = 0;
			_pcInput.clear();
			_pcBanner = "AUTHENTICATED — SELECT LABORATORY FLOOR LOCK";
			if (e._sound)
				e._sound->confirm();
		} else {
			_pcInput.clear();
			_pcBanner = "ACCESS DENIED — INVALID MASTER PASSWORD";
		}
	} else if (_pcPhase == 4) {
		if (entered == "CELL") {
			e._progress.campaign.set(1, 88);
			_pcPhase = 3;
			_pcInput.clear();
			_pcBanner = "B2F VISUAL DATA ROOM UNLOCKED";
			if (e._sound)
				e._sound->confirm();
		} else {
			_pcInput.clear();
			_pcBanner = "INCORRECT B2F PASSCODE — returning to floor menu";
			_pcPhase = 3;
		}
	}
}

bool LaboratoryOwner::handleKey(Common::KeyCode key, bool pressed, bool repeat) {
	ProbeEngine &e = _e;

	if (_xrayOverlayOpen) {
		if (!pressed || repeat)
			return true;
		if (key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER ||
		    key == Common::KEYCODE_SPACE || key == Common::KEYCODE_ESCAPE || key == Common::KEYCODE_BACKSPACE) {
			_xrayOverlayOpen = false;
			e.showMessage("The red backlight illuminates four diseased organs spelling: C - E - L - L!", false);
		}
		return true;
	}

	if (_slideViewerOpen) {
		if (!pressed || repeat)
			return true;
		if (key == Common::KEYCODE_ESCAPE || key == Common::KEYCODE_BACKSPACE) {
			_slideViewerOpen = false;
			return true;
		}
		if (key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER ||
		    key == Common::KEYCODE_SPACE || key == Common::KEYCODE_RIGHT || key == Common::KEYCODE_d) {
			if (_slidePage < 4) {
				++_slidePage;
			} else {
				_slideViewerOpen = false;
			}
			return true;
		}
		if ((key == Common::KEYCODE_LEFT || key == Common::KEYCODE_a) && _slidePage > 0) {
			--_slidePage;
		}
		return true;
	}

	if (_keypadOpen) {
		if (!pressed || repeat)
			return true;
		if (key == Common::KEYCODE_ESCAPE || key == Common::KEYCODE_BACKSPACE) {
			_keypadOpen = false;
			return true;
		}
		if (key == Common::KEYCODE_LEFT || key == Common::KEYCODE_a) {
			_keypadCursor = (_keypadCursor + 3) % 4;
		} else if (key == Common::KEYCODE_RIGHT || key == Common::KEYCODE_d) {
			_keypadCursor = (_keypadCursor + 1) % 4;
		} else if (key == Common::KEYCODE_UP || key == Common::KEYCODE_w) {
			_keypadDigits[_keypadCursor] = (_keypadDigits[_keypadCursor] + 1) % 10;
		} else if (key == Common::KEYCODE_DOWN || key == Common::KEYCODE_s) {
			_keypadDigits[_keypadCursor] = (_keypadDigits[_keypadCursor] + 9) % 10;
		} else if (key >= Common::KEYCODE_0 && key <= Common::KEYCODE_9) {
			_keypadDigits[_keypadCursor] = uint(key - Common::KEYCODE_0);
			if (_keypadCursor < 3)
				++_keypadCursor;
		} else if (key >= Common::KEYCODE_KP0 && key <= Common::KEYCODE_KP9) {
			_keypadDigits[_keypadCursor] = uint(key - Common::KEYCODE_KP0);
			if (_keypadCursor < 3)
				++_keypadCursor;
		} else if (key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER || key == Common::KEYCODE_SPACE) {
			_keypadOpen = false;
			if (_keypadDigits[0] == 8 && _keypadDigits[1] == 4 && _keypadDigits[2] == 6 && _keypadDigits[3] == 2) {
				e._progress.campaign.set(1, 214);
				if (1 < e._events.size())
					e._events[1].enabled = false;
				if (5 < e._events.size())
					e._events[5].enabled = !e._progress.campaign.get(3, 400);
				e._staticRaster.clear();
				if (e._sound)
					e._sound->confirm();
				e._notice = "Passcode 8462 accepted! The wall compartment slid open.";
			} else {
				e._notice = "Passcode rejected.";
			}
		}
		return true;
	}

	if (_pcOpen) {
		if (!pressed || repeat)
			return true;
		if (key == Common::KEYCODE_ESCAPE) {
			_pcOpen = false;
			return true;
		}
		if (_pcPhase == 3) {
			if (key == Common::KEYCODE_BACKSPACE) {
				_pcOpen = false;
				return true;
			}
			if (key == Common::KEYCODE_UP || key == Common::KEYCODE_w) {
				_pcMenuCursor = (_pcMenuCursor + 2) % 3;
			} else if (key == Common::KEYCODE_DOWN || key == Common::KEYCODE_s) {
				_pcMenuCursor = (_pcMenuCursor + 1) % 3;
			} else if (key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER || key == Common::KEYCODE_SPACE) {
				if (_pcMenuCursor == 0) {
					// B2F -> requires password "CELL"
					if (e._progress.campaign.get(1, 88)) {
						_pcBanner = "B2F VISUAL DATA ROOM IS ALREADY UNLOCKED";
					} else {
						_pcPhase = 4;
						_pcInput.clear();
						_pcBanner = "B2F SECURITY GATE — ENTER AUTHORIZATION CODE";
					}
				} else if (_pcMenuCursor == 1) {
					// B3F -> immediately sets (1, 89)
					e._progress.campaign.set(1, 89);
					_pcBanner = "B3F ELECTRONIC DOOR UNLOCKED";
					if (e._sound)
						e._sound->confirm();
				} else {
					_pcOpen = false;
				}
			}
			return true;
		}

		// Text entry phases (1: LOGIN, 2: PASSWORD, 4: B2F PASSCODE)
		if (key == Common::KEYCODE_BACKSPACE) {
			if (!_pcInput.empty())
				_pcInput.deleteLastChar();
			else if (_pcPhase == 4)
				_pcPhase = 3;
			else
				_pcOpen = false;
			return true;
		}
		if (key >= Common::KEYCODE_a && key <= Common::KEYCODE_z) {
			if (_pcInput.size() < 12)
				_pcInput += char('A' + (key - Common::KEYCODE_a));
			return true;
		}
		if (key >= Common::KEYCODE_0 && key <= Common::KEYCODE_9) {
			if (_pcInput.size() < 12)
				_pcInput += char('0' + (key - Common::KEYCODE_0));
			return true;
		}
		// Arrow selection on virtual keyboard (38 slots: A-Z, 0-9, [DEL], [OK])
		const uint vkbCount = 38;
		if (key == Common::KEYCODE_LEFT) {
			_pcVkbCursor = (_pcVkbCursor + vkbCount - 1) % vkbCount;
		} else if (key == Common::KEYCODE_RIGHT) {
			_pcVkbCursor = (_pcVkbCursor + 1) % vkbCount;
		} else if (key == Common::KEYCODE_UP) {
			_pcVkbCursor = (_pcVkbCursor + vkbCount - 10) % vkbCount;
		} else if (key == Common::KEYCODE_DOWN) {
			_pcVkbCursor = (_pcVkbCursor + 10) % vkbCount;
		} else if (key == Common::KEYCODE_SPACE) {
			if (_pcVkbCursor < 36) {
				if (_pcInput.size() < 12)
					_pcInput += kPcVkbLayout[_pcVkbCursor];
			} else if (_pcVkbCursor == 36) {
				if (!_pcInput.empty())
					_pcInput.deleteLastChar();
			} else {
				submitPcInput();
			}
		} else if (key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER) {
			if (_pcInput.empty() && _pcVkbCursor < 36) {
				_pcInput += kPcVkbLayout[_pcVkbCursor];
			} else if (_pcVkbCursor == 36 && !_pcInput.empty()) {
				_pcInput.deleteLastChar();
			} else {
				submitPcInput();
			}
		}
		return true;
	}

	return false;
}

void LaboratoryOwner::draw(Graphics::Surface &surface, const RoomProjection &projection,
		Common::Array<float> &depth, const ActorFlash &flash) {
	if (_e._customRoom || _e._stage != 5)
		return;

	RoomDiffuseLighting lighting;
	const bool hasLight = prepareRoomDiffuseLighting(_e._roomGeometry, flash.roomCut, flash.lightGroup, lighting, _e._status);

	// r504 sliding keypad panel ido072 covering hidden Lab Key compartment AEV 5
	if (_room == 4 && _r504PanelLoaded && !_r504PanelPose.empty() && hasLight) {
		drawRoomModelBanded(surface, _r504PanelModel, projection,
			Math::Vector3d(-1783.0f - _r504PanelOffset, 500.0f, 668.0f), float(M_PI), depth,
			_r504PanelPose, _r504PanelNormals, lighting, flash);
	}

	// r513 File 219 (Observation Note) 3D paper prop before collection
	if (_room == 19 && _r513FileLoaded && !_r513FilePose.empty() && !_e._progress.campaign.get(3, 498) &&
	    11 < _e._events.size() && hasLight) {
		const Math::Vector3d fpos = eventCentroidPosition(_e._events[11], 4.0f);
		drawRoomModelBanded(surface, _r513FileModel, projection, fpos, 0.4f, depth,
			_r513FilePose, _r513FileNormals, lighting, flash);
	}

	// Companion NPCs (Barry in r513, Jill/Chris in r512)
	const CompanionNpc *npcs[] = {&_barryCompanion, &_prisonPartner};
	for (uint n = 0; n < ARRAYSIZE(npcs); ++n) {
		const CompanionNpc &c = *npcs[n];
		if (!c.active || c.health == 0 || c.pose.empty())
			continue;
		if (hasLight) {
			drawRoomModelBanded(surface, c.model, projection, c.position, c.yaw, depth, c.pose, c.normals, lighting, flash);
		} else {
			drawPlayer(surface, c.model.mesh, projection, c.position, c.yaw, depth,
				_e._showTextures ? &c.model.materials : nullptr,
				_e._showTextures ? &c.model.textures : nullptr,
				&c.pose, &flash, &c.normals);
		}
	}

	// Lab Enemies (Lab/Naked Zombies, Chimeras, Tyrant 1)
	for (uint i = 0; i < _enemies.size(); ++i) {
		const LabEnemy &en = _enemies[i];
		if (!en.active || en.pose.empty())
			continue;
		const EnemyModel *em = modelFor(en.kind);
		if (!em)
			continue;
		if (hasLight) {
			SceneActorModel actorModel;
			actorModel.mesh = em->mesh;
			actorModel.materials = em->materials;
			actorModel.textures = em->textures;
			drawRoomModelBanded(surface, actorModel, projection, en.position, en.yaw, depth,
				en.pose, en.normals, lighting, flash);
		} else {
			drawPlayer(surface, em->mesh, projection, en.position, en.yaw, depth,
				_e._showTextures ? &em->materials : nullptr,
				_e._showTextures ? &em->textures : nullptr,
				&en.pose, &flash, &en.normals);
		}
	}
}

static void dimOverlayBox(Graphics::Surface &screen, int left, int top, int width, int height, int keepNum) {
	const int x0 = MAX(0, left), y0 = MAX(0, top);
	const int x1 = MIN<int>(screen.w, left + width), y1 = MIN<int>(screen.h, top + height);
	for (int y = y0; y < y1; ++y) {
		for (int x = x0; x < x1; ++x) {
			byte r, g, b;
			screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(x, y)), r, g, b);
			WRITE_UINT32(screen.getBasePtr(x, y), screen.format.RGBToColor(r * keepNum / 255, g * keepNum / 255, b * keepNum / 255));
		}
	}
}

void LaboratoryOwner::drawOverlay(Graphics::Surface &screen) const {
	const float uiScale = screen.w / 800.0f;
	const auto sc = [&](int v) { return int(roundf(v * uiScale)); };
	const uint32 white = screen.format.RGBToColor(220, 226, 230);
	const uint32 green = screen.format.RGBToColor(115, 228, 170);
	const uint32 amber = screen.format.RGBToColor(245, 198, 92);
	const uint32 red = screen.format.RGBToColor(235, 65, 70);
	const uint32 cyan = screen.format.RGBToColor(110, 205, 245);

	// r513 Barry companion health mini-indicator during Tyrant 1 fight
	if (_room == 19 && _barryCompanion.active && _barryCompanion.health > 0 && tyrantAlive() && !busy()) {
		const int bx = sc(16), by = sc(14), bw = sc(180), bh = sc(24);
		dimOverlayBox(screen, bx, by, bw, bh, 50);
		_e._dialogFont.drawString(&screen,
			Common::U32String(Common::String::format("BARRY  %u / %u", _barryCompanion.health, _barryCompanion.maxHealth)),
			bx + sc(8), by + sc(3), bw - sc(16), green);
	}

	// r504 4-digit Passcode Keypad (8-4-6-2)
	if (_keypadOpen) {
		const int boxW = sc(560), boxH = sc(140);
		const int left = (screen.w - boxW) / 2, top = (screen.h - boxH) / 2;
		dimOverlayBox(screen, left, top, boxW, boxH, 45);
		screen.frameRect(Common::Rect(left, top, left + boxW, top + boxH), cyan);
		_e._dialogFont.drawString(&screen, Common::U32String("VISUAL DATA ROOM — PASSCODE TERMINAL"),
			left + sc(20), top + sc(14), boxW - sc(40), white);
		for (uint i = 0; i < 4; ++i) {
			const Common::String slot = Common::String::format(_keypadCursor == i ? "[ %u ]" : "  %u  ", _keypadDigits[i]);
			_e._dialogFont.drawString(&screen, Common::U32String(slot),
				left + sc(115 + int(i) * 88), top + sc(54), sc(80), _keypadCursor == i ? amber : white);
		}
		_e._dialogFont.drawString(&screen, Common::U32String("Left/Right: slot   Up/Down or 0-9: digit   Enter: OK   Esc: Cancel"),
			left + sc(16), top + sc(104), boxW - sc(32), green);
		return;
	}

	// r504 B.O.W. Projector Slide Viewer (with Slide Filter revealing 8462!)
	if (_slideViewerOpen) {
		static const char *const slideTitles[] = {
			"SLIDE 1/5 — MA-39 CERBERUS",
			"SLIDE 2/5 — FI-03 NEPTUNE",
			"SLIDE 3/5 — MA-121 HUNTER",
			"SLIDE 4/5 — T-002 TYRANT & RESEARCH STAFF",
			"SLIDE 5/5 — UMBRELLA OPTICAL FILTER CODE"
		};
		static const char *const slideBodies[] = {
			"Doberman-based T-Virus bio-organic weapon. High agility and pack aggression.",
			"Great White Shark specimen developed in the Aqua Ring subterranean tank.",
			"Reptilian-humanoid assault B.O.W. Lethal leaping decapitation strikes.",
			"Bio Organic Weapons Research Group — Arklay Laboratory Development Staff.",
			"OPTICAL SLIDE FILTER APPLIED — BARCODE ACCESS NUMBER:   8  4  6  2"
		};
		const int boxW = sc(560), boxH = sc(190);
		const int left = (screen.w - boxW) / 2, top = (screen.h - boxH) / 2;
		dimOverlayBox(screen, left, top, boxW, boxH, 35);
		screen.frameRect(Common::Rect(left, top, left + boxW, top + boxH), _slidePage == 4 ? amber : cyan);
		const uint p = MIN<uint>(_slidePage, 4);
		_e._dialogFont.drawString(&screen, Common::U32String(slideTitles[p]),
			left + sc(24), top + sc(18), boxW - sc(48), amber);
		_e._dialogFont.drawString(&screen, Common::U32String(slideBodies[p]),
			left + sc(24), top + sc(66), boxW - sc(48), _slidePage == 4 ? green : white);
		_e._dialogFont.drawString(&screen, Common::U32String("Enter / Right: Next Slide     Left: Prev     Esc: Close"),
			left + sc(24), top + sc(150), boxW - sc(48), cyan);
		return;
	}

	// r509 Illuminated Red Backlight X-Ray Viewer (C - E - L - L)
	if (_xrayOverlayOpen) {
		const int boxW = sc(640), boxH = sc(240);
		const int left = (screen.w - boxW) / 2, top = (screen.h - boxH) / 2;
		dimOverlayBox(screen, left, top, boxW, boxH, 25);
		screen.frameRect(Common::Rect(left, top, left + boxW, top + boxH), red);
		_e._dialogFont.drawString(&screen, Common::U32String("RED BACKLIGHT X-RAY VIEWER — ALPHABETICAL INITIALS (A..H)"),
			left + sc(20), top + sc(14), boxW - sc(40), red);
		for (uint i = 0; i < 4; ++i) {
			const int px = left + sc(18 + int(i) * 154), py = top + sc(48);
			screen.fillRect(Common::Rect(px, py, px + sc(142), py + sc(136)), screen.format.RGBToColor(38, 10, 14));
			screen.frameRect(Common::Rect(px, py, px + sc(142), py + sc(136)), red);
			_e._dialogFont.drawString(&screen, Common::U32String(xrayTitle(_xraySlots[i])),
				px + sc(8), py + sc(12), sc(126), white);
			_e._dialogFont.drawString(&screen, Common::U32String(xrayOrganLetter(_xraySlots[i])),
				px + sc(12), py + sc(68), sc(120), red);
		}
		_e._dialogFont.drawString(&screen, Common::U32String("ILLUMINATED ORGAN CODE:   C  -  E  -  L  -  L       (Enter / Esc: Close)"),
			left + sc(24), top + sc(200), boxW - sc(48), amber);
		return;
	}

	// r506 Umbrella Lab PC Terminal UI
	if (_pcOpen) {
		const int boxW = sc(600), boxH = sc(300);
		const int left = (screen.w - boxW) / 2, top = (screen.h - boxH) / 2;
		screen.fillRect(Common::Rect(left, top, left + boxW, top + boxH), screen.format.RGBToColor(10, 22, 28));
		screen.frameRect(Common::Rect(left, top, left + boxW, top + boxH), green);
		_e._dialogFont.drawString(&screen, Common::U32String("UMBRELLA CORP. ARKLAY LABORATORY TERMINAL v3.1"),
			left + sc(20), top + sc(14), boxW - sc(40), green);
		_e._dialogFont.drawString(&screen, Common::U32String(_pcBanner),
			left + sc(20), top + sc(42), boxW - sc(40), amber);

		if (_pcPhase == 3) {
			const bool b2Open = _e._progress.campaign.get(1, 88);
			const bool b3Open = _e._progress.campaign.get(1, 89);
			const Common::String rows[3] = {
				Common::String::format("%s B2F  VISUAL DATA ROOM        [%s]", _pcMenuCursor == 0 ? ">" : " ", b2Open ? "UNLOCKED" : "LOCKED - CODE REQUIRED"),
				Common::String::format("%s B3F  MAIN LAB CORRIDOR DOOR  [%s]", _pcMenuCursor == 1 ? ">" : " ", b3Open ? "UNLOCKED" : "LOCKED"),
				Common::String::format("%s LOGOUT / EXIT TERMINAL", _pcMenuCursor == 2 ? ">" : " ")
			};
			for (uint r = 0; r < 3; ++r) {
				_e._dialogFont.drawString(&screen, Common::U32String(rows[r]),
					left + sc(36), top + sc(96 + int(r) * 38), boxW - sc(72), _pcMenuCursor == r ? amber : white);
			}
			_e._dialogFont.drawString(&screen, Common::U32String("Up/Down: Select Floor     Enter: Unlock / Confirm     Esc: Exit"),
				left + sc(20), top + sc(262), boxW - sc(40), cyan);
		} else {
			const char *prompt = (_pcPhase == 1) ? "LOGIN ID:" : (_pcPhase == 2) ? "PASSWORD:" : "B2F PASSCODE:";
			_e._dialogFont.drawString(&screen,
				Common::U32String(Common::String::format("%s   %s_", prompt, _pcInput.c_str())),
				left + sc(28), top + sc(82), boxW - sc(56), white);

			// On-screen virtual keyboard (4 rows of 10)
			for (uint idx = 0; idx < 38; ++idx) {
				const int col = int(idx % 10), row = int(idx / 10);
				const int kx = left + sc(28 + col * 54), ky = top + sc(126 + row * 32);
				Common::String lbl;
				if (idx < 36)
					lbl = Common::String::format(_pcVkbCursor == idx ? "[%c]" : " %c ", kPcVkbLayout[idx]);
				else if (idx == 36)
					lbl = (_pcVkbCursor == idx) ? "[DEL]" : " DEL ";
				else
					lbl = (_pcVkbCursor == idx) ? "[OK]" : " OK ";
				_e._dialogFont.drawString(&screen, Common::U32String(lbl), kx, ky, sc(54), _pcVkbCursor == idx ? amber : green);
			}
			_e._dialogFont.drawString(&screen, Common::U32String("Type A-Z + Enter   (or Arrows + Space, Enter to submit, Backspace: delete, Esc: exit)"),
				left + sc(20), top + sc(264), boxW - sc(40), cyan);
		}
	}
}

uint LaboratoryOwner::targetCount() const {
	return _enemies.size();
}

void LaboratoryOwner::collectTargets(Common::Array<KnifeTarget> &targets, uint baseActor) const {
	for (uint i = 0; i < _enemies.size(); ++i) {
		const LabEnemy &en = _enemies[i];
		if (!en.active || en.dying || en.health == 0)
			continue;
		KnifeTarget t;
		t.actor = baseActor + i;
		t.position = en.position;
		KnifeCapsule lower;
		lower.bottom = en.position;
		lower.radius = (en.kind == kLabTyrant1) ? 58.0f : 44.0f;
		lower.height = (en.kind == kLabTyrant1) ? 135.0f : 105.0f;
		t.capsules.push_back(lower);
		KnifeCapsule upper;
		upper.bottom = en.position + Math::Vector3d(0.0f, 85.0f, 0.0f);
		upper.radius = (en.kind == kLabTyrant1) ? 58.0f : 42.0f;
		upper.height = (en.kind == kLabTyrant1) ? 140.0f : 105.0f;
		t.capsules.push_back(upper);
		targets.push_back(t);
	}
}

bool LaboratoryOwner::hitTarget(uint relativeIndex, uint weaponClass) {
	if (relativeIndex >= _enemies.size())
		return false;
	LabEnemy &en = _enemies[relativeIndex];
	if (!en.active || en.dying || en.health == 0)
		return false;

	if (en.onCeiling) {
		float floorY = 0.0f;
		if (!floorHeight(_e._collisionMesh, en.position.x(), en.position.z(), 0.0f, 80.0f, 120.0f, floorY))
			floorY = 0.0f;
		en.position.y() = floorY;
		en.onCeiling = false;
		en.dropping = false;
	}

	const uint dmg = weaponHitDamage(weaponClass, _e._progress.equippedWeapon, en.kind == kLabTyrant1);
	if (en.health <= dmg) {
		en.health = 0;
		en.dying = true;
		en.phase = 4;
		en.motion = (en.kind == kLabZombieCoat || en.kind == kLabZombieNaked) ? 19U : (en.kind == kLabChimera ? 34U : 28U);
		en.frame = 0.0f;
		if (en.persistentId < 1024)
			_e._progress.campaign.set(2, en.persistentId);
		if (en.kind == kLabTyrant1)
			onTyrant1Defeated();
		poseLabEnemy(en);
		return true;
	}

	en.health -= dmg;
	if (en.phase != 2) {
		en.phase = 3;
		en.timer = (en.kind == kLabTyrant1) ? 10.0f : 14.0f;
		en.motion = (en.kind == kLabZombieCoat || en.kind == kLabZombieNaked) ? 9U : (en.kind == kLabChimera ? 25U : 23U);
		en.frame = 0.0f;
	}
	poseLabEnemy(en);
	return true;
}

} // namespace HD
} // namespace Reevengi
