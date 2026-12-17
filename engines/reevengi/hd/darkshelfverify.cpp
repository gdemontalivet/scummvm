/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyDarkRoomShelf() {
	const ProgressState original=_progress;const CampaignRandom random=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
	const auto fail=[&](const char *message)->bool{warning("HD shelf detail: %s; feet %.3f %.3f %.3f shelfZ%.3f phase%u/frame%.3f",_status.c_str(),_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_darkRoom.shelfPosition.z(),_darkRoom.pushing.phase,_darkRoom.pushing.frame);_status=message;warning("HD dark-room shelf: %s",message);return false;};
	const auto capture=[&](const char *name)->bool{
		draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();bool ok=true;
		if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out && Image::writePNG(*out,image);}
		image.free();return ok;
	};
	const auto walk=[&](float x,float z,float tolerance=10)->bool{
		const Math::Vector3d target(x,_playerPosition.y(),z);RouteState route;
		for(uint i=0;i<700;++i){Math::Vector3d toward=target-_playerPosition;toward.y()=0;if(toward.length()<tolerance)return true;
			Math::Vector3d steering;if(!routeWaypoint(_roomRoutes,_collisionMesh,_playerPosition,target,route,steering))return false;
			toward=steering-_playerPosition;_playerYaw=atan2f(toward.x(),toward.z());_keys[0]=true;updatePlayer(100);_keys[0]=false;
		}
		return false;
	};
	ProgressState fixture;fixture.startChris();_progress=fixture;
	const Math::Vector3d arrival(125.12242889404297f,-1.0360230207443237f,-165.5233154296875f);
	if(!loadRoom(2,15,&arrival,0,-0.5235990285873413f) || _pickups.size()!=3 || _pickups[0].item!=129 || _pickups[0].hasModel ||
	   _pickups[0].collectedBit!=65 || _pickups[1].item!=18 || _pickups[1].quantity!=6 || _pickups[2].item!=17 || _pickups[2].quantity!=15 ||
	   _collisionMesh.triangles.size()!=_darkRoom.baseCollision.triangles.size()+8+_darkRoom.cupboardBarrier.triangles.size())return fail("Original shelf body and three Chris/config0 pickup bindings are absent");
	if(pickupAvailable(_pickups[0],_progress) || pickupAvailable(_pickups[1],_progress))return fail("Unlit room exposed the gated score or cabinet ammunition");
	Math::Vector3d probe(-254,_playerPosition.y(),140);moveInRoom(_collisionMesh,probe,Math::Vector3d(0,0,-130));
	if(probe.z()<115)return fail("Closed shelf did not physically block Chris");
	if(!walk(-90,180))return fail("Cannot walk to the candlestick before pushing");
	Math::Vector3d toward=Math::Vector3d(-91,_playerPosition.y(),112)-_playerPosition;_playerYaw=atan2f(toward.x(),toward.z());
	_inventoryOpen=true;usePersonalItem();for(uint i=0;i<9;++i)updateDarkRoom(100);
	if(!_progress.campaign.get(1,32) || darkRoomBusy())return fail("Actual lighter interaction did not light the shelf route");
	if(!walk(-250,130,8))return fail("Cannot walk around the table to the shelf's movable face");
	_playerYaw=float(M_PI);_keys[0]=true;
	for(uint i=0;i<20 && !_darkRoom.pushing.active();++i)updatePlayer(100);
	if(!_darkRoom.pushing.active() || _darkRoom.pushing.motion!=3)return fail("Holding forward against the allowed shelf face did not enter original push motion3");
 if(!_nativePlayer.playerState1A40Known||_nativePlayer.playerState1A40!=11)return fail("Actual source pushing controller did not publish class11");
	const float closed=_darkRoom.shelfPosition.z();_keys[0]=false;
	for(uint i=0;i<50 && _darkRoom.pushing.active();++i)updatePlayer(100);
	if(_darkRoom.pushing.active() || _darkRoom.shelfPosition.z()!=closed || _sound->shelfCueActive())return fail("Releasing during the starting pose moved the shelf or left push audio playing");
	_playerYaw=float(M_PI);_keys[0]=true;
	for(uint i=0;i<300 && _darkRoom.shelfPosition.z()>-10;++i)updatePlayer(33);
	if(_darkRoom.shelfPosition.z()>-10 || _darkRoom.shelfLocked || _darkRoom.pushing.motion!=4 || !capture("dark-room-shelf-pushing.png"))return fail("Original push loop/curve did not move the live shelf");
	const uint pushCut=_cameraIndex;
	for(uint view:{0U,2U})if(!loadBackground(view) || !capture(Common::String::format("dark-room-push-view%u.png",view).c_str()))return false;
	if(!loadBackground(pushCut))return false;
	const Math::Vector3d partial=_darkRoom.shelfPosition,partialFeet=_playerPosition;const float frame=_darkRoom.pushing.frame;
	_paused=true;if(updatePlayer(100) || _darkRoom.shelfPosition!=partial || _darkRoom.pushing.frame!=frame)return fail("Pose pause did not freeze shelf/player motion");_paused=false;
	_inventoryOpen=true;if(updatePlayer(100) || _darkRoom.shelfPosition!=partial || _darkRoom.pushing.frame!=frame)return fail("Inventory did not pause shelf/player motion");_inventoryOpen=false;
	_focusPaused=true;if(updatePlayer(100) || _darkRoom.shelfPosition!=partial || _playerPosition!=partialFeet)return fail("Focus loss did not pause coupled shelf movement");_focusPaused=false;
	_keys[0]=false;for(uint i=0;i<60 && _darkRoom.pushing.active();++i)updatePlayer(33);
	if(_darkRoom.pushing.active() || _sound->shelfCueActive() || !shelfUnsafe())return fail("Push release did not stop the source cycle/cue or retain partial-shelf save protection");
	const char *prefix="hd-dark-shelf-verify";if(saveProgress(prefix))return fail("Saving an unresolved shelf could restore Chris inside its source closed reload pose");
	_playerYaw=float(M_PI);_keys[0]=true;for(uint i=0;i<500 && !_progress.campaign.get(1,33);++i)updatePlayer(33);_keys[0]=false;
	if(!_progress.campaign.get(1,33) || !_darkRoom.shelfLocked || _darkRoom.shelfPosition.z()>-60 || _darkRoom.pushing.active() ||
	   _sound->shelfCueActive() || shelfUnsafe() || !capture("dark-room-shelf-open.png"))return fail("Physical pushing did not reach and lock the original shelf-completion threshold");
	const Math::Vector3d locked=_darkRoom.shelfPosition;_keys[0]=true;updatePlayer(100);_keys[0]=false;if(_darkRoom.shelfPosition!=locked)return fail("Completed shelf could move again");
	if(!walk(-410,60) || !walk(-410,-120,5))return fail("Opened passage did not permit a real collision walk to the hidden music pages");
	_playerYaw=float(M_PI);if(currentInteraction()!=1)return fail("Lit hidden score area was not reachable after moving the shelf");
	const Inventory bag=_progress.inventory;for(uint item=33;item<=37;++item)_progress.inventory.add(item);
	interact();if(!_pendingPickup || _pendingWorldPickup!=0)return fail("Hidden score did not use the original item pickup transaction");closeDialog(true);
	if(_progress.inventory.count(129) || _progress.campaign.get(3,65))return fail("A full bag consumed the hidden score");_progress.inventory=bag;
	interact();closeDialog(false);if(_progress.inventory.count(129) || _progress.campaign.get(3,65))return fail("Cancelling collection granted music pages");
	interact();closeDialog(true);if(_progress.inventory.count(129)!=1 || !_progress.campaign.get(3,65) || !capture("dark-room-score-collected.png"))return fail("Actual hidden score collection did not grant129/collected65");
	if(!saveProgress(prefix) || !loadProgress(prefix) || _progress.inventory.count(129)!=1 || !_progress.campaign.get(3,65) ||
	   !_darkRoom.shelfLocked || _darkRoom.shelfPosition.z()!=-63 || !_darkRoom.lighting.lit || pickupAvailable(_pickups[0],_progress))return fail("Earned score, lighting and original moved-shelf reload did not survive disk saving");
	if(!walk(-410,60) || !walk(-220,60) || !walk(40,-50,6))return fail("Cannot walk back through the opened passage to the original table ammunition");_playerYaw=float(-M_PI/2);interact();closeDialog(true);
	if(_progress.inventory.count(17)!=15 || !_progress.campaign.get(3,85))return fail("Original table15-round magazine could not be collected");
	if(!walk(74,210,5))return fail("Cannot walk to the lit cabinet ammunition");_playerYaw=float(M_PI/2);interact();closeDialog(true);
	if(_progress.inventory.count(18)!=6 || !_progress.campaign.get(3,98))return fail("Chris/config0 cabinet shells did not use their original binding");
	if(!saveProgress(prefix) || !loadProgress(prefix) || _progress.inventory.count(17)!=15 || _progress.inventory.count(18)!=6 || _progress.inventory.count(129)!=1)return fail("Dark-room acquisitions did not survive disk reload");
	for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
	if(!loadRoom(stage,room,&feet,cut,yaw,&original))return false;_progress=original;_campaignRandom=random;
	debug("HD dark-room shelf: PASS: original body physically blocks closed opening, actual candle/walk/push3/4/5 curve and source cue, early/repeated release, modal/focus pause, partial-save refusal, source Z<=-60 lock, collision walk to hidden model-less music129, full/cancel/take/duplicate and original Z=-63 disk reload, Chris/config0 magazine/shell pickups; cupboard enemy remains pending");
	return true;
}
} }
