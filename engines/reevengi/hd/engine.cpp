/* ScummVM - Graphic Adventure Engine
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "engines/reevengi/hd/cabinnative.h"
#include "engines/reevengi/hd/poolnative.h"
#include "engines/reevengi/hd/residencebath.h"
#include "engines/reevengi/hd/residenceshelf.h"
#include "engines/reevengi/hd/residenceentrance.h"
#include "engines/reevengi/hd/residencebridge.h"
#include "engines/reevengi/hd/residencebees.h"
#include "engines/reevengi/hd/residenceaqua.h"
#include "engines/reevengi/hd/residenceplant.h"
#include "engines/reevengi/hd/mansionreturn.h"
#include "engines/reevengi/hd/undergroundcaves.h"
#include "engines/reevengi/hd/laboratory.h"
#include "engines/reevengi/hd/heliportending.h"
#include "engines/reevengi/hd/lisanative.h"
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "engines/reevengi/hd/texture.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/saveio.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/events.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
#include "graphics/surface.h"
#include "image/png.h"

namespace Reevengi {
namespace HD {

static const char *const kArchives[] = {
	"nativePC/arc/room/st01/r100.arc",
	"nativePC/arc/room/st01/r101.arc",
	"nativePC/arc/ingamecommon.arc"
};

ProbeEngine::ProbeEngine(OSystem *system) : Engine(system), _selected(0), _cameraIndex(0),
		_sourceWidth(0), _sourceHeight(0), _roomMode(true), _showInfo(false) {
	ConfMan.registerDefault("hd_probe_headless", false);
 ConfMan.registerDefault("hd_verify_lab_heliport_only",false);
 ConfMan.registerDefault("hd_verify_mansion_caves_only",false);
 ConfMan.registerDefault("hd_verify_residence_campaign_only",false);
 ConfMan.registerDefault("hd_verify_lisa_constructor_only",false);
	ConfMan.registerDefault("hd_verify_door_audio_only",false);
	ConfMan.registerDefault("hd_verify_door_audio_stall",false);
	ConfMan.registerDefault("hd_verify_door_audio_skip_frame",-1);
	ConfMan.registerDefault("hd_actor_supersampling", false);
	ConfMan.registerDefault("hd_verify_enemy_only", false);
	ConfMan.registerDefault("hd_verify_opening_only", false);
	ConfMan.registerDefault("hd_verify_opening_door_only", false);
	ConfMan.registerDefault("hd_verify_latch_only", false);
	ConfMan.registerDefault("hd_verify_game_menu_only", false);
	ConfMan.registerDefault("hd_verify_room_rendering_only", false);
	ConfMan.registerDefault("hd_verify_room_views_only", false);
	ConfMan.registerDefault("hd_verify_hall_floor_only", false);
	ConfMan.registerDefault("hd_verify_gamepad_only", false);
	ConfMan.registerDefault("hd_verify_difficulty_only", false);
	ConfMan.registerDefault("hd_verify_corridor_cabinets_only", false);
	ConfMan.registerDefault("hd_verify_art_room_only", false);
	ConfMan.registerDefault("hd_verify_return_combat_only", false);
	ConfMan.registerDefault("hd_verify_game_over_only", false);
	ConfMan.registerDefault("hd_verify_inventory_pulse_only", false);
	ConfMan.registerDefault("hd_verify_headshot_only", false);
	ConfMan.registerDefault("hd_verify_ambience_only", false);
	ConfMan.registerDefault("hd_verify_weather_only", false);
 ConfMan.registerDefault("hd_verify_crypt_audio_only",false);
 ConfMan.registerDefault("hd_verify_storage_route_only",false);
 ConfMan.registerDefault("hd_verify_shotgun_trap_only",false);
 ConfMan.registerDefault("hd_verify_shotgun_combat_only",false);
 ConfMan.registerDefault("hd_verify_fireplace_only",false);
 ConfMan.registerDefault("hd_verify_fireplace_puzzle_only",false);
 ConfMan.registerDefault("hd_verify_map_only",false);
 ConfMan.registerDefault("hd_verify_room_doors_only",false);
 ConfMan.registerDefault("hd_verify_east_door_only",false);
 ConfMan.registerDefault("hd_verify_outside_only",false);
 ConfMan.registerDefault("hd_verify_outdoor_encounters_only",false);
 ConfMan.registerDefault("hd_verify_magnum_only",false);
 ConfMan.registerDefault("hd_verify_crest_tombs_only",false);
 ConfMan.registerDefault("hd_verify_dog_pressure_only",false);
 ConfMan.registerDefault("hd_verify_crypt_boss_only",false);
 ConfMan.registerDefault("hd_verify_crypt_masks_only",false);
 ConfMan.registerDefault("hd_verify_object_render_only",false);
 ConfMan.registerDefault("hd_verify_armory_only",false);
 ConfMan.registerDefault("hd_verify_gallery_only",false);
 ConfMan.registerDefault("hd_verify_specimen_only",false);
 ConfMan.registerDefault("hd_verify_tiger_only",false);
 ConfMan.registerDefault("hd_verify_pool_crank_only",false);
 ConfMan.registerDefault("hd_verify_cabin_gameplay_only",false);
 ConfMan.registerDefault("hd_verify_cabin_encounter_only",false);
 ConfMan.registerDefault("hd_verify_pool_traversal_only",false);
 ConfMan.registerDefault("hd_verify_residence_environment_only",false);
 ConfMan.registerDefault("hd_verify_residence_control_only",false);
 ConfMan.registerDefault("hd_verify_residence_route_only",false);
 ConfMan.registerDefault("hd_verify_residence_bath_only",false);
 ConfMan.registerDefault("hd_verify_residence_hornet_bridge_only",false);
 ConfMan.registerDefault("hd_verify_player_script_only",false);
 ConfMan.registerDefault("hd_verify_cabin_native_only",false);
 ConfMan.registerDefault("hd_verify_lisa_native_only",false);
 ConfMan.registerDefault("hd_verify_lisa_children_only",false);
 ConfMan.registerDefault("hd_verify_lisa_attacks_only",false);
 ConfMan.registerDefault("hd_verify_lisa_targets_only",false);
 ConfMan.registerDefault("hd_verify_lisa_routing_only",false);
 ConfMan.registerDefault("hd_verify_lisa_legs_only",false);
 ConfMan.registerDefault("hd_verify_lisa_chain_only",false);
 ConfMan.registerDefault("hd_verify_lisa_reactions_only",false);
 ConfMan.registerDefault("hd_verify_lisa_movies_only",false);
 ConfMan.registerDefault("hd_verify_lisa_player_class_only",false);
 ConfMan.registerDefault("hd_verify_lisa_remove_only",false);
 ConfMan.registerDefault("hd_verify_lisa_post_only",false);
 ConfMan.registerDefault("hd_verify_lisa_link_only",false);
 ConfMan.registerDefault("hd_verify_lisa_root_only",false);
 ConfMan.registerDefault("hd_verify_yawn_rescue_only",false);
 ConfMan.registerDefault("hd_verify_wall_trap_only",false);
 ConfMan.registerDefault("hd_verify_greenhouse_only",false);
 ConfMan.registerDefault("hd_verify_storage_supplies_only",false);
 ConfMan.registerDefault("hd_verify_fuel_refill_only",false);
 ConfMan.registerDefault("hd_verify_corpse_burn_only",false);
 ConfMan.registerDefault("hd_verify_corpse_revival_only",false);
 ConfMan.registerDefault("hd_verify_kitchen_only",false);
 ConfMan.registerDefault("hd_verify_kitchen_skip",false);
 ConfMan.registerDefault("hd_verify_library_inspection_only",false);
 ConfMan.registerDefault("hd_verify_roofed_passage_only",false);
 ConfMan.registerDefault("hd_verify_roofed_alignment_only",false);
 ConfMan.registerDefault("hd_verify_roofed_radio_skip",false);
 ConfMan.registerDefault("hd_verify_roofed_radio_only",false);
 ConfMan.registerDefault("hd_verify_cabin_prerequisites_only",false);
 ConfMan.registerDefault("hd_verify_bathroom_only",false);
 ConfMan.registerDefault("hd_verify_forest_backdrop_only",false);
 ConfMan.registerDefault("hd_verify_wind_gate_only",false);
 ConfMan.registerDefault("hd_verify_late_world_only",false);
 ConfMan.registerDefault("hd_verify_ink_ribbon_only",false);
	ConfMan.registerDefault("hd_verify_combat_audio_only", false);
	ConfMan.registerDefault("hd_verify_yawn_only", false);
 ConfMan.registerDefault("hd_verify_yawn_gameplay_only", false);
 ConfMan.registerDefault("hd_verify_library_yawn_only", false);
 ConfMan.registerDefault("hd_verify_attic_items_only", false);
	ConfMan.registerDefault("hd_verify_dining_clock_only", false);
	ConfMan.registerDefault("hd_verify_medical_only", false);
	ConfMan.registerDefault("hd_verify_dark_room_only", false);
	ConfMan.registerDefault("hd_verify_piano_only", false);
 ConfMan.registerDefault("hd_verify_dining_statue_only",false);
 ConfMan.registerDefault("hd_verify_upstairs_only",false);
 ConfMan.registerDefault("hd_verify_crows_only",false);
 ConfMan.registerDefault("hd_verify_kenneth_only",false);
 ConfMan.registerDefault("hd_verify_world_audit_only",false);
 ConfMan.registerDefault("hd_verify_keeper_only",false);
	ConfMan.registerDefault("hd_verify_piano_gameplay_only", false);
	ConfMan.registerDefault("hd_verify_appearance_only", false);
	ConfMan.registerDefault("hd_verify_supplies_only", false);
	ConfMan.registerDefault("hd_verify_poison_only", false);
	ConfMan.registerDefault("hd_verify_collar_only", false);
	ConfMan.registerDefault("hd_verify_balcony_only", false);
	ConfMan.registerDefault("hd_verify_armor_only", false);
	ConfMan.registerDefault("hd_verify_richard_only", false);
	ConfMan.registerDefault("hd_verify_richard_gameplay_only", false);
	ConfMan.registerDefault("hd_verify_gpu_only", false);
	ConfMan.registerDefault("hd_verify_cinematic_only", false);
	ConfMan.registerDefault("hd_verify_cinematic_playback", false);
	ConfMan.registerDefault("hd_cinematic_preview", "");
	ConfMan.registerDefault("hd_probe_inventory_preview", false);
	ConfMan.registerDefault("hd_probe_lightning_preview", false);
	ConfMan.registerDefault("hd_probe_widescreen", true);
	ConfMan.registerDefault("hd_custom_room", "");
	ConfMan.registerDefault("hd_custom_verify", false);
	ConfMan.registerDefault("hd_custom_capture", "");
	_wide = ConfMan.getBool("hd_probe_widescreen");
	if (!ConfMan.get("hd_custom_room").empty()) _wide = false;
	_stage = 1; _room = 6;
	_automaticCamera = true; _automaticMotion = true; _running = false;
	_noticeUntil = 0;
	_backdrops.reserve(12);
	_playerPosition.set(-100, 0.123f, 40);
	_playerYaw = float(M_PI);
	memset(_keys, 0, sizeof(_keys)); _knifeInput=KnifeInput(); _handgunReload=false;
	_occlusion = true;
	_showDepth = false;
	_showCollision = false;
	_showPlayer = true;
	_showTextures = true;
	_motionIndex = 0;
	_progress.startChris();
	_motionFrame = 0;
	_animate = true;
	_paused = false;
 _nativeRouteManager.range=1000; //4EF940: byte2C=0,float30=447A0000.
}

ProbeEngine::~ProbeEngine() {
	_residenceShelf.reset();
	_residenceEntrance.reset();
	_residenceBridge.reset();
	_residenceBees.reset();
	_residenceAqua.reset();
	_residencePlant.reset();
	_mansionReturn.reset();
	_undergroundCaves.reset();
	_laboratory.reset();
	_heliportEnding.reset();
	clearNativeEnemyBodies();
 _poolNative.reset();
	clearResidenceBookcases();
	endTitleScreen();
 clearLisaModels();if(_cabinNative)_cabinNative->retireWorldActors();_cabinNative.reset();retireNativePlayer();
	delete _sound;
	_background.free();
	_scene.free();
	_worldScene.free();
	_hallReflection.free();
}

bool ProbeEngine::hasFeature(EngineFeature feature) const {
	return feature == kSupportsReturnToLauncher;
}

bool ProbeEngine::openArchive(uint selection) {
	return openArchivePath(kArchives[selection]);
}

bool ProbeEngine::openArchivePath(const Common::String &pathName) {
	_file.close();
	_selected = 0;
	_archivePath = pathName;
	// Reset the index even if opening the next file fails.
	_archive = ArcIndex();
	const Common::Path path = ConfMan.getPath("path").join(_archivePath);
	if (!_file.open(Common::FSNode(path))) {
		_status = "Could not open " + _archivePath;
		warning("HD probe: %s", _status.c_str());
		return false;
	}
	if (!_archive.load(_file, _status)) {
		warning("HD probe: %s: %s", _archivePath.c_str(), _status.c_str());
		return false;
	}
	_status = Common::String::format("ARC v7: %u resources indexed", _archive.entries().size());
	debug("HD probe: %s: %s", _archivePath.c_str(), _status.c_str());
	return true;
}

bool ProbeEngine::verifyEntry(uint index) {
	Common::Array<byte> data;
	if (!_archive.readEntry(_file, index, data, _status)) {
		warning("HD probe: entry %u: %s", index, _status.c_str());
		return false;
	}
	Common::String signature;
	for (uint i = 0; i < MIN<uint>(data.size(), 12); ++i)
		signature += Common::String::format("%02x ", data[i]);
	_status = Common::String::format("Verified %u bytes; header: %s", data.size(), signature.c_str());
	debug("HD probe: %s [%08x]: %s", _archive.entries()[index].path.c_str(),
	      _archive.entries()[index].type, _status.c_str());
	return true;
}

bool ProbeEngine::loadRoom(uint stage, uint room, const Math::Vector3d *spawn, uint cut, float yaw, const ProgressState *progress,bool restoring,uint sourceContext) {
	if (residencePushOwnerBusy() || residenceBeesBusy() || residenceBathBusy() || poolBusy() || cabinRuntimeBusy() || playerScriptOwned() || cabinLedgeBusy() || kitchenBusy() || keeperUnsafe() || artRoomBusy() || diningStatueBusy() || diningClockBusy() || stage < 1 || stage > 9 || room > 255) return false;
	const Common::String name = Common::String::format("r%u%02x", stage, room);
	if (!openArchivePath(Common::String::format("nativePC/arc/room/st%02u/%s.arc", stage, name.c_str())))
		return false;
	Common::Array<RoomCamera> cameras;
	Common::Array<CameraRegion> regions;
	Common::Array<RoomDoor> doors;
	Common::Array<RoomEvent> events;
	Common::Array<RoomPickup> pickups;
	EnemySpawns enemySpawns;
	EnemyScene enemies;
 CrowScene crows;
	RouteGraph routes;
	Common::Array<GameMessage> messages;
	SceneMesh collision;
	Common::SharedPtr<RoomCollisionScene> roomCollision;
	if (!loadRoomCollision(_file,_archive,stage,room,roomCollision,_status)) return false;
	if (roomCollision->present[0]) collision=roomCollision->resources[0].mesh;
 SceneMesh residenceEnemyCollision;
 if(stage==4&&(room==0x07||room==0x0e||room==0x11)){
  //The native walking mesh must retain source category selection: player
  //200 and enemies100. In the Aqua Ring,40008200 walls exclude the player;
  //treating them as universal walls blocks the Control Room approach.
  const auto main=collision;collision.triangles.clear();residenceEnemyCollision=main;residenceEnemyCollision.triangles.clear();
  for(const auto&t:main.triangles){if(collisionAttributeMatches(0x200,t.collisionFlags))collision.triangles.push_back(t);if(collisionAttributeMatches(0x100,t.collisionFlags))residenceEnemyCollision.triangles.push_back(t);}
 }
	ThunderLight thunder;
	GraveyardScene graveyard;
	ArmorRoomScene armor;
	DarkRoomScene darkRoom;
	PianoScene piano;
	DiningClockScene diningClock;
 DiningStatueScene diningStatue;ArtRoomScene artRoom;CorridorScene corridor;
	RoomGeometryScene geometry;HallWindowRoom hallWindows;KeeperScene keeper;BathroomAmbushRoom bathroomAmbush;
	RoomWater residenceWater;
 const Common::Path waterGameRoot=ConfMan.getPath("path");
 if(!loadResidenceWater(_file,_archive,stage,room,roomWaterDrained(stage,room,(progress?*progress:_progress).campaign),residenceWater,_status,&waterGameRoot))return false;
	RoomFlames flames;
 DarkRoomLighting fireplace;fireplace.lit=(progress ? *progress : _progress).campaign.get(1,143);
	if(!loadRoomFlames(ConfMan.getPath("path"),stage,room,flames,_status))return false;
	Common::Array<StoryActor> storyActors;
	for (uint i = 0; i < _archive.entries().size(); ++i) {
		const ArcEntry &entry = _archive.entries()[i];
		if (entry.path == "scheduler\\filter\\" + name && entry.type == 0x4c0db839) {
			Common::Array<byte> data;
			if (!_archive.readEntry(_file,i,data,_status) || !decodeThunderLight(data,thunder,_status)) return false;
		} else if (entry.path == "room\\cci\\" + name) {
			Common::Array<byte> data;
			if (!_archive.readEntry(_file, i, data, _status) || !decodeCameras(data, cameras, _status)) return false;
		}
	}
	configureDoorCameraDepth(stage,room,progress ? *progress : _progress,cameras);
	if (cameras.empty() || cut >= cameras.size() || collision.vertices.empty()) {
		_status = "Required room camera/collision resource was not found";
		return false;
	}
	for (uint i = 0; i < _archive.entries().size(); ++i) {
		const ArcEntry &entry = _archive.entries()[i];
		if (entry.path == "room\\cch\\" + name) {
			Common::Array<byte> data;
			if (!_archive.readEntry(_file, i, data, _status) || !decodeOutsideCameraRegions(data,stage,room,cameras.size(),regions,_status)) return false;
		} else if (entry.path == "room\\adr\\" + name) {
			Common::Array<byte> data;
			if (!_archive.readEntry(_file, i, data, _status) || !decodeDoors(data, doors, _status)) return false;
		} else if (entry.path == "room\\aev\\" + name) {
			Common::Array<byte> data;
			if (!_archive.readEntry(_file,i,data,_status) || !decodeRoomEvents(data,events,_status)) return false;
		} else if (entry.path == "room\\ems\\" + name && entry.type==0x73e3831e) {
			Common::Array<byte> data;
			if (!_archive.readEntry(_file,i,data,_status) || !decodeEnemySpawns(data,enemySpawns,_status)) return false;
		} else if (entry.path == "room\\rtp\\" + name && entry.type==0x18e56339) {
			Common::Array<byte> data;
			if (!_archive.readEntry(_file,i,data,_status) || !decodeRouteGraph(data,routes,_status)) return false;
		}
	}
	if(stage==2 && room==0x0b){
  if(!configureFireplaceEvents(events,fireplace.lit,_status,(progress ? *progress : _progress).campaign.get(1,144),(progress ? *progress : _progress).campaign.get(3,466)) || cameras.size()!=6)return false;
  for(uint i=0;i<3;++i)if(memcmp(cameras[i].position,cameras[i+3].position,sizeof(cameras[i].position)) || memcmp(cameras[i].target,cameras[i+3].target,sizeof(cameras[i].target)) || cameras[i].fovY!=cameras[i+3].fovY || cameras[i].roll!=cameras[i+3].roll){_status="Study paired camera projections differ";return false;}
 }
 if(!configureCorridorDoors(stage,room,progress ? *progress : _progress,doors,_status))return false;
 if(stage==1 && room==3){
  const bool replacement=(progress ? *progress : _progress).campaign.get(1,16);
  cut=corridorDoorView(cut,replacement);
  for(auto &region:regions)region.cut=corridorDoorView(region.cut,replacement);
  if(cut>=cameras.size()){_status="Original corridor mapped view is absent";return false;}
 }
 // Elevator cab rooms (r200, r50d, r515) have no CCH switches and own fixed cut 0.
 if (regions.empty() && !(stage==2 && room==0) && !(stage==5 && (room==0x0d || room==0x15))) { _status = "Camera regions were not found"; return false; }
	CampaignRandom nextEnemyRandom=_campaignRandom;
 const auto &encounterProgress=progress ? *progress:_progress;
 const bool courtyardDogsPending=stage==3 && room==0 && !restoring && _stage==1 && _room==0x1b &&
  !encounterProgress.campaign.get(1,165) && (encounterProgress.campaign.get(3,219)||encounterProgress.campaign.get(3,335));
 if(stage==3 && room==0){if(events.size()<3||events[2].polygon.size()!=4){_status="Original courtyard dog area is absent";return false;}events[2].enabled=courtyardDogsPending;}
	if (!courtyardDogsPending && !prepareEnemies(stage,room,enemySpawns,encounterProgress,enemies,nextEnemyRandom)) return false;
 if(!prepareCrows(stage,room,enemySpawns,progress ? *progress : _progress,crows,nextEnemyRandom))return false;
	// Rooms such as r214 have generic item events but no room-specific GMD
	// archive. An existing archive must still parse; absence is not corruption.
	const Common::String messageArchive = Common::String::format("nativePC/arc/id/e_rom/text/eng/mes/mes_%s.arc",name.c_str());
	if (!events.empty() && Common::FSNode(ConfMan.getPath("path").join(messageArchive)).exists()) {
		// Some later rooms have only EventMes cinematic dialogue in their
		// archive (r304, for example). A missing optional RoomMes is valid;
		// an existing but malformed table must still refuse the room load.
		Common::File messageFile; ArcIndex messageIndex;
		if (!messageFile.open(Common::FSNode(ConfMan.getPath("path").join(messageArchive))) || !messageIndex.load(messageFile,_status)) return false;
		const Common::String roomText="id\\e_rom\\common\\text\\eng\\RoomMes_"+name+"_eng";
		for (uint i=0;i<messageIndex.entries().size();++i) {
			const auto &entry=messageIndex.entries()[i]; if (entry.path!=roomText) continue;
			Common::Array<byte> data;
			if (entry.type!=0x242bb29a || !messageIndex.readEntry(messageFile,i,data,_status) || !decodeMessages(data,messages,_status)) return false;
		}
	}
	if (_itemMessages.empty() && !loadMessages("nativePC/arc/id/e_rom/ingamecommon/ingamecommon_eng.arc",
	    "id\\e_rom\\common\\text\\eng\\ItemMes_eng",_itemMessages)) return false;
	if (_commonMessages.empty() && !loadMessages("nativePC/arc/id/e_rom/ingamecommon/ingamecommon_eng.arc",
	    "id\\e_rom\\common\\text\\eng\\cDoor_eng",_commonMessages)) return false;
	if (_saveMessages.empty() && !loadMessages("nativePC/arc/id/e_rom/common.arc",
	    "id\\e_rom\\common\\text\\eng\\saveload_mes_eng",_saveMessages)) return false;
	if (!loadInventoryArt() || !loadInventoryIcon(2) || !loadInventoryIcon(69) || !loadInventoryIcon(77)) return false;
	if (stage == 1 && room == 5) {
		if (events.empty() || !findMessage(messages,"picture") || !findMessage(messages,"emblem") || !findMessage(_itemMessages,"item0690") ||
		    !findMessage(_itemMessages,"item0691")) { _status = "Required dining interaction assets were not found"; return false; }
	}
	if (_playerMesh.vertices.empty() && !loadPlayer((progress ? *progress : _progress).activePlayerModel())) return false;

	if (!bindRoomPickups(stage,room,events,pickups,_status,(progress ? *progress : _progress).supplyDifficulty,(progress ? *progress : _progress).character)) return false;
 if(stage==1&&room==0)for(auto&pickup:pickups)if(pickup.item==78&&pickup.event==4&&pickup.collectedBit==128)pickup.collectedBit=medicalSerumPickupBit(progress?*progress:_progress);
 if(stage==3&&room==0x14&&!configureCabinWorldItemAreas(events,(progress?*progress:_progress).campaign,_status))return false;
 if(stage==2 && room==9)events[7].enabled=false; // Original4b0d40 disables the deleted drawer message.
	if (stage==2 && room==13 && !bindRichardBarrier(progress ? *progress : _progress,doors,events,_status)) return false;
	if (stage==2 && room==7) {
		// Retail disables ADR6 and routes AEV10 through event108 until the
		// repair is acknowledged. Native keeps its ADR reachable and applies
		// that callback in useDoor, including the broken-door refusal.
		if (doors.size()!=7 || doors[6].stage!=1 || doors[6].room!=10 || doors[6].key ||
		    events.size()<=10 || events[10].type || events[10].number!=1 || events[10].areaType!=17) {
			_status="Unsupported eastern stairwell door binding"; return false;
		}
		doors[6].enabled=true;
	}
	if (stage==2 && room==3 && !restoreCollarDrop(progress ? *progress : _progress,events,pickups)) return false;
	if(!appendInkRibbonPickups(stage,room,events,(progress ? *progress : _progress).supplyDifficulty,pickups,_status))return false;
	if (!loadPickupModels(pickups)) return false;
 if(stage==2 && room==11){Common::Array<RoomPickup> props;RoomPickup prop;prop.item=130;props.push_back(prop);if(!loadPickupModels(props))return false;}
 ArmoryScene armory;if(!loadArmory(_file,_archive,stage,room,progress ? *progress : _progress,armory,_status))return false;
 if(armory.loaded && !configureArmoryEvents(events,armory.mask,armory.solved,(progress ? *progress : _progress).campaign.get(3,322),false,_status))return false;
 GalleryScene gallery;if(!loadGallery(_file,_archive,stage,room,progress ? *progress : _progress,gallery,_status))return false;
 if(gallery.loaded){if(!configureGalleryEvents(events,gallery.opened,_status) || cameras.size()!=12)return false;for(uint cut:{4U,5U}){const auto &a=cameras[cut],&b=cameras[cut==4 ? 11:10];if(memcmp(a.position,b.position,sizeof(a.position)) || memcmp(a.target,b.target,sizeof(a.target)) || a.fovY!=b.fovY || a.roll!=b.roll){_status="Original gallery paired camera projections differ";return false;}}}
 Common::SharedPtr<YawnSceneState> yawn;
 if(stage==2 && (room==0x16 || (room==0x10 && !(progress ? *progress:_progress).character)) &&
  !loadNativeYawnScene(_file,_archive,enemySpawns,progress ? *progress:_progress,yawn,_status,(stage<<8)|room))return false;
 if(stage==2 && room==0x16){
  if(cameras.size()!=19){_status="Original library camera count differs";return false;}
  for(uint cut:{2U,3U,11U}){const auto &a=cameras[cut],&b=cameras[cut==2 ? 17:cut==3 ? 18:16];
   if(memcmp(a.position,b.position,sizeof(a.position)) || memcmp(a.target,b.target,sizeof(a.target)) || a.fovY!=b.fovY || a.roll!=b.roll){_status="Original library paired camera projections differ";return false;}
  }
  // Prepare the source constructors' resources before any event runs. These
  // are model-cache entries, not published pickups or inventory grants.
  Common::Array<RoomPickup> prepared;for(uint item:{34U,92U}){RoomPickup p;p.item=item;p.sourceFlags=item==92 ? 9:1;prepared.push_back(p);}
  if(!loadPickupModels(prepared))return false;
 }
 SpecimenScene specimen;if(!loadSpecimen(_file,_archive,ConfMan.getPath("path"),stage,room,specimen,_status))return false;
 if(specimen.loaded && !configureSpecimenEvents(events,progress ? *progress : _progress,_status))return false;
 TigerScene tiger;if(!loadTiger(_file,_archive,stage,room,progress ? *progress : _progress,tiger,_status))return false;
 if(tiger.loaded){if(!configureTigerEvents(events,progress ? *progress : _progress,_status))return false;Common::Array<RoomPickup> props;for(uint id:{73U,74U}){RoomPickup p;p.item=id;props.push_back(p);}if(!loadPickupModels(props))return false;}
 CrestTombsScene crestTombs;if(!loadCrestTombs(_file,_archive,ConfMan.getPath("path"),stage,room,progress ? *progress : _progress,crestTombs,_status))return false;
 if(crestTombs.loaded){if(!configureCrestTombs(events,progress ? *progress : _progress,_status))return false;for(uint item:{56U,57U,58U,59U,11U})if(!loadInventoryIcon(item))return false;}
 WindGateScene windGate;if(!loadWindGate(_file,_archive,stage,room,progress ? *progress : _progress,windGate,_status))return false;
 GreenhouseScene greenhouse;if(!loadGreenhouse(_file,_archive,stage,room,progress ? *progress : _progress,greenhouse,_status))return false;
 if(greenhouse.loaded && (!configureGreenhouseEvents(events,progress ? *progress : _progress,_status) || (_sound && !_sound->prepareGreenhouseAudio(_status))))return false;
 KitchenScene kitchen;
 if(stage==2 && room==0){
  if(doors.size()!=2 || doors[0].stage!=2 || doors[0].room!=0x1c || doors[1].stage!=2 || doors[1].room!=0x13){_status="Original elevator destinations differ";return false;}
  kitchen.loaded=true;kitchen.phase=100;kitchen.wait=20;kitchen.travelFromKitchen=_stage==2 && _room==0x1c;
  doors[0].enabled=doors[1].enabled=false;
 }
 if(stage==2 && room==0x1c){
  const auto &incoming=progress ? *progress:_progress;const bool fromLift=!restoring && _stage==2 && _room==0;
  if(!loadKitchenScene(_file,_archive,incoming,fromLift,kitchen,_status) || !initializeKitchenInsects(kitchen,*roomCollision,nextEnemyRandom))return false;
  if(doors.size()!=3 || events.size()!=12){_status="Original kitchen door/event profile differs";return false;}
  doors[2].enabled=kitchen.elevatorY<=0;events[2].enabled=kitchen.elevatorY>0;
  if(!kitchenEncounterDone(incoming)){events[1].polygon=doors[0].polygon;events[1].floor=doors[0].floor;events[1].height=doors[0].height;events[1].enabled=true;events[1].areaType=18;doors[0].enabled=false;}
 }
 ItemBoxScene boxScene;if(!loadItemBox(_file,_archive,stage,room,events,boxScene,_status))return false;
 FuelSupplyScene fuelScene;if(!loadFuelSupply(ConfMan.getPath("path"),stage,room,fuelScene,_status))return false;
 ShotgunRoomScene shotgunScene;if(!loadShotgunRoom(_file,_archive,stage,room,progress ? *progress : _progress,shotgunScene,_status))return false;
 if(shotgunScene.rack){Common::Array<RoomPickup> props;for(uint item:{6U,75U}){RoomPickup prop;prop.item=item;props.push_back(prop);}if(!loadPickupModels(props))return false;}
	if (!prepareGraveyard(stage,room,progress ? *progress : _progress,collision,graveyard,roomCollision.get())) return false;
 if(graveyard.loaded && !configureCryptMaskEvents(events,progress ? *progress : _progress,_status))return false;
	if (!prepareArmorRoom(stage,room,progress ? *progress : _progress,armor)) return false;
	if (!prepareRichardActors(stage,room,progress ? *progress : _progress,storyActors)) return false;
 if(stage==2&&room==14&&events.size()>2){
  const auto&p=progress?*progress:_progress;
  events[2].enabled=p.health&&p.campaign.get(1,41)&&p.campaign.get(1,42)&&p.campaign.get(0,36)&&!p.campaign.get(0,35);
  events[2].type=10;events[2].number=1; // Original event103 repeats RoomMes1.
 }

	if (stage==2 && room==15) {
		if (!loadDarkRoomScene(_file,_archive,progress ? *progress : _progress,darkRoom,_status) ||
		    !configureDarkRoomEvents(events,darkRoom.lighting.lit,_status)) return false;
		darkRoom.baseCollision=collision;
		if(!buildDarkRoomCollision(darkRoom,collision) || _motions.size()<=5 || _motions[3].frames!=34 || _motions[4].frames!=40 || _motions[5].frames!=42) { _status="Original shelf collision/push-motion profile differs";return false; }
		// Original paired resources share their CCI projection. Do not swap
		// backgrounds against mismatched camera coordinates.
		if (cameras.size()!=6) { _status="Dark-room cut pair count differs";return false; }
		for (uint i=0;i<3;++i) if (memcmp(cameras[i].position,cameras[i+3].position,sizeof(cameras[i].position)) ||
		    memcmp(cameras[i].target,cameras[i+3].target,sizeof(cameras[i].target)) || cameras[i].fovY!=cameras[i+3].fovY || cameras[i].roll!=cameras[i+3].roll) {
			_status="Dark-room paired cut projections differ";return false;
		}
	}
	if(stage==1 && room==5){
		for(uint id:{2U,9U,10U,11U,12U,13U}){const GameMessage *message=findMessageById(messages,id);Common::Array<Common::String> pages;
			if(!message || !diningClockPages(id,message->text,pages) || pages.empty()){_status="Original clock message profile differs";return false;}}
		if(!loadDiningClock(_file,_archive,progress ? *progress : _progress,diningClock,_status))return false;
		if(diningClock.goldVisible && events.size()>9)events[9].enabled=false;
		RoomPickup gold;gold.item=70;Common::Array<RoomPickup> props;props.push_back(gold);if(!loadPickupModels(props))return false;
	}
	if(stage==1 && room==9){
  if(!configureBathroomEvents(events,(progress ? *progress : _progress).campaign.get(1,37),_status) || cameras.size()!=41)return false;
  for(uint logical:{12U,13U})if(memcmp(cameras[logical].position,cameras[logical+4].position,sizeof(cameras[logical].position)) || memcmp(cameras[logical].target,cameras[logical+4].target,sizeof(cameras[logical].target)) || cameras[logical].fovY!=cameras[logical+4].fovY || cameras[logical].roll!=cameras[logical+4].roll){_status="Original bathtub paired projections differ";return false;}
 }
	if(!loadRoomGeometry(_file,_archive,stage,room,cameras.size(),geometry,_status,progress ? progress : &_progress))return false;
 if(stage==1 && room==9 && !(progress ? *progress : _progress).campaign.get(3,69)){
  if(!loadBathroomAmbushRoom(_file,_archive,collision,geometry,*roomCollision,bathroomAmbush,_status))return false;
  collision=bathroomAmbush.playerCollision;
 }
 if(stage==2 && room==4 && (!loadHallWindowRoom(_file,_archive,(progress ? *progress : _progress).campaign,collision,geometry,hallWindows,_status) || !buildHallWindowCollision(hallWindows,collision)))return false;
	if (armor.loaded) armor.baseCollision=collision;
	if(stage==1 && room==15){
		if(!loadPianoScene(_file,_archive,progress ? *progress : _progress,piano,_status))return false;
		piano.baseCollision=collision;if(!buildPianoCollision(piano,collision))return false;
		if(cameras.size()<9){_status="Original piano camera pairs are absent";return false;}
		for(const auto &pair:{Math::Vector2d(1,7),Math::Vector2d(6,8)}){const RoomCamera &a=cameras[uint(pair.getX())],&b=cameras[uint(pair.getY())];
			if(memcmp(a.position,b.position,sizeof(a.position)) || memcmp(a.target,b.target,sizeof(a.target)) || a.fovY!=b.fovY || a.roll!=b.roll){_status="Original piano paired projections differ";return false;}
		}
	}
 if(!loadCorridor(_file,_archive,stage,room,corridor,_status))return false;
 if(corridor.loaded){corridor.baseCollision=collision;if(!buildCorridorCollision(corridor,collision))return false;}
 if(stage==1 && room==14 && (!loadKeeperScene(_file,_archive,progress ? *progress : _progress,keeper,_status) || !configureKeeperEvents(events,progress ? *progress : _progress,keeper,_status)))return false;
 if(!loadArtRoom(_file,_archive,stage,room,artRoom,_status))return false;
 if(artRoom.loaded){artRoom.baseCollision=collision;if(!buildArtRoomCollision(artRoom,collision))return false;}
 if(!loadDiningStatue(_file,_archive,stage,room,progress ? *progress : _progress,diningStatue,_status))return false;
 if(diningStatue.loaded){diningStatue.baseCollision=collision;if(!buildDiningStatueCollision(diningStatue,collision))return false;}
 if(armory.loaded){armory.baseCollision=collision;if(!buildArmoryCollision(armory,collision))return false;}
 if(gallery.loaded){gallery.baseCollision=collision;if(!buildGalleryCollision(gallery,collision))return false;configureGalleryLights(gallery,geometry);}
 if(greenhouse.loaded){greenhouse.baseCollision=collision;if(!buildGreenhouseCollision(greenhouse,progress ? *progress : _progress,collision))return false;}
 Common::SharedPtr<RoofedPassageScene> roofed;
 if(!prepareRoofedPassage(stage,room,cut,enemySpawns,progress ? *progress : _progress,messages,events,doors,pickups,enemies,nextEnemyRandom,roofed,restoring))return false;
	Math::Vector3d position = spawn ? *spawn : Math::Vector3d(19, 200, 800);
	float ground;
	if (!floorHeight(collision, position.x(), position.z(), position.y(), 40, 40, ground)) {
		_status = "No walkable floor at the room spawn";
		return false;
	}
	position.y() = ground;
	if(stage==1 && room==9 && !configureBathroomDoors(doors,position,_status))return false;
 if(stage==1 && room==9 && (progress ? *progress:_progress).campaign.get(3,69))doors[1].enabled=doors[3].enabled=false;
	// Preserve the previous scene if the requested background is unavailable.
	const uint previousStage = _stage, previousRoom = _room;
	const uint previousCamera = _cameraIndex;
 const auto previousYawn=_yawnScene;const auto previousKitchen=_kitchen;
	const ThunderLight previousThunder=_thunder;
 const bool previousBathroom=_bathroomDrained;
	const Common::Array<RoomCamera> previousCameras = _cameras;
	const DarkRoomLighting previousFireplace=_fireplace;
 const float previousFireplaceMapClock=_fireplaceMapClock;const bool previousPendingMap=_pendingFireplaceMap,previousShowMap=_showFireplaceMap;
	const ShotgunRoomScene previousShotgun=_shotgunRoom;
	const GraveyardScene previousGraveyard=_graveyard;
	const DarkRoomScene previousDarkRoom=_darkRoom;
	const KeeperScene previousKeeper=_keeper;
	const RoomGeometryScene previousGeometry=_roomGeometry;const HallWindowRoom previousHallWindows=_hallWindows;const BathroomAmbushRoom previousBathroomAmbush=_bathroomAmbush;
	const ArmoryScene previousArmory=_armory;
	const GalleryScene previousGallery=_gallery;
	const TigerScene previousTiger=_tiger;
	const GreenhouseScene previousGreenhouse=_greenhouse;
 const CrestTombsScene previousCrestTombs=_crestTombs;
 const WindGateScene previousWindGate=_windGate;
	const PianoScene previousPiano=_piano;const DiningClockScene previousDiningClock=_diningClock;const DiningStatueScene previousStatue=_diningStatue;const CrowScene previousCrows=_crows;
	const auto restore = [&]() {
		const Common::String failure = _status;
		_stage = previousStage; _room = previousRoom; _thunder=previousThunder;_bathroomDrained=previousBathroom;_cameras = previousCameras;
  _yawnScene=previousYawn;_kitchen=previousKitchen;
		_fireplace=previousFireplace;_fireplaceMapClock=previousFireplaceMapClock;_pendingFireplaceMap=previousPendingMap;_showFireplaceMap=previousShowMap;_shotgunRoom=previousShotgun;_graveyard=previousGraveyard;_darkRoom=previousDarkRoom;_roomGeometry=previousGeometry;_keeper=previousKeeper;_hallWindows=previousHallWindows;_bathroomAmbush=previousBathroomAmbush;_armory=previousArmory;_gallery=previousGallery;_tiger=previousTiger;_greenhouse=previousGreenhouse;_crestTombs=previousCrestTombs;_windGate=previousWindGate;_piano=previousPiano;_diningClock=previousDiningClock;_diningStatue=previousStatue;_crows=previousCrows;
		if (!previousCameras.empty()) loadBackground(previousCamera);
		_status = failure;
		return false;
	};
	_stage = stage; _room = room; _kitchen=kitchen; _bathroomDrained=stage==1 && room==9 && (progress ? *progress : _progress).campaign.get(1,37); _pendingBathroomDrain=false; _fireplaceMapClock=0;_pendingFireplaceMap=_showFireplaceMap=false;_cameras = cameras;_shotgunRoom=shotgunScene;_fireplace=fireplace;_darkRoom=darkRoom;_roomGeometry=geometry;_keeper=keeper;_hallWindows=hallWindows;_bathroomAmbush=bathroomAmbush;_armory=armory;_gallery=gallery;_tiger=tiger;_greenhouse=greenhouse;_crestTombs=crestTombs;_windGate=windGate;_piano=piano;_diningClock=diningClock;_diningStatue=diningStatue;_crows=crows;
 _yawnScene=yawn;
	_graveyard=graveyard;
	_thunder=thunder;
	const uint view = keeperCameraCut(_keeper,_automaticCamera ? selectCamera(regions, position, cut) : cut);
	// Decode walking views during the room transition, not at camera boundaries.
	bool preload[256] = {};
	for (uint i = 0; i < regions.size(); ++i)
		if (regions[i].enabled) preload[regions[i].cut] = true;
	for (uint camera = 0; camera < cameras.size(); ++camera) {
  if(!(preload[camera] || (stage==2 && room==0x16)))continue;
  const uint source=sourceBackgroundCamera(camera);
  const auto path=Common::String::format("nativePC/arc/scr/st%02u/r%u%02x/r%u%02x%02u.arc",stage,stage,room,stage,room,source);
  // Prefetch is an optimization, not a second room-entry requirement.
  // Some installed CCH tables name cuts with no static SCR. Keep the actual
  // selected view mandatory below; do not invent a replacement projection.
  if(!Common::FSNode(ConfMan.getPath("path").join(path)).exists())continue;
  if(!loadBackground(camera))return restore();
	}
	if (!loadBackground(MIN<uint>(view, cameras.size() - 1))) {
		return restore();
	}
	const auto &incomingPlayer=progress ? *progress : _progress;
	if(_playerCharacter!=incomingPlayer.activePlayerModel()){
		// Character replacement is rare; keep the live player intact if any new
		// model, motion or selected weapon fails to load. Ordinary room entry
		// does not copy these large arrays.
		const auto before_playerCharacter=_playerCharacter;
		const auto before_playerMesh=_playerMesh;
		const auto before_playerMaterials=_playerMaterials;
		const auto before_playerTextures=_playerTextures;
		const auto before_bones=_bones;
		const auto before_motions=_motions;const auto before_knifeSignals=_knifeSignals,before_handgunSignals=_handgunSignals,before_shotgunSignals=_shotgunSignals;const uint before_nativePlayerSerial=_nativePlayerSerial;const auto before_playerChannels=_playerMotionChannels;const auto before_playerSignals=_playerCommonSignals;
		const auto before_offsetSignals=_playerOffsetSignals;const auto before_knifeChannels=_knifeMotionChannels,before_handgunChannels=_handgunMotionChannels,before_shotgunChannels=_shotgunMotionChannels;
		const auto before_pose=_pose;
		const auto before_playerBonePose=_playerBonePose;
		const auto before_playerJointRows=_playerJointRows;
		const auto before_motionIndex=_motionIndex;
		const auto before_motionFrame=_motionFrame;
		const auto before_motionBlend=_motionBlend;
		const auto before_knifeMesh=_knifeMesh;
		const auto before_knifeMaterials=_knifeMaterials;
		const auto before_knifeTextures=_knifeTextures;
		const auto before_knifeMotions=_knifeMotions;
		const auto before_handgunMesh=_handgunMesh;
		const auto before_handgunMaterials=_handgunMaterials;
		const auto before_handgunTextures=_handgunTextures;
		const auto before_handgunMotions=_handgunMotions;
		const auto before_magnum=_magnum;
		const auto before_activeWeaponBank=_activeWeaponBank;
		const auto before_shotgunMotions=_shotgunMotions;
		const auto before_shotgunWeaponMotions=_shotgunWeaponMotions;
		const auto before_shotgunModel=_shotgunModel;
		const auto before_shotgunRestPose=_shotgunRestPose;
		if(!loadPlayer(incomingPlayer.activePlayerModel()) || !selectWeaponBank(incomingPlayer.equippedWeapon)){
			_playerCharacter=before_playerCharacter;
			_playerMesh=before_playerMesh;
			_playerMaterials=before_playerMaterials;
			_playerTextures=before_playerTextures;
			_bones=before_bones;
			_motions=before_motions;_knifeSignals=before_knifeSignals;_handgunSignals=before_handgunSignals;_shotgunSignals=before_shotgunSignals;_nativePlayerSerial=before_nativePlayerSerial;_playerMotionChannels=before_playerChannels;_playerCommonSignals=before_playerSignals;
			_playerOffsetSignals=before_offsetSignals;_knifeMotionChannels=before_knifeChannels;_handgunMotionChannels=before_handgunChannels;_shotgunMotionChannels=before_shotgunChannels;
			_pose=before_pose;
			_playerBonePose=before_playerBonePose;
			_playerJointRows=before_playerJointRows;
			_motionIndex=before_motionIndex;
			_motionFrame=before_motionFrame;
			_motionBlend=before_motionBlend;
			_knifeMesh=before_knifeMesh;
			_knifeMaterials=before_knifeMaterials;
			_knifeTextures=before_knifeTextures;
			_knifeMotions=before_knifeMotions;
			_handgunMesh=before_handgunMesh;
			_handgunMaterials=before_handgunMaterials;
			_handgunTextures=before_handgunTextures;
			_handgunMotions=before_handgunMotions;
			_magnum=before_magnum;_activeWeaponBank=before_activeWeaponBank;
			_shotgunMotions=before_shotgunMotions;
			_shotgunWeaponMotions=before_shotgunWeaponMotions;
			_shotgunModel=before_shotgunModel;
			_shotgunRestPose=before_shotgunRestPose;
			return restore();
		}
	}else if(!selectWeaponBank(incomingPlayer.equippedWeapon))return restore();
	_collisionMesh = collision; _roomCollision=roomCollision; _cameraRegions = regions; _doors = doors; _residenceWater=residenceWater; _residenceEnemyCollision=residenceEnemyCollision;
	_graveyard=graveyard;
	_armorRoom=armor; _storyActors=storyActors;_artRoom=artRoom;_corridor=corridor;_pendingArtMap=false;
	_roofedPassage=roofed;
	_yawnScene=yawn;_specimen=specimen;_specimenNormal=BeeSceneState();_specimenPlayerPose.clear();_specimenRelease=SpecimenBeeReleaseState();_specimenBee=EnemyActor();_specimenDialog=_specimenAction=0;_specimenTime=_specimenPanelOffset=0;_specimenBeeVisible=false;
	_armory=armory;_gallery=gallery;_tiger=tiger;_greenhouse=greenhouse;_crestTombs=crestTombs;_windGate=windGate;_piano=piano;_diningClock=diningClock;_diningStatue=diningStatue;_crows=crows;
	if (_armorRoom.loaded) rebuildArmorCollision();
	_pendingRackTake=0;_pendingArmorTake=false; _pendingPianoEmblem=0; _armorInspectCut=-1;
	_enemySpawns=enemySpawns;
	_enemies=enemies; _campaignRandom=nextEnemyRandom;
 _corpseBurn=CorpseBurnAction();_burningBodies.clear();_corpseFireAssets.clear();
	_capture=FrontCaptureState(); _whistleClock=-1; _dogGraze=DogGraze();
	// Retail room entry creates a new actor with +0x1c84 initialized to zero.
	_progress.poisonClock=0;
	_roomRoutes=routes;
	_customRoom = false;
	const ProgressState &incoming=progress ? *progress : _progress;
 _courtyardDogsPending=courtyardDogsPending;
 _courtyardDogRetryAfter=0;
	_hallReturnPending=!incoming.character && stage==1 && room==6 && incoming.campaign.get(1,3) && !incoming.campaign.get(0,3);
	_medicalConversationPending=!incoming.character && stage==1 && room==0 && medicalEvent(incoming,true)==kMedicalIntroduction;
	_medicalAftermathPending=!incoming.character && stage==1 && room==0 && medicalEvent(incoming,true)==kMedicalAftermath;
	_thunder = thunder;
	_roomFlames=flames;
	// The storm clock continues across connected mansion rooms. Do not
	// discard a clap queued by a flash just before entering a doorway.
	if(!roomHasThunder(previousStage,previousRoom) || !roomHasThunder(stage,room)){
		_thunderSerial=_lightningClock.strikes();_thunderSoundMs=-1;
	}
	for(uint &wait:_enemyVocalMs)wait=10000;
	_jewelryButtons=0;_jewelryQuestion=-1;_staticRaster.clear();_itemBoxScene=boxScene;_fuelSupplyScene=fuelScene;_pendingFuelRefill=-1;_events = events; _pickups = pickups; _pickupGlints.timeMs=0; _roomMessages = messages; _combineSource = -1;
	_residenceShelf.reset();_residenceEntrance.reset();_residenceBridge.reset();_residenceBees.reset();_residenceAqua.reset();_residencePlant.reset();_mansionReturn.reset();_undergroundCaves.reset();_laboratory.reset();clearLisaModels();if(!clearNativeEnemyBodies()||!clearResidenceBookcases())return false;if(_cabinNative&&!_cabinNative->retireWorldActors())return false;_nativePlayerReferences.clear();_nativeHitAdmission=LisaHitAdmissionManager();_nativeHitAdmission.bound=_nativeHitAdmission.present=true;_cabinNative.reset();if(stage==3&&room==0x14)_cabinNative.reset(new CabinNativeOwner(*this));
	_dialogPages.clear(); _cabinMapPhase=0; _cabinMapItem=_cabinMapBit=0; _cabinMapEvent=~0U; _cabinLedge=CabinLedge(); _pendingKennethFilm=false; _pendingPickup = false; _pendingUseItem = 0; _pendingWorldPickup = -1; _inventoryOpen = false;
	_pendingTypewriter = false; _pendingSlotAction = false; _saveMenuMode = kSaveMenuNone;
	_pendingDoor = _pendingFragileDoor = -1; _pendingEastDoorRepair = false; _pendingDiscardKey = 0; _discardAfterMessage = 0; _boxOpen = false;
	_itemTransform=0; _itemTransformFrame=0; _lastBookNotice=false; _searchedPickup=_searchedReturnCut=-1; _searchedTimer=0;
	_examineOpen=false; _pendingExamineItem=0; _bookRead=0; _readingFileId=-1; _bookPickupReturnCut=-1; _filesOpen=false; _fileReturnMode=1;_mapOpen=false;
	_playerPosition = position; _spawnPosition = position;
	_playerYaw = yaw; _spawnYaw = yaw;
	_roomMode = true;
	memset(_keys, 0, sizeof(_keys)); _knifeInput=KnifeInput(); _handgunReload=false; _running = false;
	_motionIndex = 0; _motionFrame = 0; _animate = true; _paused = false;
	_playerDamage=PlayerDamageState(); _knife=KnifeState(); _knifeInput=KnifeInput(); _handgunReload=false; _knifePose.clear();
	_handgun=HandgunState(); _handgunPose.clear(); _handgunReload=false;
 _magnum.reloading=false;_magnum.reloadFrame=0;_magnum.reloadClock=0;
	const bool wasGameOver=_gameOver.active;_gameOver=GameOverState();_gameOverRetryAfter=0;
	updatePose();
 if(!bindNativePlayer())return false;
 _poolNative.reset();
 if(stage==3&&room==1){_poolNative.reset(new PoolNativeOwner(*this));if(!_poolNative->load(incoming,sourceContext)||!loadBackground(_cameraIndex))return false;}
 if(stage==3&&room==2){_poolNative.reset(new PoolNativeOwner(*this));if(!_poolNative->loadWaterfall(incoming,sourceContext)||!loadBackground(_cameraIndex))return false;}
 if(_cabinNative&&!_cabinNative->initializeWorldActors(incoming))return false;
	if (_sound && _sound->ready()) {
		if(wasGameOver)_sound->pause(_focusPaused || _gameMenuOpen);
		_sound->stopShelfCue();
		if (!_sound->selectPlayer(incoming.character,_audioStatus) || !_sound->enterRoom(stage,room,_audioStatus)) warning("HD audio: %s",_audioStatus.c_str());
		else {
			_audioStatus.clear();
   _sound->updateCryptEnvironment(_cameraIndex,0);
			if(stage==2 && room==0x0b && fireplace.lit && !_sound->fireplaceLoop(true))warning("HD study: fireplace crackling failed");
			if(stage==1 && room==15 && incoming.campaign.get(0,70) && !_sound->pianoMusic(incoming.campaign.get(0,74) ? 2 : 1,_audioStatus))warning("HD piano music: %s",_audioStatus.c_str());
		}
	}
 _residenceBath.reset();
 if(stage==4&&room==0){_residenceEntrance.reset(new Residence400Owner(*this));if(!_residenceEntrance->load(incoming)){_residenceEntrance.reset();clearResidenceBookcases();return false;}}
 if(stage==4&&room==2){_residenceBath.reset(new ResidenceBathOwner(*this));if(!_residenceBath->load(incoming)){_residenceBath.reset();return false;}}
 if(stage==4&&(room==5||room==8)){_residenceBees.reset(new ResidenceBeesOwner(*this));if(!_residenceBees->load(incoming)){_residenceBees.reset();return false;}}
 if(stage==4&&room==6){_residenceShelf.reset(new ResidenceShelfOwner(*this));if(!_residenceShelf->load(incoming)){_residenceShelf.reset();clearResidenceBookcases();return false;}}
 if(stage==4&&room==0x0d){_residenceBridge.reset(new Residence40dOwner(*this));if(!_residenceBridge->load(incoming,previousStage,previousRoom,restoring)){_residenceBridge.reset();clearResidenceBookcases();return false;}}
 if(stage==4&&(room==0x07||room==0x0e||room==0x10||room==0x11||room==0x12)){_residenceAqua.reset(new ResidenceAquaOwner(*this));if(!_residenceAqua->load(incoming)){_residenceAqua.reset();return false;}}
 if(stage==4&&(room==0x01||room==0x04||room==0x09||room==0x0a||room==0x0b||room==0x0c||room==0x0f)){_residencePlant.reset(new ResidencePlantOwner(*this));if(!_residencePlant->load(incoming)){_residencePlant.reset();clearResidenceBookcases();return false;}}
 if(MansionReturnOwner::handlesRoom(stage,room)){_mansionReturn.reset(new MansionReturnOwner(*this));if(!_mansionReturn->load(incoming)){_mansionReturn.reset();return false;}}
 if(UndergroundCavesOwner::handlesRoom(stage,room)){_undergroundCaves.reset(new UndergroundCavesOwner(*this));if(!_undergroundCaves->load(incoming)){_undergroundCaves.reset();return false;}}
 if(stage==5){_laboratory.reset(new LaboratoryOwner(*this));if(!_laboratory->load(incoming)){_laboratory.reset();return false;}}
 if(!_heliportEnding)_heliportEnding.reset(new HeliportEndingOwner(*this));
 if(!incoming.campaign.get(1,215))_heliportEnding->resetSession();
 if(!_heliportEnding->load(incoming))return false;
 if(_yawnScene){const ProgressState retained=_progress;_progress=incoming;const bool initialized=beginYawnRoom();_progress=retained;if(!initialized)return false;}
 if(_specimen.loaded && incoming.campaign.get(1,79) && !incoming.campaign.get(2,262)){
  const ProgressState retained=_progress;_progress=incoming;const bool initialized=beginSpecimenBeeNormal();_progress=retained;if(!initialized)return false;
 }
	// Ordinary doors supply an enemy/progress snapshot too. Record every
	// successful entry, after all fallible room/background loads commit.
	_mapData.visit(_progress.campaign,stage,room,_playerPosition.y(),&_mapRoomContext,true);
 if(_kitchen.returningElevator){_progress.campaign.set(1,43);_kitchen.returningElevator=false;}
	debug("HD navigation: %s loaded: %u cameras, %u camera regions, %u doors; spawn (%.2f, %.2f, %.2f)",
		name.c_str(), cameras.size(), regions.size(), doors.size(), position.x(), position.y(), position.z());
	return true;
}

void ProbeEngine::useDoor(int confirmedFragileDoor,int scenarioDoor) {
 if(residencePushOwnerBusy() || residenceBeesBusy() || residenceBathBusy() || poolBusy() || cabinRuntimeBusy() || playerScriptOwned() || cabinLedgeBusy())return;
 if(kitchenBusy() || corpseBurnBusy() || keeperUnsafe())return;
	if (!_dialogPages.empty()) return;
	if (_capture.active() && _capture.playerHeld) return;
 if(!_customRoom && _graveyard.loaded && _graveyard.gateClosed){_notice="The crypt gate is closed.";_noticeUntil=_system->getMillis()+4000;return;}
	if (graveyardOpening() || (pianoBusy() || diningClockBusy() || diningStatueBusy())) return;
	if (crestTombsBusy() || windGateBusy() || specimenBusy() || yawnBusy() || roofedPassageBusy() || armoryBusy() || galleryBusy() || crestTombsBusy() || windGateBusy() || tigerBusy() || greenhouseBusy() || shotgunBusy() || fireplaceBusy())return;
	if (shotgunUnsafe()) { const GameMessage *locked=findMessageById(_roomMessages,0);Common::String text;
		if(facingDoor(_doors,_playerPosition,_playerYaw)>=0 && locked && doorMessageText(locked->text,text) && showMessage(text) && _sound)_sound->roomCue(0x25);return; }
	if (armorUnsafe()) { _notice="The trap blocks the passage."; _noticeUntil=_system->getMillis()+3000; return; }
	// Source r311 event107 queues ADR1 from gate AEV4 (4f21d0);
 // its examination area is outside the generic 55-unit ADR probe.
 const int index = scenarioDoor>=0 ? (scenarioDoor<int(_doors.size())&&_doors[scenarioDoor].enabled?scenarioDoor:-1):_windGate.loaded && _events.size()==8 && canReachEvent(_events[3],_playerPosition,_playerYaw) ? 1:facingDoor(_doors, _playerPosition, _playerYaw);
	if (confirmedFragileDoor >= 0 && index != confirmedFragileDoor) return;
	if (index < 0) {
		_notice = "Move into a doorway to use it.";
	} else {
		if(_windGate.loaded && index==1 && !_progress.campaign.get(1,76)){const auto *text=findMessageById(_roomMessages,4);if(text)showMessage(text->text);return;}
		const RoomDoor door = _doors[index]; // Loading replaces the door array.
		const uint sourceStage = _stage, sourceRoom = _room;
		const EastDoorAction knob = eastDoorAction(sourceStage,sourceRoom,door.stage,door.room,_progress);
		if (knob != kEastDoorOrdinary && !(knob == kEastDoorWarning && confirmedFragileDoor == index)) {
			const uint messageId = knob == kEastDoorWarning ? 8 : knob == kEastDoorBroken ? 9 : 10;
			const GameMessage *message = findMessageById(_roomMessages,messageId);
			if (message && showMessage(message->text,knob == kEastDoorWarning)) {
				if (knob == kEastDoorWarning) _pendingFragileDoor = index;
				if (knob == kEastDoorRepair) _pendingEastDoorRepair = true;
				if (knob == kEastDoorBroken) {
					_progress.campaign.set(4,14,false);
					_progress.campaign.set(4,240); // Original message's F command.
				}
			} else { _notice = "The door's original message could not be read."; _noticeUntil = _system->getMillis()+4000; }
			return;
		}
		if(sourceStage==1 && sourceRoom==15 && index==0 && !pianoExit()){_notice=_status;return;}
		const DoorDecision decision = _itemRules.door(door.key,door.page,_progress);
		ProgressState departure=_progress;rememberRoomEnemies(departure);
		const auto enterDestination=[&](){
   // The bathroom's two ADRs transfer within the live r109 scene. A
   // full room replacement would respawn/erase its dormant or pursuing
   // zombie and reset the ambush/door owners on every bathroom crossing.
   if(sourceStage!=1 || sourceRoom!=9 || door.stage!=1 || door.room!=9 || (index!=1 && index!=3))return loadRoom(door.stage,door.room,&door.destination,door.cut,door.yaw,&departure,false,(sourceStage<<8)|sourceRoom);
   auto doors=_doors;float ground;
   if(!configureBathroomDoors(doors,door.destination,_status) || !floorHeight(_collisionMesh,door.destination.x(),door.destination.z(),door.destination.y(),40,40,ground))return false;
   const uint previousCut=_cameraIndex;const auto previousPosition=_playerPosition;const float previousYaw=_playerYaw;
   if(!loadBackground(door.cut))return false;
   _playerPosition=door.destination;_playerPosition.y()=ground;_playerYaw=door.yaw;
   if(!updatePose()){_playerPosition=previousPosition;_playerYaw=previousYaw;loadBackground(previousCut);return false;}
   _doors=doors;memset(_keys,0,sizeof(_keys));_running=false;_cameraPan.reset();
   return true;
  };
  const bool rescueReturn=departure.rescuePlayer.active&&sourceStage==2&&sourceRoom==13&&door.stage==2&&door.room==14&&departure.inventory.count(78);
  if(rescueReturn){if(!restoreRebeccaRescuePlayer(departure,false))return;departure.campaign.set(0,36);}
		if(door.stage==1 && door.room==3)recordCorridorDoorEntry(sourceStage,sourceRoom,departure);
		// r207 event104/105 records opening the supply-room door (bank1/150).
		// Its r208 zombie exists only after this source gate on Normal/Hard.
		const bool supplyDoor=sourceStage==2 && door.stage==2 &&
			((sourceRoom==7 && door.room==8) || (sourceRoom==8 && door.room==7));
		if(supplyDoor)departure.campaign.set(1,150);
		if (knob == kEastDoorWarning && !recordEastDoorPassage(departure)) return;
		if (decision.action == kDoorLocked) {
			if (!decision.message || !showDoorMessage(decision.message)) _notice = "The door is locked.";
			debug("HD door: locked: code %u, unlock bank 4 bit %u",door.key&0x7f,door.page);
		} else if (decision.action == kDoorConfirmSmallKey) {
			if (showDoorMessage(39,true)) _pendingDoor = index;
		} else if (decision.action == kDoorUnlock) {
			unlockDoor(index);
		} else if (scenarioDoor<0 && !ConfMan.getBool("hd_probe_headless") && !playDoorTransition(sourceStage,sourceRoom,door.stage,door.room)) {
			_notice = "Transition could not be played: " + _status;
		} else if (!enterDestination()) {
			_notice = "Door destination could not be loaded: " + _status;
		} else {
			if(rescueReturn)_progress=departure;
			// Commit wear only after the destination and transition succeed.
			if(_stage==1 && _room==3)_progress.campaign.set(1,1,departure.campaign.get(1,1));
			if (knob == kEastDoorWarning) {
				_progress.campaign.set(1,355,departure.campaign.get(1,355));
				_progress.campaign.set(1,356,departure.campaign.get(1,356));
				_progress.campaign.set(4,14);
			}
			if(supplyDoor)_progress.campaign.set(1,150);
			_progress.openingZombie=departure.openingZombie;
			memcpy(_progress.alertedZombies,departure.alertedZombies,sizeof(_progress.alertedZombies));
			if(departure.openingZombie.present && !departure.openingZombie.health)_progress.campaign.set(2,18);
			// cRoom100 departure4a1290 clears the per-visit conversation flag.
			if (sourceStage==1 && sourceRoom==0) _progress.campaign.set(0,77,false);
			if(sourceStage==1 && sourceRoom==15 && _progress.inventory.count(70))_progress.campaign.set(0,75);
			if (scenarioDoor<0 && _sound && ConfMan.getBool("hd_probe_headless")) _sound->door(sourceStage,sourceRoom,door.stage,door.room);
			_notice = Common::String::format("Entered r%u%02x", _stage, _room);
		}
	}
	_noticeUntil = _system->getMillis() + 4000;
}

bool ProbeEngine::loadItemRules() {
	Common::File file;
	if (!file.open(Common::FSNode(ConfMan.getPath("path").join("bhd.exe"))) || file.size() > 32*1024*1024 ||
	    Common::computeStreamMD5AsString(file) != "3299a153bf5279f24624a98a0cb1d23b") {
		_status = "Recovered item rules currently require the verified September-2026 executable"; return false;
	}
	file.seek(0); Common::Array<byte> image; image.resize(file.size());
	if (file.read(image.data(),image.size()) != image.size() || !decodeMapData(image,_mapData,_status) || !decodeInventoryPulse(image,_inventoryPulseData,_status) || !decodeItemRules(image,_itemRules,_status) || !initializeRuntimeItemRules(_itemRules,_status)) return false;
	debug("HD item rules: loaded %u definition slots from the fingerprinted original executable",_itemRules.items.size());
	return true;
}

bool ProbeEngine::loadPlayer(uint character) {
	if(character>1&&character!=3){_status="Unsupported player";return false;}
	const Common::String player=Common::String::format("pl%02u",character);
 // The installed Rebecca pl03 archive contains her model and the original
 // pl01 common/offset banks. Weapon resources use the same pl01 bank family.
 const uint motionCharacter=character==3?1:character;
 const Common::String motionPlayer=Common::String::format("pl%02u",motionCharacter);
	Common::File file;
	ArcIndex archive;
	if (!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/pl/"+player+".arc")))) {
		_status = "Could not open player archive";
		return false;
	}
	if (!archive.load(file, _status))
		return false;
	SceneMesh mesh;
	Common::Array<PlayerBone> bones;
	for (uint i = 0; i < archive.entries().size(); ++i) {
		if (archive.entries()[i].path == "model\\pl\\"+player+"\\"+player && archive.entries()[i].type == 0x58a15856) {
			Common::Array<byte> data;
			Common::Array<uint> groups;groups.push_back(0);groups.push_back(10);groups.push_back(30);
			if (!archive.readEntry(file, i, data, _status) || !decodePlayerMesh(data, mesh, _status,&groups) || !decodeSkeleton(data, bones, _status))
				return false;
			break;
		}
	}
	if (mesh.vertices.empty()) {
		_status = "Player mesh resource was not found";
		return false;
	}
	Common::Array<SceneMaterial> materials;
	Common::Array<SceneTexture> textures;
	if (!loadModelMaterials(file,archive,"model\\pl\\"+player+"\\"+player,mesh.materialNames,materials,textures,_status)) return false;
	Common::Array<MotionClip> motions;
 Common::Array<MotionChannelResource> channels;
 Common::Array<Common::Array<EnemyModel::Signal> > commonSignals;
	for (uint i = 0; i < archive.entries().size(); ++i) {
		if (archive.entries()[i].path != "motion\\pl\\"+motionPlayer+"\\"+motionPlayer+"_0cmn") continue;
		Common::Array<byte> data;
		if (!archive.readEntry(file, i, data, _status) || !decodeMotions(data, motions, _status) || !decodeMotionChannelResources(data,channels,_status))
			return false;
		break;
	}
 for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="motseq\\pl\\"+motionPlayer+"\\"+motionPlayer+"_0cmn"){Common::Array<byte> data;if(!archive.readEntry(file,i,data,_status) || !decodeEnemySignals(data,commonSignals,_status))return false;break;}
 if(commonSignals.size()<=26){_status="Original player common MSL is absent";return false;}
	if (motions.empty() || !motions[0].frames) {
		_status = "Player common motion resource was not found";
		return false;
	}
	// Original offset bank contains paired capture/release/death motions.
	// Preserve its actual 0x100 IDs alongside common and weapon banks.
	Common::Array<MotionClip> offsets;
 Common::Array<MotionChannelResource> offsetChannels;Common::Array<Common::Array<EnemyModel::Signal> > offsetSignals;
	for (uint i=0;i<archive.entries().size();++i) {
		const ArcEntry &entry=archive.entries()[i];
		if (entry.path!="motion\\pl\\"+motionPlayer+"\\"+motionPlayer+"_1ofs" || entry.type!=0x76820d81) continue;
		Common::Array<byte> data;
		if (!archive.readEntry(file,i,data,_status) || !decodeMotions(data,offsets,_status) || !decodeMotionChannelResources(data,offsetChannels,_status)) return false;
		break;
	}
 for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="motseq\\pl\\"+motionPlayer+"\\"+motionPlayer+"_1ofs"){Common::Array<byte> data;if(!archive.readEntry(file,i,data,_status) || !decodeEnemySignals(data,offsetSignals,_status))return false;break;}
	if(offsetChannels.size()!=offsets.size() || offsetSignals.empty()){_status="Original player offset motion descriptors/signals are absent";return false;}
	if (offsets.size()>256 || offsets.size()<=0x4e || motions.size()>0x100) { _status="Player capture motion bank is absent or overlaps common motions"; return false; }
	for (uint c=0x44;c<=0x4e;++c) if (!offsets[c].frames) { _status="Required original capture motion is empty"; return false; }
	motions.resize(0x100+offsets.size());
	for (uint c=0;c<offsets.size();++c) motions[0x100+c]=offsets[c];
	channels.resize(0x100+offsetChannels.size());for(uint c=0;c<offsetChannels.size();++c)channels[0x100+c]=offsetChannels[c];
	debug("HD capture assets: %u original player offset motions at bank0x100",offsets.size());
	const SceneMesh oldKnife=_knifeMesh;const auto oldKnifeMaterials=_knifeMaterials;const auto oldKnifeTextures=_knifeTextures;const auto oldKnifeMotions=_knifeMotions;const auto oldKnifeSignals=_knifeSignals;const auto oldKnifeChannels=_knifeMotionChannels;const uint oldWeaponBank=_activeWeaponBank;
	if (!loadKnife(motions,motionCharacter)) return false;
	if (!loadHandgun(motionCharacter)) {_knifeMesh=oldKnife;_knifeMaterials=oldKnifeMaterials;_knifeTextures=oldKnifeTextures;_knifeMotions=oldKnifeMotions;_knifeSignals=oldKnifeSignals;_knifeMotionChannels=oldKnifeChannels;_activeWeaponBank=oldWeaponBank;return false;}
	channels.resize(0x200+_knifeMotionChannels.size());for(uint c=0;c<_knifeMotionChannels.size();++c)channels[0x200+c]=_knifeMotionChannels[c];
	_magnum=MagnumResources();_playerCharacter=character;_nativePlayerSerial=++_beeLifetimeSerial;_shotgunMotions.clear();_shotgunSignals.clear();_shotgunMotionChannels.clear();_motionBlend=LocomotionBlend();
	_playerMesh = mesh;
	_playerMaterials = materials;
	_playerTextures = textures;
	_bones = bones;
	_motions = motions;_playerMotionChannels=channels;_playerCommonSignals=commonSignals;_playerOffsetSignals=offsetSignals;
	_motionIndex = 0; _motionFrame = 0;
	debug("HD room: player bind mesh decoded: %u vertices, %u triangles", mesh.vertices.size(), mesh.triangles.size());
	debug("HD room: player materials decoded: %u bindings, %u unique albedo textures", materials.size(), textures.size());
	debug("HD room: player animation decoded: %u bones, %u motion slots", bones.size(), motions.size());
	return updatePose();
}

bool ProbeEngine::updatePose() {
 if(playerScriptOwned())return publishPlayerScript();
	if (_motionBlend.target!=int(_motionIndex)) _motionBlend=LocomotionBlend();
	const MotionClip *previous=_motionBlend.weight() && uint(_motionBlend.previous)<_motions.size() ? &_motions[_motionBlend.previous] : nullptr;
	if (posePlayer(_playerMesh, _bones, &_motions[_motionIndex], _motionFrame, _pose, _status,false,&_playerBonePose,previous,_motionBlend.frame,_motionBlend.weight())) {
		// The preview does not yet run the original support-foot constraints.
		// Keep ordinary locomotion soles above the actor's collision support
		// plane. Move joints with the skin, leaving world/camera/collision data
		// unchanged. Captures, attacks, cinematic and shelf poses keep their
		// authored root transforms.
		if (isPlayerLocomotion(_motionIndex)) {
			float lowest=0;
			for (const auto &v:_pose) lowest=MIN(lowest,v.y());
			if (lowest<0) {
				for (auto &v:_pose) v.y()-=lowest;
				for (auto &joint:_playerBonePose) { Math::Vector3d p=joint.getPosition();p.y()-=lowest;joint.setPosition(p); }
			}
		}
		if (_playerMesh.streams && prepareModelJointRows(*_playerMesh.streams,_playerBonePose,_playerJointRows,_status)) {_nativePlayer.home10C0=_playerPosition;_nativePlayer.bodyFlags1440|=0x40;return publishNativePlayerNormalWorld();}
	}
	if (!_playerMesh.streams) _status="Player has no original joint-matrix source";
	_roomStatus = _status;
	_animate = false;
	return false;
}

void ProbeEngine::changeMotion(int direction) {
	for (uint i = 0; i < _motions.size(); ++i) {
		_motionIndex = (_motionIndex + _motions.size() + direction) % _motions.size();
		if (_motions[_motionIndex].frames) break;
	}
	_motionFrame = 0;
	_animate = true;
	updatePose();
}

uint ProbeEngine::sourceBackgroundCamera(uint camera)const{
 uint mapped=_stage==1 && _room==0x17 && _gallery.loaded ? galleryScreen(camera,_gallery.opened):_stage==1 && _room==9 ? bathroomScreen(camera,_bathroomDrained) : _stage==2 && _room==0x0b ? fireplaceScreen(camera,_fireplace.lit) : _stage==2 && _room==15 && _darkRoom.loaded ? darkRoomScreen(camera,_darkRoom.lighting.lit) : _stage==1 && _room==15 && _piano.loaded ? pianoScreen(camera,_piano.passageOpen) : poolSourceCut(yawnSourceCut(camera));
 if(!_customRoom && _residenceAqua)mapped=_residenceAqua->mapCamera(mapped);
 if(!_customRoom && _mansionReturn)mapped=_mansionReturn->mapCamera(mapped);
 if(!_customRoom && _undergroundCaves)mapped=_undergroundCaves->mapCamera(mapped);
 return mapped;
}
bool ProbeEngine::loadBackground(uint camera) {
 if(!_customRoom && _stage==1 && _room==14)camera=keeperCameraCut(_keeper,camera);
 if(!_customRoom && _residenceEntrance)camera=_residenceEntrance->mapCamera(camera);
 if(!_customRoom && _residenceAqua){const uint m=_residenceAqua->mapCamera(camera);if(m<_cameras.size())camera=m;}
 if(!_customRoom && _mansionReturn){const uint m=_mansionReturn->mapCamera(camera);if(m<_cameras.size())camera=m;}
 if(!_customRoom && _undergroundCaves){const uint m=_undergroundCaves->mapCamera(camera);if(m<_cameras.size())camera=m;}
	if (_customRoom) {
		if (camera > 1 || (camera == 1 && _customData.alternateRgba.empty())) return false;
		const Common::Array<byte> &rgba = camera ? _customData.alternateRgba : _customData.rgba;
		const Common::Array<float> &srcDepth = camera ? _customData.alternateDepth : _customData.depth;
		if (!_background.getPixels() || _background.w != int(kSceneWidth) || _background.h != int(kSceneHeight)) {
			_background.free();
			_background.create(kSceneWidth, kSceneHeight, Graphics::PixelFormat::createFormatRGBA32());
		}
		if (rgba.size() == kScenePixels * 4 && srcDepth.size() == kScenePixels) {
			for (uint row = 0; row < kSceneHeight; ++row)
				memcpy(_background.getBasePtr(0, row), rgba.data() + row * kScenePitch, kScenePitch);
			_roomDepth = srcDepth;
		} else {
			Graphics::Surface srcSurface;
			srcSurface.init(800, 600, 3200, const_cast<byte *>(rgba.data()), Graphics::PixelFormat::createFormatRGBA32());
			Graphics::Surface *scaled = srcSurface.scale(kSceneWidth, kSceneHeight, true);
			_background.copyFrom(*scaled);
			scaled->free();
			delete scaled;
			_roomDepth.resize(kScenePixels);
			for (uint y = 0; y < kSceneHeight; ++y) {
				const uint sy = MIN(599U, uint((y + 0.5f) * 600 / kSceneHeight));
				for (uint x = 0; x < kSceneWidth; ++x) {
					const uint sx = MIN(799U, uint((x + 0.5f) * 800 / kSceneWidth));
					_roomDepth[y * kSceneWidth + x] = srcDepth[sy * 800 + sx];
				}
			}
		}
		_cameraIndex = camera; _cameraPan.reset();
		debug("HD custom camera: %s cut %u at (%.1f,%.1f)",_customData.name.c_str(),camera,_playerPosition.x(),_playerPosition.z());
		return true;
	}
	if (camera >= _cameras.size()) {
		_status = "Room camera index out of range";
		return false;
	}
	const uint sourceCamera=sourceBackgroundCamera(camera);
	for (uint i = 0; i < _backdrops.size(); ++i) {
		const BackdropCache &cached = _backdrops[i];
		if (cached.stage != _stage || cached.room != _room || cached.camera != sourceCamera || cached.bakedObjects != _roomGeometry.bakedObjects || cached.geometryKey!=roomGeometryBackdropKey(_roomGeometry)) continue;
		if (!_background.getPixels() || _background.w != int(kSceneWidth) || _background.h != int(kSceneHeight)) {
			_background.free();
			_background.create(kSceneWidth, kSceneHeight, Graphics::PixelFormat::createFormatRGBA32());
		}
		for (uint row = 0; row < kSceneHeight; ++row)
			memcpy(_background.getBasePtr(0, row), cached.pixels.data() + row * kScenePitch, kScenePitch);
		_roomDepth = cached.depth;
		_hallFloor = cached.hallFloor;
		_lightningBackdrop = cached.lightning;
		_cutScreen = cached.screen;
		_sourceWidth = cached.width; _sourceHeight = cached.height; _cameraIndex = camera;
		_cameraPan.reset();
		_status = Common::String::format("r%u%02x cut %02u - %u x %u background", _stage, _room, camera, _sourceWidth, _sourceHeight);
		_roomStatus = _status;
		return true;
	}
	const Common::String relative = Common::String::format("nativePC/arc/scr/st%02u/r%u%02x/r%u%02x%02u.arc", _stage, _stage, _room, _stage, _room, sourceCamera);
	Common::File file;
	ArcIndex archive;
	if (!file.open(Common::FSNode(ConfMan.getPath("path").join(relative)))) {
		_status = "Could not open " + relative;
		return false;
	}
	if (!archive.load(file, _status))
		return false;
	const Common::String name = Common::String::format("scr\\st%02u\\r%u%02x\\r%u%02x%02u_000_BM_NOMIP", _stage, _stage, _room, _stage, _room, sourceCamera);
	const Common::String depthName = Common::String::format("scr\\st%02u\\r%u%02x\\r%u%02x%02u_000_z", _stage, _stage, _room, _stage, _room, sourceCamera);
	Common::Array<byte> lightningPixels;
	uint lightningWidth = 0, lightningHeight = 0;
	CutScreenParams screenParams;
	bool foundScreen = false;
	const Common::String cutName = Common::String::format("scr\\st%02u\\r%u%02x\\r%u%02x%02u", _stage,_stage,_room,_stage,_room,sourceCamera);
	for (uint i = 0; i < archive.entries().size(); ++i) {
		if (archive.entries()[i].path != cutName || archive.entries()[i].type != 0x3ada2f17) continue;
		Common::Array<byte> data;
		if (!archive.readEntry(file,i,data,_status) || !decodeCutScreenParams(data,screenParams,_status)) return false;
		foundScreen = true; break;
	}
	if (!foundScreen) { _status = "Cut screen parameters were not found"; return false; }
	if (!screenParams.layers) {
		const bool geometry=_stage==1 && (_room==0x12 || _room==0x0b) && _roomGeometry.loaded;
		if(!geometry && screenParams.mirrorModel){_status="Unsupported realtime mirror-model room";return false;}
		if(!geometry && (_stage!=1 || _room!=0x0b || !_graveyard.loaded || _graveyard.crypt.mesh.vertices.empty())) {
			_status="Realtime room architecture is not supported for this cut";return false;
		}
		if(!_background.getPixels() || _background.w!=int(kSceneWidth) || _background.h!=int(kSceneHeight)){_background.free();_background.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());}
		_background.fillRect(_background.getRect(),_background.format.RGBToColor(0,0,0));
		_roomDepth.resize(kScenePixels);for(float &value:_roomDepth)value=1;
		if(geometry){if(!renderRoomGeometryBackdrop(_roomGeometry,camera,_cameras[camera],_background,_roomDepth,_status))return false;}
		else if(!renderGraveyardBackdrop(camera)){_status="Could not render filtered crypt scenery";return false;}
		_cameraIndex=camera;_cutScreen=screenParams;_cameraPan.reset();_sourceWidth=kSceneWidth;_sourceHeight=kSceneHeight;_lightningBackdrop.clear();
		_hallFloor=HallFloor();
		BackdropCache cached;cached.stage=_stage;cached.room=_room;cached.camera=sourceCamera;cached.width=kSceneWidth;cached.height=kSceneHeight;
		cached.screen=screenParams;cached.depth=_roomDepth;cached.pixels.resize(kScenePixels*4);
		for(uint y=0;y<kSceneHeight;++y)memcpy(cached.pixels.data()+y*kScenePitch,_background.getBasePtr(0,y),kScenePitch);
		if(_backdrops.size()>=12)_backdrops.remove_at(0);_backdrops.push_back(cached);
		_status=Common::String::format("r%u%02x cut %02u - original realtime room geometry",_stage,_room,camera);_roomStatus=_status;
		debug("HD room: %s",_status.c_str());return true;
	}
	// Only rooms with an authored thunder controller use the final colour
	// layer for lightning. Other multi-layer puzzle/cinematic art stays separate.
	const int flashLayer=_thunder.enabled ? roomLightningLayer(_stage,_room,screenParams.layers) : -1;
	if (flashLayer>=0) {
		const Common::String flashName = cutName + Common::String::format("_%03u_BM_NOMIP",flashLayer);
		for (uint i = 0; i < archive.entries().size(); ++i) {
			if (archive.entries()[i].path != flashName || archive.entries()[i].type != 0x241f5deb) continue;
			Common::Array<byte> data;
			Graphics::Surface texture;
			if (!archive.readEntry(file,i,data,_status) || !decodeTexture(data,texture,_status)) return false;
			lightningWidth = texture.w; lightningHeight = texture.h;
			lightningPixels.resize(kScenePixels*4);
			if (texture.w == int(kSceneWidth) && texture.h == int(kSceneHeight)) {
				for (uint y = 0; y < kSceneHeight; ++y) memcpy(lightningPixels.data()+y*kScenePitch,texture.getBasePtr(0,y),kScenePitch);
				texture.free();
			} else {
				Graphics::Surface *scaled = texture.scale(kSceneWidth,kSceneHeight,true);
				texture.free();
				for (uint y = 0; y < kSceneHeight; ++y) memcpy(lightningPixels.data()+y*kScenePitch,scaled->getBasePtr(0,y),kScenePitch);
				scaled->free(); delete scaled;
			}
			break;
		}
		if (lightningPixels.empty()) { _status = "Original lightning layer was not found"; return false; }
	}
	DepthTexture depth;
	for (uint i = 0; i < archive.entries().size(); ++i) {
		if (archive.entries()[i].path != depthName)
			continue;
		Common::Array<byte> data;
		if (!archive.readEntry(file, i, data, _status) || !decodeRoomDepthTexture(data,_stage,_room,sourceCamera,depth,_status))
			return false;
		if (depth.uncoveredSamples)
			debug("HD room: cut %02u: %u negative-infinity depth samples treated as uncovered", camera, depth.uncoveredSamples);
		if (depth.beyondFarSamples)
			debug("HD room: cut %02u: %u finite depth samples beyond the far plane retained",camera,depth.beyondFarSamples);
		break;
	}
	if (depth.values.empty()) {
		_status = "Background depth resource was not found";
		return false;
	}
	for (uint i = 0; i < archive.entries().size(); ++i) {
		if (archive.entries()[i].path != name || archive.entries()[i].type != 0x241f5deb)
			continue;
		Common::Array<byte> data;
		Graphics::Surface texture;
		if (!archive.readEntry(file, i, data, _status) || !decodeTexture(data, texture, _status))
			return false;
		if (depth.width != uint(texture.w) || depth.height != uint(texture.h) ||
		    (!lightningPixels.empty() && (lightningWidth != uint(texture.w) || lightningHeight != uint(texture.h)))) {
			texture.free();
			_status = "Background and depth dimensions differ";
			return false;
		}
		_sourceWidth = texture.w;
		_sourceHeight = texture.h;
		if (texture.w == int(kSceneWidth) && texture.h == int(kSceneHeight)) {
			if (!_background.getPixels() || _background.w != int(kSceneWidth) || _background.h != int(kSceneHeight) || _background.format != texture.format) {
				_background.free();
				_background.create(kSceneWidth, kSceneHeight, texture.format);
			}
			for (uint y = 0; y < kSceneHeight; ++y)
				memcpy(_background.getBasePtr(0, y), texture.getBasePtr(0, y), kScenePitch);
			texture.free();
		} else {
			Graphics::Surface *scaled = texture.scale(kSceneWidth, kSceneHeight, true);
			texture.free();
			_background.copyFrom(*scaled);
			scaled->free();
			delete scaled;
		}
		_roomDepth.resize(kScenePixels);
		if (depth.width == kSceneWidth && depth.height == kSceneHeight) {
			for (uint p = 0; p < kScenePixels; ++p) {
				const float value = depth.values[p];
				_roomDepth[p] = value == 0 ? 1 : value;
			}
		} else {
			for (uint y = 0; y < kSceneHeight; ++y) {
				const uint sy = MIN(depth.height - 1, uint((y + 0.5f) * depth.height / kSceneHeight));
				for (uint x = 0; x < kSceneWidth; ++x) {
					const uint sx = MIN(depth.width - 1, uint((x + 0.5f) * depth.width / kSceneWidth));
					const float value = depth.values[sy * depth.width + sx];
					_roomDepth[y * kSceneWidth + x] = value == 0 ? 1 : value;
				}
			}
		}
		if(_roomGeometry.bakedObjects){
   // Keep restored closed doors in both cached endpoints of the flash.
   if(!lightningPixels.empty()){
    Graphics::Surface peak;peak.create(kSceneWidth,kSceneHeight,_background.format);for(uint y=0;y<kSceneHeight;++y)memcpy(peak.getBasePtr(0,y),lightningPixels.data()+y*kScenePitch,kScenePitch);
    auto peakDepth=_roomDepth;ActorFlash flash;flash.direction=_thunder.direction(sourceCamera);flash.color=_thunder.colorAt(sourceCamera);flash.strength=roomLightningLightsActors(_stage,_room,sourceCamera) ? 1 : 0;
    const bool ok=compositeRoomGeometryBackdrop(_roomGeometry,sourceCamera,_cameras[camera],peak,peakDepth,_status,&flash);
    if(ok)for(uint y=0;y<kSceneHeight;++y)memcpy(lightningPixels.data()+y*kScenePitch,peak.getBasePtr(0,y),kScenePitch);peak.free();if(!ok)return false;
   }
   if(!compositeRoomGeometryBackdrop(_roomGeometry,sourceCamera,_cameras[camera],_background,_roomDepth,_status))return false;
  }
		HallFloor hallFloor;
		if(_stage==1 && _room==6 && !prepareHallFloor(_file,_archive,file,archive,camera,_cameras[camera],_roomDepth,hallFloor,_status))return false;
		_hallFloor=hallFloor;
		if(hallFloor.active)debug("HD hall floor: cut%u, %u receiver pixels, baked depth %.8f + %.8f*native, original mirror alpha%.3f",camera,hallFloor.corrected,hallFloor.depthOffset,hallFloor.depthScale,hallFloor.alpha);
		_cameraIndex = camera;
		_cutScreen = screenParams;
		_cameraPan.reset();
		BackdropCache cached;
		cached.stage = _stage; cached.room = _room; cached.camera = sourceCamera;cached.bakedObjects=_roomGeometry.bakedObjects;cached.geometryKey=roomGeometryBackdropKey(_roomGeometry);
		cached.width = _sourceWidth; cached.height = _sourceHeight;
		cached.screen = screenParams;
		cached.depth = _roomDepth;
		cached.hallFloor = _hallFloor;
		cached.lightning = lightningPixels;
		_lightningBackdrop = lightningPixels;
		cached.pixels.resize(kScenePixels * 4);
		for (uint row = 0; row < kSceneHeight; ++row)
			memcpy(cached.pixels.data() + row * kScenePitch, _background.getBasePtr(0, row), kScenePitch);
		if (_backdrops.size() >= 12) _backdrops.remove_at(0);
		_backdrops.push_back(cached);
		_status = Common::String::format("r%u%02x cut %02u - %u x %u background", _stage, _room, camera, _sourceWidth, _sourceHeight);
		_roomStatus = _status;
		debug("HD room: %s; FOV %.4f", _status.c_str(), _cameras[camera].fovY);
		return true;
	}
	_status = "Expected background texture was not found in " + relative;
	return false;
}

bool ProbeEngine::updatePlayer(uint32 elapsed) {
	//Actual player69DE60/69E010 gates bit0, independently of room taskbit5
	//and the generic enemy actor post gatebit1.
	if((_nativeControl.word30|_nativeControl.word34)&1)return false;
	if(crestTombsBusy() || _gameOver.active || _searchedPickup>=0 || !roofedPassagePlayerUpdate())return false;
 // The weapon child owns its88-frame cylinder animation. Jill's player
 // reload is74 frames and either player can release at70; keep the child clock.
 if(_progress.equippedWeapon==11 && _magnum.reloading && !_paused && !_focusPaused && !_gameMenuOpen && !_mapOpen && _roomMode && !_boxOpen && !_inventoryOpen && !_examineOpen && !_filesOpen && _saveMenuMode==kSaveMenuNone && _dialogPages.empty()){
  _magnum.reloadClock+=MIN<uint32>(elapsed,100)*30;
  while(_magnum.reloadClock>=1000){_magnum.reloadClock-=1000;_magnum.reloadFrame+=1;
   if(_magnum.reloadFrame>=_magnum.weaponMotions[2].frames){_magnum.reloading=false;_magnum.reloadFrame=0;_magnum.reloadClock=0;break;}}
 }
	bool damaged=false;
	if (!_paused && !residenceBathBusy() && !kitchenBusy() && !keeperBusy() && !_doorTransition.active() && !graveyardOpening() && !armorBusy() && !shotgunBusy() && !darkRoomBusy() && !fireplaceBusy() && !(pianoBusy() || diningClockBusy() || diningStatueBusy()) && !_hallReturnPending && !_medicalAftermathPending && !_medicalConversationPending && !_focusPaused && _roomMode &&
	    !_boxOpen && !_inventoryOpen && !_examineOpen && !_filesOpen && _saveMenuMode==kSaveMenuNone && _dialogPages.empty())
	{
		if(!_customRoom && _roomGeometry.loaded && !_roomGeometry.bakedObjects && elapsed){_roomGeometry.frame+=MIN<uint32>(elapsed,100)*.03f;damaged=true;}
		damaged |= updateDogGraze();
		damaged|=applyCaptureDamage(_capture,_progress,_campaignRandom);
		bool poison=false; advancePoison(_progress,MIN<uint32>(elapsed,100)*0.03f,false,_campaignRandom,poison); damaged|=poison;
	}
	const bool burned=updateCorpseBurn(elapsed);
	const bool changed=corpseBurnBusy() ? false : updatePlayerControl(elapsed);
	if(!_customRoom && _roomMode && !_inventoryOpen && !_focusPaused && !_gameMenuOpen && !_paused)
		_mapData.visit(_progress.campaign,_stage,_room,_playerPosition.y(),&_mapRoomContext);
	return changed || damaged || burned;
}
bool ProbeEngine::updatePlayerControl(uint32 elapsed) {
 if(_paused||_mapOpen)return false;
 if(residenceBathBusy() || poolBusy())return false;
 if(playerScriptOwned())return advancePlayerScript(elapsed);
 if(cabinControlsLocked())return false;
 if(cabinLedgeBusy())return updateCabinLedge(elapsed);
	if(kitchenBusy() || corpseBurnBusy() || keeperBusy() || artRoomBusy())return false;
	if(_gameMenuOpen)return false;
	if (residenceBeesBusy() || crestTombsBusy() || windGateBusy() || kitchenBusy() || _searchedPickup>=0 || _doorTransition.active() || graveyardOpening() || armorBusy() || specimenBusy() || yawnBusy() || roofedPassageBusy() || armoryBusy() || galleryBusy() || crestTombsBusy() || windGateBusy() || tigerBusy() || greenhouseBusy() || shotgunBusy() || darkRoomBusy() || fireplaceBusy() || (pianoBusy() || diningClockBusy() || diningStatueBusy()) || _hallReturnPending || _medicalAftermathPending || _medicalConversationPending) return false;
	if (_focusPaused || !_roomMode || _boxOpen || _inventoryOpen || _examineOpen || _filesOpen || _saveMenuMode != kSaveMenuNone || !_dialogPages.empty()) return false;
	advanceDogResponse(_dogGraze,_playerDamage,elapsed);
	if (_capture.active() && _capture.playerHeld) {if(elapsed&&!_paused)publishNativePlayerClass(5,0);return false;}
	if (_playerDamage.reaction>=0 || !_progress.health) {
		cancelShelfPush();
		bool changed=updatePlayerDamage(elapsed);
  if(elapsed&&!_paused)publishNativePlayerClass(_playerDamage.reaction>=0?2:1,0);
		if (_automaticCamera && !_customRoom) {
			const int cut=keeperCameraCut(_keeper,selectCamera(_cameraRegions,_playerPosition,_cameraIndex));
			if (cut!=int(_cameraIndex)) changed|=loadBackground(cut);
		}
		return changed;
	}
	_playerDamage.invulnerability=MAX(0.0f,_playerDamage.invulnerability-MIN<uint32>(elapsed,100)*0.03f);
	bool shelfChanged=false;
	if(updatePlayerShelf(elapsed,shelfChanged)){
  if(elapsed&&!_paused){const bool active=_armory.pushing.active()||_corridor.pushing.active()||_artRoom.pushing.active()||_darkRoom.pushing.active()||_piano.pushing.active()||_diningStatue.pushing.active();publishNativePlayerClass(1,active?7:0);}
  return shelfChanged;
 }
	const uint bank=firearmItem(_progress.equippedWeapon) ? _progress.equippedWeapon:2;
	if (_activeWeaponBank!=bank) {
		if (!selectWeaponBank(bank)) return false;
		_handgun=HandgunState(); _knife=KnifeState(); _knifePose.clear(); _handgunPose.clear(); _motionIndex=0; _motionFrame=0;
	}
	if (_handgun.phase!=HandgunState::kLowered || (_knifeInput.ready && firearmItem(_progress.equippedWeapon))) { _motionBlend=LocomotionBlend(); return updatePlayerHandgun(elapsed); }
	if (_knife.phase!=KnifeState::kLowered || (_knifeInput.ready && (_progress.equippedWeapon==1 || _progress.equippedWeapon==2))) { _motionBlend=LocomotionBlend(); return updatePlayerKnife(elapsed); }
	const float seconds = MIN<uint32>(elapsed, 100) * 0.001f;
	const float forward = float(_keys[0]) - float(_keys[1]);
	const float turn = float(_keys[3] || _keys[5]) - float(_keys[2] || _keys[4]);
	// Positive Y rotation turns left in the right-handed room coordinates.
	_playerYaw -= turn * seconds * 2;
	while (_playerYaw > float(M_PI)) _playerYaw -= float(2 * M_PI);
	while (_playerYaw < -float(M_PI)) _playerYaw += float(2 * M_PI);
	const uint motion = playerLocomotionMotion(_progress.health,_progress.maxHealth,_progress.poisonFlags,int(forward),_running);
	const float start = motion == _motionIndex ? _motionFrame : 0;
	Math::Vector3d translation; float nextFrame = start;
	if (forward && motion < _motions.size())
		loopedRootTranslation(_motions[motion],start,seconds*30,translation,nextFrame);
	const float sine=sinf(_playerYaw), cosine=cosf(_playerYaw);
	bool moved = false;
	if (forward) moved = moveInRoom(_collisionMesh, _playerPosition,
		Math::Vector3d(translation.x()*cosine+translation.z()*sine,0,translation.z()*cosine-translation.x()*sine));
	bool changed = moved || turn != 0;
	if (_automaticMotion) {
		const uint desired = moved ? motion : turn ? playerTurningMotion(_progress.health,_progress.maxHealth,_progress.poisonFlags,int(turn)) : playerLocomotionMotion(_progress.health,_progress.maxHealth,_progress.poisonFlags,0,false);
		if (desired < _motions.size() && _motionIndex != desired) {
			_motionBlend.begin(_motionIndex,_motionFrame,desired);
			_motionIndex = desired; _motionFrame = 0; _animate = true; changed = true;
			updatePose();
		}
	}
	if (_animate && !_paused && elapsed && !_motions.empty()) {
		_motionBlend.advance(_motions,MIN<uint32>(elapsed,100));
		const float next = playbackFrame(_motions[_motionIndex], _motionFrame + seconds * 30);
		if (_sound && (moved || turn) && _automaticMotion) _sound->footsteps(_motionIndex,_motionFrame,next,_motions[_motionIndex].frames,next < _motionFrame,_playerPosition,_activeWeaponBank);
		if (next != _motionFrame) { _motionFrame = next; updatePose(); changed = true; }
	}
	if(elapsed&&!_paused)publishNativePlayerClass(1,moved?(forward<0?3:_running?2:1):0);
	if (_customRoom) {
		const uint cut = selectCustomCamera(_customData,_playerPosition,_cameraIndex);
		if (cut != _cameraIndex) { changed |= loadBackground(cut); }
	} else if (_automaticCamera) {
		const int cut = keeperCameraCut(_keeper,selectCamera(_cameraRegions, _playerPosition, _cameraIndex));
		if (cut != int(_cameraIndex)) {
			if (!loadBackground(cut)) { _notice = _status; _noticeUntil = _system->getMillis() + 4000; }
			changed = true;
		}
	}
	return changed;
}

bool ProbeEngine::updateCameraPan(uint32 elapsed) {
 if(_residenceBath&&_residenceBath->cropLocked())return _cameraPan.sourceOffset(_residenceBath->cropY(),_wide);
	if (residenceBeesBusy() || crestTombsBusy() || windGateBusy() || kitchenBusy() || _searchedPickup>=0 || _doorTransition.active() || graveyardOpening() || armorBusy() || specimenBusy() || yawnBusy() || roofedPassageBusy() || armoryBusy() || galleryBusy() || crestTombsBusy() || windGateBusy() || tigerBusy() || greenhouseBusy() || shotgunBusy() || darkRoomBusy() || fireplaceBusy() || (pianoBusy() || diningClockBusy() || diningStatueBusy()) || _hallReturnPending || _medicalAftermathPending || _medicalConversationPending) return false;
	if (_focusPaused || !_roomMode || _boxOpen || _inventoryOpen || _saveMenuMode != kSaveMenuNone || !_dialogPages.empty() || _cameras.empty()) return false;
	ProjectedPoint anchor;
	// Follow a stable torso-height world point, not the animated idle pose.
	if (!RoomProjection(_cameras[_cameraIndex],kSceneWidth,kSceneHeight).project(_playerPosition+Math::Vector3d(0,90,0),anchor)) return false;
	return _cameraPan.update(anchor.y,elapsed,_wide,_cutScreen);
}

void ProbeEngine::draw() {
	Graphics::Surface *screen = _system->lockScreen();
	const uint32 black = screen->format.RGBToColor(15, 18, 22);
	const uint32 white = screen->format.RGBToColor(210, 216, 220);
	const uint32 green = screen->format.RGBToColor(115, 218, 170);
	screen->fillRect(screen->getRect(), black);
	const float uiScale = screen->w / 800.0f;
	const auto sc = [&](int v) -> int { return int(roundf(v * uiScale)); };
	const Graphics::Font *font = (screen->w >= 1200 && _hudFont.loaded()) ? (const Graphics::Font *)&_hudFont : FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);
	if (_doorTransition.active() && DoorTransition::frame(_doorTransition.timeMs()).doorView) {
		if (!_scene.getPixels() || _scene.w != int(kSceneWidth) || _scene.h != int(kSceneHeight) || _scene.format != screen->format) { _scene.free(); _scene.create(kSceneWidth,kSceneHeight,screen->format); }
		_doorArt.draw(_scene,DoorTransition::frame(_doorTransition.timeMs()));
		cropScene(_scene,*screen,_wide ? kWidePanCenter : 0);
		_system->unlockScreen(); _system->updateScreen(); return;
	}
	if(_gameMenuOpen){drawGameMenu(*screen);drawSaveMenu(*screen);drawDialog(*screen);_system->unlockScreen();_system->updateScreen();return;}
	if(_mapOpen && !_gameMenuOpen){drawMap(*screen);_system->unlockScreen();_system->updateScreen();return;}
	if(_inventoryOpen && !_gameMenuOpen && !_examineOpen && !_filesOpen && _saveMenuMode==kSaveMenuNone){
		drawInventory(*screen);_system->unlockScreen();_system->updateScreen();return;
	}
	if (_roomMode && !_cameras.empty() && _background.getPixels()) {
		if (!_scene.getPixels() || _scene.w != int(kSceneWidth) || _scene.h != int(kSceneHeight) || _scene.format != screen->format) {
			_scene.free(); _scene.create(kSceneWidth,kSceneHeight,screen->format);
		}
		_scene.copyRectToSurface(_background, 0, 0, _background.getRect());
		ActorFlash flash;
		if(!_customRoom && !_roomGeometry.lights.empty()){
			flash.roomLights=&_roomGeometry;
			flash.roomCut=_stage==2 && _room==0x0b ? fireplaceScreen(_cameraIndex,_fireplace.lit) : _stage==2 && _room==15 && _darkRoom.loaded ? darkRoomScreen(_cameraIndex,_darkRoom.lighting.lit) :
				_stage==1 && _room==15 && _piano.loaded ? pianoScreen(_cameraIndex,_piano.passageOpen) : _stage==1 && _room==9 ? bathroomScreen(_cameraIndex,_bathroomDrained) : yawnSourceCut(_cameraIndex);
		}
		if (_customRoom) {
			const float distance = (_playerPosition+Math::Vector3d(0,90,0)-_customData.lampPosition).length();
			const float warm = MAX(0.0f,1-distance/_customData.lampRadius);
			flash.baseColor = _customData.ambient+_customData.lampColor*(warm*warm);
		}
		if (_thunder.enabled && yawnWeatherActive() && !_lightningBackdrop.empty()) {
			const byte level = _holdLightning ? 255 : _lightningClock.level();
			if (level) blendLightning(_scene,_background,_lightningBackdrop,level);
			const uint sourceCut=_stage==2 && _room==11 ? fireplaceScreen(_cameraIndex,_fireplace.lit) : _stage==1 && _room==9 ? bathroomScreen(_cameraIndex,_bathroomDrained) : yawnSourceCut(_cameraIndex);
			flash.strength = !yawnWeatherSuppressed() && roomLightningLightsActors(_stage,_room,sourceCut) ? level/255.0f : 0;
			flash.direction = _thunder.direction(sourceCut);
			flash.color = _thunder.colorAt(sourceCut);
		}
		if (_showDepth) {
			for (uint y = 0; y < kSceneHeight; ++y) {
				for (uint x = 0; x < kSceneWidth; ++x) {
					const byte shade = byte(CLIP((1 - _roomDepth[y * kSceneWidth + x]) * 3000, 0.0f, 255.0f));
					WRITE_UINT32(_scene.getBasePtr(x, y), _scene.format.RGBToColor(shade, shade, shade));
				}
			}
		}
		// Realtime forest scenery has no baked image pass. Raster it once at
		// the output resolution, then supersample the characters over its
		// actual depth, just as for the mansion's native-resolution backdrops.
		// The actor quality setting must not quadruple all50 moving forest
		// models and the environmental puzzle props on every gameplay frame.
		const bool nativeForest=!_customRoom && _stage==3 && _room==0x11 && _roomGeometry.loaded;
		Common::Array<float> baseDepth;
		if(nativeForest){
			baseDepth=_roomDepth;if(!_occlusion)for(auto &z:baseDepth)z=1;
			RoomProjection sceneryProjection(_cameras[_cameraIndex],_scene.w,_scene.h);sceneryProjection.setLinearSampling(true);
			renderRoomGeometry(_roomGeometry,_cameraIndex,true,_scene,sceneryProjection,baseDepth,_status,&flash,6);
			drawWindGate(_scene,sceneryProjection,baseDepth,flash);
		}
		const bool supersample=ConfMan.getBool("hd_actor_supersampling") && beginWorldSupersampling(_scene,nativeForest ? baseDepth:_roomDepth,_worldScene,_worldDepth,nativeForest || _occlusion);
		Graphics::Surface &world=supersample ? _worldScene : _scene;
		RoomProjection projection(_cameras[_cameraIndex],world.w,world.h); projection.setLinearSampling(true);
		if (!supersample && !nativeForest) {
			baseDepth=_roomDepth;
			if (!_occlusion) for (auto &z:baseDepth) z=1;
		}
		Common::Array<float> &depthBuffer=supersample ? _worldDepth : baseDepth;
		if(!_customRoom && _stage==1 && _room==6)drawHallReflection(world,flash);
		if(!nativeForest && !_customRoom && _roomGeometry.loaded && !(_stage==1 && _room==0x0b && _cutScreen.layers))renderRoomGeometry(_roomGeometry,yawnSourceCut(_cameraIndex),true,world,projection,depthBuffer,_status,&flash);
		drawGraveyard(world,projection,depthBuffer,flash);
		drawArmorRoom(world,projection,depthBuffer,flash);
		drawShotgunRoom(world,projection,depthBuffer,flash);
  drawFireplaceMount(world,projection,depthBuffer,flash);
		drawDarkRoom(world,projection,depthBuffer,flash);
		drawPiano(world,projection,depthBuffer,flash);
		drawDiningClock(world,projection,depthBuffer,flash);
  drawCorridorCabinets(world,projection,depthBuffer,flash,kCabinetOpaque);
  drawKeeperRoom(world,projection,depthBuffer,flash);
  drawArtRoom(world,projection,depthBuffer,flash);
  drawArmory(world,projection,depthBuffer,flash);
  drawGallery(world,projection,depthBuffer,flash);
  drawSpecimen(world,projection,depthBuffer,flash);
  drawYawn(world,projection,depthBuffer,flash);
  drawRoofedPassage(world,projection,depthBuffer,flash);
  drawLisaModels(world,projection,depthBuffer,flash);
  drawTiger(world,projection,depthBuffer,flash);
  drawCrestTombs(world,projection,depthBuffer,flash);
  if(!nativeForest)drawWindGate(world,projection,depthBuffer,flash);
  drawPool(world,projection,depthBuffer,flash);
  drawResidenceBookcases(world,projection,depthBuffer,flash);
  drawGreenhouse(world,projection,depthBuffer,flash);
  drawDiningStatue(world,projection,depthBuffer,flash);
		drawWorldItemBox(world,projection,depthBuffer,flash);
  drawKitchen(world,projection,depthBuffer,flash);
		drawFuelSupply(world,projection,depthBuffer,flash);
		drawPickups(world,projection,depthBuffer,flash);
		drawEnemies(world,projection,depthBuffer,flash);
  drawResidenceRooms(world,projection,depthBuffer,flash);
  drawCrows(world,projection,depthBuffer,flash);
		drawStoryActors(world,projection,depthBuffer,flash);
		if (_showPlayer && !(_crestTombs.loaded && (_crestTombs.dialog || crestTombsBusy())) && !(_windGate.loaded && (_windGate.dialog || windGateBusy())) && roofedPassagePlayerVisible() && !yawnPlayerOwned() && !(_yawnScene && _yawnScene->scenario==kYawnSceneLibrary && !(_yawnScene->player.queryFF4&2)) && !((_specimenAction==2 && _specimenRelease.phase>=5) || specimenBeeCaptured() || residenceBeesCaptured()) && _searchedPickup<0 && !diningStatueBusy() && !(diningClockBusy() && _diningClock.phase<=6) && _bookPickupReturnCut<0 && !(graveyardOpening() && _graveyard.tomb.phase<3)) {
			if(playerScriptOwned())drawPlayerScript(world,projection,depthBuffer,flash);else if(corpseBurnBusy())drawCorpseBurnPlayer(world,projection,depthBuffer,flash);else {
			Common::Array<Math::Vector3d> normals;
			if(_animate)poseNormals(_playerMesh,_bones,_playerBonePose,normals);else normals=_playerMesh.normals;
			drawPlayer(world, _playerMesh, projection, _playerPosition, _playerYaw, depthBuffer,
				_showTextures ? &_playerMaterials : nullptr, _showTextures ? &_playerTextures : nullptr,
				_animate ? &_pose : nullptr, &flash,&normals);
			drawKnife(world,projection,depthBuffer,flash);
			drawHandgun(world,projection,depthBuffer,flash);
   }
		}
  drawCorridorCabinets(world,projection,depthBuffer,flash,kCabinetGlass);
  if(!_customRoom){const SceneMesh *waterMesh=activeRoomWaterMesh(_stage,_room,_cameraIndex,_progress.campaign,_residenceWater);if(waterMesh)drawRoomWater(world,projection,depthBuffer,*waterMesh,_residenceWater.normal,_residenceWater.clock);}
  drawYawnLibraryPanes(world,projection,depthBuffer,flash);
		drawCorpseBurnFire(world,projection,depthBuffer);
  if(_greenhouse.loaded && _greenhouse.waterFrame>=0)drawGreenhouseWater(_greenhouse.water,_greenhouse.waterMode,_greenhouse.waterFrame,world,projection,depthBuffer);
		drawPickupGlints(world,projection,depthBuffer);
		if(!_customRoom && !_roomFlames.placements.empty())drawRoomFlames(world,projection,depthBuffer,_stage==2 && _room==0x0b ? fireplaceScreen(_cameraIndex,_fireplace.lit) : _stage==2 && _room==15 ? darkRoomScreen(_cameraIndex,_darkRoom.lighting.lit) : yawnSourceCut(_cameraIndex),_roomFlames);
		if (_showCollision) drawCollision(world,_collisionMesh,projection);
		if (supersample) resolveWorldSupersampling(_worldScene,_scene);
  if(nativeForest && _windGate.weather){
   if(supersample)resolveSceneryDepth(_worldDepth,_scene.w,_scene.h,baseDepth);
   RoomProjection weatherProjection(_cameras[_cameraIndex],_scene.w,_scene.h);weatherProjection.setLinearSampling(true);
   drawForestWeather(*_windGate.weather,_cameraIndex,_windGate.weatherFrame,_cameras[_cameraIndex],_scene,weatherProjection,baseDepth);
  }
		updateCameraPan(0);
		if (_doorTransition.active()) fadeDoorSurface(_scene,DoorTransition::frame(_doorTransition.timeMs()).brightness);
		if(fireplaceBusy())fadeDoorSurface(_scene,_fireplace.brightness());
		if(darkRoomBusy())fadeDoorSurface(_scene,_darkRoom.lighting.brightness());
  if(yawnFadeLevel()<1)fadeDoorSurface(_scene,yawnFadeLevel());
  if(_cabinEncounter && _cabinEncounter->fade<1)fadeDoorSurface(_scene,_cabinEncounter->fade);
  if(_residenceBath&&_residenceBath->fade()<1)fadeDoorSurface(_scene,_residenceBath->fade());
		cropScene(_scene,*screen,_wide ? _cameraPan.top() : 0);
		if (_doorTransition.active()) { _system->unlockScreen(); _system->updateScreen(); return; }
		if (graveyardOpening() || darkRoomBusy() || fireplaceBusy()) { _system->unlockScreen(); _system->updateScreen(); return; }
		if (_customRoom && !ConfMan.get("hd_custom_capture").empty()) {
			Common::DumpFile capture;
			if (capture.open(ConfMan.getPath("hd_custom_capture"))) Image::writePNG(capture,_scene);
			ConfMan.set("hd_custom_capture","");
		}
		if (_showInfo && !_boxOpen && !_inventoryOpen && _saveMenuMode == kSaveMenuNone) {
			const RoomCamera &camera = _cameras[_cameraIndex];
			screen->fillRect(Common::Rect(0, 0, screen->w, sc(140)), black);
			font->drawString(screen, _roomStatus, sc(12), sc(8), screen->w - sc(24), green);
			font->drawString(screen, Common::String::format("Camera %u/%u  FOV Y %.2f  Roll %.2f  Pos (%.2f, %.2f, %.2f)",
				_cameraIndex + 1, _cameras.size(), camera.fovY, camera.roll,
				camera.position[0], camera.position[1], camera.position[2]), sc(12), sc(24), screen->w - sc(24), white);
			font->drawString(screen, Common::String::format("Target (%.2f, %.2f, %.2f)   Left/Right: view   H: hide info   Tab: resources",
				camera.target[0], camera.target[1], camera.target[2]), sc(12), sc(40), screen->w - sc(24), white);
			font->drawString(screen, "W/S: walk  A/D: turn  Shift: run  Enter: interact  I: items  F5: typewriter  F9: load", sc(12), sc(56), screen->w - sc(24), white);
			font->drawString(screen, Common::String::format("Actor (%.1f, %.1f, %.1f)  Occlusion %s  Textures %s  Pan %u  U: 16:9 / 4:3",
				_playerPosition.x(), _playerPosition.y(), _playerPosition.z(), _occlusion ? "ON" : "OFF", _showTextures ? "ON" : "OFF",_cameraPan.top()), sc(12), sc(72), screen->w - sc(24), green);
			font->drawString(screen, Common::String::format("Motion slot %u/%u  Frame %.1f/%u  %s  In-place preview at assumed 30 fps",
				_motionIndex, _motions.size() - 1, _motionFrame, _motions[_motionIndex].frames - 1,
				!_animate ? "BIND POSE" : _paused ? "PAUSED" : "PLAYING"), sc(12), sc(88), screen->w - sc(24), green);
			font->drawString(screen,_audioStatus.empty() ? "Audio: room music + effects   F10: volume   L: flash   J: hold lightning" : "Audio: "+_audioStatus,sc(12),sc(104),screen->w - sc(24),white);
			font->drawString(screen, "I: equip weapon   Ctrl: ready   Space: attack   Up/Down: aim   R: reload", sc(12), sc(120), screen->w - sc(24), white);
		}
		if (_showInfo) {
			const int door = facingDoor(_doors, _playerPosition, _playerYaw);
			Common::String prompt = Common::String::format("r%u%02x  Enter: interact  I: inventory  F6: saved games  H: help", _stage, _room);
			if (_customRoom) {
				prompt = _customData.name+"   W/S: walk   A/D: turn   Shift: run   R: reset";
				const CustomPortal *portal = usableCustomPortal(_customData,_playerPosition,_playerYaw);
				if (portal) prompt = !portal->prompt.empty() ? portal->prompt :
					(portal->file == "entrance-hall.orcr" ? "Enter: return to the stair lobby" : "Enter: open the doors to the study");
			}
			if (door >= 0) prompt = _itemRules.door(_doors[door].key,_doors[door].page,_progress).action == kDoorOpen ? "Enter: open door" : "Enter: check door";
			const int interaction = currentInteraction();
			if(interaction==currentPoolPlatform()&&interaction>=0)prompt="Enter: use lift";
			else if (interaction >= 0) prompt = (!_customRoom && _stage == 4 && ((_room == 6 && interaction == 4) || (_room == 0x0d && interaction == 8))) ? "Enter: climb ladder" : _events[interaction].type == 7 ? "Enter: climb ladder" : _events[interaction].type == 10 ? "Enter: examine" : _events[interaction].type == 6 ? "Enter: use typewriter" : _events[interaction].type == 8 ? "Enter: open item box" : "Enter: take item";
			if (_windGate.loaded && interaction==0) prompt="Enter: examine signpost";
			const int medicalContact=medicalActorContact();
			if (medicalContact>=0) prompt=_storyActors[medicalContact].npc==3 ? "Enter: talk to Rebecca" : "Enter: check on Richard";
			if(interaction==currentCrestTomb() && interaction>=0)prompt="Enter: examine tomb";
			if (interaction==currentArmorPedestal() && interaction>=0) prompt="Enter: examine pedestal";
			if (_gamepad.used()) {
				if (prompt.hasPrefix("Enter:")) prompt="A:"+prompt.substr(6);
				else prompt=Common::String::format("r%u%02x  Stick/D-pad: move  A: interact  Y: inventory  Start: menu",_stage,_room);
			}
			if (_system->getMillis() < _noticeUntil) prompt = _notice;
			if (!_progress.health) prompt=_gamepad.used() ? "You died.  Start: game menu / Load Game" : "You died.  Esc: game menu  F6: saved games  F9: saved games";
			if (!_gameOver.active && !diningClockBusy() && !_boxOpen && !_inventoryOpen && _saveMenuMode==kSaveMenuNone && _dialogPages.empty()) {
				drawHealth(*screen,sc(564),sc(12));
				if (firearmItem(_progress.equippedWeapon)) {
					const uint eq=_progress.equippedWeapon;
					const char *wName=(eq==15)?"Barry's 44 Magnum":(eq==11)?"Magnum":(eq==13)?"Assault Shotgun":(eq==6)?"Shotgun":(eq>=7&&eq<=10)?"Grenade Launcher":(eq==12)?"Flamethrower":(eq==14)?"Rocket Launcher":(eq==4)?"Self-Defense Gun":"Handgun";
					screen->fillRect(Common::Rect(sc(558),sc(38),sc(788),sc(58)),black);
					font->drawString(screen,Common::String::format("%s %u / %u  Reserve %u",wName,_progress.firearmRounds(eq),firearmCapacity(eq),_progress.inventory.count(firearmAmmunition(eq))),sc(564),sc(42),sc(220),white);
				}
			}
			screen->fillRect(Common::Rect(0, screen->h-sc(24), screen->w, screen->h), black);
			if (!_gameOver.active && !diningClockBusy() && !_boxOpen && !_inventoryOpen && _saveMenuMode == kSaveMenuNone && !(_windGate.loaded && _windGate.dialog)) font->drawString(screen, prompt, sc(12), screen->h-sc(18), screen->w-sc(24), white);
		}
		if(_gameOver.active){
			drawGameOver(*screen,_gameOverArt,_gameOver.milliseconds*.03f);
			if(_gameOver.milliseconds>=12000 && !_gameMenuOpen && _saveMenuMode==kSaveMenuNone)
				_dialogFont.drawString(screen,_gamepad.used() ? "A / Start: game menu" : "Enter / Esc: game menu    F9: saved games",sc(80),screen->h-sc(40),sc(640),white,Graphics::kTextAlignCenter);
		}
		if(_gameMenuOpen)drawGameMenu(*screen);
		drawDialog(*screen);
		drawResidenceOverlay(*screen);
		drawDiningClockPrompt(*screen);
		_system->unlockScreen();
		_system->updateScreen();
		return;
	}
	font->drawString(screen, "Resident Evil HD Remaster - native resource browser", sc(16), sc(16), screen->w - sc(32), green);
	font->drawString(screen, "Tab: room view   1: entrance   2: r101 archive   3: common   Esc: exit", sc(16), sc(36), screen->w - sc(32), white);
	font->drawString(screen, "Up/Down: select   Enter: verify", sc(16), sc(60), screen->w - sc(32), white);
	font->drawString(screen, _archivePath, sc(16), sc(88), screen->w - sc(32), green);
	font->drawString(screen, _status, sc(16), sc(110), screen->w - sc(32), white);
	const uint pageSize = MIN<uint>(22,(screen->h-sc(156))/MAX(1,sc(18)));
	const uint first = (_selected / pageSize) * pageSize;
	for (uint row = 0; row < pageSize && first + row < _archive.entries().size(); ++row) {
		const uint index = first + row;
		const ArcEntry &entry = _archive.entries()[index];
		const Common::String text = Common::String::format("%c %3u %08x %8u  %s",
			index == _selected ? '>' : ' ', index, entry.type, entry.unpackedSize, entry.path.c_str());
		font->drawString(screen, text, sc(16), sc(148) + int(row) * sc(18), screen->w - sc(32), index == _selected ? green : white);
	}
	_system->unlockScreen();
	_system->updateScreen();
}

bool ProbeEngine::updateGameplayStep(uint32 elapsed){
 const uint priorPlayerHealth=_progress.health;
 const auto playerIdentity=_nativePlayer.life.handle;
 const auto playerStart=_playerPosition;
 const bool snapshotPlayer=elapsed&&_roomMode&&!_customRoom&&!_paused&&!_focusPaused&&!_gameMenuOpen&&!_inventoryOpen&&!_boxOpen&&!_examineOpen&&!_filesOpen&&!_mapOpen&&_dialogPages.empty()&&_saveMenuMode==kSaveMenuNone;
 const bool residenceWaterChanged=snapshotPlayer&&!_doorTransition.active()&&_residenceWater.loaded&&!roomWaterDrained(_stage,_room,_progress.campaign);
 if(residenceWaterChanged)_residenceWater.clock+=MIN<uint32>(elapsed,100)*.03f;
		_sound->update(elapsed);
		const bool doorChanged = updateCustomDoor(elapsed);
		const bool graveyardChanged = updateGraveyard(elapsed);
		const bool armorChanged = updateArmor(elapsed);
		const bool darkChanged = updateDarkRoom(elapsed);
		const bool fireplaceChanged=updateFireplace(elapsed);
		const bool clockChanged = updateDiningClock(elapsed);
  const bool nativeCabinChanged=updateCabinEncounter(elapsed);
  const bool lisaChanged=updateLisaModels(elapsed);
  const bool cabinChanged=updateCabinRuntime(elapsed);
  const bool bathChanged=updateResidenceBath(elapsed);
  const bool poolChanged=updatePool(elapsed);
  const bool kitchenChanged=updateKitchen(elapsed);
  const bool keeperChanged=updateKeeperRoom(elapsed);
  const bool artChanged=updateArtRoom(elapsed);
  const bool statueChanged=updateDiningStatue(elapsed);
		const bool pianoChanged = updatePianoGate(elapsed);
		const bool rescueChanged=updateYawnRescue(elapsed);
		const bool storyChanged = (!_richardPlayed && updateRichard(elapsed)) || rescueChanged;
		const bool armoryChanged=updateArmory(elapsed);
		const bool galleryChanged=updateGallery(elapsed);
		const bool specimenChanged=updateSpecimen(elapsed);
  const bool yawnChanged=updateYawn(elapsed);
  const bool roofedChanged=updateRoofedPassage(elapsed);
		const bool tigerChanged=updateTiger(elapsed);
		const bool greenhouseChanged=updateGreenhouse(elapsed);
 const bool crestTombsChanged=updateCrestTombs(elapsed);
 const bool windGateChanged=updateWindGate(elapsed);
		const bool shotgunChanged=updateShotgunRoom(elapsed);
		const bool searchedChanged=updateSearchedPickup(elapsed);
		const bool bookChanged = updateBookReading(elapsed);
		const bool transformChanged = updateItemTransform(elapsed);
		const bool weatherChanged = updateNativeWeather(elapsed);
		const bool ambienceChanged=updateRoomAmbience(elapsed);
 //Player69E030 calls commonB0 before dispatching its controller. Room
 //bookcase post work must run AFTER this player phase, so its alignment
 //request waits until the next step. This never advances a model clock.
 if(snapshotPlayer&&_dialogPages.empty()&&!_doorTransition.active()&&(_nativePlayer.life.query&0x20)&&!((_nativeControl.word30|_nativeControl.word34)&1)&&!applyNativePlayerPushYaw())return false;
 const uint prevStage = _stage, prevRoom = _room;
 const bool shelfPlayerChanged=beforeResidenceShelfPlayer(elapsed);
 if (_stage != prevStage || _room != prevRoom) return true;
		const bool playerChanged = !_focusPaused && updatePlayer(elapsed);
 const bool shelfContactChanged=afterResidenceShelfPlayer(elapsed);
  // Native Cabin staging keeps armed idle206 at the event's authored anchor.
  // The model clock still advances once; this only reposes its world transform.
  if(_cabinEncounter && _cabinEncounter->active && _playerScript && _motionIndex==0x206)
   placePlayerScript(_cabinEncounter->playerAnchor,_cabinEncounter->playerEuler);
		const bool enemiesChanged = updateEnemies(elapsed);
 const bool shelfChanged=updateResidenceShelf(elapsed);
  if(_laboratory && _progress.health>0 && _progress.health<priorPlayerHealth)_laboratory->checkVolatileCapsule(true,false);
  const bool crowsChanged=updateCrows(elapsed);
		const bool deathChanged=updateGameOver(elapsed);
		const bool dialogChanged=updateDialogPresentation(elapsed);
		const bool pulseChanged=updateInventoryPulse(elapsed);
		const bool boxChanged=updateItemBox(elapsed);
		const bool panChanged = updateCameraPan(elapsed);
 // Lisa reads the current position and the previous actual player step at
 // the next enemy pass. Never carry an old room/player's origin into a newly
 // constructed source identity, including a mid-step scripted handoff.
 if(snapshotPlayer&&_nativePlayer.life.present){
  const auto player=_nativeActorLives.resolve4EC610(playerIdentity);
  if(player.life==&_nativePlayer.life&&player.owner==this)_nativePlayer.previousPosition=playerStart;
 }
 return residenceWaterChanged || shelfPlayerChanged || shelfContactChanged || shelfChanged || bathChanged || crestTombsChanged || windGateChanged || nativeCabinChanged || lisaChanged || cabinChanged || poolChanged || kitchenChanged || roofedChanged || yawnChanged || specimenChanged || keeperChanged || armoryChanged || galleryChanged || tigerChanged || greenhouseChanged || artChanged || searchedChanged || boxChanged || fireplaceChanged || shotgunChanged || crowsChanged || statueChanged || pulseChanged || ambienceChanged || dialogChanged || deathChanged || clockChanged || storyChanged || doorChanged || graveyardChanged || armorChanged || darkChanged || pianoChanged || bookChanged || transformChanged || playerChanged || enemiesChanged || panChanged || (weatherChanged && !_holdLightning && _thunder.enabled && !_lightningBackdrop.empty());
}
bool ProbeEngine::updateGameplayFrame(uint32 elapsed){
 Common::Array<uint32> steps;
 if(!planGameplayFrame(elapsed,_paused || _focusPaused,_gameplayTime,steps))return false;
 bool changed=false;_richardPlayed=false;
 for(const auto step:steps){changed=updateGameplayStep(step) || changed;
  // Synchronous movies/camera scenes own their own clock. Do not apply the
  // outstanding pre-movie budget to the room they leave behind.
  if(_richardPlayed || _gameMenuOpen || _gameOver.active || shouldQuit()){_gameplayTime=GameplayTime();break;}
 }
 return changed;
}

Common::Error ProbeEngine::run() {
	syncSoundSettings();
	if(ConfMan.getBool("hd_verify_gpu_only")){
		if(!_system->hasFeature(OSystem::kFeatureOpenGLForGame))return Common::Error(Common::kUnsupportedGameidError,"Original GPU verification requires an OpenGL game backend");
		initGraphics3d(512,512);
		if(!verifyGpuRenderer()){warning("HD original GPU verification failed: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status); }
		return Common::kNoError;
	}
	if (!loadItemRules()) return Common::Error(Common::kReadingFailed,_status);
	if (ConfMan.getBool("hd_verify_enemy_only")) {
		if (!verifyEnemyData()) return Common::Error(Common::kReadingFailed,_status);
		return Common::kNoError;
	}
	_sound = new SoundSystem(_mixer,ConfMan.getPath("path"));
	if (!_sound->initialize(_audioStatus)) warning("HD audio: %s",_audioStatus.c_str());
 if(ConfMan.getBool("hd_verify_crypt_boss_only")){if(!verifyCryptBoss()){warning("HD crypt boss failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_crypt_masks_only")){if(!verifyCryptMasks()){warning("HD crypt masks failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_object_render_only")){if(!verifyObjectRendering()){warning("HD object render failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_armory_only")){if(!verifyArmory()){warning("HD armory failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_gallery_only")){if(!verifyGallery()){warning("HD gallery failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_specimen_only")){if(!verifySpecimen()){warning("HD specimen failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_tiger_only")){if(!verifyTiger()){warning("HD tiger failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_library_inspection_only")){if(!verifyLibraryInspections()){warning("HD library inspection failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_roofed_passage_only") || ConfMan.getBool("hd_verify_roofed_alignment_only")){if(!verifyRoofedPassage()){warning("HD roofed passage failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_roofed_radio_only")){if(!verifyRoofedRadio()){warning("HD roofed radio failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_yawn_rescue_only")){if(!verifyYawnRescue()){warning("HD Yawn rescue failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_wall_trap_only")){if(!verifyWallTrap()){warning("HD wall trap failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_remove_only")){if(!verifyLisaRemoval())return Common::Error(Common::kUnknownError,_status);return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_post_only")){if(!verifyLisaPost())return Common::Error(Common::kUnknownError,_status);return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_link_only")){if(!verifyLisaLink())return Common::Error(Common::kUnknownError,_status);return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_root_only")){if(!verifyLisaRoot())return Common::Error(Common::kUnknownError,_status);return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_player_class_only")){if(!verifyLisaPlayerClass())return Common::Error(Common::kUnknownError,_status);return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_movies_only")){if(!verifyLisaMovies()){warning("HD Lisa movies: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_reactions_only")){if(!verifyLisaReactions()){warning("HD Lisa reactions: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_chain_only")){if(!verifyLisaChain()){warning("HD Lisa chain: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_legs_only")){if(!verifyLisaLegs()){warning("HD Lisa legs failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_routing_only")){if(!verifyLisaRouting()){warning("HD Lisa routing failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_targets_only")){if(!verifyLisaTargets()){warning("HD Lisa targets failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_attacks_only")){if(!verifyLisaAttacks()){warning("HD Lisa attacks failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_children_only")){if(!verifyLisaChildren()){warning("HD Lisa children failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_native_only")){if(!verifyLisaNative()){warning("HD Lisa native failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_cabin_native_only")){if(!verifyCabinNative()){warning("HD Cabin native failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_player_script_only")){if(!verifyPlayerScript()){warning("HD player script failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_residence_route_only")||ConfMan.getBool("hd_verify_residence_bath_only")){if(!verifyResidenceRoute()){warning("HD Residence route failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_residence_environment_only")){if(!verifyResidenceEnvironment()){warning("HD Residence environment failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_residence_control_only")){if(!verifyResidenceControlAccess()){warning("HD Residence control access failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_residence_hornet_bridge_only")){if(!verifyResidenceHornetAndBridge()){warning("HD Residence hornet/bridge failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lab_heliport_only")){if(!verifyLaboratoryAndHeliport()){warning("HD Lab/Heliport failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_mansion_caves_only")){if(!verifyMansionReturnAndCaves()){warning("HD Mansion/Caves failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_residence_campaign_only")){if(!verifyResidenceCampaign()){warning("HD Residence campaign failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_pool_traversal_only")){if(!verifyPoolTraversal()){warning("HD pool traversal failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_cabin_encounter_only")){if(!verifyCabinEncounter()){warning("HD Cabin encounter failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_cabin_gameplay_only")){if(!verifyCabinGameplay()){warning("HD Cabin gameplay failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_cabin_prerequisites_only")){if(!verifyCabinPrerequisites()){warning("HD Cabin prerequisite failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_kitchen_only")){if(!verifyKitchen()){warning("HD kitchen failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_corpse_revival_only")){if(!verifyCorpseRevival()){warning("HD corpse revival failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_corpse_burn_only")){if(!verifyCorpseBurn()){warning("HD corpse burn failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_fuel_refill_only")){if(!verifyFuelRefills()){warning("HD fuel refill failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_pool_crank_only")){if(!verifyPoolCrank()){warning("HD pool crank failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_greenhouse_only")){if(!verifyGreenhouse()){warning("HD greenhouse failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_storage_supplies_only")){if(!verifyStorageSupplies()){warning("HD storage supplies failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_outside_only")){if(!verifyOutside()){warning("HD outside failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_outdoor_encounters_only")){if(!verifyOutdoorEncounters()){warning("HD outdoor encounters failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_lisa_constructor_only")){if(!verifyLisaConstructor()){warning("HD Lisa constructor failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_magnum_only")){if(!verifyMagnum()){warning("HD Magnum failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_crest_tombs_only")){if(!verifyCrestTombs()){warning("HD crest tombs failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_dog_pressure_only")){if(!verifyDogPressure()){warning("HD dog pressure failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_wind_gate_only")){if(!verifyWindGate()){warning("HD wind gate: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_forest_backdrop_only")){if(!verifyForestBackdrop()){warning("HD forest backdrop: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
	if (ConfMan.getBool("hd_verify_east_door_only")) {
		if (!verifyEastDoor()) { warning("HD east door failure: %s",_status.c_str()); return Common::Error(Common::kUnknownError,_status); }
		return Common::kNoError;
	}
	if(ConfMan.getBool("hd_verify_dining_clock_only")){
		if(!loadRoom() || !verifyDiningClock()){warning("HD dining clock: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;
	}
	if(ConfMan.getBool("hd_verify_combat_audio_only")){
		const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth,kSceneHeight,&format);_wide=false;
		const auto fail=[&](){warning("HD combat audio verification: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);};
		if(!loadRoom() || !verifyKnife() || !_sound->verifyCombatAudio(_status))return fail();
		_progress.startChris();_progress.campaign.set(1,3);_progress.campaign.set(0,3);
		const Math::Vector3d corridor(-406.190002f,400.240112f,244.433f);
		if(!loadRoom(1,3,&corridor,0,0) || !verifyFrontCaptureGameplay())return fail();
		_progress.startChris();_progress.campaign.set(3,0xd7);_progress.campaign.set(1,0x2f);
		const Math::Vector3d mirror(-298.11f,0,-803.22f);
		if(!loadRoom(2,0x14,&mirror,0,0) || !verifyEnemyContact())return fail();
		debug("HD combat audio gameplay: PASS: three knife heights; real ordinary paired grab/bite/escape/death, Crimson hand hit, pause, one-shot pain and saved-state restoration");return Common::kNoError;
	}
	if(ConfMan.getBool("hd_verify_corridor_cabinets_only")){if(!loadRoom() || !verifyCorridorCabinets())return Common::Error(Common::kUnknownError,_status);return Common::kNoError;}
	if(ConfMan.getBool("hd_verify_art_room_only")){if(!loadRoom() || !verifyArtRoom())return Common::Error(Common::kUnknownError,_status);return Common::kNoError;}
	if(ConfMan.getBool("hd_verify_return_combat_only")){if(!loadRoom() || !verifyZombieAwareness() || !verifyReturnCombat()){warning("HD return combat: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
	if(ConfMan.getBool("hd_verify_game_over_only")){if(!loadRoom() || !verifyGameOver()){warning("HD game over: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
	if(ConfMan.getBool("hd_verify_inventory_pulse_only")){if(!loadRoom() || !verifyInventoryPulse()){warning("HD inventory ECG: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
	if(ConfMan.getBool("hd_verify_headshot_only")){if(!loadRoom() || !verifyHeadshot()){warning("HD headshot: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
	if(ConfMan.getBool("hd_verify_door_audio_only")){if(!loadRoom() || !verifyDoorTransitions() || !verifyDoorAudio()){warning("HD door audio: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_ink_ribbon_only")){if(!verifyInkRibbons()){warning("HD Ink Ribbons: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_bathroom_only")){if(!verifyBathroom()){warning("HD bathtub: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_room_doors_only")){if(!verifyRoomDoors()){warning("HD room doors: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_map_only")){if(!verifyMap()){warning("HD map: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_fireplace_puzzle_only")){if(!verifyFireplacePuzzle()){warning("HD Wooden Mount puzzle: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_fireplace_only")){if(!verifyFireplace()){warning("HD study fireplace: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_shotgun_combat_only")){if(!verifyShotgunCombat()){warning("HD Shotgun combat: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_shotgun_trap_only")){if(!verifyShotgunTrap()){warning("HD Shotgun trap: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_storage_route_only")){if(!verifyStorageRoute()){warning("HD storage route: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}

	if(ConfMan.getBool("hd_verify_crypt_audio_only")){
  const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth,kSceneHeight,&format);_wide=false;
  const Math::Vector3d arrival(-706.30f,1251.24f,-742.05f),dining(-240,0,240);
  if(!loadRoom(1,5,&dining)){warning("HD crypt audio verification: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}
  if(!loadRoom(1,0x0b,&arrival,0,0) || !_sound->verifyCryptAudio(_status)){warning("HD crypt audio verification: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}
  return Common::kNoError;
 }
 if(ConfMan.getBool("hd_verify_weather_only")){if(!loadRoom() || !verifyWeather()){warning("HD weather failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_ambience_only")){if(!loadRoom() || !verifyAmbience()){warning("HD ambience: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_attic_items_only")){if(!verifyAtticItems()){warning("HD attic items failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
 if(ConfMan.getBool("hd_verify_library_yawn_only")){if(!verifyLibraryYawnGameplay()){warning("HD library Yawn gameplay: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
	if(ConfMan.getBool("hd_verify_yawn_gameplay_only")){if(!verifyYawnGameplay()){warning("HD Yawn gameplay: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
	if(ConfMan.getBool("hd_verify_yawn_only")){if(!loadRoom() || !verifyYawn()){warning("HD Yawn: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
	if(ConfMan.getBool("hd_verify_difficulty_only")){
		if(!loadRoom() || !verifySupplyDifficulty()){warning("HD supply difficulty: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;
	}
	if(ConfMan.getBool("hd_verify_gamepad_only")){
		if(!loadRoom() || !verifyGamepad()){warning("HD gamepad: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;
	}
	if(ConfMan.getBool("hd_verify_hall_floor_only")){
		if(!loadRoom() || !verifyHallFloor()){warning("HD hall floor: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;
	}
	if(ConfMan.getBool("hd_verify_room_rendering_only")){
		if(!loadRoom() || !verifyRoomRendering()){warning("HD room rendering: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;
	}
	if(ConfMan.getBool("hd_verify_frontend_only")){if(!loadRoom() || !verifyFrontEnd()){warning("HD frontend failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;}
	if(ConfMan.getBool("hd_verify_game_menu_only")){
		if(!loadRoom() || !verifyGameMenu()){warning("HD game menu: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}return Common::kNoError;
	}
	if (ConfMan.getBool("hd_verify_richard_gameplay_only")) {
		if (!loadRoom() || !verifyRichardGameplay()) return Common::Error(Common::kReadingFailed,_status);
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_verify_richard_only")) {
		if (!verifyRichardScenes()) { warning("HD Richard scenes: %s",_status.c_str()); return Common::Error(Common::kReadingFailed,_status); }
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_verify_armor_only")) {
		if (!loadRoom() || !verifyArmorRoom() || !verifyArmorGameplay()) return Common::Error(Common::kUnknownError,_status);
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_verify_balcony_only")) {
		// Fast owned-item fixture; the full replay reaches this through the
		// acquired Sword/Whistle/Old Key and real room doors.
		_progress.startChris(); _progress.inventory.add(96); _progress.campaign.set(3,124); _progress.campaign.set(3,510);
		const Math::Vector3d arrival(-2048.46f,400,-855.36f);
		if (!loadRoom(2,3,&arrival,0,0) || !verifyBalconyEncounter()) return Common::Error(Common::kUnknownError,_status);
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_verify_collar_only")) {
		if (!loadRoom() || !verifyCollarExamination()) return Common::Error(Common::kUnknownError,_status);
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_verify_poison_only")) {
		if (!loadRoom() || !verifyPoison()) return Common::Error(Common::kUnknownError,_status);
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_verify_appearance_only")) {
		if (!loadRoom() || !verifyAppearance()) return Common::Error(Common::kUnknownError,_status);
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_verify_dark_room_only")) {
		if (!loadRoom() || !verifyDarkRoomAssets() || !verifyDarkRoomLighting() || !verifyDarkRoomShelf() || !verifyDarkRoomEnemy() || !verifyCupboardGameplay()) return Common::Error(Common::kUnknownError,_status);
		return Common::kNoError;
	}
	if(ConfMan.getBool("hd_verify_piano_gameplay_only")){
		if(!loadRoom() || !_sound->verifyPianoMusic(_status) || !verifyPianoGameplay()){warning("HD piano gameplay: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}
		return Common::kNoError;
	}
 if(ConfMan.getBool("hd_verify_keeper_only")){
  if(!loadRoom() || !verifyKeeperRoom()){warning("HD Keeper failure: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}
  return Common::kNoError;
 }
 if(ConfMan.getBool("hd_verify_world_audit_only")){
  if(!verifyWorldAudit() || !loadRoom() || !verifyWorldEncounter()){warning("HD world audit: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}
  return Common::kNoError;
 }
 if(ConfMan.getBool("hd_verify_kenneth_only")){
  if(!loadRoom() || !verifyKenneth()){warning("HD Kenneth: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}
  return Common::kNoError;
 }
 if(ConfMan.getBool("hd_verify_crows_only")){
  if(!loadRoom() || !verifyCrows()){warning("HD crows: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}
  return Common::kNoError;
 }
 if(ConfMan.getBool("hd_verify_upstairs_only")){
  if(!verifyUpstairsEncounter()){warning("HD upstairs verification: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}
  return Common::kNoError;
 }
 if(ConfMan.getBool("hd_verify_dining_statue_only")){
  if(!loadRoom() || !verifyDiningStatue()){warning("HD dining statue verification: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}
  return Common::kNoError;
 }
	if (ConfMan.getBool("hd_verify_piano_only")) {
		if(!loadRoom() || !verifyPianoAssets()){warning("HD piano verification: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_verify_medical_only")) {
		_progress.startChris();_progress.campaign.set(0,98);_progress.campaign.set(0,64);
		const Math::Vector3d arrival(-185.55833435f,0.000006f,0.24049699f);
		if (!loadRoom(1,1,&arrival,5,0) || !verifyMedicalGameplay()) return Common::Error(Common::kUnknownError,_status);
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_verify_supplies_only")) {
		if (!loadRoom() || !verifySupplies()) return Common::Error(Common::kUnknownError,_status);
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_verify_opening_door_only")) {
		if(!loadRoom() || !verifyOpeningDoor()){warning("HD opening door: %s",_status.c_str());return Common::Error(Common::kUnknownError,_status);}
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_verify_opening_only")) {
		if (!loadRoom() || !verifyCollarExamination() || !verifyOpeningDoor() || !verifyOpeningEncounter() || !verifyHandgun() || !verifySupplies() || !verifyPoison()) return Common::Error(Common::kUnknownError,_status);
		if (!_sound->verify(_audioStatus)) { warning("HD opening audio: %s",_audioStatus.c_str()); return Common::Error(Common::kUnknownError,_audioStatus); }
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_verify_cinematic_only")) {
		if (!verifyShaderPackages()) return Common::Error(Common::kReadingFailed,_status);
		if (!verifyCinematicFrames()) { warning("HD cinematic frames: %s",_status.c_str()); return Common::Error(Common::kReadingFailed,_status); }
		if (!verifyRichardScenes()) { warning("HD Richard scenes: %s",_status.c_str()); return Common::Error(Common::kReadingFailed,_status); }
		if (ConfMan.getBool("hd_verify_cinematic_playback") &&
			(!playCinematicScene("e100_00",true) || !playCinematicScene("e100_00",true,true)))
			return Common::Error(Common::kUnknownError,_status);
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_custom_verify")) {
		if (!loadRoom() || !loadCustomRoom() || !verifyCustomRoom()) { warning("HD custom verification: %s",_status.c_str()); return Common::Error(Common::kUnknownError,_status); }
		return Common::kNoError;
	}
	if (ConfMan.getBool("hd_probe_headless")) {
		const auto verifyHeadless = [&]() -> Common::Error {
		const Graphics::PixelFormat headlessFormat = Graphics::PixelFormat::createFormatRGBA32();
		initGraphics(kSceneWidth, kWideHeight, &headlessFormat);
		_wide = true; // Exercise the widescreen runtime path regardless of saved display preference.
		Common::SaveFileManager &saveManager = *_system->getSavefileManager();
		const auto interactAtDoor = [&](uint index, uint expectedStage, uint expectedRoom) {
			const RoomDoor door = _doors[index];
			float left = 100000, right = -100000, top = 100000, bottom = -100000;
			for (uint p = 0; p < door.polygon.size(); ++p) {
				left = MIN(left, door.polygon[p].getX()); right = MAX(right, door.polygon[p].getX());
				top = MIN(top, door.polygon[p].getY()); bottom = MAX(bottom, door.polygon[p].getY());
			}
			const int firstBand = door.height ? door.floor : int(floorf(_collisionMesh.minimum.y()/50));
			const int endBand = door.height ? door.floor + door.height : int(ceilf(_collisionMesh.maximum.y()/50)) + 1;
			for (int band = firstBand; band < endBand; ++band) {
				for (float x = left-55; x <= right+55; x += 10) {
					for (float z = top-55; z <= bottom+55; z += 10) {
						float y;
						if (!floorHeight(_collisionMesh, x, z, band * 50 + 2, 40, 40, y)) continue;
						Math::Vector3d contact(x, y, z);
						moveInRoom(_collisionMesh, contact, Math::Vector3d(0, 0, 0));
						bool facing = false;
						for (uint direction = 0; direction < 8; ++direction) {
							_playerYaw = direction * float(M_PI/4);
							if (facingDoor(_doors,contact,_playerYaw) == int(index)) { facing = true; break; }
						}
						if (!facing) continue;
						_playerPosition = contact;
						const bool transition = _stage != expectedStage || _room != expectedRoom;
						const uint effects = _sound->effectsPlayed();
						useDoor();
						return _stage == expectedStage && _room == expectedRoom && _audioStatus.empty() &&
							(!transition || _sound->effectsPlayed() == effects+1);
					}
				}
			}
			warning("HD navigation: no contact point for r%u%02x door %u", _stage, _room, index);
			return false;
		};
		const bool lateOnly=ConfMan.getBool("hd_verify_late_world_only");
		const bool latchOnly=ConfMan.getBool("hd_verify_latch_only");
		if(!lateOnly){
		if(!latchOnly){
		if (_progress.inventory.capacity != 6 || _progress.inventory.slots[0].item != 2 || _progress.inventory.count(77) ||
		    _progress.personalItem != 77 || _progress.equippedWeapon || _progress.flags)
			return Common::Error(Common::kUnknownError,"Initial Chris equipment does not match the inventory reference");
		uint verified = 0;
		for (uint archive = 0; archive < ARRAYSIZE(kArchives); ++archive) {
			if (!openArchive(archive))
				return Common::Error(Common::kReadingFailed, _status);
			for (uint entry = 0; entry < _archive.entries().size(); ++entry) {
				if (!verifyEntry(entry))
					return Common::Error(Common::kReadingFailed, _status);
				++verified;
			}
		}
		debug("HD probe: PASS: %u resources verified across %u archives", verified, uint(ARRAYSIZE(kArchives)));
		if (!verifyShaderPackages()) return Common::Error(Common::kReadingFailed,_status);
		if (!verifyEventMessages()) { warning("HD event messages: %s",_status.c_str()); return Common::Error(Common::kReadingFailed,_status); }
		if (!verifySceneActors()) { warning("HD scene actors: %s",_status.c_str()); return Common::Error(Common::kReadingFailed,_status); }
		if (!verifyCinematicFrames()) { warning("HD cinematic frames: %s",_status.c_str()); return Common::Error(Common::kReadingFailed,_status); }
		if (!verifyRichardScenes()) { warning("HD Richard scenes: %s",_status.c_str()); return Common::Error(Common::kReadingFailed,_status); }
		if (!verifyDoorTransitions()) { warning("HD transition: %s",_status.c_str()); return Common::Error(Common::kReadingFailed,_status); }
		if (!verifyEnemyData()) { warning("HD enemy data: %s",_status.c_str()); return Common::Error(Common::kReadingFailed,_status); }
		if (!loadRoom())
			return Common::Error(Common::kReadingFailed, _status);
		if (!verifyGameMenu() || !_sound->verifyPianoMusic(_status)) { warning("HD menu/music verification: %s",_status.c_str()); return Common::Error(Common::kUnknownError,_status); }
		if (!verifyPianoAssets() || !verifyPianoGameplay() || !verifyDarkRoomAssets() || !verifyDarkRoomLighting() || !verifyDarkRoomShelf() || !verifyDarkRoomEnemy() || !verifyCupboardGameplay() || !verifyArmorRoom() || !verifyCollarExamination() || !verifyOpeningDoor() || !verifyOpeningEncounter() || !verifyHandgun() || !verifySupplies() || !verifyPoison()) return Common::Error(Common::kUnknownError,_status);
		bool used[256] = {};
		uint views = 0;
		Common::Array<CutScreenParams> entranceScreen;
		entranceScreen.resize(_cameras.size());
		for (uint i = 0; i < _cameraRegions.size(); ++i)
			if (_cameraRegions[i].enabled) used[_cameraRegions[i].cut] = true;
		for (uint camera = 0; camera < _cameras.size(); ++camera) {
			if (!used[camera]) continue;
			if (!loadBackground(camera)) {
				warning("HD scene: cut %02u: %s", camera, _status.c_str());
				return Common::Error(Common::kReadingFailed, _status);
			}
			entranceScreen[camera] = _cutScreen;
			++views;
		}
		if (fabsf(entranceScreen[0].scrollRange-0.05f) > 0.00001f || fabsf(entranceScreen[0].rangeOffset-0.2f) > 0.00001f ||
		    fabsf(entranceScreen[2].scrollRange-0.01f) > 0.00001f || fabsf(entranceScreen[2].rangeOffset-0.4f) > 0.00001f ||
		    !entranceScreen[7].playerScroll || entranceScreen[7].offsetY != 90 || entranceScreen[7].rangeOffset != 0)
			return Common::Error(Common::kUnknownError,"Entrance per-view follow parameters differ from original records");
		debug("HD room: PASS: %u gameplay backgrounds/depth maps decoded from %u camera records", views, _cameras.size());
		// Image-space landmarks catch a mirrored basis that route-only tests miss.
		// The main stair landing is on the left of cut 0's original backdrop.
		ProjectedPoint landing;
		if (!RoomProjection(_cameras[0], kSceneWidth, kSceneHeight).project(Math::Vector3d(19,450,-550), landing) ||
		    landing.x < 0 || landing.x > 360 || landing.y < 240 || landing.y > 432)
			return Common::Error(Common::kUnknownError, "Entrance stair projection does not match the background");
		if (selectCamera(_cameraRegions, Math::Vector3d(-500,203,-200), 7) != 5 ||
		    selectCamera(_cameraRegions, Math::Vector3d(500,203,-200), 7) != 1)
			return Common::Error(Common::kUnknownError, "Entrance side cameras do not match their world regions");
		debug("HD room: PASS: main stair landmark aligns at (%.1f, %.1f); left/right ground camera regions agree", landing.x, landing.y);
		uint clips = 0;
		for (uint i = 0; i < _motions.size(); ++i) {
			if (!_motions[i].frames) continue;
			for (uint sample = 0; sample < 3; ++sample) {
				Common::Array<Math::Vector3d> pose;
				if (!posePlayer(_playerMesh, _bones, &_motions[i], (_motions[i].frames - 1) * sample * 0.5f, pose, _status))
					return Common::Error(Common::kReadingFailed, _status);
			}
			++clips;
		}
		debug("HD animation: PASS: %u clips sampled at start/middle/end with %u bones and %u skinned vertices", clips, _bones.size(), _playerMesh.skin.size());
		if (!verifyKnife()) { warning("HD knife: %s",_status.c_str()); return Common::Error(Common::kUnknownError,_status); }
		Math::Vector3d walker = _playerPosition;
		WidescreenPan routePan;
		int routeCut = -1;
		uint panMinimum = kWidePanRange, panMaximum = 0, hallUp = 0, hallDown = 0;
		const Math::Vector2d route[] = {Math::Vector2d(19, -550), Math::Vector2d(370, -550), Math::Vector2d(530, -200),
			Math::Vector2d(470, 580), Math::Vector2d(-470, 580), Math::Vector2d(-530, -200), Math::Vector2d(-370, -550),
			Math::Vector2d(19, -550), Math::Vector2d(19, 500)};
		for (uint point = 0; point < ARRAYSIZE(route); ++point) {
			for (uint step = 0; step < 2000; ++step) {
				Math::Vector3d delta(route[point].getX() - walker.x(), 0, route[point].getY() - walker.z());
				const int nextCut = selectCamera(_cameraRegions,walker,routeCut < 0 ? _cameraIndex : routeCut);
				const bool sameCut = nextCut == routeCut;
				if (!sameCut) routePan.reset();
				routeCut = nextCut;
				ProjectedPoint anchor;
				if (!RoomProjection(_cameras[routeCut],kSceneWidth,kSceneHeight).project(walker+Math::Vector3d(0,90,0),anchor)) return Common::Error(Common::kUnknownError,"Invalid walking-camera pan anchor");
				const uint previousTop = routePan.top(); routePan.update(anchor.y,33,true,entranceScreen[routeCut]);
				panMinimum = MIN(panMinimum,routePan.top()); panMaximum = MAX(panMaximum,routePan.top());
				if (sameCut && routePan.top() < previousTop) ++hallUp;
				if (sameCut && routePan.top() > previousTop) ++hallDown;
				if (delta.length() < 3) break;
				delta.normalize();
				if (!moveInRoom(_collisionMesh, walker, delta * 3)) {
					warning("HD navigation: route point %u stopped at (%.1f, %.1f, %.1f)", point, walker.x(), walker.y(), walker.z());
					return Common::Error(Common::kUnknownError, "Entrance navigation route is incomplete");
				}
			}
			if (Math::Vector3d(route[point].getX() - walker.x(), 0, route[point].getY() - walker.z()).length() >= 3)
				return Common::Error(Common::kUnknownError, "Entrance navigation route did not converge");
			debug("HD navigation: route point %u reached (%.1f, %.1f, %.1f)", point, walker.x(), walker.y(), walker.z());
		}
		if (panMinimum != 0 || panMaximum != kWidePanRange || !hallUp || !hallDown) return Common::Error(Common::kUnknownError,"Entrance stair route did not exercise both pan directions");
		debug("HD camera pan: PASS: entrance floor/stair/balcony route spans %u..%u; %u upward and %u downward updates within cuts",panMinimum,panMaximum,hallUp,hallDown);
		const Common::Array<RoomDoor> entranceDoors = _doors;
		uint roundTrips = 0;

		for (uint i = 0; i < entranceDoors.size(); ++i) {
			const RoomDoor &door = entranceDoors[i];
			if (!door.enabled || door.key) continue;
			if (!interactAtDoor(i, door.stage, door.room))
				return Common::Error(Common::kReadingFailed, "Entrance door interaction failed: " + _status);
			bool returned = false;
			const Common::Array<RoomDoor> neighbors = _doors;
			for (uint back = 0; back < neighbors.size(); ++back) {
				const RoomDoor &returnDoor = neighbors[back];
				if (!returnDoor.enabled || returnDoor.key || returnDoor.stage != 1 || returnDoor.room != 6) continue;
				if (!interactAtDoor(back, 1, 6))
					return Common::Error(Common::kReadingFailed, "Return door interaction failed: " + _status);
				returned = true; break;
			}
			if (!returned) return Common::Error(Common::kUnknownError, "Entrance return door was not found");
			++roundTrips;
		}
		bool lockChecked = false;
		for (uint i = 0; i < _doors.size(); ++i) {
			if (!_doors[i].enabled || !_doors[i].key || _doors[i].floor != 4) continue;
			if (!interactAtDoor(i, 1, 6) || _dialogPages.empty())
				return Common::Error(Common::kUnknownError, "Entrance locked-door behavior failed");
			closeDialog(false);
			lockChecked = true; break;
		}
		if (!lockChecked) return Common::Error(Common::kUnknownError, "Entrance locked-door test was not exercised");
		debug("HD navigation: PASS: stairs/balcony route and %u unlocked door interaction round trips", roundTrips);
		debug("HD navigation: PASS: locked doorway reports locked and preserves the room");
		// Exercise the actual interaction and disk-save paths without touching the
		// player's quicksave slots. A fresh progress object simulates a restart.
		// Isolated inventories exercise recovered locks without granting keys
		// to the player's campaign or pretending their acquisition is implemented.
		}else if(!loadRoom())return Common::Error(Common::kReadingFailed,_status);
		const auto doorTo = [&](uint stage, uint room, uint code) -> int {
			for (uint i = 0; i < _doors.size(); ++i)
				if (_doors[i].enabled && _doors[i].stage == stage && _doors[i].room == room && (_doors[i].key&0x7f) == code) return i;
			return -1;
		};
		const auto finishDoorText = [&]() {
			for (uint i = 0; i < 16 && !_dialogPages.empty() && !_pendingDiscardKey; ++i) closeDialog(true);
		};
		if (_itemRules.doorKeys.size() != 23 || _itemRules.doorKeys[3].item != 45 ||
		    _itemRules.doorKeys[3].lockedMessage != 3 || _itemRules.doorKeys[3].usedMessage != 22)
			return Common::Error(Common::kUnknownError,"Original sword-lock tables differ");
		_progress = ProgressState();
		if (!_progress.inventory.addKey(45,1)) return Common::Error(Common::kUnknownError,"Cannot prepare isolated key test");
		int sword = doorTo(2,4,3);
		if (sword < 0 || _doors[sword].page != 1 || _itemRules.door(_doors[sword].key,1,_progress).message != 33 ||
		    !interactAtDoor(sword,1,6) || !_progress.campaign.get(4,1) || _dialogPages.empty())
			return Common::Error(Common::kUnknownError,"Sword unlock did not publish its original message and persistent flag");
		finishDoorText();
		if (_pendingDiscardKey != 45 || !dialogChoice()) return Common::Error(Common::kUnknownError,"Last-use key discard choice was not reached");
		closeDialog(false);
		bool exhaustedKey = false;
		for (uint i = 0; i < _progress.inventory.capacity; ++i)
			if (_progress.inventory.slots[i].item == 45 && _progress.inventory.slots[i].uses == 0) exhaustedKey = true;
		if (!exhaustedKey || !_dialogPages.empty() || !_progress.campaign.get(4,1))
			return Common::Error(Common::kUnknownError,"Declining key discard lost the key or unlock");
		const char *doorPrefix = "openre-hd-door-verify";
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-door-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-door-verify-b.sav");
		if (!saveProgress(doorPrefix)) return Common::Error(Common::kWritingFailed,_status);
		_progress = ProgressState();
		if (!loadProgress(doorPrefix) || !_progress.campaign.get(4,1) || _progress.inventory.count(45) != 1 ||
		    !interactAtDoor(sword,2,4)) return Common::Error(Common::kUnknownError,"Unlocked door/key did not survive disk reload");
		exhaustedKey = false;
		for (uint i = 0; i < _progress.inventory.capacity; ++i)
			if (_progress.inventory.slots[i].item == 45 && _progress.inventory.slots[i].uses == 0) exhaustedKey = true;
		if (!exhaustedKey) return Common::Error(Common::kUnknownError,"Key-use metadata did not survive v6 disk reload");
		const int backSword = doorTo(1,6,3);
		if (backSword < 0 || !interactAtDoor(backSword,1,6)) return Common::Error(Common::kUnknownError,"Reverse door did not share the unlock flag");
		_progress.inventory = Inventory(); _progress.inventory.addKey(45,1); _progress.campaign.set(6,45);
		if (_itemRules.door(3,2,_progress).message != 22) return Common::Error(Common::kUnknownError,"Examined key did not select its specific use message");
		const int gallery = doorTo(1,7,0);
		if (gallery < 0 || !interactAtDoor(gallery,1,7)) return Common::Error(Common::kUnknownError,"Cannot reach gallery sword-lock test");
		sword = doorTo(1,8,3);
		if (sword < 0 || _doors[sword].page != 2 || !interactAtDoor(sword,1,7))
			return Common::Error(Common::kUnknownError,"Gallery sword lock did not unlock");
		finishDoorText();
		if (_pendingDiscardKey != 45) return Common::Error(Common::kUnknownError,"Second sword lock has no discard choice");
		for (uint i = 0; i < 16 && !_dialogPages.empty(); ++i) closeDialog(true);
		if (_progress.inventory.count(45) || !_progress.campaign.get(4,2) || !interactAtDoor(sword,1,8))
			return Common::Error(Common::kUnknownError,"Discarded key did not leave a usable unlocked door");
		_progress = ProgressState();
		if (!loadRoom()) return Common::Error(Common::kReadingFailed,_status);
		const auto travel = [&](uint stage, uint room, uint code) {
			const int door = doorTo(stage,room,code);
			return door >= 0 && interactAtDoor(door,stage,room);
		};
		if (!travel(1,5,0) || !travel(1,3,0))
			return Common::Error(Common::kUnknownError,"Unlocked dining-to-west-corridor route failed: "+_status);
		const int reverseLatch = doorTo(1,3,22);
		if (reverseLatch < 0 || doorTo(1,3,21)>=0 || !interactAtDoor(reverseLatch,1,3) || _dialogPages.empty() || _progress.campaign.get(4,12))
			return Common::Error(Common::kUnknownError,"One-sided latch opened from its locked side");
		closeDialog(false);
		// The original room controller exposes only the current section's
		// ADR. Enter through the Keeper passage to reach the other side.
		if(!travel(1,14,0) || !travel(1,3,0))return Common::Error(Common::kUnknownError,"Opposite corridor section entry failed");
		const int latch=doorTo(1,3,21);
		if(latch<0 || doorTo(1,3,22)>=0)return Common::Error(Common::kUnknownError,"Corridor section did not switch active ADR sides");
		if (!interactAtDoor(latch,1,3) || !_progress.campaign.get(4,12))
			return Common::Error(Common::kUnknownError,"One-sided latch did not unlock");
		finishDoorText();
		if (!_dialogPages.empty() || !interactAtDoor(latch,1,3) || doorTo(1,3,22)!=reverseLatch || !interactAtDoor(reverseLatch,1,3) || !_dialogPages.empty())
			return Common::Error(Common::kUnknownError,"Opposite side did not retain the latch unlock");
		if(latchOnly){debug("HD corridor latch route: PASS original locked side, Keeper passage, opposite unlock and both internal crossings");return Common::kNoError;}
		// A high-bit-only mKey is unrestricted for normal Chris.
		if (!travel(1,14,0) || !travel(1,3,0) || !travel(1,1,0))
			return Common::Error(Common::kUnknownError,"High-bit-only door or western stair route failed: "+_status);
		const int smallKeyDoor = doorTo(1,2,1);
		if (smallKeyDoor < 0 || _doors[smallKeyDoor].page != 4 || !interactAtDoor(smallKeyDoor,1,1) || _dialogPages.empty())
			return Common::Error(Common::kUnknownError,"Small-key lock did not refuse missing key");
		closeDialog(false); _progress.inventory.add(44,2,Inventory::kMaxQuantity);
		if (!interactAtDoor(smallKeyDoor,1,1) || _pendingDoor != smallKeyDoor)
			return Common::Error(Common::kUnknownError,"Small-key confirmation did not open");
		closeDialog(false);
		if (_progress.inventory.count(44) != 2 || _progress.campaign.get(4,4))
			return Common::Error(Common::kUnknownError,"Declining small-key use changed progress");
		if (!interactAtDoor(smallKeyDoor,1,1)) return Common::Error(Common::kUnknownError,"Cannot reopen small-key prompt");
		for (uint i = 0; i < 16 && !_dialogPages.empty(); ++i) closeDialog(true);
		if (_progress.inventory.count(44) != 1 || !_progress.campaign.get(4,4) || _pendingDiscardKey ||
		    !interactAtDoor(smallKeyDoor,1,2) || !travel(1,1,0))
			return Common::Error(Common::kUnknownError,"Small-key consumption, transition or return failed: "+_status);
		if (!travel(1,0,0))
			return Common::Error(Common::kUnknownError,"Western medical-room round trip failed: "+_status);
		const auto boxFailure = [&](const char *message) { warning("HD item box: %s",message); return Common::Error(Common::kUnknownError,message); };
		_playerYaw = float(M_PI/2);
		for (uint step=0; step<100; ++step) {
			Math::Vector3d delta(15-_playerPosition.x(),0,190-_playerPosition.z());
			if (delta.length()<3) break;
			delta.normalize(); if (!moveInRoom(_collisionMesh,_playerPosition,delta*3)) return boxFailure("Medical-room chest approach is blocked");
		}
		if (currentItemBox()!=1 || currentInteraction()!=1) return boxFailure("Original operation-8 chest trigger was not reached");
		_progress.inventory.add(2); _progress.inventory.addKey(45,3); _progress.takeEmblem(); _progress.equipWeapon(2);
		const GameMessage *genericKeyName=itemMessage(45);
		if (!genericKeyName || genericKeyName->text.contains('<')) return boxFailure("Stored key name exposed an unevaluated message callback");
		_progress.campaign.set(6,45,true);
		const GameMessage *identifiedKeyName=itemMessage(45);
		if (!identifiedKeyName || identifiedKeyName->text.contains('<') || identifiedKeyName->id==genericKeyName->id)
			return boxFailure("Examined key did not select its identified name");
		_progress.campaign.set(6,45,false);
		_progress.startingStorageInitialized=true; // This isolated transfer fixture supplies its own box contents.
		interact(); if (!_boxOpen) return boxFailure("Item box did not open through Enter interaction");
		for(uint tick=0;tick<24;++tick)updateItemBox(100);
		const Math::Vector3d boxPosition = _playerPosition; _keys[0] = true;
		if (updatePlayer(100) || updateCameraPan(100) || (_playerPosition-boxPosition).length()>0.001f) return boxFailure("Item box did not freeze movement/camera");
		_keys[0] = false;
		while (_progress.inventory.slots[0].item) { _bagSelection=0; itemBoxKey(Common::KEYCODE_RETURN); for(uint tick=0;tick<4;++tick)updateItemBox(100); }
		if (_progress.inventory.count(2) || _progress.equippedWeapon || _progress.itemBox.count(2)!=1 || _progress.itemBox.count(69)!=1 || _progress.itemBox.count(45)!=1)
			return boxFailure("Storage lost ownership or retained an equipped stored weapon");
		const uint storedCursor=_boxSelection,bagCursor=_bagSelection;
		itemBoxKey(Common::KEYCODE_LEFT);
		if (!_boxPane || _boxSelection!=storedCursor || _bagSelection!=bagCursor) return boxFailure("Left did not enter storage while preserving both selections");
		itemBoxKey(Common::KEYCODE_PAGEDOWN);
		if (!_boxPane || _boxSelection!=MIN<uint>(ItemBox::kSlots-1,storedCursor+8)) return boxFailure("Item box paging failed");
		itemBoxKey(Common::KEYCODE_PAGEUP);
		if (_boxSelection!=storedCursor) return boxFailure("Item box page return lost its selection");
		Graphics::Surface boxScreen;
		for (uint height : {kWideHeight,kSceneHeight}) {
			boxScreen.create(kSceneWidth,height,Graphics::PixelFormat::createFormatRGBA32()); boxScreen.fillRect(boxScreen.getRect(),0); drawItemBox(boxScreen);
			if (height==kWideHeight && ConfMan.hasKey("hd_transition_capture")) {
				Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("item-box.png")).createWriteStream());
				if (!out || !Image::writePNG(*out,boxScreen)) { boxScreen.free(); return boxFailure("Cannot write item box verification capture"); }
			}
			boxScreen.free();
		}
		itemBoxKey(Common::KEYCODE_ESCAPE);
		const char *boxPrefix="openre-hd-box-verify";
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-box-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-box-verify-b.sav");
		if (!saveProgress(boxPrefix) || !travel(1,1,0) || !travel(1,0,0)) return boxFailure("Stored items could not survive the medical-room round trip");
		_progress=ProgressState();
		if (!loadProgress(boxPrefix) || _progress.itemBox.count(69)!=1 || _progress.itemBox.count(2)!=1) return boxFailure("Chest contents did not survive disk reload");
		openItemBox(); if (!_boxOpen) return boxFailure("Restored chest interaction was not reachable");
		for(uint tick=0;tick<24;++tick)updateItemBox(100);
		_boxPane=true;
		while (_progress.itemBox.slots[0].item) { _boxSelection=0; itemBoxKey(Common::KEYCODE_RETURN); for(uint tick=0;tick<4;++tick)updateItemBox(100); }
		if (_progress.inventory.count(69)!=1 || _progress.inventory.count(2)!=1 || _progress.inventory.count(45)!=1 || _progress.itemBox.count(69))
			return boxFailure("Chest retrieval lost or duplicated an item");
		bool storedKeyUses=false;
		for (uint i=0;i<_progress.inventory.capacity;++i) if (_progress.inventory.slots[i].item==45 && _progress.inventory.slots[i].uses==3) storedKeyUses=true;
		if (!storedKeyUses) return boxFailure("Storage/reload changed the key-use counter");
		itemBoxKey(Common::KEYCODE_ESCAPE);
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-box-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-box-verify-b.sav");
		_progress.startChris();
		if (!travel(1,1,0)) return boxFailure("Cannot leave medical room after chest replay");
		debug("HD item box: PASS: original trigger, collision approach, modal pause, deposit/withdraw/paging, stored weapon unequip, Emblem conservation, key metadata and v7 disk reload");
		const int mirrorLatch = doorTo(2,0x14,21);
		if (mirrorLatch < 0 || !interactAtDoor(mirrorLatch,1,1))
			return Common::Error(Common::kUnknownError,"Cannot unlock the mirror-corridor approach");
		finishDoorText();
		if (!interactAtDoor(mirrorLatch,2,0x14) || _pickups.size() != 4 || _pickups[0].item != 21 ||
		    _pickups[0].collectedBit != 105 || fabsf(_pickups[0].position.x()-25.3584f) > 0.01f ||
		    fabsf(_pickups[0].position.z()-280.0909f) > 0.01f)
			return Common::Error(Common::kUnknownError,"Original Golden Arrow initializer or mirror-corridor route failed: "+_status);
		if (!verifyRoomEnemy()) { warning("HD room enemy: %s",_status.c_str()); return Common::Error(Common::kUnknownError,_status); }
		const auto arrowPixels = [&]() {
			// Measure this item independently: other original pickups now
			// legitimately remain visible after the Arrow is collected.
			const Common::Array<RoomPickup> roomPickups=_pickups;
			_pickups.resize(1);
			uint pixels = 0; bool sampled[256] = {};
			for (uint region = 0; region < _cameraRegions.size(); ++region) {
				const CameraRegion &view = _cameraRegions[region];
				if (!view.enabled || sampled[view.cut]) continue;
				sampled[view.cut] = true;
				if (!loadBackground(view.cut)) { _pickups=roomPickups; return 0U; }
				Graphics::Surface rendered; rendered.copyFrom(_background);
				Common::Array<float> depth = _roomDepth;
				drawPickups(rendered,RoomProjection(_cameras[view.cut],kSceneWidth,kSceneHeight),depth,ActorFlash());
				for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)
					if (memcmp(rendered.getBasePtr(x,y),_background.getBasePtr(x,y),4)) ++pixels;
				rendered.free();
			}
			_pickups=roomPickups; return pixels;
		};
		const uint arrowVisible = arrowPixels();
		if (!arrowVisible) return Common::Error(Common::kUnknownError,"Golden Arrow model does not render against original room depth");
		// Follow the bent passage, then face the wall-mounted item from the
		// walkable side. Its AEV center is beyond the capsule's wall boundary.
		const Math::Vector2d arrowRoute[] = {Math::Vector2d(-100,-850),Math::Vector2d(-60,-700),
			Math::Vector2d(-60,-500),Math::Vector2d(-60,-300),Math::Vector2d(-60,0),Math::Vector2d(-60,150),Math::Vector2d(0,235)};
		for (uint point = 0; point < ARRAYSIZE(arrowRoute); ++point) {
			bool reached = false;
			for (uint step = 0; step < 2000; ++step) {
				Math::Vector3d delta(arrowRoute[point].getX()-_playerPosition.x(),0,arrowRoute[point].getY()-_playerPosition.z());
				if (delta.length() < 3) { reached = true; break; }
				delta.normalize(); _playerYaw = atan2f(delta.x(),delta.z());
				if (!moveInRoom(_collisionMesh,_playerPosition,delta*3)) break;
			}
			if (!reached) {
				warning("HD Golden Arrow: route point %u blocked at %.2f %.2f %.2f",point,_playerPosition.x(),_playerPosition.y(),_playerPosition.z());
				return Common::Error(Common::kUnknownError,"Cannot walk to the Golden Arrow trigger");
			}
		}
		_playerYaw = float(M_PI/2);
		if (currentInteraction() != 1) return Common::Error(Common::kUnknownError,"Cannot reach the Golden Arrow from the wall approach");
		interact();
		if (!_pendingPickup) return Common::Error(Common::kUnknownError,"Golden Arrow pickup prompt did not open");
		closeDialog(false);
		if (_progress.inventory.count(21) || _progress.campaign.get(3,105)) return Common::Error(Common::kUnknownError,"Cancelled Golden Arrow pickup changed progress");
		const Inventory beforeArrow = _progress.inventory;
		_progress.inventory = Inventory(); _progress.inventory.capacity = 1; _progress.inventory.add(2);
		interact(); closeDialog(true);
		if (_progress.inventory.count(21) || _progress.campaign.get(3,105)) return Common::Error(Common::kUnknownError,"Full-bag Golden Arrow pickup changed progress");
		_progress.inventory = beforeArrow;
		interact(); closeDialog(true);
		if (_progress.inventory.count(21) != 1 || !_progress.campaign.get(3,105)) return Common::Error(Common::kUnknownError,"Golden Arrow was not collected");
		interact();
		if (_pendingPickup) return Common::Error(Common::kUnknownError,"Golden Arrow can be collected twice");
		closeDialog(false);
		if (!saveProgress(doorPrefix)) return Common::Error(Common::kWritingFailed,_status);
		_progress = ProgressState();
		if (!loadProgress(doorPrefix) || _progress.inventory.count(21) != 1 || !_progress.campaign.get(3,105) ||
		    !_progress.campaign.get(4,23)) return Common::Error(Common::kUnknownError,"Golden Arrow and approach unlock did not survive disk reload");
		if (arrowPixels()) return Common::Error(Common::kUnknownError,"Collected Golden Arrow still renders after disk reload");
		debug("HD Golden Arrow: PASS: %u visible model pixels, source placement, approach latch, collision route, cancel/full-bag/take/duplicate and disk reload",arrowVisible);
		if (!verifyItemExamination()) return Common::Error(Common::kUnknownError,_status);
		if (!verifyGraveyard()) { warning("HD graveyard: %s",_status.c_str()); return Common::Error(Common::kUnknownError,_status); }
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-door-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-door-verify-b.sav");
		}
		_progress = ProgressState();
		if (!loadRoom()) return Common::Error(Common::kReadingFailed,_status);
		if(!lateOnly)debug("HD door: PASS: original tables; two sword locks/discard choices/v6 disk reload; persistent two-sided latch; high-bit-only door; Old Key refusal/cancel/use and western room round trips");
		const char *testPrefix = "openre-hd-verify";
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-verify-b.sav");
		_progress = ProgressState();
		const auto enterDining = [&]() {
			for (uint i = 0; i < _doors.size(); ++i)
				if (_doors[i].enabled && !_doors[i].key && _doors[i].stage == 1 && _doors[i].room == 5) return interactAtDoor(i,1,5);
			return false;
		};
		if (!enterDining() || _events.size() != 20)
			return Common::Error(Common::kUnknownError,"Dining interaction resource verification failed: " + _status);
		if (!_thunder.enabled || _thunder.directions.size() != 6 || fabsf(_thunder.color.y()-10) > 0.001f)
			return Common::Error(Common::kUnknownError,"Dining Thunder_Light profile differs from the observed resource");
		const uint diningView = _cameraIndex;
		uint flashViews = 0;
		const uint diningCuts[] = {0,1,2,3,4,10};
		for (uint i = 0; i < ARRAYSIZE(diningCuts); ++i) {
			const uint cut = diningCuts[i];
			if (!loadBackground(cut)) return Common::Error(Common::kReadingFailed,_status);
			const float expectedRange = cut == 0 ? 0.5f : cut == 1 ? 0.1f : cut == 10 ? 0.3f : 0.01f;
			if (fabsf(_cutScreen.scrollRange-expectedRange) > 0.00001f || _cutScreen.rangeOffset != 0 ||
			    _cutScreen.playerScroll != (cut != 10) || _cutScreen.offsetY != (cut == 10 ? 0 : 90))
				return Common::Error(Common::kUnknownError,"Dining per-view follow parameters differ from original records");
			if (cut == 10) {
				if (_lightningBackdrop.empty()) return Common::Error(Common::kUnknownError,"Authored dining cut10 lost its lightning layer");
				if (_cutScreen.playerScroll || _cutScreen.offsetY != 0) return Common::Error(Common::kUnknownError,"Fixed dining cut lost original scroll settings");
				const Math::Vector3d previousPosition = _playerPosition;
				_playerPosition = Math::Vector3d(20,0,0); updateCameraPan(0);
				_playerPosition = Math::Vector3d(800,0,0); updateCameraPan(1000);
				_playerPosition = previousPosition;
				if (_cameraPan.top() != 0) return Common::Error(Common::kUnknownError,"Fixed dining cut followed movement");
				continue;
			}
			Graphics::Surface blended;
			blended.create(kSceneWidth,kSceneHeight,_background.format);
			if (!blendLightning(blended,_background,_lightningBackdrop,0)) return Common::Error(Common::kUnknownError,"Missing cached lightning frame");
			for (uint y = 0; y < kSceneHeight; ++y) {
				if (memcmp(blended.getBasePtr(0,y),_background.getBasePtr(0,y),kScenePitch)) return Common::Error(Common::kUnknownError,"Zero flash changed the base image");
			}
			blendLightning(blended,_background,_lightningBackdrop,255);
			uint changed = 0;
			uint64 baseSum = 0, brightSum = 0;
			for (uint y = 0; y < kSceneHeight; ++y) {
				if (memcmp(blended.getBasePtr(0,y),_lightningBackdrop.data()+y*kScenePitch,kScenePitch)) return Common::Error(Common::kUnknownError,"Peak flash differs from source frame");
				for (uint x = 0; x < kSceneWidth; ++x) {
					byte r,g,b,fr,fg,fb;
					_background.format.colorToRGB(READ_UINT32(_background.getBasePtr(x,y)),r,g,b);
					blended.format.colorToRGB(READ_UINT32(blended.getBasePtr(x,y)),fr,fg,fb);
					baseSum += r+g+b; brightSum += fr+fg+fb;
					if (r != fr || g != fg || b != fb) ++changed;
				}
			}
			blended.free();
			if (changed < 50000 || brightSum < baseSum+5000000) return Common::Error(Common::kUnknownError,"Dining alternate is not a bright lightning frame");
			++flashViews;
		}
		if (!loadBackground(diningView)) return Common::Error(Common::kReadingFailed,_status);
		Graphics::Surface actorBase,actorFlash;
		actorBase.create(kSceneWidth,kSceneHeight,_background.format); actorFlash.create(kSceneWidth,kSceneHeight,_background.format);
		actorBase.fillRect(actorBase.getRect(),0); actorFlash.fillRect(actorFlash.getRect(),0);
		ActorFlash flash; flash.color = _thunder.color; flash.direction = _thunder.direction(_cameraIndex); flash.strength = 1;
		const RoomProjection diningProjection(_cameras[_cameraIndex],kSceneWidth,kSceneHeight);
		Common::Array<float> actorDepth = _roomDepth;
		drawPlayer(actorBase,_playerMesh,diningProjection,_playerPosition,_playerYaw,actorDepth,&_playerMaterials,&_playerTextures,&_pose);
		actorDepth = _roomDepth;
		drawPlayer(actorFlash,_playerMesh,diningProjection,_playerPosition,_playerYaw,actorDepth,&_playerMaterials,&_playerTextures,&_pose,&flash);
		uint brighter = 0;
		for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x) {
			byte r,g,b,fr,fg,fb;
			actorBase.format.colorToRGB(READ_UINT32(actorBase.getBasePtr(x,y)),r,g,b);
			actorFlash.format.colorToRGB(READ_UINT32(actorFlash.getBasePtr(x,y)),fr,fg,fb);
			if (fr+fg+fb > r+g+b) ++brighter;
		}
		actorBase.copyFrom(_background);
		blendLightning(actorBase,_background,_lightningBackdrop,255);
		actorDepth = _roomDepth;
		drawPlayer(actorBase,_playerMesh,diningProjection,_playerPosition,_playerYaw,actorDepth,&_playerMaterials,&_playerTextures,&_pose,&flash);
		Graphics::Surface wideScene; wideScene.create(kWideWidth,kWideHeight,actorBase.format);
		for (uint top = 0; top <= kWidePanRange; top += kWidePanCenter) {
			if (!cropScene(actorBase,wideScene,top)) return Common::Error(Common::kUnknownError,"Cannot crop original scene to 16:9");
			for (uint y = 0; y < kWideHeight; ++y)
				if (memcmp(wideScene.getBasePtr(0,y),actorBase.getBasePtr(0,y+top),kScenePitch)) return Common::Error(Common::kUnknownError,"Scene layers moved out of registration during camera pan");
		}
		wideScene.free(); actorBase.free(); actorFlash.free();
		if (brighter < 20) return Common::Error(Common::kUnknownError,"Lightning did not light the posed character");
		debug("HD lightning: PASS: %u cached source flash frames, exact blend endpoints, disabled cut excluded; %u posed actor pixels brighten",flashViews,brighter);
		uint diningUp = 0, diningDown = 0;
		const auto walkTo = [&](float x, float z) {
			for (uint step = 0; step < 3000; ++step) {
				Math::Vector3d delta(x-_playerPosition.x(),0,z-_playerPosition.z());
				if (delta.length() < 3) return true;
				delta.normalize();
				if (!moveInRoom(_collisionMesh,_playerPosition,delta*3)) {
					warning("HD interaction: route to (%.1f,%.1f) stopped at (%.1f,%.1f,%.1f)",x,z,_playerPosition.x(),_playerPosition.y(),_playerPosition.z()); return false;
				}
				const int cut = selectCamera(_cameraRegions,_playerPosition,_cameraIndex);
				const uint previousTop = _cameraPan.top();
				const bool sameCut = cut == int(_cameraIndex);
				if (!sameCut && !loadBackground(cut)) return false;
				updateCameraPan(33);
				if (sameCut && _cameraPan.top() < previousTop) ++diningUp;
				if (sameCut && _cameraPan.top() > previousTop) ++diningDown;
			}
			return false;
		};
		const auto pickupFailure = [&](const char *message) { warning("HD world pickup: %s",message); return Common::Error(Common::kUnknownError,message); };
		if (_pickups.size() != 4 || _pickups[3].item != 73 || _pickups[3].collectedBit != 130 || _pickups[0].item != 68 || _pickups[0].quantity != 3 || _pickups[0].collectedBit != 177 ||
		    fabsf(_pickups[0].position.x()-526.5418f) > 0.01f || _pickups[0].position.y() != 80 ||
		    fabsf(_pickups[0].position.z()-69.8324f) > 0.01f || !itemMessage(68) || itemMessage(68)->id != 228)
			return pickupFailure("Original ribbon initializer, AEV placement or item text differs");
		// Render the same world-object path used by draw(), with original depth.
		// Collected state must suppress all color/depth writes in every view.
		const auto pickupPixels = [&](uint bit) {
			Graphics::Surface image; image.copyFrom(_background);
			Common::Array<float> depth = _roomDepth; ActorFlash ambient;
			drawPickups(image,RoomProjection(_cameras[_cameraIndex],kSceneWidth,kSceneHeight),depth,ambient);
			Graphics::Surface collected; collected.copyFrom(_background); depth = _roomDepth;
			const bool wasCollected = _progress.campaign.get(3,bit);
			_progress.campaign.set(3,bit);
			drawPickups(collected,RoomProjection(_cameras[_cameraIndex],kSceneWidth,kSceneHeight),depth,ambient);
			_progress.campaign.set(3,bit,wasCollected);
			uint changed = 0;
			for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)
				if (READ_UINT32(image.getBasePtr(x,y)) != READ_UINT32(collected.getBasePtr(x,y))) ++changed;
			image.free(); collected.free(); return changed;
		};
		uint visiblePickup = 0, visibleEmblem = 0;
		for (uint i = 0; i < ARRAYSIZE(diningCuts); ++i) {
			if (!loadBackground(diningCuts[i])) return Common::Error(Common::kReadingFailed,_status);
			visiblePickup += pickupPixels(177); visibleEmblem += pickupPixels(132);
		}
		if (!visiblePickup || !visibleEmblem) return pickupFailure("The original pickup mesh is not visible in any walking view");
		if (!loadBackground(diningView) || !walkTo(750,-230) || !walkTo(750,70) || !walkTo(650,70))
			return pickupFailure("Cannot walk from the dining entrance to the typewriter pickup");
		_playerYaw = float(-M_PI/2);
		const uint pickupEffects = _sound->effectsPlayed();
		interact();
		if (!_pendingPickup || _pendingWorldPickup != 0 || _dialogPages.empty()) return pickupFailure("Ribbon pickup prompt was not reached");
		closeDialog(false);
		if (_progress.inventory.count(68) || _progress.campaign.get(3,177) || _sound->effectsPlayed() != pickupEffects+1)
			return pickupFailure("Cancelling the pickup changed ownership or played its pickup cue");
		_progress.inventory = Inventory(); _progress.inventory.add(34,6);
		interact(); closeDialog(true);
		if (_progress.inventory.count(68) || _progress.campaign.get(3,177) || _progress.inventory.count(34) != 6)
			return pickupFailure("Full-inventory refusal changed the object or contents");
		_progress.inventory = Inventory(); _progress.inventory.add(68,4,Inventory::kMaxQuantity); _progress.inventory.add(34,5);
		interact(); closeDialog(true);
		if (_progress.inventory.count(68) != 7 || !_progress.campaign.get(3,177)) return pickupFailure("An existing ribbon stack in a full bag could not receive the pickup");
		_progress.startChris(); interact(); closeDialog(true);
		if (_progress.inventory.count(68) != 3 || !_progress.campaign.get(3,177)) return pickupFailure("Original ribbon quantity was not collected");
		interact();
		if (_pendingPickup) return pickupFailure("Collected ribbons can be taken twice");
		if (!_dialogPages.empty()) closeDialog(false);
		const char *pickupPrefix = "openre-hd-pickup-verify";
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-pickup-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-pickup-verify-b.sav");
		_progress.campaign.set(1,300); // Isolated proof that other flag banks persist too.
		if (!saveProgress(pickupPrefix)) return Common::Error(Common::kWritingFailed,_status);
		_progress = ProgressState();
		if (!loadRoom() || !loadProgress(pickupPrefix) || _progress.inventory.count(68) != 3 ||
		    !_progress.campaign.get(3,177) || !_progress.campaign.get(1,300)) return pickupFailure("Pickup ownership or campaign flags did not survive restart/disk reload");
		for (uint i = 0; i < ARRAYSIZE(diningCuts); ++i) {
			if (!loadBackground(diningCuts[i])) return Common::Error(Common::kReadingFailed,_status);
			if (pickupPixels(177)) return pickupFailure("The collected item still renders after save/reload");
		}
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-pickup-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-pickup-verify-b.sav");
		_progress.campaign.set(1,300,false);
		debug("HD world pickup: PASS: original model visible in walking views (%u pixels); collision route, cancel/full/stack/take callbacks, original quantity, duplicate prevention and campaign flag persistence; Emblem source model visible (%u pixels)",visiblePickup,visibleEmblem);
		const auto typewriterFailure = [&](const char *message) { warning("HD typewriter: %s",message); return Common::Error(Common::kUnknownError,message); };
		if (!walkTo(650,250) || !walkTo(528,250))
			return typewriterFailure("Cannot reach the original dining typewriter trigger");
		_playerYaw = 0;
		if (currentTypewriter() != 18) return typewriterFailure("Typewriter cannot be reached from its collision-safe front side");
		if (!findMessageById(_commonMessages,57) || findMessageById(_commonMessages,57)->label != "typewriter_sel" ||
		    !findMessageById(_commonMessages,58) || findMessageById(_commonMessages,58)->label != "ink_ribbon_not_sel" ||
		    !findMessageById(_saveMessages,29) || findMessageById(_saveMessages,29)->text != "Save complete.")
			return typewriterFailure("Original typewriter/save text IDs differ");
		const Common::String normalSaveFamily = _saveFamily;
		_saveFamily = "openre-hd-typewriter-verify";
		const auto cleanTypewriterSaves = [&]() {
			for (uint i = 1; i <= 8; ++i) for (uint generation = 0; generation < 2; ++generation) {
				saveManager.clearError(); saveManager.removeSavefile(Common::String::format("%s-%u-%c.sav",_saveFamily.c_str(),i,generation ? 'b' : 'a'));
			}
		};
		cleanTypewriterSaves();
		const Inventory ribbons = _progress.inventory;
		for (uint i = 0; i < _progress.inventory.capacity; ++i)
			if (_progress.inventory.slots[i].item == 68) _progress.inventory.remove(i,_progress.inventory.slots[i].quantity);
		interact();
		if (_pendingTypewriter || _dialogPages.size() != 2 || _saveMenuMode != kSaveMenuNone) return typewriterFailure("Ribbon-free typewriter did not show the original refusal");
		closeDialog(false); _progress.inventory = ribbons;
		interact();
		if (!_pendingTypewriter || _dialogPages.size() != 3) return typewriterFailure("Typewriter did not open the original three-page choice");
		closeDialog(true); closeDialog(true); closeDialog(false);
		if (_saveMenuMode != kSaveMenuNone || _progress.inventory.count(68) != 3 || _progress.saveCount) return typewriterFailure("Declining the typewriter spent a ribbon");
		interact(); while (!_dialogPages.empty()) closeDialog(true);
		if (_saveMenuMode != kSaveMenuWrite || _progress.inventory.count(68) != 3 || _progress.saveCount) return typewriterFailure("Opening the save menu changed inventory or count");
		const Math::Vector3d typingPosition = _playerPosition;
		_keys[0] = true;
		if (updatePlayer(100) || updateCameraPan(100) || (_playerPosition-typingPosition).length() > 0.001f)
			return typewriterFailure("The character/camera moves while selecting a save slot");
		_keys[0] = false; saveMenuKey(Common::KEYCODE_ESCAPE);
		if (_progress.inventory.count(68) != 3 || _progress.saveCount) return typewriterFailure("Cancelling the save menu consumed a ribbon");
		_inventoryOpen = true; _inventorySelection = 1; useInventoryItem();
		if (_inventoryOpen || !_pendingTypewriter) return typewriterFailure("Using the owned Ink Ribbon at the typewriter did not open its choice");
		while (!_dialogPages.empty()) closeDialog(true);
		saveMenuKey(Common::KEYCODE_UP);
		if (_saveSelection != 7) return typewriterFailure("Eight-slot selection did not wrap to slot eight");
		saveMenuKey(Common::KEYCODE_RETURN);
		if (_saveMenuMode != kSaveMenuNone || _progress.inventory.count(68) != 2 || _progress.saveCount != 1)
			return typewriterFailure("First slot save did not consume one ribbon and advance the save count");
		interact(); while (!_dialogPages.empty()) closeDialog(true); saveMenuKey(Common::KEYCODE_RETURN);
		if (_saveMenuMode != kSaveMenuNone || _progress.inventory.count(68) != 1 || _progress.saveCount != 2)
			return typewriterFailure("Second independent slot did not preserve its own data");
		interact(); while (!_dialogPages.empty()) closeDialog(true); saveMenuKey(Common::KEYCODE_RETURN);
		if (!_pendingSlotAction || _dialogPages.empty()) return typewriterFailure("Occupied save slot did not request overwrite confirmation");
		closeDialog(false);
		if (_saveMenuMode != kSaveMenuWrite || _progress.inventory.count(68) != 1 || _progress.saveCount != 2)
			return typewriterFailure("Declining overwrite changed progress");
		saveMenuKey(Common::KEYCODE_RETURN); closeDialog(true);
		if (_saveMenuMode != kSaveMenuNone || _progress.inventory.count(68) || _progress.saveCount != 3)
			return typewriterFailure("Confirmed overwrite did not commit the last ribbon and count");
		interact();
		if (_pendingTypewriter || _dialogPages.size() != 2) return typewriterFailure("An empty ribbon stack still permits typewriter saves");
		closeDialog(false);
		openSaveMenu(kSaveMenuLoad); saveMenuKey(Common::KEYCODE_UP); saveMenuKey(Common::KEYCODE_RETURN);
		if (!_pendingSlotAction || _dialogPages.empty() || dialogRevealing()) return typewriterFailure("Load confirmation was not immediately ready to accept");
		closeDialog(false);
		if (_saveMenuMode != kSaveMenuLoad || _progress.inventory.count(68) || _progress.saveCount != 3)
			return typewriterFailure("Declining a load changed the current campaign");
		saveMenuKey(Common::KEYCODE_ESCAPE); _progress = ProgressState();
		if (!loadRoom()) return Common::Error(Common::kReadingFailed,_status);
		openSaveMenu(kSaveMenuLoad); saveMenuKey(Common::KEYCODE_UP); saveMenuKey(Common::KEYCODE_RETURN);
		if (!_pendingSlotAction || dialogRevealing()) return typewriterFailure("Fresh load confirmation requires an extra text-reveal press");
		closeDialog(true);
		if (_saveMenuMode != kSaveMenuNone || _pendingSlotAction || !_dialogPages.empty() || _room != 5 || _progress.inventory.count(68) != 2 || _progress.saveCount != 1 || !_progress.campaign.get(3,177))
			return typewriterFailure("Accepting one confirmation did not restore the selected saved slot from disk");
		openSaveMenu(kSaveMenuLoad); saveMenuKey(Common::KEYCODE_DOWN); saveMenuKey(Common::KEYCODE_RETURN);
		if (_pendingSlotAction || _saveMenuNotice.empty() || _progress.saveCount != 1) return typewriterFailure("Empty load slot did not preserve live state");
		saveMenuKey(Common::KEYCODE_ESCAPE);
		cleanTypewriterSaves(); _saveFamily = normalSaveFamily;
		debug("HD typewriter: PASS: original trigger/messages, collision route, ribbon refusal, decline/menu/overwrite cancellation, eight-slot selection, three committed saves/counts, restart and selected-slot disk load");
		if (!walkTo(750,70)) return pickupFailure("Cannot leave the typewriter pickup area");
		if (!walkTo(750,-230) || !walkTo(20,-270))
			return Common::Error(Common::kUnknownError,"Cannot walk from dining entrance to painting");
		_playerYaw = float(M_PI);
		const uint examinationEffects = _sound->effectsPlayed();
		interact();
		if (_dialogPages.size() != 3 || !(_progress.flags & kPictureExamined) || _cameraIndex != 1 || _sound->effectsPlayed() != examinationEffects+1)
			return Common::Error(Common::kUnknownError,"Painting examination did not open its original pages");
		const Math::Vector3d readingPosition = _playerPosition;
		_keys[0] = true;
		if (updatePlayer(100) || updateCameraPan(100) || (_playerPosition-readingPosition).length() > 0.001f)
			return Common::Error(Common::kUnknownError,"Player moves during examination");
		while (!_dialogPages.empty()) closeDialog(true);
		if (!saveProgress(testPrefix)) return Common::Error(Common::kWritingFailed,_status);
		if (!walkTo(-700,-240) || !walkTo(-800,0))
			return Common::Error(Common::kUnknownError,"Cannot walk from painting to fireplace");
		_playerYaw = float(-M_PI/2); interact();
		if (!_pendingPickup || _dialogPages.empty() || _cameraIndex != 3) return Common::Error(Common::kUnknownError,"Emblem pickup prompt or fireplace camera was not reachable");
		const uint cancelledEffects = _sound->effectsPlayed();
		closeDialog(false);
		if (_progress.hasEmblem() || _sound->effectsPlayed() != cancelledEffects) return Common::Error(Common::kUnknownError,"Cancelling pickup granted the item or played its pickup sound");
		interact(); closeDialog(true);
		if (!_progress.hasEmblem() || pickupPixels(132) || _sound->effectsPlayed() != cancelledEffects+2) return Common::Error(Common::kUnknownError,"Emblem pickup did not update inventory or play its effects");
		interact();
		if (_pendingPickup || _dialogPages.empty()) return Common::Error(Common::kUnknownError,"Collected emblem can be taken twice");
		closeDialog(false);
		if (!walkTo(-700,-240) || !walkTo(750,-230) || !walkTo(930,0))
			return Common::Error(Common::kUnknownError,"Cannot return from fireplace to dining exit");
		bool backInHall = false;
		for (uint i = 0; i < _doors.size(); ++i) {
			if (_doors[i].stage == 1 && _doors[i].room == 6) { backInHall = interactAtDoor(i,1,6); break; }
		}
		if (!backInHall || !_progress.hasEmblem() || !saveProgress(testPrefix))
			return Common::Error(Common::kUnknownError,"Dining return or persistent save failed: " + _status);
		const Math::Vector3d savedPosition = _playerPosition;
		_progress = ProgressState();
		if (!loadRoom() || !loadProgress(testPrefix) || _room != 6 || _progress.flags != 3 || (_playerPosition-savedPosition).length() > 0.01f)
			return Common::Error(Common::kUnknownError,"Native progress did not survive a session reset");
		if (!enterDining() || !walkTo(750,-230) || !walkTo(-700,-240) || !walkTo(-800,0))
			return Common::Error(Common::kUnknownError,"Cannot re-enter dining room after loading");
		_playerYaw = float(-M_PI/2); interact();
		if (_pendingPickup || _dialogPages.empty() || !_progress.hasEmblem())
			return Common::Error(Common::kUnknownError,"Collected-room state was lost after save/load and re-entry");
		closeDialog(false);
		// Damage only our disposable newer slot; the earlier examination save
		// must remain loadable. With both damaged, the live scene must survive.
		for (uint damage = 0; damage < 2; ++damage) {
			saveManager.clearError();
			Common::OutSaveFile *broken = saveManager.openForSaving(damage ? "openre-hd-verify-a.sav" : "openre-hd-verify-b.sav");
			if (!broken) return Common::Error(Common::kWritingFailed,"Cannot create disposable damaged save");
			broken->writeUint32LE(0); broken->finalize(); const bool failed = broken->err(); delete broken;
			if (failed) return Common::Error(Common::kWritingFailed,"Cannot finish disposable damaged save");
			const uint previousFlags = _progress.flags;
			const Math::Vector3d previousPosition = _playerPosition;
			const bool loaded = loadProgress(testPrefix);
			if (!damage && (!loaded || _room != 5 || _progress.flags != kPictureExamined))
				return Common::Error(Common::kUnknownError,"Damaged newest save did not fall back to previous progress");
			if (damage && (loaded || _progress.flags != previousFlags || (_playerPosition-previousPosition).length() > 0.001f))
				return Common::Error(Common::kUnknownError,"Invalid saves changed the live state");
		}
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-verify-b.sav");
		debug("HD gameplay: PASS: dining route, 3-page painting, cancelled/confirmed pickup, no duplicate item, hall return, disk reload, room re-entry and damaged-save recovery");

		// Inventory actions use the same selected-slot and AEV reach checks as UI.
		if (!walkTo(-700,-240) || !walkTo(-800,0)) return Common::Error(Common::kUnknownError,"Cannot reach fireplace for inventory verification");
		_playerYaw = float(-M_PI/2);
		_progress = ProgressState();
		if (!_progress.inventory.add(34,6)) return Common::Error(Common::kUnknownError,"Cannot prepare a full inventory");
		interact(); closeDialog(true);
		if (_progress.hasEmblem() || !_progress.canTakeEmblem() || _progress.flags || _progress.inventory.count(34) != 6)
			return Common::Error(Common::kUnknownError,"A full-inventory pickup changed world or inventory state");
		_progress = ProgressState(); interact(); closeDialog(true);
		if (!_progress.hasEmblem()) return Common::Error(Common::kUnknownError,"Emblem could not be collected into an empty slot");
		_inventorySelection = 0; _inventoryOpen = true; _playerYaw = float(M_PI/2); useInventoryItem();
		if (!_inventoryOpen || _pendingUseItem || !_progress.hasEmblem()) return Common::Error(Common::kUnknownError,"An item was used while facing away from its trigger");
		_playerYaw = float(-M_PI/2); useInventoryItem();
		if (_inventoryOpen || _pendingUseItem != 69 || _dialogPages.empty()) return Common::Error(Common::kUnknownError,"The original item-use region did not open confirmation");
		closeDialog(false);
		if (!_progress.hasEmblem() || (_progress.flags & kEmblemPlaced)) return Common::Error(Common::kUnknownError,"Cancelled item use consumed the emblem");
		_inventoryOpen = true; useInventoryItem(); closeDialog(true);
		if (_progress.hasEmblem() || !(_progress.flags & kEmblemPlaced) || !_progress.canTakeEmblem() || !pickupPixels(132))
			return Common::Error(Common::kUnknownError,"Confirmed placement did not move the emblem into the room");
		const char *inventoryPrefix = "openre-hd-inventory-verify";
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-inventory-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-inventory-verify-b.sav");
		if (!saveProgress(inventoryPrefix)) return Common::Error(Common::kWritingFailed,_status);
		_progress = ProgressState();
		if (!loadRoom() || !loadProgress(inventoryPrefix) || _room != 5 || _progress.hasEmblem() || !(_progress.flags & kEmblemPlaced))
			return Common::Error(Common::kUnknownError,"Placed-item state did not survive room changes and disk reload");
		interact(); closeDialog(true);
		if (!_progress.hasEmblem() || _progress.inventory.count(69) != 1 || (_progress.flags & kEmblemPlaced))
			return Common::Error(Common::kUnknownError,"A placed emblem could not be taken back exactly once");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-inventory-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-inventory-verify-b.sav");
		if (!diningUp || !diningDown) return Common::Error(Common::kUnknownError,"Dining routes did not exercise runtime panning in both directions");
		debug("HD camera pan: PASS: dining runtime has %u upward and %u downward updates; modal pause and complete scene crop preserved",diningUp,diningDown);
		debug("HD inventory: PASS: capacity refusal, selected-slot item use, wrong-facing rejection, cancelled/confirmed placement, disk reload and exact re-pickup");
		_progress.startChris(); _inventoryOpen = true; _inventorySelection = 0; useInventoryItem();
		if (_progress.equippedWeapon != 2 || _progress.personalItem != 77 || _progress.inventory.count(77) ||
		    !findMessage(_itemMessages,itemMessageLabel(2).c_str()))
			return Common::Error(Common::kUnknownError,"Starter knife equip or separate lighter state failed");
		const char *equipmentPrefix = "openre-hd-equipment-verify";
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-equipment-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-equipment-verify-b.sav");
		if (!saveProgress(equipmentPrefix)) return Common::Error(Common::kWritingFailed,_status);
		_progress = ProgressState();
		if (!loadProgress(equipmentPrefix) || _progress.equippedWeapon != 2 || _progress.inventory.count(2) != 1 || _progress.personalItem != 77)
			return Common::Error(Common::kUnknownError,"Equipment did not survive disk reload");
		_inventoryOpen = true; _inventorySelection = 0; useInventoryItem(); _inventoryOpen = false;
		if (_progress.equippedWeapon || _progress.inventory.count(2) != 1 || _progress.inventory.count(77))
			return Common::Error(Common::kUnknownError,"Unequipping changed owned or personal items");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-equipment-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-equipment-verify-b.sav");
		debug("HD equipment: PASS: knife/lighter original icons and knife text, six-slot starter state, equip/unequip and verified native disk reload");

		const auto itemFailure = [&](const char *message) { warning("HD item rules: %s",message); return Common::Error(Common::kUnknownError,message); };
		const GameMessage *chrisKnife = itemMessage(2,1), *herbDescription = itemMessage(35,1);
		if (!chrisKnife || chrisKnife->id != 74 || chrisKnife->label != "item0021" ||
		    !herbDescription || herbDescription->id != 149 || !itemMessage(39) || itemMessage(39)->id != 152 ||
		    !itemMessage(39,1) || itemMessage(39,1)->id != 155 || !_itemRules.get(34) || _itemRules.get(34)->recipes.size() != 5)
			return itemFailure("Original item definition text or recipe mapping failed");
		const uint recipes[][3] = {
			{34,34,37},{34,35,39},{34,36,41},{34,37,38},{34,41,42},
			{35,34,39},{35,41,40},{36,34,41},{36,37,42},{36,39,40},
			{37,34,38},{37,36,42},{39,36,40},{41,34,42},{41,35,40},{64,65,53},{65,64,53},{32,129,71},{129,32,71}
		};
		for (uint i = 0; i < ARRAYSIZE(recipes); ++i) {
			Inventory bag; bag.capacity = 2;
			if (!bag.add(recipes[i][0]) || !bag.add(recipes[i][1]) || !_itemRules.combine(bag,0,1) ||
			    bag.slots[0].item || bag.slots[1].item != recipes[i][2] || bag.slots[1].quantity != 1)
				return itemFailure("Recovered two-object combination failed");
		}
		_progress.startChris(); _progress.inventory.add(34); _progress.inventory.add(35);
		_inventoryOpen = true; _combineSource = -1; _inventorySelection = 0; combineInventoryItems();
		_inventorySelection = 2; combineInventoryItems();
		if (_combineSource != 0 || _progress.inventory.count(2) != 1 || _progress.inventory.count(35) != 1)
			return itemFailure("Invalid UI combination changed the inventory");
		_inventorySelection = 0; combineInventoryItems();
		if (_combineSource >= 0) return itemFailure("Combination cancellation failed");
		_inventorySelection = 1; combineInventoryItems();
		_inventorySelection = 2;
		const uint beforeCombine = _sound->effectsPlayed(); combineInventoryItems();
		if (_combineSource >= 0 || _progress.inventory.count(34) || _progress.inventory.count(35) ||
		    _progress.inventory.count(39) != 1 || _progress.inventory.count(2) != 1 || _sound->effectsPlayed() != beforeCombine+1)
			return itemFailure("Inventory UI combination callback failed");
		_inventoryOpen = false;
		const char *combinePrefix = "openre-hd-combine-verify";
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-combine-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-combine-verify-b.sav");
		if (!saveProgress(combinePrefix)) return Common::Error(Common::kWritingFailed,_status);
		_progress = ProgressState();
		if (!loadProgress(combinePrefix) || _progress.inventory.count(39) != 1 || _progress.inventory.count(34) || _progress.inventory.count(35))
			return itemFailure("Combined item did not survive native save/reload");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-combine-verify-a.sav");
		saveManager.clearError(); saveManager.removeSavefile("openre-hd-combine-verify-b.sav");
		debug("HD item rules: PASS: original Chris knife/shared herb text IDs; %u directed recipes, UI rejection/cancel/combination, original icon and disk reload",uint(ARRAYSIZE(recipes)));
		if (!loadRoom() || !_audioStatus.empty() || !_sound->ready()) return Common::Error(Common::kReadingFailed,"Audio initialization failed: "+_audioStatus);
		const uint stepsBefore = _sound->stepsPlayed();
		_keys[0] = true;
		for (uint i = 0; i < 12; ++i) updatePlayer(100);
		_keys[0] = false; updatePlayer(100);
		if (_sound->stepsPlayed() <= stepsBefore) { warning("HD audio: Walking did not fire motion-synchronized footstep sounds"); return Common::Error(Common::kUnknownError,"Walking did not fire motion-synchronized footstep sounds"); }
		const uint idleSteps = _sound->stepsPlayed();
		for (uint i = 0; i < 12; ++i) updatePlayer(100);
		if (_sound->stepsPlayed() != idleSteps || !_sound->verify(_audioStatus)) { warning("HD audio: %s",_audioStatus.c_str()); return Common::Error(Common::kUnknownError,"Audio verification failed: "+_audioStatus); }
		debug("HD audio: PASS: real movement triggers footsteps, idle does not; original decoding, loops, room transitions, mixer consumption and pause verified");
		debug("HD scene: PASS: player mesh/materials, collision, camera regions, door records and gameplay depth maps decoded");
		return Common::kNoError;
		};
		const Common::Error verification=verifyHeadless();
		if(verification.getCode()!=Common::kNoError)warning("HD full verification failure: %s",verification.getDesc().c_str());
		return verification;
	}

	const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
	initGraphics(kSceneWidth, screenHeight(_wide), &format);
	if (!loadRoom())
		return Common::Error(Common::kReadingFailed, _status);
	if (!ConfMan.get("hd_custom_room").empty() && !loadCustomRoom())
		return Common::Error(Common::kReadingFailed,_status);
	_inventoryOpen = ConfMan.getBool("hd_probe_inventory_preview");
	if (ConfMan.getBool("hd_probe_lightning_preview")) {
		RoomDoor dining;
		for (uint i = 0; i < _doors.size(); ++i)
			if (_doors[i].stage == 1 && _doors[i].room == 5 && !_doors[i].key) dining = _doors[i];
		if (dining.room != 5 || !loadRoom(1,5,&dining.destination,dining.cut,dining.yaw)) return Common::Error(Common::kReadingFailed,_status);
		_showInfo = false;
	}
	if (!ConfMan.get("hd_cinematic_preview").empty() && !playCinematicScene(ConfMan.get("hd_cinematic_preview")))
		return Common::Error(Common::kReadingFailed,_status);
	if(!_customRoom && !_inventoryOpen && !ConfMan.getBool("hd_probe_lightning_preview") && ConfMan.get("hd_cinematic_preview").empty()){
		if(!playCapcomIntro() || (!shouldQuit() && !beginTitleScreen())){
			const auto error=_status;if(!shouldQuit() && openGameMenu())_gameMenuNotice=error;warning("HD game menu: %s",error.c_str());
		}
	}
	draw();
	uint32 lastUpdate = _system->getMillis();
	while (!shouldQuit()) {
		Common::Event event;
		while (pollInputEvent(event)) {
			handleInputEvent(event,lastUpdate);
		}
		const uint32 now = _system->getMillis();
		if(_gameMenuOpen){_gameplayTime=GameplayTime();if(updateTitleScreen())draw();lastUpdate=now;_system->delayMillis(16);continue;}
		if(_gameOver.active){_gameplayTime=GameplayTime();if(updateGameOver(now-lastUpdate))draw();lastUpdate=now;_system->delayMillis(16);continue;}
		if(updateGameplayFrame(now-lastUpdate))draw();
		lastUpdate = _richardPlayed ? _system->getMillis() : now;
		const uint32 work=_system->getMillis()-now;
		_system->delayMillis(work<16 ? 16-work : 1);
	}
	return Common::kNoError;
}

} // namespace HD
} // namespace Reevengi
