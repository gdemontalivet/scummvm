/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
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
bool ProbeEngine::verifyCollarExamination() {
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();
	initGraphics(kSceneWidth, screenHeight(_wide),&format);
	const ProgressState progress=_progress; const CampaignRandom random=_campaignRandom;
	const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw;
	const uint stage=_stage,room=_room,cut=_cameraIndex; const Common::String notice=_notice;
	const uint32 noticeUntil=_noticeUntil;
	const auto fail=[&](const char *message) { _status=message; warning("HD Collar examination: %s",message); return false; };
	const auto finish=[&](bool accept) { for (uint i=0;i<64 && !_dialogPages.empty();++i) closeDialog(accept); };
	const auto capture=[&](const char *name)->bool {
		if (!ConfMan.hasKey("hd_transition_capture")) return true;
		draw(); Graphics::Surface screen; screen.copyFrom(*_system->lockScreen()); _system->unlockScreen();
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
		const bool ok=out && Image::writePNG(*out,screen); screen.free(); return ok;
	};
	const ItemDefinition *collar=_itemRules.get(24),*coin=_itemRules.get(23);
	if (!collar || collar->examineType!=4 || collar->examineDirection!=0 || collar->examineResult!=23 || collar->examineMessage!=124 ||
	    !coin || coin->examineType!=2 || coin->examineDirection!=1 || coin->examineResult!=29 || coin->examineMessage!=121)
		return fail("Installed Collar/Coin examination metadata differs from the source handlers");
	// Isolated ownership fixture; never sets the dog, Collar-acquisition or
	// Armor Key flags. The real encounter remains the ownership prerequisite.
	_progress.inventory=Inventory(); _progress.equippedWeapon=0;
	if (!_progress.inventory.add(24)) return false;
	while (_progress.inventory.add(34)) {}
	_inventorySelection=0; _inventoryOpen=true; openItemExamination();
	if (!_examineOpen || _examineModel.item!=24 || _examineModel.bones.size()!=4 || _examineModel.motions[0].frames!=101 ||
	    !capture("collar-examine-front.png")) return fail("Original Collar model/motion cannot be examined");
	_examineYaw=float(M_PI); examinationKey(Common::KEYCODE_RETURN);
	if (_pendingExamineItem || !_dialogPages.empty() || _itemTransform || !_progress.inventory.count(24)) return fail("Collar button accepted the wrong side");
	examinationKey(Common::KEYCODE_r); examinationKey(Common::KEYCODE_RETURN);
	if (_pendingExamineItem!=24) return fail("Original Collar button confirmation was not shown");
	finish(false);
	if (_itemTransform || !_progress.inventory.count(24) || _progress.inventory.count(23)) return fail("Cancelled Collar confirmation changed ownership");
	// A missing result asset must preserve the Collar and its current model.
	examinationKey(Common::KEYCODE_RETURN);
	const Common::Path game=ConfMan.getPath("path"); ConfMan.setPath("path",game.join("missing-collar-result-fixture"));
	finish(true); ConfMan.setPath("path",game);
	if (_itemTransform || !_progress.inventory.count(24) || _examineModel.item!=24) return fail("Failed result loading consumed the Collar");
	_inventoryOpen=false; _examineOpen=false;
	const char *before="hd-collar-before-verification",*after="hd-collar-after-verification";
	if (!saveProgress(before)) return fail(_status.c_str());
	_inventoryOpen=true; openItemExamination(); examinationKey(Common::KEYCODE_RETURN); finish(true);
	if (_itemTransform!=24 || _examineItem!=24 || !_progress.inventory.count(24) || _progress.inventory.count(23))
		return fail("Collar committed its result before the original animation");
	const float first=_itemTransformFrame;
	_focusPaused=true; const bool paused=updateItemTransform(100); _focusPaused=false;
	if (paused || _itemTransformFrame!=first || updateItemTransform(0)) return fail("Item animation advanced through focus pause or zero time");
	examinationKey(Common::KEYCODE_ESCAPE);
	if (!_examineOpen || !_inventoryOpen) return fail("Closing examination interrupted a committed button action");
	for (uint i=0;i<17;++i) updateItemTransform(100);
	if (_itemTransform!=24 || _itemTransformFrame!=51 || !_progress.inventory.count(24) || !capture("collar-button-motion.png"))
		return fail("Collar did not retain its source item during the 101-frame motion");
	Common::Array<Math::Vector3d> start,middle;
	if (!posePlayer(_examineModel.mesh,_examineModel.bones,&_examineModel.motions[0],0,start,_status) ||
	    !posePlayer(_examineModel.mesh,_examineModel.bones,&_examineModel.motions[0],51,middle,_status)) return false;
	float deformation=0; for (uint v=0;v<start.size();++v) deformation=MAX(deformation,(start[v]-middle[v]).length());
	for (uint i=0;i<50 && _itemTransform;++i) updateItemTransform(100);
	if (_itemTransform || _examineModel.item!=23 || !_progress.inventory.count(23) || _progress.inventory.count(24) ||
	    _progress.inventory.slots[1].item!=34 || deformation<0.01f || !capture("collar-result-coin.png")) return fail("Collar motion did not publish its Coin in the same full-bag slot");
	examinationKey(Common::KEYCODE_RETURN);
	if (_pendingExamineItem || !_dialogPages.empty()) return fail("Coin unfolding accepted its front side");
	_examineYaw=float(M_PI); examinationKey(Common::KEYCODE_RETURN); finish(false);
	if (!_progress.inventory.count(23) || _itemTransform) return fail("Cancelled Coin action changed ownership");
	examinationKey(Common::KEYCODE_RETURN); finish(true);
	if (_itemTransform!=23 || _examineModel.bones.size()!=6 || _examineModel.motions[0].frames!=31) return fail("Coin did not load its original unfolding motion");
	for (uint i=0;i<5;++i) updateItemTransform(100);
	if (_itemTransform!=23 || _itemTransformFrame!=15 || !_progress.inventory.count(23) || !capture("coin-unfolding-motion.png")) return fail("Coin result was published before unfolding");
	for (uint i=0;i<20 && _itemTransform;++i) updateItemTransform(100);
	if (_itemTransform || _examineModel.item!=29 || _progress.inventory.count(23) || !_progress.inventory.count(29) ||
	    _progress.inventory.slots[1].item!=34 || !capture("coin-result-imitation-key.png")) return fail("Coin did not become the original Imitation of a Key");
	if (memcmp(&progress.campaign,&_progress.campaign,sizeof(progress.campaign)) || memcmp(&random,&_campaignRandom,sizeof(random)))
		return fail("Item examination granted encounter/Armor Key flags or changed campaign RNG");
	_inventoryOpen=false; _examineOpen=false;
	if (!saveProgress(after) || !loadProgress(before) || !_progress.inventory.count(24) || _itemTransform) return fail("Pre-examination Collar save did not restore");
	_inventoryOpen=true; _inventorySelection=0; openItemExamination(); examinationKey(Common::KEYCODE_RETURN); finish(true);
	if (_itemTransform!=24 || !loadProgress(after) || !_progress.inventory.count(29) || _itemTransform || _examineOpen)
		return fail("Disk restoration retained a pending item transformation");
	for (const char *prefix:{before,after}) for (const char *suffix:{"-a.sav","-b.sav"}) _system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
	_progress=progress;
	if (!loadRoom(stage,room,&position,cut,yaw,&progress)) return false;
	_campaignRandom=random; _notice=notice; _noticeUntil=noticeUntil;
	debug("HD Collar examination: PASS: isolated owned-item fixture, installed table24/type4/button124 -> Coin23 -> Imitation29, front/back and cancel refusal, failed result-asset conservation, original101/31-frame motions (%.3f deformation), full-bag same-slot publication only after animation, focus/zero-time/close gates, no encounter/acquisition/Armor Key flag or RNG grant, pre/post disk saves and pending-animation reset; original campaign restored; dog acquisition remains pending",deformation);
	return true;
}
} // namespace HD
} // namespace Reevengi
