/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/opening.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::verifyPoison() {
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32(); initGraphics(kSceneWidth, screenHeight(_wide),&format);
	const ProgressState saved=_progress; const CampaignRandom savedRandom=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex; const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw;
	const bool animate=_animate,automatic=_automaticCamera,automaticMotion=_automaticMotion; const Common::String notice=_notice; const uint32 noticeUntil=_noticeUntil;
	const auto fail=[&](const char *message) { warning("HD poison: %s (%s)",message,_status.c_str()); _status=message; return false; };
	const auto capture=[&](const char *name)->bool {
		if (!ConfMan.hasKey("hd_transition_capture")) return true;
		const bool playing=_animate; _animate=true; // Draw the held posed mesh, not the debug bind pose.
		draw(); _animate=playing; Graphics::Surface screen; screen.copyFrom(*_system->lockScreen()); _system->unlockScreen();
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
		const bool ok=out && Image::writePNG(*out,screen); screen.free(); return ok;
	};
	const auto slot=[&](uint item)->uint { for (uint s=0;s<_progress.inventory.capacity;++s) if (_progress.inventory.slots[s].item==item) return s; return _progress.inventory.capacity; };
	const auto ordinary=[&]()->bool { for (uint i=0;i<64;++i) if (tryOrdinaryPoison(_progress,_campaignRandom)) return true; return false; };
	_progress.startChris(); if (!loadRoom()) return false;
	for (uint item:{34U,36U,41U,78U}) if (!loadInventoryIcon(item)) return false;
	_animate=false; _automaticCamera=false; _automaticMotion=false; memset(_keys,0,sizeof(_keys)); _noticeUntil=0;
	// Controlled accepted-venom fixture: no current zombie is assigned an
	// invented poisonous attack. Venomous enemy contact bindings are pending.
	_progress.health=700;
	if (!ordinary() || healthCondition(_progress.health,1400,_progress.poisonFlags)!=kHealthPoison || !capture("poison-status.png")) return fail("Source ordinary exposure did not display poison");
	_progress.poisonClock=18.5f; const uint hp=_progress.health; const auto before=_campaignRandom;
	if (updatePlayer(16) || _progress.health!=hp) return fail("Poison fired before its source threshold");
	if (!updatePlayer(1) || _progress.health!=hp-1 || fabsf(_progress.poisonClock-0.01f)>0.001f) return fail("Poison did not damage/redraw at its original 19-unit boundary");
	auto expected=before; expected.next(); if (memcmp(&expected,&_campaignRandom,sizeof(expected))) return fail("A poison tick lost its original zero-variance RNG word");
	const uint wounded=_progress.health; const float clock=_progress.poisonClock; const auto pausedRandom=_campaignRandom;
	for (uint mode=0;mode<8;++mode) {
		if (mode==0) _focusPaused=true;
		if (mode==1) _inventoryOpen=true;
		if (mode==2) _filesOpen=true;
		if (mode==3) _examineOpen=true;
		if (mode==4) _boxOpen=true;
		if (mode==5) _saveMenuMode=kSaveMenuLoad;
		if (mode==6) _dialogPages.push_back("Paused diagnostic dialogue");
		if (mode==7) _paused=true;
		if (updatePlayer(100) || _progress.health!=wounded || _progress.poisonClock!=clock || memcmp(&pausedRandom,&_campaignRandom,sizeof(pausedRandom))) return fail("A paused poison state advanced");
		_focusPaused=false; _inventoryOpen=false; _filesOpen=false; _examineOpen=false; _boxOpen=false; _saveMenuMode=kSaveMenuNone; _dialogPages.clear(); _paused=false;
	}
	_progress.health=2; _progress.poisonClock=18.9f;
	if (!updatePlayer(100) || _progress.health!=1) return fail("Poison did not reach its source nonlethal floor");
	const auto floorRandom=_campaignRandom;
	for (uint i=0;i<20;++i) updatePlayer(100);
	if (_progress.health!=1 || memcmp(&floorRandom,&_campaignRandom,sizeof(floorRandom))) return fail("Poison killed at 1 HP or sampled unused damage randomness");
	if (!_progress.inventory.add(36)) return fail("Cannot prepare isolated Blue Herb");
	_inventoryOpen=true; _inventorySelection=slot(36); useInventoryItem();
	if (_progress.poisonFlags || _progress.health!=1 || _progress.inventory.count(36) || !capture("poison-blue-cured.png")) return fail("Blue Herb did not cure ordinary poison without healing");
	_inventoryOpen=false; updatePlayer(0);
	if (_progress.poisonClock) return fail("The source poison clock did not clear after cure");
	_progress.health=500;
	if (!applySpecialPoison(_progress) || !_progress.campaign.get(1,48) || !_progress.inventory.add(36)) return fail("Original special-poison gate did not initialize");
	_inventoryOpen=true; _inventorySelection=slot(36); useInventoryItem();
	if (_progress.poisonFlags!=4 || _progress.health!=500 || _progress.inventory.count(36)) return fail("Blue Herb incorrectly cured special poison");
	_inventoryOpen=false;
	if (!ordinary() || !_progress.inventory.add(34) || !_progress.inventory.add(36)) return fail("Cannot prepare the mixed poison/Blue Herb combination fixture");
	_inventoryOpen=true; _combineSource=-1; _inventorySelection=slot(34); combineInventoryItems(); _inventorySelection=slot(36); combineInventoryItems();
	_inventorySelection=slot(41); if (_inventorySelection>=_progress.inventory.capacity) return fail("Original Green/Blue combination was not produced");
	useInventoryItem();
	if (_progress.poisonFlags!=4 || _progress.health!=850 || _progress.inventory.count(41) || !capture("poison-special-blue-mixture.png")) return fail("Green/Blue mixture did not heal and clear only ordinary poison");
	_inventoryOpen=false;
	if (!_progress.inventory.addHandgun(7) || !_progress.equipWeapon(3)) return fail("Cannot prepare weapon metadata alongside poison");
	_progress.poisonClock=18.25f;
	const Math::Vector3d actorPosition=_playerPosition; const float actorYaw=_playerYaw;
	if (!loadRoom(_stage,_room,&actorPosition,_cameraIndex,actorYaw) || _progress.poisonClock || _progress.poisonFlags!=4 || _progress.health!=850 || _progress.handgunRounds()!=7) return fail("Room recreation did not retain status/HP/ammunition with a fresh actor clock");
	_animate=false; _automaticCamera=false; _automaticMotion=false;
	_progress.poisonClock=18.25f;
	if (loadRoom(9,255) || _progress.poisonClock!=18.25f) return fail("Failed room load changed the live poison clock");
	const char *prefix="hd-poison-verification";
	if (!saveProgress(prefix) || _progress.poisonClock!=18.25f) return fail("Writing a save reset the live actor clock");
	_progress.poisonFlags=0; _progress.poisonClock=0; _progress.health=1400;
	if (!loadProgress(prefix) || _progress.poisonFlags!=4 || _progress.poisonClock || _progress.health!=850 || _progress.handgunRounds()!=7) return fail("Incoming poisoned disk save did not restore status/HP/ammunition with a fresh actor clock");
	_animate=false; _automaticCamera=false; _automaticMotion=false;
	updatePlayer(33); for (uint i=0;i<6;++i) updatePlayer(100);
	if (_progress.health!=850 || fabsf(_progress.poisonClock-18.99f)>0.001f) return fail("Loaded poison damaged before its fresh drain period elapsed");
	updatePlayer(1);
	if (_progress.health!=849 || fabsf(_progress.poisonClock-0.02f)>0.001f) return fail("Loaded poison did not damage at its fresh actor boundary");
	if (!_progress.inventory.add(78)) return fail("Cannot prepare isolated Serum");
	_inventoryOpen=true; _inventorySelection=slot(78); useInventoryItem();
	if (_progress.poisonFlags || _progress.health!=849 || _progress.inventory.count(78) || !capture("poison-serum-cured.png")) return fail("Serum did not clear special poison without healing");
	_inventoryOpen=false; updatePlayer(1);
	if (_progress.poisonClock || applySpecialPoison(_progress) || !saveProgress(prefix) || !loadProgress(prefix) || _progress.poisonFlags || _progress.health!=849 || !_progress.campaign.get(1,48)) return fail("Cured disk state lost its original special-poison story gate");
	for (uint i=0;i<2;++i) _system->getSavefileManager()->removeSavefile(Common::String(prefix)+(i ? "-b.sav" : "-a.sav"));
	_progress=saved; if (!loadRoom(stage,room,&position,cut,yaw,&saved)) return false;
	_campaignRandom=savedRandom; _animate=animate; _automaticCamera=automatic; _automaticMotion=automaticMotion; _notice=notice; _noticeUntil=noticeUntil;
	debug("HD poison: PASS: accepted-exposure fixtures, real player clock/drain/RNG/nonlethal floor, eight pause gates, HUD/inventory poison, actual Blue/mixed-herb/Serum use, special story gate, incoming poisoned/cured disk saves, room recreation/failure, live-save clock preservation and fresh loaded drain period/ammunition; source scene restored; venomous enemy contacts remain pending");
	return true;
}
} // namespace HD
} // namespace Reevengi
