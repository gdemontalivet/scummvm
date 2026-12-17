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
bool ProbeEngine::verifyBook() {
	if (_stage!=1 || _room!=0x0b || !_graveyard.tomb.opened || _progress.campaign.get(3,106) || _progress.campaign.get(3,507)) {
		_status="Book replay requires the actually opened crypt and an uncollected book"; return false;
	}
	if (_graveyard.bookStand.mesh.triangles.size()!=1762) { _status="Original book stand mesh group is absent"; return false; }
	const Math::Vector3d landing=_playerPosition; const uint landingCut=_cameraIndex; const float landingYaw=_playerYaw;
	const auto walk=[&](const Math::Vector3d &target)->bool {
		for (uint i=0;i<2000;++i) {
			Math::Vector3d delta=target-_playerPosition; delta.y()=0; if (delta.length()<3) return true;
			const Math::Vector3d old=_playerPosition; _playerYaw=atan2f(delta.x(),delta.z()); _keys[0]=true;
			updatePlayer(16); _keys[0]=false;
			if ((_playerPosition-old).length()<0.001f) break;
		}
		_status=Common::String::format("Book approach blocked at %.2f %.2f %.2f",_playerPosition.x(),_playerPosition.y(),_playerPosition.z()); return false;
	};
	for (const Math::Vector3d &p:{Math::Vector3d(-657,0,-4100),Math::Vector3d(-300,0,-4100),Math::Vector3d(0,0,-4100),Math::Vector3d(320,0,-4035)}) if (!walk(p)) return false;
	_playerYaw=float(M_PI);
	const auto finish=[&](bool accept) { while (!_dialogPages.empty()) closeDialog(accept); };
	const auto capture=[&](const char *name,bool itemView)->uint32 {
		const uint previousCut=_cameraIndex;
		if (!itemView && !loadBackground(15)) return 0;
		Graphics::Surface screen; Common::Array<float> depth=_roomDepth;
		if (itemView) { screen.create(kWideWidth, kWideHeight,Graphics::PixelFormat::createFormatRGBA32()); screen.fillRect(screen.getRect(),0); drawItemExamination(screen); }
		else { screen.copyFrom(_background); drawPickups(screen,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),depth,ActorFlash()); }
		uint32 hash=0;
		for (int y=0;y<screen.h;++y) for (int x=0;x<screen.w;++x) hash=hash*33+READ_UINT32(screen.getBasePtr(x,y));
		if (ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			if (!out || !Image::writePNG(*out,screen)) hash=0;
		}
		screen.free();
		if (!itemView && previousCut!=_cameraIndex && !loadBackground(previousCut)) return 0;
		return hash;
	};
	if (currentInteraction()!=3) { _status="Original book examination region was not reached"; return false; }
	const uint walkingCut=_cameraIndex;
	const uint32 world=capture("r10b-book-world.png",false);
	if (!world) return false;
	_playerYaw=0; interact();
	if (_pendingWorldPickup>=0) { _status="Book accepted a wrong-facing approach"; return false; } finish(false); _playerYaw=float(M_PI);
	interact(); if (!_pendingPickup || _pendingWorldPickup<0 || _dialogPages.size()<2 || _cameraIndex!=15 || _bookPickupReturnCut!=int(walkingCut)) { _status="Book description/pickup close-up is missing"; return false; }
	finish(false); if (_progress.inventory.count(22) || _progress.campaign.get(3,106) || _cameraIndex!=walkingCut || _bookPickupReturnCut>=0) return false;
	const Inventory bag=_progress.inventory;
	while (_progress.inventory.add(69)) {}
	interact(); finish(true);
	if (_progress.inventory.count(22) || _progress.campaign.get(3,106)) { _status="Full bag lost or granted the Book of Curses"; return false; }
	_progress.inventory=bag;
	interact(); const Math::Vector3d contact=_playerPosition; _playerPosition.x()=-300; finish(true); _playerPosition=contact;
	if (_progress.inventory.count(22) || _progress.campaign.get(3,106)) { _status="Stale book confirmation ignored reach"; return false; }
	interact(); finish(true);
	if (_progress.inventory.count(22)!=1 || !_progress.campaign.get(3,106) || capture("r10b-book-collected.png",false)==world) { _status="Book pickup did not remove its original world model"; return false; }
	interact(); if (_pendingPickup || currentInteraction()!=5 || _dialogPages.empty()) { _status="Collected book did not reveal the original inscription"; return false; } finish(true);
	const char *before="openre-hd-book-before-verify", *after="openre-hd-book-after-verify";
	Common::SaveFileManager &manager=*_system->getSavefileManager();
	const auto cleanup=[&]() { for (const char *prefix:{before,after}) for (const char *suffix:{"-a.sav","-b.sav"}) { manager.clearError(); manager.removeSavefile(Common::String(prefix)+suffix); } };
	cleanup(); if (!saveProgress(before)) return false;
	uint slot=0; for (uint i=0;i<_progress.inventory.capacity;++i) if (_progress.inventory.slots[i].item==22) slot=i;
	const Inventory withBook=_progress.inventory; while (_progress.inventory.add(69)) {}
	_inventoryOpen=true; _inventorySelection=slot; openItemExamination();
	if (!_examineOpen || _examineModel.item!=22) { _status="Original book examination model/motion did not load"; return false; }
	examinationKey(Common::KEYCODE_RETURN);
	if (_pendingExamineItem || _progress.inventory.count(45)) { _status="Book key was removable from the front cover"; return false; }
	const uint32 front=capture("r10b-book-front.png",true);
	for (uint i=0;i<6;++i) examinationKey(Common::KEYCODE_RIGHT);
	const uint32 back=capture("r10b-book-back.png",true);
	if (!front || !back || front==back) { _status="Book front/back views did not change"; return false; }
	examinationKey(Common::KEYCODE_RETURN); if (_pendingExamineItem!=22) return false; finish(false);
	if (!_progress.inventory.count(22) || _progress.campaign.get(3,507)) { _status="Cancelled extraction consumed the book"; return false; }
	// A required presentation asset failing must leave the original slot/flags intact.
	Common::String text; if (!bookFileText(text)) return false;
	const Common::Array<GameMessage> files=_fileMessages;
	for (GameMessage &message:_fileMessages) if (message.id==2) message.text="<UNSUPPORTED>";
	examinationKey(Common::KEYCODE_RETURN); finish(true); _fileMessages=files;
	if (!_progress.inventory.count(22) || _progress.inventory.count(45) || _progress.campaign.get(3,507)) { _status="Failed book text load published the key transaction"; return false; }
	examinationKey(Common::KEYCODE_RETURN); finish(true);
	if (_bookRead!=2 || _examineModel.item!=22 || _progress.inventory.slots[slot].item!=45 || _progress.inventory.slots[slot].uses!=4 ||
	    _progress.inventory.count(22) || !_progress.campaign.get(3,507) || _progress.campaign.get(6,45)) { _status="Book extraction lost its same-slot four-use key/file state"; return false; }
	const Math::Vector3d paused=_playerPosition; _focusPaused=true; const bool changed=updateBookReading(100); _focusPaused=false;
	if (changed || _bookFrame || updatePlayer(100) || updateCameraPan(100) || (_playerPosition-paused).length()>0.001f) { _status="Book opening did not pause gameplay/focus"; return false; }
	const uint32 closed=capture("r10b-book-opening-start.png",true);
	for (uint i=0;i<10;++i) if (!updateBookReading(100)) return false;
	const uint32 opened=capture("r10b-book-opening-middle.png",true);
	if (!closed || !opened || closed==opened) { _status="Original 54-frame book motion produced no visible change"; return false; }
	for (uint i=0;i<10 && _bookRead==2;++i) if (!updateBookReading(100)) return false;
	if (_bookRead!=3 || _dialogPages.size()<4) { _status="Book opening did not show the original curse file"; return false; }
	finish(true); if (_bookRead || !_inventoryOpen || !openBookFile()) return false;
	for (uint i=0;i<20 && _bookRead==2;++i) updateBookReading(100); finish(true);
	// Remove verifier-only bag fillers while retaining the actually extracted key.
	const InventorySlot key=_progress.inventory.slots[slot]; _progress.inventory=withBook; _progress.inventory.slots[slot]=key;
	_inventoryOpen=false; _examineOpen=false;
	if (!saveProgress(after) || !loadProgress(before) || !_progress.inventory.count(22) || _progress.campaign.get(3,507) ||
	    !loadProgress(after) || !_progress.inventory.count(45) || !_progress.campaign.get(3,507) || _progress.inventory.count(22)) { _status="Book/key/file pre/post disk saves used stale state"; return false; }
	// Exercise an actual mansion Sword lock with this acquired key, without
	// a key grant. Door entry still goes through facingDoor/useDoor/unlockDoor.
	if (!loadRoom(1,6)) return false;
	const auto contactDoor=[&](uint d)->bool {
		const RoomDoor &door=_doors[d]; float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
		for (const Math::Vector2d &p:door.polygon) { left=MIN(left,p.getX()); right=MAX(right,p.getX()); top=MIN(top,p.getY()); bottom=MAX(bottom,p.getY()); }
		for (int band=0;band<30;++band) for (float x=left-55;x<=right+55;x+=15) for (float z=top-55;z<=bottom+55;z+=15) {
			float y; if (!floorHeight(_collisionMesh,x,z,band*50,40,40,y)) continue;
			Math::Vector3d p(x,y,z); moveInRoom(_collisionMesh,p,Math::Vector3d());
			for (uint h=0;h<8;++h) if (facingDoor(_doors,p,h*float(M_PI/4))==int(d)) { _playerPosition=p; _playerYaw=h*float(M_PI/4); return true; }
		}
		return false;
	};
	int lock=-1; for (uint d=0;d<_doors.size();++d) if ((_doors[d].key&0x7f)==3 && !_progress.campaign.get(4,_doors[d].page)) { lock=d; break; }
	if (lock<0 || !contactDoor(lock)) { _status="No reachable original mansion Sword lock was found"; return false; }
	const RoomDoor door=_doors[lock]; useDoor(); finish(true);
	if (!_progress.campaign.get(4,door.page) || _progress.inventory.slots[slot].uses!=3) { _status="Acquired Sword Key did not unlock its original mansion lock"; return false; }
	useDoor();
	if (_stage!=door.stage || _room!=door.room || !saveProgress(after) || !loadProgress(after) || _progress.inventory.slots[slot].uses!=3) {
		_status="Sword door traversal or remaining-use reload failed"; return false;
	}
	if (!verifyWhistle()) return false;
	const ProgressState derived=_progress;
	if (!loadRoom(1,0x0b,&landing,landingCut,landingYaw,&derived)) return false; _progress=derived;
	cleanup(); debug("HD book: PASS: collision approach, original world/examination models and 54-frame opening; wrong-facing/full/stale/cancel, inscription, same-slot Sword Key with four uses, original file 2/bank-3 507, readable/reopenable file, focus/movement pause, asset-failure conservation, disk reload and actual mansion Sword lock/door with three uses left");
	return true;
}
} // namespace HD
} // namespace Reevengi
