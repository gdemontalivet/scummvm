/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/darkroom.h"
#include "engines/reevengi/hd/push.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "image/png.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyDarkRoomAssets() {
	const ProgressState original=_progress;const CampaignRandom random=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
	const auto fail=[&](const char *message)->bool{warning("HD dark-room detail: %s",_status.c_str());_status=message;warning("HD dark-room assets: %s",message);return false;};
	const Math::Vector3d arrival(125.12242889404297f,-1.0360230207443237f,-165.5233154296875f);
	if(!loadRoom(2,15,&arrival,0,-0.5235990285873413f))return false;
	const ItemDefinition *middle=_itemRules.get(129);
	if(!middle || middle->name!=392 || middle->description!=395 || middle->recipes.size()!=1 ||
	   middle->recipes[0].other!=32 || middle->recipes[0].result!=71 || !itemMessage(129) || !itemMessage(129,1) || itemMessage(129,1)->id!=395)return fail("Runtime musical-score definition or original text did not initialize");
	for(uint direction=0;direction<2;++direction){
		_progress=original;_progress.inventory=Inventory();
		if(!_progress.inventory.add(direction ? 129 : 32) || !_progress.inventory.add(direction ? 32 : 129) ||
		   !loadInventoryIcon(32) || !loadInventoryIcon(129))return false;
		_inventoryOpen=true;_combineSource=-1;_inventorySelection=0;combineInventoryItems();_inventorySelection=1;combineInventoryItems();_inventoryOpen=false;
		if(_progress.inventory.count(32) || _progress.inventory.count(129) || _progress.inventory.count(71)!=1 || _combineSource!=-1)return fail("Original music-page recipe failed through the actual inventory callback");
	}
	const char *prefix="hd-dark-music-verify";
	if(!saveProgress(prefix) || !loadProgress(prefix) || _progress.inventory.count(71)!=1 || _progress.inventory.count(129))return fail("Combined musical score did not survive a native disk load");
	for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
	_progress=original;
	DarkRoomScene scene;if(!loadDarkRoomScene(_file,_archive,_progress,scene,_status))return false;
	if(_cameras.size()<6 || _motions.size()<=5 || _motions[3].frames!=34 || _motions[4].frames!=40 || _motions[4].loopFrame!=0 || _motions[5].frames!=42) return fail("Original room views or Chris push motions differ from their recovered profile");
	if(scene.shelf.mesh.triangles.empty() || scene.cupboard.mesh.triangles.empty())return fail("Original room-object bodies are empty");
	Graphics::Surface image;image.create(kSceneWidth, kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());uint changed=0;
	uint32 previous=0;uint samples=0;
	for(uint view=0;view<6;++view)for(uint state=0;state<3;++state){
		if(!loadBackground(view)){image.free();return false;}image.copyRectToSurface(_background,0,0,_background.getRect());Common::Array<float> depth=_roomDepth;
		const RoomProjection projection(_cameras[view], kSceneWidth, kSceneHeight);Math::Vector3d shelf=scene.shelfPosition;if(state)shelf.z()=-63;
		const float frame=state==2 ? scene.cupboardMotions[0].frames-1 : 0;
		if(!posePlayer(scene.cupboard.mesh,scene.cupboard.bones,&scene.cupboardMotions[0],frame,scene.cupboardPose,_status)){image.free();return false;}
		drawPlayer(image,scene.shelf.mesh,projection,shelf,0,depth,&scene.shelf.materials,&scene.shelf.textures,&scene.shelfPose);
		drawPlayer(image,scene.cupboard.mesh,projection,scene.cupboardPosition,0,depth,&scene.cupboard.materials,&scene.cupboard.textures,&scene.cupboardPose);
		uint32 hash=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)hash=hash*33+READ_UINT32(image.getBasePtr(x,y));
		if(state && hash!=previous)++changed;previous=hash;++samples;
		if(ConfMan.hasKey("hd_transition_capture")){
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("dark-room-view%u-state%u.png",view,state))).createWriteStream());
			if(!out || !Image::writePNG(*out,image)){image.free();return fail("Cannot capture dark-room objects");}
		}
	}
	image.free();if(changed<3)return fail("Original shelf positions/cupboard animation do not change room pixels");
	// The room's original push cycle moves the shelf83 units in a little over
	// two40-frame cycles. This samples its curve; live contacts are not supplied.
	PushMotionSample input;input.direction=2;input.playerPhase=3;input.units=1;Math::Vector3d shelf=scene.shelfPosition;
	uint updates=0;while(shelf.z()>-60 && updates<400){input.frame=1+updates%40;Math::Vector3d delta;if(!shelfMotionDelta(input,delta))return false;shelf+=delta;++updates;}
	if(shelf.z()>-60 || shelf.x()!=scene.shelfPosition.x())return fail("Original push curve could not reach the source shelf-completion threshold");
	ProgressState moved=_progress;moved.campaign.set(1,33);DarkRoomScene reloaded;
	if(!loadDarkRoomScene(_file,_archive,moved,reloaded,_status) || reloaded.shelfPosition.z()!=-63)return fail("Incoming moved-shelf flag lost its original reload placement");
	if(!verifyCupboardController())return false;
	if(!loadRoom(stage,room,&feet,cut,yaw,&original))return false;_progress=original;_campaignRandom=random;
	debug("HD dark-room assets: PASS: original ido057 shelf/ido105 cupboard, %u composed samples/%u changing object states, Chris push3/4/5, source40-frame speed curve/%u sampled steps to Z<=-60 and moved-flag reload; no campaign interaction/encounter activated",samples,changed,updates);
	debug("HD music definition: PASS: original runtime item129/text/icons, owned-pieces fixture combines32+129 to71 in both actual UI directions and disk reload; no world pickup/story flag granted");
	return true;
}
bool ProbeEngine::verifyDarkRoomLighting() {
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
	const ProgressState original=_progress;const CampaignRandom random=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
	const auto fail=[&](const char *message)->bool{warning("HD dark-light detail: %s; feet %.3f %.3f %.3f",_status.c_str(),_playerPosition.x(),_playerPosition.y(),_playerPosition.z());_status=message;warning("HD dark-room lighting: %s",message);return false;};
	const auto hash=[&]()->uint32{uint32 value=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)value=value*33+READ_UINT32(_background.getBasePtr(x,y));return value;};
	const auto capture=[&](const char *name)->bool{
		draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();bool ok=true;
		if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out && Image::writePNG(*out,image);}
		image.free();return ok;
	};
	ProgressState fixture;fixture.startChris();_progress=fixture;
	const Math::Vector3d arrival(125.12242889404297f,-1.0360230207443237f,-165.5233154296875f);
	if(!loadRoom(2,15,&arrival,0,-0.5235990285873413f) || !_darkRoom.loaded || _darkRoom.lighting.lit ||
	   _events[1].enabled || _events[4].enabled || !_events[0].enabled || !_events[9].enabled || !capture("dark-room-live-unlit.png"))return fail("Original unlit room state did not enter exploration");
	// Same logical view must select the source background, depth and scroll
	// data together. These paired physical CCI projections were checked on load.
	for(uint view=0;view<6;++view){
		if(!loadBackground(view))return false;const uint32 unlit=hash();const Common::Array<float> depth=_roomDepth;const CutScreenParams screen=_cutScreen;
		_darkRoom.lighting.lit=true;
		if(!loadBackground(darkRoomScreen(view,false)) || hash()!=unlit || _roomDepth!=depth || _cutScreen.scrollRange!=screen.scrollRange || _cutScreen.offsetY!=screen.offsetY)return fail("Unlit pair did not retain its physical background/depth/scroll data");
		if(!loadBackground(view) || hash()==unlit)return fail("Lit and unlit source backgrounds do not differ");
		_darkRoom.lighting.lit=false;if(!loadBackground(view) || hash()!=unlit || _cameraIndex!=view)return fail("Cached source views lost logical camera identity");
	}
	_inventoryOpen=true;usePersonalItem();
	if(!_inventoryOpen || darkRoomBusy() || _progress.campaign.get(1,32) || _progress.personalItem!=77)return fail("Using the personal lighter far from the candle changed progression");
	_inventoryOpen=false;
	// Walk from the original door arrival through the ordinary movement path.
	const Math::Vector3d target(-90,0,180);RouteState route;bool reached=false;
	for(uint step=0;step<600;++step){
		Math::Vector3d toward=Math::Vector3d(-91,_playerPosition.y(),112)-_playerPosition;_playerYaw=atan2f(toward.x(),toward.z());
		if(canReachEvent(_events[0],_playerPosition,_playerYaw)){reached=true;break;}
		Math::Vector3d steering;if(!routeWaypoint(_roomRoutes,_collisionMesh,_playerPosition,target,route,steering))break;
		toward=steering-_playerPosition;_playerYaw=atan2f(toward.x(),toward.z());_keys[0]=true;updatePlayer(100);_keys[0]=false;
	}
	if(!reached)return fail("Original collision route did not reach the candlestick from the door");
	if(currentInteraction()!=9)return fail("Unlit candle does not expose original examination9");
	interact();if(_dialogPages.empty())return fail("Original dark-candlestick message is absent");while(!_dialogPages.empty())closeDialog(true);
	const uint view=_cameraIndex;const uint32 beforeHash=hash();
	// Remove only the lit physical resources to exercise a real I/O failure.
	for(uint i=_backdrops.size();i>0;--i)if(_backdrops[i-1].stage==2 && _backdrops[i-1].room==15 && _backdrops[i-1].camera<3)_backdrops.remove_at(i-1);
	const Common::Path game=ConfMan.getPath("path");ConfMan.setPath("path",game.join("__missing_dark_light__"));
	_inventoryOpen=true;usePersonalItem();ConfMan.setPath("path",game);
	if(!_inventoryOpen || darkRoomBusy() || _darkRoom.lighting.lit || _progress.campaign.get(1,32) || hash()!=beforeHash || _cameraIndex!=view)return fail("Missing lit resources changed the current room or granted its flag");
	const uint effects=_sound->effectsPlayed();
	usePersonalItem();if(_inventoryOpen || !darkRoomBusy() || _progress.campaign.get(1,32) || _sound->effectsPlayed()!=effects+1)return fail("Actual personal-item callback did not start lighting and its original core01 cue40");
	const Math::Vector3d stationary=_playerPosition;const uint health=_progress.health;
	_focusPaused=true;if(updateDarkRoom(100) || _darkRoom.lighting.frame){_focusPaused=false;return fail("Focus loss advanced room lighting");}_focusPaused=false;
	_inventoryOpen=true;if(updateDarkRoom(100)){_inventoryOpen=false;return fail("Modal inventory advanced room lighting");}_inventoryOpen=false;
	_keys[0]=true;if(updatePlayer(100) || updateEnemies(100) || updateCameraPan(100) || _playerPosition!=stationary || _progress.health!=health)return fail("Light sequence did not pause gameplay");_keys[0]=false;
	const char *prefix="hd-dark-light-verify";
	if(saveProgress(prefix))return fail("A transient room-lighting state was saved");
	if(!updateDarkRoom(100) || !capture("dark-room-live-fade.png"))return false;
	for(uint i=0;i<4;++i)updateDarkRoom(100);
	if(!_progress.campaign.get(1,32) || !_darkRoom.lighting.lit || _events[0].enabled || _events[9].enabled || !_events[1].enabled || !_events[4].enabled || _events[5].number || _events[7].number || _darkRoom.lighting.brightness()!=0 || !capture("dark-room-live-black.png"))return fail("Black-frame switch did not publish the original flag/event changes");
	for(uint i=0;i<4;++i)updateDarkRoom(100);
	if(darkRoomBusy() || hash()==beforeHash || _progress.personalItem!=77 || _progress.inventory.count(129) || _progress.campaign.get(1,39) || !capture("dark-room-live-lit.png"))return fail("Lighting did not finish without consuming the lighter or granting unimplemented progression");
	const uint32 litHash=hash();if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.campaign.get(1,32) || !_darkRoom.lighting.lit || darkRoomBusy() || _events[0].enabled || _events[9].enabled || !_events[1].enabled || hash()!=litHash)return fail("Lit flag, logical view and event changes did not survive disk reload");
	const uint repeatedEffects=_sound->effectsPlayed();
	_inventoryOpen=true;usePersonalItem();if(!_inventoryOpen || darkRoomBusy() || _sound->effectsPlayed()!=repeatedEffects)return fail("A second use replayed the consumed candle trigger");_inventoryOpen=false;
	for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
	if(!loadRoom(stage,room,&feet,cut,yaw,&original))return false;_progress=original;_campaignRandom=random;
	debug("HD dark-room lighting: PASS: actual collision approach from source door, original unlit examination, personal-lighter callback/core01 cue40, all six background/depth/scroll pairs, failed-I/O conservation, focus/modal/gameplay pause, source15/10-unit fade, bank1/32 and event rewrites, lighter retained, disk reload/no repeat; no score acquisition or enemy release connected");
	return true;
}
} }
