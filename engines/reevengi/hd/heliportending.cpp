/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/heliportending.h"
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/texture.h"
#include "engines/reevengi/hd/weapon.h"
#include "common/config-manager.h"
#include "common/file.h"
#include "common/ptr.h"
#include "common/system.h"
#include "video/avi_decoder.h"
#include <cmath>

namespace Reevengi {
namespace HD {

namespace {

float wrapHeading(float a) {
	a = fmodf(a + float(M_PI), float(2.0 * M_PI));
	if (a < 0.0f)
		a += float(2.0 * M_PI);
	return a - float(M_PI);
}

Common::String sanitizeHeliportText(const Common::String &raw, bool choice) {
	Common::String out;
	for (uint i = 0; i < raw.size(); ++i) {
		if (raw[i] == '<') {
			uint end = i + 1;
			while (end < raw.size() && raw[end] != '>')
				++end;
			if (end < raw.size()) {
				const Common::String tag(raw.c_str() + i + 1, raw.c_str() + end);
				if (tag == "PAGE" || tag.hasPrefix("COL ") || tag == "CNTR" || tag == "/CNTR" || tag == "OC") {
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
	if (choice)
		out += "\n<YN>";
	return out;
}

bool heliportPickupAlreadyBound(const Common::Array<RoomPickup> &pickups, uint event, uint collectedBit) {
	for (uint i = 0; i < pickups.size(); ++i) {
		if (pickups[i].event == event || pickups[i].collectedBit == collectedBit)
			return true;
	}
	return false;
}

Math::Vector3d heliportEventCenter(const RoomEvent &ev, float extraY) {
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

bool reachesHeliportEvent(const RoomEvent &ev, const Math::Vector3d &pos, float yaw) {
	if (ev.polygon.empty())
		return false;
	RoomEvent probe = ev;
	probe.enabled = true;
	if (canReachEvent(probe, pos, yaw, 70.0f))
		return true;
	if (insidePolygon(probe.polygon, pos.x(), pos.z()))
		return true;
	const Math::Vector3d fwd = pos + Math::Vector3d(sinf(yaw) * 55.0f, 0.0f, cosf(yaw) * 55.0f);
	return insidePolygon(probe.polygon, fwd.x(), fwd.z());
}

bool consumeBagItem(Inventory &inv, uint item) {
	for (uint i = 0; i < inv.capacity; ++i) {
		if (inv.slots[i].item == item)
			return inv.remove(i, 1);
	}
	return false;
}

bool loadHeliportNpc(uint plIndex, HeliportEndingOwner::HeliportNpc &npc, Common::String &error) {
	Common::File f;
	ArcIndex arc;
	const Common::String name = Common::String::format("pl%02u", plIndex);
	if (!f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/pl/" + name + ".arc"))) || !arc.load(f, error))
		return false;
	Common::Array<uint> groups;
	groups.push_back(0);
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
	Common::Array<Math::Matrix4> joints;
	return posePlayer(npc.model.mesh, npc.model.bones, &npc.motions[0], 0.0f, npc.pose, error, false, &joints) &&
		poseNormals(npc.model.mesh, npc.model.bones, joints, npc.normals);
}

uint normalSuperTyrantDamage(uint weaponClass, uint equippedWeapon) {
	if (weaponClass == 3 || equippedWeapon == 11) // Magnum
		return 550U;
	if (weaponClass == 4 || equippedWeapon == 6 || equippedWeapon == 13) // Shotgun
		return 310U;
	if (weaponClass == 16) // Handgun critical
		return 240U;
	if (weaponClass == 1 || equippedWeapon == 1 || equippedWeapon == 2) // Knife
		return 95U;
	return 145U;
}

uint countDispatchedEnemies(const CampaignFlags &flags) {
	uint total = 0;
	const uint cap = CampaignFlags::capacity(2);
	for (uint bit = 0; bit < cap; ++bit) {
		if (flags.get(2, bit))
			++total;
	}
	return total;
}

void dimScreenRect(Graphics::Surface &screen, int left, int top, int width, int height, int keepNum) {
	const int x0 = MAX(0, left), y0 = MAX(0, top);
	const int x1 = MIN<int>(screen.w, left + width), y1 = MIN<int>(screen.h, top + height);
	for (int y = y0; y < y1; ++y) {
		for (int x = x0; x < x1; ++x) {
			byte r, g, b;
			screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(x, y)), r, g, b);
			WRITE_UINT32(screen.getBasePtr(x, y),
				screen.format.RGBToColor(r * keepNum / 255, g * keepNum / 255, b * keepNum / 255));
		}
	}
}

void blitScaledSurface(Graphics::Surface &dst, const Graphics::Surface &src) {
	if (!src.getPixels() || src.w <= 0 || src.h <= 0 || dst.w <= 0 || dst.h <= 0)
		return;
	for (int y = 0; y < dst.h; ++y) {
		const int sy = MIN<int>(src.h - 1, (y * src.h) / dst.h);
		uint32 *dstRow = static_cast<uint32 *>(dst.getBasePtr(0, y));
		for (int x = 0; x < dst.w; ++x) {
			const int sx = MIN<int>(src.w - 1, (x * src.w) / dst.w);
			byte r, g, b;
			src.format.colorToRGB(READ_UINT32(src.getBasePtr(sx, sy)), r, g, b);
			dstRow[x] = dst.format.RGBToColor(r, g, b);
		}
	}
}

static const char *const kEndingCodes[8] = {
	"17_b", "18_b", "19_b", "20_b", "21_b", "22_b", "23_b", "24_b"
};

} // namespace

HeliportEndingOwner::~HeliportEndingOwner() {
	if (_resultPortrait.getPixels())
		_resultPortrait.free();
}

void HeliportEndingOwner::resetSession() {
	countdownTicks = 5400.0f;
	countdownActive = false;
	campaignCompleted = false;
	endingIndex = 0;
	_pendingElevatorSwitch = false;
	_r50dTransitTimer = 0.0f;
	_superTyrant = SuperTyrantState();
	_sidekickNpc = HeliportNpc();
	_rescuedPartnerNpc = HeliportNpc();
	_flareLaunched = false;
	_flareTimer = 0.0f;
	_normalDamageDealt = 0;
	_dropBonusTicks = 0.0f;
	_rocketDropped = false;
	_rocketMotionsPatched = false;
	_endingPhase = 0;
	_endingTimer = 0.0f;
}

const char *HeliportEndingOwner::endingCode() const {
	return kEndingCodes[endingIndex < 8 ? endingIndex : 0];
}

bool HeliportEndingOwner::countdownPaused() const {
	const ProbeEngine &e = _e;
	return e._customRoom || !e._progress.health || e._paused || e._focusPaused ||
		e._gameMenuOpen || e._inventoryOpen || e._examineOpen || e._filesOpen ||
		e._boxOpen || e._mapOpen || e._saveMenuMode != ProbeEngine::kSaveMenuNone ||
		!e._dialogPages.empty() || e._doorTransition.active() ||
		_endingPhase != 0 || campaignCompleted;
}

bool HeliportEndingOwner::ensureSuperTyrantModel() {
	if (_em09Loaded)
		return true;
	Common::File f;
	ArcIndex arc;
	if (!f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em09.arc"))) || !arc.load(f, _e._status))
		return false;
	Common::Array<uint> groups;
	groups.push_back(0);
	groups.push_back(1);
	EnemyModel parsed;
	parsed.name = "em09";
	for (uint i = 0; i < arc.entries().size(); ++i) {
		const ArcEntry &entry = arc.entries()[i];
		if (entry.type == 0x58a15856 && entry.path == "model\\em\\em09\\em09") {
			Common::Array<byte> data;
			if (!parsed.mesh.vertices.empty() || !arc.readEntry(f, i, data, _e._status) ||
			    !decodePlayerMesh(data, parsed.mesh, _e._status, &groups) || !decodeSkeleton(data, parsed.bones, _e._status))
				return false;
		} else if (entry.type == 0x76820d81 && entry.path == "motion\\em\\em09\\em09_000") {
			Common::Array<byte> data;
			if (!parsed.motions.empty() || !arc.readEntry(f, i, data, _e._status) || !decodeMotions(data, parsed.motions, _e._status))
				return false;
		}
	}
	if (parsed.mesh.vertices.empty() || parsed.bones.empty() || parsed.motions.empty())
		return false;
	if (!loadModelMaterials(f, arc, "model\\em\\em09\\em09", parsed.mesh.materialNames, parsed.materials, parsed.textures, _e._status))
		return false;
	_em09Model = parsed;
	_em09Loaded = true;
	return true;
}

void HeliportEndingOwner::poseSuperTyrant() {
	if (!_em09Loaded || _em09Model.motions.empty() || !_superTyrant.active)
		return;
	EnemyActor scratch;
	uint clip = _superTyrant.motion < _em09Model.motions.size() ? _superTyrant.motion : 0;
	if (!_em09Model.motions[clip].frames)
		clip = 0;
	const uint maxF = _em09Model.motions[clip].frames ? _em09Model.motions[clip].frames - 1 : 0;
	scratch.motion = clip;
	scratch.frame = CLIP(_superTyrant.frame, 0.0f, float(maxF));
	scratch.scale = 1.08f;
	scratch.position = _superTyrant.position;
	scratch.yaw = _superTyrant.yaw;
	if (poseEnemy(_em09Model, scratch, _e._status)) {
		_superTyrant.pose = scratch.pose;
		_superTyrant.normals = scratch.normalPose;
	}
}

bool HeliportEndingOwner::spawnSuperTyrant() {
	if (!ensureSuperTyrantModel())
		return false;
	_superTyrant = SuperTyrantState();
	_superTyrant.active = true;
	_superTyrant.dying = false;
	_superTyrant.health = 3000;
	_superTyrant.maxHealth = 3000;
	_superTyrant.position = Math::Vector3d(160.0f, 0.0f, 180.0f);
	float floorY = 0.0f;
	if (floorHeight(_e._collisionMesh, _superTyrant.position.x(), _superTyrant.position.z(), 0.0f, 50.0f, 50.0f, floorY))
		_superTyrant.position.y() = floorY;
	_superTyrant.yaw = atan2f(_e._playerPosition.x() - _superTyrant.position.x(),
		_e._playerPosition.z() - _superTyrant.position.z());
	_superTyrant.motion = 1;
	_superTyrant.frame = 0.0f;
	poseSuperTyrant();

	// Spawn surviving sidekick NPC (Rebecca for Chris if (0, 34); Barry for Jill if (0, 37))
	_sidekickNpc = HeliportNpc();
	const bool chris = (_e._progress.character == 0);
	const bool sidekickSurviving = chris ? _e._progress.campaign.get(0, 34) : _e._progress.campaign.get(0, 37);
	if (sidekickSurviving) {
		const uint plIdx = chris ? 3U : 2U;
		if (loadHeliportNpc(plIdx, _sidekickNpc, _e._status)) {
			_sidekickNpc.active = true;
			_sidekickNpc.plIndex = plIdx;
			_sidekickNpc.health = chris ? 520U : 620U;
			_sidekickNpc.maxHealth = _sidekickNpc.health;
			_sidekickNpc.position = Math::Vector3d(-420.0f, 0.0f, -260.0f);
			_sidekickNpc.yaw = 0.7f;
			_sidekickNpc.shotCooldown = 50.0f;
		}
	}

	_normalDamageDealt = 0;
	_dropBonusTicks = 0.0f;
	return true;
}

void HeliportEndingOwner::maybeDropRocketLauncher() {
	ProbeEngine &e = _e;
	if (_stage != 3 || _room != 3 || _rocketDropped || e._progress.campaign.get(3, 368))
		return;
	if (!superTyrantAlive())
		return;

	const bool timeReached = countdownTicks <= 900.0f ||
		(countdownActive && (countdownTicks - _dropBonusTicks) <= 900.0f);
	const bool damageReached = _normalDamageDealt >= 1200U;
	if (!timeReached && !damageReached)
		return;

	_rocketDropped = true;
	e.loadInventoryIcon(14);

	if (!_rocketPickupModelLoaded) {
		Common::File f;
		ArcIndex arc;
		if (f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/model/item/i010p.arc"))) &&
		    arc.load(f, e._status) &&
		    loadSceneActorModel(f, arc, "model\\item\\i010\\i010p", _rocketPickupModel, e._status) &&
		    posePlayerWithNormals(_rocketPickupModel.mesh, _rocketPickupModel.bones, nullptr, 0,
		        _rocketPickupPose, _rocketPickupNormals, e._status)) {
			_rocketPickupModelLoaded = true;
		}
	}

	if (!e._events.empty() && !heliportPickupAlreadyBound(e._pickups, 0, 368)) {
		RoomPickup rl;
		rl.item = 14;
		rl.quantity = 4;
		rl.collectedBit = 368;
		rl.event = 0;
		rl.sourceMask = 0x37;
		rl.sourceFlags = 0x18;
		rl.hasModel = false; // i014p.arc does not exist; rendered via _rocketPickupModel (i010p.arc)!
		rl.position = heliportEventCenter(e._events[0], 10.0f);
		e._events[0].areaType = (e._events[0].polygon.size() == 4) ? 0x51U : 17U;
		e._events[0].floor = 0;
		e._events[0].enabled = true;
		e._pickups.push_back(rl);
		e._staticRaster.clear();
	}

	if (e._sound)
		e._sound->confirm();
	e._notice = (e._progress.character == 0)
		? "Brad: Chris! Use it! (Rocket Launcher dropped on the helipad!)"
		: "Brad: Jill, use it! (Rocket Launcher dropped on the helipad!)";
}

void HeliportEndingOwner::ensureRocketLauncherWeaponReady() {
	ProbeEngine &e = _e;
	const uint wep = e._progress.equippedWeapon;
	if (wep != 14 && wep != 10) {
		_rocketMotionsPatched = false;
		return;
	}

	const uint charBank = (e._playerCharacter == 1) ? 1U : 0U;

	// Load 3D Rocket Launcher model (wep07 / wep17) for player hands
	if (_equippedRocketChar != charBank || _equippedRocketModel.mesh.vertices.empty()) {
		Common::File wf;
		ArcIndex warc;
		const Common::String arcRel = Common::String::format("nativePC/arc/wep/wep%u7.arc", charBank);
		const Common::String modRes = Common::String::format("model\\wep\\wep%u0\\wep%u7", charBank, charBank);
		if (wf.open(Common::FSNode(ConfMan.getPath("path").join(arcRel))) &&
		    warc.load(wf, e._status) &&
		    loadSceneActorModel(wf, warc, modRes, _equippedRocketModel, e._status)) {
			_equippedRocketChar = charBank;
		}
	}

	// Ensure player weapon motion bank 0x200..0x233 has non-empty fire clips (0x230..0x232) from pl00_2w07 / pl01_2w07!
	if (e._activeWeaponBank == wep && e._motions.size() >= 0x200 + 52 &&
	    (!_rocketMotionsPatched || e._motions[0x231].frames == 0)) {
		Common::File wf;
		ArcIndex warc;
		const Common::String arcRel = Common::String::format("nativePC/arc/wep/wep%u7.arc", charBank);
		const Common::String lmtRes = Common::String::format("motion\\pl\\pl%02u\\pl%02u_2w07", charBank, charBank);
		if (wf.open(Common::FSNode(ConfMan.getPath("path").join(arcRel))) && warc.load(wf, e._status)) {
			for (uint i = 0; i < warc.entries().size(); ++i) {
				if (warc.entries()[i].type == 0x76820d81 && warc.entries()[i].path == lmtRes) {
					Common::Array<byte> data;
					Common::Array<MotionClip> clips;
					Common::Array<MotionChannelResource> channels;
					if (warc.readEntry(wf, i, data, e._status) &&
					    decodeMotions(data, clips, e._status) &&
					    decodeMotionChannelResources(data, channels, e._status)) {
						for (uint c = 0; c < clips.size() && (0x200 + c) < e._motions.size(); ++c) {
							if (clips[c].frames) {
								e._motions[0x200 + c] = clips[c];
								if ((0x200 + c) < e._playerMotionChannels.size() && c < channels.size())
									e._playerMotionChannels[0x200 + c] = channels[c];
							}
						}
						_rocketMotionsPatched = true;
					}
					break;
				}
			}
		}
	}
}

bool HeliportEndingOwner::load(const ProgressState &p) {
	ProbeEngine &e = _e;
	_stage = e._stage;
	_room = e._room;
	_failed = false;
	_pendingElevatorSwitch = false;
	_r50dTransitTimer = 0.0f;
	_superTyrant = SuperTyrantState();
	_sidekickNpc = HeliportNpc();
	_rescuedPartnerNpc = HeliportNpc();
	_flareLaunched = false;
	_flareTimer = 0.0f;
	_normalDamageDealt = 0;
	_dropBonusTicks = 0.0f;
	_rocketDropped = false;
	_rocketMotionsPatched = false;

	if (e._customRoom)
		return true;

	// Cleanly reset session if a brand-new mansion campaign is loaded
	if (_stage == 1 && !p.campaign.get(1, 215) && !p.campaign.get(1, 327)) {
		resetSession();
		return true;
	}

	if (_stage == 5 && _room == 1) {
		// r501: Fuse Unit slot (AEV 2), Elevator Switch (AEV 3), ADR[1] -> r50d, plus r501 supplies
		struct R501Supply { uint event, item, qty, bit, mask; };
		static const R501Supply supplies[] = {
			{ 1,  97, 1, 241, 0x37 },
			{ 5, 104, 1, 243, 0x37 },
			{ 6, 101, 1, 244, 0x31 },
			{ 7,  18, 6, 242, 0x33 }
		};
		for (uint i = 0; i < ARRAYSIZE(supplies); ++i) {
			const R501Supply &s = supplies[i];
			if (s.event >= e._events.size() || heliportPickupAlreadyBound(e._pickups, s.event, s.bit))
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
			pk.position = heliportEventCenter(e._events[s.event], 5.0f);
			e._events[s.event].enabled = !p.campaign.get(3, s.bit);
			e._pickups.push_back(pk);
		}
		if (!e.loadPickupModels(e._pickups))
			return false;

		if (e._doors.size() >= 2)
			e._doors[1].enabled = p.campaign.get(1, 327);
		return true;
	}

	if (_stage == 5 && _room == 13) {
		// r50d: Auto-transit elevator shaft from r501 -> r303 (ADR[0] -> r303)
		if (e._doors.size() >= 2) {
			e._doors[0].enabled = true;
			e._doors[1].enabled = false;
		}
		if (p.campaign.get(1, 215) && !campaignCompleted && !countdownActive) {
			countdownActive = true;
			if (countdownTicks <= 0.0f)
				countdownTicks = 5400.0f;
		}
		_r50dTransitTimer = 18.0f;
		return true;
	}

	if (_stage == 3 && _room == 3) {
		// r303: Heliport — Signal Rockets (item = 106, qty = 1, collectedBit = 325, event = 1)
		if (e._events.size() >= 7) {
			e._events[0].enabled = false;
			if (!heliportPickupAlreadyBound(e._pickups, 1, 325)) {
				RoomPickup sr;
				sr.item = 106;
				sr.quantity = 1;
				sr.collectedBit = 325;
				sr.event = 1;
				sr.sourceMask = 0x37;
				sr.sourceFlags = 0x18;
				sr.position = heliportEventCenter(e._events[1], 12.0f);
				e._events[1].areaType = (e._events[1].polygon.size() == 4) ? 0x51U : 17U;
				e._events[1].floor = 0;
				e._events[1].enabled = !p.campaign.get(3, 325);
				e._pickups.push_back(sr);
			}
			const bool partnerRescued = p.campaign.get(1, 332);
			e._events[3].enabled = partnerRescued && (p.character == 0);
			e._events[4].enabled = partnerRescued && (p.character == 1);
		}
		if (!e.loadPickupModels(e._pickups))
			return false;

		if (p.campaign.get(1, 332)) {
			const uint partnerPl = (p.character == 0) ? 1U : 0U;
			if (loadHeliportNpc(partnerPl, _rescuedPartnerNpc, e._status)) {
				_rescuedPartnerNpc.active = true;
				_rescuedPartnerNpc.plIndex = partnerPl;
				_rescuedPartnerNpc.health = 1000;
				_rescuedPartnerNpc.maxHealth = 1000;
				_rescuedPartnerNpc.position = Math::Vector3d(-630.0f, 0.0f, -520.0f);
				_rescuedPartnerNpc.yaw = 0.6f;
			}
		}

		if (p.campaign.get(1, 215) && !p.campaign.get(1, 352) && !campaignCompleted && !countdownActive) {
			countdownActive = true;
			if (countdownTicks <= 0.0f)
				countdownTicks = 5400.0f;
		}
		return true;
	}

	return true;
}

void HeliportEndingOwner::updateSuperTyrant(float units) {
	ProbeEngine &e = _e;
	if (!_superTyrant.active || _superTyrant.dying || !_em09Loaded)
		return;

	if (_superTyrant.attackCooldown > 0.0f)
		_superTyrant.attackCooldown = MAX(0.0f, _superTyrant.attackCooldown - units);

	// Target either player or surviving sidekick (Rebecca/Barry) if closer
	Math::Vector3d targetPos = e._playerPosition;
	bool targetingSidekick = false;
	if (_sidekickNpc.active && _sidekickNpc.health > 0) {
		const float dPlayerSq = (e._playerPosition - _superTyrant.position).getSquareMagnitude();
		const float dSideSq = (_sidekickNpc.position - _superTyrant.position).getSquareMagnitude();
		if (dSideSq < dPlayerSq) {
			targetPos = _sidekickNpc.position;
			targetingSidekick = true;
		}
	}

	const float dx = targetPos.x() - _superTyrant.position.x();
	const float dz = targetPos.z() - _superTyrant.position.z();
	const float distXZ = sqrtf(dx * dx + dz * dz);
	const float desiredYaw = atan2f(dx, dz);

	// Phase 3: Stagger recoil from normal weapons
	if (_superTyrant.phase == 3) {
		_superTyrant.timer -= units;
		_superTyrant.frame += units;
		if (_superTyrant.timer <= 0.0f) {
			_superTyrant.phase = 0;
			_superTyrant.motion = 15;
			_superTyrant.frame = 0.0f;
		}
		poseSuperTyrant();
		return;
	}

	// Phase 1 (Claw Slash) or Phase 2 (High-Speed Dash Uppercut)
	if (_superTyrant.phase == 1 || _superTyrant.phase == 2) {
		const uint clip = _superTyrant.motion < _em09Model.motions.size() ? _superTyrant.motion : 4;
		const uint maxF = (clip < _em09Model.motions.size() && _em09Model.motions[clip].frames)
			? _em09Model.motions[clip].frames : 60;
		_superTyrant.frame += units * 1.15f;
		if (_superTyrant.phase == 2 && _superTyrant.frame < 38.0f) {
			moveInRoom(e._collisionMesh, _superTyrant.position, _superTyrant.dashDir * (units * 10.5f), 30.0f);
		}
		const float hitStart = (_superTyrant.phase == 2) ? 20.0f : 16.0f;
		const float hitReach = (_superTyrant.phase == 2) ? 155.0f : 135.0f;
		if (!_superTyrant.dealtHit && _superTyrant.frame >= hitStart) {
			const float curDx = targetPos.x() - _superTyrant.position.x();
			const float curDz = targetPos.z() - _superTyrant.position.z();
			if (sqrtf(curDx * curDx + curDz * curDz) <= hitReach) {
				const uint dmg = (_superTyrant.phase == 2) ? 330U : 230U;
				if (targetingSidekick) {
					if (_sidekickNpc.health <= dmg) {
						_sidekickNpc.health = 0;
						_sidekickNpc.active = false;
						const uint sidekickBit = (e._progress.character == 0) ? 34U : 37U;
						e._progress.campaign.set(0, sidekickBit, false);
						e._notice = (e._progress.character == 0)
							? "Rebecca was killed by Super Tyrant!"
							: "Barry was killed by Super Tyrant!";
					} else {
						_sidekickNpc.health -= dmg;
					}
					_superTyrant.dealtHit = true;
				} else if (e._playerDamage.invulnerability <= 0.0f && e._progress.health > 0) {
					e._progress.health = (e._progress.health > dmg) ? (e._progress.health - dmg) : 0U;
					e._playerDamage.invulnerability = 38.0f;
					if (e._sound)
						e._sound->playerCombatCue(playerPainCue(e._campaignRandom));
					_superTyrant.dealtHit = true;
				}
			}
		}
		if (_superTyrant.frame >= float(maxF - 1)) {
			_superTyrant.phase = 0;
			_superTyrant.motion = 15;
			_superTyrant.frame = 0.0f;
			_superTyrant.attackCooldown = 28.0f;
		}
		poseSuperTyrant();
		return;
	}

	// Phase 0: Relentless Super Tyrant pursuit
	const float turnLimit = units * 0.105f;
	const float diff = wrapHeading(desiredYaw - _superTyrant.yaw);
	_superTyrant.yaw = wrapHeading(_superTyrant.yaw + CLIP(diff, -turnLimit, turnLimit));

	if (_superTyrant.attackCooldown <= 0.0f && fabsf(diff) < 0.85f) {
		if (distXZ > 150.0f && distXZ <= 380.0f) {
			_superTyrant.phase = 2;
			_superTyrant.motion = 10;
			_superTyrant.frame = 0.0f;
			_superTyrant.dealtHit = false;
			_superTyrant.dashDir = Math::Vector3d(sinf(_superTyrant.yaw), 0.0f, cosf(_superTyrant.yaw));
			poseSuperTyrant();
			return;
		}
		if (distXZ <= 130.0f) {
			_superTyrant.phase = 1;
			_superTyrant.motion = 4;
			_superTyrant.frame = 0.0f;
			_superTyrant.dealtHit = false;
			poseSuperTyrant();
			return;
		}
	}

	if (distXZ > 58.0f) {
		const float speed = 4.6f;
		const Math::Vector3d step(sinf(_superTyrant.yaw) * speed * units, 0.0f, cosf(_superTyrant.yaw) * speed * units);
		moveInRoom(e._collisionMesh, _superTyrant.position, step, 28.0f);
	}
	_superTyrant.motion = 15;
	const uint runFrames = (15 < _em09Model.motions.size() && _em09Model.motions[15].frames)
		? _em09Model.motions[15].frames : 64;
	_superTyrant.frame = fmodf(_superTyrant.frame + units * 1.2f, float(MAX(1U, runFrames - 1)));
	poseSuperTyrant();
}

void HeliportEndingOwner::tryPlayCachedEndingMovie(const char *movieStem) {
	if (ConfMan.getBool("hd_probe_headless") || !ConfMan.hasKey("hd_movie_cache"))
		return;
	const Common::Path cacheDir = ConfMan.getPath("hd_movie_cache");
	const Common::String candidates[2] = {
		Common::String(movieStem) + ".avi",
		Common::String::format("ending-%u.avi", endingIndex)
	};
	for (uint c = 0; c < 2; ++c) {
		Common::FSNode node(cacheDir.join(candidates[c]));
		if (!node.exists())
			continue;
		Common::SeekableReadStream *stream = node.createReadStream();
		Video::AVIDecoder decoder;
		if (!stream || !decoder.loadStream(stream)) {
			delete stream;
			continue;
		}
		if (_e._sound)
			_e._sound->transitionMusic(true);
		decoder.start();
		const Graphics::PixelFormat fmt = Graphics::PixelFormat::createFormatRGBA32();
		bool skipped = false;
		while (!_e.shouldQuit() && !skipped && !decoder.endOfVideo()) {
			Common::Event ev;
			while (_e.pollInputEvent(ev, true)) {
				if (ev.type == Common::EVENT_QUIT)
					_e.quitGame();
				if (ev.type == Common::EVENT_KEYDOWN && !ev.kbdRepeat &&
				    (ev.kbd.keycode == Common::KEYCODE_ESCAPE || ev.kbd.keycode == Common::KEYCODE_RETURN || ev.kbd.keycode == Common::KEYCODE_KP_ENTER))
					skipped = true;
			}
			if (skipped || _e.shouldQuit())
				break;
			if (decoder.needsUpdate()) {
				const Graphics::Surface *frame = decoder.decodeNextFrame();
				if (frame) {
					Common::ScopedPtr<Graphics::Surface> rgba(frame->convertTo(fmt));
					if (rgba) {
						_e._system->fillScreen(0);
						_e._system->copyRectToScreen(rgba->getPixels(), rgba->pitch, 0, 0,
							MIN<int>(rgba->w, int(kWideWidth)), MIN<int>(rgba->h, int(kWideHeight)));
						_e._system->updateScreen();
						rgba->free();
					}
				}
			} else {
				_e._system->delayMillis(10);
			}
		}
		decoder.close();
		if (_e._sound)
			_e._sound->transitionMusic(false);
		break;
	}
}

void HeliportEndingOwner::loadResultPortrait(uint character, uint portraitSlot) {
	const uint slot = CLIP<uint>(portraitSlot, 1U, 4U);
	const uint key = (character << 4) | slot;
	if (_resultPortraitLoaded && _resultPortraitKey == key)
		return;
	if (_resultPortrait.getPixels()) {
		_resultPortrait.free();
		_resultPortraitLoaded = false;
	}
	const char *who = (character == 0) ? "chris" : "jill";
	const Common::String arcRel = Common::String::format("nativePC/arc/id/e_rom/result/result_%s.arc", who);
	const Common::String texRes = Common::String::format("id\\e_rom\\common\\tex\\common\\result\\result_%s0%u_ID_RAW", who, slot);
	Common::File f;
	ArcIndex arc;
	Common::String err;
	if (!f.open(Common::FSNode(ConfMan.getPath("path").join(arcRel))) || !arc.load(f, err))
		return;
	for (uint i = 0; i < arc.entries().size(); ++i) {
		if (arc.entries()[i].type == 0x241f5deb && arc.entries()[i].path == texRes) {
			Common::Array<byte> data;
			if (arc.readEntry(f, i, data, err) && decodeTexture(data, _resultPortrait, err)) {
				_resultPortraitLoaded = true;
				_resultPortraitKey = key;
			}
			break;
		}
	}
}

void HeliportEndingOwner::beginEndingSequence() {
	ProbeEngine &e = _e;
	countdownActive = false;

	const uint character = e._progress.character ? 1U : 0U;
	const bool partnerRescued = e._progress.campaign.get(1, 332);
	const bool sidekickAlive = (character == 0)
		? e._progress.campaign.get(0, 34)
		: e._progress.campaign.get(0, 37);
	const bool selfDestruct = e._progress.campaign.get(1, 215);

	// Exact 1-of-8 ending branch (0..7 -> 17_b..24_b)
	uint branch = character * 4U;
	if (partnerRescued && sidekickAlive)
		branch += 0U;
	else if (!partnerRescued && sidekickAlive)
		branch += 1U;
	else if (partnerRescued && !sidekickAlive)
		branch += 2U;
	else
		branch += 3U;

	endingIndex = branch;
	campaignCompleted = true;
	_endingSelfDestruct = selfDestruct;
	_endingPartnerRescued = partnerRescued;
	_endingSidekickAlive = sidekickAlive;
	_endingDispatchedCount = countDispatchedEnemies(e._progress.campaign);

	memset(e._keys, 0, sizeof(e._keys));
	e._knifeInput = KnifeInput();
	e._running = false;

	tryPlayCachedEndingMovie(endingCode());

	const uint portraitSlot = (branch % 4U) + 1U;
	loadResultPortrait(character, portraitSlot);

	_endingPhase = 1; // Phase 1: Epilogue & Staff Credits -> Phase 2: RE HD Result Screen
	_endingTimer = 0.0f;
}

bool HeliportEndingOwner::update(uint32 elapsed) {
	ProbeEngine &e = _e;
	if (!elapsed || _failed || e._customRoom)
		return false;

	_stage = e._stage;
	_room = e._room;
	const float units = MIN<uint32>(elapsed, 100) * 0.03f;

	// Advance Epilogue & Credits into Result Screen
	if (_endingPhase == 1) {
		_endingTimer += units;
		if (_endingTimer >= 240.0f) {
			_endingPhase = 2;
		}
		return true;
	}
	if (_endingPhase == 2)
		return false;

	bool changed = false;

	// Patch Rocket Launcher aim/fire motions whenever item 14 or 10 is equipped
	if (e._progress.equippedWeapon == 14 || e._progress.equippedWeapon == 10)
		ensureRocketLauncherWeaponReady();

	// Tick 3-minute self-destruct countdown across r501 -> r50d -> r303!
	if (countdownActive && !countdownPaused()) {
		countdownTicks -= units;
		changed = true;
		if (_stage == 3 && _room == 3)
			maybeDropRocketLauncher();
		if (countdownTicks <= 0.0f) {
			countdownTicks = 0.0f;
			countdownActive = false;
			e._progress.health = 0;
			if (e._sound)
				e._sound->firearmCue(6, 0);
			e._notice = "TIME EXPIRED - The Arklay Laboratory detonated!";
			return true;
		}
	}

	if (countdownPaused())
		return changed;

	// r501: Brad radio transmission on walking through AEV 0
	if (_stage == 5 && _room == 1 && !e._events.empty() && !e._progress.campaign.get(1, 325)) {
		if (insidePolygon(e._events[0].polygon, e._playerPosition.x(), e._playerPosition.z())) {
			e._progress.campaign.set(1, 325);
			e.showMessage("Brad (Radio): This is Brad! I'm running out of fuel!<PAGE>If there's anyone alive, contact me now or just give me a sign! I repeat — this is your last chance!", false);
			return true;
		}
	}

	// r50d: Auto-transit elevator shaft from r501 -> r303 (ADR[0] -> r303)
	if (_stage == 5 && _room == 13 && _r50dTransitTimer > 0.0f) {
		_r50dTransitTimer -= units;
		if (_r50dTransitTimer <= 0.0f && !e._doors.empty()) {
			const RoomDoor dest = e._doors[0];
			ProgressState dep = e._progress;
			e.loadRoom(dest.stage, dest.room, &dest.destination, dest.cut, dest.yaw, &dep, false, (5U << 8) | 13U);
			return true;
		}
	}

	// r303: Flare effect, Super Tyrant AI, Sidekick AI, and Brad's Rocket Launcher drop check
	if (_stage == 3 && _room == 3) {
		if (_flareTimer > 0.0f) {
			_flareTimer = MAX(0.0f, _flareTimer - units);
			changed = true;
		}
		if (_superTyrant.active && !_superTyrant.dying) {
			updateSuperTyrant(units);
			maybeDropRocketLauncher();
			changed = true;

			if (_sidekickNpc.active && _sidekickNpc.health > 0) {
				_sidekickNpc.yaw = atan2f(_superTyrant.position.x() - _sidekickNpc.position.x(),
					_superTyrant.position.z() - _sidekickNpc.position.z());
				_sidekickNpc.shotCooldown -= units;
				if (_sidekickNpc.shotCooldown <= 0.0f) {
					_sidekickNpc.shotCooldown = 60.0f;
					if (e._sound)
						e._sound->firearmCue(_sidekickNpc.plIndex == 2 ? 11 : 3, 0);
					_superTyrant.health = MAX<uint>(1U, _superTyrant.health > 80U ? _superTyrant.health - 80U : 1U);
					_normalDamageDealt += 80U;
					maybeDropRocketLauncher();
				}
			}
		}
	}

	return changed;
}

bool HeliportEndingOwner::interact() {
	ProbeEngine &e = _e;
	if (e._customRoom || busy() || !e._dialogPages.empty())
		return false;

	const Math::Vector3d &pos = e._playerPosition;
	const float yaw = e._playerYaw;

	// r501: Fuse Unit slot (AEV 2) & Elevator Switch (AEV 3)
	if (e._stage == 5 && e._room == 1) {
		const bool atSlot = (2 < e._events.size() && reachesHeliportEvent(e._events[2], pos, yaw)) ||
			(3 < e._events.size() && reachesHeliportEvent(e._events[3], pos, yaw));
		if (atSlot) {
			if (!e._progress.campaign.get(1, 326)) {
				const GameMessage *m = findMessageById(e._roomMessages, 1);
				return e.showMessage(m ? sanitizeHeliportText(m->text, false)
					: Common::String("The elevator isn't receiving power.<PAGE>The fuse unit is missing."), false);
			}
			if (!e._progress.campaign.get(1, 327)) {
				const GameMessage *m = findMessageById(e._roomMessages, 3);
				if (e.showMessage(m ? sanitizeHeliportText(m->text, true) : Common::String("Press the switch?\n<YN>"), true)) {
					_pendingElevatorSwitch = true;
					return true;
				}
			}
			return e.showMessage("The heliport elevator is open.", false);
		}
	}

	// r50d: Immediate manual transit if Enter pressed before auto-timer finishes
	if (e._stage == 5 && e._room == 13 && !e._doors.empty()) {
		const RoomDoor dest = e._doors[0];
		ProgressState dep = e._progress;
		return e.loadRoom(dest.stage, dest.room, &dest.destination, dest.cut, dest.yaw, &dep, false, (5U << 8) | 13U);
	}

	return false;
}

bool HeliportEndingOwner::dialog(bool accept) {
	if (!_pendingElevatorSwitch)
		return false;

	ProbeEngine &e = _e;
	_pendingElevatorSwitch = false;
	e._dialogPages.clear();
	e._dialogPage = 0;

	if (!accept)
		return true;

	e._progress.campaign.set(1, 327);
	if (1 < e._doors.size())
		e._doors[1].enabled = true;

	if (e._progress.campaign.get(1, 215)) {
		countdownActive = true;
		countdownTicks = 5400.0f; // 03:00:00 at 30 Hz
		e.showMessage("THREE MINUTES TO DETONATION!<PAGE>The heliport elevator is open — get to the roof!", false);
	} else {
		e.showMessage("The heliport elevator doors opened.", false);
	}
	return true;
}

bool HeliportEndingOwner::useItem(uint item) {
	ProbeEngine &e = _e;
	if (e._customRoom)
		return false;

	const Math::Vector3d &pos = e._playerPosition;
	const float yaw = e._playerYaw;

	// r501 AEV 2: Use Fuse Unit (97) -> consumes 97, sets (1, 326) & (4, 74)
	if (e._stage == 5 && e._room == 1 && item == 97 && !e._progress.campaign.get(1, 326)) {
		const bool reach = (2 < e._events.size() && reachesHeliportEvent(e._events[2], pos, yaw)) ||
			(3 < e._events.size() && reachesHeliportEvent(e._events[3], pos, yaw));
		if (reach && consumeBagItem(e._progress.inventory, 97)) {
			e._inventoryOpen = false;
			e._progress.campaign.set(1, 326);
			e._progress.campaign.set(4, 74);
			const GameMessage *m = findMessageById(e._roomMessages, 2);
			e.showMessage(m ? sanitizeHeliportText(m->text, false) : Common::String("The power has been restored."), false);
			return true;
		}
	}

	// r303 AEV 2 (or anywhere on helipad): Use Signal Rockets (106) -> launches flare!
	if (e._stage == 3 && e._room == 3 && item == 106 && !_flareLaunched) {
		if (!consumeBagItem(e._progress.inventory, 106))
			return false;
		e._inventoryOpen = false;
		_flareLaunched = true;
		_flareTimer = 75.0f;

		if (!e._progress.campaign.get(1, 215)) {
			// No Self-Destruct -> Helicopter arrives immediately for Ending & Result sequence!
			beginEndingSequence();
			return true;
		}

		// Self-Destruct Active -> Super Tyrant (uEm09, HP = 3000) bursts through the roof!
		if (!spawnSuperTyrant()) {
			_failed = true;
			return false;
		}
		maybeDropRocketLauncher();
		e._notice = "Signal flare launched! SUPER TYRANT burst onto the helipad - hold out for Brad!";
		return true;
	}

	return false;
}

bool HeliportEndingOwner::handleKey(Common::KeyCode key, bool pressed, bool repeat) {
	if (_endingPhase == 0)
		return false;
	if (!pressed || repeat)
		return true;

	if (_endingPhase == 1) {
		if (key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER ||
		    key == Common::KEYCODE_SPACE || key == Common::KEYCODE_ESCAPE) {
			_endingPhase = 2;
		}
		return true;
	}

	if (_endingPhase == 2) {
		if (key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER || key == Common::KEYCODE_ESCAPE) {
			_endingPhase = 0;
			if (!ConfMan.getBool("hd_probe_headless")) {
				if (!_e.beginTitleScreen())
					_e.openGameMenu();
			}
		}
		return true;
	}

	return true;
}

void HeliportEndingOwner::draw(Graphics::Surface &surface, const RoomProjection &projection,
		Common::Array<float> &depth, const ActorFlash &flash) {
	if (_e._customRoom || _endingPhase != 0)
		return;

	// Draw equipped 3D Rocket Launcher (item 14 / 10) attached to player's weapon bone
	if ((_e._progress.equippedWeapon == 14 || _e._progress.equippedWeapon == 10) &&
	    !_equippedRocketModel.mesh.vertices.empty() && _e._progress.health > 0 && _e._playerDamage.reaction < 0) {
		Common::Array<Math::Vector3d> rlPose;
		if (attachKnife(_equippedRocketModel.mesh, _e._bones, _e._playerBonePose, rlPose) && !rlPose.empty()) {
			drawPlayer(surface, _equippedRocketModel.mesh, projection, _e._playerPosition, _e._playerYaw, depth,
				_e._showTextures ? &_equippedRocketModel.materials : nullptr,
				_e._showTextures ? &_equippedRocketModel.textures : nullptr,
				&rlPose, &flash);
		}
	}

	if (_e._stage != 3 || _e._room != 3)
		return;

	RoomDiffuseLighting lighting;
	const bool hasLight = prepareRoomDiffuseLighting(_e._roomGeometry, flash.roomCut, flash.lightGroup, lighting, _e._status);

	// Draw Brad's dropped Rocket Launcher (item 14, col 368) at AEV 0 on the helipad
	if (_rocketDropped && !_e._progress.campaign.get(3, 368) && _rocketPickupModelLoaded &&
	    !_rocketPickupPose.empty() && !_e._events.empty()) {
		const Math::Vector3d rpos = heliportEventCenter(_e._events[0], 8.0f);
		if (hasLight) {
			drawRoomModelBanded(surface, _rocketPickupModel, projection, rpos, 0.75f, depth,
				_rocketPickupPose, _rocketPickupNormals, lighting, flash);
		} else {
			drawPlayer(surface, _rocketPickupModel.mesh, projection, rpos, 0.75f, depth,
				_e._showTextures ? &_rocketPickupModel.materials : nullptr,
				_e._showTextures ? &_rocketPickupModel.textures : nullptr,
				&_rocketPickupPose, &flash, &_rocketPickupNormals);
		}
	}

	// Draw surviving sidekick (Rebecca / Barry) and rescued partner (Jill / Chris)
	const HeliportNpc *npcs[] = {&_sidekickNpc, &_rescuedPartnerNpc};
	for (uint n = 0; n < ARRAYSIZE(npcs); ++n) {
		const HeliportNpc &npc = *npcs[n];
		if (!npc.active || npc.health == 0 || npc.pose.empty())
			continue;
		if (hasLight) {
			drawRoomModelBanded(surface, npc.model, projection, npc.position, npc.yaw, depth,
				npc.pose, npc.normals, lighting, flash);
		} else {
			drawPlayer(surface, npc.model.mesh, projection, npc.position, npc.yaw, depth,
				_e._showTextures ? &npc.model.materials : nullptr,
				_e._showTextures ? &npc.model.textures : nullptr,
				&npc.pose, &flash, &npc.normals);
		}
	}

	// Draw Super Tyrant (uEm09)
	if (_superTyrant.active && !_superTyrant.pose.empty() && _em09Loaded) {
		if (hasLight) {
			SceneActorModel stModel;
			stModel.mesh = _em09Model.mesh;
			stModel.materials = _em09Model.materials;
			stModel.textures = _em09Model.textures;
			drawRoomModelBanded(surface, stModel, projection, _superTyrant.position, _superTyrant.yaw, depth,
				_superTyrant.pose, _superTyrant.normals, lighting, flash);
		} else {
			drawPlayer(surface, _em09Model.mesh, projection, _superTyrant.position, _superTyrant.yaw, depth,
				_e._showTextures ? &_em09Model.materials : nullptr,
				_e._showTextures ? &_em09Model.textures : nullptr,
				&_superTyrant.pose, &flash, &_superTyrant.normals);
		}
	}
}

void HeliportEndingOwner::drawOverlay(Graphics::Surface &screen) const {
	const float uiScale = screen.w / 800.0f;
	const auto sc = [&](int v) { return int(roundf(v * uiScale)); };
	const uint32 white = screen.format.RGBToColor(226, 230, 234);
	const uint32 green = screen.format.RGBToColor(115, 228, 170);
	const uint32 amber = screen.format.RGBToColor(246, 196, 86);
	const uint32 red = screen.format.RGBToColor(242, 68, 68);
	const uint32 gold = screen.format.RGBToColor(245, 212, 120);
	const uint32 muted = screen.format.RGBToColor(160, 172, 184);

	// Full-screen Epilogue + Staff Credits (Phase 1) & RE HD Result Screen (Phase 2)
	if (_endingPhase == 1 || _endingPhase == 2) {
		if (_resultPortraitLoaded && _resultPortrait.getPixels()) {
			blitScaledSurface(screen, _resultPortrait);
			dimScreenRect(screen, 0, 0, screen.w, screen.h, _endingPhase == 1 ? 80 : 120);
		} else {
			screen.fillRect(screen.getRect(), screen.format.RGBToColor(10, 13, 18));
		}

		const bool chris = (_e._progress.character == 0);
		const char *protagName = chris ? "CHRIS REDFIELD" : "JILL VALENTINE";
		Common::String survivors = chris ? "Chris Redfield" : "Jill Valentine";
		if (_endingPartnerRescued)
			survivors += chris ? ", Jill Valentine" : ", Chris Redfield";
		if (_endingSidekickAlive)
			survivors += chris ? ", Rebecca Chambers" : ", Barry Burton";
		survivors += ", Brad Vickers";

		static const char *const kBranchTitles[8] = {
			"ENDING 17_b — DAWN OVER ARKLAY (CHRIS, JILL & REBECCA ESCAPE)",
			"ENDING 18_b — ESCAPE FROM ARKLAY (CHRIS & REBECCA SURVIVE)",
			"ENDING 19_b — BITTERSWEET DAWN (CHRIS & JILL SURVIVE)",
			"ENDING 20_b — LONE SURVIVOR (CHRIS ESCAPES ALONE)",
			"ENDING 21_b — DAWN OVER ARKLAY (JILL, CHRIS & BARRY ESCAPE)",
			"ENDING 22_b — ESCAPE FROM ARKLAY (JILL & BARRY SURVIVE)",
			"ENDING 23_b — BITTERSWEET DAWN (JILL & CHRIS SURVIVE)",
			"ENDING 24_b — LONE SURVIVOR (JILL ESCAPES ALONE)"
		};

		if (_endingPhase == 1) {
			const int boxW = sc(680), boxH = sc(380);
			const int left = (screen.w - boxW) / 2, top = (screen.h - boxH) / 2;
			dimScreenRect(screen, left, top, boxW, boxH, 70);
			screen.frameRect(Common::Rect(left, top, left + boxW, top + boxH), gold);

			_e._dialogFont.drawString(&screen, Common::U32String("RESIDENT EVIL HD REMASTER — EPILOGUE & CREDITS"),
				left + sc(28), top + sc(20), boxW - sc(56), gold);
			_e._dialogFont.drawString(&screen, Common::U32String(kBranchTitles[endingIndex < 8 ? endingIndex : 0]),
				left + sc(28), top + sc(52), boxW - sc(56), amber);

			Common::String epilogueLine1, epilogueLine2;
			if (_endingSelfDestruct) {
				epilogueLine1 = "Brad's chopper climbs into the breaking dawn as the Spencer Mansion and";
				epilogueLine2 = "the subterranean Arklay Laboratory vanish in a blinding fireball.";
			} else {
				epilogueLine1 = "Brad's chopper lifts away from the silent forest, leaving the Spencer Mansion";
				epilogueLine2 = "intact behind them... while an unstoppable shadow still stalks the woods.";
			}
			_e._dialogFont.drawString(&screen, Common::U32String(epilogueLine1),
				left + sc(28), top + sc(96), boxW - sc(56), white);
			_e._dialogFont.drawString(&screen, Common::U32String(epilogueLine2),
				left + sc(28), top + sc(120), boxW - sc(56), white);

			Common::String quote;
			if (chris && _endingSidekickAlive)
				quote = "Chris: \"Rebecca, you did just fine. This case was just too strange...\"";
			else if (!chris && _endingSidekickAlive)
				quote = "Barry: \"My wife and kids... they always wait up for me.\"";
			else if (_endingPartnerRescued)
				quote = "Together at last, the surviving S.T.A.R.S. members watch the sun rise.";
			else
				quote = "Exhausted and alone in the cabin, the nightmare of Arklay refuses to fade.";
			_e._dialogFont.drawString(&screen, Common::U32String(quote),
				left + sc(28), top + sc(160), boxW - sc(56), green);

			_e._dialogFont.drawString(&screen, Common::U32String("ORIGINAL DIRECTOR: SHINJI MIKAMI       HD REMASTER PRODUCER: YOSHIAKI HIRABAYASHI"),
				left + sc(28), top + sc(214), boxW - sc(56), muted);
			_e._dialogFont.drawString(&screen, Common::U32String("SCENARIO & LEVEL DESIGN: CAPCOM PRODUCTION STUDIO 4"),
				left + sc(28), top + sc(240), boxW - sc(56), muted);
			_e._dialogFont.drawString(&screen, Common::U32String("NATIVE ENGINE REPLICATION: OPENRE / SCUMMVM REEVENGI HD"),
				left + sc(28), top + sc(266), boxW - sc(56), muted);

			_e._dialogFont.drawString(&screen, Common::U32String("PRESS ENTER TO VIEW CLEAR RESULT"),
				left + sc(28), top + sc(332), boxW - sc(56), gold);
			return;
		}

		// Phase 2: Styled 1080p RE HD Result Screen
		const int panelW = sc(740), panelH = sc(450);
		const int left = (screen.w - panelW) / 2, top = (screen.h - panelH) / 2;
		dimScreenRect(screen, left, top, panelW, panelH, 65);
		screen.frameRect(Common::Rect(left, top, left + panelW, top + panelH), gold);

		const uint saves = _e._progress.saveCount;
		const char *rank = (saves <= 2 && _endingPartnerRescued && _endingSidekickAlive) ? "S"
			: (saves <= 6 && (_endingPartnerRescued || _endingSidekickAlive)) ? "A"
			: (saves <= 12) ? "B" : "C";

		_e._dialogFont.drawString(&screen, Common::U32String("TOTAL RESULT — CAMPAIGN CLEARED"),
			left + sc(28), top + sc(18), panelW - sc(56), gold);
		_e._dialogFont.drawString(&screen,
			Common::U32String(Common::String::format("OPERATIVE: %s      DIFFICULTY: %s      CLEAR RANK: %s",
				protagName, supplyDifficultyName(_e._progress.supplyDifficulty), rank)),
			left + sc(28), top + sc(50), panelW - sc(56), amber);

		_e._dialogFont.drawString(&screen, Common::U32String(kBranchTitles[endingIndex < 8 ? endingIndex : 0]),
			left + sc(28), top + sc(86), panelW - sc(56), white);
		_e._dialogFont.drawString(&screen,
			Common::U32String(Common::String::format("Survivors: %s", survivors.c_str())),
			left + sc(28), top + sc(114), panelW - sc(56), green);
		_e._dialogFont.drawString(&screen,
			Common::U32String(Common::String::format("Facility Outcome: %s",
				_endingSelfDestruct ? "SPENCER MANSION & ARKLAY LAB DESTROYED" : "FACILITY INTACT (NON-DESTRUCTION ENDING)")),
			left + sc(28), top + sc(142), panelW - sc(56), _endingSelfDestruct ? amber : red);

		// Official result_mes_eng stat rows
		_e._dialogFont.drawString(&screen,
			Common::U32String(Common::String::format("Ink Ribbons Used  ....................  %u", saves)),
			left + sc(36), top + sc(186), panelW - sc(72), white);
		_e._dialogFont.drawString(&screen,
			Common::U32String(Common::String::format("Creatures Dispatched  ................  %u", _endingDispatchedCount)),
			left + sc(36), top + sc(214), panelW - sc(72), white);
		_e._dialogFont.drawString(&screen,
			Common::U32String(Common::String::format("Final Condition / Health  ............  %u / %u",
				_e._progress.health, _e._progress.maxHealth)),
			left + sc(36), top + sc(242), panelW - sc(72), white);
		_e._dialogFont.drawString(&screen,
			Common::U32String(Common::String::format("Remaining Escape Time  ...............  %02d:%02d:%02d",
				int(countdownTicks / 30.0f) / 60,
				int(countdownTicks / 30.0f) % 60,
				CLIP<int>(int((countdownTicks - floorf(countdownTicks / 30.0f) * 30.0f) * (100.0f / 30.0f)), 0, 99))),
			left + sc(36), top + sc(270), panelW - sc(72), white);

		Common::String unlocks = "SPECIAL UNLOCKS: Closet Key, Once Again Mode";
		if (_e._progress.supplyDifficulty == kSupplyNormal || _e._progress.supplyDifficulty == kSupplyHard)
			unlocks += ", Real Survival Mode";
		_e._dialogFont.drawString(&screen, Common::U32String(unlocks),
			left + sc(28), top + sc(316), panelW - sc(56), gold);
		if (rank[0] == 'S') {
			_e._dialogFont.drawString(&screen, Common::U32String("BONUS WEAPONS: Infinite Rocket Launcher, Samurai Edge"),
				left + sc(28), top + sc(346), panelW - sc(56), gold);
		} else if (rank[0] == 'A') {
			_e._dialogFont.drawString(&screen, Common::U32String("BONUS WEAPON: Barry's Custom Samurai Edge"),
				left + sc(28), top + sc(346), panelW - sc(56), gold);
		}

		_e._dialogFont.drawString(&screen, Common::U32String("PRESS ENTER TO RETURN TO TITLE"),
			left + sc(28), top + sc(398), panelW - sc(56), green);
		return;
	}

	// Signal flare crimson sky tint on helipad
	if (_stage == 3 && _room == 3 && _flareTimer > 0.0f) {
		const int bx = sc(205), by = sc(14), bw = sc(345), bh = sc(24);
		dimScreenRect(screen, bx, by, bw, bh, 50);
		_e._dialogFont.drawString(&screen, Common::U32String("SIGNAL FLARE - CHOPPER INBOUND"),
			bx + sc(8), by + sc(3), bw - sc(16), red);
	}

	// Surviving sidekick HP bar on helipad during Super Tyrant battle
	if (_stage == 3 && _room == 3 && _sidekickNpc.active && _sidekickNpc.health > 0 && superTyrantAlive()) {
		const int sx = sc(16), sy = sc(14), sw = sc(200), sh = sc(24);
		dimScreenRect(screen, sx, sy, sw, sh, 50);
		const char *sname = (_sidekickNpc.plIndex == 3) ? "REBECCA" : "BARRY";
		_e._dialogFont.drawString(&screen,
			Common::U32String(Common::String::format("%s  %u / %u", sname, _sidekickNpc.health, _sidekickNpc.maxHealth)),
			sx + sc(8), sy + sc(3), sw - sc(16), green);
	}

	// Crisp Top-Right Self-Destruct Countdown HUD: TIME  MM:SS:CC
	if (countdownActive && _e._progress.health > 0) {
		const float clamped = MAX(0.0f, countdownTicks);
		const int totalSec = int(clamped / 30.0f);
		const int mins = totalSec / 60;
		const int secs = totalSec % 60;
		const int centis = CLIP<int>(int((clamped - float(totalSec * 30)) * (100.0f / 30.0f)), 0, 99);
		const bool urgent = clamped <= 900.0f;

		const int tx = sc(558), ty = sc(62), tw = sc(230), th = sc(28);
		screen.fillRect(Common::Rect(tx, ty, tx + tw, ty + th), screen.format.RGBToColor(16, 12, 14));
		screen.frameRect(Common::Rect(tx, ty, tx + tw, ty + th), urgent ? red : amber);
		_e._dialogFont.drawString(&screen,
			Common::U32String(Common::String::format("TIME  %02d:%02d:%02d", mins, secs, centis)),
			tx + sc(14), ty + sc(5), tw - sc(24), urgent ? red : amber);
	}
}

uint HeliportEndingOwner::targetCount() const {
	return (_stage == 3 && _room == 3 && superTyrantAlive()) ? 1U : 0U;
}

void HeliportEndingOwner::collectTargets(Common::Array<KnifeTarget> &targets, uint baseActor) const {
	if (_stage != 3 || _room != 3 || !superTyrantAlive())
		return;
	KnifeTarget t;
	t.actor = baseActor;
	t.position = _superTyrant.position;
	KnifeCapsule lower;
	lower.bottom = _superTyrant.position;
	lower.radius = 64.0f;
	lower.height = 140.0f;
	t.capsules.push_back(lower);
	KnifeCapsule upper;
	upper.bottom = _superTyrant.position + Math::Vector3d(0.0f, 90.0f, 0.0f);
	upper.radius = 64.0f;
	upper.height = 145.0f;
	t.capsules.push_back(upper);
	targets.push_back(t);
}

bool HeliportEndingOwner::hitTarget(uint relativeIndex, uint weaponClass) {
	if (relativeIndex != 0 || _stage != 3 || _room != 3 || !superTyrantAlive())
		return false;

	const uint eq = _e._progress.equippedWeapon;
	const bool isRocket = (eq == 14 || eq == 10 || weaponClass == 7 || weaponClass == 6 || weaponClass == 99);

	// Rocket Launcher (14 / 10) One-Shot Obliteration!
	if (isRocket) {
		_superTyrant.health = 0;
		_superTyrant.dying = true;
		_superTyrant.active = false;
		_superTyrant.phase = 4;
		_e._progress.campaign.set(1, 352);
		countdownActive = false;
		if (_e._sound)
			_e._sound->firearmCue(6, 0);
		beginEndingSequence();
		return true;
	}

	// Normal-weapon 1 HP clamp (0x5ac2dd): subtracts damage, staggers, reduces wait for Brad's drop, NEVER kills!
	const uint dmg = normalSuperTyrantDamage(weaponClass, eq);
	_normalDamageDealt += dmg;
	_dropBonusTicks += float(dmg) * 3.75f;
	_superTyrant.health = MAX<uint>(1U, _superTyrant.health > dmg ? (_superTyrant.health - dmg) : 1U);
	if (_superTyrant.phase != 2) {
		_superTyrant.phase = 3;
		_superTyrant.timer = 11.0f;
		_superTyrant.motion = 23;
		_superTyrant.frame = 0.0f;
	}
	poseSuperTyrant();
	maybeDropRocketLauncher();
	return true;
}

} // namespace HD
} // namespace Reevengi
