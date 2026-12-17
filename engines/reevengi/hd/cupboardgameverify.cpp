/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/endian.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyCupboardGameplay() {
	const ProgressState original=_progress;const CampaignRandom random=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
	const bool paused=_paused,automatic=_automaticCamera;
	const auto fail=[&](const char *message)->bool{warning("HD cupboard gameplay detail: %s; phase%u emergence%u pending%u frame%.3f actors%u",_status.c_str(),_darkRoom.cupboardPhase,_darkRoom.cupboardEmerging,_darkRoom.cupboardPending,_darkRoom.cupboardFrame,_enemies.actors.size());_status=message;warning("HD cupboard gameplay: %s",message);return false;};
	const auto capture=[&](const char *name)->bool{draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();bool ok=true;
		if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out && Image::writePNG(*out,image);}image.free();return ok;};
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
	ProgressState fixture;fixture.startChris();_progress=fixture;_paused=false;_automaticCamera=true;
	const Math::Vector3d arrival(125.12242889404297f,-1.0360230207443237f,-165.5233154296875f);
	if(!loadRoom(2,15,&arrival,0,-.523599f) || updateDarkRoom(100) || _darkRoom.cupboardPending)return fail("Unlit first arrival started cupboard event103");
	// Use the original cupboard-facing cut for the object-only comparison.
	// The candle-facing cut cannot see this object, so two captures from
	// that cut alone would be a false visual verification.
	if(!loadBackground(0))return false;
	Graphics::Surface objectSamples[2];
	for(uint sample=0;sample<2;++sample){
		objectSamples[sample].copyFrom(_background);Common::Array<float> depth=_roomDepth;
		Common::Array<Math::Vector3d> pose;if(!posePlayer(_darkRoom.cupboard.mesh,_darkRoom.cupboard.bones,&_darkRoom.cupboardMotions[0],sample ? 6 : 0,pose,_status))return false;
		drawPlayer(objectSamples[sample],_darkRoom.cupboard.mesh,RoomProjection(_cameras[0], kSceneWidth, kSceneHeight),_darkRoom.cupboardPosition,0,depth,&_darkRoom.cupboard.materials,&_darkRoom.cupboard.textures,&pose);
	}
	uint objectPixels=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)if(READ_UINT32(objectSamples[0].getBasePtr(x,y))!=READ_UINT32(objectSamples[1].getBasePtr(x,y)))++objectPixels;
	for(Graphics::Surface &image:objectSamples)image.free();if(objectPixels<1000)return fail("Original cupboard opening is hidden in its own source view");
	const uint closedFaces=_collisionMesh.triangles.size();uint walk=0;
	for(;walk<600;++walk){
		Math::Vector3d toward=Math::Vector3d(-91,_playerPosition.y(),112)-_playerPosition;_playerYaw=atan2f(toward.x(),toward.z());
		if(canReachEvent(_events[0],_playerPosition,_playerYaw))break;
		Math::Vector3d steering;RouteState route;if(!routeWaypoint(_roomRoutes,_collisionMesh,_playerPosition,Math::Vector3d(-90,0,180),route,steering))break;
		toward=steering-_playerPosition;_playerYaw=atan2f(toward.x(),toward.z());_keys[0]=true;updatePlayer(100);_keys[0]=false;updateEnemies(100);
	}
	if(walk==600 || !canReachEvent(_events[0],_playerPosition,_playerYaw))return fail("Real movement did not reach the candle");
	_inventoryOpen=true;usePersonalItem();for(uint i=0;i<9;++i)updateDarkRoom(100);
	if(darkRoomBusy() || !_darkRoom.cupboardPending || _progress.campaign.get(1,39))return fail("Light completion did not queue the ungranted cupboard event");
	const CampaignRandom before=_campaignRandom;const Common::Path game=ConfMan.getPath("path");ConfMan.setPath("path",game.join("__missing_cupboard__"));
	const bool missing=updateDarkRoom(33);ConfMan.setPath("path",game);
	if(missing || !_darkRoom.cupboardPending || !_doors[0].enabled || !_darkRoom.cupboardCollision || _progress.campaign.get(1,39) || memcmp(&before,&_campaignRandom,sizeof(before)))return fail("Failed cupboard preflight consumed progress, collision or random state");
	if(!updateDarkRoom(33) || !_progress.campaign.get(1,39) || _darkRoom.cupboardPending || !_darkRoom.cupboardEmerging || _darkRoom.cupboardPhase!=1 ||
	   _doors[0].enabled || _darkRoom.cupboardCollision || _collisionMesh.triangles.size()+8!=closedFaces || _enemies.actors.size()!=1 || _enemies.actors[0].persistentId!=134 || _enemies.actors[0].source!=14)return fail("Actual event103/104 did not append source14 and remove original gates");
	const char *prefix="hd-cupboard-verify";if(saveProgress(prefix))return fail("Transient cupboard state was written to disk");
	const EnemyActor waiting=_enemies.actors[0];const uint effects=_sound->effectsPlayed();
	for(uint pause=0;pause<4;++pause){_inventoryOpen=pause==0;_focusPaused=pause==1;_paused=pause==2;
		const bool roomChanged=updateDarkRoom(pause==3 ? 0 : 100),enemyChanged=updateEnemies(pause==3 ? 0 : 100);
		const bool changed=roomChanged || enemyChanged;
		_inventoryOpen=false;_focusPaused=false;_paused=false;
		if(changed || _darkRoom.cupboardPhase!=1 || _enemies.actors[0].position!=waiting.position || _enemies.actors[0].frame!=waiting.frame || _sound->effectsPlayed()!=effects)return fail("Cupboard event ignored modal/focus/pose/zero-time pause");}
	const Math::Vector3d stationary=_playerPosition;_playerYaw=0;_keys[0]=true;updatePlayer(100);_keys[0]=false;
	if((_playerPosition-stationary).length()<1)return fail("Cupboard door gate incorrectly froze player movement");
	if(!updateDarkRoom(33) || _sound->effectsPlayed()!=effects+1 || !(_darkRoom.cupboardControl.flags&0x100))return fail("Release100 and original room cue33 were not issued once");
	updateEnemies(33);uint updates=0;float cupboardDeformation=0;
	const Common::Array<Math::Vector3d> closedPose=_darkRoom.cupboardPose;
	for(;updates<500 && (_darkRoom.cupboardPhase || _darkRoom.cupboardEmerging);++updates){
		updateDarkRoom(33);updateEnemies(33);
		for(uint i=0;i<closedPose.size();++i)cupboardDeformation=MAX(cupboardDeformation,(_darkRoom.cupboardPose[i]-closedPose[i]).length());
		if(updates==5){const uint view=_cameraIndex;if(!loadBackground(0) || !capture("dark-room-cupboard-opening.png") || !loadBackground(view))return false;}
	}
	debug("HD cupboard object: %.3f vertex deformation, %u changed pixels in original cut0 with original room depth; original60-frame opening/closing returns to its closed final pose",cupboardDeformation,objectPixels);
	if(cupboardDeformation<20)return fail("Original cupboard motion did not deform the rendered mesh");
	if(updates==500 || !_doors[0].enabled || !_darkRoom.cupboardCollision || _collisionMesh.triangles.size()!=closedFaces || _enemies.actors[0].position.x()>=140 ||
	   _darkRoom.cupboardFrame!=_darkRoom.cupboardMotions[0].frames-1)return fail("Cupboard motion/collision restore or ordinary handoff did not finish");
	if(!loadBackground(0) || !capture("dark-room-cupboard-emerged.png"))return false;
	if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(1,39) || _enemies.actors.size()!=1 || _enemies.actors[0].source!=15 || _darkRoom.cupboardPending || _darkRoom.cupboardFrame || !_doors[0].enabled || !_darkRoom.cupboardCollision)return fail("Completed encounter did not select the source reload without replay");
	// Explicit compatibility fixture: old native saves may own the score and
	// shelf completion while still missing event103. No earned flag is erased.
	fixture.campaign.set(1,32);fixture.campaign.set(1,33);fixture.campaign.set(3,65);fixture.inventory.add(129);_progress=fixture;
	if(!loadRoom(2,15,&arrival,0,-.523599f) || !_darkRoom.cupboardPending || _enemies.actors.size()!=1 || _enemies.actors[0].persistentId!=135)return fail("Legacy lit/shelf state did not retain its pending cupboard encounter");
	const EnemyActor alcove=_enemies.actors[0];
	if(!updateDarkRoom(33) || _enemies.actors.size()!=2 || _enemies.actors[0].persistentId!=135 || _enemies.actors[0].position!=alcove.position || _enemies.actors[0].model!=alcove.model ||
	   !_progress.campaign.get(1,33) || !_progress.campaign.get(3,65) || _progress.inventory.count(129)!=1)return fail("Cupboard append replaced an existing enemy or erased earned legacy progress");
	// Hold the other actor only for this controlled weapon fixture.
	_enemies.actors[0].frozen=true;
	for(uint i=0;i<500 && (_darkRoom.cupboardPhase || _darkRoom.cupboardEmerging);++i){updateDarkRoom(33);updateEnemies(33);}
	if(_darkRoom.cupboardPhase || _darkRoom.cupboardEmerging)return fail("Legacy pending encounter did not finish");
	EnemyActor &enemy=_enemies.actors[1];enemy.controller=0;enemy.motion=0;enemy.frame=0;enemy.secondaryWeight=0;enemy.pursuitInitialized=false;
	if(!poseEnemy(_enemies.models[enemy.model],enemy,_status))return false;bool stance=false;
	for(uint a=0;a<16;++a){const float angle=a*float(M_PI/8);Math::Vector3d point=enemy.position-Math::Vector3d(sinf(angle)*250,0,cosf(angle)*250);float ground;
		if(!floorHeight(_collisionMesh,point.x(),point.z(),enemy.position.y(),40,40,ground))continue;point.y()=ground;
		Math::Vector3d resolved=point;moveInRoom(_collisionMesh,resolved,Math::Vector3d());if((point-resolved).length()>2 || !roomSegmentClear(_collisionMesh,point+Math::Vector3d(0,100,0),enemy.position+Math::Vector3d(0,100,0)))continue;
		_playerPosition=point;_playerYaw=angle;stance=true;break;}
	if(!stance || !_progress.inventory.addHandgun(15) || !_progress.equipWeapon(3))return fail("Cupboard enemy has no ordinary weapon stance");
	_handgun=HandgunState();_knifeInput=KnifeInput();_knifeInput.ready=true;_playerDamage=PlayerDamageState();for(uint i=0;i<8;++i)updatePlayer(100);
	const uint hp=enemy.health,rounds=_progress.handgunRounds();_knifeInput.attack=true;updatePlayer(100);_knifeInput.attack=false;
	if(enemy.health+200!=hp || _progress.handgunRounds()+1!=rounds || !capture("dark-room-cupboard-handgun.png"))return fail("Live cupboard identity did not receive actual player fire");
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
	if(enemy.health || enemy.combatPhase!=3 || !_progress.campaign.get(2,134) || _progress.campaign.get(2,135))return fail("Cupboard defeat wrote the wrong persistent enemy identity");
	if(!saveProgress(prefix) || !loadProgress(prefix) || _enemies.actors.size()!=2 || _enemies.actors[1].persistentId!=134 || _enemies.actors[1].health || _enemies.actors[1].combatPhase!=3 || _progress.inventory.count(129)!=1 || !_progress.campaign.get(3,65))return fail("Both enemy identities, cupboard corpse or earned score were lost on disk reload");
	for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
	if(!loadRoom(stage,room,&feet,cut,yaw,&original))return false;_progress=original;_campaignRandom=random;_paused=paused;_automaticCamera=automatic;
	debug("HD cupboard gameplay: PASS: actual arrival/candle approach %u steps and light->103/104, failed-I/O conservation/retry, ADR0-only door gate, auxiliarySBC3 removal/restore, cue33 and ido105 opening, modal/focus/zero-time pause, player remains mobile, original source14 emergence and ordinary pursuit, transient save refusal/completed source19 reload, legacy lit32/shelf33/score65 preservation and append alongside135, actual player handgun contact/defeat134 and two-identity corpse/score disk reload; %u opening updates; event105 BGM and retail corpse resurrection remain separate",walk,updates);
	return true;
}
} }
