/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::verifyWhistle() {
	if (_stage!=2 || _room!=4 || !_progress.inventory.count(45) || _progress.inventory.count(96) ||
	    _progress.campaign.get(3,124) || _progress.campaign.get(3,510)) {
		_status="Whistle replay requires actual Sword-door progression with an uncollected library whistle"; return false;
	}
	const auto finish=[&](bool accept) { for (uint i=0;i<64 && !_dialogPages.empty();++i) closeDialog(accept); };
	const auto contactDoor=[&](uint stage,uint room)->bool {
		for (uint d=0;d<_doors.size();++d) {
			const RoomDoor &door=_doors[d]; if (door.stage!=stage || door.room!=room) continue;
			float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
			for (const Math::Vector2d &p:door.polygon) { left=MIN(left,p.getX()); right=MAX(right,p.getX()); top=MIN(top,p.getY()); bottom=MAX(bottom,p.getY()); }
			for (int band=0;band<10;++band) for (float x=left-40;x<=right+40;x+=15) for (float z=top-40;z<=bottom+40;z+=15) {
				float y; if (!floorHeight(_collisionMesh,x,z,band*50,40,40,y)) continue;
				Math::Vector3d p(x,y,z); moveInRoom(_collisionMesh,p,Math::Vector3d());
				for (uint h=0;h<8;++h) if (facingDoor(_doors,p,h*float(M_PI/4))==int(d)) { _playerPosition=p; _playerYaw=h*float(M_PI/4); return true; }
			}
		}
		_status="No reachable original library-route door"; return false;
	};
	if (!contactDoor(2,6)) return false; useDoor();
	if (_stage!=2 || _room!=6 || _pickups.size()!=1 || _pickups[0].item!=96) { _status="Original library door did not load the whistle binding"; return false; }
	const RoomPickup pickup=_pickups[0];
	if (fabsf(pickup.position.x()+26.9588f)>0.01f || fabsf(pickup.position.y()-96)>0.01f ||
	    fabsf(pickup.position.z()-313.1445f)>0.01f) { _status="Whistle world placement differs from the original AEV-relative initializer"; return false; }
	bool captureFailed=false;
	const auto captureWorld=[&](const char *name)->uint {
		Graphics::Surface screen; screen.copyFrom(_background); Common::Array<float> depth=_roomDepth;
		drawPickups(screen,RoomProjection(_cameras[_cameraIndex],kSceneWidth,kSceneHeight),depth,ActorFlash());
		uint pixels=0;
		for (int y=0;y<int(kSceneHeight);++y) for (int x=0;x<int(kSceneWidth);++x) if (READ_UINT32(screen.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y))) ++pixels;
		if (name && ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			if (!out || !Image::writePNG(*out,screen)) captureFailed=true;
		}
		screen.free(); return pixels;
	};
	const uint arrivalCut=_cameraIndex; uint itemCut=0, visible=0;
	for (const CameraRegion &region:_cameraRegions) {
		if (!region.enabled) continue;
		if (!loadBackground(region.cut)) return false;
		const uint pixels=captureWorld(nullptr); if (pixels>visible) { visible=pixels; itemCut=region.cut; }
	}
	if (visible<8 || !loadBackground(itemCut) || !captureWorld("r206-whistle-world.png") || captureFailed || !loadBackground(arrivalCut)) {
		_status="Original whistle world model is not visible in any library camera"; return false;
	}
	uint steps=0;
	const auto walk=[&](const Math::Vector3d &target)->bool {
		for (uint i=0;i<1000;++i) {
			Math::Vector3d delta=target-_playerPosition; delta.y()=0; if (delta.length()<2) return true;
			const Math::Vector3d old=_playerPosition; _playerYaw=atan2f(delta.x(),delta.z()); _keys[0]=true;
			updatePlayer(16); _keys[0]=false; ++steps;
			if ((_playerPosition-old).length()<0.001f) break;
		}
		_status=Common::String::format("Library collision approach blocked at %.2f %.2f %.2f",_playerPosition.x(),_playerPosition.y(),_playerPosition.z()); return false;
	};
	for (const Math::Vector3d &point:{Math::Vector3d(-150,0,260),Math::Vector3d(-35,0,269)}) if (!walk(point)) return false;
	_playerYaw=0;
	if (currentInteraction()!=1) { _status="Collision walk did not reach the whistle's original event"; return false; }
	const Math::Vector3d contact=_playerPosition;
	_playerYaw=float(M_PI); interact();
	if (_pendingWorldPickup>=0) { _status="Whistle accepted a wrong-facing approach"; return false; } finish(false); _playerYaw=0;
	interact(); if (!_pendingPickup || _pendingWorldPickup!=0) { _status="Original whistle pickup prompt is missing"; return false; }
	finish(false);
	if (_progress.inventory.count(96) || _progress.campaign.get(3,124) || _progress.campaign.get(3,510)) return false;
	const Inventory bag=_progress.inventory;
	while (_progress.inventory.add(69)) {}
	interact(); finish(true);
	if (_progress.inventory.count(96) || _progress.campaign.get(3,124) || _progress.campaign.get(3,510)) { _status="Full bag committed the whistle/memo"; return false; }
	_progress.inventory=bag;
	interact(); _playerPosition.x()=-170; finish(true); _playerPosition=contact;
	if (_progress.inventory.count(96) || _progress.campaign.get(3,510)) { _status="Stale confirmation collected a remote whistle"; return false; }
	Common::String memo; if (!collectedFileText(4,memo)) return false;
	const Common::Array<GameMessage> originalFiles=_fileMessages;
	for (GameMessage &message:_fileMessages) if (message.id==4) message.text="<UNSUPPORTED>";
	interact(); finish(true); _fileMessages=originalFiles;
	if (_progress.inventory.count(96) || _progress.campaign.get(3,124) || _progress.campaign.get(3,510)) { _status="Failed memo presentation lost the original pickup"; return false; }
	const char *before="openre-hd-whistle-before-verify", *after="openre-hd-whistle-after-verify";
	Common::SaveFileManager &manager=*_system->getSavefileManager();
	const auto cleanup=[&]() { for (const char *prefix:{before,after}) for (const char *suffix:{"-a.sav","-b.sav"}) { manager.clearError(); manager.removeSavefile(Common::String(prefix)+suffix); } };
	cleanup(); if (!saveProgress(before)) return false;
	const CampaignFlags priorFlags=_progress.campaign;
	interact(); closeDialog(true);
	Common::Array<Common::String> pages;
	if (!messagePages(memo,pages) || _dialogPages!=pages || _bookRead!=3 || _inventoryOpen ||
	    _progress.inventory.count(96)!=1 || !_progress.campaign.get(3,124) || !_progress.campaign.get(3,510)) {
		_status="Whistle acquisition did not hand off to its original eight-page memo"; return false;
	}
	CampaignFlags expected=priorFlags; expected.set(3,124); expected.set(3,510);
	if (memcmp(expected.words,_progress.campaign.words,sizeof(expected.words)) || _progress.inventory.count(24)) { _status="Whistle pickup changed an unrelated encounter/Collar flag"; return false; }
	const auto capture=[&](const char *name,uint height)->bool {
		Graphics::Surface screen; screen.create(kSceneWidth,height,Graphics::PixelFormat::createFormatRGBA32()); screen.fillRect(screen.getRect(),0); drawDialog(screen);
		bool ok=true;
		if (ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			ok=out && Image::writePNG(*out,screen);
		}
		screen.free(); return ok;
	};
	if (!capture("r206-whistle-memo.png",kWideHeight)) return false;
	const Math::Vector3d paused=_playerPosition; _keys[0]=true;
	const bool moved=updatePlayer(100), panned=updateCameraPan(100); _keys[0]=false;
	if (moved || panned || (_playerPosition-paused).length()>0.001f) { _status="Memo reader did not pause gameplay"; return false; }
	finish(true); if (_bookRead || _inventoryOpen || _filesOpen || !saveProgress(after)) return false;
	const uint readingCut=_cameraIndex;
	if (!loadBackground(itemCut) || captureWorld("r206-whistle-collected.png") || captureFailed || !loadBackground(readingCut)) { _status="Collected whistle still renders in the library"; return false; }
	if (!loadProgress(before) || _progress.inventory.count(96) || _progress.campaign.get(3,510) || currentInteraction()!=1 ||
	    !loadProgress(after) || _progress.inventory.count(96)!=1 || !_progress.campaign.get(3,510) || currentInteraction()==1) {
		_status="Whistle/memo incoming pre/post saves use stale ownership"; return false;
	}
	_inventoryOpen=true; openFiles();
	const Common::Array<uint> files=collectedFiles();
	if (!_filesOpen || files.size()!=2 || files[0]!=2 || files[1]!=4 || !capture("r206-files-600.png",kSceneHeight) || !capture("r206-files-450.png",kWideHeight)) return false;
	fileMenuKey(Common::KEYCODE_DOWN); fileMenuKey(Common::KEYCODE_RETURN);
	if (_filesOpen || _dialogPages!=pages || _fileReturnMode!=2) return false;
	finish(true); if (!_filesOpen || !_inventoryOpen || _fileSelection!=1) return false;
	fileMenuKey(Common::KEYCODE_UP); fileMenuKey(Common::KEYCODE_RETURN);
	if (_filesOpen || _bookRead!=2 || _fileReturnMode!=2) return false;
	for (uint i=0;i<20 && _bookRead==2;++i) updateBookReading(100); finish(true);
	if (!_filesOpen || !_inventoryOpen) { _status="Book reader did not return to the Files menu"; return false; }
	fileMenuKey(Common::KEYCODE_ESCAPE);
	if (_filesOpen || !_inventoryOpen) return false;
	uint slot=0; for (uint i=0;i<_progress.inventory.capacity;++i) if (_progress.inventory.slots[i].item==96) slot=i;
	_inventorySelection=slot; openItemExamination();
	if (!_examineOpen || _examineModel.item!=96 || !capture("r206-whistle-examine.png",kWideHeight)) { _status="Original whistle examination model is absent"; return false; }
	const GameMessage *description=itemMessage(96,1); Common::Array<Common::String> descriptionPages;
	if (!description || !messagePages(description->text,descriptionPages) || descriptionPages.size()!=2 || _examineDescriptionPage) return false;
	examinationKey(Common::KEYCODE_PAGEDOWN);
	if (_examineDescriptionPage!=1 || !capture("r206-whistle-description-2.png",kWideHeight)) { _status="Original whistle description's second page is unreadable"; return false; }
	examinationKey(Common::KEYCODE_PAGEDOWN); if (_examineDescriptionPage!=1) return false;
	examinationKey(Common::KEYCODE_PAGEUP); if (_examineDescriptionPage) return false;
	examinationKey(Common::KEYCODE_ESCAPE); _inventoryOpen=false;
	if (!contactDoor(2,4)) return false; useDoor();
	if (_stage!=2 || _room!=4 || !contactDoor(2,6)) return false; useDoor();
	if (_stage!=2 || _room!=6 || _progress.inventory.count(96)!=1 || !_progress.campaign.get(3,124) || !_progress.campaign.get(3,510)) return false;
	cleanup(); debug("HD whistle: PASS: actual Sword-route library door, %u collision steps; original item-96 world/examination assets and relative placement (%u visible world pixels, absent after collection), cancel/wrong-facing/full/stale/presentation-failure conservation, original eight-page memo and bank-3 124/510, collected Files menu/Book return, modal pause, incoming pre/post disk saves and original door round trip; no Collar or encounter flags granted",steps,visible);
	return verifyStorageKey();
}
} // namespace HD
} // namespace Reevengi
