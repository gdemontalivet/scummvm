/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/residenceplant.h"
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/residencebookcase.h"
#include "engines/reevengi/hd/roomcollision.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "common/config-manager.h"
#include "common/file.h"
#include <cmath>

namespace Reevengi {
namespace HD {

namespace {

Common::String sanitizeRoomMessage(const Common::String &src) {
	Common::String out;
	for (uint i = 0; i < src.size(); ++i) {
		if (src[i] != '<') {
			out += src[i];
			continue;
		}
		uint end = i + 1;
		while (end < src.size() && src[end] != '>')
			++end;
		if (end == src.size()) {
			out += src[i];
			continue;
		}
		const Common::String tag(src.c_str() + i + 1, src.c_str() + end);
		if (tag == "PAGE" || tag == "YN" || tag == "OC" || tag == "CNTR" || tag == "/CNTR" ||
		    tag.hasPrefix("COL ") || tag.hasPrefix("CUT ") || tag.hasPrefix("F ")) {
			out += src.substr(i, end - i + 1);
		}
		i = end;
	}
	return out;
}

bool reachEventFlexible(const RoomEvent &event, const Math::Vector3d &position, float yaw, float reach = 50.0f) {
	if (!event.enabled)
		return false;
	const int band = int(position.y() * 0.02f + 0.125f);
	if (event.height && (band < event.floor || band >= event.floor + int(event.height)))
		return false;
	if (canReachEvent(event, position, yaw, reach))
		return true;
	if (insidePolygon(event.polygon, position.x(), position.z()))
		return true;
	if (event.areaType == 1)
		return false;
	for (uint i = 0; i < event.polygon.size(); ++i) {
		const Math::Vector2d &a = event.polygon[i];
		const Math::Vector2d &b = event.polygon[(i + 1) % event.polygon.size()];
		const Math::Vector2d edge = b - a;
		const Math::Vector2d relative(position.x() - a.getX(), position.z() - a.getY());
		const float lenSq = edge.getX() * edge.getX() + edge.getY() * edge.getY();
		if (lenSq < 0.001f)
			continue;
		const float t = CLIP((relative.getX() * edge.getX() + relative.getY() * edge.getY()) / lenSq, 0.0f, 1.0f);
		const Math::Vector2d toward = a + edge * t - Math::Vector2d(position.x(), position.z());
		const float dist = sqrtf(toward.getX() * toward.getX() + toward.getY() * toward.getY());
		if (dist <= reach && toward.getX() * sinf(yaw) + toward.getY() * cosf(yaw) >= dist * 0.4f)
			return true;
	}
	return false;
}

bool reachPolygonFlexible(const Common::Array<Math::Vector2d> &poly, int floor, uint height, const Math::Vector3d &position, float yaw, float reach = 65.0f) {
	const int band = int(position.y() * 0.02f + 0.125f);
	if (height && (band < floor || band >= floor + int(height)))
		return false;
	if (insidePolygon(poly, position.x(), position.z()))
		return true;
	const Math::Vector3d probe = position + Math::Vector3d(sinf(yaw) * 55.0f, 0.0f, cosf(yaw) * 55.0f);
	if (insidePolygon(poly, probe.x(), probe.z()))
		return true;
	for (uint i = 0; i < poly.size(); ++i) {
		const Math::Vector2d &a = poly[i];
		const Math::Vector2d &b = poly[(i + 1) % poly.size()];
		const Math::Vector2d edge = b - a;
		const Math::Vector2d relative(position.x() - a.getX(), position.z() - a.getY());
		const float lenSq = edge.getX() * edge.getX() + edge.getY() * edge.getY();
		if (lenSq < 0.001f)
			continue;
		const float t = CLIP((relative.getX() * edge.getX() + relative.getY() * edge.getY()) / lenSq, 0.0f, 1.0f);
		const Math::Vector2d toward = a + edge * t - Math::Vector2d(position.x(), position.z());
		const float dist = sqrtf(toward.getX() * toward.getX() + toward.getY() * toward.getY());
		if (dist <= reach && toward.getX() * sinf(yaw) + toward.getY() * cosf(yaw) >= dist * 0.35f)
			return true;
	}
	return false;
}

bool loadPlant42Part(Common::SeekableReadStream &file, const ArcIndex &archive, const Common::String &stem, EnemyModel &model, Common::String &error) {
	const Common::String resource = "model\\em\\em08\\" + stem;
	const Common::String motionPath = "motion\\em\\em08\\" + stem + "_000";
	EnemyModel parsed;
	parsed.name = stem;
	for (uint i = 0; i < archive.entries().size(); ++i) {
		const ArcEntry &entry = archive.entries()[i];
		if (entry.type == 0x58a15856 && entry.path == resource) {
			Common::Array<byte> data;
			if (!parsed.mesh.vertices.empty() || !archive.readEntry(file, i, data, error) ||
			    !decodePlayerMesh(data, parsed.mesh, error) || !decodeSkeleton(data, parsed.bones, error))
				return false;
		} else if (entry.type == 0x76820d81 && entry.path == motionPath) {
			Common::Array<byte> data;
			if (!parsed.motions.empty() || !archive.readEntry(file, i, data, error) ||
			    !decodeMotions(data, parsed.motions, error))
				return false;
		}
	}
	if (parsed.mesh.vertices.empty() || parsed.bones.empty() || parsed.motions.empty()) {
		error = "Plant 42 model, skeleton or motion is absent: " + stem;
		return false;
	}
	if (!loadModelMaterials(file, archive, resource, parsed.mesh.materialNames, parsed.materials, parsed.textures, error))
		return false;
	model = parsed;
	error.clear();
	return true;
}

float wrapAngle(float a) {
	while (a > float(M_PI))
		a -= float(2.0 * M_PI);
	while (a < -float(M_PI))
		a += float(2.0 * M_PI);
	return a;
}

uint spiderWeaponDamage(uint weaponClass) {
	switch (weaponClass) {
	case 1:
		return 200U; // Knife
	case 2:
	case 13:
	case 16:
		return 252U; // Handgun
	case 4:
	case 8:
		return 580U; // Shotgun
	case 6:
		return 400U; // Flamethrower
	case 9:
	case 10:
	case 11:
		return 900U; // Grenade / Acid / Flame Rounds
	case 3:
	case 5:
	case 7:
	case 12:
	case 14:
		return 1200U; // Magnum / Rocket / Self-Defense Gun
	default:
		return 252U;
	}
}

uint plant42BaseWeaponDamage(uint weaponClass) {
	switch (weaponClass) {
	case 1:
		return 180U; // Knife
	case 2:
	case 13:
	case 16:
		return 240U; // Handgun
	case 4:
	case 8:
		return 600U; // Shotgun
	case 6:
	case 9:
	case 10:
	case 11:
		return 1200U; // Grenade / Flame / Acid Rounds / Flamethrower
	case 3:
	case 5:
	case 7:
	case 12:
	case 14:
		return 1200U; // Magnum / Rocket / Self-Defense Gun
	default:
		return 240U;
	}
}

} // namespace

ResidencePlantOwner::ResidencePlantOwner(ProbeEngine &e) : _e(e) {
	const uint initialOrder[7] = {3, 5, 6, 0, 4, 1, 2};
	for (uint i = 0; i < 7; ++i)
		_books[i] = initialOrder[i];
}

bool ResidencePlantOwner::eligible(uint32 elapsed) const {
	const auto &e = _e;
	if (!elapsed || _failed || e._customRoom || e._stage != 4)
		return false;
	const uint r = e._room;
	if (r != 0x01 && r != 0x04 && r != 0x09 && r != 0x0a && r != 0x0b && r != 0x0c && r != 0x0f)
		return false;
	return e._progress.health && !e._paused && !e._focusPaused && !e._gameMenuOpen &&
	       !e._inventoryOpen && !e._examineOpen && !e._filesOpen && !e._boxOpen && !e._mapOpen &&
	       e._saveMenuMode == ProbeEngine::kSaveMenuNone && !e._doorTransition.active();
}

bool ResidencePlantOwner::showRoomMes(uint id, bool choice) {
	const GameMessage *m = findMessageById(_e._roomMessages, id);
	if (!m)
		return false;
	const Common::String clean = sanitizeRoomMessage(m->text);
	return _e.showMessage(clean, choice);
}

bool ResidencePlantOwner::load(const ProgressState &p) {
	if (_e._stage != 4)
		return false;
	_room = _e._room;
	switch (_room) {
	case 0x01:
		return load401(p);
	case 0x04:
		return load404(p);
	case 0x09:
		return load409(p);
	case 0x0a:
		return load40a(p);
	case 0x0b:
		return load40b(p);
	case 0x0c:
		return load40c(p);
	case 0x0f:
		return load40f(p);
	default:
		return false;
	}
}

bool ResidencePlantOwner::loadHangingManAsset() {
	if (_hangingManLoaded)
		return true;
	Common::File f;
	ArcIndex arc;
	if (!f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em11.arc"))) ||
	    !arc.load(f, _e._status))
		return false;
	Common::Array<uint> groups;
	const uint rawGroups[6] = {1, 3, 21, 23, 33, 41};
	for (uint i = 0; i < 6; ++i)
		groups.push_back(rawGroups[i]);
	const Common::String resource = "model\\em\\em11\\em11";
	SceneActorModel parsedModel;
	parsedModel.resource = resource;
	Common::Array<MotionClip> parsedMotions;
	for (uint i = 0; i < arc.entries().size(); ++i) {
		const ArcEntry &entry = arc.entries()[i];
		if (entry.type == 0x58a15856 && entry.path == resource) {
			Common::Array<byte> data;
			if (!parsedModel.mesh.vertices.empty() ||
			    !arc.readEntry(f, i, data, _e._status) ||
			    !decodePlayerMesh(data, parsedModel.mesh, _e._status, &groups) ||
			    !decodeSkeleton(data, parsedModel.bones, _e._status))
				return false;
		} else if (entry.type == 0x76820d81 && entry.path == "motion\\em\\em10\\em10_000") {
			Common::Array<byte> data;
			if (!parsedMotions.empty() ||
			    !arc.readEntry(f, i, data, _e._status) ||
			    !decodeMotions(data, parsedMotions, _e._status))
				return false;
		}
	}
	if (parsedModel.mesh.vertices.empty() || parsedModel.bones.empty() ||
	    parsedMotions.size() <= 94 || !parsedMotions[94].frames) {
		_e._status = "Hanging researcher model or clip 94 is absent";
		return false;
	}
	if (!loadModelMaterials(f, arc, resource, parsedModel.mesh.materialNames,
	                        parsedModel.materials, parsedModel.textures, _e._status))
		return false;
	_hangingManModel = parsedModel;
	_hangingManMotions = parsedMotions;
	_hangingManLoaded = true;
	return true;
}

bool ResidencePlantOwner::poseHangingMan() {
	if (!_hangingManLoaded || !_hangingManPresent ||
	    _hangingManMotions.size() <= 94 || !_hangingManMotions[94].frames)
		return false;
	Common::Array<Math::Vector3d> pose;
	Common::Array<Math::Matrix4> world;
	if (!posePlayer(_hangingManModel.mesh, _hangingManModel.bones, &_hangingManMotions[94],
	                _hangingFrame, pose, _e._status, false, &world))
		return false;
	Common::Array<Math::Vector3d> normals;
	if (!poseNormals(_hangingManModel.mesh, _hangingManModel.bones, world, normals))
		normals = _hangingManModel.mesh.normals;
	_hangingManPose = pose;
	_hangingManNormals = normals;
	return true;
}

bool ResidencePlantOwner::load401(const ProgressState &p) {
	auto &e = _e;
	if (e._events.size() < 7 || e._doors.size() < 3)
		return false;
	Common::String text;
	if (!e.originalFileText(10, p.campaign, text))
		return false;

	const bool taken = p.campaign.get(3, 339) || p.campaign.get(3, 491);
	e._events[2].enabled = !taken;
	e._events[2].number = 339;
	e._events[2].work[0] = (210U << 16) | 1U;

	_suicideNotePickup = RoomPickup();
	_suicideNotePickup.item = 210;
	_suicideNotePickup.quantity = 1;
	_suicideNotePickup.collectedBit = 339;
	_suicideNotePickup.event = 2;
	_suicideNotePickup.hasModel = false;
	_suicideNotePickup.position = Math::Vector3d(87.0f, 78.0f, -116.8f);
	if (!taken) {
		e._pickups.push_back(_suicideNotePickup);
		if (!e.loadPickupModels(e._pickups))
			return false;
	}

	_hangingManPresent = false;
	_hangingManPose.clear();
	_hangingManNormals.clear();
	_hangingFrame = 0.0f;
	_hangingSoundTimer = 0.0f;
	_hangingSoundPhase = 0;

	if (!p.campaign.get(1, 178)) {
		if (!loadHangingManAsset())
			return false;
		_hangingManPosition = Math::Vector3d(39.29999923706055f, 0.0f, 125.30000305175781f);
		_hangingManYaw = 0.0f;
		_hangingManPresent = true;
		if (!poseHangingMan())
			return false;
		if (!e._roomCollision ||
		    !bindRoomAuxiliaryCollision(e._file, e._archive, "room\\sbc\\st04\\r401\\r4010_ob", 0, 0x20, *e._roomCollision, e._status))
			return false;
		rebuildRoomPlayerCollision(*e._roomCollision, true, e._collisionMesh);
	}

	return true;
}

bool ResidencePlantOwner::loadSpiderAsset() {
	if (_spiderModelLoaded)
		return true;
	Common::File f;
	ArcIndex arc;
	Common::Array<uint> intactGroups;
	const uint groups[6] = {0, 1, 3, 4, 5, 6};
	for (uint i = 0; i < 6; ++i)
		intactGroups.push_back(groups[i]);
	if (!f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em20.arc"))) ||
	    !arc.load(f, _e._status) ||
	    !loadEnemyModel(f, arc, "em20", _spiderModel, _e._status, &intactGroups))
		return false;
	_spiderModelLoaded = true;
	return true;
}

bool ResidencePlantOwner::poseSpider(SpiderActor &s) {
	if (!_spiderModelLoaded || !s.present)
		return false;
	EnemyActor scratch;
	scratch.motion = s.motion < _spiderModel.motions.size() ? s.motion : 0;
	if (!_spiderModel.motions[scratch.motion].frames)
		scratch.motion = 0;
	scratch.frame = s.frame;
	scratch.scale = 0.6f;
	scratch.position = s.position;
	scratch.yaw = s.yaw;
	if (!poseEnemy(_spiderModel, scratch, _e._status))
		return false;
	s.pose = scratch.pose;
	s.normals = scratch.normalPose;
	return true;
}

bool ResidencePlantOwner::load404(const ProgressState &p) {
	auto &e = _e;
	if (e._events.size() < 24 || e._doors.size() < 1)
		return false;

	// Colored lamp Lighter events AEV[2], AEV[4], AEV[6]
	e._events[2].enabled = !p.campaign.get(1, 122);
	e._events[4].enabled = !p.campaign.get(1, 123);
	e._events[6].enabled = !p.campaign.get(1, 124);

	// Red Book (90) at AEV[10], collectedBit (3, 235)
	_redBookPickup = RoomPickup();
	_redBookPickup.item = 90;
	_redBookPickup.quantity = 1;
	_redBookPickup.collectedBit = 235;
	_redBookPickup.event = 10;
	_redBookPickup.sourceFlags = 0x18;
	_redBookPickup.position = Math::Vector3d(-1641.66f, 110.0f, -1331.56f);
	e._events[10].enabled = !p.campaign.get(3, 235);
	if (!p.campaign.get(3, 235))
		e._pickups.push_back(_redBookPickup);

	// First Aid Box (131) at AEV[13], collectedBit (3, 233)
	_firstAidBoxPickup = RoomPickup();
	_firstAidBoxPickup.item = 131;
	_firstAidBoxPickup.quantity = 1;
	_firstAidBoxPickup.collectedBit = 233;
	_firstAidBoxPickup.event = 13;
	_firstAidBoxPickup.sourceFlags = 0x18;
	_firstAidBoxPickup.position = Math::Vector3d(-1558.26f, 110.0f, -1331.56f);
	e._events[13].enabled = !p.campaign.get(3, 233);
	if (!p.campaign.get(3, 233))
		e._pickups.push_back(_firstAidBoxPickup);

	if (!e.loadPickupModels(e._pickups))
		return false;

	// Giant Spiders (uEm20): persistent bits (2, 413) and (2, 414)
	const bool firstEntry = !p.campaign.get(1, 125);
	if (firstEntry)
		e._progress.campaign.set(1, 125);

	const bool alive0 = !p.campaign.get(2, 413);
	const bool alive1 = !p.campaign.get(2, 414);
	_spiders.clear();
	if (alive0 || alive1) {
		if (!loadSpiderAsset())
			return false;
	}

	const uint spiderHp = (p.supplyDifficulty == 3) ? 550U : 1100U;

	SpiderActor s0;
	s0.persistentBit = 413;
	if (alive0) {
		s0.present = true;
		s0.health = s0.maxHealth = spiderHp;
		if (firstEntry) {
			s0.position = Math::Vector3d(-1637.3f, 150.0f, -377.7f);
			s0.yaw = -1.5708f;
			s0.dropping = true;
			s0.actionKind = 1;
			s0.motion = 11;
			s0.frame = 0.0f;
			s0.actionTimer = 25.0f;
		} else {
			s0.position = Math::Vector3d(-1945.06f, 150.0f, -126.97f);
			s0.yaw = 1.99f;
			s0.motion = 0;
			s0.frame = 0.0f;
		}
		s0.attackCooldown = 30.0f;
		s0.spitCooldown = 75.0f;
		if (!poseSpider(s0))
			return false;
	}
	_spiders.push_back(s0);

	SpiderActor s1;
	s1.persistentBit = 414;
	if (alive1) {
		s1.present = true;
		s1.health = s1.maxHealth = spiderHp;
		s1.position = Math::Vector3d(-1632.38f, 150.0f, -1073.37f);
		s1.yaw = 3.1416f;
		s1.motion = 0;
		s1.frame = 0.0f;
		s1.attackCooldown = 40.0f;
		s1.spitCooldown = 95.0f;
		if (!poseSpider(s1))
			return false;
	}
	_spiders.push_back(s1);

	return true;
}

bool ResidencePlantOwner::load40b(const ProgressState &p) {
	auto &e = _e;
	if (e._events.size() < 5 || e._doors.size() < 1)
		return false;

	_daggerPickup = RoomPickup();
	_daggerPickup.item = 112;
	_daggerPickup.quantity = 1;
	_daggerPickup.collectedBit = 353;
	_daggerPickup.event = 0;
	_daggerPickup.sourceMask = 0x33;
	_daggerPickup.sourceFlags = 0x14;
	_daggerPickup.position = Math::Vector3d(-73.99f, 50.0f, -92.38f);

	// Preload Dagger model & icon so draining the tub mid-visit renders immediately
	Common::Array<RoomPickup> preload;
	preload.push_back(_daggerPickup);
	if (!e.loadPickupModels(preload))
		return false;

	const bool drained = p.campaign.get(1, 167);
	if (drained) {
		e._residenceWater.loaded = false;
		e._events[1].enabled = false;
		if (p.supplyDifficulty != 2 && !p.campaign.get(3, 353)) {
			e._events[0].enabled = true;
			e._pickups.push_back(_daggerPickup);
		} else {
			e._events[0].enabled = false;
		}
	} else {
		e._events[0].enabled = false;
		e._events[1].enabled = true;
	}
	return true;
}

bool ResidencePlantOwner::load40a(const ProgressState &p) {
	auto &e = _e;
	if (e._events.size() < 12 || e._doors.size() < 4)
		return false;

	Common::String fileText;
	if (!e.originalFileText(12, p.campaign, fileText))
		return false;

	e._events[6].enabled = false;
	e._events[9].enabled = false;

	const bool solved = p.campaign.get(1, 85);
	const bool bossEntered = p.campaign.get(1, 55);
	const bool passageOpen = solved && !bossEntered;

	e._doors[3].enabled = passageOpen;
	e._events[7].enabled = true;
	e._events[8].enabled = p.campaign.get(3, 485) && !p.campaign.get(1, 84) && !solved;

	if (solved) {
		for (uint i = 0; i < 7; ++i)
			_books[i] = i;
	} else {
		const uint scrambled[7] = {3, 5, 6, 0, 4, 1, 2};
		for (uint i = 0; i < 7; ++i)
			_books[i] = scrambled[i];
	}
	_bookCursor = 0;
	_bookSelected = -1;
	_bookPuzzleOpen = false;
	_bookcaseSliding = false;

	// Sliding bookcase ido058 (type 0x39)
	Common::SharedPtr<ResidenceBookcase> bookcase(new ResidenceBookcase(e._nativeActorLives, e._nativeActorSerial));
	const Math::Vector3d bookcasePos(359.181f, 0.0f, passageOpen ? -259.978f : -144.972f);
	if (!bookcase->construct(0x39, 0x13, bookcasePos, e._status) ||
	    !bookcase->create(e._file, e._archive, e._status))
		return false;
	bookcase->controller().flags |= 1;
	bookcase->life().query &= ~8U;
	e._residenceBookcases[0] = bookcase;

	// 7 shelf books ido061..ido067 from room archive
	for (uint i = 0; i < 7; ++i) {
		const Common::String res = Common::String::format("model\\ido\\ido%03u\\ido%03u", 61 + i, 61 + i);
		StaticBookModel &b = _shelfBooks[i];
		b = StaticBookModel();
		if (!loadSceneActorModel(e._file, e._archive, res, b.model, e._status) ||
		    !posePlayerWithNormals(b.model.mesh, b.model.bones, nullptr, 0.0f, b.pose, b.normals, e._status))
			return false;
		b.loaded = true;
	}

	// White Book i089p while !(3, 485)
	_whiteBookModel = StaticBookModel();
	if (!p.campaign.get(3, 485)) {
		Common::File wf;
		ArcIndex warc;
		if (!wf.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/model/item/i089p.arc"))) ||
		    !warc.load(wf, e._status) ||
		    !loadSceneActorModel(wf, warc, "model\\item\\i089\\i089p", _whiteBookModel.model, e._status) ||
		    !posePlayerWithNormals(_whiteBookModel.model.mesh, _whiteBookModel.model.bones, nullptr, 0.0f, _whiteBookModel.pose, _whiteBookModel.normals, e._status))
			return false;
		_whiteBookModel.loaded = true;
	}

	return true;
}

bool ResidencePlantOwner::load409(const ProgressState &p) {
	auto &e = _e;
	if (e._events.size() < 10 || e._doors.size() < 1)
		return false;

	const bool isChrisOnly = (p.character == 0 && !p.rescuePlayer.active);
	if (isChrisOnly) {
		for (uint i = 0; i < 4; ++i)
			e._events[i].enabled = true;
		e._events[6].enabled = false;
		e._events[7].enabled = false;
		e._events[8].enabled = false;
		e._events[9].enabled = p.campaign.get(0, 130);
		return true;
	}

	// Jill or playable Rebecca: 4 Empty Bottles (item 80) + chemical dispensers AEV[6..8]
	e._events[9].enabled = false;
	e._events[6].enabled = true;
	e._events[7].enabled = true;
	e._events[8].enabled = true;

	const Math::Vector3d bottleCoords[4] = {
		Math::Vector3d(-148.523f, 85.5f, -113.953f),
		Math::Vector3d(-137.523f, 86.2f, -1.894f),
		Math::Vector3d(-160.778f, 93.271f, 82.846f),
		Math::Vector3d(0.037f, 101.2f, 86.485f)
	};
	for (uint i = 0; i < 4; ++i) {
		const uint bit = 72 + i;
		RoomPickup &bp = _bottlePickups[i];
		bp = RoomPickup();
		bp.item = 80;
		bp.quantity = 1;
		bp.collectedBit = bit;
		bp.event = i;
		bp.sourceFlags = 0x14;
		bp.position = bottleCoords[i];
		e._events[i].enabled = !p.campaign.get(3, bit);
		if (!p.campaign.get(3, bit))
			e._pickups.push_back(bp);
	}

	if (!e.loadPickupModels(e._pickups))
		return false;
	if (!e.loadInventoryIcon(80) || !e.loadInventoryIcon(81) || !e.loadInventoryIcon(82) || !e.loadInventoryIcon(84))
		return false;
	return true;
}

bool ResidencePlantOwner::loadRootAsset() {
	if (_rootModelLoaded)
		return true;
	Common::File f;
	ArcIndex arc;
	if (!f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em05.arc"))) ||
	    !arc.load(f, _e._status) ||
	    !loadEnemyModel(f, arc, "em05", _rootModel, _e._status))
		return false;
	_rootModelLoaded = true;
	return true;
}

bool ResidencePlantOwner::poseRootStrand(RootStrand &r) {
	if (!_rootModelLoaded || !r.present)
		return false;
	EnemyActor scratch;
	scratch.motion = r.motion < _rootModel.motions.size() ? r.motion : 0;
	scratch.frame = r.frame;
	scratch.scale = 1.0f;
	scratch.position = r.position;
	scratch.yaw = r.yaw;
	if (!poseEnemy(_rootModel, scratch, _e._status))
		return false;
	// Pitch +90 deg around X so em05's +Z root length hangs downward from Y=330 into the cellar
	r.pose.resize(scratch.pose.size());
	for (uint i = 0; i < scratch.pose.size(); ++i) {
		const Math::Vector3d &v = scratch.pose[i];
		r.pose[i] = Math::Vector3d(v.x(), -v.z(), v.y());
	}
	r.normals.resize(scratch.normalPose.size());
	for (uint i = 0; i < scratch.normalPose.size(); ++i) {
		const Math::Vector3d &n = scratch.normalPose[i];
		r.normals[i] = Math::Vector3d(n.x(), -n.z(), n.y());
	}
	return true;
}

bool ResidencePlantOwner::load40f(const ProgressState &p) {
	auto &e = _e;
	if (e._events.size() < 5 || e._doors.size() < 2)
		return false;

	_rootWitherPhase = 0;
	_rootWitherTimer = 0.0f;
	_pendingThrowBottle = false;
	_vjoltBottleSlot = -1;

	const bool withered = p.campaign.get(2, 163) || p.campaign.get(1, 126);
	if (withered) {
		_rootsVisible = false;
		e._events[2].enabled = false;
		e._events[1].enabled = false;
		return true;
	}

	if (!loadRootAsset())
		return false;

	const Math::Vector3d rootPositions[4] = {
		Math::Vector3d(7.0f, 330.0f, -42.0f),
		Math::Vector3d(-18.0f, 330.0f, 55.0f),
		Math::Vector3d(18.0f, 330.0f, 125.0f),
		Math::Vector3d(-6.0f, 330.0f, 175.0f)
	};
	const float rootYaws[4] = {0.0f, 1.5708f, 3.1416f, -1.5708f};
	for (uint i = 0; i < 4; ++i) {
		RootStrand &r = _roots[i];
		r = RootStrand();
		r.present = true;
		r.motion = i;
		r.frame = float(i * 45);
		r.yaw = rootYaws[i];
		r.position = rootPositions[i];
		if (!poseRootStrand(r))
			return false;
	}
	_rootsVisible = true;
	e._events[2].enabled = true;
	return true;
}

bool ResidencePlantOwner::loadBossAssets() {
	if (_bossModelsLoaded)
		return true;
	Common::File f;
	ArcIndex arc;
	if (!f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em08.arc"))) ||
	    !arc.load(f, _e._status))
		return false;
	const char *const stems[4] = {"em08a", "em08b", "em08c", "em08e"};
	for (uint i = 0; i < 4; ++i) {
		if (!loadPlant42Part(f, arc, stems[i], _bossModels[i], _e._status))
			return false;
	}
	_bossModelsLoaded = true;
	return true;
}

bool ResidencePlantOwner::poseBossPart(BossPartInstance &part) {
	if (!_bossModelsLoaded || !part.present || part.modelKind >= 4)
		return false;
	const EnemyModel &m = _bossModels[part.modelKind];
	EnemyActor scratch;
	scratch.motion = part.motion < m.motions.size() ? part.motion : 0;
	if (!m.motions[scratch.motion].frames)
		scratch.motion = 0;
	scratch.frame = part.frame;
	scratch.scale = 1.0f;
	scratch.position = part.position;
	scratch.yaw = part.yaw;
	if (!poseEnemy(m, scratch, _e._status))
		return false;

	if (fabsf(part.pitch) > 0.0001f) {
		const float cp = cosf(part.pitch);
		const float sp = sinf(part.pitch);
		part.pose.resize(scratch.pose.size());
		for (uint i = 0; i < scratch.pose.size(); ++i) {
			const Math::Vector3d &v = scratch.pose[i];
			part.pose[i] = Math::Vector3d(v.x(), v.y() * cp - v.z() * sp, v.y() * sp + v.z() * cp);
		}
		part.normals.resize(scratch.normalPose.size());
		for (uint i = 0; i < scratch.normalPose.size(); ++i) {
			const Math::Vector3d &n = scratch.normalPose[i];
			part.normals[i] = Math::Vector3d(n.x(), n.y() * cp - n.z() * sp, n.y() * sp + n.z() * cp);
		}
	} else {
		part.pose = scratch.pose;
		part.normals = scratch.normalPose;
	}
	return true;
}

void ResidencePlantOwner::spawnHelmetKey() {
	auto &e = _e;
	if (e._progress.campaign.get(3, 69)) {
		e._events[0].enabled = false;
		return;
	}
	bool exists = false;
	for (uint i = 0; i < e._pickups.size(); ++i) {
		if (e._pickups[i].item == 48 && e._pickups[i].collectedBit == 69) {
			exists = true;
			break;
		}
	}
	if (!exists)
		e._pickups.push_back(_helmetKeyPickup);
	e._events[0].enabled = true;
	e._staticRaster.clear();
}

bool ResidencePlantOwner::load40c(const ProgressState &p) {
	auto &e = _e;
	if (e._events.size() < 4 || e._doors.size() < 2)
		return false;

	if (!p.campaign.get(1, 55)) {
		e._progress.campaign.set(1, 55);
		e._progress.campaign.set(4, 71);
		e._progress.campaign.set(4, 72, false);
	}
	// Secret bookcase passage back to r40a is permanently locked from inside r40c
	e._doors[1].enabled = false;

	_helmetKeyPickup = RoomPickup();
	_helmetKeyPickup.item = 48;
	_helmetKeyPickup.quantity = 4;
	_helmetKeyPickup.collectedBit = 69;
	_helmetKeyPickup.event = 0;
	_helmetKeyPickup.sourceFlags = 0x19;
	_helmetKeyPickup.position = Math::Vector3d(578.02f, 4.2f, 169.01f);

	// Preload Helmet Key model & icon so live boss defeat can spawn it seamlessly
	Common::Array<RoomPickup> preload;
	preload.push_back(_helmetKeyPickup);
	if (!e.loadPickupModels(preload))
		return false;

	_bossActive = false;
	_bossDying = false;
	_bossHealth = _bossMaxHealth = 0;
	_bossParts.clear();

	// Already defeated
	if (p.campaign.get(2, 163)) {
		e._doors[0].enabled = true;
		e._events[3].enabled = false;
		spawnHelmetKey();
		return true;
	}

	// Jill + V-JOLT used (1, 126): Barry flamethrower auto-kill branch
	if (p.character == 1 && p.campaign.get(1, 126)) {
		e._progress.campaign.set(0, 35);
		e._progress.campaign.set(2, 163);
		e._progress.campaign.set(1, 62);
		e._doors[0].enabled = true;
		e._events[3].enabled = false;
		spawnHelmetKey();
		return true;
	}

	// Live Plant 42 Boss Fight
	e._doors[0].enabled = false;
	e._events[0].enabled = false;
	e._events[3].enabled = true;

	if (!loadBossAssets())
		return false;

	uint hp = p.campaign.get(1, 126) ? 1800U : 3400U;
	if (p.supplyDifficulty == 3)
		hp /= 2U;
	_bossHealth = _bossMaxHealth = hp;
	_bossActive = true;
	_bossDying = false;
	_petalsOpen = true;
	_petalTimer = 90.0f;
	_bossAttackTimer = 85.0f;
	_bossDeathTimer = 0.0f;

	// Core bulb em08a (bone 0 in em08a_000 sits at +965 Y, hanging 526 units down to Y=220 when base Y=-218)
	BossPartInstance core;
	core.present = true;
	core.modelKind = 0;
	core.motion = 1;
	core.frame = 0.0f;
	core.yaw = 0.0f;
	core.pitch = 0.0f;
	core.position = Math::Vector3d(-15.523f, -218.0f, 123.229f);
	if (!poseBossPart(core))
		return false;
	_bossParts.push_back(core);

	// Hanging vines em08b & em08c around the central canopy
	for (uint i = 0; i < 4; ++i) {
		const float angle = float(i) * float(M_PI * 0.5) + 0.4f;
		BossPartInstance vine;
		vine.present = true;
		vine.modelKind = (i % 2 == 0) ? 1U : 2U;
		vine.motion = i;
		vine.frame = float(i * 55);
		vine.yaw = angle;
		vine.pitch = 1.38f; // Hang downward from canopy toward floor
		vine.position = Math::Vector3d(-15.523f + sinf(angle) * 115.0f, 680.0f, 123.229f + cosf(angle) * 115.0f);
		if (!poseBossPart(vine))
			return false;
		_bossParts.push_back(vine);
	}

	// 6 petals em08e ringing the core bulb at (-15.523, 330, 123.229)
	for (uint i = 0; i < 6; ++i) {
		const float angle = float(i) * float(M_PI / 3.0);
		BossPartInstance petal;
		petal.present = true;
		petal.modelKind = 3;
		petal.motion = i % 6;
		petal.frame = float(i * 10);
		petal.yaw = angle;
		petal.pitch = 0.72f; // Open petals
		petal.position = Math::Vector3d(-15.523f + sinf(angle) * 88.0f, 330.0f, 123.229f + cosf(angle) * 88.0f);
		if (!poseBossPart(petal))
			return false;
		_bossParts.push_back(petal);
	}

	return true;
}

bool ResidencePlantOwner::interact() {
	auto &e = _e;
	if (busy() || _pendingThrowBottle || _pendingCutRestore || !e._dialogPages.empty())
		return false;

	// Active world pickups take priority over overlapping room examination regions.
	const int curEv = e.currentInteraction();
	if (curEv >= 0) {
		for (uint pIdx = 0; pIdx < e._pickups.size(); ++pIdx) {
			const RoomPickup &pk = e._pickups[pIdx];
			if (pk.event == uint(curEv) && pk.item <= Inventory::kMaxItem && pickupAvailable(pk, e._progress))
				return false;
		}
	}

	// 1. r401: Suicide Note (File 210, FileMes 10, pickup (3, 339), file (3, 491)) on AEV[2]
	if (_room == 0x01) {
		if (e._events.size() > 2 && e._events[2].enabled &&
		    !e._progress.campaign.get(3, 339) && !e._progress.campaign.get(3, 491) &&
		    (reachEventFlexible(e._events[2], e._playerPosition, e._playerYaw) ||
		     canReachWorldPickup(4, 1, e._events[2], e._playerPosition, e._playerYaw))) {
			CampaignFlags flags = e._progress.campaign;
			flags.set(3, 339);
			flags.set(3, 491);
			Common::String text;
			if (!e.originalFileText(10, flags, text) || !e.openFileDocument(10, text, 0))
				return false;
			e._progress.campaign = flags;
			e._events[2].enabled = false;
			return true;
		}
		return false;
	}

	// 2. r404: Billiard table AEV[0] & Colored lamps AEV[1], AEV[3], AEV[5]
	if (_room == 0x04) {
		if (e._events[0].enabled && canReachEvent(e._events[0], e._playerPosition, e._playerYaw)) {
			_savedCut = e._cameraIndex;
			if (10 < e._cameras.size())
				e.loadBackground(10);
			if (!showRoomMes(0, false)) {
				if (_savedCut < e._cameras.size())
					e.loadBackground(_savedCut);
				return false;
			}
			_pendingCutRestore = true;
			return true;
		}
		if (e._events[1].enabled && canReachEvent(e._events[1], e._playerPosition, e._playerYaw)) {
			_savedCut = e._cameraIndex;
			if (9 < e._cameras.size())
				e.loadBackground(9);
			const uint mesId = e._progress.campaign.get(1, 122) ? 7U : 1U;
			if (!showRoomMes(mesId, false)) {
				if (_savedCut < e._cameras.size())
					e.loadBackground(_savedCut);
				return false;
			}
			_pendingCutRestore = true;
			return true;
		}
		if (e._events[3].enabled && canReachEvent(e._events[3], e._playerPosition, e._playerYaw)) {
			_savedCut = e._cameraIndex;
			if (11 < e._cameras.size())
				e.loadBackground(11);
			const uint mesId = e._progress.campaign.get(1, 123) ? 8U : 2U;
			if (!showRoomMes(mesId, false)) {
				if (_savedCut < e._cameras.size())
					e.loadBackground(_savedCut);
				return false;
			}
			_pendingCutRestore = true;
			return true;
		}
		if (e._events[5].enabled && canReachEvent(e._events[5], e._playerPosition, e._playerYaw)) {
			_savedCut = e._cameraIndex;
			if (13 < e._cameras.size())
				e.loadBackground(13);
			const uint mesId = e._progress.campaign.get(1, 124) ? 9U : 3U;
			if (!showRoomMes(mesId, false)) {
				if (_savedCut < e._cameras.size())
					e.loadBackground(_savedCut);
				return false;
			}
			_pendingCutRestore = true;
			return true;
		}
		return false;
	}

	// 3. r40b: Bathtub plug AEV[1] -> RoomMes 0 (<YN>)
	if (_room == 0x0b) {
		if (!e._progress.campaign.get(1, 167) && e._events[1].enabled &&
		    canReachEvent(e._events[1], e._playerPosition, e._playerYaw)) {
			if (!showRoomMes(0, true))
				return false;
			_pendingBathPlug = true;
			return true;
		}
		return false;
	}

	// 4. r40a: White Book / 7-Book Spine Puzzle AEV[7]
	if (_room == 0x0a) {
		if (e._events[7].enabled && canReachEvent(e._events[7], e._playerPosition, e._playerYaw)) {
			if (e._progress.campaign.get(1, 85)) {
				const uint mesId = e._progress.campaign.get(1, 55) ? 14U : 15U;
				return showRoomMes(mesId, false);
			}
			_savedCut = e._cameraIndex;
			if (4 < e._cameras.size())
				e.loadBackground(4);
			if (!e._progress.campaign.get(1, 84)) {
				if (!e._progress.campaign.get(3, 485)) {
					// RoomMes 8 resolves via !(3, 485) to RoomMes 9 ("...Take it?<YN>")
					if (!showRoomMes(9, true)) {
						if (_savedCut < e._cameras.size())
							e.loadBackground(_savedCut);
						return false;
					}
					_pendingWhiteBook = true;
					return true;
				}
				// RoomMes 8 resolves via (3, 485) to RoomMes 10
				if (!showRoomMes(10, false)) {
					if (_savedCut < e._cameras.size())
						e.loadBackground(_savedCut);
					return false;
				}
				_pendingCutRestore = true;
				return true;
			}
			// (1, 84) && !(1, 85): prompt RoomMes 12 ("Reorder the books?<YN>")
			if (!showRoomMes(12, true)) {
				if (_savedCut < e._cameras.size())
					e.loadBackground(_savedCut);
				return false;
			}
			_pendingBookReorder = true;
			return true;
		}
		return false;
	}

	// 5. r409: Chemistry Room
	if (_room == 0x09) {
		const bool isChrisOnly = (e._progress.character == 0 && !e._progress.rescuePlayer.active);
		if (isChrisOnly) {
			for (uint i = 0; i < 4; ++i) {
				if (e._events[i].enabled && canReachEvent(e._events[i], e._playerPosition, e._playerYaw))
					return showRoomMes(2, false);
			}
			if (e._events[9].enabled && canReachEvent(e._events[9], e._playerPosition, e._playerYaw)) {
				if (e._progress.campaign.get(0, 130) && !e._progress.campaign.get(1, 161)) {
					e._progress.health = e._progress.maxHealth;
					++_rebeccaHealUses;
					if (_rebeccaHealUses >= 3)
						e._progress.campaign.set(1, 161);
					return showRoomMes(14, false);
				}
				return showRoomMes(11, false);
			}
			return false;
		}

		// Jill or playable Rebecca: chemical dispensers AEV[6], AEV[7], AEV[8]
		const bool hasEmptyBottle = e._progress.inventory.count(80) > 0;
		if (e._events[6].enabled && canReachEvent(e._events[6], e._playerPosition, e._playerYaw)) {
			if (!hasEmptyBottle)
				return showRoomMes(6, false);
			if (!showRoomMes(3, true))
				return false;
			_pendingDispenserItem = 82;
			return true;
		}
		if (e._events[7].enabled && canReachEvent(e._events[7], e._playerPosition, e._playerYaw)) {
			if (!hasEmptyBottle)
				return showRoomMes(7, false);
			if (!showRoomMes(4, true))
				return false;
			_pendingDispenserItem = 84;
			return true;
		}
		if (e._events[8].enabled && canReachEvent(e._events[8], e._playerPosition, e._playerYaw)) {
			if (!hasEmptyBottle)
				return showRoomMes(8, false);
			if (!showRoomMes(5, true))
				return false;
			_pendingDispenserItem = 81;
			return true;
		}
		return false;
	}

	// 7. r40c: Locked exit refusal AEV[3] (or disabled ADR[0]) during live Plant 42 fight
	if (_room == 0x0c) {
		if (!e._progress.campaign.get(2, 163) && !e._doors[0].enabled) {
			const bool atAev3 = e._events.size() > 3 && e._events[3].enabled &&
			                    reachEventFlexible(e._events[3], e._playerPosition, e._playerYaw, 65.0f);
			const bool atAdr0 = reachPolygonFlexible(e._doors[0].polygon, e._doors[0].floor, e._doors[0].height, e._playerPosition, e._playerYaw, 65.0f);
			if (atAev3 || atAdr0)
				return showRoomMes(0, false);
		}
		return false;
	}

	return false;
}

bool ResidencePlantOwner::dialog(bool accept) {
	auto &e = _e;

	if (_pendingBathPlug) {
		_pendingBathPlug = false;
		e._dialogPages.clear();
		e._dialogPage = 0;
		if (!accept)
			return true;
		e._progress.campaign.set(1, 167);
		e._residenceWater.loaded = false;
		e._events[1].enabled = false;
		if (e._progress.supplyDifficulty != 2 && !e._progress.campaign.get(3, 353)) {
			e._events[0].enabled = true;
			bool present = false;
			for (uint i = 0; i < e._pickups.size(); ++i) {
				if (e._pickups[i].item == 112 && e._pickups[i].collectedBit == 353) {
					present = true;
					break;
				}
			}
			if (!present)
				e._pickups.push_back(_daggerPickup);
			e._staticRaster.clear();
		}
		if (e._sound)
			e._sound->cabinEncounterSound(1, 0x14, e._status);
		return true;
	}

	if (_pendingWhiteBook) {
		_pendingWhiteBook = false;
		e._dialogPages.clear();
		e._dialogPage = 0;
		if (!accept) {
			if (_savedCut < e._cameras.size())
				e.loadBackground(_savedCut);
			return true;
		}
		CampaignFlags flags = e._progress.campaign;
		flags.set(3, 485);
		Common::String text;
		if (!e.originalFileText(12, flags, text) || !e.openFileDocument(12, text, 0)) {
			if (_savedCut < e._cameras.size())
				e.loadBackground(_savedCut);
			return true;
		}
		e._progress.campaign = flags;
		e._events[8].enabled = true;
		_pendingCutRestore = true;
		return true;
	}

	if (_pendingBookReorder) {
		_pendingBookReorder = false;
		e._dialogPages.clear();
		e._dialogPage = 0;
		if (!accept) {
			if (_savedCut < e._cameras.size())
				e.loadBackground(_savedCut);
			return true;
		}
		_bookCursor = 0;
		_bookSelected = -1;
		_bookPuzzleOpen = true;
		return true;
	}

	if (_pendingDispenserItem != 0) {
		const uint targetItem = _pendingDispenserItem;
		_pendingDispenserItem = 0;
		e._dialogPages.clear();
		e._dialogPage = 0;
		if (!accept)
			return true;
		int slotIdx = -1;
		if (e._inventorySelection < e._progress.inventory.capacity &&
		    e._progress.inventory.slots[e._inventorySelection].item == 80) {
			slotIdx = int(e._inventorySelection);
		} else {
			for (uint i = 0; i < e._progress.inventory.capacity; ++i) {
				if (e._progress.inventory.slots[i].item == 80) {
					slotIdx = int(i);
					break;
				}
			}
		}
		if (slotIdx >= 0) {
			e._progress.inventory.slots[slotIdx].item = uint16(targetItem);
			e._progress.inventory.slots[slotIdx].quantity = 1;
			e.loadInventoryIcon(targetItem);
			if (e._sound)
				e._sound->pickup();
		}
		return true;
	}

	if (_pendingThrowBottle) {
		_pendingThrowBottle = false;
		e._dialogPages.clear();
		e._dialogPage = 0;
		if (accept) {
			if (_vjoltBottleSlot >= 0 && uint(_vjoltBottleSlot) < e._progress.inventory.capacity &&
			    e._progress.inventory.slots[_vjoltBottleSlot].item == 80) {
				e._progress.inventory.remove(uint(_vjoltBottleSlot));
			} else {
				for (uint i = 0; i < e._progress.inventory.capacity; ++i) {
					if (e._progress.inventory.slots[i].item == 80) {
						e._progress.inventory.remove(i);
						break;
					}
				}
			}
		}
		_vjoltBottleSlot = -1;
		return true;
	}

	if (_pendingCutRestore) {
		_pendingCutRestore = false;
		e._dialogPages.clear();
		e._dialogPage = 0;
		if (e._bookRead == 3) {
			e._bookRead = 0;
			e._readingFileId = -1;
			e._examineOpen = false;
			e._inventoryOpen = false;
			e._filesOpen = false;
		}
		if (_savedCut < e._cameras.size())
			e.loadBackground(_savedCut);
		return true;
	}

	return false;
}

bool ResidencePlantOwner::useItem(uint item) {
	auto &e = _e;
	if (busy() || !e._dialogPages.empty())
		return false;

	// r404: Lighter (77) on Orange (AEV[2]), Red (AEV[4]), Green (AEV[6]) oil lamps
	if (_room == 0x04 && item == 77) {
		const uint lampEvents[3] = {2, 4, 6};
		const uint inspectEvents[3] = {1, 3, 5};
		const uint flagBits[3] = {122, 123, 124};
		const uint cuts[3] = {9, 11, 13};
		const uint mesIds[3] = {4, 5, 6};
		for (uint i = 0; i < 3; ++i) {
			const uint aev = lampEvents[i];
			const uint insp = inspectEvents[i];
			if (!e._events[aev].enabled || e._progress.campaign.get(1, flagBits[i]))
				continue;
			if (!canReachEvent(e._events[aev], e._playerPosition, e._playerYaw) &&
			    !canReachEvent(e._events[insp], e._playerPosition, e._playerYaw))
				continue;
			e._inventoryOpen = false;
			e._progress.campaign.set(1, flagBits[i]);
			e._events[aev].enabled = false;
			if (e._sound)
				e._sound->lighterCue();
			_savedCut = e._cameraIndex;
			if (cuts[i] < e._cameras.size())
				e.loadBackground(cuts[i]);
			if (showRoomMes(mesIds[i], false))
				_pendingCutRestore = true;
			else if (_savedCut < e._cameras.size())
				e.loadBackground(_savedCut);
			return true;
		}
		return false;
	}

	// r40a: Red Book (90) on AEV[8]
	if (_room == 0x0a && item == 90) {
		if (!e._progress.campaign.get(3, 485) || e._progress.campaign.get(1, 84) ||
		    e._progress.campaign.get(1, 85) || !e._events[8].enabled)
			return false;
		if (!canReachEvent(e._events[8], e._playerPosition, e._playerYaw) &&
		    !canReachEvent(e._events[7], e._playerPosition, e._playerYaw) &&
		    !insidePolygon(e._events[8].polygon, e._playerPosition.x(), e._playerPosition.z()))
			return false;
		for (uint i = 0; i < e._progress.inventory.capacity; ++i) {
			if (e._progress.inventory.slots[i].item == 90) {
				e._progress.inventory.remove(i);
				break;
			}
		}
		e._inventoryOpen = false;
		e._progress.campaign.set(1, 84);
		e._events[8].enabled = false;
		const uint scrambled[7] = {3, 5, 6, 0, 4, 1, 2};
		for (uint i = 0; i < 7; ++i)
			_books[i] = scrambled[i];
		_savedCut = e._cameraIndex;
		if (4 < e._cameras.size())
			e.loadBackground(4);
		if (showRoomMes(12, true))
			_pendingBookReorder = true;
		else if (_savedCut < e._cameras.size())
			e.loadBackground(_savedCut);
		return true;
	}

	// r409: Empty Bottle (80) on dispensers AEV[6..8], or emptying mixed chemicals (81..87) back into Empty Bottle (80)
	if (_room == 0x09) {
		if (e._progress.character == 0 && !e._progress.rescuePlayer.active)
			return false;
		if (item == 80) {
			if (e._events[6].enabled && canReachEvent(e._events[6], e._playerPosition, e._playerYaw)) {
				e._inventoryOpen = false;
				if (!showRoomMes(3, true))
					return false;
				_pendingDispenserItem = 82;
				return true;
			}
			if (e._events[7].enabled && canReachEvent(e._events[7], e._playerPosition, e._playerYaw)) {
				e._inventoryOpen = false;
				if (!showRoomMes(4, true))
					return false;
				_pendingDispenserItem = 84;
				return true;
			}
			if (e._events[8].enabled && canReachEvent(e._events[8], e._playerPosition, e._playerYaw)) {
				e._inventoryOpen = false;
				if (!showRoomMes(5, true))
					return false;
				_pendingDispenserItem = 81;
				return true;
			}
			return false;
		}
		if (item >= 81 && item <= 87) {
			int slotIdx = -1;
			if (e._inventorySelection < e._progress.inventory.capacity &&
			    e._progress.inventory.slots[e._inventorySelection].item == item) {
				slotIdx = int(e._inventorySelection);
			} else {
				for (uint i = 0; i < e._progress.inventory.capacity; ++i) {
					if (e._progress.inventory.slots[i].item == item) {
						slotIdx = int(i);
						break;
					}
				}
			}
			if (slotIdx < 0)
				return false;
			e._progress.inventory.slots[slotIdx].item = 80;
			e._progress.inventory.slots[slotIdx].quantity = 1;
			e.loadInventoryIcon(80);
			e._inventoryOpen = false;
			return true;
		}
		return false;
	}

	// r40f: V-JOLT (88) on Plant 42 roots AEV[2]
	if (_room == 0x0f && item == 88) {
		if (e._progress.campaign.get(1, 126) || e._progress.campaign.get(2, 163) || !e._events[2].enabled)
			return false;
		const Math::Vector3d toRoot(e._playerPosition.x() - 7.0f, 0.0f, e._playerPosition.z() - (-42.0f));
		if (!reachEventFlexible(e._events[2], e._playerPosition, e._playerYaw, 80.0f) && toRoot.length() > 650.0f)
			return false;

		e._inventoryOpen = false;
		e._progress.campaign.set(1, 126);
		e._progress.campaign.set(2, 416);
		e._events[2].enabled = false;
		if (e._events.size() > 1)
			e._events[1].enabled = false;

		_vjoltBottleSlot = -1;
		if (e._inventorySelection < e._progress.inventory.capacity &&
		    e._progress.inventory.slots[e._inventorySelection].item == 88) {
			_vjoltBottleSlot = int(e._inventorySelection);
		} else {
			for (uint i = 0; i < e._progress.inventory.capacity; ++i) {
				if (e._progress.inventory.slots[i].item == 88) {
					_vjoltBottleSlot = int(i);
					break;
				}
			}
		}
		if (_vjoltBottleSlot >= 0) {
			e._progress.inventory.slots[_vjoltBottleSlot].item = 80;
			e._progress.inventory.slots[_vjoltBottleSlot].quantity = 1;
			e.loadInventoryIcon(80);
		}

		// Play root-withering animation (clips 31..34 over ~60 units)
		for (uint i = 0; i < 4; ++i) {
			if (_roots[i].present) {
				_roots[i].motion = 31 + i;
				_roots[i].frame = 0.0f;
				poseRootStrand(_roots[i]);
			}
		}
		_rootWitherPhase = 1;
		_rootWitherTimer = 60.0f;

		if (showRoomMes(3, true))
			_pendingThrowBottle = true;
		return true;
	}

	return false;
}

void ResidencePlantOwner::completeBookPuzzle() {
	auto &e = _e;
	_bookPuzzleOpen = false;
	_bookSelected = -1;
	for (uint i = 0; i < 7; ++i)
		_books[i] = i;
	e._progress.campaign.set(1, 85);
	e._progress.campaign.set(4, 72);
	e._events[8].enabled = false;
	if (2 < e._cameras.size())
		e.loadBackground(2);
	_bookcaseSliding = true;
	e._doors[3].enabled = true;
	if (e._sound)
		e._sound->cabinEncounterSound(1, 0x14, e._status);
}

void ResidencePlantOwner::solveBooksForVerify() {
	if (_room != 0x0a || _e._progress.campaign.get(1, 85))
		return;
	if (!_e._progress.campaign.get(1, 84))
		_e._progress.campaign.set(1, 84);
	completeBookPuzzle();
}

bool ResidencePlantOwner::handleKey(Common::KeyCode key, bool pressed, bool repeat) {
	if (!_bookPuzzleOpen)
		return false;
	if (!pressed || repeat)
		return true;

	auto &e = _e;
	if (key == Common::KEYCODE_ESCAPE || key == Common::KEYCODE_BACKSPACE) {
		if (_bookSelected >= 0) {
			_bookSelected = -1;
		} else {
			_bookPuzzleOpen = false;
			if (_savedCut < e._cameras.size())
				e.loadBackground(_savedCut);
		}
		return true;
	}

	if (key == Common::KEYCODE_LEFT || key == Common::KEYCODE_a) {
		_bookCursor = (_bookCursor + 6) % 7;
		return true;
	}
	if (key == Common::KEYCODE_RIGHT || key == Common::KEYCODE_d) {
		_bookCursor = (_bookCursor + 1) % 7;
		return true;
	}
	if (key >= Common::KEYCODE_1 && key <= Common::KEYCODE_7) {
		_bookCursor = uint(key - Common::KEYCODE_1);
		return true;
	}
	if (key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER || key == Common::KEYCODE_SPACE) {
		if (_bookSelected < 0) {
			_bookSelected = int(_bookCursor);
			return true;
		}
		if (_bookSelected == int(_bookCursor)) {
			_bookSelected = -1;
			return true;
		}
		SWAP(_books[_bookSelected], _books[_bookCursor]);
		_bookSelected = -1;
		bool solved = true;
		for (uint i = 0; i < 7; ++i) {
			if (_books[i] != i) {
				solved = false;
				break;
			}
		}
		if (solved)
			completeBookPuzzle();
		return true;
	}
	return true;
}

void ResidencePlantOwner::updateSpiders(float units) {
	auto &e = _e;
	if (!_spiderModelLoaded)
		return;
	const Math::Vector3d &pp = e._playerPosition;

	for (uint i = 0; i < _spiders.size(); ++i) {
		SpiderActor &s = _spiders[i];
		if (!s.present)
			continue;

		// Advance active venom projectile
		if (s.spitActive) {
			s.spitLife -= units;
			s.spitPosition += s.spitVelocity * units;
			if (s.spitLife <= 0.0f) {
				s.spitActive = false;
			} else {
				const float dx = pp.x() - s.spitPosition.x();
				const float dy = (pp.y() + 65.0f) - s.spitPosition.y();
				const float dz = pp.z() - s.spitPosition.z();
				if (dx * dx + dy * dy + dz * dz <= 55.0f * 55.0f) {
					s.spitActive = false;
					if (e._playerDamage.invulnerability <= 0.0f && e._progress.health > 0) {
						e._progress.health = e._progress.health > 100U ? (e._progress.health - 100U) : 1U;
						if ((e._campaignRandom.next() & 1U) != 0)
							e._progress.poisonFlags |= 1U;
						e._playerDamage.invulnerability = 35.0f;
						if (e._sound)
							e._sound->playerCombatCue(playerPainCue(e._campaignRandom));
					}
				}
			}
		}

		if (s.attackCooldown > 0.0f)
			s.attackCooldown = MAX(0.0f, s.attackCooldown - units);
		if (s.spitCooldown > 0.0f)
			s.spitCooldown = MAX(0.0f, s.spitCooldown - units);

		// Dying animation
		if (s.actionKind == 5 || s.health == 0) {
			const uint maxF = (s.motion < _spiderModel.motions.size() && _spiderModel.motions[s.motion].frames)
			                      ? _spiderModel.motions[s.motion].frames
			                      : 60U;
			s.frame = MIN(float(maxF - 1), s.frame + units);
			poseSpider(s);
			s.actionTimer -= units;
			if (s.actionTimer <= 0.0f)
				s.present = false;
			continue;
		}

		// Ceiling drop intro
		if (s.actionKind == 1) {
			const uint maxF = (s.motion < _spiderModel.motions.size() && _spiderModel.motions[s.motion].frames)
			                      ? _spiderModel.motions[s.motion].frames
			                      : 30U;
			s.frame = MIN(float(maxF - 1), s.frame + units * 1.4f);
			s.actionTimer -= units;
			if (s.actionTimer <= 0.0f) {
				s.dropping = false;
				s.actionKind = 0;
				s.motion = 0;
				s.frame = 0.0f;
			}
			poseSpider(s);
			continue;
		}

		// Hit flinch
		if (s.actionKind == 4) {
			s.frame += units;
			s.actionTimer -= units;
			if (s.actionTimer <= 0.0f) {
				s.actionKind = 0;
				s.motion = 0;
				s.frame = 0.0f;
			}
			poseSpider(s);
			continue;
		}

		const float dx = pp.x() - s.position.x();
		const float dy = pp.y() - s.position.y();
		const float dz = pp.z() - s.position.z();
		const float distXZ = sqrtf(dx * dx + dz * dz);

		// Fang bite action
		if (s.actionKind == 2) {
			const uint maxF = (s.motion < _spiderModel.motions.size() && _spiderModel.motions[s.motion].frames)
			                      ? _spiderModel.motions[s.motion].frames
			                      : 33U;
			s.frame += units;
			if (!s.dealtDamage && s.frame >= 10.0f) {
				s.dealtDamage = true;
				if (distXZ <= 155.0f && fabsf(dy) <= 110.0f && e._playerDamage.invulnerability <= 0.0f && e._progress.health > 0) {
					e._progress.health = e._progress.health > 100U ? (e._progress.health - 100U) : 1U;
					if ((e._campaignRandom.next() & 1U) != 0)
						e._progress.poisonFlags |= 1U;
					e._playerDamage.invulnerability = 35.0f;
					if (e._sound)
						e._sound->playerCombatCue(playerPainCue(e._campaignRandom));
				}
			}
			if (s.frame >= float(maxF - 1)) {
				s.actionKind = 0;
				s.motion = 0;
				s.frame = 0.0f;
				s.attackCooldown = 65.0f;
			}
			poseSpider(s);
			continue;
		}

		// Venom spit action
		if (s.actionKind == 3) {
			const uint maxF = (s.motion < _spiderModel.motions.size() && _spiderModel.motions[s.motion].frames)
			                      ? _spiderModel.motions[s.motion].frames
			                      : 48U;
			s.frame += units;
			if (!s.dealtDamage && s.frame >= 16.0f) {
				s.dealtDamage = true;
				s.spitActive = true;
				s.spitPosition = s.position + Math::Vector3d(sinf(s.yaw) * 35.0f, 45.0f, cosf(s.yaw) * 35.0f);
				Math::Vector3d dir = (pp + Math::Vector3d(0.0f, 65.0f, 0.0f)) - s.spitPosition;
				const float len = dir.length();
				s.spitVelocity = (len > 0.01f) ? (dir * (14.0f / len)) : Math::Vector3d(sinf(s.yaw) * 14.0f, 0.0f, cosf(s.yaw) * 14.0f);
				s.spitLife = 50.0f;
			}
			if (s.frame >= float(maxF - 1)) {
				s.actionKind = 0;
				s.motion = 0;
				s.frame = 0.0f;
				s.spitCooldown = 120.0f;
			}
			poseSpider(s);
			continue;
		}

		// Pursuit & attack selection
		if (distXZ > 1.0f && distXZ < 950.0f && fabsf(dy) < 180.0f) {
			const float targetYaw = atan2f(dx, dz);
			const float diff = wrapAngle(targetYaw - s.yaw);
			s.yaw = wrapAngle(s.yaw + CLIP(diff, -0.08f * units, 0.08f * units));

			if (distXZ <= 135.0f && fabsf(dy) <= 95.0f && s.attackCooldown <= 0.0f) {
				s.actionKind = 2;
				s.motion = 7;
				s.frame = 0.0f;
				s.dealtDamage = false;
				poseSpider(s);
				continue;
			}
			if (distXZ >= 190.0f && distXZ <= 520.0f && fabsf(dy) <= 135.0f && s.spitCooldown <= 0.0f && !s.spitActive) {
				s.actionKind = 3;
				s.motion = 8;
				s.frame = 0.0f;
				s.dealtDamage = false;
				poseSpider(s);
				continue;
			}
			if (distXZ > 110.0f) {
				if (s.motion != 6) {
					s.motion = 6;
					s.frame = 0.0f;
				}
				const float speed = 3.2f * units;
				const Math::Vector3d delta(sinf(s.yaw) * speed, 0.0f, cosf(s.yaw) * speed);
				moveInRoom(e._collisionMesh, s.position, delta, 32.0f);
			} else if (s.motion != 0) {
				s.motion = 0;
				s.frame = 0.0f;
			}
		} else if (s.motion != 0) {
			s.motion = 0;
			s.frame = 0.0f;
		}

		if (s.motion < _spiderModel.motions.size() && _spiderModel.motions[s.motion].frames)
			s.frame = playbackFrame(_spiderModel.motions[s.motion], s.frame + units);
		poseSpider(s);
	}
}

void ResidencePlantOwner::updateRoots(float units) {
	if (!_rootsVisible || !_rootModelLoaded)
		return;
	if (_rootWitherPhase == 1) {
		_rootWitherTimer -= units;
		for (uint i = 0; i < 4; ++i) {
			RootStrand &r = _roots[i];
			if (!r.present)
				continue;
			const uint maxF = (r.motion < _rootModel.motions.size() && _rootModel.motions[r.motion].frames)
			                      ? _rootModel.motions[r.motion].frames
			                      : 60U;
			r.frame = MIN(float(maxF - 1), r.frame + units * 4.5f);
			poseRootStrand(r);
		}
		if (_rootWitherTimer <= 0.0f) {
			_rootWitherPhase = 0;
			_rootsVisible = false;
			for (uint i = 0; i < 4; ++i)
				_roots[i].present = false;
		}
		return;
	}

	for (uint i = 0; i < 4; ++i) {
		RootStrand &r = _roots[i];
		if (!r.present)
			continue;
		if (r.motion < _rootModel.motions.size() && _rootModel.motions[r.motion].frames)
			r.frame = playbackFrame(_rootModel.motions[r.motion], r.frame + units);
		poseRootStrand(r);
	}
}

void ResidencePlantOwner::updateBoss(float units) {
	auto &e = _e;
	if (!_bossActive || !_bossModelsLoaded)
		return;

	if (_bossDying) {
		_bossDeathTimer -= units;
		for (uint i = 0; i < _bossParts.size(); ++i) {
			BossPartInstance &part = _bossParts[i];
			if (!part.present)
				continue;
			const EnemyModel &m = _bossModels[part.modelKind];
			const uint maxF = (part.motion < m.motions.size() && m.motions[part.motion].frames) ? m.motions[part.motion].frames : 60U;
			part.frame = MIN(float(maxF - 1), part.frame + units * 4.0f);
			if (part.modelKind == 3)
				part.pitch = MAX(-0.35f, part.pitch - 0.02f * units);
			poseBossPart(part);
		}
		if (_bossDeathTimer <= 0.0f) {
			_bossDying = false;
			_bossActive = false;
			_bossParts.clear();
			if (_savedCut < e._cameras.size())
				e.loadBackground(_savedCut);
		}
		return;
	}

	// Cycle petals open / closed every 90 units
	_petalTimer -= units;
	if (_petalTimer <= 0.0f) {
		_petalsOpen = !_petalsOpen;
		_petalTimer = 90.0f;
		if (!_bossParts.empty() && _bossParts[0].modelKind == 0) {
			_bossParts[0].motion = _petalsOpen ? 1U : 0U;
			_bossParts[0].frame = 0.0f;
		}
	}

	const float targetPetalPitch = _petalsOpen ? 0.72f : -0.25f;
	for (uint i = 0; i < _bossParts.size(); ++i) {
		BossPartInstance &part = _bossParts[i];
		if (!part.present)
			continue;
		const EnemyModel &m = _bossModels[part.modelKind];
		if (part.motion < m.motions.size() && m.motions[part.motion].frames)
			part.frame = playbackFrame(m.motions[part.motion], part.frame + units);
		if (part.modelKind == 3) {
			const float diff = targetPetalPitch - part.pitch;
			part.pitch += CLIP(diff, -0.03f * units, 0.03f * units);
		}
		poseBossPart(part);
	}

	// Periodic vine sweep & acid/pollen drop (80 HP + 50% poisonFlags |= 1)
	_bossAttackTimer -= units;
	if (_bossAttackTimer <= 0.0f) {
		_bossAttackTimer = 85.0f;
		const float dx = e._playerPosition.x() - (-15.523f);
		const float dz = e._playerPosition.z() - 123.229f;
		const float distXZ = sqrtf(dx * dx + dz * dz);
		// Vine sweep hits within 340 units; ceiling acid/pollen drop hits across the atrium within 650 units
		if (distXZ <= 650.0f && e._playerDamage.invulnerability <= 0.0f && e._progress.health > 0) {
			e._progress.health = e._progress.health > 80U ? (e._progress.health - 80U) : 1U;
			if ((e._campaignRandom.next() & 1U) != 0)
				e._progress.poisonFlags |= 1U;
			e._playerDamage.invulnerability = 35.0f;
			if (e._sound)
				e._sound->playerCombatCue(playerPainCue(e._campaignRandom));
		}
	}
}

bool ResidencePlantOwner::update(uint32 elapsed) {
	auto &e = _e;
	if (!eligible(elapsed))
		return false;

	const float units = MIN<uint32>(elapsed, 100) * 0.03f;

	// Sync pickup-gated AEV flags
	if (_room == 0x04) {
		if (e._progress.campaign.get(3, 235))
			e._events[10].enabled = false;
		if (e._progress.campaign.get(3, 233))
			e._events[13].enabled = false;
	} else if (_room == 0x09 && !(e._progress.character == 0 && !e._progress.rescuePlayer.active)) {
		for (uint i = 0; i < 4; ++i) {
			if (e._progress.campaign.get(3, 72 + i))
				e._events[i].enabled = false;
		}
	} else if (_room == 0x0b) {
		if (e._progress.campaign.get(1, 167))
			e._residenceWater.loaded = false;
		if (e._progress.campaign.get(3, 353))
			e._events[0].enabled = false;
	} else if (_room == 0x0c) {
		if (e._progress.campaign.get(3, 69))
			e._events[0].enabled = false;
	}

	// r40f root-withering animation ticks even while "Throw it away?" dialog is open
	if (_room == 0x0f && _rootWitherPhase != 0) {
		updateRoots(units);
		return true;
	}

	// r40a sliding bookcase ido058 animation to Z = -259.978f
	if (_room == 0x0a && _bookcaseSliding) {
		Common::SharedPtr<ResidenceBookcase> &book = e._residenceBookcases[0];
		if (book && book->ready()) {
			const float curZ = book->controller().position.z();
			const float targetZ = -259.978f;
			const float step = MAX(targetZ - curZ, -3.5f * units);
			if (fabsf(targetZ - curZ) <= 0.05f || !book->move681070(Math::Vector3d(0.0f, 0.0f, step), false, e._status)) {
				const float rem = targetZ - book->controller().position.z();
				if (fabsf(rem) > 0.001f)
					book->move681070(Math::Vector3d(0.0f, 0.0f, rem), false, e._status);
				_bookcaseSliding = false;
				e._doors[3].enabled = true;
			}
		} else {
			_bookcaseSliding = false;
			e._doors[3].enabled = true;
		}
		return true;
	}

	// r40c Plant 42 death wither cutscene on cut 9
	if (_room == 0x0c && _bossDying) {
		updateBoss(units);
		return true;
	}

	if (!e._dialogPages.empty() || _bookPuzzleOpen)
		return false;

	if (_room == 0x01) {
		if (!_hangingManPresent)
			return false;
		_hangingFrame = fmodf(_hangingFrame + units, 60.0f);
		if (!poseHangingMan()) {
			_failed = true;
			return false;
		}
		_hangingSoundTimer += units;
		while (_hangingSoundTimer >= 60.0f) {
			_hangingSoundTimer -= 60.0f;
			const uint32 roll = e._campaignRandom.next();
			if ((roll & 0x10U) != 0 && e._sound) {
				e._sound->roomCue(0x14U + (_hangingSoundPhase & 1U));
				_hangingSoundPhase ^= 1U;
			}
		}
		return true;
	}
	if (_room == 0x04) {
		updateSpiders(units);
		return true;
	}
	if (_room == 0x0f) {
		updateRoots(units);
		return _rootsVisible;
	}
	if (_room == 0x0c) {
		updateBoss(units);
		return _bossActive;
	}
	return false;
}

void ResidencePlantOwner::draw(Graphics::Surface &surface, const RoomProjection &projection, Common::Array<float> &depth, const ActorFlash &flash) {
	if (_e._customRoom || _e._stage != 4)
		return;

	RoomDiffuseLighting lighting;
	const bool hasRoomLight = prepareRoomDiffuseLighting(_e._roomGeometry, flash.roomCut, flash.lightGroup, lighting, _e._status);

	// r401: Hanging researcher prop (!1/178)
	if (_room == 0x01) {
		if (_hangingManPresent && _hangingManLoaded && !_hangingManPose.empty()) {
			if (hasRoomLight)
				drawRoomModelBanded(surface, _hangingManModel, projection, _hangingManPosition, _hangingManYaw, depth, _hangingManPose, _hangingManNormals, lighting, flash);
			else
				drawPlayer(surface, _hangingManModel.mesh, projection, _hangingManPosition, _hangingManYaw, depth,
				           _e._showTextures ? &_hangingManModel.materials : nullptr,
				           _e._showTextures ? &_hangingManModel.textures : nullptr,
				           &_hangingManPose, &flash, &_hangingManNormals);
		}
		return;
	}

	// r404: Giant Spiders (uEm20)
	if (_room == 0x04 && _spiderModelLoaded && !_spiders.empty()) {
		SceneActorModel model;
		model.mesh = _spiderModel.mesh;
		model.materials = _spiderModel.materials;
		model.textures = _spiderModel.textures;
		for (uint i = 0; i < _spiders.size(); ++i) {
			const SpiderActor &s = _spiders[i];
			if (!s.present || s.pose.empty())
				continue;
			if (hasRoomLight)
				drawRoomModelBanded(surface, model, projection, s.position, s.yaw, depth, s.pose, s.normals, lighting, flash);
			else
				drawPlayer(surface, model.mesh, projection, s.position, s.yaw, depth,
				           _e._showTextures ? &model.materials : nullptr, _e._showTextures ? &model.textures : nullptr,
				           &s.pose, &flash, &s.normals);
		}
		return;
	}

	// r40a: 7 shelf books (ido061..ido067) + White Book (i089p)
	if (_room == 0x0a) {
		const bool hasAllSeven = _e._progress.campaign.get(1, 84) || _e._progress.campaign.get(1, 85);
		const bool hasWhiteBook = !hasAllSeven && !_e._progress.campaign.get(3, 485) && _whiteBookModel.loaded;
		for (uint slot = 0; slot < 7; ++slot) {
			const float z = 112.843f + float(slot) * 4.931f;
			if (!hasAllSeven && slot == 3) {
				if (hasWhiteBook) {
					const Math::Vector3d pos(348.0f, 107.41f, z);
					if (hasRoomLight)
						drawRoomModelBanded(surface, _whiteBookModel.model, projection, pos, 0.0f, depth, _whiteBookModel.pose, _whiteBookModel.normals, lighting, flash);
					else
						drawPlayer(surface, _whiteBookModel.model.mesh, projection, pos, 0.0f, depth,
						           _e._showTextures ? &_whiteBookModel.model.materials : nullptr,
						           _e._showTextures ? &_whiteBookModel.model.textures : nullptr,
						           &_whiteBookModel.pose, &flash, &_whiteBookModel.normals);
				}
				continue;
			}
			const uint bookIdx = _books[slot];
			if (bookIdx >= 7 || !_shelfBooks[bookIdx].loaded)
				continue;
			const StaticBookModel &b = _shelfBooks[bookIdx];
			const Math::Vector3d pos(353.996f, 119.41f, z);
			if (hasRoomLight)
				drawRoomModelBanded(surface, b.model, projection, pos, 0.0f, depth, b.pose, b.normals, lighting, flash);
			else
				drawPlayer(surface, b.model.mesh, projection, pos, 0.0f, depth,
				           _e._showTextures ? &b.model.materials : nullptr, _e._showTextures ? &b.model.textures : nullptr,
				           &b.pose, &flash, &b.normals);
		}
		return;
	}

	// r40f: Plant 42 root cluster (uEm05)
	if (_room == 0x0f && _rootsVisible && _rootModelLoaded) {
		SceneActorModel model;
		model.mesh = _rootModel.mesh;
		model.materials = _rootModel.materials;
		model.textures = _rootModel.textures;
		for (uint i = 0; i < 4; ++i) {
			const RootStrand &r = _roots[i];
			if (!r.present || r.pose.empty())
				continue;
			if (hasRoomLight)
				drawRoomModelBanded(surface, model, projection, r.position, r.yaw, depth, r.pose, r.normals, lighting, flash);
			else
				drawPlayer(surface, model.mesh, projection, r.position, r.yaw, depth,
				           _e._showTextures ? &model.materials : nullptr, _e._showTextures ? &model.textures : nullptr,
				           &r.pose, &flash, &r.normals);
		}
		return;
	}

	// r40c: Plant 42 Boss (uEm08 core bulb, vines, and petals)
	if (_room == 0x0c && _bossActive && _bossModelsLoaded) {
		for (uint i = 0; i < _bossParts.size(); ++i) {
			const BossPartInstance &part = _bossParts[i];
			if (!part.present || part.pose.empty() || part.modelKind >= 4)
				continue;
			const EnemyModel &em = _bossModels[part.modelKind];
			SceneActorModel model;
			model.mesh = em.mesh;
			model.materials = em.materials;
			model.textures = em.textures;
			if (hasRoomLight)
				drawRoomModelBanded(surface, model, projection, part.position, part.yaw, depth, part.pose, part.normals, lighting, flash);
			else
				drawPlayer(surface, model.mesh, projection, part.position, part.yaw, depth,
				           _e._showTextures ? &model.materials : nullptr, _e._showTextures ? &model.textures : nullptr,
				           &part.pose, &flash, &part.normals);
		}
		return;
	}
}

void ResidencePlantOwner::drawOverlay(Graphics::Surface &screen) const {
	if (!_bookPuzzleOpen)
		return;
	const float uiScale = screen.w / 800.0f;
	const int boxW = int(roundf(520.0f * uiScale));
	const int boxH = int(roundf(150.0f * uiScale));
	const int left = (screen.w - boxW) / 2;
	const int top = screen.h - boxH - int(roundf(36.0f * uiScale));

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
	const uint32 crimson = screen.format.RGBToColor(175, 58, 52);

	_e._dialogFont.drawString(&screen, Common::U32String("REORDER BOOKS"),
	                          left + int(roundf(22.0f * uiScale)),
	                          top + int(roundf(12.0f * uiScale)),
	                          boxW - int(roundf(44.0f * uiScale)), white);

	for (uint i = 0; i < 7; ++i) {
		const uint bookNum = _books[i] + 1;
		const bool isCursor = (_bookCursor == i);
		const bool isSelected = (_bookSelected == int(i));
		const int slotX = left + int(roundf((24.0f + float(i) * 68.0f) * uiScale));
		const int spineW = int(roundf(52.0f * uiScale));
		const int spineTop = top + int(roundf(42.0f * uiScale));
		const int spineH = int(roundf(58.0f * uiScale));

		// Red book spine background with diagonal mural stripe height proportional to bookNum
		screen.fillRect(Common::Rect(slotX, spineTop, slotX + spineW, spineTop + spineH), crimson);
		const int stripeY = spineTop + int(roundf(float(7 - bookNum) * 6.5f * uiScale));
		screen.fillRect(Common::Rect(slotX + 3, stripeY, slotX + spineW - 3, MIN(spineTop + spineH - 2, stripeY + MAX(2, int(roundf(6.0f * uiScale))))),
		                isSelected ? green : (isCursor ? amber : white));

		const Common::String label = isSelected ? Common::String::format("<%u>", bookNum)
		                                        : (isCursor ? Common::String::format("[%u]", bookNum)
		                                                    : Common::String::format(" %u ", bookNum));
		_e._dialogFont.drawString(&screen, Common::U32String(label),
		                          slotX + int(roundf(4.0f * uiScale)),
		                          spineTop + int(roundf(18.0f * uiScale)),
		                          spineW,
		                          isSelected ? green : (isCursor ? amber : white));
	}

	_e._dialogFont.drawString(&screen, Common::U32String("Left/Right: move   Enter: select/swap   Esc: cancel"),
	                          left + int(roundf(22.0f * uiScale)),
	                          top + int(roundf(114.0f * uiScale)),
	                          boxW - int(roundf(44.0f * uiScale)), green);
}

uint ResidencePlantOwner::targetCount() const {
	if (_e._stage != 4)
		return 0;
	if (_room == 0x04)
		return _spiders.size();
	if (_room == 0x0c)
		return (_bossActive && !_bossDying && _bossHealth > 0) ? 1U : 0U;
	return 0;
}

void ResidencePlantOwner::collectTargets(Common::Array<KnifeTarget> &targets, uint baseActor) const {
	if (_e._stage != 4)
		return;
	if (_room == 0x04) {
		for (uint i = 0; i < _spiders.size(); ++i) {
			const SpiderActor &s = _spiders[i];
			if (!s.present || s.health == 0)
				continue;
			KnifeTarget t;
			t.actor = baseActor + i;
			t.position = s.position;
			KnifeCapsule cap;
			cap.bottom = s.position;
			cap.radius = 55.0f;
			cap.height = 70.0f;
			t.capsules.push_back(cap);
			targets.push_back(t);
		}
		return;
	}
	if (_room == 0x0c && _bossActive && !_bossDying && _bossHealth > 0) {
		KnifeTarget t;
		t.actor = baseActor;
		t.position = Math::Vector3d(-15.523f, 220.0f, 123.229f);
		const float bottoms[3] = {35.0f, 175.0f, 325.0f};
		const float heights[3] = {150.0f, 160.0f, 200.0f};
		const float radii[3] = {135.0f, 150.0f, 160.0f};
		for (uint c = 0; c < 3; ++c) {
			KnifeCapsule cap;
			cap.bottom = Math::Vector3d(-15.523f, bottoms[c], 123.229f);
			cap.radius = radii[c];
			cap.height = heights[c];
			t.capsules.push_back(cap);
		}
		targets.push_back(t);
	}
}

bool ResidencePlantOwner::hitTarget(uint relativeIndex, uint weaponClass) {
	auto &e = _e;
	if (e._stage != 4)
		return false;

	if (_room == 0x04) {
		if (relativeIndex >= _spiders.size())
			return false;
		SpiderActor &s = _spiders[relativeIndex];
		if (!s.present || s.health == 0)
			return false;
		const uint dmg = spiderWeaponDamage(weaponClass);
		if (dmg >= s.health) {
			s.health = 0;
			s.actionKind = 5;
			s.motion = 25;
			s.frame = 0.0f;
			s.actionTimer = 45.0f;
			s.spitActive = false;
			e._progress.campaign.set(2, s.persistentBit);
		} else {
			s.health -= dmg;
			if (s.actionKind != 1) {
				s.actionKind = 4;
				s.motion = 14;
				s.frame = 0.0f;
				s.actionTimer = 10.0f;
			}
		}
		poseSpider(s);
		return true;
	}

	if (_room == 0x0c) {
		if (relativeIndex != 0 || !_bossActive || _bossDying || _bossHealth == 0)
			return false;
		uint dmg = plant42BaseWeaponDamage(weaponClass);
		if (_petalsOpen)
			dmg *= 2U;
		if (dmg >= _bossHealth) {
			_bossHealth = 0;
			_bossDying = true;
			_bossDeathTimer = 45.0f;
			_savedCut = e._cameraIndex;
			if (9 < e._cameras.size())
				e.loadBackground(9);
			for (uint i = 0; i < _bossParts.size(); ++i) {
				BossPartInstance &part = _bossParts[i];
				if (part.modelKind == 0)
					part.motion = 2;
				else if (part.modelKind == 1)
					part.motion = 38;
				else if (part.modelKind == 2)
					part.motion = 21;
				else if (part.modelKind == 3)
					part.motion = 15;
				part.frame = 0.0f;
				poseBossPart(part);
			}
			e._progress.campaign.set(2, 163);
			e._progress.campaign.set(1, 62);
			e._events[3].enabled = false;
			e._doors[0].enabled = true;
			spawnHelmetKey();
			if (e._sound)
				e._sound->cabinEncounterSound(1, 0x14, e._status);
		} else {
			_bossHealth -= dmg;
		}
		return true;
	}

	return false;
}

uint ResidencePlantOwner::activeSpiderCount() const {
	uint n = 0;
	for (uint i = 0; i < _spiders.size(); ++i) {
		if (_spiders[i].present && _spiders[i].health > 0)
			++n;
	}
	return n;
}

} // namespace HD
} // namespace Reevengi
