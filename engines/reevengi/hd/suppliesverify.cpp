/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "common/savefile.h"
#include "image/png.h"
#include "engines/util.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::verifySupplies() {
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();
	initGraphics(kSceneWidth, screenHeight(_wide),&format);
	const ProgressState saved=_progress; const CampaignRandom random=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex; const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw;
	const Common::String notice=_notice; const uint32 noticeUntil=_noticeUntil;
	const auto fail=[&](const char *message) { warning("HD supplies: %s (%s)",message,_status.c_str()); _status=message; return false; };
	const auto capture=[&](const char *name) -> bool {
		if (!ConfMan.hasKey("hd_transition_capture")) return true;
		draw(); Graphics::Surface screen; screen.copyFrom(*_system->lockScreen()); _system->unlockScreen();
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
		const bool ok=out && Image::writePNG(*out,screen); screen.free(); return ok;
	};
	// Discover a collision-safe diagnostic input route, then execute every
	// segment through the real player controller. No campaign teleport or
	// changed pickup reach is used to work around room furniture.
	const auto approach=[&](uint pickup) -> bool {
		if (pickup>=_pickups.size()) return false;
		const RoomPickup &item=_pickups[pickup]; const RoomEvent &area=_events[item.event];
		const float grid=20;
		const int x0=int(floorf((_collisionMesh.minimum.x()-_playerPosition.x())/grid));
		const int z0=int(floorf((_collisionMesh.minimum.z()-_playerPosition.z())/grid));
		const int width=int(ceilf((_collisionMesh.maximum.x()-_playerPosition.x())/grid))-x0+1;
		const int height=int(ceilf((_collisionMesh.maximum.z()-_playerPosition.z())/grid))-z0+1;
		if (width<=0 || height<=0 || uint64(width)*height>65536) return false;
		const Math::Vector3d origin=_playerPosition;
		struct Cell { int parent=-2; Math::Vector3d feet; };
		Common::Array<Cell> cells; cells.resize(width*height);
		Common::Array<uint> queue; const uint start=(-z0)*width-x0; cells[start].parent=-1; cells[start].feet=origin; queue.push_back(start);
		int goal=-1;
		static const int dx[]={1,-1,0,0,1,1,-1,-1},dz[]={0,0,1,-1,1,-1,1,-1};
		for (uint at=0;at<queue.size();++at) {
			const uint id=queue[at]; const Math::Vector3d feet=cells[id].feet;
			const float facing=atan2f(item.position.x()-feet.x(),item.position.z()-feet.z());
			bool interior=true;
			for (const Math::Vector3d &offset:{Math::Vector3d(5,0,0),Math::Vector3d(-5,0,0),Math::Vector3d(0,0,5),Math::Vector3d(0,0,-5)})
				interior &= canReachEvent(area,feet+offset,facing,34);
			if (interior) { goal=id; break; }
			for (uint d=0;d<8;++d) {
				const int x=int(id%width)+dx[d],z=int(id/width)+dz[d];
				if (x<0 || x>=width || z<0 || z>=height) continue;
				const uint next=z*width+x; if (cells[next].parent!=-2) continue;
				const Math::Vector3d delta(dx[d]*grid,0,dz[d]*grid); Math::Vector3d candidate=feet;
				if (!moveInRoom(_collisionMesh,candidate,delta) || fabsf(candidate.x()-feet.x()-delta.x())>0.5f || fabsf(candidate.z()-feet.z()-delta.z())>0.5f) continue;
				cells[next].parent=id; cells[next].feet=candidate; queue.push_back(next);
			}
		}
		if (goal<0) { debug("HD supplies approach: event%u has no collision-safe path (%u explored cells)",item.event,queue.size()); return false; }
		Common::Array<uint> path;
		for (int id=goal;cells[id].parent>=0;id=cells[id].parent) path.push_back(id);
		uint steps=0;
		for (int p=int(path.size())-1;p>=0;--p) {
			const Math::Vector3d target=cells[path[p]].feet;
			uint count=0;
			while ((target-_playerPosition).length()>4 && count++<30) {
				const Math::Vector3d delta=target-_playerPosition; _playerYaw=atan2f(delta.x(),delta.z());
				_keys[0]=true; updatePlayer(33); _keys[0]=false; ++steps;
			}
			if ((target-_playerPosition).length()>4) { debug("HD supplies approach: event%u controller could not follow collision route at %.2f %.2f",item.event,_playerPosition.x(),_playerPosition.z()); return false; }
		}
		_playerYaw=atan2f(item.position.x()-_playerPosition.x(),item.position.z()-_playerPosition.z());
		debug("HD supplies approach: event%u, %u collision cells/%u real movement updates, interaction%d",item.event,path.size(),steps,currentInteraction());
		return currentInteraction()==int(item.event);
	};
	const auto take=[&](uint index,bool accept) -> bool {
		if (!approach(index)) return false;
		interact(); if (!_pendingPickup || _pendingWorldPickup!=int(index)) { debug("HD supplies take: index%u current%d pending%d world%d gunphase%d",index,currentInteraction(),_pendingPickup,_pendingWorldPickup,_handgun.phase); return false; }
		closeDialog(accept); return true;
	};
	_progress.startChris(); const Math::Vector3d mirror(-298.11f,0,-803.22f);
	if (!loadRoom(2,0x14,&mirror,0,0) || _pickups.size()!=4 || _progress.inventory.count(17) || _progress.inventory.count(34)) return fail("Original supplies were granted without collection");
	// A real supported hand hit supplies wounded state; native reactions
	// complete before opening the inventory, exactly as in live play.
	if (!applyZombieHandHit(_progress,_playerDamage,0,_campaignRandom)) return fail("Cannot prepare original player damage");
	for (uint step=0;step<100 && _playerDamage.reaction>=0;++step) updatePlayer(100);
	if (_progress.health!=1200 || _playerDamage.reaction>=0) return fail("Player hit did not recover to wounded exploration");
	if (!take(2,false) || _progress.inventory.count(34) || !pickupAvailable(_pickups[2],_progress)) return fail("Cancelling a herb pickup consumed it");
	if (!take(2,true) || !take(3,true) || _progress.inventory.count(34)!=2 || !_progress.campaign.get(3,84) || !_progress.campaign.get(3,115)) return fail("Walking to the original green herbs did not collect both once");
	_inventoryOpen=true; _inventorySelection=1;
	if (!capture("supplies-wounded-herbs.png")) return false;
	_combineSource=-1; combineInventoryItems(); _inventorySelection=2; combineInventoryItems();
	if (_progress.inventory.count(34) || _progress.inventory.slots[2].item!=37) return fail("Two acquired green herbs did not combine through the inventory UI");
	const auto before=_campaignRandom; auto expected=before; expected.next(); useInventoryItem();
	if (_progress.health!=1400 || _progress.inventory.count(37) || memcmp(&expected,&_campaignRandom,sizeof(expected)) || !capture("supplies-healed.png")) return fail("Combined acquired herbs did not restore player health and consume one source RNG word");
	_inventoryOpen=false;
	// Weapon ownership is isolated setup; acquisition is independently
	// covered by the opening replay. All reserve rounds below are collected.
	if (!_progress.inventory.addHandgun(4) || !_progress.equipWeapon(3)) return fail("Cannot prepare isolated loaded weapon");
	const Inventory inventory=_progress.inventory;
	for (uint slot=0;slot<_progress.inventory.capacity;++slot) if (!_progress.inventory.slots[slot].item) _progress.inventory.add(44);
	if (!take(1,true) || _progress.inventory.count(17) || !pickupAvailable(_pickups[1],_progress)) return fail("Full inventory incorrectly consumed an ammunition pickup");
	// Keep every slot occupied while testing the original ammo-stack cap.
	uint capped=0; while (capped<_progress.inventory.capacity && _progress.inventory.slots[capped].item!=44) ++capped;
	if (capped==_progress.inventory.capacity) return fail("Cannot prepare a full reserve-stack fixture");
	_progress.inventory.slots[capped]=InventorySlot(); _progress.inventory.slots[capped].item=17; _progress.inventory.slots[capped].quantity=255;
	if (!take(1,true) || _progress.inventory.count(17)!=255 || !pickupAvailable(_pickups[1],_progress)) return fail("A full 255-round reserve stack consumed the world pickup");
	_progress.inventory=inventory;
	if (!take(1,true) || _progress.inventory.count(17)!=15 || !_progress.campaign.get(3,99) || pickupAvailable(_pickups[1],_progress)) return fail("Original corridor ammunition did not yield exactly 15 reserve rounds once");
	_knifeInput.ready=true;
	for (uint i=0;i<8;++i) updatePlayer(100);
	_handgunReload=true; updatePlayer(100); _handgunReload=false;
	if (_progress.handgunRounds()!=15 || _progress.inventory.count(17)!=4) return fail("Ready reload did not transfer collected ammunition into the handgun");
	_knifeInput=KnifeInput(); for (uint i=0;i<50;++i) updatePlayer(100);
	const Math::Vector3d storage(40.21f,0,-192.41f);
	if (!loadRoom(1,0x18,&storage,0,0))return fail("Original storage room could not load");
	uint storageAmmo=~0U;for(uint i=0;i<_pickups.size();++i)if(_pickups[i].item==17 && _pickups[i].event==9 && _pickups[i].collectedBit==71 && _pickups[i].quantity==15)storageAmmo=i;
	// The restored Fuel Canteen is an additional original pickup; it must
	// coexist with the Old Key and the difficulty-qualified ammunition.
	if(_pickups.size()!=3 || storageAmmo==~0U)return fail("Original storage ammunition profile is absent");
	for (uint slot=0;slot<_progress.inventory.capacity;++slot) if (!_progress.inventory.slots[slot].item) _progress.inventory.add(44);
	if (!take(storageAmmo,true) || _progress.inventory.count(17)!=19 || !_progress.campaign.get(3,71)) return fail("Storage ammunition could not join a reserve stack in a full bag");
	if (!capture("supplies-ammunition.png")) return false;
	const char *prefix="hd-supplies-verification";
	if (!saveProgress(prefix) || !loadProgress(prefix) || _progress.health!=1400 || _progress.handgunRounds()!=15 || _progress.inventory.count(17)!=19 || !_progress.campaign.get(3,71) || storageAmmo>=_pickups.size() || pickupAvailable(_pickups[storageAmmo],_progress)) return fail("Recovery, loaded/reserve ammunition or collected supplies failed disk persistence");
	for (uint i=0;i<2;++i) _system->getSavefileManager()->removeSavefile(Common::String(prefix)+(i ? "-b.sav" : "-a.sav"));
	_progress=saved;
	if (!loadRoom(stage,room,&position,cut,yaw,&saved)) return false;
	_campaignRandom=random; _notice=notice; _noticeUntil=noticeUntil;
	debug("HD supplies: PASS: actual collision approaches, original two herbs and two 15-round magazines, cancel/full bag/255-round cap/stack collection, original UI combine/use healing, source RNG, real ready reload, original flags and health/ammunition disk persistence; source scene restored");
	return true;
}
} // namespace HD
} // namespace Reevengi
