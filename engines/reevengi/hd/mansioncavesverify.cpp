/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/mansionreturn.h"
#include "engines/reevengi/hd/undergroundcaves.h"
#include "engines/reevengi/hd/laboratory.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
#include <cmath>

namespace Reevengi {
namespace HD {

bool ProbeEngine::verifyMansionReturnAndCaves() {
	const auto fail = [&](const char *m) {
		warning("HD Mansion return/caves verify detail: %s (%s)", m, _status.c_str());
		_status = m;
		return false;
	};
	const auto format = Graphics::PixelFormat::createFormatRGBA32();
	initGraphics(kSceneWidth, kSceneHeight, &format);
	_wide = false;
	_paused = _focusPaused = _gameMenuOpen = false;
	_automaticCamera = _automaticMotion = true;
	if (!loadGameFonts())
		return fail("Could not load game fonts");

	const auto captureScene = [&](const Common::String &name) {
		if (!ConfMan.hasKey("hd_transition_capture"))
			return true;
		draw();
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
		return out && Image::writePNG(*out, _scene);
	};
	const auto captureScreen = [&](const Common::String &name) {
		if (!ConfMan.hasKey("hd_transition_capture"))
			return true;
		draw();
		Graphics::Surface *scr = _system->lockScreen();
		if (!scr)
			return false;
		Graphics::Surface copy;
		copy.copyFrom(*scr);
		_system->unlockScreen();
		const bool ok = [&]() {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			return out && Image::writePNG(*out, copy);
		}();
		copy.free();
		return ok;
	};
	const auto dismiss = [&](bool accept) {
		for (uint n = 0; n < 32 && !_dialogPages.empty(); ++n) {
			_dialogRevealAll = true;
			closeDialog(accept);
		}
	};
	const auto findSlot = [&](uint item) -> int {
		for (uint i = 0; i < _progress.inventory.capacity; ++i) {
			if (_progress.inventory.slots[i].item == item)
				return int(i);
		}
		return -1;
	};
	const auto giveFirearm = [&](ProgressState &st, uint item) -> bool {
		if (!loadInventoryIcon(item))
			return false;
		if (!st.inventory.count(item)) {
			if (!st.inventory.add(item, 1, 1))
				return false;
		}
		for (uint i = 0; i < st.inventory.capacity; ++i) {
			if (st.inventory.slots[i].item == item) {
				st.inventory.slots[i].ammunition = firearmCapacity(item);
				break;
			}
		}
		return st.inventory.valid();
	};
	const auto combineTwoItems = [&](uint itemA, uint itemB) -> bool {
		const int slotA = findSlot(itemA);
		const int slotB = findSlot(itemB);
		if (slotA < 0 || slotB < 0)
			return false;
		_inventoryOpen = true;
		_combineSource = -1;
		_inventorySelection = uint(slotA);
		combineInventoryItems();
		_inventorySelection = uint(slotB);
		combineInventoryItems();
		_inventoryOpen = false;
		_combineSource = -1;
		return true;
	};
	const auto placeAtEvent = [&](uint idx) {
		if (idx >= _events.size() || _events[idx].polygon.empty())
			return;
		const RoomEvent &ev = _events[idx];
		Math::Vector3d c(0.f, ev.floor * 50.f, 0.f);
		const float inv = 1.f / float(ev.polygon.size());
		for (uint i = 0; i < ev.polygon.size(); ++i) {
			c.x() += ev.polygon[i].getX() * inv;
			c.z() += ev.polygon[i].getY() * inv;
		}
		const auto snapFloor = [&](Math::Vector3d &p) -> bool {
			float g = c.y();
			if (floorHeight(_collisionMesh, p.x(), p.z(), c.y(), 110.f, 110.f, g)) {
				p.y() = g;
				return true;
			}
			if (floorHeight(_collisionMesh, p.x(), p.z(), _playerPosition.y(), 110.f, 110.f, g)) {
				p.y() = g;
				return true;
			}
			return false;
		};
		const auto reaches = [&](const Math::Vector3d &p, float yw) -> bool {
			if (canReachEvent(ev, p, yw) || canReachWorldPickup(_stage, _room, ev, p, yw))
				return true;
			if ((ev.areaType == 0 || ev.areaType == 3) && insidePolygon(ev.polygon, p.x(), p.z()))
				return true;
			return false;
		};

		bool placed = false;
		Math::Vector3d bestPos = c;
		float bestYaw = 0.f;
		{
			Math::Vector3d p = c;
			if (snapFloor(p)) {
				bestPos = p;
				for (uint dir = 0; dir < 16; ++dir) {
					const float yw = dir * float(M_PI * 0.125);
					if (reaches(p, yw)) {
						bestPos = p;
						bestYaw = yw;
						placed = true;
						break;
					}
				}
			}
		}
		const float radii[5] = {18.f, 28.f, 40.f, 52.f, 64.f};
		for (uint r = 0; r < 5 && !placed; ++r) {
			for (uint dir = 0; dir < 16 && !placed; ++dir) {
				const float ang = dir * float(M_PI * 0.125);
				Math::Vector3d p(c.x() - sinf(ang) * radii[r], c.y(), c.z() - cosf(ang) * radii[r]);
				if (!snapFloor(p))
					continue;
				moveInRoom(_collisionMesh, p, Math::Vector3d());
				const float yw = atan2f(c.x() - p.x(), c.z() - p.z());
				if (reaches(p, yw)) {
					bestPos = p;
					bestYaw = yw;
					placed = true;
				}
			}
		}
		_playerPosition = bestPos;
		_playerYaw = bestYaw;
		if (_automaticCamera) {
			const uint cut = selectCamera(_cameraRegions, _playerPosition, _cameraIndex);
			if (cut != _cameraIndex && cut < _cameras.size())
				loadBackground(cut);
		}
		updatePose();
	};
	const auto aimAndFireAt = [&](const Math::Vector3d &targetPos, uint weaponItem) -> bool {
		if (_progress.equippedWeapon != weaponItem) {
			if (!_progress.equipWeapon(weaponItem) || !selectWeaponBank(weaponItem))
				return false;
		} else if (_activeWeaponBank != weaponItem && !selectWeaponBank(weaponItem)) {
			return false;
		}
		const float dists[4] = {125.f, 90.f, 165.f, 65.f};
		const uint heights[2] = {1, 2};
		for (uint d = 0; d < 4; ++d) {
			for (uint dir = 0; dir < 16; ++dir) {
				const float ang = dir * float(M_PI * 0.125);
				Math::Vector3d p(targetPos.x() - sinf(ang) * dists[d], targetPos.y(), targetPos.z() - cosf(ang) * dists[d]);
				float g = targetPos.y();
				if (!floorHeight(_collisionMesh, p.x(), p.z(), targetPos.y(), 75.f, 95.f, g))
					continue;
				p.y() = g;
				_playerPosition = p;
				_playerYaw = ang;
				if (_automaticCamera) {
					const uint cut = selectCamera(_cameraRegions, _playerPosition, _cameraIndex);
					if (cut != _cameraIndex && cut < _cameras.size())
						loadBackground(cut);
				}
				if (!updatePose())
					continue;
				for (uint h = 0; h < 2; ++h) {
					if (applyHandgunContact(heights[h], _playerPosition, _playerYaw, _playerBonePose))
						return true;
				}
			}
		}
		return false;
	};
	const auto pushAlongSegment = [&](const Math::Vector3d &from, const Math::Vector3d &to, uint steps, float lagDist) {
		const Math::Vector3d seg = to - from;
		const float len = sqrtf(seg.x() * seg.x() + seg.z() * seg.z());
		const Math::Vector3d dir = (len > 0.001f) ? Math::Vector3d(seg.x() / len, 0.f, seg.z() / len) : Math::Vector3d(0.f, 0.f, 1.f);
		const float yaw = atan2f(dir.x(), dir.z());
		for (uint s = 0; s <= steps; ++s) {
			const float t = float(s) / float(MAX<uint>(1, steps));
			Math::Vector3d p = from * (1.f - t) + to * t - dir * lagDist;
			float g = p.y();
			if (floorHeight(_collisionMesh, p.x(), p.z(), p.y(), 60.f, 60.f, g))
				p.y() = g;
			_playerPosition = p;
			_playerYaw = yaw;
			_keys[0] = true;
			updateGameplayStep(33);
			_keys[0] = false;
		}
	};

	// -----------------------------------------------------------------------
	// 1. Courtyard r304 & r301 Adders (uEm02) + Mansion Return Hunters (uEm06)
	// -----------------------------------------------------------------------
	{
		ProgressState p;
		p.startChris();
		p.campaign.set(3, 69); // Helmet Key collected -> Mansion Return active
		if (!giveFirearm(p, 6) || !giveFirearm(p, 11))
			return fail("Could not prepare Shotgun/Magnum for Mansion Return combat");
		p.equipWeapon(6);
		_progress = p;

		// r304 Tree-dropping Adders (uEm02)
		const Math::Vector3d r304Spawn(668.381f, 0.f, 1323.538f);
		if (!loadRoom(3, 4, &r304Spawn, 0, -1.3614f, &p, false))
			return fail("Could not load r304");
		if (!_mansionReturn || _mansionReturn->failed() || _mansionReturn->targetCount() != 4)
			return fail("r304 did not spawn 4 tree-dropping uEm02 Adders");
		placeAtEvent(0);
		for (uint t = 0; t < 40; ++t)
			updateGameplayStep(33);
		Common::Array<KnifeTarget> targets;
		_mansionReturn->collectTargets(targets, 0);
		if (targets.empty())
			return fail("r304 tree-dropping Adder did not drop and wake at AEV 0");
		if (!aimAndFireAt(targets[0].position, 6))
			return fail("Could not shoot awake uEm02 Adder in r304");
		bool adderKilled = false;
		for (uint pid = 610; pid <= 613; ++pid)
			adderKilled |= _progress.campaign.get(2, pid);
		if (!adderKilled)
			return fail("Shooting r304 uEm02 Adder did not record persistent kill");

		// r301 Upper Courtyard Pool Adders (uEm02)
		const ProgressState r301In = _progress;
		const Math::Vector3d r301Spawn(1704.667f, 500.f, -333.650f);
		if (!loadRoom(3, 1, &r301Spawn, 0, -3.0892f, &r301In, false))
			return fail("Could not load r301");
		if (!_mansionReturn || _mansionReturn->failed() || _mansionReturn->targetCount() < 4)
			return fail("r301 did not spawn post-Residence uEm02 Adders");
		for (uint t = 0; t < 15; ++t)
			updateGameplayStep(33);
		targets.clear();
		_mansionReturn->collectTargets(targets, 0);
		if (targets.size() < 4 || !aimAndFireAt(targets[0].position, 6))
			return fail("Could not engage uEm02 Adders in r301");

		// Mansion Return Hunters (uEm06) in r101 + mansion-hunters.png + live weapon kill
		const ProgressState r101In = _progress;
		const Math::Vector3d r101Spawn(-185.558f, 0.f, 0.240f);
		if (!loadRoom(1, 1, &r101Spawn, 5, 0.f, &r101In, false))
			return fail("Could not load r101 for Mansion Return Hunters");
		if (!_mansionReturn || _mansionReturn->failed() || _mansionReturn->targetCount() < 1 || !_enemies.actors.empty())
			return fail("r101 did not replace early zombies with uEm06 Hunters");
		for (uint t = 0; t < 15; ++t)
			updateGameplayStep(33);
		targets.clear();
		_mansionReturn->collectTargets(targets, 0);
		if (targets.empty())
			return fail("r101 uEm06 Hunter target missing");
		const uint liveBefore = targets.size();
		// Position facing Hunter with Shotgun first (wounds/recoils at 460/850 HP), capture PNG, then finish kill
		if (!aimAndFireAt(targets[0].position, 6))
			return fail("Live Shotgun shot did not hit r101 uEm06 Hunter");
		if (!captureScene("mansion-hunters.png"))
			return fail("Failed to capture mansion-hunters.png");
		targets.clear();
		_mansionReturn->collectTargets(targets, 0);
		if (!targets.empty() && !aimAndFireAt(targets[0].position, 11))
			return fail("Live Magnum shot did not finish r101 uEm06 Hunter");
		Common::Array<KnifeTarget> afterKill;
		_mansionReturn->collectTargets(afterKill, 0);
		if (afterKill.size() >= liveBefore)
			return fail("r101 uEm06 Hunter did not die from live weapon combat");
	}

	// -----------------------------------------------------------------------
	// 2. r20c Moving Walls & Statue -> Last Book Vol. 1 (91) -> Eagle Medal (51) -> r21a
	// -----------------------------------------------------------------------
	{
		ProgressState p;
		p.startChris();
		p.campaign.set(3, 69);
		_progress = p;
		const Math::Vector3d r20cSpawn(1648.001f, 400.f, -1251.839f);
		if (!loadRoom(2, 0x0c, &r20cSpawn, 3, -1.5708f, &p, false))
			return fail("Could not load r20c");
		if (!_mansionReturn || _mansionReturn->failed() || _doors.size() < 2 || _doors[1].enabled)
			return fail("r20c did not initialize with sealed r21a grave passage");

		// Push statue from (1425.15, 400, -1282.1) along +Z past AEV 6 trigger into moving-wall corridor (z ~ -810)
		_playerPosition = Math::Vector3d(1425.15f, 400.f, -1345.f);
		_playerYaw = 0.f;
		updatePose();
		for (uint t = 0; t < 340 && _playerPosition.z() < -875.f; ++t) {
			_playerYaw = 0.f;
			_keys[0] = true;
			updateGameplayStep(33);
			_keys[0] = false;
			if (!_progress.health || _mansionReturn->failed())
				return fail("r20c statue push into moving-walls corridor failed");
		}
		// Step outside AEV 12 crush polygon (z < -1117.8) while moving walls finish clamping onto the statue
		_playerPosition = Math::Vector3d(1425.15f, 400.f, -1180.f);
		_playerYaw = 0.f;
		updatePose();
		for (uint t = 0; t < 360; ++t)
			updateGameplayStep(33);
		loadBackground(selectCamera(_cameraRegions, _playerPosition, _cameraIndex));
		updatePose();
		if (!captureScene("r20c-statue-walls.png"))
			return fail("Failed to capture r20c-statue-walls.png");

		// Press back-left wall switch AEV 3 (standing inside AEV 4 so dynamic callback 3->102 is registered)
		_playerPosition = Math::Vector3d(1190.f, 400.f, -535.f);
		_playerYaw = 0.f;
		updatePose();
		for (uint t = 0; t < 3; ++t)
			updateGameplayStep(33);
		interact();
		updateGameplayStep(33);
		if (_dialogPages.empty())
			return fail("r20c moving-wall switch AEV 3 did not prompt");
		dismiss(true);
		// Let switchTask (15 timer units) complete, then step clear of AEV 12 (z > -472.3) while left wall retracts
		for (uint t = 0; t < 18; ++t)
			updateGameplayStep(33);
		_playerPosition = Math::Vector3d(1340.f, 400.f, -430.f);
		_playerYaw = float(M_PI);
		updatePose();
		for (uint t = 0; t < 80; ++t)
			updateGameplayStep(33);
		if (!_progress.health)
			return fail("Player was crushed during r20c wall retraction");

		// Push statue the rest of the way along +Z to z ~ -540, then +X into right alcove AEV 14 -> sets (1, 15)
		_playerPosition = Math::Vector3d(1425.15f, 400.f, -885.f);
		_playerYaw = 0.f;
		updatePose();
		for (uint t = 0; t < 260 && _playerPosition.z() < -605.f; ++t) {
			_playerYaw = 0.f;
			_keys[0] = true;
			updateGameplayStep(33);
			_keys[0] = false;
		}
		_playerPosition = Math::Vector3d(1355.f, 400.f, -540.f);
		_playerYaw = float(M_PI * 0.5);
		updatePose();
		for (uint t = 0; t < 180 && !_progress.campaign.get(1, 15) && !_mansionReturn->busy(); ++t) {
			_playerYaw = float(M_PI * 0.5);
			_keys[0] = true;
			updateGameplayStep(33);
			_keys[0] = false;
		}
		for (uint t = 0; t < 180 && _mansionReturn->busy(); ++t)
			updateGameplayStep(33);
		if (_mansionReturn->failed() || !_progress.campaign.get(1, 15))
			return fail("r20c statue puzzle did not open alcove socket and set (1, 15)");

		// Jump down into grave pit via AEV 0
		_playerPosition = Math::Vector3d(1255.f, 400.f, -373.f);
		_playerYaw = -float(M_PI * 0.5);
		updatePose();
		interact();
		updateGameplayStep(33);
		if (_dialogPages.empty())
			return fail("r20c grave pit jump AEV 0 did not prompt");
		dismiss(true);
		for (uint t = 0; t < 120 && _mansionReturn->busy(); ++t)
			updateGameplayStep(33);
		if (_playerPosition.y() > 50.f)
			return fail("r20c jump task did not land player on lower grave pit floor");

		// Collect Last Book Vol. 1 (item 91) at AEV 2
		placeAtEvent(2);
		interact();
		if (_dialogPages.empty())
			return fail("r20c Last Book Vol. 1 AEV 2 did not prompt pickup");
		dismiss(true);
		if (!_progress.inventory.count(91) || !_progress.campaign.get(3, 34))
			return fail("Last Book Vol. 1 (91) was not collected in r20c");

		// Examine Last Book Vol. 1 (91) -> Eagle Medal (51) via ItemRules::examine
		const int bookSlot = findSlot(91);
		if (bookSlot < 0)
			return fail("Last Book Vol. 1 slot missing");
		_inventoryOpen = true;
		_inventorySelection = uint(bookSlot);
		openItemExamination();
		if (!_examineOpen || _examineModel.item != 91)
			return fail("Could not open Last Book Vol. 1 in item examination");
		for (uint turn = 0; turn < 3; ++turn)
			examinationKey(Common::KEYCODE_LEFT);
		examinationKey(Common::KEYCODE_RETURN);
		for (uint t = 0; t < 40 && _itemTransform != 0; ++t)
			updateItemTransform(100);
		dismiss(true);
		examinationKey(Common::KEYCODE_ESCAPE);
		_inventoryOpen = false;
		if (_progress.inventory.count(91) || _progress.inventory.count(51) != 1)
			return fail("Examining Last Book Vol. 1 (91) did not yield Eagle Medal (51)");

		// Inspect Trevor's grave AEV 1 -> acquires Trevor's Diary (3/500), slides gravestone, sets (1, 14) & unlocks ADR[1] -> r21a
		_playerPosition = Math::Vector3d(742.f, 0.f, -374.8f);
		_playerYaw = -float(M_PI * 0.5);
		updatePose();
		interact();
		updateGameplayStep(33);
		if (_dialogPages.empty())
			return fail("r20c Trevor grave AEV 1 did not display Trevor's Diary");
		dismiss(true);
		for (uint t = 0; t < 8 && _dialogPages.empty() && _mansionReturn->busy(); ++t)
			updateGameplayStep(33);
		if (_dialogPages.empty())
			return fail("r20c gravestone switch prompt did not appear");
		dismiss(true);
		for (uint t = 0; t < 240 && _mansionReturn->busy(); ++t)
			updateGameplayStep(33);
		if (!_progress.campaign.get(3, 500) || !_progress.campaign.get(1, 14) || !_doors[1].enabled)
			return fail("r20c grave inspection did not unlock ADR[1] toward r21a");
		useDoor(-1, 1);
		if (_stage != 2 || _room != 0x1a)
			return fail("r20c grave pit ADR[1] did not enter r21a");
	}

	// -----------------------------------------------------------------------
	// 3. r215 Trophy Room: Light Switch, Cabinet Push & Eagle -> Yellow (74) & Red (72) Gemstones
	// -----------------------------------------------------------------------
	ProgressState chain;
	chain.startChris();
	chain.campaign.set(3, 69);
	chain.campaign.set(1, 15);
	chain.campaign.set(1, 14);
	if (!loadInventoryIcon(51) || !chain.inventory.add(51, 1, 1) || !chain.storeItem(uint(1)))
		return fail("Could not store earned Eagle Medal (51) in ItemBox");
	_progress = chain;
	{
		const Math::Vector3d r215Spawn(138.585f, 1.318f, 151.139f);
		if (!loadRoom(2, 0x15, &r215Spawn, 0, -1.9373f, &chain, false))
			return fail("Could not load r215 Trophy Room");
		if (!_mansionReturn || _mansionReturn->failed())
			return fail("r215 MansionReturnOwner failed");

		// Push both step-cabinets under the buffalo head (AEV 2) and deer head (AEV 3)
		pushAlongSegment(Math::Vector3d(115.1f, 0.f, -268.3f), Math::Vector3d(-19.9f, 0.f, -308.3f), 65, 25.f);
		pushAlongSegment(Math::Vector3d(113.9f, 0.f, 226.3f), Math::Vector3d(-21.1f, 0.f, 266.3f), 65, 25.f);

		// While lights are ON, eagle swoops and blocks gemstone collection
		_playerPosition = Math::Vector3d(-19.9f, 0.f, -250.f);
		_playerYaw = float(M_PI);
		updatePose();
		interact();
		if (_dialogPages.empty() || _progress.inventory.count(74))
			return fail("r215 stuffed eagle did not block gemstone while lights were on");
		dismiss(true);
		for (uint t = 0; t < 15; ++t)
			updateGameplayStep(33);

		// Flip light switch AEV 4 -> lights OFF (1, 260)
		placeAtEvent(4);
		interact();
		if (_dialogPages.empty())
			return fail("r215 light switch AEV 4 did not prompt");
		dismiss(true);
		if (!_progress.campaign.get(1, 260))
			return fail("r215 light switch did not set (1, 260)");

		// Collect Yellow Gemstone (74, 3/420) and Red Gemstone (72, 3/421)
		_playerPosition = Math::Vector3d(-19.9f, 0.f, -250.f);
		_playerYaw = float(M_PI);
		updatePose();
		interact();
		if (_dialogPages.empty())
			return fail("r215 buffalo head did not offer Yellow Gemstone (74) in darkness");
		dismiss(true);
		if (!_progress.inventory.count(74) || !_progress.campaign.get(3, 420))
			return fail("Yellow Gemstone (74) was not collected in r215");

		_playerPosition = Math::Vector3d(-21.1f, 0.f, 210.f);
		_playerYaw = 0.f;
		updatePose();
		interact();
		if (_dialogPages.empty())
			return fail("r215 deer head did not offer Red Gemstone (72) in darkness");
		dismiss(true);
		if (!_progress.inventory.count(72) || !_progress.campaign.get(3, 421))
			return fail("Red Gemstone (72) was not collected in r215");
	}

	// -----------------------------------------------------------------------
	// 4. r111 Red Jewelry Box (102) + Red Gemstone (72) -> Broach (26) -> Emblem Key (63)
	//    -> r119 Lamp Switch + Metal Object (65, 3/428) + Rebecca Scream (1/261) -> r206 Rescue (0, 34)
	// -----------------------------------------------------------------------
	{
		// Store Yellow Gemstone (74) so bag stays clean
		const int ySlot = findSlot(74);
		if (ySlot < 0 || !_progress.storeItem(uint(ySlot)))
			return fail("Could not store Yellow Gemstone (74)");

		const ProgressState r111In = _progress;
		const Math::Vector3d r111Spawn(-426.332f, 0.f, -412.623f);
		if (!loadRoom(1, 0x11, &r111Spawn, 8, 1.5708f, &r111In, false))
			return fail("Could not load r111 Mirror Room");
		placeAtEvent(4);
		interact();
		if (_dialogPages.empty())
			return fail("r111 Red Jewelry Box AEV 4 did not prompt pickup");
		dismiss(true);
		if (!_progress.inventory.count(102) || !_progress.campaign.get(3, 424))
			return fail("Red Jewelry Box (102) was not collected in r111");

		// Combine Red Jewelry Box (102) + Red Gemstone (72) -> Broach (26)
		if (!combineTwoItems(102, 72) || _progress.inventory.count(26) != 1 || _progress.inventory.count(102) || _progress.inventory.count(72))
			return fail("Combining Red Jewelry Box (102) + Red Gemstone (72) did not produce Broach (26)");

		// Examine Broach (26) -> Emblem Key (63)
		const int broachSlot = findSlot(26);
		if (broachSlot < 0)
			return fail("Broach (26) slot missing");
		_inventoryOpen = true;
		_inventorySelection = uint(broachSlot);
		openItemExamination();
		if (!_examineOpen || _examineModel.item != 26)
			return fail("Could not open Broach (26) examination");
		examinationKey(Common::KEYCODE_RETURN);
		if (_dialogPages.empty())
			return fail("Examining Broach (26) did not prompt transformation");
		dismiss(true);
		examinationKey(Common::KEYCODE_ESCAPE);
		_inventoryOpen = false;
		if (_progress.inventory.count(63) != 1 || _progress.inventory.count(26))
			return fail("Examining Broach (26) did not yield Emblem Key (63)");
		if (_itemRules.door(12, 3, _progress).action != kDoorUnlock)
			return fail("Emblem Key (63) did not authorize Spencer's Study lock (key 12, page 3)");

		// Store Emblem Key (63) after verification and enter r119 Spencer's Study
		const int ekSlot = findSlot(63);
		if (ekSlot >= 0)
			_progress.storeItem(uint(ekSlot));
		const ProgressState r119In = _progress;
		const Math::Vector3d r119Spawn(5.235f, 0.f, 137.682f);
		if (!loadRoom(1, 0x19, &r119Spawn, 0, -3.1121f, &r119In, false))
			return fail("Could not load r119 Spencer's Study");
		placeAtEvent(1);
		interact();
		if (_dialogPages.empty())
			return fail("r119 desk lamp switch AEV 1 did not respond");
		dismiss(true);
		if (!_progress.campaign.get(4, 0x47))
			return fail("r119 desk lamp switch did not set (4, 0x47)");

		// Take Metal Object (65, 3/428) at AEV 4 -> triggers Chris Rebecca scream (1, 261)
		placeAtEvent(4);
		interact();
		if (_dialogPages.empty())
			return fail("r119 Metal Object AEV 4 did not prompt pickup");
		dismiss(true);
		if (!_progress.inventory.count(65) || !_progress.campaign.get(3, 428))
			return fail("Metal Object (65, 3/428) was not collected in r119");
		updateGameplayStep(33);
		if (!_progress.campaign.get(1, 261))
			return fail("Collecting Metal Object (65) as Chris in r119 did not trigger Rebecca scream (1, 261)");

		// Enter r206 and defeat all Hunters to rescue Rebecca -> sets (0, 34)
		if (!giveFirearm(_progress, 11))
			return fail("Could not arm Magnum for r206 Rebecca rescue");
		const ProgressState r206In = _progress;
		const Math::Vector3d r206Spawn(-179.528f, 1.364f, 341.215f);
		if (!loadRoom(2, 6, &r206Spawn, 0, 3.1416f, &r206In, false))
			return fail("Could not load r206 for Rebecca Hunter rescue");
		if (!_mansionReturn || _mansionReturn->failed() || _mansionReturn->targetCount() < 1)
			return fail("r206 did not spawn uEm06 Hunter threatening Rebecca");
		for (uint guard = 0; guard < 8; ++guard) {
			Common::Array<KnifeTarget> targets;
			_mansionReturn->collectTargets(targets, 0);
			if (targets.empty())
				break;
			if (!aimAndFireAt(targets[0].position, 11))
				return fail("Could not shoot uEm06 Hunter in r206");
		}
		if (!_progress.campaign.get(0, 34) || _progress.campaign.get(1, 261))
			return fail("Defeating r206 Hunters did not rescue Rebecca (0, 34)");

		// Store Metal Object (65) in ItemBox until catacombs Stone Ring combination
		const int moSlot = findSlot(65);
		if (moSlot < 0 || !_progress.storeItem(uint(moSlot)))
			return fail("Could not store Metal Object (65) in ItemBox");
	}

	// -----------------------------------------------------------------------
	// 5. r21a..r219 Basement Web Spinners (uEm20), Map, r21b Power (1, 34),
	//    r219 Battery (67), r212 Grenade Launcher (7, 3/443) + Forest (uEm13, 2/658)
	// -----------------------------------------------------------------------
	{
		const ProgressState r21aIn = _progress;
		const Math::Vector3d r21aSpawn(675.247f, 0.f, -377.096f);
		if (!loadRoom(2, 0x1a, &r21aSpawn, 0, 0.f, &r21aIn, false))
			return fail("Could not load r21a");
		if (!_mansionReturn || _mansionReturn->failed() || _mansionReturn->targetCount() != 2)
			return fail("r21a did not spawn 2 uEm20 Basement Web Spinners");
		Common::Array<KnifeTarget> spiders;
		_mansionReturn->collectTargets(spiders, 0);
		if (spiders.size() != 2 || !aimAndFireAt(spiders[0].position, 11))
			return fail("Could not defeat uEm20 Web Spinner in r21a");

		// Collect Mansion B1 Map at AEV 2
		placeAtEvent(2);
		interact();
		if (_dialogPages.empty())
			return fail("r21a Mansion B1 Map AEV 2 did not prompt");
		dismiss(true);
		dismiss(true);
		if (!_progress.campaign.get(3, 467))
			return fail("Mansion B1 Map (3/467) was not acquired in r21a");

		// r21b Elevator Power Switch AEV 0 -> (1, 34)
		const ProgressState r21bIn = _progress;
		const Math::Vector3d r21bSpawn(-754.842f, 15.663f, 407.919f);
		if (!loadRoom(2, 0x1b, &r21bSpawn, 0, -1.5708f, &r21bIn, false))
			return fail("Could not load r21b");
		placeAtEvent(0);
		interact();
		if (_dialogPages.empty())
			return fail("r21b elevator power panel AEV 0 did not prompt");
		dismiss(true);
		dismiss(true);
		if (!_progress.campaign.get(1, 34))
			return fail("r21b elevator power switch did not set (1, 34)");

		// r219 Battery (67, 3/439) at AEV 0
		const ProgressState r219In = _progress;
		const Math::Vector3d r219Spawn(-311.973f, 0.508f, 88.486f);
		if (!loadRoom(2, 0x19, &r219Spawn, 0, -1.5184f, &r219In, false))
			return fail("Could not load r219");
		placeAtEvent(0);
		interact();
		if (_dialogPages.empty())
			return fail("r219 Battery AEV 0 did not prompt pickup");
		dismiss(true);
		if (!_progress.inventory.count(67) || !_progress.campaign.get(3, 439))
			return fail("Battery (67) was not collected in r219");

		// r212 Grenade Launcher (7, 3/443) + Forest Speyer zombie (uEm13, 2/658)
		const ProgressState r212In = _progress;
		const Math::Vector3d r212Spawn(-1306.475f, 400.f, 181.239f);
		if (!loadRoom(2, 0x12, &r212Spawn, 0, 2.4086f, &r212In, false))
			return fail("Could not load r212 Forest Balcony");
		if (!_mansionReturn || _mansionReturn->failed() || _mansionReturn->targetCount() != 1)
			return fail("r212 did not spawn dormant uEm13 Forest zombie");

		// Approach AEV 11 from (675, 300, 320) facing AEV 11 (641.6, 300, 350), clear of AEV 0 corpse text
		Math::Vector3d glApproach(672.f, 300.f, 322.f);
		float glFloor = 300.f;
		if (floorHeight(_collisionMesh, glApproach.x(), glApproach.z(), 300.f, 80.f, 80.f, glFloor))
			glApproach.y() = glFloor;
		_playerPosition = glApproach;
		_playerYaw = atan2f(641.6f - glApproach.x(), 350.f - glApproach.z());
		if (!canReachWorldPickup(2, 0x12, _events[11], _playerPosition, _playerYaw))
			placeAtEvent(11);
		updatePose();
		interact();
		if (_dialogPages.empty())
			return fail("r212 Grenade Launcher AEV 11 did not prompt pickup");
		dismiss(true);
		if (!_progress.inventory.count(7) || !_progress.campaign.get(3, 443))
			return fail("Grenade Launcher (7, 3/443) was not collected in r212");

		// Taking Grenade Launcher wakes Forest (uEm13) -> defeat him with Grenade Launcher (7) -> (2, 658)
		updateGameplayStep(33);
		Common::Array<KnifeTarget> forestTargets;
		_mansionReturn->collectTargets(forestTargets, 0);
		if (forestTargets.size() != 1)
			return fail("uEm13 Forest zombie did not wake after collecting Grenade Launcher");
		if (!aimAndFireAt(forestTargets[0].position, 7) || !_progress.campaign.get(2, 658))
			return fail("Grenade Launcher (7) did not defeat uEm13 Forest zombie (2, 658)");

		const int glSlot = findSlot(7);
		if (glSlot >= 0)
			_progress.storeItem(uint(glSlot));
	}

	// -----------------------------------------------------------------------
	// 6. r302 <-> r300 Second Courtyard Battery (67) -> (1, 45) & Lift + r302 ADR[3] -> r307 (1/44 false)
	// -----------------------------------------------------------------------
	{
		_progress.campaign.set(1, 44, true); // Upper pool drained -> waterfall blocks ADR[3]
		const ProgressState r302In = _progress;
		const Math::Vector3d r302Spawn(-744.348f, 50.f, -143.196f);
		if (!loadRoom(3, 2, &r302Spawn, 5, 1.5708f, &r302In, false))
			return fail("Could not load r302");
		if (_doors.size() != 4 || _doors[1].enabled || _doors[3].enabled)
			return fail("r302 initial battery lift / flowing-waterfall door gates differ");

		// Install Battery (67) into AEV 1 -> sets (1, 45) & enables lift ADR[1] -> r300
		placeAtEvent(1);
		if (!useResidenceRoomsItem(67))
			return fail("Installing Battery (67) in r302 AEV 1 was refused");
		dismiss(true);
		if (!_progress.campaign.get(1, 45) || _progress.inventory.count(67) || !_doors[1].enabled)
			return fail("Battery (67) installation did not set (1, 45) and enable r300 lift");

		// Ride lift up to r300 and back down to r302
		placeAtEvent(5);
		interact();
		if (_dialogPages.empty())
			return fail("r302 lift AEV 5 did not prompt ride up to r300");
		dismiss(true);
		if (_stage != 3 || _room != 0)
			return fail("r302 battery lift did not ascend into r300");

		placeAtEvent(0);
		interact();
		if (_dialogPages.empty())
			return fail("r300 lift AEV 0 did not prompt ride down to r302");
		dismiss(true);
		if (_stage != 3 || _room != 2)
			return fail("r300 battery lift did not descend back into r302");

		// Refilled upper pool (1/44 == false) stops waterfall, unlocking r302 ADR[3] -> r307
		_progress.campaign.set(1, 44, false);
		const ProgressState r302Dry = _progress;
		if (!loadRoom(3, 2, &r302Spawn, 5, 1.5708f, &r302Dry, false))
			return fail("Could not reload r302 with dry waterfall");
		if (!_doors[3].enabled || _doors[3].stage != 3 || _doors[3].room != 7)
			return fail("Clearing (1, 44) did not open r302 ADR[3] -> r307");
		useDoor(-1, 3);
		if (_stage != 3 || _room != 7 || !_undergroundCaves || _undergroundCaves->failed())
			return fail("r302 ADR[3] did not enter r307 Underground Caves");
	}

	// -----------------------------------------------------------------------
	// 7. r307..r30f & r306 Underground Caves: Enrico Hex Crank (61), Boulders,
	//    Black Tiger (uEm21), Flamethrower (12), Goddess Statue -> Cylinder (123),
	//    r309 Shaft (122) + Combine -> 124 + Examine + 4-2-3-1 Roman Keypad
	// -----------------------------------------------------------------------
	{
		// r30a Enrico cutscene + Hex Crank (61, 3/456)
		const ProgressState r30aIn = _progress;
		const Math::Vector3d r30aSpawn(114.443f, 0.f, 71.677f);
		if (!loadRoom(3, 0x0a, &r30aSpawn, 0, -0.0524f, &r30aIn, false))
			return fail("Could not load r30a");
		updateGameplayStep(33);
		if (_dialogPages.empty() || !_progress.campaign.get(1, 274))
			return fail("r30a Enrico scene did not trigger on entry");
		dismiss(true);
		placeAtEvent(3);
		interact();
		if (_dialogPages.empty())
			return fail("r30a Enrico corpse AEV 3 did not offer Hex Crank (61)");
		dismiss(true);
		dismiss(true);
		if (!_progress.inventory.count(61) || !_progress.campaign.get(3, 456))
			return fail("Hex Crank (61, 3/456) was not collected in r30a");

		// r307 Hex Crank wall rotation at AEV 0 -> unlocks ADR[2] -> r30b
		const ProgressState r307In = _progress;
		const Math::Vector3d r307Spawn(92.421f, -11.3f, -108.f);
		if (!loadRoom(3, 7, &r307Spawn, 0, 2.8798f, &r307In, false))
			return fail("Could not load r307");
		if (_doors[2].enabled)
			return fail("r307 rotating wall passage to r30b started open before Hex Crank");
		placeAtEvent(0);
		if (!useResidenceRoomsItem(61))
			return fail("Using Hex Crank (61) in r307 AEV 0 failed");
		dismiss(true);
		if (!_progress.campaign.get(1, 270) || !_doors[2].enabled)
			return fail("r307 Hex Crank did not rotate wall open and enable ADR[2] -> r30b");

		// r30b Flamethrower (12) bracket AEV 0 + rolling boulder AEV 3 -> unlocks ADR[0] -> r30c
		const ProgressState r30bIn = _progress;
		const Math::Vector3d r30bSpawn(-125.143f, 0.f, -227.477f);
		if (!loadRoom(3, 0x0b, &r30bSpawn, 0, 0.f, &r30bIn, false))
			return fail("Could not load r30b");
		if (_doors[0].enabled || !_doors[1].enabled)
			return fail("r30b initial door state differs");
		placeAtEvent(0);
		interact();
		if (_dialogPages.empty())
			return fail("r30b Flamethrower bracket AEV 0 did not prompt");
		dismiss(true);
		dismiss(true);
		if (!_progress.inventory.count(12) || !_progress.campaign.get(1, 276) || _doors[1].enabled)
			return fail("Taking Flamethrower (12) in r30b did not lock r307 return door");

		placeAtEvent(3);
		updateGameplayStep(33);
		if (!_undergroundCaves->busy())
			return fail("r30b boulder trigger AEV 3 did not start rolling boulder");
		for (uint t = 0; t < 120 && _undergroundCaves->busy(); ++t)
			updateGameplayStep(33);
		if (_undergroundCaves->busy() || !_progress.campaign.get(1, 277) || !_doors[0].enabled)
			return fail("r30b rolling boulder did not finish and unlock ADR[0] -> r30c");

		// r30c Black Tiger (uEm21) live boss fight (r30c-black-tiger.png) + clearing door webs
		const ProgressState r30cIn = _progress;
		const Math::Vector3d r30cSpawn(-10.605f, -1.151f, -327.784f);
		if (!loadRoom(3, 0x0c, &r30cSpawn, 0, 0.1047f, &r30cIn, false))
			return fail("Could not load r30c Black Tiger cavern");
		if (!_undergroundCaves || _undergroundCaves->failed() || _doors[1].enabled || _undergroundCaves->targetCount() != 4)
			return fail("r30c did not spawn Black Tiger, 2 Web Spinners, and webbed door");
		for (uint t = 0; t < 15; ++t)
			updateGameplayStep(33);
		Common::Array<KnifeTarget> caveTargets;
		_undergroundCaves->collectTargets(caveTargets, 0);
		if (caveTargets.empty())
			return fail("r30c Black Tiger target missing");
		// Hit Black Tiger once with Flamethrower (12), capture boss fight PNG, then finish boss live
		if (!aimAndFireAt(caveTargets[0].position, 12))
			return fail("Flamethrower (12) did not hit Black Tiger in r30c");
		if (!captureScene("r30c-black-tiger.png"))
			return fail("Failed to capture r30c-black-tiger.png");
		for (uint shot = 0; shot < 6 && !_progress.campaign.get(2, 666); ++shot) {
			caveTargets.clear();
			_undergroundCaves->collectTargets(caveTargets, 0);
			if (caveTargets.empty() || !aimAndFireAt(caveTargets[0].position, 11))
				return fail("Live combat failed to finish Black Tiger boss in r30c");
		}
		if (!_progress.campaign.get(2, 666) || !_progress.campaign.get(2, 164))
			return fail("Defeating Black Tiger in r30c did not set persistent boss flags (2, 164 / 666)");

		// Burn spider webs off ADR[1] -> r30d using Flamethrower (12)
		placeAtEvent(1);
		if (!useResidenceRoomsItem(12) || !_progress.campaign.get(1, 278) || !_doors[1].enabled)
			return fail("Flamethrower (12) did not clear r30c door webs and unlock r30d");

		// r30d Courtyard B1 Map (305) + mounting Flamethrower (12) on hook AEV 1
		const ProgressState r30dIn = _progress;
		const Math::Vector3d r30dSpawn(-388.133f, 0.f, 1716.319f);
		if (!loadRoom(3, 0x0d, &r30dSpawn, 1, 0.f, &r30dIn, false))
			return fail("Could not load r30d");
		if (_doors[1].enabled)
			return fail("r30d exit to r30f started unlocked before mounting Flamethrower");
		placeAtEvent(3);
		interact();
		if (_dialogPages.empty())
			return fail("r30d Courtyard B1 Map AEV 3 did not prompt");
		dismiss(true);
		dismiss(true);
		if (!_progress.campaign.get(3, 469))
			return fail("Courtyard B1 Map (305, 3/469) was not collected in r30d");

		placeAtEvent(1);
		if (!useResidenceRoomsItem(12))
			return fail("Mounting Flamethrower (12) on r30d hook AEV 1 failed");
		dismiss(true);
		if (!_progress.campaign.get(1, 279) || _progress.inventory.count(12) || !_doors[1].enabled)
			return fail("Mounting Flamethrower (12) in r30d did not unlock ADR[1] -> r30f");

		// r30f Hex Crank turntable x3 + rolling boulder 2 -> unlocks ADR[1] -> r306
		const ProgressState r30fIn = _progress;
		const Math::Vector3d r30fSpawn(631.040f, -0.568f, 420.960f);
		if (!loadRoom(3, 0x0f, &r30fSpawn, 0, -1.5708f, &r30fIn, false))
			return fail("Could not load r30f");
		if (_doors[1].enabled)
			return fail("r30f passage to r306 started open before boulder 2");
		placeAtEvent(1);
		for (uint turn = 0; turn < 3; ++turn) {
			if (!useResidenceRoomsItem(61))
				return fail("Using Hex Crank (61) on r30f turntable AEV 1 failed");
			dismiss(true);
		}
		if (!_progress.campaign.get(1, 280) || !_progress.campaign.get(1, 281))
			return fail("r30f turntable did not reach 3/3 aligned dodge recess state");

		placeAtEvent(3);
		updateGameplayStep(33);
		if (!_undergroundCaves->busy())
			return fail("r30f boulder trigger AEV 3 did not start rolling boulder");
		_playerPosition = Math::Vector3d(61.3f, 0.f, 130.f);
		updatePose();
		const uint hpSafe = _progress.health;
		for (uint t = 0; t < 120 && _undergroundCaves->busy(); ++t)
			updateGameplayStep(33);
		if (_undergroundCaves->busy() || _progress.health != hpSafe || !_progress.campaign.get(1, 282) || !_doors[1].enabled)
			return fail("r30f aligned recess dodge or boulder smash into r306 failed");

		// r306 Goddess Statue puzzle -> Cylinder (123, 3/459)
		const ProgressState r306In = _progress;
		const Math::Vector3d r306Spawn(218.886f, 0.731f, -254.240f);
		if (!loadRoom(3, 6, &r306Spawn, 0, -1.3090f, &r306In, false))
			return fail("Could not load r306 Goddess Statue room");
		if (_events[5].enabled)
			return fail("r306 Cylinder niche AEV 5 started unlocked");
		placeAtEvent(3);
		if (!useResidenceRoomsItem(61))
			return fail("Using Hex Crank (61) in r306 AEV 3 failed");
		dismiss(true);

		// Push Goddess Statue onto turntable (-1.1, 0, 2.5) and into alcove (-105.6, 0, 314.5)
		pushAlongSegment(Math::Vector3d(123.5f, 0.f, -5.8f), Math::Vector3d(-1.1f, 0.f, 2.5f), 60, 24.f);
		pushAlongSegment(Math::Vector3d(-1.1f, 0.f, 2.5f), Math::Vector3d(-105.6f, 0.f, 314.5f), 145, 24.f);
		if (!_progress.campaign.get(1, 283) || !_events[5].enabled)
			return fail("r306 Goddess Statue puzzle did not open Cylinder niche AEV 5");

		placeAtEvent(5);
		interact();
		if (_dialogPages.empty())
			return fail("r306 Cylinder AEV 5 did not prompt pickup");
		dismiss(true);
		if (!_progress.inventory.count(123) || !_progress.campaign.get(3, 459))
			return fail("Cylinder (123) was not collected in r306");

		// Store Hex Crank (61) to keep slot free for Shaft (122) in r309
		const int crankSlot = findSlot(61);
		if (crankSlot >= 0)
			_progress.storeItem(uint(crankSlot));

		// r309 Shaft (122, 3/452) + Combine 122+123 -> 124 + Examine (IV-II-III-I) + 4-2-3-1 Roman Keypad
		const ProgressState r309In = _progress;
		const Math::Vector3d r309Spawn(-439.651f, 0.f, -387.826f);
		if (!loadRoom(3, 9, &r309Spawn, 0, 1.5708f, &r309In, false))
			return fail("Could not load r309 Elevator Power Hub");
		if (_doors[1].enabled)
			return fail("r309 freight elevator to r316 started powered");
		placeAtEvent(4);
		interact();
		if (_dialogPages.empty())
			return fail("r309 panel AEV 4 did not offer Shaft (122)");
		dismiss(true);
		dismiss(true);
		if (!_progress.inventory.count(122) || !_progress.campaign.get(3, 452))
			return fail("Shaft (122, 3/452) was not collected in r309");

		if (!combineTwoItems(122, 123) || _progress.inventory.count(124) != 1 || _progress.inventory.count(122) || _progress.inventory.count(123))
			return fail("Combining Shaft (122) + Cylinder (123) did not yield Cylinder Shaft (124)");

		// Examine Cylinder Shaft (124) -> reveals IV - II - III - I
		const int csSlot = findSlot(124);
		if (csSlot < 0)
			return fail("Cylinder Shaft (124) slot missing");
		_inventoryOpen = true;
		_inventorySelection = uint(csSlot);
		openItemExamination();
		if (!_examineOpen || _examineModel.item != 124)
			return fail("Could not open Cylinder Shaft (124) examination");
		examinationKey(Common::KEYCODE_RETURN);
		if (!_examineNotice.contains("IV - II - III - I"))
			return fail("Examining Cylinder Shaft (124) did not reveal IV - II - III - I");
		examinationKey(Common::KEYCODE_ESCAPE);
		_inventoryOpen = false;

		// Insert Cylinder Shaft (124) into panel AEV 4 & enter 4 - 2 - 3 - 1 on Roman keypad
		placeAtEvent(4);
		if (!useResidenceRoomsItem(124) || !_progress.campaign.get(1, 271) || !_undergroundCaves->busy())
			return fail("Inserting Cylinder Shaft (124) did not open r309 Roman numeral keypad");
		uint32 last = _system->getMillis();
		const auto sendKey = [&](Common::KeyCode code) {
			Common::Event ev;
			ev.type = Common::EVENT_KEYDOWN;
			ev.kbd.keycode = code;
			handleInputEvent(ev, last);
			ev.type = Common::EVENT_KEYUP;
			handleInputEvent(ev, last);
		};
		sendKey(Common::KEYCODE_4);
		sendKey(Common::KEYCODE_2);
		sendKey(Common::KEYCODE_3);
		if (!captureScreen("r309-roman-keypad.png"))
			return fail("Failed to capture r309-roman-keypad.png");
		sendKey(Common::KEYCODE_1);
		if (_undergroundCaves->busy() || !_progress.campaign.get(1, 272) || !_doors[1].enabled)
			return fail("Entering 4-2-3-1 on r309 Roman keypad did not restore elevator power");
		dismiss(true);

		// Ride freight elevator AEV 0 down into r316
		placeAtEvent(0);
		interact();
		if (_dialogPages.empty())
			return fail("r309 freight elevator AEV 0 did not prompt descent");
		dismiss(true);
		if (_stage != 3 || _room != 0x16)
			return fail("r309 freight elevator did not descend into r316");
	}

	// -----------------------------------------------------------------------
	// 8. r316..r319 Lisa Catacombs: r318->r316 Crate & Compactor -> Broken Flamethrower (107)
	//    -> r317 Timed Lever + Hook + Invincible Lisa (uEm0a) -> r319 Jewelry Box (99) -> 64 + 65 -> 53
	// -----------------------------------------------------------------------
	{
		// r318 Crate push onto conveyor lift + switch AEV 0
		const ProgressState r318In = _progress;
		const Math::Vector3d r318Spawn(1141.296f, 200.f, -90.310f);
		if (!loadRoom(3, 0x18, &r318Spawn, 0, 1.5708f, &r318In, false))
			return fail("Could not load r318");
		pushAlongSegment(Math::Vector3d(1818.7f, 200.f, 419.5f), Math::Vector3d(1973.7f, 200.f, 539.5f), 90, 24.f);
		placeAtEvent(0);
		interact();
		if (_dialogPages.empty())
			return fail("r318 conveyor switch AEV 0 did not prompt");
		dismiss(true);
		dismiss(true);
		if (!_progress.campaign.get(1, 284))
			return fail("r318 crate conveyor did not transport crate to r316");

		// r316 Ladder down, push crate into compactor, crush crate -> Broken Flamethrower (107)
		const ProgressState r316In = _progress;
		const Math::Vector3d r316Spawn(-72.289f, 700.f, 0.119f);
		if (!loadRoom(3, 0x16, &r316Spawn, 0, -3.1416f, &r316In, false))
			return fail("Could not load r316");
		placeAtEvent(0);
		interact();
		if (fabsf(_playerPosition.y() - 100.f) > 35.f)
			return fail("r316 ladder AEV 0 did not descend to lower catacomb floor");
		pushAlongSegment(Math::Vector3d(-51.7f, 100.f, 510.7f), Math::Vector3d(43.3f, 100.f, 330.7f), 95, 24.f);
		placeAtEvent(3);
		interact();
		if (_dialogPages.empty())
			return fail("r316 compactor switch AEV 3 did not prompt");
		dismiss(true);
		dismiss(true);
		if (!_progress.campaign.get(1, 285) || !_events[4].enabled)
			return fail("r316 compactor did not crush crate and expose Broken Flamethrower AEV 4");

		placeAtEvent(4);
		interact();
		if (_dialogPages.empty())
			return fail("r316 Broken Flamethrower AEV 4 did not prompt pickup");
		dismiss(true);
		if (!_progress.inventory.count(107) || !_progress.campaign.get(3, 461))
			return fail("Broken Flamethrower (107) was not collected in r316");

		// r317 Invincible Lisa (uEm0a) encounter (r317-lisa-catacombs.png) + timed lever AEV 6 + hook AEV 1
		const ProgressState r317In = _progress;
		const Math::Vector3d r317Spawn(936.293f, 300.f, -107.965f);
		if (!loadRoom(3, 0x17, &r317Spawn, 12, -1.5708f, &r317In, false))
			return fail("Could not load r317 Lisa catacombs");
		if (!_undergroundCaves || _undergroundCaves->failed() || _doors[1].enabled || _undergroundCaves->targetCount() < 2)
			return fail("r317 did not spawn stalking uEm0a Lisa and seal r319 door");
		for (uint t = 0; t < 18; ++t)
			updateGameplayStep(33);
		Common::Array<KnifeTarget> lisaTargets;
		_undergroundCaves->collectTargets(lisaTargets, 0);
		if (lisaTargets.empty())
			return fail("r317 Lisa target missing");
		if (!aimAndFireAt(lisaTargets[0].position, 11))
			return fail("Could not hit uEm0a Lisa in r317");
		if (!captureScene("r317-lisa-catacombs.png"))
			return fail("Failed to capture r317-lisa-catacombs.png");
		// Verify Lisa's invulnerability across 5 heavy Magnum shots (6250 > 5000 HP)
		for (uint shot = 0; shot < 4; ++shot) {
			lisaTargets.clear();
			_undergroundCaves->collectTargets(lisaTargets, 0);
			if (lisaTargets.empty() || !aimAndFireAt(lisaTargets[0].position, 11))
				return fail("uEm0a Lisa disappeared instead of surviving heavy weapon stun");
		}
		lisaTargets.clear();
		_undergroundCaves->collectTargets(lisaTargets, 0);
		if (lisaTargets.empty() || lisaTargets[0].actor != 0)
			return fail("Invulnerable uEm0a Lisa died in r317 catacombs");

		// Pull timed lever AEV 6, then mount Broken Flamethrower (107) on hook AEV 1 -> unlocks r319
		placeAtEvent(6);
		interact();
		if (_dialogPages.empty())
			return fail("r317 timed lever AEV 6 did not prompt");
		dismiss(true);
		placeAtEvent(1);
		if (!useResidenceRoomsItem(107))
			return fail("Mounting Broken Flamethrower (107) on raised r317 hook failed");
		dismiss(true);
		if (!_progress.campaign.get(1, 286) || _progress.inventory.count(107) || !_doors[1].enabled)
			return fail("Mounting Broken Flamethrower (107) in r317 did not unlock ADR[1] -> r319");

		// Retrieve Metal Object (65) from ItemBox before entering r319
		int boxMo = -1;
		for (uint i = 0; i < ItemBox::kSlots; ++i) {
			if (_progress.itemBox.slots[i].item == 65) {
				boxMo = int(i);
				break;
			}
		}
		if (boxMo < 0 || !_progress.retrieveItem(uint(boxMo)))
			return fail("Could not retrieve Metal Object (65) from ItemBox");

		// r319 Jewelry Box (99) -> Examine yields Stone Ring (64) -> Combine 64 + 65 -> 53
		const ProgressState r319In = _progress;
		const Math::Vector3d r319Spawn(-604.779f, 240.752f, -814.759f);
		if (!loadRoom(3, 0x19, &r319Spawn, 0, -3.1416f, &r319In, false))
			return fail("Could not load r319");
		placeAtEvent(3);
		interact();
		if (_dialogPages.empty())
			return fail("r319 Jewelry Box AEV 3 did not prompt pickup");
		dismiss(true);
		if (!_progress.inventory.count(99) || !_progress.campaign.get(3, 462))
			return fail("Jewelry Box (99) was not collected in r319");

		const int jbSlot = findSlot(99);
		if (jbSlot < 0)
			return fail("Jewelry Box (99) slot missing");
		_inventoryOpen = true;
		_inventorySelection = uint(jbSlot);
		openItemExamination();
		if (!_examineOpen || _examineModel.item != 99)
			return fail("Could not open Jewelry Box (99) examination");
		examinationKey(Common::KEYCODE_RETURN);
		examinationKey(Common::KEYCODE_ESCAPE);
		_inventoryOpen = false;
		if (_progress.inventory.count(64) != 1 || _progress.inventory.count(99) || !_progress.campaign.get(3, 496))
			return fail("Examining Jewelry Box (99) did not yield Stone Ring (64)");

		if (!combineTwoItems(64, 65) || _progress.inventory.count(53) != 1 || _progress.inventory.count(64) || _progress.inventory.count(65))
			return fail("Combining Stone Ring (64) + Metal Object (65) did not produce Stone & Metal Object (53)");
	}

	// -----------------------------------------------------------------------
	// 9. r106 Rear Gate (2x 53) -> r31a -> r315 Lisa Altar Boss (BOTH Barry Gun
	//    Branches + 4 Pillars) -> r305 Fountain (Wolf 52 + Eagle 51) -> r500 Lab
	// -----------------------------------------------------------------------
	{
		// Retrieve earned Eagle Medal (51) from ItemBox, add Wolf Medal (52) & first Mansion Stone & Metal Object (53)
		int boxEagle = -1;
		for (uint i = 0; i < ItemBox::kSlots; ++i) {
			if (_progress.itemBox.slots[i].item == 51) {
				boxEagle = int(i);
				break;
			}
		}
		if (boxEagle < 0 || !_progress.retrieveItem(uint(boxEagle)))
			return fail("Could not retrieve earned Eagle Medal (51) from ItemBox");
		// Free weapon slots so Chris's 6-slot bag holds 2x 53 + 51 + 52 cleanly
		for (uint w : {6U, 11U}) {
			const int ws = findSlot(w);
			if (ws >= 0) {
				if (_progress.equippedWeapon == w)
					_progress.equipWeapon(0);
				_progress.storeItem(uint(ws));
			}
		}
		if (!loadInventoryIcon(52) || !loadInventoryIcon(53) ||
		    !_progress.inventory.add(53, 1, 1) || !_progress.inventory.add(52, 1, 1) ||
		    _progress.inventory.count(53) != 2 || _progress.inventory.count(51) != 1 || _progress.inventory.count(52) != 1)
			return fail("Could not prepare 2x Stone & Metal Object (53) + Wolf/Eagle Medals");

		// r106 Main Hall rear stairway gate: place 2x Stone & Metal Object (53) on AEV 26 -> unlocks ADR[7] -> r31a
		const ProgressState r106In = _progress;
		const Math::Vector3d r106Spawn(-6.052f, 0.f, -518.997f);
		if (!loadRoom(1, 6, &r106Spawn, 3, -2.9845f, &r106In, false))
			return fail("Could not load r106 rear gate");
		if (_doors.size() <= 7 || _doors[7].enabled)
			return fail("r106 rear gate ADR[7] -> r31a started unlocked");
		placeAtEvent(26);
		if (!useResidenceRoomsItem(53))
			return fail("First Stone & Metal Object (53) on r106 gate failed");
		dismiss(true);
		if (!_progress.campaign.get(1, 288) || _doors[7].enabled || _progress.inventory.count(53) != 1)
			return fail("First Stone & Metal Object (53) state mismatch in r106");
		if (!useResidenceRoomsItem(53))
			return fail("Second Stone & Metal Object (53) on r106 gate failed");
		dismiss(true);
		if (!_progress.campaign.get(1, 289) || !_doors[7].enabled || _progress.inventory.count(53) != 0)
			return fail("Second Stone & Metal Object (53) did not unlock r106 ADR[7] -> r31a");

		useDoor(-1, 7);
		if (_stage != 3 || _room != 0x1a)
			return fail("r106 ADR[7] did not transition into r31a underground stairwell");

		// Prepare Jill profile preserving campaign progression + Wolf (52) & Eagle (51) Medals to test both Barry choices in r315
		ProgressState jillAltar;
		jillAltar.startJill();
		jillAltar.campaign = _progress.campaign;
		if (!jillAltar.inventory.add(51, 1, 1) || !jillAltar.inventory.add(52, 1, 1))
			return fail("Could not transfer Wolf & Eagle Medals to altar state");
		_progress = jillAltar;
		useDoor(-1, 0);
		if (_stage != 3 || _room != 0x15 || !_undergroundCaves || _undergroundCaves->failed())
			return fail("r31a ADR[0] did not enter r315 Lisa Altar Boss room");
		const Math::Vector3d r315Spawn = _playerPosition;
		const float r315Yaw = _playerYaw;
		const ProgressState altarSnapshot = _progress;

		// Branch A: Refuse returning Barry's gun -> (0, 37) = false & drops Barry's 44 Magnum (item 15)
		placeAtEvent(13);
		interact();
		if (fabsf(_playerPosition.y() - 300.f) > 45.f)
			return fail("r315 ladder AEV 13 did not descend onto altar");
		updateGameplayStep(33);
		if (_dialogPages.empty() || !_progress.campaign.get(1, 290))
			return fail("r315 Barry gun choice prompt did not trigger on altar");
		closeDialog(false);
		dismiss(true);
		bool magnumDropped = false;
		for (uint i = 0; i < _pickups.size(); ++i) {
			if (_pickups[i].item == 15 && _pickups[i].collectedBit == 415 && _pickups[i].quantity == 6)
				magnumDropped = true;
		}
		if (_progress.campaign.get(0, 37) || !magnumDropped)
			return fail("Refusing Barry's gun in r315 did not clear (0, 37) and drop Barry's 44 Magnum (15)");
		placeAtEvent(2);
		interact();
		if (_dialogPages.empty())
			return fail("Dropped Barry's 44 Magnum (15) AEV 2 in r315 could not be interacted with");
		dismiss(true);
		if (_progress.inventory.count(15) != 1 || !_progress.campaign.get(3, 415))
			return fail("Collecting dropped Barry's 44 Magnum (15, 3/415) in r315 failed");

		// Branch B: Return Barry's gun -> (0, 37) = true + capture r315-lisa-altar.png + push all 4 corner stone pillars
		_progress = altarSnapshot;
		if (!loadRoom(3, 0x15, &r315Spawn, 0, r315Yaw, &altarSnapshot, false))
			return fail("Could not reload r315 for surviving-Barry altar fight");
		if (_doors[1].enabled || _undergroundCaves->targetCount() != 1)
			return fail("r315 altar did not lock r305 exit and spawn Lisa boss");
		placeAtEvent(13);
		interact();
		updateGameplayStep(33);
		if (_dialogPages.empty())
			return fail("r315 Barry gun choice prompt missing on reload");
		closeDialog(true);
		dismiss(true);
		if (!_progress.campaign.get(0, 37))
			return fail("Returning Barry's gun in r315 did not set (0, 37)");

		for (uint t = 0; t < 15; ++t)
			updateGameplayStep(33);
		Common::Array<KnifeTarget> altarLisa;
		_undergroundCaves->collectTargets(altarLisa, 0);
		if (altarLisa.empty() || !aimAndFireAt(altarLisa[0].position, 3))
			return fail("Could not engage Lisa boss on r315 altar");
		if (!captureScene("r315-lisa-altar.png"))
			return fail("Failed to capture r315-lisa-altar.png");

		// Push all 4 corner stone pillars off the cliff around Jessica's sarcophagus AEV 12
		Math::Vector3d altarCenter(-1593.5f, 301.2f, -1297.4f);
		if (12 < _events.size() && !_events[12].polygon.empty()) {
			altarCenter = Math::Vector3d(0.f, _events[12].floor * 50.f + 1.2f, 0.f);
			const float inv = 1.f / float(_events[12].polygon.size());
			for (uint v = 0; v < _events[12].polygon.size(); ++v) {
				altarCenter.x() += _events[12].polygon[v].getX() * inv;
				altarCenter.z() += _events[12].polygon[v].getY() * inv;
			}
		}
		float afy = altarCenter.y();
		if (floorHeight(_collisionMesh, altarCenter.x(), altarCenter.z(), altarCenter.y(), 80.f, 80.f, afy))
			altarCenter.y() = afy;
		static const float pillarOffsets[4][2] = {
			{-210.f, -210.f},
			{ 210.f, -210.f},
			{-210.f,  210.f},
			{ 210.f,  210.f}
		};
		for (uint i = 0; i < 4; ++i) {
			_playerPosition = altarCenter + Math::Vector3d(pillarOffsets[i][0], 0.f, pillarOffsets[i][1]);
			updatePose();
			interact();
			if (!_progress.campaign.get(1, 291 + i))
				return fail("r315 corner stone pillar did not fall off the cliff");
		}
		if (!_progress.campaign.get(1, 295) || !_progress.campaign.get(2, 167) || _dialogPages.empty() || _undergroundCaves->targetCount() != 0 || !_doors[1].enabled)
			return fail("Pushing all 4 r315 stone pillars did not open Jessica's coffin, set (2, 167), and unlock r305");
		dismiss(true);

		// Exit r315 ADR[1] -> r305 Courtyard Fountain
		useDoor(-1, 1);
		if (_stage != 3 || _room != 5 || !_undergroundCaves || _undergroundCaves->failed())
			return fail("r315 ADR[1] did not transition into r305 Courtyard Fountain");
		if (_doors[1].enabled)
			return fail("r305 Laboratory elevator started unlocked before placing Wolf & Eagle Medals");

		// Place Wolf Medal (52) at AEV 6 -> (1, 204), then Eagle Medal (51) at AEV 7 -> (1, 203)
		placeAtEvent(6);
		if (!useResidenceRoomsItem(52))
			return fail("Placing Wolf Medal (52) in r305 fountain socket failed");
		dismiss(true);
		if (!_progress.campaign.get(1, 204) || _progress.inventory.count(52) || _doors[1].enabled)
			return fail("Wolf Medal (52) placement state mismatch in r305");

		placeAtEvent(7);
		if (!useResidenceRoomsItem(51))
			return fail("Placing Eagle Medal (51) in r305 fountain socket failed");
		dismiss(true);
		if (!_progress.campaign.get(1, 203) || _progress.inventory.count(51) || !_doors[1].enabled)
			return fail("Placing Wolf + Eagle Medals did not drain r305 fountain and unlock r500 elevator");

		// Descend hidden fountain elevator into r500 Laboratory!
		placeAtEvent(2);
		interact();
		if (_dialogPages.empty())
			return fail("Drained r305 fountain elevator did not prompt descent");
		dismiss(true);
		if (_stage != 5 || _room != 0 || !_laboratory || _laboratory->failed())
			return fail("r305 fountain elevator did not descend into r500 Laboratory");
	}

	debug("HD Mansion Return & Underground Caves verify: PASS");
	return true;
}

} // namespace HD
} // namespace Reevengi
