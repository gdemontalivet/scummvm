/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cabinnative.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "image/png.h"

namespace Reevengi {
namespace HD {
static bool readCustomPackage(const Common::Path &path, CustomRoom &room, Common::String &error) {
	Common::File file;
	if (!file.open(Common::FSNode(path)) || file.size() < 120 || file.size() > 16*1024*1024) {
		error = "Cannot open bounded custom room package"; return false;
	}
	Common::Array<byte> bytes; bytes.resize(file.size());
	return file.read(bytes.data(),bytes.size()) == bytes.size() && decodeCustomRoom(bytes,room,error);
}

static bool customArrivalClear(const CustomRoom &room, const Math::Vector3d &arrival, Common::String &error) {
	float ground; Math::Vector3d safe = arrival;
	if (!floorHeight(room.collision,arrival.x(),arrival.z(),arrival.y(),1,1,ground)) { error = "Connected room has no floor at its arrival"; return false; }
	moveInRoom(room.collision,safe,Math::Vector3d());
	if ((safe-arrival).length() > 1) { error = "Connected room arrival intersects an obstacle"; return false; }
	return true;
}

bool ProbeEngine::loadCustomRoom(bool followPortal, const CustomPortal *connection) {
 if(kitchenBusy())return false;
	const CustomPortal origin = connection ? *connection : _customData.portal;
	if (followPortal && (!_customRoom || origin.file.empty())) { _status = "No connected room at this entrance"; return false; }
	const Common::Path path = followPortal ? _customPath.getParent().join(origin.file) : ConfMan.getPath("hd_custom_room");
	CustomRoom parsed;
	if (!readCustomPackage(path,parsed,_status)) return false;
	const Math::Vector3d arrival = followPortal ? origin.arrival : parsed.spawn;
	if (!customArrivalClear(parsed,arrival,_status)) return false;
	if (_playerMesh.vertices.empty() && !loadPlayer()) return false;
	if (!loadInventoryArt() || !loadInventoryIcon(2) || !loadInventoryIcon(77)) return false;
	if (_itemMessages.empty() && !loadMessages("nativePC/arc/id/e_rom/ingamecommon/ingamecommon_eng.arc",
	    "id\\e_rom\\common\\text\\eng\\ItemMes_eng",_itemMessages)) return false;
	EnemyScene customEnemies;
	if (!prepareCustomEnemies(parsed,customEnemies)) return false;
	if (_sound && !_sound->enterCustomRoom(parsed.id == 2,_status)) return false;
	_customData = parsed; _customRoom = true; _customPath = path;
	_stage = 9; _room = 256-parsed.id; _cameraIndex = 0;
	_cameras.clear(); _cameras.push_back(parsed.camera);
	if (!parsed.alternateRgba.empty()) _cameras.push_back(parsed.alternateCamera);
	_cameraRegions.clear(); _doors.clear(); _events.clear(); _pickups.clear(); _roomMessages.clear();
	_collisionMesh = parsed.collision; _roomCollision.reset();
	if (parsed.id == 1) {
		Graphics::Surface hall; hall.create(800,600,Graphics::PixelFormat::createFormatRGBA32());
		for (uint y = 0; y < 600; ++y) memcpy(hall.getBasePtr(0,y),parsed.rgba.data()+y*3200,3200);
		_doorArt.initialize(hall);
		hall.free();
	}
	_sourceWidth = 800; _sourceHeight = 600;
	_thunder = ThunderLight(); _lightningBackdrop.clear(); _cutScreen = CutScreenParams(); _cutScreen.playerScroll = false;
	_playerPosition = _spawnPosition = arrival; _playerYaw = _spawnYaw = followPortal ? origin.arrivalYaw : parsed.yaw;
	if (!loadBackground(selectCustomCamera(_customData,arrival,0))) return false;
	_automaticCamera = false; _automaticMotion = true; _running = false;
	_motionIndex = 0; _motionFrame = 0; _animate = true; _paused = false;
	_residenceShelf.reset();clearLisaModels();if(!clearNativeEnemyBodies()||!clearResidenceBookcases())return false;if(_cabinNative&&!_cabinNative->retireWorldActors())return false;_cabinNative.reset();_nativePlayerReferences.clear();retireNativePlayer();
 _playerDamage=PlayerDamageState(); _knife=KnifeState(); _knifeInput=KnifeInput(); _knifePose.clear();
	_dialogPages.clear(); _inventoryOpen = false; _saveMenuMode = kSaveMenuNone;
	_pendingPickup = false; _pendingUseItem = 0; _pendingWorldPickup = -1; _pendingTypewriter = false; _pendingSlotAction = false;
	_pendingDoor = _pendingFragileDoor = -1; _pendingEastDoorRepair = false; _pendingDiscardKey = 0; _discardAfterMessage = 0; _boxOpen = false;
	_examineOpen=false; _pendingExamineItem=0; _bookRead=0; _readingFileId=-1; _filesOpen=false;
	_enemySpawns=EnemySpawns();
	_enemies=customEnemies;
	_customZombieAwake = false; _customZombieWaypoint = 0;
	_customZombieVoiceMs = 0; _customZombieVoiceVariant = 0;
	_roomMode = true; _showInfo = false; _cameraPan.reset(); memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput();
	_status = _roomStatus = parsed.name+" - custom room";
	_notice = "W/S: walk   A/D: turn   Shift: run   Enter: examine   H: help";
	_noticeUntil = 0;
	_audioStatus = parsed.id == 2 ? "Custom room: wood footsteps; no music profile" : "Custom room: tile footsteps; no music profile";
	debug("HD custom room: %s loaded: %u collision triangles; calibrated model depth; spawn %.2f %.2f %.2f",
		parsed.name.c_str(),_collisionMesh.triangles.size(),_playerPosition.x(),_playerPosition.y(),_playerPosition.z());
	return updatePose();
}

bool ProbeEngine::beginCustomDoor() {
	if (_doorTransition.active()) return true;
	const CustomPortal *portal = usableCustomPortal(_customData,_playerPosition,_playerYaw);
	if (!portal) return false;
	CustomRoom destination;
	if (!readCustomPackage(_customPath.getParent().join(portal->file),destination,_status) ||
	    !customArrivalClear(destination,portal->arrival,_status)) return false;
	const CustomRoom &lobby = _customData.id == 1 ? _customData : destination;
	if (lobby.id == 1) {
		const bool blue = _customData.id == 3 || destination.id == 3;
		const Common::Array<byte> &rgba = blue ? lobby.alternateRgba : lobby.rgba;
		if (rgba.size() != 800*600*4) { _status = "The connected door artwork is not available"; return false; }
		Graphics::Surface hall; hall.create(800,600,Graphics::PixelFormat::createFormatRGBA32());
		for (uint y = 0; y < 600; ++y) memcpy(hall.getBasePtr(0,y),rgba.data()+y*3200,3200);
		_doorArt.initialize(hall,blue ? Common::Rect(139,154,203,389) : Common::Rect(480,144,568,465)); hall.free();
	}
	if (!_doorArt.ready()) { _status = "The hall door artwork is not available"; return false; }
	memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _running = false; _doorCuePlayed = false;
	_customDoorPortal = *portal;
	return _doorTransition.start();
}

bool ProbeEngine::updateCustomDoor(uint32 elapsed) {
	if (!_doorTransition.active()) return false;
	const bool changed = _doorTransition.advance(elapsed,_focusPaused);
	if (!_doorCuePlayed && _doorTransition.timeMs() >= DoorTransition::kLatchTime) {
		if (_sound) _sound->door(1,6,1,5);
		_doorCuePlayed = true;
	}
	if (_doorTransition.needsCommit()) {
		if (loadCustomRoom(true,&_customDoorPortal)) _doorTransition.commit();
		else {
			_doorTransition.cancel(); _notice = "Cannot open the door: "+_status; _noticeUntil = _system->getMillis()+5000;
		}
	}
	if (!_doorTransition.active()) { memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _running = false; }
	return changed;
}

bool ProbeEngine::verifyCustomRoom() {
	const Math::Vector3d original = _playerPosition;
	_playerYaw = float(M_PI); _keys[0] = true;
	for (uint i = 0; i < 100; ++i) updatePlayer(100);
	_keys[0] = false;
	if ((original-_playerPosition).length() < 40 || _playerPosition.z() < -1) {
		_status = "Custom navigation did not traverse the clear lane and stop at its wall"; return false;
	}
	const Math::Vector3d stopped = _playerPosition;
	for (uint i = 0; i < 100; ++i) moveInRoom(_collisionMesh,_playerPosition,Math::Vector3d(0,0,-10));
	if ((_playerPosition-stopped).length() > 1) { _status = "Custom wall allows movement outside the floor"; return false; }
	_playerPosition = original; _playerYaw = _spawnYaw; _motionIndex = 0; _motionFrame = 0; updatePose();
	Graphics::Surface screen; screen.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
	const RoomProjection projection(_cameras[0],kSceneWidth,kSceneHeight);
	uint counts[2] = {};
	for (uint pass = 0; pass < 2; ++pass) {
		screen.copyFrom(_background);
		Common::Array<float> depth = _roomDepth;
		if (!pass) for (uint i = 0; i < depth.size(); ++i) depth[i] = 1;
		drawPlayer(screen,_playerMesh,projection,_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose);
		for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)
			if (READ_UINT32(screen.getBasePtr(x,y)) != READ_UINT32(_background.getBasePtr(x,y))) ++counts[pass];
	}
	screen.free();
	if (counts[1] < 500 || counts[1] > counts[0]) { _status = "Custom depth hides the actor at the spawn"; return false; }
	// The right-hand lobby view is a camera cut, not a new room or teleport.
	const uint hallSteps = _sound ? _sound->stepsPlayed() : 0, hallEffects = _sound ? _sound->effectsPlayed() : 0;
	_playerYaw = float(M_PI/2); _keys[0] = true;
	for (uint i = 0; i < 10; ++i) updatePlayer(100);
	_keys[0] = false;
	if (_cameraIndex != 1 || _cameras.size() != 2 || _playerPosition.x() <= 110 || _customData.id != 1 ||
	    // Original healthy knife-walk root X sways by up to 3.811 units;
	    // at yaw pi/2 this is world Z, not a camera-cut teleport.
	    fabsf(_playerPosition.z()-original.z()) > 4.0f || _doorTransition.active() ||
	    (_sound && (_sound->effectsPlayed()-hallEffects != _sound->stepsPlayed()-hallSteps || !_sound->footstepBank().hasSuffix("r106.arc")))) {
		_status = "Walking right in the hall did not select the staircase camera continuously"; return false;
	}
	const RoomProjection rightProjection(_cameras[1],kSceneWidth,kSceneHeight);
	screen.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
	uint rightCounts[2] = {};
	for (uint pass = 0; pass < 2; ++pass) {
		screen.copyFrom(_background); Common::Array<float> depth = _roomDepth;
		if (!pass) for (uint i = 0; i < depth.size(); ++i) depth[i] = 1;
		drawPlayer(screen,_playerMesh,rightProjection,_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose);
		for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)
			if (READ_UINT32(screen.getBasePtr(x,y)) != READ_UINT32(_background.getBasePtr(x,y))) ++rightCounts[pass];
	}
	if (!ConfMan.get("hd_custom_capture").empty()) {
		Common::DumpFile capture;
		if (capture.open(ConfMan.getPath("hd_custom_capture").getParent().join("chateau-lobby-right-cut.png"))) Image::writePNG(capture,screen);
	}
	screen.free();
	debug("HD lobby right: actor at (%.1f,%.1f), visible %u/%u pixels",_playerPosition.x(),_playerPosition.z(),rightCounts[1],rightCounts[0]);
	if (rightCounts[1] < 500 || rightCounts[1]*100 < rightCounts[0]*95) { _status = "Staircase view depth clips the actor on the clear floor"; return false; }
	// The blue-door wall is X=500, perpendicular to the main shot's Z=20
	// wall. +X must approach the pictured blue pair, not slide along it.
	ProjectedPoint cornerFeet, doorFeet, alongFeet;
	if (!rightProjection.project(_playerPosition,cornerFeet) ||
	    !rightProjection.project(Math::Vector3d(480,0,160),doorFeet) ||
	    !rightProjection.project(Math::Vector3d(480,0,220),alongFeet) ||
	    doorFeet.x >= cornerFeet.x-360 || doorFeet.y >= cornerFeet.y-144 ||
	    doorFeet.x < 72 || doorFeet.x > 528 || doorFeet.y < 936 || doorFeet.y > 1056 ||
	    alongFeet.x <= doorFeet.x+72) {
		_status = "Lobby camera does not match the perpendicular blue-door wall"; return false;
	}
	for (uint spot = 0; spot < 3; ++spot) {
		Math::Vector3d approach(300,0,140+40*spot);
		for (uint i = 0; i < 60; ++i) moveInRoom(_collisionMesh,approach,Math::Vector3d(5,0,0));
		if (fabsf(approach.x()-480) > 0.1f || fabsf(approach.z()-(140+40*spot)) > 0.1f) {
			_status = "Blue-door wall does not stop a perpendicular approach"; return false;
		}
		uint visible[2] = {}; screen.copyFrom(_background);
		for (uint pass = 0; pass < 2; ++pass) {
			screen.copyFrom(_background); Common::Array<float> depth = _roomDepth;
			if (!pass) for (uint i = 0; i < depth.size(); ++i) depth[i] = 1;
			drawPlayer(screen,_playerMesh,rightProjection,approach,float(M_PI/2),depth,&_playerMaterials,&_playerTextures,&_pose);
			for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)
				if (READ_UINT32(screen.getBasePtr(x,y)) != READ_UINT32(_background.getBasePtr(x,y))) ++visible[pass];
		}
		if (!ConfMan.get("hd_custom_capture").empty()) {
			Common::DumpFile capture;
			if (capture.open(ConfMan.getPath("hd_custom_capture").getParent().join(Common::String::format("chateau-blue-wall-%u.png",spot)))) Image::writePNG(capture,screen);
		}
		screen.free();
		if (!visible[0] || visible[1]*100 < visible[0]*98) { _status = "Blue-door depth clips an actor in front of its wall"; return false; }
	}
	Math::Vector3d stairs(350,0,180);
	for (uint i = 0; i < 80; ++i) moveInRoom(_collisionMesh,stairs,Math::Vector3d(0,0,5));
	if (stairs.z() < 290 || stairs.z() > 335) { _status = "Staircase collision does not follow its side-view base"; return false; }
	debug("HD lobby corner: PASS: +X reaches blue wall at X=480, +Z follows its molding, perpendicular to main Z=20 wall; three actor/depth approaches and stair base collision verified");
	_playerYaw = float(-M_PI/2); _keys[0] = true;
	for (uint i = 0; i < 10; ++i) updatePlayer(100);
	_keys[0] = false;
	if (_cameraIndex != 0 || _playerPosition.x() >= 90) { _status = "Walking left did not restore the main lobby camera"; return false; }
	debug("HD lobby cameras: PASS: right walk selects tighter staircase view, left walk restores main view, actor and tile footsteps preserved");
	_playerPosition = original; _playerYaw = _spawnYaw; _motionIndex = 0; _motionFrame = 0; updatePose();
	// Reproduce walking into the right door frame. The photographed sill is
	// z=20; the capsule must stop at z=40, with no rear-wall depth clipping.
	for (uint spot = 0; spot < 3; ++spot) {
		Math::Vector3d approach(50+40*spot,0,130);
		for (uint i = 0; i < 50; ++i) moveInRoom(_collisionMesh,approach,Math::Vector3d(0,0,-5));
		if (fabsf(approach.z()-40) > 0.1f) { _status = "Hall door wall does not stop the actor in front of its sill"; return false; }
		uint wallCounts[2] = {};
		screen.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
		for (uint pass = 0; pass < 2; ++pass) {
			screen.copyFrom(_background); Common::Array<float> depth = _roomDepth;
			if (!pass) for (uint i = 0; i < depth.size(); ++i) depth[i] = 1;
			drawPlayer(screen,_playerMesh,projection,approach,float(M_PI),depth,&_playerMaterials,&_playerTextures,&_pose);
			for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)
				if (READ_UINT32(screen.getBasePtr(x,y)) != READ_UINT32(_background.getBasePtr(x,y))) ++wallCounts[pass];
		}
		if (!ConfMan.get("hd_custom_capture").empty()) {
			Common::DumpFile capture;
			if (capture.open(ConfMan.getPath("hd_custom_capture").getParent().join(Common::String::format("chateau-hall-wall-%u.png",spot)))) Image::writePNG(capture,screen);
		}
		screen.free();
		debug("HD hall wall: approach %.1f %.1f; visible %u/%u pixels",approach.x(),approach.z(),wallCounts[1],wallCounts[0]);
		if (!wallCounts[0] || wallCounts[1]*100 < wallCounts[0]*98) { _status = "Hall wall depth hides an actor standing in front of the door frame"; return false; }
	}
	// This hall's table occupies x=-145..5, z=45..122. Check both physical
	// blocking and independent image-depth occlusion from its far side.
	Math::Vector3d tableApproach(-60,0,175);
	for (uint i = 0; i < 40; ++i) moveInRoom(_collisionMesh,tableApproach,Math::Vector3d(0,0,-10));
	if (tableApproach.z() < 140 || tableApproach.z() > 145) { _status = "Custom table collision failed"; return false; }
	screen.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
	uint tableCounts[2] = {};
	for (uint pass = 0; pass < 2; ++pass) {
		screen.copyFrom(_background); Common::Array<float> depth = _roomDepth;
		if (!pass) for (uint i = 0; i < depth.size(); ++i) depth[i] = 1;
		drawPlayer(screen,_playerMesh,projection,Math::Vector3d(-60,0,20),_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose);
		for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)
			if (READ_UINT32(screen.getBasePtr(x,y)) != READ_UINT32(_background.getBasePtr(x,y))) ++tableCounts[pass];
	}
	screen.free();
	if (tableCounts[1] < 500 || tableCounts[1]*10 >= tableCounts[0]*9) { _status = "Custom table does not occlude the actor's lower body"; return false; }
	debug("HD custom room: PASS: runtime locomotion and wall stop; textured animated actor %u pixels with depth (%u without)",counts[1],counts[0]);
	debug("HD custom room: PASS: table collision stops at z=%.2f; table hides %u of %u actor pixels",tableApproach.z(),tableCounts[0]-tableCounts[1],tableCounts[0]);
	if (!_customData.portal.file.empty()) {
		const auto finishDoor = [&]() {
			for (uint frame = 0; frame <= (DoorTransition::kDuration+19)/20 && _doorTransition.active(); ++frame) updateCustomDoor(20);
			return !_doorTransition.active();
		};
		// Export actual runtime-rendered cinematic frames for visual review.
		if (!ConfMan.get("hd_custom_capture").empty()) {
			Graphics::Surface door; door.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
			const Common::Path folder = ConfMan.getPath("hd_custom_capture").getParent().join("door-animation");
			const uint frameCount = (DoorTransition::kCommitTime-180+59)/60;
			for (uint i = 0; i < frameCount; ++i) {
				_doorArt.draw(door,DoorTransition::frame(180+i*60));
				Common::DumpFile capture;
				if (capture.open(folder.join(Common::String::format("frame-%02u.png",i)),true)) Image::writePNG(capture,door);
			}
			Common::DumpFile timing;
			if (timing.open(folder.join("timing.json"),true)) {
				const Common::String json = Common::String::format("{\"frame_count\":%u,\"start_ms\":180,\"step_ms\":60,\"commit_ms\":%u,\"reveal_ms\":%u}\n",frameCount,uint(DoorTransition::kCommitTime),uint(DoorTransition::kDuration-DoorTransition::kCommitTime));
				timing.write(json.c_str(),json.size());
			}
			door.free();
		}
		const uint knives = _progress.inventory.count(2), flags = _progress.flags;
		const CustomPortal hallDoor = _customData.portal;
		_playerPosition = stopped; _playerYaw = hallDoor.facingYaw;
		if (!canUseCustomPortal(_customData,_playerPosition,_playerYaw)) { _status = "Hall approach cannot use the study door"; return false; }
		interact(); // Exercise the same Enter callback used in the live game.
		if (!_doorTransition.active() || _customData.id != 1 || (_playerPosition-stopped).length() > 0.01f) {
			_status = "Door animation did not hold the source room before opening"; return false;
		}
		const uint cues = _sound ? _sound->effectsPlayed() : 0;
		interact(); // Re-entrant Enter must not restart or duplicate the cutscene.
		_keys[0] = true; updatePlayer(100); _keys[0] = false;
		if ((_playerPosition-stopped).length() > 0.01f || _doorTransition.elapsedMs() != 0 || !finishDoor() ||
		    (_sound && _sound->effectsPlayed() != cues+1)) { _status = "Door cutscene did not freeze movement and commit exactly once"; return false; }
		if (_customData.id != 2 || (_playerPosition-hallDoor.arrival).length() > 0.01f || !_dialogPages.empty() ||
		    canUseCustomPortal(_customData,_playerPosition,_playerYaw)) { _status = "Study door did not arrive safely through the foreground entrance"; return false; }
		const Math::Vector3d studyArrival = _playerPosition;
		if (!verifyCustomEnemy()) return false;
		if (_sound && (!_sound->footstepBank().hasSuffix("r105.arc") || footSurface(_sound->feet(),studyArrival) != 0)) {
			_status = "Study did not select its wooden-floor footstep bank"; return false;
		}
		screen.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32()); screen.copyFrom(_background);
		Common::Array<float> studyDepth = _roomDepth;
		ActorFlash light; light.baseColor = _customData.ambient;
		const float warm = MAX(0.0f,1-(_playerPosition+Math::Vector3d(0,90,0)-_customData.lampPosition).length()/_customData.lampRadius);
		light.baseColor += _customData.lampColor*(warm*warm);
		drawPlayer(screen,_playerMesh,RoomProjection(_cameras[0],kSceneWidth,kSceneHeight),_playerPosition,_playerYaw,studyDepth,&_playerMaterials,&_playerTextures,&_pose,&light);
		uint pixels = 0;
		for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)
			if (READ_UINT32(screen.getBasePtr(x,y)) != READ_UINT32(_background.getBasePtr(x,y))) ++pixels;
		if (!ConfMan.get("hd_custom_capture").empty()) {
			Common::DumpFile capture;
			if (capture.open(ConfMan.getPath("hd_custom_capture").getParent().join("chateau-study-first-frame.png"))) Image::writePNG(capture,screen);
		}
		screen.free();
		if (pixels < 500) { _status = "Study foreground arrival is hidden by estimated depth"; return false; }
		const RoomProjection entryProjection(_cameras[0],kSceneWidth,kSceneHeight);
		ProjectedPoint studyFeet, studyHead;
		if (_cameraIndex != 0 || _cameras.size() != 2 || !entryProjection.project(studyArrival,studyFeet) ||
		    !entryProjection.project(studyArrival+Math::Vector3d(0,180,0),studyHead) ||
		    studyFeet.y-studyHead.y < 624 || studyFeet.y-studyHead.y > 696) {
			_status = "Study camera no longer gives the intended adult scale at arrival"; return false;
		}
		loadBackground(1);
		const RoomProjection studyProjection(_cameras[1],kSceneWidth,kSceneHeight);
		// Walk the foreground route using the same capsule collision as live input.
		Math::Vector3d front = studyArrival;
		moveInRoom(_collisionMesh,front,Math::Vector3d(0,0,22));
		for (uint i = 0; i < 55; ++i) moveInRoom(_collisionMesh,front,Math::Vector3d(4,0,0));
		if (front.x() < 115 || fabsf(front.z()-277) > 2) {
			_status = "Study cannot walk right across the front of the desk"; return false;
		}
		Math::Vector3d rightEdge = front;
		for (uint i = 0; i < 30; ++i) moveInRoom(_collisionMesh,rightEdge,Math::Vector3d(4,0,0));
		if (rightEdge.x() > 126 || rightEdge.x() < 120) {
			_status = "Study right boundary lets the actor leave the visible passage"; return false;
		}
		for (uint i = 0; i < 20; ++i) moveInRoom(_collisionMesh,rightEdge,Math::Vector3d(-4,0,0));
		if (rightEdge.x() > 50) {
			_status = "Study right chair traps the actor when reversing"; return false;
		}
		// Stop just left of the chair, with the boots inside the photographed floor.
		moveInRoom(_collisionMesh,front,Math::Vector3d(-24,0,-8));
		ProjectedPoint windowFeet, windowHead, rearFeet, rearHead;
		if (!studyProjection.project(front,windowFeet) ||
		    !studyProjection.project(front+Math::Vector3d(0,180,0),windowHead) ||
		    !studyProjection.project(Math::Vector3d(0,0,0),rearFeet) ||
		    !studyProjection.project(Math::Vector3d(0,180,0),rearHead) ||
		    windowFeet.y-windowHead.y < 816 || windowFeet.y-windowHead.y > 876 ||
		    rearFeet.y-rearHead.y < 444 || rearFeet.y-rearHead.y > 492 ||
		    (windowFeet.y-windowHead.y)/(rearFeet.y-rearHead.y) > 1.85f) {
			_status = "Study window camera no longer matches the near/far scale references"; return false;
		}
		ProjectedPoint panelFloor, panelTop;
		if (!studyProjection.project(Math::Vector3d(0,0,-5),panelFloor) ||
		    !studyProjection.project(Math::Vector3d(0,85,-5),panelTop) ||
		    fabsf(panelFloor.y-876) > 2.5f || fabsf(panelTop.y-660) > 2.5f) {
			_status = "Study rear 85 cm panel reference no longer matches the photo"; return false;
		}
		if (!ConfMan.get("hd_custom_capture").empty()) {
			screen.copyFrom(_background); studyDepth = _roomDepth;
			drawPlayer(screen,_playerMesh,studyProjection,Math::Vector3d(0,0,25),1.570796327f,studyDepth,&_playerMaterials,&_playerTextures,&_pose,&light);
			Common::DumpFile capture;
			if (capture.open(ConfMan.getPath("hd_custom_capture").getParent().join("chateau-study-rear-scale.png"))) Image::writePNG(capture,screen);
			screen.free();
		}
		debug("HD study reference: PASS: 85 cm rear panel %.1f pixels, rear adult %.1f pixels, foreground adult %.1f pixels",panelFloor.y-panelTop.y,rearFeet.y-rearHead.y,windowFeet.y-windowHead.y);
		Math::Vector3d deskApproach(55,0,277);
		for (uint i = 0; i < 20; ++i) moveInRoom(_collisionMesh,deskApproach,Math::Vector3d(0,0,-4));
		if (deskApproach.z() < 260 || deskApproach.z() > 273) {
			_status = "Study front passage no longer blocks entry into the desk"; return false;
		}
		uint frontCounts[2] = {};
		screen.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
		for (uint pass = 0; pass < 2; ++pass) {
			screen.copyFrom(_background); studyDepth = _roomDepth;
			if (!pass) for (uint i = 0; i < studyDepth.size(); ++i) studyDepth[i] = 1;
			drawPlayer(screen,_playerMesh,studyProjection,front,1.570796327f,studyDepth,&_playerMaterials,&_playerTextures,&_pose,&light);
			for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)
				if (READ_UINT32(screen.getBasePtr(x,y)) != READ_UINT32(_background.getBasePtr(x,y))) ++frontCounts[pass];
		}
		if (!ConfMan.get("hd_custom_capture").empty()) {
			Common::DumpFile capture;
			if (capture.open(ConfMan.getPath("hd_custom_capture").getParent().join("chateau-study-right-front.png"))) Image::writePNG(capture,screen);
		}
		screen.free();
		if (frontCounts[1]*100 < frontCounts[0]*95) {
			_status = "Study desk depth incorrectly hides the actor in its foreground passage"; return false;
		}
		debug("HD study: PASS: adult arrival height %.1f pixels; front route reaches (%.1f,%.1f), desk stops at z=%.1f, foreground visible %u/%u pixels",studyFeet.y-studyHead.y,front.x(),front.z(),deskApproach.z(),frontCounts[1],frontCounts[0]);
		loadBackground(0);
		const uint studyCues = _sound ? _sound->effectsPlayed() : 0;
		const uint studySteps = _sound ? _sound->stepsPlayed() : 0;
		_keys[0] = true;
		for (uint i = 0; i < 10; ++i) updatePlayer(100);
		_keys[0] = false;
		if ((studyArrival-_playerPosition).length() < 30) { _status = "The study's foreground lane is blocked"; return false; }
		if (_cameraIndex != 1 || _customData.id != 2 || _doorTransition.active() || _playerPosition.z() >= 205 ||
		    fabsf(_playerPosition.x()-studyArrival.x()) > 4.0f || _progress.inventory.count(2) != knives || _progress.flags != flags ||
		    (_sound && _sound->effectsPlayed()-studyCues != _sound->stepsPlayed()-studySteps)) {
			_status = "Study foreground camera cut teleported the actor, changed state, or played a door cue"; return false;
		}
		screen.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32()); screen.copyFrom(_background); studyDepth = _roomDepth;
		drawPlayer(screen,_playerMesh,studyProjection,_playerPosition,_playerYaw,studyDepth,&_playerMaterials,&_playerTextures,&_pose,&light);
		if (!ConfMan.get("hd_custom_capture").empty()) {
			Common::DumpFile capture;
			if (capture.open(ConfMan.getPath("hd_custom_capture").getParent().join("chateau-study-window-cut.png"))) Image::writePNG(capture,screen);
		}
		screen.free();
		if (_sound && _sound->stepsPlayed() <= studySteps) { _status = "Study walking did not play wooden footsteps"; return false; }
		const uint idleSteps = _sound ? _sound->stepsPlayed() : 0;
		updatePlayer(100);
		if (_sound && _sound->stepsPlayed() != idleSteps) { _status = "Study idle produced footsteps"; return false; }
		if (canUseCustomPortal(_customData,Math::Vector3d(-100,0,277),0) ||
		    canUseCustomPortal(_customData,Math::Vector3d(-25,0,15),float(M_PI)) ||
		    canUseCustomPortal(_customData,Math::Vector3d(-80,0,320),0)) {
			_status = "Study return activates away from the solid entry door"; return false;
		}
		// Return down the left lane, then step directly in front of the solid
		// door in the first photograph. The narrow door pocket has a real sill
		// wall; the broad foreground edge and rear glass doors are not exits.
		_playerYaw = 0; _keys[0] = true;
		const EnemyActor beforeForegroundCut = _enemies.actors[0];
		const uint foregroundCues = _sound ? _sound->effectsPlayed() : 0;
		const uint foregroundSteps = _sound ? _sound->stepsPlayed() : 0;
		for (uint i = 0; i < 12; ++i) {
			const Math::Vector3d previous = _playerPosition;
			updatePlayer(100);
			if (fabsf(_playerPosition.x()-previous.x()) > 1.5f || fabsf(_playerPosition.y()-previous.y()) > .01f ||
			    _playerPosition.z() < previous.z() || _playerPosition.z()-previous.z() > 20) {
				_status = "Study reverse-camera cut changed the walking position"; return false;
			}
		}
		_keys[0] = false;
		if (_cameraIndex != 0 || _playerPosition.z() <= 265 || _customData.id != 2 || _doorTransition.active() ||
		    (_enemies.actors[0].position-beforeForegroundCut.position).length() > .01f ||
		    _enemies.actors[0].frame != beforeForegroundCut.frame || _enemies.actors[0].motion != beforeForegroundCut.motion ||
		    (_sound && _sound->effectsPlayed()-foregroundCues != _sound->stepsPlayed()-foregroundSteps)) {
			_status = "Walking toward the study foreground did not restore the desk-and-door view continuously"; return false;
		}
		// Cross beside the desk outside the return door's X bounds. The reverse
		// shot must stay selected across this whole lane, with no room transition.
		const Math::Vector3d foregroundLane = _playerPosition;
		updatePlayer(0); // Publish released input before a new straight stride.
		_playerYaw = float(M_PI/2); _keys[0] = true;
		for (uint i = 0; i < 12; ++i) updatePlayer(100);
		_keys[0] = false;
		if (_cameraIndex != 0 || _playerPosition.x() < 40 || fabsf(_playerPosition.z()-foregroundLane.z()) > 4.0f ||
		    canUseCustomPortal(_customData,_playerPosition,_playerYaw) || _progress.inventory.count(2) != knives || _progress.flags != flags) {
			_status = "Study desk foreground does not retain the reverse view and shared placement"; return false;
		}
		if (!ConfMan.get("hd_custom_capture").empty()) {
			screen.copyFrom(_background); studyDepth = _roomDepth;
			drawEnemies(screen,entryProjection,studyDepth,light);
			drawPlayer(screen,_playerMesh,entryProjection,_playerPosition,_playerYaw,studyDepth,&_playerMaterials,&_playerTextures,&_pose,&light);
			Common::DumpFile capture;
			if (capture.open(ConfMan.getPath("hd_custom_capture").getParent().join("chateau-study-foreground-reverse-cut.png"))) Image::writePNG(capture,screen);
			screen.free();
		}
		updatePlayer(0); // Both opposing strokes start from an actual stopped pose.
		_playerYaw = float(-M_PI/2); _keys[0] = true;
		for (uint i = 0; i < 12; ++i) updatePlayer(100);
		_keys[0] = false; _playerYaw = 0;
		if ((_playerPosition-foregroundLane).length() > .1f) { _status = "Study desk route cannot reverse after its camera cut"; return false; }
		debug("HD study foreground cut: PASS: walking toward foreground restores desk-and-door view outside the door lane, across desk passage and back; shared player/enemy placement, animation, inventory and footstep-only audio retained");
		if (canUseCustomPortal(_customData,_playerPosition,_playerYaw)) { _status = "Study door activates before its approach"; return false; }
		_playerYaw = float(3*M_PI/2); _keys[0] = true;
		for (uint i = 0; i < 4; ++i) updatePlayer(100);
		_playerYaw = 0;
		for (uint i = 0; i < 12; ++i) updatePlayer(100);
		_keys[0] = false;
		ProjectedPoint returnFeet;
		if (_cameraIndex != 0 || !canUseCustomPortal(_customData,_playerPosition,_playerYaw) ||
		    canUseCustomPortal(_customData,_playerPosition,float(M_PI)) || fabsf(_playerPosition.z()-325) > 0.1f ||
		    !entryProjection.project(_playerPosition,returnFeet) || returnFeet.x < 1560 || returnFeet.x > 1800 ||
		    returnFeet.y < 756 || returnFeet.y > 840) {
			_status = "Study cannot reach and face the pictured solid entry door"; return false;
		}
		if (!ConfMan.get("hd_custom_capture").empty()) {
			screen.copyFrom(_background); studyDepth = _roomDepth;
			drawPlayer(screen,_playerMesh,entryProjection,_playerPosition,_playerYaw,studyDepth,&_playerMaterials,&_playerTextures,&_pose,&light);
			Common::DumpFile capture;
			if (capture.open(ConfMan.getPath("hd_custom_capture").getParent().join("chateau-study-return-door.png"))) Image::writePNG(capture,screen);
			screen.free();
		}
		debug("HD study cameras: PASS: solid entry door reached at (%.1f,%.1f), image feet (%.1f,%.1f); first camera restored, facing required, broad foreground/glass exits disabled",_playerPosition.x(),_playerPosition.z(),returnFeet.x,returnFeet.y);
		const CustomPortal studyDoor = _customData.portal;
		interact();
		if (!_doorTransition.active() || !finishDoor()) { _status = "Return door animation did not complete"; return false; }
		if (_customData.id != 1 || !_enemies.actors.empty() || (_playerPosition-studyDoor.arrival).length() > 0.01f || !_dialogPages.empty() ||
		    canUseCustomPortal(_customData,_playerPosition,_playerYaw) || _progress.inventory.count(2) != knives || _progress.flags != flags) {
			_status = "The study return changed progression or bounced back through the door"; return false;
		}
		if (_sound && (!_sound->footstepBank().hasSuffix("r106.arc") || footSurface(_sound->feet(),_playerPosition) != 0)) {
			_status = "Returning from the study did not restore tile footsteps"; return false;
		}
		debug("HD custom audio: PASS: study wood bank plays with real movement, idle is silent, hall tile bank restored on return");
		// A missing neighbor must preserve the loaded scene and placement.
		const Math::Vector3d before = _playerPosition;
		const Common::String neighbor = _customData.portal.file;
		_customData.portal.file = "missing-verifier-neighbor.orcr";
		const bool loaded = loadCustomRoom(true);
		_customData.portal.file = neighbor;
		if (loaded || _customData.id != 1 || (_playerPosition-before).length() > 0.01f) { _status = "Missing custom destination changed the live scene"; return false; }
		debug("HD custom rooms: PASS: right-leaf opening cutscene in both directions; latch cue once, frozen movement, black-frame commit; study foreground arrival (%u actor pixels); walk lane, solid entry-door return, facing prevents bounce, inventory/progression retained, missing destination preserves scene",pixels);
	}
	return verifyKitchenPassage();
}

bool ProbeEngine::verifyKitchenPassage() {
	if (_customData.extraPortals.empty()) return true; // Legacy one-door packages.
	if (_customData.id != 1) { _status = "Kitchen verification must start in the lobby"; return false; }
	const uint knives = _progress.inventory.count(2), flags = _progress.flags;
	const auto finishDoor = [&]() {
		for (uint i = 0; i <= (DoorTransition::kDuration+19)/20 && _doorTransition.active(); ++i) updateCustomDoor(20);
		return !_doorTransition.active();
	};
	const auto captureActor = [&](const char *name) {
		Graphics::Surface screen; screen.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
		screen.copyFrom(_background); Common::Array<float> depth = _roomDepth;
		drawPlayer(screen,_playerMesh,RoomProjection(_cameras[_cameraIndex],kSceneWidth,kSceneHeight),_playerPosition,_playerYaw,
			depth,&_playerMaterials,&_playerTextures,&_pose);
		uint pixels = 0;
		for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)
			if (READ_UINT32(screen.getBasePtr(x,y)) != READ_UINT32(_background.getBasePtr(x,y))) ++pixels;
		if (!ConfMan.get("hd_custom_capture").empty()) {
			Common::DumpFile capture;
			if (capture.open(ConfMan.getPath("hd_custom_capture").getParent().join(name))) Image::writePNG(capture,screen);
		}
		screen.free(); return pixels;
	};
	_playerPosition = Math::Vector3d(300,0,180); _playerYaw = float(M_PI/2); _keys[0] = true;
	for (uint i = 0; i < 25; ++i) updatePlayer(100);
	_keys[0] = false;
	const CustomPortal *selected = usableCustomPortal(_customData,_playerPosition,_playerYaw);
	if (!selected || selected->file != "kitchen-passage.orcr" || _cameraIndex != 1 ||
	    fabsf(_playerPosition.x()-480) > 0.1f || canUseCustomPortal(_customData,_playerPosition,float(-M_PI/2))) {
		_status = "Walking to the blue doors did not select the kitchen connection with facing"; return false;
	}
	const CustomPortal blue = *selected;
	// A broken second destination must not fall back to the primary study door.
	_customData.extraPortals[0].file = "missing-kitchen-verifier.orcr";
	interact();
	_customData.extraPortals[0] = blue;
	if (_doorTransition.active() || _customData.id != 1 || fabsf(_playerPosition.x()-480) > 0.1f) {
		_status = "Missing kitchen destination changed the lobby"; return false;
	}
	interact();
	const uint cues = _sound ? _sound->effectsPlayed() : 0;
	if (!_doorTransition.active()) { _status = "Enter did not open the blue doors"; return false; }
	interact(); _keys[0] = true; updatePlayer(100); _keys[0] = false;
	if (_doorTransition.timeMs() || fabsf(_playerPosition.x()-480) > .1f) {
		_status = "Repeated Enter or movement restarted the blue-door transition"; return false;
	}
	_focusPaused = true; updateCustomDoor(500); _focusPaused = false;
	if (_doorTransition.timeMs() || !finishDoor() || _customData.id != 3 ||
	    (_playerPosition-blue.arrival).length() > .01f || canUseCustomPortal(_customData,_playerPosition,_playerYaw) ||
	    (_sound && _sound->effectsPlayed() != cues+1) || !_enemies.actors.empty()) {
		_status = "Blue door did not arrive at the passage end safely and exactly once"; return false;
	}
	const uint visible = captureActor("chateau-kitchen-passage-arrival.png");
	if (visible < 300) { _status = "Passage depth hides the arriving actor"; return false; }
	const CustomPortal returnDoor = _customData.portal;
	_playerYaw = 0; _keys[0] = true;
	for (uint i = 0; i < 22; ++i) updatePlayer(100);
	_keys[0] = false;
	if (_playerPosition.z() < 340 || _playerPosition.z() > 401 || canUseCustomPortal(_customData,_playerPosition,float(M_PI))) {
		_status = "Passage cannot be walked into the kitchen foreground independently of its exit"; return false;
	}
	captureActor("chateau-kitchen-passage-foreground.png");
	_playerYaw = float(M_PI); _keys[0] = true;
	for (uint i = 0; i < 35; ++i) updatePlayer(100);
	_keys[0] = false;
	if (fabsf(_playerPosition.z()-20) > .1f || !canUseCustomPortal(_customData,_playerPosition,_playerYaw) ||
	    canUseCustomPortal(_customData,_playerPosition,0)) {
		_status = "Passage rear door is not reachable or does not require facing it"; return false;
	}
	captureActor("chateau-kitchen-passage-return.png");
	interact();
	if (!_doorTransition.active() || !finishDoor() || _customData.id != 1 || _cameraIndex != 1 ||
	    (_playerPosition-returnDoor.arrival).length() > .01f || canUseCustomPortal(_customData,_playerPosition,_playerYaw) ||
	    _progress.inventory.count(2) != knives || _progress.flags != flags || !_dialogPages.empty() ||
	    (_sound && !_sound->footstepBank().hasSuffix("r106.arc"))) {
		_status = "Kitchen return did not restore the staircase view safely with progression intact"; return false;
	}
	captureActor("chateau-kitchen-lobby-return.png");
	debug("HD kitchen passage: PASS: Enter at blue doors, correct second destination, missing-neighbor refusal, facing, frozen/paused/repeated input, one latch cue, arrival at far end (%u actor pixels), clear walk to kitchen, rear-door return to staircase camera, no bounce or progression changes",visible);
	return true;
}
} // namespace HD
} // namespace Reevengi
