/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/ptr.h"
#include "common/fs.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyDiningClock() {
 const ProgressState previous=_progress;const CampaignRandom random=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
 const auto fail=[&](const char *message)->bool{warning("HD clock detail: %s phase%u at %.2f %.2f %.2f",_status.c_str(),_diningClock.phase,_playerPosition.x(),_playerPosition.y(),_playerPosition.z());_status=message;return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
 const auto capture=[&](const char *name)->bool{if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();
  Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());const bool ok=out && Image::writePNG(*out,image);image.free();return ok;};
 const char *prefix="hd-dining-clock-verify";
 const auto cleanup=[&](){for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);};cleanup();
	uint walked=0;
	const auto approach=[&](const Math::Vector3d &target,int event)->bool{
		const float grid=16;const Math::Vector3d origin=_playerPosition;
		const int x0=int(floorf((_collisionMesh.minimum.x()-origin.x())/grid)),z0=int(floorf((_collisionMesh.minimum.z()-origin.z())/grid));
		const int width=int(ceilf((_collisionMesh.maximum.x()-origin.x())/grid))-x0+1,height=int(ceilf((_collisionMesh.maximum.z()-origin.z())/grid))-z0+1;
		if(width<=0 || height<=0 || uint64(width)*height>65536)return false;
		struct Cell{int parent=-2;Math::Vector3d feet;};Common::Array<Cell> cells;cells.resize(width*height);Common::Array<uint> queue;
		const uint start=(-z0)*width-x0;cells[start].parent=-1;cells[start].feet=origin;queue.push_back(start);int goal=-1;
		const int dx[]={1,-1,0,0,1,1,-1,-1},dz[]={0,0,1,-1,1,-1,1,-1};
		for(uint at=0;at<queue.size();++at){const uint id=queue[at];const Math::Vector3d position=cells[id].feet;Math::Vector3d relative=target-position;relative.y()=0;
			if((event<0 ? relative.length()<12 : relative.length()<100 && canReachEvent(_events[event],position,atan2f(target.x()-position.x(),target.z()-position.z())))){goal=id;break;}
			for(uint d=0;d<8;++d){const int x=int(id%width)+dx[d],z=int(id/width)+dz[d];if(x<0 || x>=width || z<0 || z>=height)continue;const uint next=z*width+x;if(cells[next].parent!=-2)continue;
				const Math::Vector3d delta(dx[d]*grid,0,dz[d]*grid);Math::Vector3d point=position;if(!moveInRoom(_collisionMesh,point,delta) || fabsf(point.x()-position.x()-delta.x())>.5f || fabsf(point.z()-position.z()-delta.z())>.5f)continue;
				cells[next].parent=id;cells[next].feet=point;queue.push_back(next);}
		}
		if(goal<0)return false;Common::Array<uint> path;for(int id=goal;cells[id].parent>=0;id=cells[id].parent)path.push_back(id);
		for(int p=int(path.size())-1;p>=0;--p){const Math::Vector3d point=cells[path[p]].feet;uint steps=0;while((point-_playerPosition).length()>3 && steps++<50){const Math::Vector3d delta=point-_playerPosition;_playerYaw=atan2f(delta.x(),delta.z());_keys[0]=true;updatePlayer(16);_keys[0]=false;++walked;}if((point-_playerPosition).length()>3)return false;}
		_playerYaw=atan2f(target.x()-_playerPosition.x(),target.z()-_playerPosition.z());return true;
	};

 // Explicit earned-Gold checkpoint. Piano acquisition has its own full route
 // verifier; no new game or developer item grant is added to normal play.
 _progress.startChris();if(!_progress.takeEmblem())return false;_progress.campaign.set(1,75);_progress.campaign.set(3,134);
 if(!takePianoEmblem(_progress,70))return false;uint wood=0;while(_progress.inventory.slots[wood].item!=69)++wood;if(!placePianoEmblem(_progress,wood))return false;
 Math::Vector3d spawn;bool entry=false;for(const auto &door:_doors)if(door.stage==1 && door.room==5){spawn=door.destination;entry=true;break;}if(!entry)return fail("Original entrance-to-dining ADR is absent");if(!loadRoom(1,5,&spawn,0,0) || !_diningClock.loaded || _pickups.size()!=4 || pickupAvailable(_pickups[2],_progress))return fail("Dining clock assets or hidden Shield Key binding differ");
 // Compare the actual shared prop renderer with the previous generic light,
 // then capture the original per-cut lighting and flash with the same rig.
 // Original FILTER has seven bindings, including Spot_Light01; the old
 // six-light assertion predated spotlight decoding.
 if(_roomGeometry.lights.size()!=_cameras.size() || _roomGeometry.lights[0].size()!=7)return fail("Dining authored camera lights are absent");
 {const auto lights=_roomGeometry.lights;const uint initialCut=_cameraIndex;
  if(!loadBackground(1))return false;_roomGeometry.lights.clear();if(!capture("object-light-clock-before.png"))return false;_roomGeometry.lights=lights;
  if(!capture("object-light-clock-after.png"))return false;_holdLightning=true;if(!capture("object-light-clock-flash.png"))return false;_holdLightning=false;
  for(uint view:{0U,2U,9U}){if(!loadBackground(view) || !capture(Common::String::format("object-light-dining-%u.png",view).c_str()))return false;}
  if(!loadBackground(initialCut))return false;
 }
 const auto center=[&](uint event){Math::Vector3d result;for(const auto &point:_events[event].polygon)result+=Math::Vector3d(point.getX(),0,point.getY());return result/_events[event].polygon.size();};
 if(!approach(center(3),3))return fail("Cannot collision-walk to the original Gold Emblem use area");
 const auto useGold=[&](){_inventoryOpen=true;_inventorySelection=0;while(_inventorySelection<_progress.inventory.capacity && _progress.inventory.slots[_inventorySelection].item!=70)++_inventorySelection;useInventoryItem();};
 useGold();if(_pendingUseItem!=70)return fail("Actual Gold Emblem use confirmation is absent");closeDialog(false);
 if(!_progress.inventory.count(70) || _progress.campaign.get(1,64) || diningClockBusy())return fail("Cancelled Gold placement consumed the item");
 useGold();const Math::Vector3d contact=_playerPosition;_playerPosition=spawn;closeDialog(true);_playerPosition=contact;
 if(!_progress.inventory.count(70) || _progress.campaign.get(1,64))return fail("A stale remote confirmation placed Gold");
 useGold();closeDialog(true);if(!diningClockBusy() || _diningClock.phase!=1 || _progress.inventory.count(70) || !_progress.campaign.get(1,64) || _diningClock.goldVisible)return fail("Gold placement did not begin the original staged event");
 const float timer=_diningClock.timer;_focusPaused=true;updateDiningClock(100);_focusPaused=false;_paused=true;updateDiningClock(100);_paused=false;updateDiningClock(0);
 if(_diningClock.timer!=timer || updatePlayer(100) || saveProgress(prefix) || loadRoom())return fail("Clock placement lost pause/input/save/room ownership");
 for(uint i=0;i<8;++i)updateDiningClock(100);if(_diningClock.goldVisible)return fail("Gold appeared before original 25-unit wait");updateDiningClock(100);
 if(!_diningClock.goldVisible || !capture("dining-gold-placement.png"))return fail("Gold prop did not appear after insertion wait");
 for(uint i=0;i<100 && diningClockBusy();++i)updateDiningClock(100);
 if(diningClockBusy() || _diningClock.clockX!=252 || _progress.canTakeEmblem() || !saveProgress(prefix) || !loadProgress(prefix) || !_diningClock.goldVisible || _progress.inventory.count(70))return fail("Placed Gold did not survive disk restore without respawning Wood");
 if(!approach(center(0),0))return fail("Cannot collision-walk to the original clock controls");interact();if(_diningClock.phase!=2)return fail("Clock interaction did not open original question");
 const auto key=[&](Common::KeyCode code){Common::Event event;event.type=Common::EVENT_KEYDOWN;event.kbd.keycode=code;uint32 now=_system->getMillis();handleInputEvent(event,now);};
 const auto lastPage=[&](){for(uint i=0;i<16 && _diningClock.page+1<_diningClock.pages.size();++i)key(Common::KEYCODE_RETURN);};
 lastPage();
 const auto pad=[&](uint action){uint32 now=_system->getMillis();for(bool down:{true,false}){Common::Event raw;raw.type=down ? Common::EVENT_CUSTOM_ENGINE_ACTION_START : Common::EVENT_CUSTOM_ENGINE_ACTION_END;raw.customType=kGamepadActionBase+action;_eventMan->pushEvent(raw);Common::Event translated;uint count=0;while(pollInputEvent(translated) && ++count<100)handleInputEvent(translated,now);}};
 pad(kPadCancelRun);if(diningClockBusy() || _gameMenuOpen || _progress.campaign.get(1,77))return fail("Clock cancellation opened unrelated menu or revealed key");
 interact();lastPage();pad(kPadConfirm);if(_diningClock.phase!=3)return fail("Try-it answer did not open original gear message");
 if(!capture("dining-clock-question.png"))return false;
 // A wrong setting must return the original failure message and leave the
 // key gated. Source room reentry recreates the five zero-angle objects.
 lastPage();key(Common::KEYCODE_RETURN);lastPage();key(Common::KEYCODE_RETURN);
 for(uint i=0;i<30 && _diningClock.phase==5;++i)updateDiningClock(100);
 if(_diningClock.phase!=6)return fail("Wrong-setting turn did not complete");lastPage();key(Common::KEYCODE_DOWN);key(Common::KEYCODE_RETURN);
 if(_diningClock.phase!=7 || _progress.campaign.get(1,77))return fail("Wrong clock setting revealed key or omitted original failure message");
 lastPage();key(Common::KEYCODE_RETURN);if(diningClockBusy())return fail("Wrong-result dismissal did not restore control");
 const Math::Vector3d clockFeet=_playerPosition;const float clockYaw=_playerYaw;if(!loadRoom(1,5,&clockFeet,1,clockYaw) || _diningClock.hands.angles[3]!=0)return fail("Original reentry did not reset partial clock hands");
 interact();lastPage();pad(kPadConfirm);if(_diningClock.phase!=3)return fail("Clock could not be tried after an incorrect setting");
 // Select the second source gear twice, each through the actual input path.
 for(uint turn=0;turn<2;++turn){lastPage();key(Common::KEYCODE_DOWN);key(Common::KEYCODE_RETURN);if(_diningClock.phase!=4)return fail("Second-gear selection did not open direction");
  lastPage();key(Common::KEYCODE_RETURN);if(_diningClock.phase!=5)return fail("Direction confirmation did not start hand animation");
  if(turn==0 && !capture("dining-clock-gears.png"))return false;
  for(uint i=0;i<30 && _diningClock.phase==5;++i)updateDiningClock(100);
  if(_diningClock.phase!=6 || _progress.campaign.get(1,77))return fail("Clock turn did not finish on the keep-turning question");
  lastPage();if(turn==0)key(Common::KEYCODE_RETURN);else{key(Common::KEYCODE_DOWN);key(Common::KEYCODE_RETURN);}
 }
 if(_diningClock.phase!=8 || !diningClockSolved(_diningClock.hands) || pickupAvailable(_pickups[2],_progress) || updatePlayer(100) || saveProgress(prefix))return fail("Actual angular solution bypassed the staged key reveal");
 for(uint i=0;i<79;++i)updateDiningClock(100);if(_diningClock.chimes!=6 || _diningClock.clockX!=252 || _progress.campaign.get(1,77))return fail("Clock moved before the six source chimes and waits");
 updateDiningClock(100);if(_diningClock.phase!=9)return fail("Clock slide did not start after source waits");
 for(uint i=0;i<24;++i)updateDiningClock(100);if(_progress.campaign.get(1,77) || pickupAvailable(_pickups[2],_progress))return fail("Shield Key exposed before slide completion");
 updateDiningClock(100);if(diningClockBusy() || _diningClock.clockX!=diningClockSlide(75) || !_progress.campaign.get(1,77) || !pickupAvailable(_pickups[2],_progress) || !capture("dining-clock-shield-revealed.png"))return fail("Original slide did not expose Shield Key");
 if(!approach(_pickups[2].position,8))return fail("Revealed key has no real collision-walked interaction route");
 const auto finish=[&](bool accept){for(uint i=0;i<32 && !_dialogPages.empty();++i)closeDialog(accept);};
 interact();if(_pendingWorldPickup!=2)return fail("Original key pickup prompt was not reached");finish(false);if(!pickupAvailable(_pickups[2],_progress))return fail("Cancelled key was consumed");
 const Inventory bag=_progress.inventory;for(uint i=0;i<_progress.inventory.capacity;++i){_progress.inventory.slots[i]=InventorySlot();_progress.inventory.slots[i].item=35;_progress.inventory.slots[i].quantity=1;}
 interact();finish(true);_progress.inventory=bag;if(!pickupAvailable(_pickups[2],_progress))return fail("Full bag consumed Shield Key");
 interact();finish(true);if(_progress.inventory.count(47)!=1 || !_progress.campaign.get(3,131) || pickupAvailable(_pickups[2],_progress))return fail("Earned Shield Key was not collected exactly once");
 uint shield=0;while(_progress.inventory.slots[shield].item!=47)++shield;if(_progress.inventory.slots[shield].uses!=1)return fail("Shield Key lost its original single-use count");
 if(!saveProgress(prefix) || !loadProgress(prefix) || _progress.inventory.count(47)!=1 || !_diningClock.goldVisible || _diningClock.clockX!=315.8000183105469f || pickupAvailable(_pickups[2],_progress) || interactDiningClock())return fail("Solved clock/key disk restore respawned or reactivated the puzzle");
 cleanup();_progress=previous;if(!loadRoom(stage,room,&feet,cut,yaw,&previous))return false;_campaignRandom=random;
 debug("HD dining clock: PASS: %u real collision walk updates; original models/motions/messages, Gold cancel/stale/take/placement/disk restore, actual keyboard/controller input and two quarter-turn solution, six chimes and full slide before key availability, pause/input/save ownership, key cancel/full/one-use/no respawn/disk persistence",walked);return true;
}
} }
