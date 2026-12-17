/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "common/savefile.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyRoomFlamesAndBedroom(){
 const auto progress=_progress;const auto random=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const auto feet=_playerPosition;const float yaw=_playerYaw;
 const auto fail=[&](const char *message){warning("HD room flames/bedroom detail: %s",_status.c_str());_status=message;return false;};
 uint rooms=0,litRooms=0,placements=0;
 for(uint s=1;s<=5;++s)for(uint r=0;r<32;++r){
  const auto path=ConfMan.getPath("path").join(Common::String::format("nativePC/arc/room/st%02u/r%u%02x.arc",s,s,r));if(!Common::FSNode(path).exists())continue;
  RoomFlames flames;if(!loadRoomFlames(ConfMan.getPath("path"),s,r,flames,_status))return false;++rooms;if(!flames.placements.empty())++litRooms;placements+=flames.placements.size();
 }
 if(rooms!=118 || litRooms!=18 || placements!=761)return fail("Original room candle/torch table audit differs");
 const auto finish=[&](bool accepted){for(uint n=0;n<32 && !_dialogPages.empty();++n)closeDialog(accepted);};
 uint taken=0,visible=0,animated=0;
 for(uint difficulty=0;difficulty<4;++difficulty){
  _progress.startChris(difficulty);const Math::Vector3d arrival(-100,0,-10);if(!loadRoom(2,9,&arrival,1,0) || _pickups.size()!=(difficulty==2 ? 3U:4U) || _events[7].enabled)return fail("Original bedroom contents or deleted drawer state differ");
  if(_roomFlames.placements.size()!=1 || _roomFlames.placements[0].cut!=1 || _roomFlames.candle.frames.size()!=128)return fail("Bedroom candle is absent");
  if(!difficulty){
   Graphics::Surface a,b;a.copyFrom(_background);b.copyFrom(_background);RoomProjection p(_cameras[1],kSceneWidth,kSceneHeight);
   _roomFlames.frame=0;drawRoomFlames(a,p,_roomDepth,1,_roomFlames);_roomFlames.frame=40;drawRoomFlames(b,p,_roomDepth,1,_roomFlames);
   for(int y=0;y<int(kSceneHeight);++y)for(int x=0;x<int(kSceneWidth);++x){visible+=READ_UINT32(b.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));animated+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(b.getBasePtr(x,y));}
   if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("bedroom-candle-r209-01.png")).createWriteStream());if(!out || !Image::writePNG(*out,b)){a.free();b.free();return false;}}a.free();b.free();
   if(visible<4 || animated<4)return fail("Bedroom candle has no visible animation");
  }
  for(uint index=0;index<_pickups.size();++index){const auto pickup=_pickups[index];const auto &area=_events[pickup.event];float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;for(const auto &p:area.polygon){left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY());}bool reached=false;
   for(float x=left-40;x<=right+40 && !reached;x+=10)for(float z=top-40;z<=bottom+40 && !reached;z+=10){float ground;if(!floorHeight(_collisionMesh,x,z,0,40,40,ground))continue;Math::Vector3d p(x,ground,z);moveInRoom(_collisionMesh,p,Math::Vector3d());_playerPosition=p;_playerYaw=atan2f(pickup.position.x()-p.x(),pickup.position.z()-p.z());reached=currentInteraction()==int(pickup.event);}
   if(!reached)return fail("Bedroom item has no reachable original interaction stance");
   interact();if(!_pendingPickup || _pendingWorldPickup!=int(index))return fail("Bedroom item did not open its pickup prompt");finish(false);if(_progress.campaign.get(3,pickup.collectedBit))return fail("Cancelled bedroom item was consumed");
   const auto inventory=_progress.inventory;while(_progress.inventory.add(34)){}interact();finish(true);if(_progress.campaign.get(3,pickup.collectedBit))return fail("Full bag consumed a bedroom item");_progress.inventory=inventory;
   interact();finish(true);if(!_progress.campaign.get(3,pickup.collectedBit) || _progress.inventory.count(pickup.item)!=pickup.quantity)return fail("Bedroom item did not transfer its original quantity");++taken;
  }
  if(difficulty!=2){uint slot=0;for(;slot<_progress.inventory.capacity && _progress.inventory.slots[slot].item!=101;++slot){}if(slot==_progress.inventory.capacity)return fail("Collected First Aid Box is absent");
   _inventoryOpen=true;_inventorySelection=slot;openItemExamination();if(!_examineOpen || _examineItem!=101)return fail("Original First Aid Box examination model is absent");
   _examinePitch=float(M_PI/2);examinationKey(Common::KEYCODE_RETURN);if(_pendingExamineItem!=101)return fail("First Aid Box lid does not expose its source action");finish(false);if(_progress.inventory.count(101)!=1)return fail("Cancelled box examination consumed the box");
   examinationKey(Common::KEYCODE_RETURN);finish(true);if(_progress.inventory.count(101) || _progress.inventory.count(33)!=1)return fail("First Aid Box did not yield its original First Aid Spray");_examineOpen=_inventoryOpen=false;
  }
  const char *prefix="openre-bedroom-supplies-verify";if(!saveProgress(prefix) || !loadProgress(prefix))return false;
  for(const auto &pickup:_pickups)if(pickupAvailable(pickup,_progress))return fail("Bedroom item respawned after disk reload");
  if(_progress.inventory.count(44)!=1 || _progress.inventory.count(34)!=1 || _progress.inventory.count(68)!=3 || (difficulty!=2 && _progress.inventory.count(33)!=1))return fail("Bedroom supplies changed on disk reload");
  for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 }
 // Render an authored candle/torch view in every supported room against
 // its real backdrop/depth, including late-game rooms and signed quads.
 const uint views[][3]={{1,1,0},{1,1,7},{1,1,8},{1,1,9},{1,1,10},{1,1,12},{1,1,13},{1,2,1},{1,3,7},{1,5,0},{1,6,0},{1,13,0},{1,17,1},
  {2,2,1},{2,9,1},{2,11,5},{2,12,3},{2,15,0},{2,19,0},{2,20,0},
  {3,6,1},{3,21,0},{3,25,1},{4,4,14}};
 uint rendered=0;
 for(const auto &view:views) {
  _progress.startChris();_progress.campaign.set(1,32);_progress.campaign.set(1,143);
  Common::File file;ArcIndex arc;Common::SharedPtr<RoomCollisionScene> collision;
  const auto path=ConfMan.getPath("path").join(Common::String::format("nativePC/arc/room/st%02u/r%u%02x.arc",view[0],view[0],view[1]));
  if(!file.open(Common::FSNode(path)) || !arc.load(file,_status) || !loadRoomCollision(file,arc,view[0],view[1],collision,_status) || !collision->present[0])return false;
  const auto &mesh=collision->resources[0].mesh;Math::Vector3d arrival;bool supported=false;
  for(const auto &triangle:mesh.triangles) {
   const Math::Vector3d center=(mesh.vertices[triangle.vertex[0]]+mesh.vertices[triangle.vertex[1]]+mesh.vertices[triangle.vertex[2]])/3;
   float ground;if(floorHeight(mesh,center.x(),center.z(),center.y(),1,1,ground)){arrival=Math::Vector3d(center.x(),ground,center.z());supported=true;break;}
  }
  if(!supported || !loadRoom(view[0],view[1],&arrival,view[2],0))return false;
  if(!loadBackground(view[2]))return false; // Diagnostic source cut, independent of arrival camera selection.
  if(view[0]==1 && view[1]==1 && view[2]==8){
   if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("west-stair-backdrop-08.png")).createWriteStream());if(!out || !Image::writePNG(*out,_background))return false;}
   for(const auto &flame:_roomFlames.placements)if(roomFlameVisible(1,1,flame.cut,8)){
    ProjectedPoint center,top;RoomProjection p(_cameras[8],kSceneWidth,kSceneHeight);
    if(p.project(flame.position,center) && p.project(flame.position+Math::Vector3d(0,128*flame.scale.y(),0),top))debug("HD west stair flame: cut%d effect%x source(%.10f,%.10f,%.10f) center(%.3f,%.3f) height%.3f angle%.6f",flame.cut,flame.effect,flame.position.x(),flame.position.y(),flame.position.z(),center.x,center.y,fabsf(top.y-center.y),flame.angle.z());
   }
  }
  Graphics::Surface a,b;a.copyFrom(_background);b.copyFrom(_background);RoomProjection projection(_cameras[view[2]],kSceneWidth,kSceneHeight);
  _roomFlames.frame=0;drawRoomFlames(a,projection,_roomDepth,view[2],_roomFlames);
  _roomFlames.frame=40;drawRoomFlames(b,projection,_roomDepth,view[2],_roomFlames);
  uint pixels=0,changes=0;for(int y=0;y<int(kSceneHeight);++y)for(int x=0;x<int(kSceneWidth);++x) {
   pixels+=READ_UINT32(b.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));
   changes+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(b.getBasePtr(x,y));
  }
  debug("HD room flame render: r%u%02x cut%u visible%u animated%u",view[0],view[1],view[2],pixels,changes);
  bool capture=true;if(ConfMan.hasKey("hd_transition_capture")) {
   const auto path=ConfMan.getPath("hd_transition_capture").join(Common::String::format("room-flame-r%u%02x-%02u.png",view[0],view[1],view[2]));
   Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(path).createWriteStream());capture=out && Image::writePNG(*out,b);
  }
  if(view[0]==1 && view[1]==1 && view[2]==8 && ConfMan.hasKey("hd_transition_capture")){
   for(uint frame:{0U,80U,127U}){
    Graphics::Surface sample;sample.copyFrom(_background);_roomFlames.frame=frame;drawRoomFlames(sample,projection,_roomDepth,8,_roomFlames);
    Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("west-stair-animation-%u.png",frame))).createWriteStream());
    const bool ok=out && Image::writePNG(*out,sample);sample.free();if(!ok){a.free();b.free();return false;}
   }
   float ground;if(!floorHeight(_collisionMesh,-400,70,400,5,5,ground))return fail("West stair live capture has no supported landing");
   _playerPosition=Math::Vector3d(-400,ground,70);_playerYaw=0;_roomFlames.frame=40;_cameraPan.reset();
   const bool previousWide=_wide;_wide=true;const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kWideWidth,kWideHeight,&format);draw();
   Graphics::Surface sample;sample.copyFrom(*_system->lockScreen());_system->unlockScreen();
   Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("west-stair-live.png")).createWriteStream());
   uint scenePixels=0;for(int y=144;y<sample.h-60;++y)for(int x=0;x<sample.w;++x)scenePixels+=READ_UINT32(sample.getBasePtr(x,y))!=sample.format.RGBToColor(15,18,22);
   const bool ok=out && Image::writePNG(*out,sample) && scenePixels>50000;sample.free();_wide=previousWide;initGraphics(kSceneWidth,kSceneHeight,&format);_cameraPan.reset();if(!ok){a.free();b.free();return fail("West stair live renderer did not present the room");}
  }
  a.free();b.free();if(!capture || ((view[0]!=1 || view[1]!=1 || view[2]!=12) && (pixels<4 || changes<4)))return fail("Original room flame has no visible animation in its authored view");++rendered;
  if(view[0]==2 && view[1]==15) {
   _darkRoom.lighting.lit=false;if(!loadBackground(view[2]))return false;
   a.copyFrom(_background);drawRoomFlames(a,projection,_roomDepth,darkRoomScreen(view[2],false),_roomFlames);
   bool unchanged=true;for(int y=0;y<int(kSceneHeight);++y)for(int x=0;x<int(kSceneWidth);++x)unchanged &= READ_UINT32(a.getBasePtr(x,y))==READ_UINT32(_background.getBasePtr(x,y));
   a.free();if(!unchanged)return fail("Unlit dark room shows lit candle flames");
  }
 }
 debug("HD room flame views: PASS %u authored views; unlit dark-room isolation",rendered);
 if(!loadRoom(stage,room,&feet,cut,yaw,&progress))return false;_progress=progress;_campaignRandom=random;
 debug("HD room flames/bedroom: PASS %u room archives/%u candle-torch rooms/%u original placements; bedroom %u visible/%u animated flame pixels, %u pickups across all4 difficulties, reachable cancel/fullbag/take, box-to-spray lid examination and disk no-respawn",rooms,litRooms,placements,visible,animated,taken);return true;
}
bool ProbeEngine::verifyAmbience(){
	const ProgressState saved=_progress;const CampaignRandom random=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
	const auto fail=[&](const char *text)->bool{_status=text;return false;};
	const auto png=[&](const char *name,const Graphics::Surface &image)->bool{if(!ConfMan.hasKey("hd_transition_capture"))return true;Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());return out && Image::writePNG(*out,image);};
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth,kSceneHeight,&format);_wide=false;
 if(!verifyRoomFlamesAndBedroom())return false;
	_progress.startChris();RoomDoor dining;for(const auto &door:_doors)if(door.stage==1 && door.room==5)dining=door;
	if(dining.room!=5 || !loadRoom(1,5,&dining.destination,dining.cut,dining.yaw))return false;
	if(_roomFlames.placements.size()!=133 || _roomFlames.candle.frames.size()!=128 || _roomFlames.fire.frames.size()!=30 || _roomFlames.fireTall.frames.size()!=30)return fail("Original dining flame placements/atlases differ");
	uint animated=0,visible=0;
	for(uint view:{0U,1U,2U,3U,4U,10U}){if(!loadBackground(view))return false;Graphics::Surface a,b;a.copyFrom(_background);b.copyFrom(_background);const RoomProjection projection(_cameras[view],kSceneWidth,kSceneHeight);
		_roomFlames.frame=0;drawRoomFlames(a,projection,_roomDepth,view,_roomFlames);_roomFlames.frame=40;drawRoomFlames(b,projection,_roomDepth,view,_roomFlames);
		uint changed=0,drawn=0;for(int y=0;y<int(kSceneHeight);++y)for(int x=0;x<int(kSceneWidth);++x){changed+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(b.getBasePtr(x,y));drawn+=READ_UINT32(b.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));}
		animated+=changed;visible+=drawn;const bool ok=png(Common::String::format("dining-flames-%u.png",view).c_str(),b);a.free();b.free();if(!ok)return false;
		debug("HD dining flames: cut%u visible%u animated%u",view,drawn,changed);
	}
	if(animated<20 || visible<20)return fail("Original candle/fire atlas animation has no visible effect");
	if(!showMessage("The candlelight falls across the old picture.\nA faded café sign appears in the painting."))return false;
	if(!dialogRevealing())return fail("Inspection text appeared all at once");updateDialogPresentation(100);
	_focusPaused=true;const uint before=_dialogRevealMs;updateDialogPresentation(100);_focusPaused=false;if(before!=_dialogRevealMs)return fail("Inspection letters advanced without focus");
	Graphics::Surface panel;panel.copyFrom(_background);
	for(uint height:{kWideHeight,kSceneHeight}){
		Graphics::Surface layout;layout.create(kSceneWidth,height,format);const uint32 color=format.RGBToColor(180,120,60);layout.fillRect(layout.getRect(),color);drawDialog(layout);byte r,g,b;
		format.colorToRGB(READ_UINT32(layout.getBasePtr(96,height-192)),r,g,b);
		const bool blended=r==180*107/255 && g==120*107/255 && b==60*107/255;
		const bool bottom=READ_UINT32(layout.getBasePtr(96,height-360))==color;
		layout.free();if(!blended || !bottom){panel.free();return fail("Short inspection panel is not translucent and bottom-anchored");}
	}
	panel.copyRectToSurface(_background,0,0,_background.getRect());drawDialog(panel);png("inspection-letter-reveal.png",panel);panel.free();
	Common::Event key;key.type=Common::EVENT_KEYDOWN;key.kbd.keycode=Common::KEYCODE_RETURN;uint32 last=_system->getMillis();handleInputEvent(key,last);
	if(_dialogPages.empty() || dialogRevealing())return fail("First Enter did not reveal the current inspection page");
	panel.copyFrom(_background);drawDialog(panel);png("inspection-translucent-full.png",panel);panel.free();
	handleInputEvent(key,last);if(!_dialogPages.empty())return fail("Second Enter did not close completed inspection text");
	const auto weather=[&](uint32 elapsed,bool pause=false){_lightningClock.advance(elapsed,pause);return updateRoomAmbience(elapsed);};
	const uint thunder=_sound->thunderSoundsPlayed();_lightningClock.trigger();updateRoomAmbience(1);for(uint i=0;i<9;++i)weather(100);
	if(_sound->thunderSoundsPlayed()!=thunder)return fail("Thunder played before its original delayed cue");weather(100);
	if(_sound->thunderSoundsPlayed()!=thunder+1)return fail("Lightning did not release its original thunder sound");
	_focusPaused=true;const int pending=_thunderSoundMs;weather(100,true);_focusPaused=false;if(pending!=_thunderSoundMs)return fail("Pending thunder advanced without focus");
	for(uint i=0;i<24;++i)weather(100);if(_sound->thunderSoundsPlayed()!=thunder+2)return fail("Secondary original thunder rumble did not play");
	if(!_sound->verifyRoomAmbienceAudio(_status))return false;
	_progress.campaign.set(1,3);_progress.campaign.set(0,3);RoomDoor corridor;for(const auto &door:_doors)if(door.stage==1 && door.room==3)corridor=door;
	if(corridor.room!=3 || !loadRoom(1,3,&corridor.destination,corridor.cut,corridor.yaw))return false;
	if(_thunderSoundMs!=-1 || _roomFlames.stage!=1 || _roomFlames.room!=3 || _roomFlames.placements.size()!=1 || _roomFlames.placements[0].cut!=7)return fail("Dining effects leaked into the corridor or its original candle is absent");
	if(_enemies.actors.empty())return fail("No installed corridor zombie for audio replay");_playerPosition=_enemies.actors[0].position+Math::Vector3d(0,0,300);_enemies.actors[0].controller=1;
	const uint vocals=_sound->ambientVoicesPlayed();const CampaignRandom simulation=_campaignRandom;for(uint i=0;i<101;++i)updateRoomAmbience(100);
	if(_sound->ambientVoicesPlayed()!=vocals+1 || memcmp(simulation.words,_campaignRandom.words,sizeof(simulation.words)))return fail("Live zombie vocal scheduling failed or changed combat randomness");
	if(!_sound->verifyEnemyFootsteps(_status))return false;
 const uint steps=_sound->enemyStepsPlayed();for(uint i=0;i<70;++i)updateEnemies(100);
 if(_sound->enemyStepsPlayed()<steps+2)return fail("Live zombie animation did not release its original footsteps");
 _paused=true;const uint heldSteps=_sound->enemyStepsPlayed();updateEnemies(100);_paused=false;
 if(heldSteps!=_sound->enemyStepsPlayed())return fail("Paused zombie emitted footstep sounds");
 // Exercise automatic strikes through the same wall-clock order as the main
	// loop, not only a manually triggered flash in the dining room.
	const uint corridorThunder=_sound->thunderSoundsPlayed();
	for(uint i=0;i<160;++i)weather(100);
	if(_sound->thunderSoundsPlayed()<corridorThunder+2)return fail("Natural corridor storm did not play both thunder cues");
	if(!_sound->verifyRoomAmbienceAudio(_status))return false;
	RoomDoor hall;for(const auto &door:_doors)if(door.stage==1 && door.room==6)hall=door;
	// r103 connects through r105 to the hall.
	if(!hall.room){RoomDoor hallRoute;for(const auto &door:_doors)if(door.stage==1 && door.room==5)hallRoute=door;
		if(hallRoute.room!=5 || !loadRoom(1,5,&hallRoute.destination,hallRoute.cut,hallRoute.yaw))return false;
		for(const auto &door:_doors)if(door.stage==1 && door.room==6)hall=door;}
	if(hall.room!=6 || !loadRoom(1,6,&hall.destination,hall.cut,hall.yaw))return false;
	if(_roomFlames.placements.size()!=261 || _roomFlames.candle.frames.size()!=128 || !_roomFlames.fire.frames.empty())return fail("Original hall candle placements/atlas differ");
	uint calibrated=0;for(const auto &flame:_roomFlames.placements){float x,y;if(hallCandleWick(flame,0,x,y))++calibrated;}
	if(calibrated!=22)return fail("Hall wick calibration no longer matches the installed source placements");
 uint stairCalibrated=0;for(const auto &flame:_roomFlames.placements){float x,y;if(hallCandleWick(flame,14,x,y))++stairCalibrated;}
 if(stairCalibrated!=8)return fail("Stairway wick calibration no longer matches eight original source candles");
	uint hallVisible=0,hallAnimated=0;
	for(uint view=0;view<15;++view){
		if(!loadBackground(view))return false;Graphics::Surface a,b;a.copyFrom(_background);b.copyFrom(_background);const RoomProjection projection(_cameras[view],kSceneWidth,kSceneHeight);
		_roomFlames.frame=0;drawRoomFlames(a,projection,_roomDepth,view,_roomFlames);_roomFlames.frame=40;drawRoomFlames(b,projection,_roomDepth,view,_roomFlames);
		uint drawn=0,changed=0;for(int y=0;y<int(kSceneHeight);++y)for(int x=0;x<int(kSceneWidth);++x){drawn+=READ_UINT32(b.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));changed+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(b.getBasePtr(x,y));}
		hallVisible+=drawn;hallAnimated+=changed;
		const bool ok=png(Common::String::format("hall-candles-%u.png",view).c_str(),b);a.free();b.free();const bool required=view==0 || view==1 || view==5 || view==6 || view==7 || view==14;
  if(!ok || (required && (drawn<4 || changed<4)))return fail("Hall candle flame has no visible animation in an authored view");
  if(view==14){
   for(uint frame:{0U,80U,127U}){Graphics::Surface sample;sample.copyFrom(_background);_roomFlames.frame=frame;drawRoomFlames(sample,projection,_roomDepth,view,_roomFlames);const bool saved=png(Common::String::format("hall-stair-animation-%u.png",frame).c_str(),sample);sample.free();if(!saved)return false;}
   _roomFlames.frame=40;draw();Graphics::Surface live;live.copyFrom(*_system->lockScreen());_system->unlockScreen();const bool saved=png("hall-stair-live.png",live);live.free();if(!saved)return false;
  }
		debug("HD hall candles: cut%u visible%u animated%u",view,drawn,changed);
	}
	const float candleFrame=_roomFlames.frame;_gameMenuOpen=true;updateRoomAmbience(100);_gameMenuOpen=false;_focusPaused=true;updateRoomAmbience(100);_focusPaused=false;
	if(_roomFlames.frame!=candleFrame)return fail("Hall candle animation ignored menu/focus pause");updateRoomAmbience(100);if(_roomFlames.frame<=candleFrame)return fail("Hall candle animation did not resume");
	const uint hallThunder=_sound->thunderSoundsPlayed();for(uint i=0;i<160;++i)weather(100);
	if(_sound->thunderSoundsPlayed()<hallThunder+2 || !_sound->verifyRoomAmbienceAudio(_status))return fail("Natural main-hall storm or original thunder PCM is missing");
	// A long frame must not stretch the sound delay behind the flash.
	const uint slow=_sound->thunderSoundsPlayed();_lightningClock.trigger();updateRoomAmbience(1);weather(3500);
	if(_sound->thunderSoundsPlayed()!=slow+2)return fail("Slow rendering lost or delayed thunder boundaries");
	const uint crossing=_sound->thunderSoundsPlayed();_lightningClock.trigger();updateRoomAmbience(1);weather(500);
	RoomDoor crossingDoor;for(const auto &door:_doors)if(door.stage==1 && door.room==5)crossingDoor=door;
	if(crossingDoor.room!=5 || !loadRoom(1,5,&crossingDoor.destination,crossingDoor.cut,crossingDoor.yaw) || _thunderSoundMs!=500)return fail("Room change discarded a pending thunderclap");
	weather(500);if(_sound->thunderSoundsPlayed()!=crossing+1)return fail("Pending thunderclap did not follow player into the dining room");
	weather(2334);if(_sound->thunderSoundsPlayed()!=crossing+2)return fail("Dining-room secondary thunder was lost during a long frame");
	weather(8666);weather(3500);
	if(_sound->thunderSoundsPlayed()!=crossing+4)return fail("Automatic dining-room thunder fell behind its flash clock");
	if(!verifyPickupGlints())return false;
	_progress=saved;if(!loadRoom(stage,room,&feet,cut,yaw,&saved))return false;_campaignRandom=random;
	debug("HD ambience: PASS: translucent inspection panel, Unicode letter reveal/Enter completion/focus pause, original delayed thunder cues/native mixer/pause, original zombie groan/weapon voices/no overlap/campaign RNG conservation, live MSL footsteps/separate voice/native mixer pause, %u flame pixels/%u animated changes across six dining cameras, room-exit cleanup; 261 original hall placements/15 walking views/eight stair wick anchors/menu and focus pause; original EFL shader/particle and full audio scheduler parity remain pending",visible,animated);return true;
}
} }
