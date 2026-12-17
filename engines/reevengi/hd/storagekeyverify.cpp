/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/dog.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::verifyStorageKey() {
	if (_stage!=2 || _room!=6 || !_progress.inventory.count(96) || !_progress.campaign.get(1,111) ||
	    _progress.inventory.count(44) || _progress.campaign.get(3,70) || _progress.campaign.get(4,13)) {
		_status="Storage-room replay requires the acquired whistle, original startup gate and uncollected Old Key"; return false;
	}
	const auto finish=[&](bool accept) { for (uint i=0;i<64 && !_dialogPages.empty();++i) closeDialog(accept); };
	const auto contactDoor=[&](uint stage,uint room)->bool {
		for (uint d=0;d<_doors.size();++d) {
			const RoomDoor &door=_doors[d]; if (door.stage!=stage || door.room!=room) continue;
			float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
			for (const Math::Vector2d &p:door.polygon) { left=MIN(left,p.getX()); right=MAX(right,p.getX()); top=MIN(top,p.getY()); bottom=MAX(bottom,p.getY()); }
			for (int band=0;band<30;++band) for (float x=left-50;x<=right+50;x+=10) for (float z=top-50;z<=bottom+50;z+=10) {
				float y; if (!floorHeight(_collisionMesh,x,z,band*50,40,40,y)) continue;
				Math::Vector3d p(x,y,z); moveInRoom(_collisionMesh,p,Math::Vector3d());
				for (uint h=0;h<8;++h) if (facingDoor(_doors,p,h*float(M_PI/4))==int(d)) { _playerPosition=p; _playerYaw=h*float(M_PI/4); return true; }
			}
		}
		_status=Common::String::format("No collision-valid door contact for r%u%02x",stage,room); return false;
	};
	if (!contactDoor(2,7)) return false; useDoor();
	if (_stage!=2 || _room!=7 || !contactDoor(1,0x18)) return false; useDoor();
	if (_stage!=1 || _room!=0x18 || _pickups.size()!=3 || _pickups[0].item!=44 || _pickups[1].item!=17) { _status="Original library/stairwell/storage-room route failed"; return false; }
	const RoomPickup pickup=_pickups[0];
	if (fabsf(pickup.position.x()+120.7846f)>0.01f || fabsf(pickup.position.y()-96.1f)>0.01f ||
	    fabsf(pickup.position.z()+176.081f)>0.01f) { _status="Storage-room key differs from its original relative placement"; return false; }
	const auto captureWorld=[&](const char *name,uint &pixels)->bool {
		Graphics::Surface image; image.copyFrom(_background); Common::Array<float> depth=_roomDepth;
		const Common::Array<RoomPickup> roomPickups=_pickups; _pickups.resize(1); // Isolate the key, not other remaining supplies.
		drawPickups(image,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),depth,ActorFlash()); _pickups=roomPickups; pixels=0;
		for (int y = 0; y < int(kSceneHeight); ++y) for (int x = 0; x < int(kSceneWidth); ++x) if (READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y))) ++pixels;
		bool ok=true;
		if (name && ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			ok=out && Image::writePNG(*out,image);
		}
		image.free(); return ok;
	};
	const uint arrivalCut=_cameraIndex; uint itemCut=arrivalCut, visible=0;
	for (const CameraRegion &region:_cameraRegions) {
		if (!region.enabled) continue;
		uint pixels; if (!loadBackground(region.cut) || !captureWorld(nullptr,pixels)) return false;
		if (pixels>visible) { visible=pixels; itemCut=region.cut; }
	}
	uint pixels=0;
	if (!loadBackground(itemCut) || !captureWorld("r118-old-key-world.png",pixels) || !loadBackground(arrivalCut)) return false;
	if (!visible) { _status="Original storage-room key has no visible world model"; return false; }
	uint steps=0;
	for (const Math::Vector3d &point:{Math::Vector3d(40,0,-90),Math::Vector3d(-140,0,-90),Math::Vector3d(-140,0,-120)}) {
		for (uint i=0;i<1000;++i) {
			Math::Vector3d delta=point-_playerPosition; delta.y()=0; if (delta.length()<2) break;
			const Math::Vector3d previous=_playerPosition; _playerYaw=atan2f(delta.x(),delta.z()); _keys[0]=true;
			updatePlayer(16); _keys[0]=false; ++steps;
			if ((_playerPosition-previous).length()<0.001f) break;
		}
	}
	_playerYaw=float(M_PI);
	if (currentInteraction()!=3) { _status=Common::String::format("Storage-room key collision approach failed at %.2f %.2f %.2f",_playerPosition.x(),_playerPosition.y(),_playerPosition.z()); return false; }
	const Math::Vector3d contact=_playerPosition;
	_playerYaw=0; interact();
	if (_pendingWorldPickup>=0) { _status="Storage-room key accepted a wrong-facing approach"; return false; } finish(false); _playerYaw=float(M_PI);
	interact(); if (!_pendingPickup) return false; finish(false);
	if (_progress.inventory.count(44) || _progress.campaign.get(3,70)) return false;
	const Inventory bag=_progress.inventory; while (_progress.inventory.add(69)) {}
	interact(); finish(true);
	if (_progress.inventory.count(44) || _progress.campaign.get(3,70)) { _status="Full bag lost the storage-room key"; return false; } _progress.inventory=bag;
	interact(); _playerPosition.x()=40; finish(true); _playerPosition=contact;
	if (_progress.inventory.count(44) || _progress.campaign.get(3,70)) { _status="Stale confirmation collected a remote storage-room key"; return false; }
	const char *before="openre-hd-storage-room-before-verify", *after="openre-hd-storage-room-after-verify";
	Common::SaveFileManager &manager=*_system->getSavefileManager();
	const auto cleanup=[&]() { for (const char *prefix:{before,after}) for (const char *suffix:{"-a.sav","-b.sav"}) { manager.clearError(); manager.removeSavefile(Common::String(prefix)+suffix); } };
	cleanup(); if (!saveProgress(before)) return false;
	const CampaignFlags priorFlags=_progress.campaign;
	interact(); finish(true); CampaignFlags expected=priorFlags; expected.set(3,70);
	if (_progress.inventory.count(44)!=1 || memcmp(expected.words,_progress.campaign.words,sizeof(expected.words))) { _status="Storage-room key pickup changed unrelated story state"; return false; }
	const uint walkingCut=_cameraIndex;
	if (!loadBackground(itemCut) || !captureWorld("r118-old-key-collected.png",pixels) || pixels || !loadBackground(walkingCut) || !saveProgress(after)) return false;
	if (!loadProgress(before) || _progress.inventory.count(44) || currentInteraction()!=3 ||
	    !loadProgress(after) || _progress.inventory.count(44)!=1 || !_progress.campaign.get(3,70) || currentInteraction()==3) { _status="Incoming storage-room pre/post saves lost key ownership"; return false; }
	// Use the actually acquired one-use Old Key at the original western
	// balcony lock; no inventory grant or direct bank-4 unlock is made here.
	if (!contactDoor(2,7)) return false; useDoor();
	if (_stage!=2 || _room!=7 || !contactDoor(2,4)) return false; useDoor(); finish(true); useDoor();
	if (_stage!=2 || _room!=4 || !contactDoor(1,6)) return false; useDoor();
	if (_stage!=1 || _room!=6 || !contactDoor(2,2)) return false; useDoor();
	if (_stage!=2 || _room!=2 || !contactDoor(1,1)) return false; useDoor(); finish(true); useDoor();
	bool remainingSwordUses=false;
	for (uint i=0;i<_progress.inventory.capacity;++i) if (_progress.inventory.slots[i].item==45 && _progress.inventory.slots[i].uses==2) remainingSwordUses=true;
	if (!remainingSwordUses || !_progress.campaign.get(4,28)) { _status="The actual Sword Key did not unlock the upper corridor with two uses left"; return false; }
	if (_stage!=1 || _room!=1 || !contactDoor(2,3)) return false;
	useDoor(); if (_pendingDoor<0 || _dialogPages.empty()) { _status="Acquired Old Key did not offer the original balcony unlock choice"; return false; }
	finish(false);
	if (_progress.inventory.count(44)!=1 || _progress.campaign.get(4,13)) { _status="Cancelled balcony lock consumed the Old Key"; return false; }
	useDoor(); finish(true);
	if (_progress.inventory.count(44) || !_progress.campaign.get(4,13) || !_progress.campaign.get(3,70)) { _status="Balcony unlock did not consume exactly the acquired Old Key"; return false; }
	useDoor();
	if (_stage!=2 || _room!=3 || !_progress.campaign.get(1,111) || _progress.campaign.get(1,337) || _progress.campaign.get(3,215) ||
	    !saveProgress(after) || !loadProgress(after) || _progress.inventory.count(44) || !_progress.campaign.get(4,13)) { _status="Actual western balcony entry/save changed the unreached dog encounter"; return false; }
	if (_enemySpawns.patterns.size()<=17) return false;
	for (uint pattern:{8U,9U,16U,17U}) {
		const EnemyPattern &entry=_enemySpawns.patterns[pattern]; DogPresentation dog;
		if (entry.count!=1 || entry.first>=_enemySpawns.spawns.size()) return false;
		const EnemySpawn &spawn=_enemySpawns.spawns[entry.first];
		if (spawn.index>=4 || !dogPresentation(entry.resources[spawn.index],spawn,dog) || dog.initialMotion!=3 || dog.initialController!=5 ||
		    fabsf(dog.playbackSpeed-1.05f)>0.00001f) { _status="Original balcony EMS special-dog profile differs from its recovered initialization"; return false; }
	}
	if (!verifyBalconyEncounter()) return false;
	cleanup(); debug("HD storage-room key: PASS: original library/stairwell/storage-room doors, %u collision steps, original relative world model (%u visible pixels, absent after pickup), wrong-facing/cancel/full/stale conservation, bank-3 70 and incoming pre/post saves; actual Sword Key unlocks upper corridor with two uses left; actual Old Key consumes once at r101 balcony lock, cancellation preserves it, bank-4 13 survives balcony entry/reload; new-game whistle gate retained, pre-encounter state restored after actual whistle/dog/Collar replay",steps,visible);
	return true;
}
} // namespace HD
} // namespace Reevengi
