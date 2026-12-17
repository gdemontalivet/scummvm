/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/residenceaqua.h"
#include "engines/reevengi/hd/residencebath.h"
#include "engines/reevengi/hd/residenceplant.h"
#include "engines/reevengi/hd/residenceshelf.h"
#include "engines/reevengi/hd/residencebridge.h"
#include "engines/reevengi/hd/residencebookcase.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
#include <cmath>

namespace Reevengi {
namespace HD {

bool ProbeEngine::verifyResidenceCampaign() {
	const auto fail = [&](const char *m) {
		warning("HD Residence full campaign detail: %s (%s)", m, _status.c_str());
		_status = m;
		return false;
	};
	const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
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
	uint32 lastInputMs = _system->getMillis();
	const auto sendKey = [&](Common::KeyCode code) {
		Common::Event ev;
		ev.type = Common::EVENT_KEYDOWN;
		ev.kbd.keycode = code;
		handleInputEvent(ev, lastInputMs);
		ev.type = Common::EVENT_KEYUP;
		handleInputEvent(ev, lastInputMs);
	};
	const auto areaBandMatches = [](int floor, uint height, float y) {
		const int band = int(y * 0.02f + 0.125f);
		return !height || (band >= floor && band < floor + int(height));
	};
	const auto placeAtEvent = [&](uint idx, bool pickup = false) -> bool {
		if (idx >= _events.size() || !_events[idx].enabled || _events[idx].polygon.empty())
			return false;
		const RoomEvent &ev = _events[idx];
		float cx = 0.0f, cz = 0.0f;
		for (uint i = 0; i < ev.polygon.size(); ++i) {
			cx += ev.polygon[i].getX();
			cz += ev.polygon[i].getY();
		}
		cx /= float(ev.polygon.size());
		cz /= float(ev.polygon.size());

		Common::Array<Math::Vector2d> cands;
		cands.push_back(Math::Vector2d(cx, cz));
		for (uint i = 0; i < ev.polygon.size(); ++i) {
			const Math::Vector2d &a = ev.polygon[i];
			const Math::Vector2d &b = ev.polygon[(i + 1) % ev.polygon.size()];
			const float mx = 0.5f * (a.getX() + b.getX());
			const float mz = 0.5f * (a.getY() + b.getY());
			const float dx = mx - cx, dz = mz - cz;
			const float dl = MAX(1.0f, sqrtf(dx * dx + dz * dz));
			const float steps[3] = {12.0f, 22.0f, 32.0f};
			for (uint s = 0; s < 3; ++s)
				cands.push_back(Math::Vector2d(mx + dx / dl * steps[s], mz + dz / dl * steps[s]));
		}
		const float radii[2] = {15.0f, 28.0f};
		for (uint r = 0; r < 2; ++r) {
			for (uint k = 0; k < 8; ++k) {
				const float ang = float(k) * float(M_PI * 0.25);
				cands.push_back(Math::Vector2d(cx + sinf(ang) * radii[r], cz + cosf(ang) * radii[r]));
			}
		}

		const float refYs[3] = {
			float(ev.floor) * 50.0f + (ev.height ? float(ev.height) * 25.0f : 0.0f),
			float(ev.floor) * 50.0f,
			_playerPosition.y()
		};
		for (uint ry = 0; ry < 3; ++ry) {
			for (uint c = 0; c < cands.size(); ++c) {
				float g = refYs[ry];
				if (!floorHeight(_collisionMesh, cands[c].getX(), cands[c].getY(), refYs[ry], 75.0f, 75.0f, g))
					continue;
				if (!areaBandMatches(ev.floor, ev.height, g))
					continue;
				const Math::Vector3d pos(cands[c].getX(), g, cands[c].getY());
				if (ev.areaType == 0) {
					if (!insidePolygon(ev.polygon, pos.x(), pos.z()))
						continue;
					_playerPosition = pos;
					_playerYaw = 0.0f;
					if (_automaticCamera) {
						const uint cut = uint(selectCamera(_cameraRegions, _playerPosition, int(_cameraIndex)));
						if (cut != _cameraIndex && cut < _cameras.size())
							loadBackground(cut);
					}
					return updatePose();
				}
				for (uint k = 0; k < 16; ++k) {
					const float yw = float(k) * float(M_PI / 8.0);
					const bool ok = pickup
						? canReachWorldPickup(_stage, _room, ev, pos, yw)
						: (canReachEvent(ev, pos, yw) || canReachWorldPickup(_stage, _room, ev, pos, yw));
					if (ok) {
						_playerPosition = pos;
						_playerYaw = yw;
						if (_automaticCamera) {
							const uint cut = uint(selectCamera(_cameraRegions, _playerPosition, int(_cameraIndex)));
							if (cut != _cameraIndex && cut < _cameras.size())
								loadBackground(cut);
						}
						return updatePose();
					}
				}
			}
		}
		return false;
	};
	const auto ensureShotgunLoaded = [&]() {
		if (_progress.equippedWeapon != 6 && !_progress.equipWeapon(6))
			return false;
		if (_progress.firearmRounds(6) > 0)
			return true;
		if (_progress.inventory.count(18) == 0 && !_progress.inventory.add(18, 30, 255))
			return false;
		return _progress.reloadFirearm();
	};
	const auto fireShotgunAt = [&](const Math::Vector3d &standPos, const Math::Vector3d &targetPos) -> bool {
		if (!ensureShotgunLoaded())
			return false;
		Math::Vector3d pos = standPos;
		float g = pos.y();
		if (floorHeight(_collisionMesh, pos.x(), pos.z(), pos.y(), 60.0f, 60.0f, g))
			pos.y() = g;
		_playerPosition = pos;
		_playerYaw = atan2f(targetPos.x() - pos.x(), targetPos.z() - pos.z());
		if (!updatePose())
			return false;
		const uint heights[3] = {1, 2, 0};
		for (uint i = 0; i < 3; ++i) {
			if (applyHandgunContact(heights[i], _playerPosition, _playerYaw, _playerBonePose)) {
				_progress.fireFirearm();
				return true;
			}
		}
		return false;
	};

	// 1. r407: Bathroom stall ambush trigger, stall door burst, zombie 575 pursuit & defeat (2/575)
	{
		ProgressState p;
		p.startChris();
		if (!p.collectPickup(6, 6, 19) || !p.inventory.add(18, 60, 255) || !p.equipWeapon(6))
			return fail("Could not prepare r407 Shotgun combat fixture");
		_progress = p;
		const Math::Vector3d r407Spawn(-297.788f, 0.0f, -46.064f);
		if (!loadRoom(4, 0x07, &r407Spawn, 0, -3.1416f, &p, false))
			return fail("Could not load r407");
		if (!_residenceAqua || _residenceAqua->failed() || !_events[5].enabled || !_doors[0].enabled)
			return fail("r407 ResidenceAquaOwner did not arm bathroom stall ambush");

		// Step into AEV[5] trigger zone -> arms 100-tick stall ambush timer (1/176)
		if (!placeAtEvent(5))
			return fail("Could not step into r407 ambush trigger AEV 5");
		updateGameplayStep(33);
		if (!_progress.campaign.get(1, 176) || _events[5].enabled)
			return fail("r407 ambush trigger did not set 1/176");

		// Count down the 100-unit stall timer, then stand on cut 0 outside AEV[3] to trigger door burst (1/177)
		for (uint t = 0; t < 120; ++t)
			updateGameplayStep(33);
		_playerPosition = Math::Vector3d(-180.0f, 0.004f, -100.0f);
		_playerYaw = -0.7854f;
		loadBackground(0);
		updatePose();
		updateGameplayStep(33);
		if (!_progress.campaign.get(1, 177) || _doors[0].enabled || !residenceBeesBusy())
			return fail("r407 stall door burst did not trigger 1/177 or lock ADR 0 during burst");

		// Advance through the ~30-unit stall door burst until live pursuit begins
		for (uint t = 0; t < 60 && residenceBeesBusy(); ++t)
			updateGameplayStep(33);
		if (residenceBeesBusy() || !_doors[0].enabled)
			return fail("r407 stall door burst did not finish and restore ADR 0");

		Common::Array<KnifeTarget> targetsBefore, targetsAfterWalk;
		_residenceAqua->collectTargets(targetsBefore, 0);
		if (targetsBefore.size() != 1)
			return fail("r407 zombie 575 did not become targetable after stall door burst");
		const Math::Vector3d startZPos = targetsBefore[0].position;
		for (uint t = 0; t < 18; ++t)
			updateGameplayStep(33);
		_residenceAqua->collectTargets(targetsAfterWalk, 0);
		if (targetsAfterWalk.size() != 1 || (targetsAfterWalk[0].position - startZPos).length() < 1.0f)
			return fail("r407 zombie 575 did not actively pursue player");

		// Defeat zombie 575 with live Shotgun combat -> sets 2/575
		for (uint shot = 0; shot < 6 && !_progress.campaign.get(2, 575); ++shot) {
			Common::Array<KnifeTarget> curTargets;
			_residenceAqua->collectTargets(curTargets, 0);
			if (curTargets.empty())
				break;
			const Math::Vector3d zPos = curTargets[0].position;
			const Math::Vector3d standPos(zPos.x(), 0.0f, zPos.z() - 95.0f);
			if (!fireShotgunAt(standPos, zPos))
				return fail("Live Shotgun shot missed r407 zombie 575");
		}
		Common::Array<KnifeTarget> targetsDead;
		_residenceAqua->collectTargets(targetsDead, 0);
		if (!_progress.campaign.get(2, 575) || !targetsDead.empty())
			return fail("Defeating r407 zombie 575 did not set 2/575 and retire target");
	}

	// 2. r411: Diagonal ladders, Aqua Ring Map (308, 3/472), & 7-state oil pressure/shutter/valve drainage
	{
		ProgressState p;
		p.startChris();
		_progress = p;
		const Math::Vector3d r411Spawn(-742.131f, 900.0f, 612.806f);
		if (!loadRoom(4, 0x11, &r411Spawn, 0, -2.3562f, &p, false))
			return fail("Could not load r411");
		if (!_residenceAqua || _residenceAqua->failed() || _residenceAqua->puzzleState() != 0 || _doors[0].enabled)
			return fail("r411 Control Room did not initialize in flooded state 0");

		// Diagonal ladder DOWN (AEV[4]: upper floor Y~900 -> lower floor Y~300)
		if (!placeAtEvent(4))
			return fail("Could not reach r411 upper diagonal ladder AEV 4");
		interact();
		if (fabsf(_playerPosition.y() - 300.0f) > 25.0f)
			return fail("r411 diagonal ladder down did not descend to Y~300");

		// Diagonal ladder UP (AEV[0]: lower floor Y~300 -> upper floor Y~900)
		if (!placeAtEvent(0))
			return fail("Could not reach r411 lower diagonal ladder AEV 0");
		interact();
		if (fabsf(_playerPosition.y() - 900.0f) > 25.0f)
			return fail("r411 diagonal ladder up did not climb to Y~900");

		// Descend back to Y~300 for Aqua Ring Map & 7-state drainage sequence
		if (!placeAtEvent(4))
			return fail("Could not re-enter r411 upper diagonal ladder AEV 4");
		interact();
		if (fabsf(_playerPosition.y() - 300.0f) > 25.0f)
			return fail("r411 second ladder descent failed");

		// Aqua Ring Map (308, 3/472) at AEV[16]
		if (!placeAtEvent(16, true))
			return fail("Could not reach r411 Aqua Ring Map AEV 16");
		interact();
		if (_dialogPages.empty())
			return fail("r411 Aqua Ring Map did not prompt pickup");
		dismiss(true);
		if (!_progress.campaign.get(3, 472) || _events[16].enabled)
			return fail("Collecting Aqua Ring Map 308 did not set 3/472");

		// State 0 -> 1: Main Drain Switch (AEV[1]) triggers Neptune emergency countdown
		if (!placeAtEvent(1))
			return fail("Could not reach r411 Main Drain Switch AEV 1");
		interact();
		if (_dialogPages.empty())
			return fail("r411 Main Drain Switch did not prompt");
		dismiss(true);
		if (_residenceAqua->puzzleState() != 1 || _doors[1].enabled || _progress.campaign.get(4, 42))
			return fail("r411 state 0->1 did not activate emergency lockdown");
		for (uint t = 0; t < 10; ++t)
			updateGameplayStep(33);

		// State 1 -> 2: Safety Terminal #1 (AEV[3])
		if (!placeAtEvent(3))
			return fail("Could not reach r411 Safety Terminal AEV 3");
		interact();
		if (_dialogPages.empty())
			return fail("r411 Safety Terminal #1 did not prompt");
		dismiss(true);
		if (_residenceAqua->puzzleState() != 2)
			return fail("r411 Safety Terminal #1 did not advance puzzleState to 2");

		// State 2 -> 3: Pressure Shelter Lever jam (AEV[2])
		if (!placeAtEvent(2))
			return fail("Could not reach r411 Pressure Shelter Lever AEV 2");
		interact();
		if (_dialogPages.empty())
			return fail("r411 Pressure Shelter Lever did not prompt jam");
		dismiss(true);
		if (_residenceAqua->puzzleState() != 3)
			return fail("r411 shutter jam did not advance puzzleState to 3");

		// State 3 -> 4: Oil Pressure Valve Selector menu (AEV[11], target valve 1 -> KEYCODE_2 + KEYCODE_RETURN)
		_residenceAqua->setTargetValveForVerify(1);
		if (!placeAtEvent(11))
			return fail("Could not reach r411 Oil Pressure Valve Selector AEV 11");
		interact();
		if (_dialogPages.empty())
			return fail("r411 Valve Selector did not open notice before menu");
		dismiss(true);
		if (!_residenceAqua->valveMenuOpen())
			return fail("r411 Valve Selector menu did not open");
		sendKey(Common::KEYCODE_2);
		if (!captureScreen("r411-valve-menu.png"))
			return fail("Failed to capture r411-valve-menu.png");
		sendKey(Common::KEYCODE_RETURN);
		if (_residenceAqua->valveMenuOpen() || _residenceAqua->puzzleState() != 4)
			return fail("Selecting Valve 2 in r411 menu did not advance puzzleState to 4");

		// State 4 -> 5: Safety Terminal #2 (AEV[3])
		if (!placeAtEvent(3))
			return fail("Could not reach r411 Safety Terminal #2");
		interact();
		if (_dialogPages.empty())
			return fail("r411 Safety Terminal #2 did not prompt");
		dismiss(true);
		if (_residenceAqua->puzzleState() != 5)
			return fail("r411 Safety Terminal #2 did not advance puzzleState to 5");

		// State 5 -> 6: Pressure Shelter Lever close (AEV[2])
		if (!placeAtEvent(2))
			return fail("Could not reach r411 Pressure Shelter Lever to close shutter");
		interact();
		if (_dialogPages.empty())
			return fail("r411 Pressure Shelter Lever close did not prompt");
		dismiss(true);
		if (_residenceAqua->puzzleState() != 6)
			return fail("r411 shutter close did not advance puzzleState to 6");

		// State 6 -> 7: Main Drain Switch finish (AEV[1]) -> sets 1/320, 4/73, 4/42
		if (!placeAtEvent(1))
			return fail("Could not reach r411 Main Drain Switch to finish drainage");
		interact();
		if (_dialogPages.empty())
			return fail("r411 Main Drain Switch finish did not prompt");
		dismiss(true);
		if (_residenceAqua->puzzleState() != 7 || !_progress.campaign.get(1, 320) ||
		    !_progress.campaign.get(4, 73) || !_progress.campaign.get(4, 42) ||
		    !_doors[0].enabled || !_doors[1].enabled)
			return fail("r411 drainage completion did not set 1/320, 4/73, 4/42 and unlock exits");
	}

	// 3. r40e: Flooded uEm40 swimming sharks & Drained uEm40 beached sharks + live firearm hit damage
	{
		ProgressState pFlooded;
		pFlooded.startChris();
		if (!pFlooded.collectPickup(6, 6, 19) || !pFlooded.inventory.add(18, 60, 255) || !pFlooded.equipWeapon(6))
			return fail("Could not prepare r40e Shotgun fixture");
		_progress = pFlooded;
		const Math::Vector3d r40eSpawn(-13.482f, 800.0f, -1182.366f);
		if (!loadRoom(4, 0x0e, &r40eSpawn, 0, -6.0738f, &pFlooded, false))
			return fail("Could not load flooded r40e");
		if (!_residenceAqua || _residenceAqua->failed() || !_residenceWater.loaded)
			return fail("Flooded r40e water or ResidenceAquaOwner missing");

		Common::Array<KnifeTarget> swimTargets;
		_residenceAqua->collectTargets(swimTargets, 0);
		if (swimTargets.size() != 2)
			return fail("Flooded r40e did not spawn 2 targetable swimming uEm40 sharks");

		_playerPosition = Math::Vector3d(321.4f, 800.0f, -829.3f);
		_playerYaw = atan2f(swimTargets[0].position.x() - _playerPosition.x(),
		                    swimTargets[0].position.z() - _playerPosition.z());
		loadBackground(uint(selectCamera(_cameraRegions, _playerPosition, int(_cameraIndex))));
		updatePose();
		for (uint t = 0; t < 8; ++t)
			updateGameplayStep(33);
		if (!captureScene("r40e-sharks-flooded.png"))
			return fail("Failed to capture r40e-sharks-flooded.png");

		// Live firearm hit #1 wounds swimming shark 645 (800 -> 380 HP); hit #2 defeats it (2/645)
		swimTargets.clear();
		_residenceAqua->collectTargets(swimTargets, 0);
		if (swimTargets.empty() || !fireShotgunAt(Math::Vector3d(321.4f, 800.0f, -829.3f), swimTargets[0].position))
			return fail("Live firearm shot #1 did not hit swimming shark in flooded r40e");
		if (_progress.campaign.get(2, 645))
			return fail("Single Shotgun hit prematurely killed 800-HP swimming shark 645");
		swimTargets.clear();
		_residenceAqua->collectTargets(swimTargets, 0);
		if (swimTargets.empty() || !fireShotgunAt(Math::Vector3d(321.4f, 800.0f, -829.3f), swimTargets[0].position))
			return fail("Live firearm shot #2 did not hit swimming shark in flooded r40e");
		Common::Array<KnifeTarget> afterSwimKill;
		_residenceAqua->collectTargets(afterSwimKill, 0);
		if (!_progress.campaign.get(2, 645) || afterSwimKill.size() != 1)
			return fail("Flooded r40e firearm hits did not defeat swimming shark 645 (2/645)");

		// Drained r40e (1/320) with surviving shark 645 now beached and flopping at (-216.68, 800, 599.32)
		ProgressState pDrained;
		pDrained.startChris();
		pDrained.campaign.set(1, 320);
		if (!pDrained.collectPickup(6, 6, 19) || !pDrained.inventory.add(18, 30, 255) || !pDrained.equipWeapon(6))
			return fail("Could not prepare drained r40e Shotgun fixture");
		_progress = pDrained;
		if (!loadRoom(4, 0x0e, &r40eSpawn, 0, -6.0738f, &pDrained, true))
			return fail("Could not load drained r40e");
		if (!_residenceAqua || _residenceAqua->failed() || _residenceWater.loaded)
			return fail("Drained r40e retained water or failed ResidenceAquaOwner");

		Common::Array<KnifeTarget> beachTargets;
		_residenceAqua->collectTargets(beachTargets, 0);
		if (beachTargets.size() != 1)
			return fail("Drained r40e did not spawn flopping beached uEm40 shark 645");

		_playerPosition = Math::Vector3d(-216.7f, 800.0f, 489.3f);
		_playerYaw = atan2f(beachTargets[0].position.x() - _playerPosition.x(),
		                    beachTargets[0].position.z() - _playerPosition.z());
		loadBackground(uint(selectCamera(_cameraRegions, _playerPosition, int(_cameraIndex))));
		updatePose();
		for (uint t = 0; t < 10; ++t)
			updateGameplayStep(33);
		if (!captureScene("r40e-sharks-drained.png"))
			return fail("Failed to capture r40e-sharks-drained.png");

		if (!fireShotgunAt(Math::Vector3d(-216.7f, 800.0f, 489.3f), beachTargets[0].position))
			return fail("Live firearm shot did not hit beached shark in drained r40e");
		beachTargets.clear();
		_residenceAqua->collectTargets(beachTargets, 0);
		if (!_progress.campaign.get(2, 645) || !beachTargets.empty())
			return fail("Shooting beached shark 645 in drained r40e did not set 2/645");
	}

	// 4. r412: Assault Shotgun (13), electrical shock, pushing control box (1/193), Neptune electrocution (2/640), & Gallery Key (30, 3/384)
	{
		ProgressState p;
		p.startChris();
		p.campaign.set(1, 320);
		p.campaign.set(0, 98); // Richard serum survival gate for Assault Shotgun (13)
		_progress = p;
		const Math::Vector3d r412Spawn(-292.833f, 200.0f, -850.499f);
		if (!loadRoom(4, 0x12, &r412Spawn, 0, -4.4506f, &p, false))
			return fail("Could not load r412");
		if (!_residenceAqua || _residenceAqua->failed() || !_events[7].enabled)
			return fail("r412 did not spawn Richard's Assault Shotgun on AEV 7");

		// Collect Richard's Assault Shotgun (item 13, 10 rounds, collectedBit 3/401)
		if (!placeAtEvent(7, true))
			return fail("Could not reach r412 Assault Shotgun AEV 7");
		interact();
		if (_dialogPages.empty())
			return fail("r412 Assault Shotgun AEV 7 did not prompt pickup");
		dismiss(true);
		if (!_progress.campaign.get(3, 401) || _progress.inventory.count(13) != 1 || _progress.firearmRounds(13) != 10)
			return fail("Richard's Assault Shotgun (item 13) was not collected with 10 rounds");

		// Inspect AEV[2] -> reveals Gallery Key in flooded pit (1/192)
		if (!placeAtEvent(2))
			return fail("Could not reach r412 catwalk AEV 2");
		interact();
		if (!_progress.campaign.get(1, 192) || !_events[5].enabled)
			return fail("r412 AEV 2 did not reveal Gallery Key (1/192)");

		// Pull generator lever DOWN while control box is still on catwalk -> sets 1/194 without electrocution
		interact();
		if (_dialogPages.empty())
			return fail("r412 generator lever did not prompt pull-down");
		dismiss(true);
		if (!_progress.campaign.get(1, 194) || _progress.campaign.get(1, 195))
			return fail("r412 generator lever did not energize unpushed control box (1/194)");

		// Attempt to push live control box (AEV[4]) -> electric shock recoil (-15 HP) & refuses push
		const uint hpBeforeShock = _progress.health;
		_playerPosition = Math::Vector3d(-399.524f, 200.0f, 837.870f);
		_playerYaw = 0.0f;
		updatePose();
		interact();
		if (_progress.health >= hpBeforeShock || _progress.campaign.get(1, 193) || _dialogPages.empty())
			return fail("Touching energized control box in r412 did not shock player and refuse push");
		dismiss(true);

		// Raise generator lever UP to cut power (!(1, 194))
		_playerPosition = Math::Vector3d(-383.366f, 200.0f, 683.583f);
		_playerYaw = 0.0f;
		updatePose();
		interact();
		if (_dialogPages.empty())
			return fail("r412 generator lever did not prompt shut-off");
		dismiss(true);
		if (_progress.campaign.get(1, 194))
			return fail("r412 generator lever did not turn power off");

		// Push control box into water (1/193) via forward push against r4123_emseob into AEV[4]
		_playerPosition = Math::Vector3d(-431.81f, 200.0f, 809.97f);
		_playerYaw = 0.9045f;
		updatePose();
		_keys[0] = true;
		for (uint t = 0; t < 35 && !_progress.campaign.get(1, 193); ++t)
			updateGameplayStep(33);
		_keys[0] = false;
		if (!_progress.campaign.get(1, 193) || _events[4].enabled)
			return fail("Pushing r412 control box did not drop it into water (1/193)");

		// Pull generator lever (AEV[3]) -> electrocutes Neptune 640 (1/194, 1/195, 2/640)
		if (!placeAtEvent(3))
			return fail("Could not reach r412 generator lever AEV 3");
		interact();
		if (_dialogPages.empty())
			return fail("r412 generator lever did not prompt after pushing box");
		dismiss(true);
		if (!_progress.campaign.get(1, 194) || !_progress.campaign.get(1, 195) || !_progress.campaign.get(2, 640))
			return fail("Pulling r412 lever with submerged box did not electrocute Neptune (1/194, 1/195, 2/640)");
		if (!captureScene("r412-neptune-electrocuted.png"))
			return fail("Failed to capture r412-neptune-electrocuted.png");
		for (uint t = 0; t < 40; ++t)
			updateGameplayStep(33);

		// Step down into tank via AEV[0] and collect Gallery Key (item 30, 3/384) at AEV[5]
		_playerPosition = Math::Vector3d(-285.0f, 200.0f, 760.0f);
		_playerYaw = 1.5708f;
		updatePose();
		interact();
		if (_playerPosition.y() >= 120.0f)
			return fail("r412 AEV 0 did not step down into drained Neptune tank");
		if (!placeAtEvent(5, true))
			return fail("Could not reach r412 Gallery Key AEV 5");
		interact();
		if (_dialogPages.empty())
			return fail("r412 Gallery Key AEV 5 did not prompt pickup");
		dismiss(true);
		if (!_progress.campaign.get(3, 384) || _progress.inventory.count(30) != 1)
			return fail("Gallery Key (item 30, 3/384) was not collected in r412");
	}

	// 5. r401 & r402: Hanging researcher prop (!1/178), r4010_ob collision, Suicide Note (210 -> 3/339 & 3/491), & Jill r402 task102 rope-snap -> floor zombie 529
	{
		ProgressState p;
		p.startChris();
		_progress = p;
		const Math::Vector3d r401Spawn(-322.906f, -0.249f, 129.989f);
		if (!loadRoom(4, 0x01, &r401Spawn, 0, 1.6232f, &p, false))
			return fail("Could not load r401");
		if (!_residencePlant || _residencePlant->failed() || !_events[2].enabled)
			return fail("r401 Suicide Note AEV 2 did not initialize");
		if (!_residencePlant->hangingManPresent() || !_enemies.actors.empty() || _residencePlant->targetCount() != 0)
			return fail("r401 hanging researcher prop did not initialize cleanly when !1/178");

		// Auxiliary obstacle r4010_ob blocks walking through the dangling legs at (32.0f, 0.0f, 132.0f)
		Math::Vector3d obProbe(-20.0f, -0.249f, 132.0f);
		moveInRoom(_collisionMesh, obProbe, Math::Vector3d(52.0f, 0.0f, 0.0f));
		if ((obProbe - Math::Vector3d(32.0f, obProbe.y(), 132.0f)).length() < 15.0f)
			return fail("r4010_ob auxiliary obstacle did not block walking into (32, 0, 132)");

		// Step into cut 1 (-300.0f, 0.0f, 120.0f) facing (39.3f, 0.0f, 125.3f), tick 10 frames for swaying clip 94, and capture
		_playerPosition = Math::Vector3d(-300.0f, 0.0f, 120.0f);
		float g = _playerPosition.y();
		if (floorHeight(_collisionMesh, _playerPosition.x(), _playerPosition.z(), 0.0f, 40.0f, 40.0f, g))
			_playerPosition.y() = g;
		_playerYaw = atan2f(39.3f - _playerPosition.x(), 125.3f - _playerPosition.z());
		if (!loadBackground(1) || !updatePose())
			return fail("Could not set up r401 cut 1 view of hanging researcher");
		const Common::Array<Math::Vector3d> poseBefore = _residencePlant->hangingManPose();
		const float frameBefore = _residencePlant->hangingFrame();
		if (poseBefore.empty())
			return fail("r401 hanging researcher initial pose is empty");
		for (uint t = 0; t < 10; ++t)
			updateGameplayStep(33);
		const Common::Array<Math::Vector3d> &poseAfter = _residencePlant->hangingManPose();
		bool poseMoved = false;
		for (uint v = 0; v < poseAfter.size() && v < poseBefore.size(); ++v) {
			if ((poseAfter[v] - poseBefore[v]).length() > 0.01f) {
				poseMoved = true;
				break;
			}
		}
		if (_residencePlant->hangingFrame() <= frameBefore || !poseMoved)
			return fail("r401 hanging researcher clip 94 sway pose did not advance over 10 frames");
		loadBackground(1);
		if (!captureScene("r401-hanging-man.png"))
			return fail("Failed to capture r401-hanging-man.png");

		if (!placeAtEvent(2))
			return fail("Could not reach r401 Suicide Note AEV 2");
		// Desk holds both Handgun Magazine (AEV 3, 3/256) and Suicide Note (AEV 2, 3/339 & 3/491);
		// active bag pickup priority takes the clip first if overlapping, then opens the note.
		interact();
		if (_dialogPages.empty())
			return fail("r401 desk interaction did not open dialog");
		if (_bookRead == 3) {
			if (!captureScreen("r401-suicide-note-ui.png"))
				return fail("Failed to capture r401-suicide-note-ui.png");
			if (_dialogPages.size() > 1) {
				closeDialog(true);
				if (!captureScreen("r401-suicide-note-page2-ui.png"))
					return fail("Failed to capture r401-suicide-note-page2-ui.png");
			}
		}
		dismiss(true);
		if (!_progress.campaign.get(3, 339)) {
			interact();
			if (_dialogPages.empty() || _bookRead != 3)
				return fail("r401 Suicide Note did not open Document Reader UI");
			if (!captureScreen("r401-suicide-note-ui.png"))
				return fail("Failed to capture r401-suicide-note-ui.png");
			if (_dialogPages.size() > 1) {
				closeDialog(true);
				if (!captureScreen("r401-suicide-note-page2-ui.png"))
					return fail("Failed to capture r401-suicide-note-page2-ui.png");
			}
			dismiss(true);
		}
		if (!_progress.campaign.get(3, 339) || !_progress.campaign.get(3, 491) || _events[2].enabled)
			return fail("Reading Suicide Note (210) in r401 did not record file flags");
		_inventoryOpen = true;
		openFiles();
		if (!_filesOpen || !captureScreen("r401-files-menu-ui.png"))
			return fail("Failed to open/capture styled FILES sub-screen");
		_filesOpen = _inventoryOpen = false;

		// Jill r401 -> r402 -> r401 rope-snap sequence: task102 sets (1, 178) and spawns floor zombie 529 with snapped noose
		ProgressState pJill;
		pJill.startJill();
		_progress = pJill;
		if (!loadRoom(4, 0x01, &r401Spawn, 0, 1.6232f, &pJill, false))
			return fail("Could not load r401 as Jill before bathroom entry");
		if (!_residencePlant || _residencePlant->failed() || !_residencePlant->hangingManPresent() || !_enemies.actors.empty())
			return fail("Jill r401 before bathroom entry did not show hanging researcher prop");

		const ProgressState r402JillIn = _progress;
		const Math::Vector3d r402Spawn(-94.128f, 1.714f, 88.037f);
		if (!loadRoom(4, 0x02, &r402Spawn, 0, 3.0369f, &r402JillIn, false))
			return fail("Could not load r402 as Jill for rope-snap task102");
		if (!_residenceBath || _residenceBath->failed() || _progress.campaign.get(1, 178))
			return fail("Jill r402 did not initialize cleanly before task102");
		for (uint t = 0; t < 100; ++t)
			updateGameplayStep(33);
		if (!_residenceBath || _residenceBath->failed() || !_progress.campaign.get(1, 178))
			return fail("Jill r402 task102 did not set 1/178 without failing _residenceBath");

		const ProgressState r401JillAfter = _progress;
		const Math::Vector3d r401FromBath(-258.223f, -0.249f, 86.234f);
		if (!loadRoom(4, 0x01, &r401FromBath, 0, 1.5708f, &r401JillAfter, false))
			return fail("Could not reload r401 as Jill after r402 rope snap");
		if (!_residencePlant || _residencePlant->failed() || _residencePlant->hangingManPresent())
			return fail("r401 still displayed hanging researcher prop after 1/178 rope snap");
		if (_enemies.actors.size() != 1 || _enemies.actors[0].persistentId != 529 ||
		    _enemies.actors[0].health == 0 || _enemies.models.size() != 1 || _enemies.models[0].name != "em11")
			return fail("r401 did not spawn reanimated floor zombie 529 (em11) after 1/178 rope snap");

		Math::Vector3d clearProbe(-20.0f, -0.249f, 132.0f);
		moveInRoom(_collisionMesh, clearProbe, Math::Vector3d(52.0f, 0.0f, 0.0f));
		if ((clearProbe - Math::Vector3d(32.0f, clearProbe.y(), 132.0f)).length() > 5.0f)
			return fail("r4010_ob obstacle remained bound after researcher fell from noose");

		_playerPosition = Math::Vector3d(210.0f, -0.249f, -40.0f);
		if (floorHeight(_collisionMesh, _playerPosition.x(), _playerPosition.z(), 0.0f, 40.0f, 40.0f, g))
			_playerPosition.y() = g;
		_playerYaw = atan2f(_enemies.actors[0].position.x() - _playerPosition.x(),
		                    _enemies.actors[0].position.z() - _playerPosition.z());
		if (!loadBackground(4) || !updatePose())
			return fail("Could not set up r401 cut 4 view of reanimated zombie 529");
		for (uint t = 0; t < 8; ++t)
			updateGameplayStep(33);
		loadBackground(4);
		if (!captureScene("r401-reanimated-zombie.png"))
			return fail("Failed to capture r401-reanimated-zombie.png");
	}

	// 5B. r406 Wardrobes + Dead-Corpse 575 Re-Entry + Run-Held Pushing + r406 <-> r40d Hatch Ladder Climb
	{
		ProgressState p;
		p.startChris();
		p.campaign.set(1, 47);  // Crimson Head revival system active (as in user Slot 2)
		p.campaign.set(1, 176); // r407 AEV[5] entered
		p.campaign.set(1, 184); // zombie 575 migrated to r406
		p.campaign.set(2, 575); // zombie 575 killed on prior visit
		p.corpses.clock = 100272.92f;
		p.corpses.rank = 2;
		CorpseMemory corpse575;
		corpse575.id = 575;
		corpse575.position = Math::Vector3d(-93.81f, 0.03f, 86.82f);
		corpse575.yaw = -1.413f;
		corpse575.subtype = 5;
		corpse575.flags = 0x8400;
		corpse575.deadline = 154272.92f;
		p.corpses.records.push_back(corpse575);
		if (!p.collectPickup(6, 6, 19) || !p.equipWeapon(6))
			return fail("Could not prepare r406 Shotgun state");
		_progress = p;

		const Math::Vector3d r406Spawn(-185.0f, 0.03f, 85.0f);
		if (!loadRoom(4, 0x06, &r406Spawn, 0, 1.5708f, &p, false))
			return fail("Re-entering r406 with dead corpse 575 failed loadRoom");
		if (!_residenceShelf || _residenceShelf->failed() || !_residenceBookcases[0] || !_residenceBookcases[1])
			return fail("r406 wardrobes disappeared or ResidenceShelfOwner failed on dead-corpse re-entry");

		// Position Chris viewing both wardrobes in cut 4
		_playerPosition = Math::Vector3d(103.5f, 0.03f, -150.0f);
		_playerYaw = float(M_PI);
		loadBackground(4);
		updatePose();
		if (!captureScene("r406-wardrobes-reentry.png"))
			return fail("Failed to capture r406-wardrobes-reentry.png");

		// Push Slot 0 wardrobe (ido059) straight -Z into back alcove WITH _running = true (controller B / Shift held!)
		_running = true;
		_keys[0] = true;
		for (uint t = 0; t < 260 && _residenceBookcases[0]->controller().position.z() > -328.0f; ++t) {
			_playerYaw = float(M_PI);
			updateGameplayStep(33);
		}
		_keys[0] = false;
		for (uint t = 0; t < 120 && (_residenceShelf->busy() || _playerScript); ++t)
			updateGameplayStep(33);
		if (_residenceShelf->failed() || _residenceBookcases[0]->controller().position.z() > -320.0f) {
			_running = false;
			return fail("r406 left wardrobe (ido059) did not push back along -Z with _running held");
		}

		// Push Slot 1 wardrobe (ido060) +X (direction 3) to uncover floor hatch WITH unnormalized yaw > +PI & _running = true!
		_playerPosition = Math::Vector3d(142.0f, 0.03f, -210.8f);
		float fg = _playerPosition.y();
		if (floorHeight(_collisionMesh, _playerPosition.x(), _playerPosition.z(), 0.0f, 40.0f, 40.0f, fg))
			_playerPosition.y() = fg;
		_playerYaw = -float(M_PI * 1.5); // -270 deg (+90 deg = +X), explicitly testing >|PI| yaw normalization!
		updatePose();
		_keys[0] = true;
		for (uint t = 0; t < 260 && !_progress.campaign.get(1, 156) && !_progress.campaign.get(1, 136); ++t) {
			_playerYaw = -float(M_PI * 1.5);
			updateGameplayStep(33);
		}
		_keys[0] = false;
		for (uint t = 0; t < 120 && (_residenceShelf->busy() || _playerScript); ++t)
			updateGameplayStep(33);
		_running = false;
		if (_residenceShelf->failed() || (!_progress.campaign.get(1, 156) && !_progress.campaign.get(1, 136)) || !_events[4].enabled) {
			debug("HD r406 debug: shelfFailed=%d busy=%d b0=(%.2f,%.2f,%.2f) b1=(%.2f,%.2f,%.2f) f156=%d f136=%d aev4=%d status=%s",
				int(_residenceShelf->failed()), int(_residenceShelf->busy()),
				_residenceBookcases[0]->controller().position.x(), _residenceBookcases[0]->controller().position.y(), _residenceBookcases[0]->controller().position.z(),
				_residenceBookcases[1]->controller().position.x(), _residenceBookcases[1]->controller().position.y(), _residenceBookcases[1]->controller().position.z(),
				int(_progress.campaign.get(1, 156)), int(_progress.campaign.get(1, 136)), int(_events[4].enabled), _status.c_str());
			return fail("r406 right wardrobe (ido060) did not push aside to reveal floor hatch ladder AEV 4");
		}
		loadBackground(4);
		if (!captureScene("r406-ladder-revealed.png"))
			return fail("Failed to capture r406-ladder-revealed.png");

		// Stand at revealed floor hatch AEV 4 and climb down into r40d Residence Basement
		_playerPosition = Math::Vector3d(205.0f, 0.03f, -225.0f);
		_playerYaw = float(M_PI);
		updatePose();
		if (currentInteraction() != 4)
			return fail("r406 revealed hatch AEV 4 was not reported by currentInteraction()");
		interact();
		if (_dialogPages.empty() || !dialogChoice())
			return fail("r406 floor hatch ladder did not open synchronous <YN> Climb down prompt");
		closeDialog(true);
		for (uint t = 0; t < 8 && !(_stage == 4 && _room == 0x0d); ++t)
			updateGameplayStep(33);
		if (_stage != 4 || _room != 0x0d || !_residenceBridge || _residenceBridge->failed())
			return fail("Confirming r406 hatch ladder did not transition cleanly into r40d Basement");

		// Climb back up from r40d AEV 8 -> r406 and verify wardrobes remain solved & dead corpse 575 does not break re-entry
		_playerPosition = Math::Vector3d(-2352.47f, 900.0f, -472.0f);
		_playerYaw = 0.0f;
		updatePose();
		if (currentInteraction() != 8)
			return fail("r40d return ladder AEV 8 was not reported by currentInteraction()");
		interact();
		if (_dialogPages.empty() || !dialogChoice())
			return fail("r40d return ladder AEV 8 did not open <YN> Climb up prompt");
		closeDialog(true);
		if (_stage != 4 || _room != 0x06 || !_residenceShelf || _residenceShelf->failed() ||
		    !_residenceBookcases[0] || !_residenceBookcases[1] || !_events[4].enabled)
			return fail("Climbing r40d ladder back up into r406 did not preserve solved wardrobes and active hatch");
	}

	// 6, 7 & 8. r404 -> r40b -> r40a: Spiders & Red Book (90) -> Bathtub & Dagger (112) -> Book Puzzle & Bookcase Slide
	{
		ProgressState p;
		p.startChris();
		if (!p.collectPickup(6, 6, 19) || !p.inventory.add(18, 60, 255) || !p.equipWeapon(6))
			return fail("Could not prepare r404 Shotgun fixture");
		_progress = p;
		const Math::Vector3d r404Spawn(-1773.720f, 150.0f, -354.821f);
		if (!loadRoom(4, 0x04, &r404Spawn, 0, -5.0265f, &p, false))
			return fail("Could not load r404");
		if (!_residencePlant || _residencePlant->failed() || _residencePlant->activeSpiderCount() != 2)
			return fail("r404 did not spawn 2 live uEm20 Giant Spiders");

		for (uint t = 0; t < 20; ++t)
			updateGameplayStep(33);
		_playerPosition = Math::Vector3d(-1637.3f, 150.0f, -497.7f);
		_playerYaw = atan2f(_residencePlant->spiders()[0].position.x() - _playerPosition.x(),
		                    _residencePlant->spiders()[0].position.z() - _playerPosition.z());
		loadBackground(0);
		updatePose();
		if (!captureScene("r404-spiders.png"))
			return fail("Failed to capture r404-spiders.png");

		// Kill Giant Spider 0 (2/413) with live Shotgun shots
		for (uint shot = 0; shot < 6 && !_progress.campaign.get(2, 413); ++shot) {
			const Math::Vector3d sPos = _residencePlant->spiders()[0].position;
			if (!fireShotgunAt(Math::Vector3d(sPos.x(), 150.0f, sPos.z() - 120.0f), sPos))
				return fail("Live Shotgun shot missed r404 Giant Spider");
		}
		if (!_progress.campaign.get(2, 413) || _residencePlant->activeSpiderCount() != 1)
			return fail("r404 live firearm combat did not kill Giant Spider 413");

		// Inspect billiard table clue (AEV[0] on upper mezzanine -> cut 10 RoomMes 0)
		if (!placeAtEvent(0))
			return fail("Could not reach r404 billiard table clue");
		interact();
		if (_dialogPages.empty() || _cameraIndex != 10)
			return fail("r404 billiard table inspection did not display clue on cut 10");
		dismiss(true);

		// Collect Red Book (item 90, 3/235) at AEV[10]
		if (!placeAtEvent(10, true))
			return fail("Could not reach r404 Red Book AEV 10");
		interact();
		if (_dialogPages.empty())
			return fail("r404 Red Book AEV 10 did not prompt pickup");
		dismiss(true);
		if (!_progress.campaign.get(3, 235) || _progress.inventory.count(90) != 1)
			return fail("Red Book (item 90, 3/235) was not collected in r404");

		// Collect First Aid Box (item 131, 3/233) at AEV[13]
		if (!placeAtEvent(13, true))
			return fail("Could not reach r404 First Aid Box AEV 13");
		interact();
		if (_dialogPages.empty())
			return fail("r404 First Aid Box AEV 13 did not prompt pickup");
		dismiss(true);
		if (!_progress.campaign.get(3, 233) || _progress.inventory.count(131) != 1)
			return fail("First Aid Box (item 131) was not collected in r404");

		// 7. r40b: Flooded bathtub water, draining plug (1/167) -> water cleared + Dagger (112, 3/353)
		const ProgressState r40bIn = _progress;
		const Math::Vector3d r40bSpawn(-79.369f, 1.714f, 85.942f);
		if (!loadRoom(4, 0x0b, &r40bSpawn, 0, 3.0369f, &r40bIn, false))
			return fail("Could not load r40b");
		if (!_residencePlant || _residencePlant->failed() || !_residenceWater.loaded ||
		    !_events[1].enabled || _events[0].enabled)
			return fail("r40b did not load with flooded bathtub water and armed drain plug");

		if (!placeAtEvent(1))
			return fail("Could not reach r40b bathtub plug AEV 1");
		interact();
		if (_dialogPages.empty())
			return fail("r40b bathtub plug did not prompt drainage");
		dismiss(true);
		if (!_progress.campaign.get(1, 167) || _residenceWater.loaded || _events[1].enabled || !_events[0].enabled)
			return fail("Draining r40b bathtub did not set 1/167, clear water, and reveal Dagger AEV 0");

		const uint daggersBefore = _progress.defensiveDaggers;
		if (!placeAtEvent(0, true))
			return fail("Could not reach r40b drained bathtub Dagger AEV 0");
		interact();
		if (_dialogPages.empty())
			return fail("r40b Dagger AEV 0 did not prompt pickup");
		dismiss(true);
		if (!_progress.campaign.get(3, 353) || _progress.defensiveDaggers != daggersBefore + 1)
			return fail("Dagger (item 112, 3/353) was not collected from drained r40b bathtub");

		// 8. r40a: White Book (212, 3/485), Red Book (90) placement, 7-spine book puzzle UI, sliding ido058 bookcase -> ADR[3] (r40c)
		const ProgressState r40aIn = _progress;
		const Math::Vector3d r40aSpawn(-324.056f, -2.153f, 110.373f);
		if (!loadRoom(4, 0x0a, &r40aSpawn, 0, 1.5184f, &r40aIn, false))
			return fail("Could not load r40a");
		if (!_residencePlant || _residencePlant->failed() ||
		    !_residenceBookcases[0] || !_residenceBookcases[0]->ready() || _doors[3].enabled)
			return fail("r40a bookcase ido058 or ResidencePlantOwner did not initialize");

		// Take White Book (212, 3/485) from AEV[7]
		if (!placeAtEvent(7))
			return fail("Could not reach r40a bookshelf AEV 7");
		interact();
		if (_dialogPages.empty())
			return fail("r40a White Book AEV 7 did not prompt");
		dismiss(true);
		if (!_progress.campaign.get(3, 485) || !_events[8].enabled)
			return fail("Taking White Book (212) did not set 3/485 and enable Red Book slot AEV 8");

		// Place Red Book (90) into shelf (AEV[8]) and accept reorder prompt
		if (!placeAtEvent(8))
			return fail("Could not reach r40a Red Book slot AEV 8");
		if (!useResidenceRoomsItem(90))
			return fail("Placing Red Book (90) into r40a shelf AEV 8 was refused");
		if (_progress.inventory.count(90) != 0 || !_progress.campaign.get(1, 84) || _dialogPages.empty())
			return fail("Placing Red Book (90) did not consume book or prompt reordering");
		dismiss(true);
		if (!_residencePlant->bookPuzzleOpen())
			return fail("r40a 7-spine book reordering UI did not open");

		sendKey(Common::KEYCODE_1);
		if (!captureScreen("r40a-book-puzzle.png"))
			return fail("Failed to capture r40a-book-puzzle.png");

		// Solve scrambled order {3, 5, 6, 0, 4, 1, 2} -> {0, 1, 2, 3, 4, 5, 6} via 3 spine swaps
		sendKey(Common::KEYCODE_1);
		sendKey(Common::KEYCODE_RETURN);
		sendKey(Common::KEYCODE_4);
		sendKey(Common::KEYCODE_RETURN);

		sendKey(Common::KEYCODE_2);
		sendKey(Common::KEYCODE_RETURN);
		sendKey(Common::KEYCODE_6);
		sendKey(Common::KEYCODE_RETURN);

		sendKey(Common::KEYCODE_3);
		sendKey(Common::KEYCODE_RETURN);
		sendKey(Common::KEYCODE_7);
		sendKey(Common::KEYCODE_RETURN);

		if (_residencePlant->bookPuzzleOpen() || !_progress.campaign.get(1, 85) || !_progress.campaign.get(4, 72))
			return fail("Solving r40a 7-spine book puzzle did not set puzzle completion flags");

		// Advance sliding bookcase ido058 animation to Z = -259.978f
		for (uint t = 0; t < 160 && residenceBeesBusy(); ++t)
			updateGameplayStep(33);
		if (residenceBeesBusy() || !_doors[3].enabled || _doors[3].stage != 4 || _doors[3].room != 0x0c ||
		    fabsf(_residenceBookcases[0]->controller().position.z() - (-259.978f)) > 1.0f)
			return fail("r40a sliding bookcase ido058 did not slide open and unlock ADR 3 -> r40c");
		if (!captureScene("r40a-bookcase-open.png"))
			return fail("Failed to capture r40a-bookcase-open.png");
	}

	// 9 & 10A. r409 -> r40f -> r40c (Jill): Empty Bottles (80), step-by-step V-JOLT (88), withering uEm05 roots (1/126), & Barry flamethrower Plant 42 auto-defeat (2/163)
	{
		ProgressState p;
		p.startJill();
		p.campaign.set(1, 320);
		_progress = p;
		const Math::Vector3d r409Spawn(175.221f, -0.720f, 45.590f);
		if (!loadRoom(4, 0x09, &r409Spawn, 0, -1.7279f, &p, false))
			return fail("Could not load r409 as Jill");
		if (!_residencePlant || _residencePlant->failed())
			return fail("r409 ResidencePlantOwner failed to initialize");

		// Collect all 4 Empty Bottles (item 80, 3/72..75) from AEV[0..3]
		for (uint i = 0; i < 4; ++i) {
			if (!placeAtEvent(i, true))
				return fail("Could not reach r409 Empty Bottle pickup");
			interact();
			if (_dialogPages.empty())
				return fail("r409 Empty Bottle did not prompt pickup");
			dismiss(true);
			if (!_progress.campaign.get(3, 72 + i))
				return fail("r409 Empty Bottle collection bit was not set");
		}
		if (_progress.inventory.count(80) != 4)
			return fail("Jill did not collect 4 Empty Bottles (item 80) in r409");

		const auto fillBottle = [&](uint dispenserAev, uint expectedChem) -> bool {
			if (!placeAtEvent(dispenserAev))
				return false;
			interact();
			if (_dialogPages.empty())
				return false;
			dismiss(true);
			return _progress.inventory.count(expectedChem) > 0;
		};
		const auto mixChemicals = [&](uint itemA, uint itemB, uint expectedOut) -> bool {
			int slotA = -1, slotB = -1;
			for (uint i = 0; i < _progress.inventory.capacity; ++i) {
				if (slotA < 0 && _progress.inventory.slots[i].item == itemA)
					slotA = int(i);
				else if (slotB < 0 && _progress.inventory.slots[i].item == itemB)
					slotB = int(i);
			}
			if (slotA < 0 || slotB < 0)
				return false;
			uint resultItem = 0, msgId = 0;
			bool poisonGas = false;
			if (!_itemRules.combineInRoom(_progress, _stage, _room, uint(slotA), uint(slotB), resultItem, msgId, poisonGas))
				return false;
			if (resultItem != expectedOut || poisonGas)
				return false;
			return loadInventoryIcon(resultItem) && loadInventoryIcon(80);
		};

		// Fill Water (81), UMB No. 3 (82), Yellow-6 (84) and mix V-JOLT (88) step-by-step:
		// 81 + 82 -> 83 (NP-004), 83 + 84 -> 86 (UMB No. 10), 81 + 84 -> 85 (UMB No. 7),
		// 85 + 86 -> 87 (VP-017), 82 + 87 -> 88 (V-JOLT)
		if (!fillBottle(8, 81) || !fillBottle(6, 82) || !fillBottle(7, 84))
			return fail("Could not fill initial Water (81), UMB No. 3 (82), and Yellow-6 (84) in r409");
		if (!mixChemicals(81, 82, 83))
			return fail("Chemical mix 81 + 82 -> 83 (NP-004) failed");
		if (!mixChemicals(83, 84, 86))
			return fail("Chemical mix 83 + 84 -> 86 (UMB No. 10) failed");
		if (!fillBottle(8, 81) || !fillBottle(7, 84))
			return fail("Could not refill Water (81) and Yellow-6 (84) for UMB No. 7");
		if (!mixChemicals(81, 84, 85))
			return fail("Chemical mix 81 + 84 -> 85 (UMB No. 7) failed");
		if (!mixChemicals(85, 86, 87))
			return fail("Chemical mix 85 + 86 -> 87 (VP-017) failed");
		if (!fillBottle(6, 82))
			return fail("Could not refill UMB No. 3 (82) for final V-JOLT step");
		if (!mixChemicals(82, 87, 88) || _progress.inventory.count(88) != 1 || !_progress.campaign.get(3, 39))
			return fail("Final chemical mix 82 + 87 -> 88 (V-JOLT) failed");

		// Enter r40f root cellar and apply V-JOLT (88) on uEm05 roots -> withering (1/126)
		const ProgressState r40fIn = _progress;
		const Math::Vector3d r40fSpawn(174.345f, 0.0f, 294.371f);
		if (!loadRoom(4, 0x0f, &r40fSpawn, 2, -1.5708f, &r40fIn, false))
			return fail("Could not load r40f");
		if (!_residencePlant || _residencePlant->failed() || !_events[2].enabled)
			return fail("r40f uEm05 Plant 42 roots did not initialize");

		if (!placeAtEvent(2))
			return fail("Could not stand near r40f Plant 42 roots AEV 2");
		loadBackground(2);
		updatePose();
		for (uint t = 0; t < 10; ++t)
			updateGameplayStep(33);
		if (!captureScene("r40f-roots.png"))
			return fail("Failed to capture r40f-roots.png");

		if (!useResidenceRoomsItem(88))
			return fail("Applying V-JOLT (88) on r40f Plant 42 roots was refused");
		dismiss(true);
		for (uint t = 0; t < 100 && residenceBeesBusy(); ++t)
			updateGameplayStep(33);
		if (residenceBeesBusy() || !_progress.campaign.get(1, 126) || _events[2].enabled || _progress.inventory.count(88) != 0)
			return fail("V-JOLT (88) did not wither r40f uEm05 roots and set 1/126");

		// 10A. r40c (Jill + V-JOLT 1/126): Barry flamethrower auto-defeat (2/163) -> Helmet Key (48, 3/69) in fireplace
		const ProgressState r40cJill = _progress;
		const Math::Vector3d r40cSpawn(-422.715f, 0.0f, -482.378f);
		if (!loadRoom(4, 0x0c, &r40cSpawn, 0, -4.8695f, &r40cJill, false))
			return fail("Could not load r40c for Jill + V-JOLT Barry auto-defeat");
		if (!_residencePlant || _residencePlant->failed() || _residencePlant->bossActive() ||
		    !_progress.campaign.get(2, 163) || !_doors[0].enabled || !_events[0].enabled)
			return fail("Jill + V-JOLT (1/126) entry into r40c did not auto-defeat Plant 42 (2/163) and spawn Helmet Key");

		if (!placeAtEvent(0, true))
			return fail("Could not reach r40c fireplace Helmet Key AEV 0 as Jill");
		interact();
		if (_dialogPages.empty())
			return fail("r40c Helmet Key AEV 0 did not prompt pickup for Jill");
		dismiss(true);
		int jillHelmetUses = -1;
		for (uint i = 0; i < _progress.inventory.capacity; ++i) {
			if (_progress.inventory.slots[i].item == 48)
				jillHelmetUses = _progress.inventory.slots[i].uses;
		}
		if (!_progress.campaign.get(3, 69) || _progress.inventory.count(48) != 1 || jillHelmetUses != 4)
			return fail("Jill did not collect Helmet Key (item 48, uses 4, 3/69) from r40c fireplace");
	}

	// 10B. r40c (Chris): Live Plant 42 (uEm08) Boss Combat -> bossHealth() == 0 -> 2/163 -> ADR[0] unlocked -> Helmet Key (48, 3/69)
	{
		ProgressState p;
		p.startChris();
		if (!p.collectPickup(6, 6, 19) || !p.inventory.add(18, 60, 255) || !p.equipWeapon(6))
			return fail("Could not prepare Chris r40c Plant 42 Shotgun fixture");
		_progress = p;
		const Math::Vector3d r40cSpawn(-422.715f, 0.0f, -482.378f);
		if (!loadRoom(4, 0x0c, &r40cSpawn, 0, -4.8695f, &p, false))
			return fail("Could not load r40c for Chris live Plant 42 boss fight");
		if (!_residencePlant || _residencePlant->failed() || !_residencePlant->bossActive() ||
		    _residencePlant->bossHealth() == 0 || _doors[0].enabled || _events[0].enabled)
			return fail("Chris r40c did not start live Plant 42 boss fight with locked exit");

		_residencePlant->setPetalsOpenForVerify(true);
		_playerPosition = Math::Vector3d(-125.5f, 0.0f, -67.3f);
		_playerYaw = atan2f(-15.523f - _playerPosition.x(), 123.229f - _playerPosition.z());
		loadBackground(9);
		updatePose();
		for (uint t = 0; t < 8; ++t)
			updateGameplayStep(33);
		_residencePlant->setPetalsOpenForVerify(true);
		if (!captureScene("r40c-plant42-boss.png"))
			return fail("Failed to capture r40c-plant42-boss.png");

		const Math::Vector3d coreTarget(-15.523f, 220.0f, 123.229f);
		const Math::Vector3d standPos(-15.5f, 0.0f, -96.8f);
		for (uint shot = 0; shot < 16 && _residencePlant->bossHealth() > 0; ++shot) {
			_residencePlant->setPetalsOpenForVerify(true);
			const uint hpBefore = _residencePlant->bossHealth();
			if (!fireShotgunAt(standPos, coreTarget) || _residencePlant->bossHealth() >= hpBefore)
				return fail("Chris live Shotgun shot did not damage Plant 42 open core");
		}
		if (_residencePlant->bossHealth() != 0 || !_progress.campaign.get(2, 163) ||
		    !_doors[0].enabled || !_events[0].enabled)
			return fail("Defeating Plant 42 in live combat did not set 2/163, unlock ADR 0, and spawn Helmet Key");

		for (uint t = 0; t < 100 && residenceBeesBusy(); ++t)
			updateGameplayStep(33);
		if (residenceBeesBusy() || _residencePlant->bossActive())
			return fail("Plant 42 death withering sequence did not complete cleanly");

		if (!placeAtEvent(0, true))
			return fail("Could not reach r40c fireplace Helmet Key AEV 0 as Chris");
		interact();
		if (_dialogPages.empty())
			return fail("r40c Helmet Key AEV 0 did not prompt pickup for Chris");
		dismiss(true);
		int chrisHelmetUses = -1;
		for (uint i = 0; i < _progress.inventory.capacity; ++i) {
			if (_progress.inventory.slots[i].item == 48)
				chrisHelmetUses = _progress.inventory.slots[i].uses;
		}
		if (!_progress.campaign.get(3, 69) || _progress.inventory.count(48) != 1 || chrisHelmetUses != 4)
			return fail("Chris did not collect Helmet Key (item 48, uses 4, 3/69) after defeating Plant 42");
	}

	// Optional read-only smoke test when a copied user Slot 2 save (r403 Residence Save Room) is staged in temp savepath
	if (!_system->getSavefileManager()->listSavefiles("openre-hd-slot-2-a.sav").empty()) {
		if (!loadProgress("openre-hd-slot-2") || _stage != 4 || _room != 0x03)
			return fail("Staged Slot 2 save did not load into r403 Residence Save Room");
		const ProgressState slot2Base = _progress;
		const Math::Vector3d r401Entry(-322.906f, -0.249f, 129.989f);
		if (!loadRoom(4, 0x01, &r401Entry, 0, 1.6232f, &slot2Base, false) ||
		    !_residencePlant || _residencePlant->failed() || !_residencePlant->hangingManPresent())
			return fail("Staged Slot 2 save did not show hanging researcher in r401");

		ProgressState slot2R406 = slot2Base;
		const Math::Vector3d r406Entry(-185.0f, 0.03f, 85.0f);
		if (!loadRoom(4, 0x06, &r406Entry, 0, 1.5708f, &slot2R406, false) ||
		    !_residenceShelf || _residenceShelf->failed() || !_residenceBookcases[0] || !_residenceBookcases[1])
			return fail("Staged Slot 2 save did not spawn both wardrobes in r406");
		debug("HD Residence Slot 2 smoke: PASS r403 load, r401 hanging researcher, and r406 wardrobes intact");
	}

	debug("HD Residence full campaign: PASS r407 stall ambush/zombie 575, r411 ladders/map/7-state valve drainage, r40e flooded & drained sharks, r412 Assault Shotgun/shock/box/Neptune electrocution/Gallery Key, r401 hanging researcher/Suicide Note/r402 Jill rope-snap zombie 529, r406 dead-corpse re-entry/wardrobes/hatch ladder, r404 spiders/clue/Red Book/First Aid Box, r40b bathtub/Dagger, r40a White Book/7-spine puzzle/sliding bookcase, r409 V-JOLT mixing, r40f roots withering, and r40c Plant 42 Jill auto-defeat & Chris live boss combat");
	return true;
}

} // namespace HD
} // namespace Reevengi
