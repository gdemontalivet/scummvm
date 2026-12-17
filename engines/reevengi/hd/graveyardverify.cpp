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
bool ProbeEngine::verifyGraveyard() {
	if (!_progress.inventory.count(28) || !_progress.campaign.get(3,105)) { _status="Graveyard replay requires the actually acquired/extracted Arrowhead"; return false; }
	const ProgressState original=_progress; const uint originalStage=_stage, originalRoom=_room, originalCut=_cameraIndex;
	const Math::Vector3d originalPosition=_playerPosition; const float originalYaw=_playerYaw; const CampaignRandom originalRandom=_campaignRandom;
	const auto enter=[&](uint destinationStage,uint destinationRoom)->bool {
		for (uint d=0;d<_doors.size();++d) {
			const RoomDoor door=_doors[d];
			if (!door.enabled || door.stage!=destinationStage || door.room!=destinationRoom || _itemRules.door(door.key,door.page,_progress).action!=kDoorOpen) continue;
			float left=100000,right=-100000,top=100000,bottom=-100000;
			for (const Math::Vector2d &p:door.polygon) { left=MIN(left,p.getX()); right=MAX(right,p.getX()); top=MIN(top,p.getY()); bottom=MAX(bottom,p.getY()); }
			const int first=door.height ? door.floor : int(floorf(_collisionMesh.minimum.y()/50));
			const int end=door.height ? door.floor+door.height : int(ceilf(_collisionMesh.maximum.y()/50))+1;
			for (int band=first;band<end;++band) for (float x=left-55;x<=right+55;x+=10) for (float z=top-55;z<=bottom+55;z+=10) {
				float y; if (!floorHeight(_collisionMesh,x,z,band*50+2,40,40,y)) continue;
				Math::Vector3d contact(x,y,z); moveInRoom(_collisionMesh,contact,Math::Vector3d());
				for (uint heading=0;heading<8;++heading) {
					_playerYaw=heading*float(M_PI/4);
					if (facingDoor(_doors,contact,_playerYaw)!=int(d)) continue;
					_playerPosition=contact; useDoor(); return _stage==destinationStage && _room==destinationRoom;
				}
			}
		}
		return false;
	};
	if (!loadRoom(1,6) || !enter(1,0x0b) || !_graveyard.loaded || _graveyard.tomb.opened || _roomRoutes.points.size()!=13) {
		_status="Original hall-to-graveyard connection did not load the closed tomb: "+_status+"; "+_notice; return false;
	}
	const uint arrivalCut=_cameraIndex;
	for (uint view=9;view<=12;++view) {
		if (!loadBackground(view) || _cutScreen.layers || _graveyard.crypt.mesh.triangles.empty() || _graveyard.stairs.mesh.triangles.size()!=1327) return false;
		uint pixels=0, depth=0; const uint32 black=_background.format.RGBToColor(0,0,0);
		for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x) {
			if (READ_UINT32(_background.getBasePtr(x,y))!=black) ++pixels;
			if (_roomDepth[y * kSceneWidth + x]<1) ++depth;
		}
		// Dark authored illumination can produce black pixels on valid walls;
		// geometry coverage is established independently by generated depth.
		if (pixels<1000 || depth<400000) { _status="Realtime crypt cut lacks original stairwell/architecture or generated depth"; return false; }
		if (ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("r10b-crypt-architecture-%u.png",view))).createWriteStream());
			if (!out || !Image::writePNG(*out,_background)) return false;
		}
		debug("HD graveyard architecture: cut %u, %u visible pixels, %u generated depth samples",view,pixels,depth);
	}
	if (!loadBackground(arrivalCut)) return false;
	const auto walk=[&](const Math::Vector3d &target)->bool {
		for (uint i=0;i<1800;++i) {
			Math::Vector3d delta(target.x()-_playerPosition.x(),0,target.z()-_playerPosition.z());
			const float distance=delta.length(); if (distance<3) return true;
			delta*=MIN(3.0f,distance)/distance;
			if (!moveInRoom(_collisionMesh,_playerPosition,delta)) break;
		}
		_status=Common::String::format("Graveyard approach stopped at %.2f %.2f %.2f toward %.2f %.2f",_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),target.x(),target.z()); return false;
	};
	// The original waypoint links follow the stairs around the raised entry.
	for (uint p:{2U,3U,1U,0U,7U,8U}) if (!walk(_roomRoutes.points[p].position)) return false;
	if (!walk(Math::Vector3d(-657,1000,-2455))) return false;
	_playerYaw=float(M_PI);
	if (currentGraveyardExamination()<0) { _status="Tomb could not be examined from its collision-safe approach"; return false; }
	interact(); if (_dialogPages.empty()) { _status="Original tomb indentation message was absent"; return false; }
	while (!_dialogPages.empty()) closeDialog(true);
	const auto capture=[&](const char *name,uint cut)->int {
		if (!loadBackground(cut)) return -1;
		Graphics::Surface screen; screen.copyFrom(_background); Common::Array<float> depth=_roomDepth;
		drawGraveyard(screen,RoomProjection(_cameras[cut], kSceneWidth, kSceneHeight),depth,ActorFlash());
		uint pixels=0; for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x) if (memcmp(screen.getBasePtr(x,y),_background.getBasePtr(x,y),4)) ++pixels;
		if (ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			if (!out || !Image::writePNG(*out,screen)) { screen.free(); return -1; }
		}
		screen.free(); return pixels;
	};
	const int closedPixels=capture("r10b-tomb-closed.png",8);
	if (closedPixels<=0) { _status="Original closed tomb model is invisible"; return false; }
	Math::Vector3d blocked=_playerPosition;
	for (uint i=0;i<100;++i) moveInRoom(_collisionMesh,blocked,Math::Vector3d(0,0,-3));
	if (blocked.z()<-2511 || blocked.y()<999) { _status="Closed tomb allowed premature staircase descent"; return false; }
	for (uint i=0;i<_progress.inventory.capacity;++i) if (_progress.inventory.slots[i].item==28) _inventorySelection=i;
	_inventoryOpen=true; _playerYaw=0; useInventoryItem();
	if (!_inventoryOpen || _pendingUseItem || !_dialogPages.empty()) { _status="Arrowhead was accepted while facing away"; return false; }
	_playerYaw=float(M_PI); useInventoryItem();
	if (_pendingUseItem!=28 || _dialogPages.empty()) { _status="Original Arrowhead region did not open confirmation"; return false; }
	closeDialog(false);
	if (_progress.campaign.get(1,0x31) || !_progress.inventory.count(28) || graveyardOpening()) { _status="Cancelled placement changed the tomb"; return false; }
	const char *before="openre-hd-tomb-before-verify", *after="openre-hd-tomb-after-verify";
	Common::SaveFileManager &manager=*_system->getSavefileManager();
	const auto cleanup=[&]() { for (const char *prefix:{before,after}) for (const char *suffix:{"-a.sav","-b.sav"}) { manager.clearError(); manager.removeSavefile(Common::String(prefix)+suffix); } };
	cleanup();
	if (!saveProgress(before)) return false;
	_inventoryOpen=true; useInventoryItem(); closeDialog(true);
	if (!graveyardOpening() || _cameraIndex!=14) { _status="Confirmed Arrowhead did not start original camera 14"; return false; }
	const Math::Vector3d standing=_playerPosition; const TombOpening paused=_graveyard.tomb;
	_keys[0]=true; const bool moved=updatePlayer(100); const bool pan=updateCameraPan(100); _keys[0]=false;
	_focusPaused=true; const bool focus=updateGraveyard(100); _focusPaused=false;
	ProgressState illegal;
	if (moved || pan || focus || (_playerPosition-standing).length()>0.001f || _graveyard.tomb.wait!=paused.wait ||
	    writeProgress(_progress,"openre-hd-tomb-illegal-verify",illegal)) { _status="Tomb sequence failed movement/focus/save gates"; return false; }
	for (uint i=0;i<10;++i) if (!updateGraveyard(100)) return false;
	if (_graveyard.tomb.phase!=2 || capture("r10b-arrowhead-inserted.png",14)<=0) { _status="Original inserted Arrowhead is invisible"; return false; }
	for (uint i=0;i<20;++i) if (!updateGraveyard(100)) return false;
	if (_graveyard.tomb.phase!=3 || capture("r10b-tomb-sliding.png",8)<=0) { _status="Original tomb did not slide visibly"; return false; }
	for (uint i=0;i<150 && graveyardOpening();++i) if (!updateGraveyard(100)) return false;
	const int openPixels=capture("r10b-tomb-open.png",8);
	if (graveyardOpening() || !_progress.campaign.get(1,0x31) || _progress.inventory.count(28) ||
	    _progress.campaign.get(3,0xd7)!=original.campaign.get(3,0xd7) || openPixels<0 || openPixels>=closedPixels || !saveProgress(after)) {
		_status="Tomb completion failed original flag/item conservation or granted the unrelated Collar flag"; return false;
	}
	if (!loadProgress(before) || _graveyard.tomb.opened || !_progress.inventory.count(28) ||
	    !loadProgress(after) || !_graveyard.tomb.opened || _progress.inventory.count(28)) { _status="Pre/post-opening saves used stale tomb state"; return false; }
	uint visited=0, stairSteps=0;
	const auto stairWalk=[&](const Math::Vector3d &target)->bool {
		for (uint i=0;i<2400;++i) {
			Math::Vector3d delta=target-_playerPosition; delta.y()=0;
			if (delta.length()<3) return fabsf(target.y()-_playerPosition.y())<5;
			_playerYaw=atan2f(delta.x(),delta.z());
			const Math::Vector3d start=_playerPosition; _keys[0]=true;
			updatePlayer(16); _keys[0]=false; ++stairSteps;
			if (_cameraIndex<32) visited|=1U<<_cameraIndex;
			if ((_playerPosition-start).length()<0.001f) break;
		}
		_status=Common::String::format("Crypt stair traversal stopped at %.2f %.2f %.2f",_playerPosition.x(),_playerPosition.y(),_playerPosition.z()); return false;
	};
	const auto actorCapture=[&](const char *name)->bool {
		Graphics::Surface screen; screen.copyFrom(_background); Common::Array<float> depth=_roomDepth;
		drawPlayer(screen,_playerMesh,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose);
		uint pixels=0; for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x) if (memcmp(screen.getBasePtr(x,y),_background.getBasePtr(x,y),4)) ++pixels;
		bool written=true;
		if (ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			written=out && Image::writePNG(*out,screen);
		}
		screen.free(); if (!written || pixels<100) { _status="Chris was not visible on the original crypt staircase"; return false; } return true;
	};
	if (!stairWalk(Math::Vector3d(-657,600,-3043)) || !actorCapture("r10b-stairs-descent.png") ||
	    // RTP points describe AI routing; point 11 is closer to the wall
	    // than the current player capsule permits. Follow the stair lane
	    // to its original lower-landing Z without requiring that AI center.
	    !stairWalk(Math::Vector3d(-657,0,_roomRoutes.points[11].position.z()))) return false;
	const Math::Vector3d below=_playerPosition;
	if (!saveProgress(after) || !loadProgress(before) || !loadProgress(after) ||
	    (_playerPosition-below).length()>0.01f || !_graveyard.tomb.opened || _progress.inventory.count(28)) {
		_status="Crypt staircase save did not restore the lower floor and opened entrance"; return false;
	}
	if (!actorCapture("r10b-crypt-arrival.png") || !verifyBook() || !stairWalk(Math::Vector3d(-657,600,-3043)) ||
	    !actorCapture("r10b-stairs-ascent.png") || !stairWalk(standing) ||
	    !(visited&(1U<<8)) || !(visited&(1U<<9)) || !(visited&(1U<<10))) { _status="Crypt descent/return did not retain the source floor/camera route: "+_status; return false; }
	debug("HD graveyard stairs: PASS: closed barrier refusal, opened source ramp down/up, %u runtime steps, cuts 8/9/10, visible Chris, lower-floor save/reload",stairSteps);
	if (!enter(1,6) || !enter(1,0x0b) || !_graveyard.tomb.opened || _progress.inventory.count(28)) { _status="Opened tomb did not survive an original door round trip"; return false; }
	_progress=original;
	if (!loadRoom(originalStage,originalRoom,&originalPosition,originalCut,originalYaw,&original)) return false;
	_campaignRandom=originalRandom; cleanup();
	debug("HD graveyard: PASS: acquired Arrowhead, original hall door and collision/stair approach, indentation text, wrong-facing/cancel, original IDO140/inserted item/cuts 14-8/-2Z opening, modal/focus/save gate, bank-1 49, pre/post saves and room round trip; %u closed pixels; unrelated Collar flag unchanged",closedPixels);
	return true;
}
} // namespace HD
} // namespace Reevengi
