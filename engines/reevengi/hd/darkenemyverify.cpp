/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyDarkRoomEnemy() {
	const ProgressState original=_progress; const CampaignRandom random=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex; const Math::Vector3d feet=_playerPosition; const float yaw=_playerYaw;
	const bool paused=_paused,automatic=_automaticCamera;
	const auto fail=[&](const char *message)->bool {
		warning("HD dark-room enemy detail: %s; cut%u feet %.3f %.3f %.3f actors%u",_status.c_str(),_cameraIndex,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_enemies.actors.size());
		if (!_enemies.actors.empty()) {const EnemyActor &a=_enemies.actors[0];warning("HD dark-room enemy detail: id%u source%u state%u motion%u frame%.3f hp%u position %.3f %.3f %.3f",a.persistentId,a.source,a.controller,a.motion,a.frame,a.health,a.position.x(),a.position.y(),a.position.z());}
		_status=message; warning("HD dark-room enemy: %s",message); return false;
	};
	const auto capture=[&](const char *name)->bool {
		draw(); Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();bool ok=true;
		if (ConfMan.hasKey("hd_transition_capture")) {Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out && Image::writePNG(*out,image);}
		image.free();return ok;
	};
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
	ProgressState fixture;fixture.startChris();_progress=fixture;_paused=false;_automaticCamera=true;
	const Math::Vector3d arrival(125.12242889404297f,-1.0360230207443237f,-165.5233154296875f);
	if (!loadRoom(2,15,&arrival,0,-0.5235990285873413f) || !_enemies.actors.empty() || updateEnemies(100)) return fail("Source first arrival created the alcove enemy before cut2/5");
	EnemyScene source;CampaignRandom setup=_campaignRandom;
	if (!prepareEnemies(2,15,_enemySpawns,_progress,source,setup,16) || source.actors.size()!=1 || source.models.size()!=1) return fail("Installed alcove pattern16 failed preparation");
	const EnemyActor &initial=source.actors[0];const EnemyModel &model=source.models[0];
	if (model.name!="em12" || initial.source!=12 || initial.persistentId!=135 || initial.controller || initial.motion || initial.frozen || initial.walkMotion!=6 ||
	    initial.activationFlags!=2058 || fabsf(initial.scale-1.05f)>.00001f || fabsf(initial.position.x()+413.650513f)>.001f || model.motions.size()<=106 || !model.motions[106].frames || model.signals.empty()) return fail("Original em12 body/shared motion, idle, gait or identity differs");
	// Controlled cut only for the failed-I/O and pause checks. The successful
	// event below is reached by ordinary collision walking from the source door.
	if (!loadBackground(2)) return false;
	const CampaignRandom before=_campaignRandom;const Common::Path game=ConfMan.getPath("path");ConfMan.setPath("path",game.join("__missing_alcove__"));
	const bool missing=updateEnemies(100);ConfMan.setPath("path",game);
	if (missing || !_enemies.actors.empty() || memcmp(&before,&_campaignRandom,sizeof(before)) || _progress.campaign.get(1,39)) return fail("Failed alcove assets consumed randomness or changed the scene");
	for (uint pause=0;pause<4;++pause) {
		_inventoryOpen=pause==0;_focusPaused=pause==1;_paused=pause==2;
		const bool changed=updateEnemies(pause==3 ? 0 : 100);
		_inventoryOpen=false;_focusPaused=false;_paused=false;
		if (changed || !_enemies.actors.empty() || memcmp(&before,&_campaignRandom,sizeof(before))) return fail("Alcove event ignored modal/focus/pose/zero-time pause");
	}
	if (!loadBackground(0)) return false;
	uint walkSteps=0;
	const auto walk=[&](float x,float z,float tolerance=10)->bool {
		const Math::Vector3d target(x,_playerPosition.y(),z);RouteState route;
		for(uint i=0;i<700;++i){Math::Vector3d toward=target-_playerPosition;toward.y()=0;if(toward.length()<tolerance)return true;
			Math::Vector3d steering;if(!routeWaypoint(_roomRoutes,_collisionMesh,_playerPosition,target,route,steering))return false;
			toward=steering-_playerPosition;_playerYaw=atan2f(toward.x(),toward.z());_keys[0]=true;updatePlayer(100);_keys[0]=false;
			updateEnemies(100);++walkSteps;
		}
		return false;
	};
	if(!walk(-90,180))return fail("Cannot walk from source arrival to candle before alcove view");
	Math::Vector3d toward=Math::Vector3d(-91,_playerPosition.y(),112)-_playerPosition;_playerYaw=atan2f(toward.x(),toward.z());
	_inventoryOpen=true;usePersonalItem();for(uint i=0;i<9;++i)updateDarkRoom(100);
	if(!walk(-250,130,8))return fail("Cannot walk to the shelf before alcove view");
	_playerYaw=float(M_PI);_keys[0]=true;
	for(uint i=0;i<700 && !_progress.campaign.get(1,33);++i){updatePlayer(33);updateEnemies(33);}
	_keys[0]=false;
	if(!_progress.campaign.get(1,33) || !_darkRoom.alcovePending || !_enemies.actors.empty())return fail("Initial pending event102 was lost during actual shelf pushing");
	if(!walk(-410,60))return fail("Cannot walk through the opened shelf passage to event102's camera");
	if (_enemies.actors.size()!=1 || (_cameraIndex!=2 && _cameraIndex!=5) || _enemies.actors[0].persistentId!=135 || _progress.campaign.get(1,39)) return fail("Actual walking did not fire event102 exactly once at cut2/5");
	updateEnemies(100);if (_enemies.actors.size()!=1) return fail("Alcove trigger duplicated its actor");
	const EnemyActor stopped=_enemies.actors[0];const CampaignRandom stoppedRandom=_campaignRandom;
	for (uint pause=0;pause<3;++pause) {
		_inventoryOpen=pause==0;_focusPaused=pause==1;_paused=pause==2;const bool changed=updateEnemies(100);
		_inventoryOpen=false;_focusPaused=false;_paused=false;
		if (changed || _enemies.actors[0].position!=stopped.position || _enemies.actors[0].frame!=stopped.frame || memcmp(&stoppedRandom,&_campaignRandom,sizeof(stoppedRandom))) return fail("Live ordinary enemy did not freeze with gameplay");
	}
	// Source reload profiles, supplied as explicit earned-state fixtures.
	// These checks do not set event103's cupboard flag during ordinary play.
	for (uint profile=0;profile<3;++profile) {
		ProgressState incoming=fixture;incoming.campaign.set(1,33,profile!=1);incoming.campaign.set(1,39,profile!=0);
		EnemyScene reloaded;CampaignRandom rng;
		if (!prepareEnemies(2,15,_enemySpawns,incoming,reloaded,rng) || reloaded.actors.size()!=(profile==2 ? 2U : 1U)) return fail("Original shelf/cupboard reload profile failed");
		const uint first[]={13,15,16};if (reloaded.actors[0].source!=first[profile]) return fail("Reload selected an incorrect EMS record");
		for (const EnemyActor &a:reloaded.actors) if (!ordinaryZombieProfile(2,15,a.persistentId,reloaded.models[a.model].name)) return fail("Two-actor reload lost local/global identities");
		if (profile==2 && (reloaded.actors[1].source!=17 || reloaded.actors[1].persistentId!=134 || reloaded.actors[0].persistentId!=135)) return fail("Combined reload replaced one of its distinct enemies");
	}
	fixture.campaign.set(1,33);fixture.campaign.set(1,32);
	if (!loadRoom(2,15,&arrival,0,-.523599f,&fixture) || _enemies.actors.size()!=1 || _enemies.actors[0].source!=13) return fail("Incoming moved-shelf profile was ignored by room load");
	const Math::Vector3d spawn=_enemies.actors[0].position;
	for (uint i=0;i<40 && (_enemies.actors[0].position-spawn).length()<20;++i) updateEnemies(100);
	if ((_enemies.actors[0].position-spawn).length()<20 || _enemies.actors[0].motion!=6 || _enemies.actors[0].secondaryMotion!=106) return fail("Actual em12 failed original paired-gait pursuit");
	// Select a visible source view, preserving its actual room depth.
	uint visible=0,bestCut=0;
	for (uint view=0;view<6;++view) {
		if (!loadBackground(view)) return false;Graphics::Surface layer;layer.copyFrom(_background);Common::Array<float> depth=_roomDepth;
		drawEnemies(layer,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),depth,ActorFlash());uint pixels=0;
		for (uint y = 0; y < kSceneHeight; ++y) for (uint x = 0; x < kSceneWidth; ++x)if(READ_UINT32(layer.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y)))++pixels;
		layer.free();if(pixels>visible){visible=pixels;bestCut=view;}
	}
	if (visible<200 || !loadBackground(bestCut) || !capture("dark-room-alcove-pursuit.png")) return fail("Original room depth hides the alcove zombie in all source views");
	if (!verifyFrontCaptureGameplay()) return fail("Installed em12 front capture, health damage, escape or shelf interruption failed");
	// Isolated combat stance: retain the loaded actor/model and actual room
	// geometry, but hold its AI while testing the live player weapon controller.
	EnemyActor &enemy=_enemies.actors[0];enemy.controller=0;enemy.motion=0;enemy.frame=0;enemy.secondaryWeight=0;enemy.pursuitInitialized=false;
	if (!poseEnemy(_enemies.models[enemy.model],enemy,_status)) return false;
	bool stance=false;
	for(uint a=0;a<16;++a){const float angle=a*float(M_PI/8);Math::Vector3d point=enemy.position-Math::Vector3d(sinf(angle)*250,0,cosf(angle)*250);float ground;
		if(!floorHeight(_collisionMesh,point.x(),point.z(),enemy.position.y(),40,40,ground))continue;point.y()=ground;
		Math::Vector3d resolved=point;moveInRoom(_collisionMesh,resolved,Math::Vector3d());if((point-resolved).length()>2 || !roomSegmentClear(_collisionMesh,point+Math::Vector3d(0,100,0),enemy.position+Math::Vector3d(0,100,0)))continue;
		_playerPosition=point;_playerYaw=angle;stance=true;break;
	}
	if(!stance || !_progress.inventory.addHandgun(15) || !_progress.equipWeapon(3))return fail("Installed alcove actor has no ordinary handgun stance");
	_handgun=HandgunState();_knifeInput=KnifeInput();_knifeInput.ready=true;_playerDamage=PlayerDamageState();
	for(uint i=0;i<8;++i)updatePlayer(100);
	const uint health=enemy.health,rounds=_progress.handgunRounds();const CampaignRandom missRandom=_campaignRandom;
	if(applyHandgunContact(1,_playerPosition,_playerYaw+float(M_PI),_playerBonePose) || enemy.health!=health || memcmp(&missRandom,&_campaignRandom,sizeof(missRandom)))return fail("Handgun damaged em12 behind Chris");
	_knifeInput.attack=true;updatePlayer(100);_knifeInput.attack=false;
	if(enemy.health+200!=health || _progress.handgunRounds()+1!=rounds || !capture("dark-room-alcove-handgun.png"))return fail("Player firing controller failed em12 contact or ammunition conservation");
 // Fall/get-up roots can carry the target behind Chris. Use real turn
 // input to reacquire it, rather than emptying the magazine in the old direction.
 uint aimedTurns=0;
 for(uint i=0;i<2500 && enemy.combatPhase!=3;++i) {
  const Math::Vector3d bearing=enemy.position-_playerPosition;
  const float difference=atan2f(sinf(atan2f(bearing.x(),bearing.z())-_playerYaw),cosf(atan2f(bearing.x(),bearing.z())-_playerYaw));
  const bool turn=fabsf(difference)>.08f;
  _keys[2]=turn && difference>0;_keys[3]=turn && difference<0;
  const uint32 elapsed=turn ? MIN<uint32>(100,MAX<uint32>(1,uint(fabsf(difference)/.002f))):100;
  _knifeInput.attack=!turn && enemy.health && !enemy.combatPhase && enemy.controller!=8 && !enemy.recoiling && enemy.hitInvulnerability<1;
  updatePlayer(elapsed);aimedTurns+=turn;
  if(enemy.combatPhase || enemy.controller==8 || enemy.recoiling || enemy.hitInvulnerability>=1)updateEnemies(elapsed);
 }
 _keys[2]=_keys[3]=false;
 debug("HD dark-room weapon fixture: %u real turn inputs, %u rounds retained, enemy%u health%u",aimedTurns,_progress.handgunRounds(),enemy.persistentId,enemy.health);
	_knifeInput=KnifeInput();for(uint i=0;i<40;++i)updatePlayer(100);
	if(enemy.health || enemy.combatPhase!=3 || !_progress.campaign.get(2,135) || _progress.campaign.get(2,134) || _progress.campaign.get(1,39) || !capture("dark-room-alcove-defeated.png"))return fail("Alcove defeat failed its own death bank or granted cupboard progression");
	const char *prefix="hd-dark-enemy-verify";
	if(!saveProgress(prefix) || !loadProgress(prefix) || _enemies.actors.size()!=1 || _enemies.actors[0].persistentId!=135 || _enemies.actors[0].health || _enemies.actors[0].combatPhase!=3 || !_progress.campaign.get(2,135))return fail("Native held-corpse policy lost the defeated alcove actor on disk reload");
	for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
	if(!loadRoom(stage,room,&feet,cut,yaw,&original))return false;_progress=original;_campaignRandom=random;_paused=paused;_automaticCamera=automatic;
	debug("HD dark-room enemy: PASS: actual door-arrival collision walk/%u steps to event102 cut2/5, unique original em12 source12/global135, source mask/scale/shared6+106 motion, missing-I/O and modal/focus/pose/zero-time conservation, source17/19/20 reload profiles and both identities, live collision pursuit/%u visible pixels, controlled MSL capture/bites/escape/death and shelf cancellation, original handgun fire/contact/defeat and native held-corpse disk reload; cupboard event103/104 and retail corpse resurrection remain pending",walkSteps,visible);
	return true;
}
} }
