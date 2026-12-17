/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cupboard.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/opening.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyCupboardController() {
	if(_stage!=2 || _room!=15 || _enemySpawns.patterns.size()<=18 || _enemySpawns.spawns.size()<=14)return false;
	const EnemySpawn &spawn=_enemySpawns.spawns[14];
	if(_enemySpawns.patterns[18].first!=14 || _enemySpawns.patterns[18].count!=1 || spawn.type || spawn.setting!=4 || spawn.number || spawn.hpSetting!=1 || spawn.flags)return false;
	const EnemyScene original=_enemies;const uint cut=_cameraIndex;const bool lit=_darkRoom.lighting.lit;
	const ProgressState progress=_progress;const CampaignRandom random=_campaignRandom;
	const auto fail=[&](const char *message)->bool{_enemies=original;_darkRoom.lighting.lit=lit;loadBackground(cut);_status=message;warning("HD cupboard controller: %s",message);return false;};
	// Prepare the identical ordinary body/common setup using the supported
	// idle reload, then explicitly apply source14's setting4 controller fixture.
	// No production factory, light event or campaign flag is enabled here.
	ProgressState fixture;fixture.startChris();EnemyScene scene;CampaignRandom rng=random;
	if(!prepareEnemies(2,15,_enemySpawns,fixture,scene,rng,19) || scene.actors.size()!=1 || scene.models.size()!=1 || scene.models[0].name!="em10")return fail("Original cupboard body/common bank is absent");
	const EnemyModel &model=scene.models[0];float deformation=0;uint visible=0;Graphics::Surface best;
	for(uint cadence:{16U,33U,100U}){
		EnemyActor actor=scene.actors[0];actor.source=14;actor.position=spawn.position;actor.yaw=spawn.angles.y();actor.motion=0;actor.frame=0;actor.controller=8;
		if(!poseEnemy(model,actor,_status))return fail("Cannot pose original setting4 entry");
		const Common::Array<Math::Vector3d> first=actor.pose;CupboardState state;state.flags=spawn.flags;
		Math::Vector3d delta;
		if(!advanceCupboardActor(state,actor,model,cadence,delta) || state.phase!=1 || delta.length() ||
		   !advanceCupboardActor(state,actor,model,cadence,delta) || state.phase!=1 || delta.length())return fail("Cupboard actor did not wait on its original release signal");
		state.flags|=0x100;uint updates=0;
		for(;updates<300 && state.primary==8;++updates){
			EnemyActor next=actor;CupboardState control=state;Math::Vector3d position;
			if(!advanceCupboardActor(control,next,model,cadence,delta) ||
			   !cupboardEntryMove(_collisionMesh,actor.position,delta,20*actor.scale,position))return fail("Authored cupboard walk was blocked by the native entry adapter");
			next.position=position;if(!poseEnemy(model,next,_status))return fail("Original cupboard paired pose failed");
			for(uint i=0;i<next.pose.size();++i)deformation=MAX(deformation,(next.pose[i]-first[i]).length());
			actor=next;state=control;
		}
		float floor;
		if(state.primary!=1 || state.substate!=1 || actor.controller!=1 || actor.motion!=5 || actor.secondaryMotion!=105 ||
		   actor.position.x()>=140 || actor.position.x()<-100 ||
		   !floorHeight(_collisionMesh,actor.position.x(),actor.position.z(),actor.position.y(),35,40,floor) || fabsf(floor-actor.position.y())>.01f ||
		   !(state.flags&0x80000000U) || (state.bodyFlags&8))return fail("Cupboard controller did not reach a grounded original pursuit handoff");
		const Math::Vector3d emerged=actor.position;
		// The ordinary controller already connected for134 must accept the
		// recovered handoff; this remains a controlled encounter fixture.
		Math::Vector3d target=emerged+Math::Vector3d(-200,0,100);CampaignRandom pursuit=rng;
		for(uint i=0;i<8;++i){EnemyActor next=actor;
			if(!advanceOpeningZombie(next,model,target,target,true,true,33,pursuit,delta))return fail("Ordinary pursuit rejected cupboard handoff");
			moveInRoom(_collisionMesh,next.position,delta);if(!poseEnemy(model,next,_status))return false;actor=next;
		}
		if((actor.position-emerged).length()<1)return fail("Cupboard handoff remained a held pose");
		debug("HD cupboard entry fixture: %u ms, %u controller calls, X%.3f -> %.3f, Z%.3f, clock%.3f, weight%u, normal pursuit %.3f units",cadence,updates,spawn.position.x(),emerged.x(),emerged.z(),state.clocks[0],state.weight,(actor.position-emerged).length());
		if(cadence!=33)continue;
		_enemies=scene;_enemies.actors[0]=actor;_darkRoom.lighting.lit=true;
		for(uint view=0;view<3;++view){
			if(!loadBackground(view))return false;Graphics::Surface image;image.copyFrom(_background);Common::Array<float> depth=_roomDepth;
			drawEnemies(image,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),depth,ActorFlash());uint pixels=0;
			for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)if(READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y)))++pixels;
			if(pixels>visible){visible=pixels;best.free();best.copyFrom(image);}image.free();
		}
	}
	if(deformation<10 || visible<200){best.free();return fail("Original emergence pose or rendered actor did not change");}
	if(ConfMan.hasKey("hd_transition_capture")){
		Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("dark-room-cupboard-controller.png")).createWriteStream());
		if(!out || !Image::writePNG(*out,best)){best.free();return fail("Cannot write cupboard controller capture");}
	}
	best.free();_enemies=original;_darkRoom.lighting.lit=lit;if(!loadBackground(cut))return false;
	Common::Array<byte> before,after;if(!encodeProgress(progress,before,_status) || !encodeProgress(_progress,after,_status) || before!=after || memcmp(&random,&_campaignRandom,sizeof(random)))return fail("Cupboard fixture changed campaign or random state");
	debug("HD cupboard controller: PASS: source14/body/common bank, release100, source5/105 paired root/pose at16/33/100 ms, one-sided original wall entry from authored X248.419 with no teleport/floor refusal, strict60-unit exit to existing ordinary pursuit, %.3f pose deformation/%u visible pixels; campaign/RNG restored; event103/104 activation and auxiliary-collision scheduling remain separate",deformation,visible);
	return true;
}
} }
