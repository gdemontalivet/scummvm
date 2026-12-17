/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"

namespace Reevengi { namespace HD {
bool ProbeEngine::verifySupplyDifficulty() {
	const ProgressState original=_progress;const CampaignRandom random=_campaignRandom;
	const uint oldStage=_stage,oldRoom=_room,oldCut=_cameraIndex;const Math::Vector3d oldFeet=_playerPosition;const float oldYaw=_playerYaw;
	const auto fail=[&](const char *message)->bool {warning("HD difficulty detail: %s",_status.c_str());_status=message;return false;};
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
	const auto enter=[&](uint stage,uint room)->bool {
		const Common::String name=Common::String::format("r%u%02x",stage,room);Common::File file;ArcIndex archive;SceneMesh collision;
		if(!file.open(Common::FSNode(ConfMan.getPath("path").join(Common::String::format("nativePC/arc/room/st%02u/%s.arc",stage,name.c_str())))) || !archive.load(file,_status))return false;
		for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==Common::String::format("room\\sbc\\st%02u\\%s\\%s",stage,name.c_str(),name.c_str())){
			Common::Array<byte> data;if(!archive.readEntry(file,i,data,_status) || !decodeCollisionMesh(data,collision,_status))return false;break;}
		for(const auto &face:collision.triangles){const Math::Vector3d center=(collision.vertices[face.vertex[0]]+collision.vertices[face.vertex[1]]+collision.vertices[face.vertex[2]])/3;float floor;
			if(floorHeight(collision,center.x(),center.z(),center.y(),40,40,floor)){const Math::Vector3d feet(center.x(),floor,center.z());return loadRoom(stage,room,&feet);}}
		return false;
	};
	const auto reach=[&](const RoomPickup &pickup)->bool {
		const RoomEvent &area=_events[pickup.event];float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;
		for(const auto &point:area.polygon){left=MIN(left,point.getX());right=MAX(right,point.getX());top=MIN(top,point.getY());bottom=MAX(bottom,point.getY());}
		for(float x=left-60;x<=right+60;x+=10)for(float z=top-60;z<=bottom+60;z+=10){float ground;
			if(!floorHeight(_collisionMesh,x,z,area.floor*50,50,50,ground))continue;
			Math::Vector3d feet(x,ground,z);moveInRoom(_collisionMesh,feet,Math::Vector3d());
			_playerPosition=feet;_playerYaw=atan2f(pickup.position.x()-feet.x(),pickup.position.z()-feet.z());
			if(currentInteraction()==int(pickup.event))return true;
		}return false;
	};
	const auto finish=[&](bool accept){for(uint i=0;i<32 && !_dialogPages.empty();++i)closeDialog(accept);};
	const char *prefix="openre-hd-difficulty-verify";
	const auto cleanup=[&](){for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);};cleanup();
	uint profiles=0;
	for(uint difficulty=0;difficulty<4;++difficulty){
		_progress.startChris(difficulty);
		if(!enter(2,20) || _pickups.size()!=(difficulty==0 || difficulty==3 ? 4U : 3U))return fail("Mirror-corridor supply difficulty differs");
		uint herbs=0;for(const auto &pickup:_pickups)herbs+=pickup.item==34;
		if(herbs!=(difficulty==0 || difficulty==3 ? 2U : 1U))return fail("Green herb count did not vary with source difficulty");
		// Explicit supported-floor fixture, then real inspect/cancel/full/take
		// callbacks. This checks collection, not a new campaign route claim.
		uint herb=0;while(herb<_pickups.size() && _pickups[herb].item!=34)++herb;if(herb==_pickups.size())return fail("Original permanent herb is absent");
		const RoomPickup pickup=_pickups[herb];if(!reach(pickup))return fail("Herb has no collision-supported interaction point");
		interact();if(!_pendingPickup || _pendingWorldPickup!=int(herb))return fail("Herb could not be inspected");finish(false);
		if(_progress.inventory.count(34) || !pickupAvailable(pickup,_progress))return fail("Cancelled herb was collected");
		const Inventory bag=_progress.inventory;for(uint i=0;i<_progress.inventory.capacity;++i){_progress.inventory.slots[i]=InventorySlot();_progress.inventory.slots[i].item=35;_progress.inventory.slots[i].quantity=1;}
		interact();finish(true);if(!pickupAvailable(pickup,_progress))return fail("Full inventory consumed a herb");_progress.inventory=bag;
		interact();finish(true);if(_progress.inventory.count(34)!=1 || pickupAvailable(pickup,_progress))return fail("Confirmed herb did not preserve its collection identity");
		if(!saveProgress(prefix) || !loadProgress(prefix) || _progress.supplyDifficulty!=difficulty || _progress.inventory.count(34)!=1 || !_progress.campaign.get(3,pickup.collectedBit))return fail("Disk load lost difficulty or respawned an earned herb");
		++profiles;
		_progress.startChris(difficulty);if(!enter(1,24) || _pickups.size()!=(difficulty==0 || difficulty==3 ? 3U : 2U) || _pickups[0].item!=44)return fail("Storage ammo did not vary independently of the Old Key");++profiles;
		_progress.startChris(difficulty);if(!enter(1,18) || _pickups.size()!=(difficulty==2 ? 1U : 3U))return fail("Stair-hall original supplies or Hard omissions differ");
		if(_pickups.back().item!=34 || _pickups.back().collectedBit!=351)return fail("Hard omitted the permanent stair-hall herb");++profiles;
		_progress.startChris(difficulty);_progress.campaign.set(1,32);_progress.campaign.set(1,33);_progress.campaign.set(1,39);_progress.campaign.set(2,134);
		if(!enter(2,15) || _pickups.size()!=(difficulty==2 ? 2U : 3U))return fail("Dark-room conditional supplies differ");
		for(const auto &p:_pickups)if(p.collectedBit==98 && (p.item!=(difficulty==1 ? 17U : 18U) || p.quantity!=(difficulty==1 ? 15U : 6U) || !pickupAvailable(p,_progress)))return fail("Dark-room ammunition substitution or original light gate differs");++profiles;
		// A new-game selection must affect the actual next room load. Editing
		// the pending setting and cancelling must not change the live save.
		if(!openGameMenu())return false;_gameMenuSelection=1;gameMenuKey(Common::KEYCODE_RETURN);const uint live=_progress.supplyDifficulty;
		gameMenuKey(Common::KEYCODE_RIGHT);gameMenuKey(Common::KEYCODE_ESCAPE);if(_progress.supplyDifficulty!=live)return fail("Cancelled difficulty selection changed the current run");
		gameMenuKey(Common::KEYCODE_RETURN);
		const uint startingDifficulty=difficulty==kSupplyHard ? uint(kSupplyNormal) : difficulty;
		for(uint i=0;i<3;++i){if(_gameMenuDifficulty==kSupplyHard)return fail("Fresh New Game exposes cleared-game Hard mode");gameMenuKey(Common::KEYCODE_RIGHT);}
		for(uint i=0;i<3 && _gameMenuDifficulty!=startingDifficulty;++i)gameMenuKey(Common::KEYCODE_RIGHT);
		if(_gameMenuDifficulty!=startingDifficulty)return fail("New Game cannot reach one of the three starting difficulties");
		if(difficulty==2 && ConfMan.hasKey("hd_transition_capture")){
			draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("new-game-item-difficulty.png")).createWriteStream());const bool ok=out && Image::writePNG(*out,image);image.free();if(!ok)return fail("Cannot capture difficulty menu");}
		gameMenuKey(Common::KEYCODE_y);if(_gameMenuOpen || _progress.supplyDifficulty!=startingDifficulty || _stage!=1 || _room!=6 || _progress.inventory.count(34))return fail("Confirmed New Game did not start the selected fresh supply layout");
	}
	cleanup();_progress=original;if(!loadRoom(oldStage,oldRoom,&oldFeet,oldCut,oldYaw,&original))return false;_campaignRandom=random;
	debug("HD supply difficulty: PASS: %u installed room/mode profiles, original extra herb/ammunition and substitution/omission rules, permanent progression item retained, live cancel/full/take, all four native disk modes/no respawn, three starting choices/no premature Hard, new-game selection/cancel/reset; combat difficulty remains separate",profiles);
	return true;
}
} }
