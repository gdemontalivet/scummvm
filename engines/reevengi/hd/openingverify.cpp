/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/opening.h"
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
bool ProbeEngine::verifyOpeningEncounter() {
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();
	initGraphics(kSceneWidth, screenHeight(_wide),&format);
	const ProgressState progress=_progress; const CampaignRandom random=_campaignRandom;
	const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw;
	const uint stage=_stage,room=_room,cut=_cameraIndex; const bool info=_showInfo;
	const Common::String notice=_notice; const uint32 noticeUntil=_noticeUntil;
	_progress.startChris(); _showInfo=false;
	const auto fail=[&](const char *message) { _status=message; warning("HD opening: %s",message); return false; };
	const auto capture=[&](const char *name) -> bool {
		if (!ConfMan.hasKey("hd_transition_capture")) return true;
		draw(); Graphics::Surface screen; Graphics::Surface *display=_system->lockScreen();
		screen.copyFrom(*display); _system->unlockScreen();
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
		const bool ok=out && Image::writePNG(*out,screen); screen.free(); return ok;
	};
	// Use the original unlocked ADR exits through the entrance and dining
	// room. Scan only for a valid contact on that door's own floor/shape.
	const auto enter=[&](uint targetStage,uint targetRoom) -> bool {
		for (uint i=0;i<_doors.size();++i) {
			const RoomDoor door=_doors[i];
			if (!door.enabled || door.stage!=targetStage || door.room!=targetRoom || _itemRules.door(door.key,door.page,_progress).action!=kDoorOpen) continue;
			float left=100000,right=-100000,top=100000,bottom=-100000;
			for (const Math::Vector2d &p:door.polygon) { left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY()); }
			const int first=door.height ? door.floor : int(floorf(_collisionMesh.minimum.y()/50));
			const int end=door.height ? door.floor+door.height : int(ceilf(_collisionMesh.maximum.y()/50))+1;
			for (int band=first;band<end;++band) for (float x=left-40;x<=right+40;x+=10) for (float z=top-40;z<=bottom+40;z+=10) {
				float y; if (!floorHeight(_collisionMesh,x,z,band*50+2,40,40,y)) continue;
				Math::Vector3d feet(x,y,z); moveInRoom(_collisionMesh,feet,Math::Vector3d());
				for (uint angle=0;angle<8;++angle) {
					_playerYaw=angle*float(M_PI/4);
					if (facingDoor(_doors,feet,_playerYaw)!=int(i)) continue;
					_playerPosition=feet; useDoor(); return _stage==targetStage && _room==targetRoom;
				}
			}
		}
		return false;
	};
	if (!enter(1,5) || !enter(1,3) || !_enemies.actors.empty() || _progress.campaign.get(1,3)) return fail("Opening path did not reach the unrevealed corridor through original doors");
	// Locate a real walkable point in the authored cut-8 region. The live
	// update uses this same camera gate, never a diagnostic-only spawn key.
	bool approach=false; Math::Vector3d target;
	for (const CameraRegion &region:_cameraRegions) {
		if (!region.enabled || region.cut!=8) continue;
		Math::Vector3d center;
		for (const Math::Vector2d &p:region.polygon) center+=Math::Vector3d(p.getX(),0,p.getY());
		center/=region.polygon.size(); float floor;
		if (!floorHeight(_collisionMesh,center.x(),center.z(),400,40,40,floor)) { debug("HD opening approach: center %.2f %.2f has no floor",center.x(),center.z()); continue; }
		center.y()=floor;
		if (selectCamera(_cameraRegions,center,_cameraIndex)!=8) { debug("HD opening approach: selected %d",selectCamera(_cameraRegions,center,_cameraIndex)); continue; }
		target=center; approach=true; break;
	}
	// Camera polygons describe coverage, not walkable floor. Their centroid
	// can be behind scenery. Prefer the original reveal's player handoff
	// stance as a goal, while still reaching cut8 through actual walking.
	const Math::Vector3d revealFeet(-1029.4f,400,129.6f);float revealFloor;
	if(floorHeight(_collisionMesh,revealFeet.x(),revealFeet.z(),400,40,40,revealFloor)){
		const Math::Vector3d goal(revealFeet.x(),revealFloor,revealFeet.z());
		if(selectCamera(_cameraRegions,goal,_cameraIndex)==8){target=goal;approach=true;}
	}
	if (approach) {
		debug("HD opening walk start: feet %.3f %.3f %.3f target %.3f %.3f %.3f camera%u auto%u motionAuto%u focus%u menu%u pause%u inventory%u box%u examine%u files%u dialog%u damage%d door%u hall%u medical%u/%u",_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),target.x(),target.y(),target.z(),_cameraIndex,_automaticCamera,_automaticMotion,_focusPaused,_gameMenuOpen,_paused,_inventoryOpen,_boxOpen,_examineOpen,_filesOpen,uint(_dialogPages.size()),_playerDamage.reaction,_doorTransition.active(),_hallReturnPending,_medicalAftermathPending,_medicalConversationPending);
		RouteState route; approach=false;
		for (uint step=0;step<500;++step) {
			if (_cameraIndex==8) { approach=true; break; }
			Math::Vector3d steering;
			if (!routeWaypoint(_roomRoutes,_collisionMesh,_playerPosition,target,route,steering)){debug("HD opening walk route refused at step%u feet%.3f %.3f %.3f",step,_playerPosition.x(),_playerPosition.y(),_playerPosition.z());break;}
			const Math::Vector3d toward=steering-_playerPosition;
			_playerYaw=atan2f(toward.x(),toward.z()); _keys[0]=true; const bool changed=updatePlayer(100); _keys[0]=false;
			if(step<5 || step%100==0)debug("HD opening walk step%u changed%u feet%.3f %.3f %.3f steer%.3f %.3f %.3f cut%u",step,changed,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),steering.x(),steering.y(),steering.z(),_cameraIndex);
		}
	}
	if (!playOpeningMovie(true,true) || _progress.campaign.get(1,3) || !_enemies.actors.empty()) return fail("Movie skip/focus check changed the not-yet-triggered encounter");
	if (!approach || !loadBackground(8) || !updateEnemies(33) || !_progress.campaign.get(1,3) || _enemies.actors.size()!=1) {
		warning("HD opening underlying error: %s; approach %d, cut %u",_status.c_str(),approach,_cameraIndex);
		return fail("Original cut-8 approach did not reveal the first zombie");
	}
	if (!verifyCaptureAssets() || !verifyFrontCaptureGameplay()) return false;
	EnemyActor &actor=_enemies.actors[0];
	if (actor.persistentId!=18 || actor.source!=11 || actor.motion!=28 || actor.controller!=3 || actor.health==0 ||
	    _enemies.models[actor.model].name!="em15" || (_playerPosition-Math::Vector3d(-1029.4f,400,129.6f)).length()>0.5f || !capture("opening-first-zombie.png")) return fail("First zombie handoff differs from the installed source profile");
	// Controlled moving-target replay uses the installed ordinary walk pair.
	// It checks the newly connected root/pose blend without moving campaign
	// actors or pretending this synthetic trajectory was player input.
	{
		const EnemyActor authored=actor; const EnemyModel &model=_enemies.models[actor.model];
		EnemyActor probe=actor; CampaignRandom random=_campaignRandom;
		probe.controller=1; probe.pursuitInitialized=false; probe.ordinaryLoopInitialized=false; probe.ordinaryBlend=0;
		float walked=0,blendDifference=0; uint maximumWeight=0;
		for (uint step=0;step<160;++step) {
			const Math::Vector3d target=probe.position+Math::Vector3d(150,0,250); Math::Vector3d delta;
			if (!advanceOpeningZombie(probe,model,target,target,true,true,100,random,delta) || probe.controller!=1) return fail("Installed ordinary pursuit cannot advance its source walk pair");
			probe.position+=delta; walked+=delta.length(); maximumWeight=MAX(maximumWeight,probe.secondaryWeight);
			if (!poseEnemy(model,probe,_status)) return false;
			if (probe.secondaryWeight && !blendDifference) {
				EnemyActor primary=probe; primary.secondaryWeight=0;
				if (!poseEnemy(model,primary,_status)) return false;
				for (uint v=0;v<probe.pose.size();++v) blendDifference=MAX(blendDifference,(probe.pose[v]-primary.pose[v]).length());
			}
		}
		if (walked<10 || maximumWeight!=255 || blendDifference<0.001f || probe.motion!=5 || probe.secondaryMotion!=105) return fail("Original walk/root blend was disconnected from ordinary presentation");
		actor=probe; actor.position=authored.position;
		const bool captured=poseEnemy(model,actor,_status) && capture("opening-source-walk-blend.png"); actor=authored;
		if (!captured) return false;
		debug("HD ordinary pursuit: PASS: 160 controlled source-walk updates, %.3f root units, walk5/105 weight0..%u, %.6f posed-vertex difference; actual actor/RNG untouched",walked,maximumWeight,blendDifference);
	}
	const uint hp=_progress.health;
	for (uint i=0;i<500 && _progress.health==hp;++i) { updatePlayer(100); updateEnemies(100); }
	if (_progress.health>=hp || (_playerDamage.reaction<0 && !(_capture.active() && _capture.playerHeld)) || !capture("opening-player-hurt.png")) return fail("Opening zombie could not rise, approach and damage Chris through its authored contact window");
	const uint hurt=_progress.health; const float enemyFrame=actor.frame; const Math::Vector3d enemyFeet=actor.position;
	_inventoryOpen=true;
	if (updateEnemies(100) || updatePlayer(100) || actor.frame!=enemyFrame || (actor.position-enemyFeet).length()>0.001f || _progress.health!=hurt || !capture("opening-inventory-health.png")) return fail("Inventory did not pause the opening combat or show health");
	_inventoryOpen=false; _focusPaused=true;
	if (updateEnemies(100) || updatePlayer(100)) return fail("Focus loss did not freeze opening combat");
	_focusPaused=false;
	for (uint i=0;i<250 && _capture.active();++i) { updatePlayer(100); updateEnemies(100); }
	if (_capture.active()) return fail("Opening capture did not release before the knife approach");
	// Exercise the player's actual frame-8 knife query against an installed
	// ordinary body; hold its pursuit separately, as in the Crimson replay.
	_progress.health=1400; _playerDamage=PlayerDamageState(); _knife=KnifeState(); _knifeInput=KnifeInput();
	_noticeUntil=0;
	if (!_progress.equipWeapon(2)) return fail("Starter Survival knife could not be equipped");
	actor.controller=0; actor.motion=0; actor.frame=0; actor.actionInitialized=false; actor.mirrored=false;
	actor.combatPhase=0; actor.hitInvulnerability=0;
	bool stance=false;
	for (uint i=0;i<16;++i) {
		const float angle=i*float(M_PI/8); Math::Vector3d feet=actor.position-Math::Vector3d(sinf(angle)*85,0,cosf(angle)*85); float floor;
		if (!floorHeight(_collisionMesh,feet.x(),feet.z(),actor.position.y(),40,40,floor)) continue;
		feet.y()=floor; _playerPosition=feet; _playerYaw=angle; stance=true; break;
	}
	if (!stance || !poseEnemy(_enemies.models[actor.model],actor,_status) || !updatePose()) return fail("Opening knife approach has no valid installed pose/floor");
	_knifeInput.ready=true; _knifeInput.attack=true;
	const uint initial=actor.health;
	for (uint i=0;i<100 && actor.health==initial;++i) updatePlayer(100);
	if (actor.health>=initial || !_knife.hitChecked || !capture("opening-knife-contact.png")) return fail("The equipped knife did not damage the opening zombie at its real contact frame");
	for (uint i=0;i<2500 && actor.combatPhase!=3;++i) {
		updatePlayer(100);
		if (actor.combatPhase || actor.controller==8) updateEnemies(100);
	}
	if (actor.health || actor.combatPhase!=3 || !_progress.campaign.get(2,18) || !capture("opening-zombie-defeated.png")) return fail("Repeated real knife swings did not defeat and retain the opening zombie");
	const uint deadMotion=actor.motion; const float deadFrame=actor.frame;
	for (uint i=0;i<20;++i) updateEnemies(100);
	if (actor.motion!=deadMotion || actor.frame!=deadFrame || beginOpeningEncounter()) return fail("Defeated opening zombie moved or replayed the reveal");
	_knifeInput=KnifeInput(); _knife=KnifeState();
	const char *prefix="hd-opening-verification";
	if (!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(1,3) || !_progress.campaign.get(2,18) ||
	    _enemies.actors.size()!=1 || _enemies.actors[0].health || _enemies.actors[0].combatPhase!=3 || _progress.equippedWeapon!=2) return fail("Opening seen/defeated state, health or equipped knife did not survive a disk save/load");
	for (uint i=0;i<2;++i) _system->getSavefileManager()->removeSavefile(Common::String(prefix)+(i ? "-b.sav" : "-a.sav"));
	_progress=progress;
	if (!loadRoom(stage,room,&position,cut,yaw,&progress)) return false;
	_campaignRandom=random; _showInfo=info; _notice=notice; _noticeUntil=noticeUntil;
	debug("HD opening: PASS: original hall/dining doors, cut-8 reveal movie, EMS 7 actor 11/global 18, eating/rise/pursuit/contact, health display and modal/focus pause, equipped knife frame-8 damage, ordinary death and disk reload; source scene restored");
	return true;
}
bool ProbeEngine::verifyOpeningDoor() {
	const ProgressState previous=_progress; const CampaignRandom random=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex; const Math::Vector3d feet=_playerPosition; const float yaw=_playerYaw;
	const bool info=_showInfo; _showInfo=false;
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32(); initGraphics(kSceneWidth, screenHeight(_wide),&format);
	const auto fail=[&](const char *message)->bool { warning("HD opening door detail: %s at %.3f %.3f %.3f cut%u",_status.c_str(),_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_cameraIndex);_status=message;return false; };
	const auto capture=[&](const Common::String &name)->bool {
		if(!ConfMan.hasKey("hd_transition_capture"))return true;
		draw(); Graphics::Surface image; image.copyFrom(*_system->lockScreen()); _system->unlockScreen();
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
		const bool ok=out && Image::writePNG(*out,image);image.free();return ok;
	};
	uint walked=0,animatedPixels=0;
	for(uint defeated=0;defeated<2;++defeated){
		_progress.startChris();_progress.campaign.set(1,3);_progress.campaign.set(2,18,defeated);
		const Math::Vector3d corridor(-1029.4f,400,129.6f),target(-1263.95935f,400.240417f,-73.271629f);
		if(!loadRoom(1,3,&corridor,8,float(M_PI)))return false;
		if(_doors.size()!=10 || _doors[9].stage!=1 || _doors[9].room!=18 || _doors[9].key)return fail("Original unlocked corridor ADR9 binding differs");
		// The encounter's combat behavior is checked by verifyOpeningEncounter.
		// Hold its separate clock here while walking the actual collision path.
		const float grid=16;const Math::Vector3d origin=_playerPosition;
		const int x0=int(floorf((_collisionMesh.minimum.x()-origin.x())/grid)),z0=int(floorf((_collisionMesh.minimum.z()-origin.z())/grid));
		const int width=int(ceilf((_collisionMesh.maximum.x()-origin.x())/grid))-x0+1,height=int(ceilf((_collisionMesh.maximum.z()-origin.z())/grid))-z0+1;
		if(width<=0 || height<=0 || uint64(width)*height>65536)return fail("Corridor collision grid is invalid");
		struct Cell{int parent=-2;Math::Vector3d feet;};Common::Array<Cell> cells;cells.resize(width*height);Common::Array<uint> queue;
		const uint start=(-z0)*width-x0;cells[start].parent=-1;cells[start].feet=origin;queue.push_back(start);int goal=-1;
		const int dx[]={1,-1,0,0,1,1,-1,-1},dz[]={0,0,1,-1,1,-1,1,-1};
		for(uint at=0;at<queue.size();++at){const uint id=queue[at];const Math::Vector3d position=cells[id].feet;Math::Vector3d relative=target-position;relative.y()=0;
			if(relative.length()<12){goal=id;break;}
			for(uint d=0;d<8;++d){const int x=int(id%width)+dx[d],z=int(id/width)+dz[d];if(x<0 || x>=width || z<0 || z>=height)continue;const uint next=z*width+x;if(cells[next].parent!=-2)continue;
				const Math::Vector3d delta(dx[d]*grid,0,dz[d]*grid);Math::Vector3d point=position;
				if(!moveInRoom(_collisionMesh,point,delta) || fabsf(point.x()-position.x()-delta.x())>.5f || fabsf(point.z()-position.z()-delta.z())>.5f)continue;
				cells[next].parent=id;cells[next].feet=point;queue.push_back(next);
			}
		}
		if(goal<0)return fail("No collision route from the first-zombie handoff to ADR9");
		Common::Array<uint> path;for(int id=goal;cells[id].parent>=0;id=cells[id].parent)path.push_back(id);
		for(int p=int(path.size())-1;p>=0;--p){const Math::Vector3d point=cells[path[p]].feet;uint steps=0;
			while((point-_playerPosition).length()>3 && steps++<50){const Math::Vector3d delta=point-_playerPosition;_playerYaw=atan2f(delta.x(),delta.z());_keys[0]=true;updatePlayer(16);_keys[0]=false;++walked;}
			if((point-_playerPosition).length()>3)return fail("Actual player control could not follow its corridor collision route");
		}
		_playerYaw=-float(M_PI/2);
		if(facingDoor(_doors,_playerPosition,_playerYaw)!=9)return fail("Collision walking did not reach the original onward door");
		// Owned near-door fixture: make reload-to-EMS visible in this test.
		// A real enemy update follows the collision-supported placement.
		EnemyActor &leaving=_enemies.actors[0];leaving.position=_playerPosition+Math::Vector3d(65,0,10);
		if(!moveInRoom(_collisionMesh,leaving.position,Math::Vector3d()))return fail("Near-door zombie fixture has no collision support");
		if(!defeated){leaving.health=MAX(1U,leaving.health/2);leaving.controller=1;updateEnemies(33);}
		if(!poseEnemy(_enemies.models[leaving.model],leaving,_status))return false;
		const Math::Vector3d retainedPosition=leaving.position;const uint retainedHealth=leaving.health;const float retainedYaw=leaving.yaw;
		const RoomDoor onward=_doors[9];
		if(!defeated && !playDoorTransition(1,3,1,18))return false;
		interact();
		if(_stage!=1 || _room!=18 || !_roomGeometry.loaded || (_playerPosition-onward.destination).length()>1 ||
		   _progress.campaign.get(2,18)!=bool(defeated))return fail("Enter interaction did not load the onward room without changing zombie death");
		if(!_progress.openingZombie.present || _progress.openingZombie.health!=retainedHealth || _progress.openingZombie.position!=retainedPosition)return fail("Onward door did not remember the departed zombie position and damage");
		if(!capture(Common::String::format("opening-onward-arrival-%u.png",defeated)))return false;
		if(!defeated){
			uint normalMaps=0;
			for(const auto &object:_roomGeometry.objects)for(const auto &material:object.materials){
				if(!material.normalMapped || material.normalMapPath.empty())continue;
				if(material.normalMap<0 || uint(material.normalMap)>=object.textures.size() || !material.normalMapPrimaryUV)return fail("Realtime room normal-map material was not loaded");
				const auto &texture=object.textures[material.normalMap];if(!texture.width || !texture.height || texture.format!=31)return fail("Realtime room normal-map storage differs");
				++normalMaps;
			}
			if(!normalMaps)return fail("Realtime room has no authored normal maps");
			debug("HD opening room lighting: %u original normal-map material bindings, per-fragment diffuse and CBMaterial factors; shadow/specular/post-process parity remains pending",normalMaps);
			for(uint view=0;view<_cameras.size();++view){
				if(!loadBackground(view))return false;
				if(_roomGeometry.lights.size()!=8 || _roomGeometry.lights[view].size()!=7)return fail("Original per-camera room light units are absent");
				uint covered=0;for(float z:_roomDepth)covered+=z<1;
				if(covered<100)return fail("Realtime scenery has no usable original-camera depth");
				const RoomProjection projection(_cameras[view], kSceneWidth, kSceneHeight);Graphics::Surface first,last;first.copyFrom(_background);last.copyFrom(_background);
				Common::Array<float> depth=_roomDepth;_roomGeometry.frame=0;
				if(!renderRoomGeometry(_roomGeometry,view,true,first,projection,depth,_status)){first.free();last.free();return false;}
				depth=_roomDepth;_roomGeometry.frame=23;
				if(!renderRoomGeometry(_roomGeometry,view,true,last,projection,depth,_status)){first.free();last.free();return false;}
				for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)animatedPixels+=READ_UINT32(first.getBasePtr(x,y))!=READ_UINT32(last.getBasePtr(x,y));
				first.free();last.free();if(!capture(Common::String::format("opening-onward-cut%u.png",view)))return false;
			}
			if(!animatedPixels || !loadBackground(onward.cut))return fail("Original animated scenery did not change across sampled frames");
			const float frame=_roomGeometry.frame;
			_inventoryOpen=true;updatePlayer(100);_inventoryOpen=false;
			_focusPaused=true;updatePlayer(100);_focusPaused=false;
			_paused=true;updatePlayer(100);_paused=false;updatePlayer(0);
			if(_roomGeometry.frame!=frame)return fail("Room animation advanced while paused or at zero elapsed time");
			updatePlayer(33);if(_roomGeometry.frame<=frame)return fail("Room animation did not resume");
			const char *prefix="hd-opening-door-verification";
			if(!saveProgress(prefix) || !loadProgress(prefix) || _room!=18 || !_roomGeometry.loaded || _progress.campaign.get(2,18))return fail("Onward room/save load lost the live zombie state");
			for(uint i=0;i<2;++i)_system->getSavefileManager()->removeSavefile(Common::String(prefix)+(i ? "-b.sav" : "-a.sav"));
			if(loadRoom(1,255) || _stage!=1 || _room!=18 || !_roomGeometry.loaded || !loadBackground(onward.cut))return fail("Failed room load did not preserve the preceding realtime scene");
		}
		_playerYaw=float(M_PI/2);
		if(facingDoor(_doors,_playerPosition,_playerYaw)!=0)return fail("Original arrival cannot contact its return ADR0");
		if(!defeated && !playDoorTransition(1,18,1,3))return false;
		interact();
		if(_stage!=1 || _room!=3 || !_roomGeometry.loaded || !_roomGeometry.bakedObjects || _roomGeometry.objects.size()!=1 || _enemies.actors.size()!=1 ||
		   bool(_enemies.actors[0].health)==bool(defeated) || _progress.campaign.get(2,18)!=bool(defeated))return fail("Actual return door lost the living zombie or persistent corpse");
		if(_enemies.actors[0].health!=retainedHealth || (_enemies.actors[0].position-retainedPosition).length()>.01f || fabsf(_enemies.actors[0].yaw-retainedYaw)>.001f)return fail("Returned zombie reset its position, heading or damaged health to the EMS spawn");
		if(!defeated){
			if(!_progress.zombieAlerted(18) || _enemies.actors[0].controller!=1 || !(_enemies.actors[0].activationFlags&0x80000000U))return fail("Returning zombie forgot its noticed state across the door/save round trip");
			uint visible=0;const Math::Vector3d beforePursuit=_enemies.actors[0].position;
			_inventoryOpen=true;updateEnemies(33);_inventoryOpen=false;
			if(_enemies.actors[0].position!=beforePursuit)return fail("Returning alerted zombie moved while inventory paused");
			updateEnemies(33);
			if((_enemies.actors[0].position-beforePursuit).length()<=.001f || !_enemies.actors[0].pursuitInitialized)return fail("Returning alerted zombie did not walk on its first update");
			for(uint tick=0;tick<120;++tick){updateEnemies(33);updateCameraPan(33);Graphics::Surface layer;layer.copyFrom(_background);auto depth=_roomDepth;
				drawEnemies(layer,RoomProjection(_cameras[_cameraIndex], kSceneWidth, kSceneHeight),depth,ActorFlash());visible=0;
				const uint top=_wide ? _cameraPan.top() : 0,bottom=top+screenHeight(_wide);for(uint y=top;y<bottom;++y)for (uint x = 0; x < kSceneWidth; ++x)visible+=READ_UINT32(layer.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));layer.free();
				if(visible>200 && (_enemies.actors[0].position-beforePursuit).length()>.1f)break;
			}
			if(visible<=200 || (_enemies.actors[0].position-beforePursuit).length()<=.1f || !capture("opening-onward-return-living-zombie.png"))return fail("The retained living zombie is not visible and pursuing at the return door");
			debug("HD opening door zombie persistence: PASS: retained position/heading/partial HP across actual ADRs and disk save in r112; %u visible return pixels and active pursuit",visible);
		}
	}
	if(!loadRoom(stage,room,&feet,cut,yaw,&previous))return false;
	_progress=previous;_campaignRandom=random;_showInfo=info;
	debug("HD opening door: PASS: %u collision-walk updates, Enter ADR9/ADR0 round trips with persistent living/defeated zombie position and damaged health, original transitions, eight filtered/supersampled scenery views and original light profiles/depth, %u animated pixels, modal/focus pause, save reload and missing-destination preservation",walked,animatedPixels);
	return true;
}
} // namespace HD
} // namespace Reevengi
