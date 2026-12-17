/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cinematic.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "common/savefile.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::verifyHandgun() {
	CinematicDefinition scene; CinematicState state;
	if (!loadCinematicDefinition(ConfMan.getPath("path"),"e106_03",0,0,scene,_status) || !beginCinematic(scene,state,_status)) return false;
	if (scene.timeline.frames!=646 || scene.actors.size()!=2 || !state.actors[0].visible || state.actors[1].visible ||
	    scene.actors[1].model.resource!="model\\item\\i003\\i003p") { _status="Handgun return cinematic profile changed"; return false; }
	Graphics::Surface image; image.create(kSceneWidth, kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
	for (uint frame:{0U,518U,519U,645U}) {
		SceneTimelineEvaluation sample; sample.frame=frame; sample.previous=float(frame)-1; sample.apply=true;
		if (!applyCinematicProperties(scene,sample,state,_status) || !updateCinematicModels(scene,state,_status) ||
		    !renderCinematic(scene,state,image,false,nullptr,_status)) { image.free(); return false; }
		if (state.actors[1].visible!=(frame>=519)) { image.free(); _status="Handgun appeared outside its authored visibility window"; return false; }
		if (ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("hall-return-%03u.png",frame))).createWriteStream());
			if (!out || !Image::writePNG(*out,image)) { image.free(); _status="Cannot capture the handgun return scene"; return false; }
		}
		for (uint i=0;i<scene.actors.size();++i) {
			const MotionClip &clip=scene.actors[i].motions[state.actors[i].clip];
			for (const MotionTrack &track:clip.tracks) if ((track.boneId==255 && (track.usage==4 || track.usage==3)) || (i==0 && track.boneId==0 && (track.usage==1 || track.usage==0))) {
				const Math::Vector4d root=sampleTrack(track,state.actors[i].frame);
				debug("HD hall return root: frame %u, actor %u clip %u pose %.2f, usage %u (%.3f,%.3f,%.3f,%.3f)",frame,i,state.actors[i].clip,state.actors[i].frame,track.usage,root.x(),root.y(),root.z(),root.w());
			}
		}
	}
	image.free();
	const ProgressState saved=_progress; const CampaignRandom savedRandom=_campaignRandom;
	const Math::Vector3d savedPosition=_playerPosition; const float savedYaw=_playerYaw;
	const uint savedStage=_stage,savedRoom=_room,savedCut=_cameraIndex;
	const auto fail=[&](const char *message) { warning("HD handgun: %s (%s)",message,_status.c_str()); _status=message; return false; };
	const auto capture=[&](const char *name) -> bool {
		if (!ConfMan.hasKey("hd_transition_capture")) return true;
		draw(); Graphics::Surface screen; screen.copyFrom(*_system->lockScreen()); _system->unlockScreen();
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
		const bool ok=out && Image::writePNG(*out,screen); screen.free(); return ok;
	};
	// Exercise the production attachment/draw path against the same body/depth.
	// Four neutral cameras distinguish a missing gun from ordinary occlusion.
	const auto held=[&](const char *name,bool visible)->bool {
		uint pixels=0;Graphics::Surface best;
		for(uint view=0;view<4;++view){
			RoomCamera camera={};const float angle=_playerYaw+float(M_PI/4+view*M_PI/2);
			const auto eye=_playerPosition+Math::Vector3d(sinf(angle)*330,200,cosf(angle)*330),target=_playerPosition+Math::Vector3d(0,110,0);
			for(uint j=0;j<3;++j){camera.position[j]=eye.getData()[j];camera.target[j]=target.getData()[j];}camera.fovY=45;
			RoomProjection projection(camera, kSceneWidth, kSceneHeight);projection.setLinearSampling(true);
			Graphics::Surface body,armed;body.create(kSceneWidth, kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());body.fillRect(body.getRect(),body.format.RGBToColor(48,48,48));
			Common::Array<float> depth;depth.resize(kScenePixels);for(auto &z:depth)z=1;
			drawPlayer(body,_playerMesh,projection,_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose);
			armed.copyFrom(body);drawHandgun(armed,projection,depth,ActorFlash());
			uint changed=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)changed+=READ_UINT32(body.getBasePtr(x,y))!=READ_UINT32(armed.getBasePtr(x,y));
			if(!view || changed>pixels){pixels=changed;best.copyFrom(armed);}
			// A fully foreground depth buffer must still hide the held model.
			armed.copyFrom(body);for(auto &z:depth)z=0;drawHandgun(armed,projection,depth,ActorFlash());
			bool occluded=true;for (uint y = 0; y < kSceneHeight && occluded; ++y)occluded=!memcmp(body.getBasePtr(0,y),armed.getBasePtr(0,y),kScenePitch);
			body.free();armed.free();if(!occluded){best.free();return false;}
		}
		bool captured=true;
		if(ConfMan.hasKey("hd_transition_capture")){
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("held-%s.png",name))).createWriteStream());
			captured=out && Image::writePNG(*out,best);
		}
		best.free();debug("HD held handgun: %s %u visible pixels, expected%s",name,pixels,visible ? " visible":" absent");
		return captured && (visible ? pixels>=20 : pixels==0);
	};
	_progress.startChris();
	if (!loadRoom() || _hallReturnPending || _pickups.size()!=1 || pickupAvailable(_pickups[0],_progress) || beginHallReturn()) return fail("The handgun was available before the first zombie");
	_progress.campaign.set(1,3);
	if (!loadRoom() || !_hallReturnPending || updatePlayer(100) || pickupAvailable(_pickups[0],_progress)) return fail("Return event did not freeze play before granting its pickup");
	_inventoryOpen=true; const bool menu=updateEnemies(100); _inventoryOpen=false;
	_focusPaused=true; const bool focus=updateEnemies(100); _focusPaused=false;
	if (menu || focus || _progress.campaign.get(0,3)) return fail("A paused hall event changed story progress");
	if (!beginHallReturn(true,true) || _hallReturnPending || !_progress.campaign.get(0,3) || _progress.inventory.count(3) || !pickupAvailable(_pickups[0],_progress)) return fail("Skipped return scene did not expose exactly one uncollected handgun");
	_progress.campaign.set(0,3,false);
	if (!loadRoom() || !updateEnemies(33) || _hallReturnPending || !_progress.campaign.get(0,3) || !capture("handgun-floor.png")) return fail("Live return scene could not complete through the normal event update");
	const RoomPickup pickup=_pickups[0]; bool reach=false;
	for (uint a=0;a<16 && !reach;++a) {
		const float angle=a*float(M_PI/8); Math::Vector3d feet=pickup.position-Math::Vector3d(sinf(angle)*70,0,cosf(angle)*70); float floor;
		if (!floorHeight(_collisionMesh,feet.x(),feet.z(),pickup.position.y(),40,40,floor)) continue;
		feet.y()=floor; _playerPosition=feet; _playerYaw=angle;
		reach=currentInteraction()==int(pickup.event);
	}
	if (!reach) return fail("Handgun has no reachable original pickup region");
	interact(); if (!_pendingPickup || _pendingWorldPickup!=0) return fail("Handgun interaction did not offer its original item");
	closeDialog(false); if (_progress.inventory.count(3) || !pickupAvailable(pickup,_progress)) return fail("Cancelling the pickup consumed the handgun");
	interact(); closeDialog(true);
	if (_progress.inventory.count(3)!=1 || _progress.handgunRounds()!=15 || pickupAvailable(pickup,_progress)) return fail("Confirmed handgun pickup did not grant one weapon with 15 rounds");
	_inventoryOpen=true; _inventorySelection=1; useInventoryItem(); _inventoryOpen=false;
	if (_progress.equippedWeapon!=3 || !updatePlayer(100) || _activeWeaponBank!=3) return fail("Inventory equipment did not select the original handgun bank");
	if(_handgun.phase!=HandgunState::kLowered || !held("equipped-idle",true) || !capture("handgun-equipped-idle.png"))return fail("Equipped handgun is missing while Chris is not aiming");
	const auto idleFeet=_playerPosition;
	_keys[0]=true;for(uint i=0;i<5;++i)updatePlayer(33);_keys[0]=false;
	if((_playerPosition-idleFeet).length()<.1f || !held("walking",true))return fail("Lowered handgun did not follow Chris while walking");
	_running=true;_keys[0]=true;uint runningPoses=0,runLoops=0;const uint runMotion=playerLocomotionMotion(_progress.health,_progress.maxHealth,_progress.poisonFlags,1,true);
	for(uint i=0;i<240;++i){const auto feet=_playerPosition;const uint previous=_motionIndex;const float frame=_motionFrame;updatePlayer(33);
		if((_playerPosition-feet).length()<.1f)_playerYaw+=float(M_PI/4); // Turn off the actual hall walls, without teleporting.
		if(_motionIndex==runMotion){++runningPoses;if(previous==runMotion && _motionFrame<frame)++runLoops;
			if(i%32==0 && !held(Common::String::format("running-%03u",i).c_str(),true))return fail("Equipped handgun disappeared during a running stride");}
	}
	_keys[0]=false;_running=false;
	if(runningPoses<80 || runLoops<2 || !held("running",true))return fail("Long running did not retain its hand-bound handgun through animation loops");
	debug("HD held handgun running: %u moving run poses/%u source loop boundaries, production attachment visible",runningPoses,runLoops);
	_keys[3]=true;updatePlayer(33);_keys[3]=false;
	if(!held("turning",true))return fail("Lowered handgun disappeared while turning");
	_inventoryOpen=true;useInventoryItem();_inventoryOpen=false;updatePlayer(33);
	if(_progress.equippedWeapon || !held("unequipped",false))return fail("Unequipped handgun remained visible");
	_inventoryOpen=true;_inventorySelection=0;useInventoryItem();_inventoryOpen=false;updatePlayer(33);
	if(_progress.equippedWeapon!=2 || !held("knife-selected",false))return fail("Switching to the knife left the handgun visible");
	_inventoryOpen=true;_inventorySelection=1;useInventoryItem();_inventoryOpen=false;updatePlayer(33);
	if(_progress.equippedWeapon!=3 || !held("reequipped",true))return fail("Reequipping did not restore the lowered handgun");
	for (uint height=0;height<3;++height) {
		_handgun=HandgunState(); _knifeInput=KnifeInput(); _knifeInput.ready=true; _knifeInput.height=height;
		for (uint i=0;i<8;++i) if (!updatePlayer(100)) return fail("Original handgun draw did not advance");
		if (_handgun.phase!=HandgunState::kReady || _motionIndex!=0x221+height || _handgunPose.size()!=_handgunMesh.vertices.size()) return fail("Original handgun aiming pose is unavailable");
		if(!held(Common::String::format("aim-%u",height).c_str(),true))return fail("Aimed handgun is invisible");
		const auto stopped=_handgun; const uint rounds=_progress.handgunRounds();
		_inventoryOpen=true; const bool pausedMenu=updatePlayer(100); _inventoryOpen=false;
		_focusPaused=true; const bool pausedFocus=updatePlayer(100); _focusPaused=false;
		if (pausedMenu || pausedFocus || _handgun.frame!=stopped.frame || _handgun.clock!=stopped.clock || _progress.handgunRounds()!=rounds) return fail("Paused gun changed pose or ammunition");
		_knifeInput.attack=true;
		for (uint i=0;i<3;++i) if (!updatePlayer(100)) return fail("Original handgun firing pose did not advance");
		if (_handgun.phase!=HandgunState::kFire || _motionIndex!=0x230+height || _progress.handgunRounds()!=rounds-1 ||
		    !capture(Common::String::format("handgun-fire-%u.png",height).c_str())) return fail("Gun did not fire exactly one loaded round at the requested height");
		_knifeInput=KnifeInput(); for (uint i=0;i<30;++i) updatePlayer(100);
		if (_handgun.phase!=HandgunState::kLowered) return fail("Released handgun did not lower");
		if(!held(Common::String::format("lowered-%u",height).c_str(),true))return fail("Handgun disappeared after aiming/firing");
	}
	// Only the isolated replay adds reserve ammunition, after authentic
	// acquisition is established. Normal play receives no invented ammo.
	if (!_progress.inventory.add(17,8,999)) return fail("Cannot prepare isolated reload fixture");
	_knifeInput.ready=true;
	for (uint i=0;i<8;++i) updatePlayer(100);
	_handgunReload=true;
	if (!updatePlayer(100) || _handgun.phase!=HandgunState::kReload || _progress.handgunRounds()!=15 || _progress.inventory.count(17)!=5) return fail("Reload failed to conserve ammunition");
	if(!held("reloading",true))return fail("Reloading handgun is invisible");
	_handgunReload=false; _knifeInput=KnifeInput(); for (uint i=0;i<50;++i) updatePlayer(100);
	const char *prefix="hd-handgun-verification";
	if (!saveProgress(prefix) || !loadProgress(prefix) || _hallReturnPending || _progress.handgunRounds()!=15 || _progress.equippedWeapon!=3 || pickupAvailable(_pickups[0],_progress)) return fail("Disk load lost gun ammunition, equipment or the return/pickup flags");
	if(!held("disk-restored",true))return fail("Equipped handgun disappeared after disk reload");
	for (uint i=0;i<2;++i) _system->getSavefileManager()->removeSavefile(Common::String(prefix)+(i ? "-b.sav" : "-a.sav"));
	// Return through the actual hall/dining/corridor doors. The old contact
	// fixture teleported Chris to a test stance, masking whether the live
	// post-reveal spawn was visible and could detect/pursue a returning player.
	const auto enter=[&](uint targetStage,uint targetRoom) -> bool {
		for (uint i=0;i<_doors.size();++i) {
			const RoomDoor door=_doors[i];
			if (!door.enabled || door.stage!=targetStage || door.room!=targetRoom || _itemRules.door(door.key,door.page,_progress).action!=kDoorOpen) continue;
			float left=100000,right=-100000,top=100000,bottom=-100000;
			for (const auto &p:door.polygon) { left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY()); }
			const int first=door.height ? door.floor : int(floorf(_collisionMesh.minimum.y()/50));
			const int end=door.height ? door.floor+door.height : int(ceilf(_collisionMesh.maximum.y()/50))+1;
			for (int band=first;band<end;++band) for (float x=left-40;x<=right+40;x+=10) for (float z=top-40;z<=bottom+40;z+=10) {
				float y;if (!floorHeight(_collisionMesh,x,z,band*50+2,40,40,y)) continue;
				Math::Vector3d feet(x,y,z);moveInRoom(_collisionMesh,feet,Math::Vector3d());
				for (uint angle=0;angle<8;++angle) {
					_playerYaw=angle*float(M_PI/4);
					if (facingDoor(_doors,feet,_playerYaw)!=int(i)) continue;
					_playerPosition=feet;useDoor();return _stage==targetStage && _room==targetRoom;
				}
			}
		}
		return false;
	};
	if (!enter(1,5) || !enter(1,3)) return fail("Cannot return to the first zombie through original doors after taking the handgun");
	if(!held("room-return",true))return fail("Equipped handgun disappeared on a room return");
	if (_enemies.actors.size()!=1 || !_enemies.actors[0].health) return fail("Reloaded first zombie is unavailable for gun contact");
	if (_enemies.actors[0].persistentId!=18 || _enemies.actors[0].source!=7 || _progress.campaign.get(2,18)) return fail("Returning with the handgun lost the living first zombie's source identity");
	const Math::Vector3d returnArrival=_playerPosition, reloadSpawn=_enemies.actors[0].position;
	uint visiblePixels=0,returnSteps=0;RouteState returnRoute;
	for (;returnSteps<300;++returnSteps) {
		// Measure only the zombie against the actual current room depth/cut,
		// including the visible widescreen crop, rather than counting Chris.
		Graphics::Surface layer;layer.copyFrom(_background);Common::Array<float> depth=_roomDepth;
		drawEnemies(layer,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),depth,ActorFlash());
		visiblePixels=0;const uint top=_wide ? _cameraPan.top() : 0,bottom=top+screenHeight(_wide);
		for (uint y=top;y<bottom;++y) for (uint x = 0; x < kSceneWidth; ++x)
			if (READ_UINT32(layer.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y))) ++visiblePixels;
		layer.free();
		if (visiblePixels>200 && _enemies.actors[0].controller==1 && (_enemies.actors[0].position-reloadSpawn).length()>.1f) break;
		Math::Vector3d steering;if (!routeWaypoint(_roomRoutes,_collisionMesh,_playerPosition,reloadSpawn,returnRoute,steering)) return fail("Returning player has no collision route to the first zombie");
		const Math::Vector3d toward=steering-_playerPosition;_playerYaw=atan2f(toward.x(),toward.z());
		_keys[0]=true;updatePlayer(100);_keys[0]=false;updateEnemies(100);updateCameraPan(100);
	}
	if (returnSteps==300 || !capture("opening-return-with-handgun.png")) return fail("Undefeated first zombie was invisible or inactive after the handgun return");
	debug("HD opening handgun return: PASS: actual hall/dining/corridor doors, arrival (%.3f,%.3f,%.3f), original post-reveal spawn (%.3f,%.3f,%.3f), %u collision-walk updates, %u visible zombie pixels, active pursuit; no death flag or reveal replay",returnArrival.x(),returnArrival.y(),returnArrival.z(),reloadSpawn.x(),reloadSpawn.y(),reloadSpawn.z(),returnSteps,visiblePixels);
	EnemyActor &enemy=_enemies.actors[0]; enemy.controller=0; enemy.motion=0; enemy.frame=0; enemy.frozen=false; enemy.waking=false;
	if (!poseEnemy(_enemies.models[enemy.model],enemy,_status)) return false;
	bool stance=false;
	for (uint a=0;a<16;++a) {
		const float angle=a*float(M_PI/8); Math::Vector3d feet=enemy.position-Math::Vector3d(sinf(angle)*250,0,cosf(angle)*250); float floor;
		if (!floorHeight(_collisionMesh,feet.x(),feet.z(),enemy.position.y(),40,40,floor)) continue;
		feet.y()=floor; if (!roomSegmentClear(_collisionMesh,feet+Math::Vector3d(0,100,0),enemy.position+Math::Vector3d(0,100,0))) continue;
		_playerPosition=feet; _playerYaw=angle; stance=true; break;
	}
	if (!stance) return fail("First zombie has no unobstructed installed gun stance");
	_handgun=HandgunState(); _knifeInput=KnifeInput(); _knifeInput.ready=true; _playerDamage=PlayerDamageState();
	for (uint i=0;i<8;++i) if (!updatePlayer(100)) return fail("Gun contact stance did not ready");
	const uint initial=enemy.health,rounds=_progress.handgunRounds();
	const CampaignRandom beforeMiss=_campaignRandom;
	if (applyHandgunContact(1,_playerPosition,_playerYaw+float(M_PI),_playerBonePose) || enemy.health!=initial || memcmp(&beforeMiss,&_campaignRandom,sizeof(beforeMiss))) return fail("Gun damaged an enemy behind Chris");
	_knifeInput.attack=true;
	if (!updatePlayer(100) || enemy.health!=initial-200 || _progress.handgunRounds()!=rounds-1 || !capture("opening-handgun-contact.png")) return fail("Original firing update did not apply 200 damage to its selected target");
	_knifeInput.attack=false;
	for (uint tick=0;tick<2500 && enemy.combatPhase!=3;++tick) {
		_knifeInput.attack=enemy.health && !enemy.combatPhase && enemy.controller!=8;
		updatePlayer(100);
		if (enemy.combatPhase || enemy.controller==8) updateEnemies(100);
	}
	if (enemy.health || enemy.combatPhase!=3 || !_progress.campaign.get(2,18) || !capture("opening-handgun-defeat.png")) return fail("Repeated gun shots could not defeat the first zombie");
	// Empty-fire remains an owned weapon and cannot damage a corpse.
	while (_progress.handgunRounds()) if (!_progress.fireHandgun()) return fail("Cannot prepare empty-gun fixture");
	for (uint i=0;i<_progress.inventory.capacity;++i) if (_progress.inventory.slots[i].item==17) _progress.inventory.remove(i,_progress.inventory.slots[i].quantity);
	_handgun=HandgunState(); _knifeInput=KnifeInput(); _knifeInput.ready=true; _knifeInput.attack=true;
	const auto deadRandom=_campaignRandom;
	for (uint i=0;i<15;++i) updatePlayer(100);
	if (_progress.handgunRounds() || _progress.inventory.count(3)!=1 || _handgun.phase!=HandgunState::kReady || enemy.health || memcmp(&deadRandom,&_campaignRandom,sizeof(deadRandom))) return fail("Empty handgun created ammunition, damaged a corpse or consumed combat randomness");
	_knifeInput=KnifeInput();
	_progress=saved;
	if (!loadRoom(savedStage,savedRoom,&savedPosition,savedCut,savedYaw,&saved)) return false;
	_campaignRandom=savedRandom;
	debug("HD held handgun: PASS: actual inventory equip/unequip/switch, idle/walk/run/turn, three aims/fire/lower, reload, disk restore and original door return; real body/weapon depth and four controlled cameras");
	debug("HD handgun playable: PASS: story-gated return scene completion/skip/focus, real pickup/cancel/equip, three aim/fire/lower paths, pause, reload conservation, ammo/equipment/flags disk load, original 200-damage shot, behind refusal, repeated-shot defeat and empty-gun safety; scene restored");
	debug("HD handgun return scene: PASS: original 646-frame e106_03, Chris and embedded item-003 actor, authored Draw transition at 519, four composited frame samples");
	return true;
}
} // namespace HD
} // namespace Reevengi
