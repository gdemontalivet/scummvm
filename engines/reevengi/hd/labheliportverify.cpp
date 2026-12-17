/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/laboratory.h"
#include "engines/reevengi/hd/heliportending.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
#include <cmath>

namespace Reevengi {
namespace HD {

bool ProbeEngine::verifyLaboratoryAndHeliport() {
	const auto fail = [&](const char *m) {
		warning("HD Laboratory & Heliport detail: %s (%s)", m, _status.c_str());
		_status = m;
		return false;
	};
	const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
	initGraphics(kSceneWidth, kSceneHeight, &format);
	_wide = false;
	_paused = _focusPaused = _gameMenuOpen = false;
	_automaticCamera = _automaticMotion = true;

	const auto captureScene = [&](const Common::String &name) {
		if (!ConfMan.hasKey("hd_transition_capture"))
			return true;
		draw();
		Common::ScopedPtr<Common::WriteStream> out(
			Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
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
			Common::ScopedPtr<Common::WriteStream> out(
				Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			return out && Image::writePNG(*out, copy);
		}();
		copy.free();
		return ok;
	};
	const auto dismiss = [&](bool accept) {
		for (uint n = 0; n < 48 && !_dialogPages.empty(); ++n) {
			_dialogRevealAll = true;
			closeDialog(accept);
		}
	};
	const auto sendKey = [&](Common::KeyCode code) {
		uint32 last = _system->getMillis();
		Common::Event ev;
		ev.type = Common::EVENT_KEYDOWN;
		ev.kbd.keycode = code;
		handleInputEvent(ev, last);
		ev.type = Common::EVENT_KEYUP;
		handleInputEvent(ev, last);
	};
	const auto syncCameraAndPose = [&]() {
		if (_automaticCamera && !_cameraRegions.empty()) {
			const int cut = selectCamera(_cameraRegions, _playerPosition, int(_cameraIndex));
			if (cut >= 0 && uint(cut) != _cameraIndex)
				loadBackground(uint(cut));
		}
		updatePose();
	};
	const auto frameTargetForCapture = [&](const Math::Vector3d &targetPos) {
		_playerYaw = atan2f(targetPos.x() - _playerPosition.x(), targetPos.z() - _playerPosition.z());
		syncCameraAndPose();
		const Math::Vector3d focusPt = targetPos + Math::Vector3d(0.0f, 85.0f, 0.0f);
		ProjectedPoint curProj;
		if (_cameraIndex < _cameras.size() &&
		    RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight).project(focusPt, curProj) &&
		    curProj.x >= 100.0f && curProj.x <= float(kSceneWidth - 100) &&
		    curProj.y >= 100.0f && curProj.y <= float(kSceneHeight - 100)) {
			return;
		}
		for (uint r = 0; r < _cameraRegions.size(); ++r) {
			if (!_cameraRegions[r].enabled || _cameraRegions[r].cut >= _cameras.size())
				continue;
			const uint candCut = _cameraRegions[r].cut;
			ProjectedPoint candProj;
			if (!RoomProjection(_cameras[candCut], kSceneWidth, kSceneHeight).project(focusPt, candProj))
				continue;
			if (candProj.x >= 100.0f && candProj.x <= float(kSceneWidth - 100) &&
			    candProj.y >= 100.0f && candProj.y <= float(kSceneHeight - 100)) {
				loadBackground(candCut);
				updatePose();
				return;
			}
		}
	};

	const auto placeAtEvent = [&](uint idx) -> bool {
		if (idx >= _events.size() || _events[idx].polygon.empty())
			return false;
		const RoomEvent &rawEv = _events[idx];
		RoomEvent probe = rawEv;
		probe.enabled = true;
		if (probe.areaType == 0x51)
			probe.areaType = 17;

		bool isActivePickup = false;
		for (uint pi = 0; pi < _pickups.size(); ++pi) {
			if (_pickups[pi].event == idx && rawEv.enabled && pickupAvailable(_pickups[pi], _progress)) {
				isActivePickup = true;
				break;
			}
		}

		float left = 100000.0f, right = -100000.0f, top = 100000.0f, bottom = -100000.0f;
		float cx = 0.0f, cz = 0.0f;
		const float inv = 1.0f / float(rawEv.polygon.size());
		for (uint v = 0; v < rawEv.polygon.size(); ++v) {
			const float px = rawEv.polygon[v].getX(), pz = rawEv.polygon[v].getY();
			left = MIN(left, px);
			right = MAX(right, px);
			top = MIN(top, pz);
			bottom = MAX(bottom, pz);
			cx += px * inv;
			cz += pz * inv;
		}

		Common::Array<int> bands;
		bands.push_back(rawEv.floor);
		bands.push_back(int(floorf(_playerPosition.y() / 50.0f)));
		const int minBand = int(floorf(_collisionMesh.minimum.y() / 50.0f));
		const int maxBand = int(ceilf(_collisionMesh.maximum.y() / 50.0f));
		for (int b = minBand; b <= maxBand; ++b)
			bands.push_back(b);

		bool foundBest = false;
		float bestDistSq = 1e18f;
		Math::Vector3d bestPos;
		float bestYaw = 0.0f;

		const auto tryPoint = [&](float tx, float tz, int band) -> bool {
			float gy = 0.0f;
			if (!floorHeight(_collisionMesh, tx, tz, float(band) * 50.0f + 2.0f, 45.0f, 45.0f, gy))
				return false;
			Math::Vector3d cand(tx, gy, tz);
			moveInRoom(_collisionMesh, cand, Math::Vector3d(0.0f, 0.0f, 0.0f));
			if (!floorHeight(_collisionMesh, cand.x(), cand.z(), gy, 45.0f, 45.0f, gy))
				return false;
			cand.y() = gy;
			const float dx = cx - cand.x(), dz = cz - cand.z();
			const float distSq = dx * dx + dz * dz;
			if (foundBest && distSq >= bestDistSq)
				return false;
			const float baseYaw = atan2f(dx, dz);
			for (uint d = 0; d < 17; ++d) {
				const float yw = (d == 0) ? baseYaw : float(d - 1) * float(M_PI / 8.0);
				if (isActivePickup) {
					if (!canReachWorldPickup(_stage, _room, rawEv, cand, yw))
						continue;
					_playerPosition = cand;
					_playerYaw = yw;
					if (currentInteraction() == int(idx)) {
						foundBest = true;
						bestDistSq = distSq;
						bestPos = cand;
						bestYaw = yw;
						return true;
					}
				} else {
					const bool reaches = canReachEvent(probe, cand, yw, 35.0f) ||
						insidePolygon(probe.polygon, cand.x(), cand.z()) ||
						insidePolygon(probe.polygon, cand.x() + sinf(yw) * 48.0f, cand.z() + cosf(yw) * 48.0f);
					if (reaches) {
						foundBest = true;
						bestDistSq = distSq;
						bestPos = cand;
						bestYaw = yw;
						return true;
					}
				}
			}
			return false;
		};

		for (uint bi = 0; bi < bands.size(); ++bi) {
			if (tryPoint(cx, cz, bands[bi])) {
				_playerPosition = bestPos;
				_playerYaw = bestYaw;
				syncCameraAndPose();
				return true;
			}
		}
		for (uint bi = 0; bi < bands.size(); ++bi) {
			for (float x = left - 65.0f; x <= right + 65.0f; x += 10.0f) {
				for (float z = top - 65.0f; z <= bottom + 65.0f; z += 10.0f) {
					tryPoint(x, z, bands[bi]);
				}
			}
		}
		if (foundBest) {
			_playerPosition = bestPos;
			_playerYaw = bestYaw;
			syncCameraAndPose();
			return true;
		}
		return false;
	};

	const auto placeAtDoor = [&](uint doorIdx) -> bool {
		if (doorIdx >= _doors.size() || !_doors[doorIdx].enabled || _doors[doorIdx].polygon.empty())
			return false;
		const RoomDoor &door = _doors[doorIdx];
		float left = 100000.0f, right = -100000.0f, top = 100000.0f, bottom = -100000.0f;
		for (uint v = 0; v < door.polygon.size(); ++v) {
			left = MIN(left, door.polygon[v].getX());
			right = MAX(right, door.polygon[v].getX());
			top = MIN(top, door.polygon[v].getY());
			bottom = MAX(bottom, door.polygon[v].getY());
		}
		Common::Array<int> bands;
		bands.push_back(door.floor);
		const int minBand = door.height ? door.floor : int(floorf(_collisionMesh.minimum.y() / 50.0f));
		const int maxBand = door.height ? (door.floor + int(door.height) - 1) : int(ceilf(_collisionMesh.maximum.y() / 50.0f));
		for (int b = minBand; b <= maxBand; ++b)
			bands.push_back(b);

		for (uint bi = 0; bi < bands.size(); ++bi) {
			for (float x = left - 55.0f; x <= right + 55.0f; x += 10.0f) {
				for (float z = top - 55.0f; z <= bottom + 55.0f; z += 10.0f) {
					float gy = 0.0f;
					if (!floorHeight(_collisionMesh, x, z, float(bands[bi]) * 50.0f + 2.0f, 45.0f, 45.0f, gy))
						continue;
					Math::Vector3d cand(x, gy, z);
					moveInRoom(_collisionMesh, cand, Math::Vector3d(0.0f, 0.0f, 0.0f));
					for (uint dir = 0; dir < 16; ++dir) {
						const float yw = float(dir) * float(M_PI / 8.0);
						if (facingDoor(_doors, cand, yw) == int(doorIdx)) {
							_playerPosition = cand;
							_playerYaw = yw;
							syncCameraAndPose();
							return true;
						}
					}
				}
			}
		}
		return false;
	};

	const auto giveLoadedFirearm = [](Inventory &inv, uint item, uint loadedRounds) -> bool {
		if (!firearmItem(item) || loadedRounds > firearmCapacity(item))
			return false;
		for (uint i = 0; i < inv.capacity; ++i) {
			if (inv.slots[i].item == item) {
				inv.slots[i].ammunition = loadedRounds;
				return true;
			}
		}
		for (uint i = 0; i < inv.capacity; ++i) {
			if (!inv.slots[i].item) {
				inv.slots[i].item = item;
				inv.slots[i].quantity = 1;
				inv.slots[i].ammunition = loadedRounds;
				return inv.valid();
			}
		}
		return false;
	};

	const auto fireHitAt = [&](const Math::Vector3d &targetPos, uint weaponItem) -> bool {
		if (!giveLoadedFirearm(_progress.inventory, weaponItem, MAX<uint>(1U, _progress.firearmRounds(weaponItem))))
			return false;
		if (!_progress.equipWeapon(weaponItem) || !selectWeaponBank(weaponItem))
			return false;
		_knifeInput = KnifeInput();
		if (weaponItem == 14)
			updateGameplayStep(33);

		static const float radii[] = {210.0f, 160.0f, 260.0f, 120.0f, 320.0f};
		const float refYs[3] = {targetPos.y(), _playerPosition.y(), 0.0f};
		static const uint aimHeights[3] = {1U, 0U, 2U};
		for (uint ri = 0; ri < ARRAYSIZE(radii); ++ri) {
			const float rad = radii[ri];
			for (uint dir = 0; dir < 16; ++dir) {
				const float ang = float(dir) * float(M_PI / 8.0);
				Math::Vector3d cand = targetPos - Math::Vector3d(sinf(ang) * rad, 0.0f, cosf(ang) * rad);
				float fy = 0.0f;
				bool hasFloor = false;
				for (uint yi = 0; yi < 3 && !hasFloor; ++yi)
					hasFloor = floorHeight(_collisionMesh, cand.x(), cand.z(), refYs[yi], 75.0f, 75.0f, fy);
				if (!hasFloor)
					continue;
				cand.y() = fy;
				moveInRoom(_collisionMesh, cand, Math::Vector3d(0.0f, 0.0f, 0.0f));
				if (!floorHeight(_collisionMesh, cand.x(), cand.z(), fy, 45.0f, 45.0f, fy))
					continue;
				cand.y() = fy;
				const float aimYaw = atan2f(targetPos.x() - cand.x(), targetPos.z() - cand.z());
				_playerPosition = cand;
				_playerYaw = aimYaw;
				if (!updatePose())
					continue;
				for (uint hi = 0; hi < 3; ++hi) {
					if (applyHandgunContact(aimHeights[hi], _playerPosition, _playerYaw, _playerBonePose)) {
						if (!_progress.fireFirearm())
							return false;
						syncCameraAndPose();
						return true;
					}
				}
			}
		}
		return false;
	};

	const auto freeBagItem = [](Inventory &inv, uint item) {
		for (uint i = 0; i < inv.capacity; ++i) {
			if (inv.slots[i].item == item)
				inv.slots[i] = InventorySlot();
		}
		inv.compact();
	};

	// Keep only two ProgressState stack objects to stay well under -Wframe-larger-than.
	ProgressState p;
	ProgressState snapshot;

	const Math::Vector3d r500Spawn(212.191f, 3.695f, 252.520f);
	const Math::Vector3d r501Spawn(1171.174f, 0.000f, 754.233f);
	const Math::Vector3d r503Spawn(891.425f, 500.000f, -126.124f);
	const Math::Vector3d r504Spawn(-1243.861f, 500.000f, 185.362f);
	const Math::Vector3d r505Spawn(-114.933f, 0.000f, 147.468f);
	const Math::Vector3d r506Spawn(431.870f, 0.000f, 166.514f);
	const Math::Vector3d r507Spawn(-238.439f, 0.000f, 248.356f);
	const Math::Vector3d r508Spawn(463.774f, 0.000f, 18.240f);
	const Math::Vector3d r509Spawn(236.635f, 0.000f, -227.334f);
	const Math::Vector3d r50aSpawn(-183.431f, 0.000f, 252.333f);
	const Math::Vector3d r50bLowerSpawn(421.359f, 0.000f, -370.281f);
	const Math::Vector3d r50cSpawn(-623.500f, 100.000f, 25.918f);
	const Math::Vector3d r50fSpawn(-39.084f, 0.000f, -760.616f);
	const Math::Vector3d r510Spawn(394.555f, 0.000f, 88.716f);
	const Math::Vector3d r511Spawn(21.081f, 0.000f, -331.150f);
	const Math::Vector3d r513Spawn(-479.987f, 0.000f, -499.830f);
	const Math::Vector3d r303Spawn(-643.992f, 0.000f, -515.908f);

	// =========================================================================
	// 1. Chris Full Laboratory & Heliport Campaign Verification (Best Ending 00 / 17_b)
	// =========================================================================
	p.startChris(kSupplyNormal);
	p.campaign.set(4, 80, false); // Clear default bit so r513 emergency electronic lock panel prompts live
	p.campaign.set(0, 34, true);  // Rebecca surviving for Chris Best Ending
	freeBagItem(p.inventory, 2);
	freeBagItem(p.inventory, 3);
	freeBagItem(p.inventory, 17);
	if (!giveLoadedFirearm(p.inventory, 11, 6) || !giveLoadedFirearm(p.inventory, 6, 6))
		return fail("Could not equip Chris verification firearms");
	_progress = p;

	// r500: Entry shaft & electronic/master door gating before self-destruct
	if (!loadRoom(5, 0, &r500Spawn, 0, float(M_PI), &_progress, false))
		return fail("Could not load r500");
	if (!_laboratory || _laboratory->failed() || _doors.size() < 4 || !_doors[2].enabled || !_doors[0].enabled || _doors[3].enabled)
		return fail("r500 initial laboratory door states are invalid");

	// r503: Lab Coat Zombies (em16), electronically locked r504 door, and MO Disk 94 (3/385)
	snapshot = _progress;
	if (!loadRoom(5, 3, &r503Spawn, 0, -0.5236f, &snapshot, false))
		return fail("Could not load r503");
	if (!_laboratory || _laboratory->enemies().size() != 3 ||
	    _laboratory->enemies()[0].kind != LaboratoryOwner::kLabZombieCoat)
		return fail("r503 did not spawn 3 em16 Lab Coat Zombies");
	if (_doors.size() < 3 || _doors[2].enabled)
		return fail("r503 door to r504 was unlocked before Lab PC CELL authorization");
	{
		const uint coatPid = _laboratory->enemies()[0].persistentId;
		for (uint shot = 0; shot < 3 && !_progress.campaign.get(2, coatPid); ++shot) {
			giveLoadedFirearm(_progress.inventory, 11, 6);
			if (!fireHitAt(_laboratory->enemies()[0].position, 11))
				break;
		}
		if (!_progress.campaign.get(2, coatPid))
			return fail("Magnum combat did not defeat r503 em16 Lab Coat Zombie");
	}
	if (!placeAtEvent(0))
		return fail("Could not reach r503 MO Disk 94 AEV 0");
	interact();
	if (_dialogPages.empty())
		return fail("r503 MO Disk 94 did not prompt pickup");
	dismiss(true);
	if (!_progress.campaign.get(3, 385) || _progress.inventory.count(94) != 1)
		return fail("r503 MO Disk 94 (3/385) was not collected");

	// r506 (Pass 1): Lab PC Terminal login JOHN / password ADA -> unlock B3F (1, 89)
	snapshot = _progress;
	if (!loadRoom(5, 6, &r506Spawn, 0, float(-M_PI), &snapshot, false))
		return fail("Could not load r506");
	if (!placeAtEvent(2))
		return fail("Could not reach r506 Lab PC Terminal AEV 2");
	interact();
	if (!_laboratory->pcOpen() || _laboratory->pcPhase() != 1)
		return fail("r506 Lab PC Terminal overlay did not open at LOGIN phase");
	sendKey(Common::KEYCODE_j);
	sendKey(Common::KEYCODE_o);
	sendKey(Common::KEYCODE_h);
	sendKey(Common::KEYCODE_n);
	sendKey(Common::KEYCODE_RETURN);
	if (_laboratory->pcPhase() != 2)
		return fail("Lab PC login JOHN did not advance to PASSWORD phase");
	sendKey(Common::KEYCODE_a);
	sendKey(Common::KEYCODE_d);
	sendKey(Common::KEYCODE_a);
	sendKey(Common::KEYCODE_RETURN);
	if (_laboratory->pcPhase() != 3)
		return fail("Lab PC password ADA did not advance to floor menu");
	sendKey(Common::KEYCODE_DOWN);
	sendKey(Common::KEYCODE_RETURN);
	if (!_progress.campaign.get(1, 89))
		return fail("Lab PC B3F selection did not unlock (1, 89)");
	sendKey(Common::KEYCODE_ESCAPE);
	if (_laboratory->pcOpen())
		return fail("Lab PC did not close on Escape");

	// r508 -> r509: B3F door now unlocked; solve X-Ray viewer ALEX -> CLARK -> ED -> GAIL -> CELL
	snapshot = _progress;
	if (!loadRoom(5, 8, &r508Spawn, 0, -1.5708f, &snapshot, false))
		return fail("Could not load r508");
	if (_doors.size() < 4 || !_doors[3].enabled || _doors[1].enabled)
		return fail("r508 B3F door (1, 89) or prison lever door (4, 78) state mismatch");
	if (!placeAtDoor(3))
		return fail("Could not face unlocked r508 -> r509 door");
	useDoor();
	if (_stage != 5 || _room != 9)
		return fail("r508 ADR 3 did not enter r509");

	// Collect X-Rays 119 (CLARK DAVID, 3/392) and 120 (GAIL HOLLAND, 3/393)
	if (!placeAtEvent(12))
		return fail("Could not reach r509 X-Ray 119 AEV 12");
	interact();
	dismiss(true);
	if (!_progress.campaign.get(3, 392) || _progress.inventory.count(119) != 1)
		return fail("Failed to collect X-Ray 119 in r509");

	if (!placeAtEvent(13))
		return fail("Could not reach r509 X-Ray 120 AEV 13");
	interact();
	dismiss(true);
	if (!_progress.campaign.get(3, 393) || _progress.inventory.count(120) != 1)
		return fail("Failed to collect X-Ray 120 in r509");

	// Place 120 into slot 1 (AEV 2) and 119 into slot 3 (AEV 4) deliberately out of alphabetical order
	if (!placeAtEvent(2) || !useResidenceRoomsItem(120))
		return fail("Could not place X-Ray 120 on r509 viewer slot 2");
	dismiss(true);
	if (!placeAtEvent(4) || !useResidenceRoomsItem(119))
		return fail("Could not place X-Ray 119 on r509 viewer slot 4");
	dismiss(true);
	if (!_progress.campaign.get(1, 205) || !_progress.campaign.get(1, 206) || _progress.campaign.get(1, 207))
		return fail("Out-of-order X-Rays prematurely marked alphabetical flag");

	// Toggling red light switch while out of order must NOT illuminate CELL
	if (!placeAtEvent(0))
		return fail("Could not reach r509 red light switch AEV 0");
	interact();
	dismiss(true);
	if (_laboratory->xrayOverlayOpen() || _progress.campaign.get(1, 208))
		return fail("Red light switch illuminated CELL before alphabetical arrangement");
	dismiss(true);

	// Swap slot 1 (AEV 2: GAIL) and slot 3 (AEV 4: CLARK) -> ALEX, CLARK, ED, GAIL
	if (!placeAtEvent(2))
		return fail("Could not reach r509 X-Ray slot AEV 2 for swap");
	interact();
	dismiss(true);
	if (!placeAtEvent(4))
		return fail("Could not reach r509 X-Ray slot AEV 4 for swap");
	interact();
	dismiss(true);
	dismiss(true);
	if (!_progress.campaign.get(1, 207))
		return fail("Swapping X-Rays into ALEX -> CLARK -> ED -> GAIL did not set alphabetical order");

	// Toggle red light switch -> opens CELL red backlight overlay and sets (1, 208)
	if (!placeAtEvent(0))
		return fail("Could not reach r509 red light switch after swap");
	interact();
	dismiss(true);
	if (!_laboratory->xrayOverlayOpen() || !_progress.campaign.get(1, 208))
		return fail("Toggling r509 red light switch did not reveal CELL X-Ray viewer");
	if (!captureScreen("r509-xray-cell.png"))
		return fail("Failed to capture r509-xray-cell.png");
	sendKey(Common::KEYCODE_RETURN);
	if (_laboratory->xrayOverlayOpen())
		return fail("r509 X-Ray overlay did not close on Enter");
	dismiss(true);

	// r506 (Pass 2): Enter CELL on Lab PC Terminal -> unlock B2F (1, 88) & capture r506-lab-pc.png
	snapshot = _progress;
	if (!loadRoom(5, 6, &r506Spawn, 0, float(-M_PI), &snapshot, false))
		return fail("Could not reload r506 for B2F CELL unlock");
	if (!placeAtEvent(2))
		return fail("Could not reach r506 PC terminal on second visit");
	interact();
	for (const Common::KeyCode k : {Common::KEYCODE_j, Common::KEYCODE_o, Common::KEYCODE_h, Common::KEYCODE_n, Common::KEYCODE_RETURN,
	                                Common::KEYCODE_a, Common::KEYCODE_d, Common::KEYCODE_a, Common::KEYCODE_RETURN})
		sendKey(k);
	if (_laboratory->pcPhase() != 3)
		return fail("Could not re-authenticate JOHN/ADA on r506 PC");
	sendKey(Common::KEYCODE_RETURN); // Select B2F -> Phase 4 passcode entry
	if (_laboratory->pcPhase() != 4)
		return fail("Selecting B2F on r506 PC did not request CELL authorization code");
	for (const Common::KeyCode k : {Common::KEYCODE_c, Common::KEYCODE_e, Common::KEYCODE_l, Common::KEYCODE_l, Common::KEYCODE_RETURN})
		sendKey(k);
	if (!_progress.campaign.get(1, 88) || _laboratory->pcPhase() != 3)
		return fail("Entering CELL on r506 Lab PC did not unlock B2F (1, 88)");
	if (!captureScreen("r506-lab-pc.png"))
		return fail("Failed to capture r506-lab-pc.png");
	sendKey(Common::KEYCODE_ESCAPE);

	// r50a: Naked Zombie (em17) + Lab Coat Zombie (em16) combat, Slide Filter (109), and Pass Code 02 (94 -> 1/260)
	snapshot = _progress;
	if (!loadRoom(5, 10, &r50aSpawn, 0, 3.0892f, &snapshot, false))
		return fail("Could not load r50a");
	if (_laboratory->enemies().size() < 2)
		return fail("r50a did not spawn Naked (em17) and Lab Coat (em16) zombies");
	{
		bool sawNaked = false, sawCoat = false;
		for (uint i = 0; i < _laboratory->enemies().size(); ++i) {
			sawNaked |= (_laboratory->enemies()[i].kind == LaboratoryOwner::kLabZombieNaked);
			sawCoat |= (_laboratory->enemies()[i].kind == LaboratoryOwner::kLabZombieCoat);
		}
		if (!sawNaked || !sawCoat)
			return fail("r50a missing expected em17 Naked Zombie or em16 Lab Coat Zombie");
		// Defeat both r50a zombies (Shotgun on em17, Magnum on em16) so refueling later is clear
		const Math::Vector3d nakedPos = _laboratory->enemies()[0].position;
		giveLoadedFirearm(_progress.inventory, 6, 6);
		if (!fireHitAt(nakedPos, 6) || !fireHitAt(nakedPos, 6) || !_progress.campaign.get(2, 634))
			return fail("Shotgun hits did not defeat r50a em17 Naked Zombie");
		const Math::Vector3d coatPos = _laboratory->enemies()[1].position;
		giveLoadedFirearm(_progress.inventory, 11, 6);
		if (!fireHitAt(coatPos, 11) || !_progress.campaign.get(2, 635))
			return fail("Magnum hit did not defeat r50a em16 Lab Coat Zombie");
	}
	// Collect Slide Filter (109, 3/247) from AEV 3
	if (!placeAtEvent(3))
		return fail("Could not reach r50a Slide Filter 109 AEV 3");
	interact();
	dismiss(true);
	if (!_progress.campaign.get(3, 247) || _progress.inventory.count(109) != 1)
		return fail("Failed to collect Slide Filter (109) in r50a");

	// Use MO Disk 94 on r50a Pass Code 02 terminal (AEV 6 -> 1/260 & 1/329)
	if (!placeAtEvent(6) || !useResidenceRoomsItem(94))
		return fail("Could not transmit MO Disk 94 on r50a Pass Code 02 terminal");
	dismiss(true);
	if (!_progress.campaign.get(1, 260) || !_progress.campaign.get(1, 329) || _progress.inventory.count(94) != 0)
		return fail("r50a MO Disk terminal did not set Pass Code 02 (1, 260)");

	// r503 -> r504: Verify B2F door is now open, collect Lab Map (309), MO Disk (95), Kenneth's Film, Slide Filter -> 8-4-6-2 -> ido072 -> Lab Key (54)
	snapshot = _progress;
	if (!loadRoom(5, 3, &r503Spawn, 0, -0.5236f, &snapshot, false))
		return fail("Could not reload r503 after B2F unlock");
	if (_doors.size() < 3 || !_doors[2].enabled)
		return fail("r503 ADR 2 to r504 remained disabled after (1, 88)");
	if (!loadRoom(5, 4, &r504Spawn, 0, 0.0f, &_progress, false))
		return fail("Could not load r504 Visual Data Room");

	// Lab Map (309) at AEV 11 -> reveals Stage 5 map rooms
	if (!placeAtEvent(11))
		return fail("Could not reach r504 Lab Map 309 AEV 11");
	interact();
	dismiss(true);
	if (!_progress.campaign.get(3, 473))
		return fail("Collecting r504 Lab Map (309) did not set pickup bit");

	// MO Disk (95, 3/406) at AEV 2
	if (!placeAtEvent(2))
		return fail("Could not reach r504 MO Disk 95 AEV 2");
	interact();
	dismiss(true);
	if (!_progress.campaign.get(3, 406) || _progress.inventory.count(95) != 1)
		return fail("Failed to collect MO Disk 95 in r504");

	// View Kenneth's Film (108) on r504 projector AEV 0 -> (1, 212)
	if (!_progress.inventory.add(108, 1, 1))
		return fail("Could not stage Kenneth's Film in inventory for r504 projector");
	if (!placeAtEvent(0) || !useResidenceRoomsItem(108))
		return fail("Could not play Kenneth's Film on r504 projector");
	dismiss(true);
	if (!_progress.campaign.get(1, 212))
		return fail("Playing Kenneth's Film on r504 projector did not set (1, 212)");
	freeBagItem(_progress.inventory, 108);

	// Apply Slide Filter (109) on r504 projector -> reveals 8-4-6-2 on slide 5/5 and sets (1, 213)
	if (!placeAtEvent(0) || !useResidenceRoomsItem(109))
		return fail("Could not install Slide Filter (109) in r504 projector");
	if (!_progress.campaign.get(1, 213) || _progress.inventory.count(109) != 0 || !_laboratory->busy())
		return fail("Slide Filter (109) did not open r504 slide projector viewer");
	for (uint s = 0; s < 5; ++s)
		sendKey(Common::KEYCODE_RETURN);
	if (_laboratory->busy())
		return fail("r504 slide viewer did not close after stepping through 5 slides");

	// Open 4-digit keypad (AEV 1), enter 8-4-6-2, capture r504-keypad.png, slide ido072 open, and take Lab Key (54)
	if (_events[5].enabled)
		return fail("r504 hidden Lab Key compartment AEV 5 was enabled before keypad 8462");
	if (!placeAtEvent(1))
		return fail("Could not reach r504 4-digit keypad AEV 1");
	interact();
	dismiss(true);
	if (!_laboratory->keypadOpen())
		return fail("r504 4-digit keypad overlay did not open");
	sendKey(Common::KEYCODE_8);
	sendKey(Common::KEYCODE_4);
	sendKey(Common::KEYCODE_6);
	sendKey(Common::KEYCODE_2);
	if (!captureScreen("r504-keypad.png"))
		return fail("Failed to capture r504-keypad.png");
	sendKey(Common::KEYCODE_RETURN);
	if (_laboratory->keypadOpen() || !_progress.campaign.get(1, 214) || !_events[5].enabled)
		return fail("Entering 8-4-6-2 did not solve r504 keypad (1, 214) and expose Lab Key AEV 5");
	for (uint t = 0; t < 25; ++t)
		updateGameplayStep(33); // Slide ido072 wall panel open to 65.0 units

	if (!placeAtEvent(5))
		return fail("Could not reach revealed r504 Laboratory Key (54) AEV 5");
	interact();
	dismiss(true);
	if (!_progress.campaign.get(3, 400) || _progress.inventory.count(54) != 1)
		return fail("Laboratory Key (54) was not collected behind ido072 panel");

	// Unlock r505 Lab Key doors (ADR 4 -> r507 [4/49] and ADR 2 -> r50c [4/48]) using Laboratory Key (54)
	snapshot = _progress;
	if (!loadRoom(5, 5, &r505Spawn, 0, 0.0f, &snapshot, false))
		return fail("Could not load r505 to test Laboratory Key (54)");
	if (!placeAtDoor(4))
		return fail("Could not face r505 -> r507 Lab Key door");
	useDoor();
	dismiss(false);
	if (!_progress.campaign.get(4, 49))
		return fail("Laboratory Key (54) did not unlock r505 -> r507 door (4, 49)");
	if (!placeAtDoor(2))
		return fail("Could not face r505 -> r50c Lab Key door");
	useDoor();
	dismiss(true); // Accept discarding exhausted Laboratory Key (54) after 2nd unlock
	if (!_progress.campaign.get(4, 48) || _progress.inventory.count(54) != 0)
		return fail("Laboratory Key (54) did not unlock r505 -> r50c (4, 48) and discard on last use");

	// r507: Transmit MO Disk 93 on Pass Code 01 terminal (AEV 11 -> 1/258 & 1/328)
	if (!_progress.inventory.add(93, 1, 1))
		return fail("Could not stage Mansion MO Disk 93 in inventory");
	snapshot = _progress;
	if (!loadRoom(5, 7, &r507Spawn, 10, float(-M_PI), &snapshot, false))
		return fail("Could not load r507");
	if (_laboratory->enemies().size() != 2 || _laboratory->enemies()[0].kind != LaboratoryOwner::kLabChimera)
		return fail("r507 did not spawn Chimeras");
	if (!placeAtEvent(11) || !useResidenceRoomsItem(93))
		return fail("Could not transmit MO Disk 93 on r507 Pass Code 01 terminal");
	dismiss(true);
	if (!_progress.campaign.get(1, 258) || !_progress.campaign.get(1, 328) || _progress.inventory.count(93) != 0)
		return fail("r507 terminal did not set Pass Code 01 (1, 258)");

	// r50f: Clear Chimeras & take Empty Fuel Supply Capsule (111, 3/114)
	snapshot = _progress;
	if (!loadRoom(5, 15, &r50fSpawn, 0, 0.5236f, &snapshot, false))
		return fail("Could not load r50f");
	if (_laboratory->enemies().size() != 3)
		return fail("r50f did not spawn 3 Chimeras");
	for (uint ci = 0; ci < _laboratory->enemies().size(); ++ci) {
		giveLoadedFirearm(_progress.inventory, 11, 6);
		const Math::Vector3d cpos = _laboratory->enemies()[ci].position;
		if (!fireHitAt(cpos, 11))
			return fail("Could not clear r50f Chimera before fuel run");
	}
	if (!placeAtEvent(1))
		return fail("Could not reach r50f Empty Fuel Supply Capsule (111) AEV 1");
	interact();
	dismiss(true);
	if (!_progress.campaign.get(3, 114) || _progress.inventory.count(111) != 1)
		return fail("Failed to collect Empty Fuel Supply Capsule (111) in r50f");

	// r510: Chimeras (uEm07) ceiling drop & combat (r510-chimeras.png) + MO Disk 95 -> Pass Code 03 (1/262)
	snapshot = _progress;
	if (!loadRoom(5, 16, &r510Spawn, 0, 0.0f, &snapshot, false))
		return fail("Could not load r510");
	if (_laboratory->enemies().size() != 3 ||
	    _laboratory->enemies()[0].kind != LaboratoryOwner::kLabChimera ||
	    !_laboratory->enemies()[0].onCeiling)
		return fail("r510 did not spawn ceiling-mounted uEm07 Chimeras");
	{
		// Stand within 150 units of east-corridor ceiling Chimera 0 (340, 295, 260) to trigger live ceiling ambush drop!
		float floorY = 0.0f;
		if (floorHeight(_collisionMesh, 340.0f, 120.0f, 0.0f, 45.0f, 45.0f, floorY))
			_playerPosition = Math::Vector3d(340.0f, floorY, 120.0f);
		for (uint t = 0; t < 10; ++t)
			updateGameplayStep(33);
		frameTargetForCapture(_laboratory->enemies()[0].position);
		if (!captureScene("r510-chimeras.png"))
			return fail("Failed to capture r510-chimeras.png");
		for (uint t = 0; t < 35 && _laboratory->enemies()[0].onCeiling; ++t)
			updateGameplayStep(33);
		if (_laboratory->enemies()[0].onCeiling)
			return fail("r510 ceiling Chimera 0 did not drop onto the floor during ambush");
		giveLoadedFirearm(_progress.inventory, 11, 6);
		if (!fireHitAt(_laboratory->enemies()[0].position, 11) || !_progress.campaign.get(2, 644))
			return fail("Magnum combat did not defeat dropped r510 uEm07 Chimera");
	}
	// Use MO Disk 95 on r510 Pass Code 03 terminal (AEV 3 -> 1/262 & 1/330)
	if (!placeAtEvent(3) || !useResidenceRoomsItem(95))
		return fail("Could not transmit MO Disk 95 on r510 Pass Code 03 terminal");
	dismiss(true);
	if (!_progress.campaign.get(1, 262) || !_progress.campaign.get(1, 330) || _progress.inventory.count(95) != 0)
		return fail("r510 terminal did not set Pass Code 03 (1, 262)");

	// r508: Pull all 3 unlocked prison levers -> sets (4, 78) and unlocks ADR 1 -> r50b
	snapshot = _progress;
	if (!loadRoom(5, 8, &r508Spawn, 0, -1.5708f, &snapshot, false))
		return fail("Could not reload r508 for 3 prison levers");
	if (_doors[1].enabled)
		return fail("r508 prison corridor door ADR 1 was enabled before pulling 3 levers");
	if (!placeAtEvent(0))
		return fail("Could not reach r508 prison levers AEV 0");
	interact();
	dismiss(true);
	dismiss(true);
	if (!_progress.campaign.get(1, 259) || !_progress.campaign.get(1, 261) ||
	    !_progress.campaign.get(1, 263) || !_progress.campaign.get(4, 78) || !_doors[1].enabled)
		return fail("Pulling r508 3 prison levers did not set (4, 78) and enable ADR 1");

	// Volatile Fuel Supply Capsule (111 -> 31): fill in r50a, verify running detonates (_progress.health == 0),
	// restore/reload and walk carefully back to r50f -> supply fuel (1, 270) -> r511 main elevator power (1, 271)!
	snapshot = _progress;
	if (!loadRoom(5, 10, &r50aSpawn, 0, 3.0892f, &snapshot, false))
		return fail("Could not reload r50a for fuel capsule refill");
	if (!placeAtEvent(11))
		return fail("Could not reach r50a refueling device AEV 11");
	interact();
	dismiss(true);
	if (_progress.inventory.count(111) != 0 || _progress.inventory.count(31) != 1 || !_progress.campaign.get(1, 339))
		return fail("r50a refueling device did not fill Capsule 111 -> 31 (1, 339)");

	// Snapshot right after filling volatile capsule 31, then run -> instant fatal explosion!
	snapshot = _progress;
	_keys[0] = true;
	_running = true;
	for (uint t = 0; t < 160 && _progress.health > 0; ++t)
		updateGameplayStep(33);
	_keys[0] = false;
	_running = false;
	if (_progress.health != 0)
		return fail("Running with full Volatile Fuel Capsule (31) did not trigger fatal detonation");

	// Restore/reload and walk (_running = false!) carefully back to r50f to supply fuel
	_progress = snapshot;
	if (!loadRoom(5, 10, &r50aSpawn, 0, 3.0892f, &snapshot, true))
		return fail("Could not restore r50a after volatile capsule explosion");
	_keys[0] = true;
	_running = false;
	for (uint t = 0; t < 24; ++t)
		updateGameplayStep(33);
	_keys[0] = false;
	if (_progress.health == 0 || _progress.inventory.count(31) != 1)
		return fail("Careful walking with Volatile Fuel Capsule (31) unexpectedly detonated");

	snapshot = _progress;
	if (!loadRoom(5, 15, &r50fSpawn, 0, 0.5236f, &snapshot, false))
		return fail("Could not enter r50f with full Fuel Capsule (31)");
	_keys[0] = true;
	_running = false;
	for (uint t = 0; t < 16; ++t)
		updateGameplayStep(33);
	_keys[0] = false;
	if (_progress.health == 0)
		return fail("Walking in r50f with Fuel Capsule (31) detonated");
	if (!placeAtEvent(0))
		return fail("Could not reach r50f Fuel Supplying Device AEV 0");
	interact();
	dismiss(true);
	if (_progress.inventory.count(31) != 0 || !_progress.campaign.get(1, 270))
		return fail("Supplying fuel in r50f did not consume Capsule 31 and set (1, 270)");

	// r511: Activate Main Elevator Power (AEV 2 -> (1, 271))
	snapshot = _progress;
	if (!loadRoom(5, 17, &r511Spawn, 0, 0.0f, &snapshot, false))
		return fail("Could not load r511 Power Room");
	if (!placeAtEvent(2))
		return fail("Could not reach r511 Main Elevator Power terminal AEV 2");
	interact();
	dismiss(true);
	dismiss(true);
	if (!_progress.campaign.get(1, 271))
		return fail("r511 terminal did not initialize Main Elevator Power (1, 271)");

	// r50c -> r515 -> r514 -> r513: Activate Main Lab Elevator, auto-transit r515, fight Tyrant 1 (uEm0b)
	snapshot = _progress;
	if (!loadRoom(5, 12, &r50cSpawn, 0, 1.5708f, &snapshot, false))
		return fail("Could not load r50c");
	if (_doors[2].enabled)
		return fail("r50c main elevator door ADR 2 was open before pressing switch");
	if (!placeAtEvent(0))
		return fail("Could not reach r50c elevator switch AEV 0");
	interact();
	dismiss(true);
	dismiss(true);
	if (!_progress.campaign.get(1, 323) || !_progress.campaign.get(4, 79) || !_doors[2].enabled)
		return fail("Pressing r50c elevator switch did not enable ADR 2 to r515");
	if (!placeAtDoor(2))
		return fail("Could not face r50c -> r515 elevator door");
	useDoor();
	if (_stage != 5 || _room != 21)
		return fail("r50c ADR 2 did not enter r515 Main Lab Elevator");
	for (uint t = 0; t < 40 && _room == 21; ++t)
		updateGameplayStep(50);
	if (_stage != 5 || _room != 20)
		return fail("r515 Main Lab Elevator did not auto-transit to B4F r514");
	if (!placeAtDoor(0))
		return fail("Could not face r514 -> r513 Tyrant lab door");
	useDoor();
	if (_stage != 5 || _room != 19)
		return fail("r514 ADR 0 did not enter r513 Tyrant Lab");

	// r513: Tyrant 1 (uEm0b) Boss Fight (r513-tyrant1.png), Master Key (55), and Emergency Electronic Lock (1, 218)
	dismiss(true); // Wesker confrontation & Tyrant awakening
	if (!_laboratory->tyrantAlive() || _laboratory->enemies().empty() ||
	    _laboratory->enemies()[0].kind != LaboratoryOwner::kLabTyrant1)
		return fail("r513 did not spawn live uEm0b Tyrant 1 boss");
	if (!_doors.empty() && _doors[0].enabled)
		return fail("r513 exit door was unlocked while Tyrant 1 was alive");
	{
		float fy = 0.0f;
		if (floorHeight(_collisionMesh, -110.0f, 340.0f, 2.0f, 45.0f, 45.0f, fy))
			_playerPosition = Math::Vector3d(-110.0f, fy, 340.0f);
		for (uint t = 0; t < 12; ++t)
			updateGameplayStep(33);
		frameTargetForCapture(_laboratory->enemies()[0].position);
		if (!captureScene("r513-tyrant1.png"))
			return fail("Failed to capture r513-tyrant1.png");

		// Defeat Tyrant 1 (2200 HP; Magnum boss damage = 650 -> 4 shots)
		giveLoadedFirearm(_progress.inventory, 11, 6);
		for (uint shot = 0; shot < 6 && _laboratory->tyrantAlive(); ++shot) {
			if (!fireHitAt(_laboratory->enemies()[0].position, 11))
				return fail("Could not land Magnum shot on Tyrant 1 in r513");
		}
		if (_laboratory->tyrantAlive() || !_progress.campaign.get(2, 657))
			return fail("Magnum barrage did not defeat Tyrant 1 (2, 657)");
		for (uint t = 0; t < 45; ++t)
			updateGameplayStep(33);
	}

	// Collect Master Key (55, 3/405, uses = 2) from Wesker's spot AEV 12
	if (!_events[12].enabled || !placeAtEvent(12))
		return fail("Master Key (55) AEV 12 was not enabled/reachable after defeating Tyrant 1");
	interact();
	dismiss(true);
	if (!_progress.campaign.get(3, 405) || _progress.inventory.count(55) != 1)
		return fail("Failed to collect Master Key (55) in r513");

	// Release Emergency Electronic Lock (AEV 9 -> (1, 218) & (4, 80)) -> unlocks r513 exit door
	if (!placeAtEvent(9))
		return fail("Could not reach r513 Emergency Electronic Lock panel AEV 9");
	interact();
	if (!_laboratory->hasPendingDialog())
		return fail("r513 Electronic Lock panel did not open confirmation choice");
	dismiss(true);
	dismiss(true);
	if (!_progress.campaign.get(1, 218) || !_progress.campaign.get(4, 80) || _doors.empty() || !_doors[0].enabled)
		return fail("Releasing r513 Electronic Lock did not set (1, 218) and unlock ADR 0");

	// Exit r513 -> r514 -> verify Self-Destruct (1, 215) activates automatically when Rebecca is alive
	if (!placeAtDoor(0))
		return fail("Could not face unlocked r513 -> r514 door");
	useDoor();
	if (_stage != 5 || _room != 20)
		return fail("r513 ADR 0 did not return to r514");
	dismiss(true);
	if (!_progress.campaign.get(1, 215))
		return fail("Returning to r514 after Tyrant 1 did not activate Self-Destruct (1, 215)");

	// Also verify r511 manual Self-Destruct console for BOTH solo Chris (!(0, 34)) and solo Jill (!(0, 37))
	snapshot = _progress;
	for (uint soloChar = 0; soloChar < 2; ++soloChar) {
		p = snapshot;
		p.character = soloChar;
		p.maxHealth = soloChar ? 960U : 1400U;
		p.health = p.maxHealth;
		p.campaign.set(2, 657, true);
		p.campaign.set(0, 34, false);
		p.campaign.set(0, 37, false);
		p.campaign.set(1, 215, false);
		_progress = p;
		if (!loadRoom(5, 17, &r511Spawn, 0, 0.0f, &p, false))
			return fail("Could not load r511 for solo manual self-destruct test");
		if (!placeAtEvent(3))
			return fail("Could not reach r511 manual self-destruct console AEV 3");
		interact();
		if (!_laboratory->hasPendingDialog())
			return fail("r511 manual self-destruct console did not prompt on solo run");
		dismiss(true);
		dismiss(true);
		if (!_progress.campaign.get(1, 215))
			return fail("r511 manual self-destruct console did not set (1, 215) when solo");
	}
	_progress = snapshot;

	// r50b -> r512: Unlock inner prison cell explicitly with Master Key (55) (ADR 1, key=10, page=47) -> rescue Jill (1, 332)
	{
		p = _progress;
		p.campaign.set(1, 218, false); // Force ADR 1 (Master Key 55 lock) active to test Master Key unlock
		_progress = p;
		if (!loadRoom(5, 11, &r50bLowerSpawn, 5, 3.1939f, &p, false))
			return fail("Could not load r50b lower prison corridor");
		if (_doors.size() < 3 || !_doors[1].enabled)
			return fail("r50b Master Key door ADR 1 was not active");
		if (!placeAtDoor(1))
			return fail("Could not face r50b -> r512 Master Key cell door");
		useDoor();
		dismiss(false);
		if (!_progress.campaign.get(4, 47))
			return fail("Master Key (55) did not unlock r512 inner prison cell (4, 47)");
		useDoor();
		if (_stage != 5 || _room != 18)
			return fail("Unlocked r50b ADR 1 did not enter r512 prison cell");
		dismiss(true);
		if (!_progress.campaign.get(1, 332))
			return fail("Entering r512 did not rescue Jill and set (1, 332)");
		_progress.campaign.set(1, 218, true);
		freeBagItem(_progress.inventory, 55);
	}

	// r501 -> r50d -> r303: Collect & insert Fuse Unit (97) (1/326), press switch (1/327), start 5400-tick 3-minute countdown!
	snapshot = _progress;
	if (!loadRoom(5, 1, &r501Spawn, 0, -1.5708f, &snapshot, false))
		return fail("Could not load r501 Heliport Elevator Corridor");
	if (_doors.size() < 2 || _doors[1].enabled)
		return fail("r501 heliport elevator ADR 1 was open before Fuse Unit (97)");
	if (!placeAtEvent(1))
		return fail("Could not reach r501 Fuse Unit (97) pickup AEV 1");
	interact();
	dismiss(true);
	if (!_progress.campaign.get(3, 241) || _progress.inventory.count(97) != 1)
		return fail("Failed to collect Fuse Unit (97) in r501");

	if (!placeAtEvent(2) || !useResidenceRoomsItem(97))
		return fail("Could not insert Fuse Unit (97) into r501 slot AEV 2");
	dismiss(true);
	if (!_progress.campaign.get(1, 326) || !_progress.campaign.get(4, 74) || _progress.inventory.count(97) != 0)
		return fail("Inserting Fuse Unit (97) did not set (1, 326)");

	if (!placeAtEvent(3))
		return fail("Could not reach r501 heliport elevator switch AEV 3");
	interact();
	if (!_heliportEnding || !_heliportEnding->hasPendingDialog())
		return fail("r501 elevator switch did not prompt confirmation");
	dismiss(true);
	dismiss(true);
	if (!_progress.campaign.get(1, 327) || !_doors[1].enabled ||
	    !_heliportEnding->countdownActive || fabsf(_heliportEnding->countdownTicks - 5400.0f) > 1.0f)
		return fail("r501 switch did not start 3-minute (5400-tick) self-destruct countdown");

	if (!placeAtDoor(1))
		return fail("Could not face r501 -> r50d heliport elevator door");
	useDoor();
	if (_stage != 5 || _room != 13)
		return fail("r501 ADR 1 did not enter r50d elevator shaft");
	for (uint t = 0; t < 30 && _stage == 5; ++t)
		updateGameplayStep(50);
	if (_stage != 3 || _room != 3 || !_heliportEnding->countdownActive || _heliportEnding->countdownTicks >= 5400.0f)
		return fail("r50d did not auto-transit to r303 Heliport with ticking countdown");

	// r303 Heliport (Chris + Jill + Rebecca): Signal Rockets (106) -> Super Tyrant (uEm09) -> 1 HP clamp -> Brad Rocket Launcher (14) -> Result Screen
	if (!placeAtEvent(1))
		return fail("Could not reach r303 Signal Rockets (106) case AEV 1");
	interact();
	dismiss(true);
	if (!_progress.campaign.get(3, 325) || _progress.inventory.count(106) != 1)
		return fail("Failed to collect Signal Rockets (106) on r303 Heliport");

	{
		float helipadY = 0.0f;
		if (floorHeight(_collisionMesh, -40.0f, -40.0f, 0.0f, 45.0f, 45.0f, helipadY))
			_playerPosition = Math::Vector3d(-40.0f, helipadY, -40.0f);
		if (!useResidenceRoomsItem(106) || _progress.inventory.count(106) != 0 ||
		    !_heliportEnding->superTyrantAlive() || _heliportEnding->superTyrantHealth() != 3000U)
			return fail("Launching Signal Rockets (106) did not spawn 3000-HP Super Tyrant (uEm09)");

		const auto superTyrantPos = [&]() -> Math::Vector3d {
			Common::Array<KnifeTarget> stTargets;
			_heliportEnding->collectTargets(stTargets, 0);
			return stTargets.empty() ? Math::Vector3d(160.0f, 0.0f, 180.0f) : stTargets[0].position;
		};

		for (uint t = 0; t < 8; ++t)
			updateGameplayStep(33);
		frameTargetForCapture(superTyrantPos());
		if (!captureScreen("r303-super-tyrant-countdown.png"))
			return fail("Failed to capture r303-super-tyrant-countdown.png");

		// Hit Super Tyrant with 6 Magnum rounds (3300 dmg) + 3 Shotgun shells (930 dmg) > 3000 HP:
		// must strictly clamp at >= 1 HP and trigger Brad's Rocket Launcher drop!
		giveLoadedFirearm(_progress.inventory, 11, 6);
		for (uint s = 0; s < 6; ++s) {
			if (!fireHitAt(superTyrantPos(), 11))
				return fail("Could not hit Super Tyrant with Magnum on r303");
		}
		giveLoadedFirearm(_progress.inventory, 6, 6);
		for (uint s = 0; s < 3; ++s) {
			if (!fireHitAt(superTyrantPos(), 6))
				return fail("Could not hit Super Tyrant with Shotgun on r303");
		}
		if (!_heliportEnding->superTyrantAlive() || _heliportEnding->superTyrantHealth() != 1U ||
		    _progress.campaign.get(1, 352))
			return fail("Normal Magnum/Shotgun hits did not clamp Super Tyrant strictly at 1 HP");
		if (!_heliportEnding->rocketDropped() || _events.empty() || !_events[0].enabled)
			return fail("Brad did not drop Rocket Launcher (14) on helipad AEV 0");

		// Collect Brad's Rocket Launcher (14, 4 rounds, 3/368), equip via inventory, and fire one-shot obliteration!
		if (!placeAtEvent(0))
			return fail("Could not reach dropped Rocket Launcher (14) at r303 AEV 0");
		interact();
		dismiss(true);
		if (!_progress.campaign.get(3, 368) || _progress.inventory.count(14) != 1 || _progress.firearmRounds(14) != 4U)
			return fail("Failed to collect Brad's 4-round Rocket Launcher (14)");

		bool selectedSlot = false;
		for (uint i = 0; i < _progress.inventory.capacity; ++i) {
			if (_progress.inventory.slots[i].item == 14) {
				_inventorySelection = i;
				selectedSlot = true;
				break;
			}
		}
		if (!selectedSlot)
			return fail("Rocket Launcher (14) missing from inventory slots");
		_inventoryOpen = true;
		useInventoryItem();
		_inventoryOpen = false;
		if (_progress.equippedWeapon != 14 || !selectWeaponBank(14))
			return fail("Could not equip Rocket Launcher (14)");

		if (!fireHitAt(superTyrantPos(), 14))
			return fail("Rocket Launcher (14) shot did not connect with Super Tyrant");
		if (_heliportEnding->superTyrantAlive() || !_progress.campaign.get(1, 352) ||
		    _heliportEnding->countdownActive || !_heliportEnding->campaignCompleted ||
		    _heliportEnding->endingPhase() != 1 || _heliportEnding->endingIndex != 0U ||
		    Common::String(_heliportEnding->endingCode()) != "17_b")
			return fail("Rocket Launcher (14) did not obliterate Super Tyrant into Chris Best Ending (17_b)");

		// Advance Epilogue/Credits (Phase 1) -> 1080p-styled RE HD Result Screen (Phase 2)
		sendKey(Common::KEYCODE_RETURN);
		if (_heliportEnding->endingPhase() != 2 || !_heliportEnding->campaignCompleted)
			return fail("Enter did not advance Chris ending from Credits (phase 1) to Result Screen (phase 2)");
		if (!captureScreen("result-screen-chris.png"))
			return fail("Failed to capture result-screen-chris.png");
	}

	// =========================================================================
	// 2. Jill Full Endgame & Heliport Verification (Barry Companion + Best Ending 04 / 21_b)
	// =========================================================================
	p = ProgressState();
	p.startJill(kSupplyNormal);
	p.campaign.set(4, 80, false);
	p.campaign.set(0, 37, true); // Barry alive!
	p.campaign.set(1, 258);
	p.campaign.set(1, 259);
	p.campaign.set(1, 260);
	p.campaign.set(1, 261);
	p.campaign.set(1, 262);
	p.campaign.set(1, 263);
	p.campaign.set(4, 78);
	p.campaign.set(1, 270);
	p.campaign.set(1, 271);
	freeBagItem(p.inventory, 1);
	freeBagItem(p.inventory, 3);
	if (!giveLoadedFirearm(p.inventory, 11, 6) || !giveLoadedFirearm(p.inventory, 6, 6))
		return fail("Could not equip Jill verification firearms");
	_progress = p;
	if (_heliportEnding)
		_heliportEnding->resetSession();

	// r513 (Jill + Barry): Barry fights alongside Jill; defeating Tyrant 1 + releasing (0, 192) -> r514 self-destruct
	if (!loadRoom(5, 19, &r513Spawn, 0, 0.0524f, &_progress, false))
		return fail("Could not load r513 for Jill + Barry");
	dismiss(true);
	if (!_laboratory->tyrantAlive() || !_laboratory->barryAliveInFight() || !_progress.campaign.get(1, 217))
		return fail("r513 Jill + Barry companion state did not initialize");
	for (uint shot = 0; shot < 6 && _laboratory->tyrantAlive(); ++shot) {
		if (!fireHitAt(_laboratory->enemies()[0].position, 11))
			return fail("Jill could not land Magnum shot on Tyrant 1");
	}
	if (_laboratory->tyrantAlive() || !_progress.campaign.get(2, 657) || !_laboratory->barryAliveInFight())
		return fail("Jill Tyrant 1 victory did not preserve Barry companion");
	if (!placeAtEvent(9))
		return fail("Jill could not reach r513 Electronic Lock panel");
	interact();
	dismiss(true);
	dismiss(true);
	if (!_progress.campaign.get(0, 192) || !_doors[0].enabled)
		return fail("Jill r513 Electronic Lock panel did not set (0, 192)");

	if (!placeAtDoor(0))
		return fail("Jill could not face r513 -> r514 door");
	useDoor();
	dismiss(true);
	if (_stage != 5 || _room != 20 || !_progress.campaign.get(1, 215))
		return fail("Jill + Barry entering r514 did not trigger Self-Destruct (1, 215)");

	// Rescue Chris in r512 via unlocked electronic prison door ADR 2 -> (1, 332)
	snapshot = _progress;
	if (!loadRoom(5, 11, &r50bLowerSpawn, 5, 3.1939f, &snapshot, false))
		return fail("Could not load r50b for Jill rescuing Chris");
	if (_doors.size() < 3 || !_doors[2].enabled || !placeAtDoor(2))
		return fail("r50b electronic prison cell door ADR 2 was not reachable for Jill");
	useDoor();
	dismiss(true);
	useDoor();
	dismiss(true);
	if (_stage != 5 || _room != 18 || !_progress.campaign.get(1, 332))
		return fail("Jill did not rescue Chris in r512 (1, 332)");

	// r501 -> r50d -> r303 Heliport as Jill
	snapshot = _progress;
	if (!loadRoom(5, 1, &r501Spawn, 0, -1.5708f, &snapshot, false))
		return fail("Could not load r501 for Jill");
	if (!placeAtEvent(1))
		return fail("Jill could not reach r501 Fuse Unit (97)");
	interact();
	dismiss(true);
	if (!placeAtEvent(2) || !useResidenceRoomsItem(97))
		return fail("Jill could not insert Fuse Unit (97) in r501");
	dismiss(true);
	if (!placeAtEvent(3))
		return fail("Jill could not reach r501 elevator switch");
	interact();
	dismiss(true);
	dismiss(true);
	if (!placeAtDoor(1))
		return fail("Jill could not face r501 -> r50d door");
	useDoor();
	for (uint t = 0; t < 30 && _stage == 5; ++t)
		updateGameplayStep(50);
	if (_stage != 3 || _room != 3 || !_heliportEnding->countdownActive)
		return fail("Jill did not arrive on r303 Heliport with active countdown");

	if (!placeAtEvent(1))
		return fail("Jill could not reach r303 Signal Rockets (106)");
	interact();
	dismiss(true);
	{
		float helipadY = 0.0f;
		if (floorHeight(_collisionMesh, -40.0f, -40.0f, 0.0f, 45.0f, 45.0f, helipadY))
			_playerPosition = Math::Vector3d(-40.0f, helipadY, -40.0f);
		if (!useResidenceRoomsItem(106) || !_heliportEnding->superTyrantAlive())
			return fail("Jill Signal Rockets (106) did not spawn Super Tyrant");

		const auto jillSuperTyrantPos = [&]() -> Math::Vector3d {
			Common::Array<KnifeTarget> stTargets;
			_heliportEnding->collectTargets(stTargets, 0);
			return stTargets.empty() ? Math::Vector3d(160.0f, 0.0f, 180.0f) : stTargets[0].position;
		};
		giveLoadedFirearm(_progress.inventory, 11, 6);
		for (uint s = 0; s < 6; ++s) {
			if (!fireHitAt(jillSuperTyrantPos(), 11))
				return fail("Jill Magnum hit failed against Super Tyrant");
		}
		if (!_heliportEnding->superTyrantAlive() || _heliportEnding->superTyrantHealth() != 1U ||
		    !_heliportEnding->rocketDropped())
			return fail("Jill normal-weapon 1 HP clamp or Brad Rocket Launcher drop failed");

		if (!placeAtEvent(0))
			return fail("Jill could not reach dropped Rocket Launcher (14)");
		interact();
		dismiss(true);
		if (!_progress.equipWeapon(14) || !selectWeaponBank(14) || !fireHitAt(jillSuperTyrantPos(), 14))
			return fail("Jill could not equip and fire Rocket Launcher (14) at Super Tyrant");

		if (_heliportEnding->superTyrantAlive() || !_progress.campaign.get(1, 352) ||
		    !_heliportEnding->campaignCompleted || _heliportEnding->endingPhase() != 1 ||
		    _heliportEnding->endingIndex != 4U || Common::String(_heliportEnding->endingCode()) != "21_b")
			return fail("Jill Rocket Launcher kill did not enter Jill Best Ending (04 / 21_b)");

		// Advance Phase 1 -> Phase 2 via timer progression (240 units)
		for (uint t = 0; t < 90 && _heliportEnding->endingPhase() == 1; ++t)
			updateGameplayStep(100);
		if (_heliportEnding->endingPhase() != 2 || !_heliportEnding->campaignCompleted)
			return fail("Jill Epilogue/Credits timer did not advance into Result Screen (phase 2)");
		if (!captureScreen("result-screen-jill.png"))
			return fail("Failed to capture result-screen-jill.png");
	}

	// =========================================================================
	// 3. Verify All Remaining Solo & Non-Self-Destruct Ending Branches (01..03, 05..07)
	// =========================================================================
	struct EndingSpec {
		uint character;
		bool partnerRescued;
		bool sidekickAlive;
		uint expectedIndex;
		const char *expectedCode;
	};
	static const EndingSpec branches[] = {
		{0, false, true,  1, "18_b"},
		{0, true,  false, 2, "19_b"},
		{0, false, false, 3, "20_b"},
		{1, false, true,  5, "22_b"},
		{1, true,  false, 6, "23_b"},
		{1, false, false, 7, "24_b"}
	};
	for (uint bi = 0; bi < ARRAYSIZE(branches); ++bi) {
		const EndingSpec &b = branches[bi];
		p = ProgressState();
		if (b.character == 0)
			p.startChris(kSupplyNormal);
		else
			p.startJill(kSupplyNormal);
		p.campaign.set(1, 215, false); // Non-self-destruct heliport extraction
		p.campaign.set(1, 332, b.partnerRescued);
		p.campaign.set(0, b.character == 0 ? 34U : 37U, b.sidekickAlive);
		_progress = p;
		if (_heliportEnding)
			_heliportEnding->resetSession();
		if (!loadRoom(3, 3, &r303Spawn, 0, -0.2618f, &_progress, false))
			return fail("Could not load r303 for non-self-destruct ending branch verification");
		if (!placeAtEvent(1))
			return fail("Could not reach Signal Rockets (106) for ending branch verification");
		interact();
		dismiss(true);
		if (!useResidenceRoomsItem(106))
			return fail("Could not launch Signal Rockets (106) for non-self-destruct ending");
		if (!_heliportEnding->campaignCompleted || _heliportEnding->endingPhase() != 1 ||
		    _heliportEnding->endingIndex != b.expectedIndex ||
		    Common::String(_heliportEnding->endingCode()) != b.expectedCode)
			return fail("Solo/no-self-destruct ending branch index or movie code mismatch");
		sendKey(Common::KEYCODE_RETURN);
		if (_heliportEnding->endingPhase() != 2)
			return fail("Solo/no-self-destruct ending did not advance to Result Screen (phase 2)");
	}

	return true;
}

} // namespace HD
} // namespace Reevengi
