/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyMap(){
 const auto fail=[&](const char *message){warning("HD map detail: %s",_status.c_str());_status=message;warning("HD map failure: %s",message);return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_progress.startChris();_paused=false;_automaticCamera=true;
 if(_mapData.rooms.size()!=154 || !loadRoom(1,6))return fail("Original map table or starting hall unavailable");
 for(uint stage=1;stage<=5;++stage){if(!loadMapArt(stage))return false;for(const auto &r:_mapData.rooms)if(r.stage==stage && r.drawable())if(r.source.right>int(_mapOutline[r.atlas].width) || r.source.bottom>int(_mapOutline[r.atlas].height))return fail("An original room UV leaves its atlas");}
 uint32 last=_system->getMillis();
 const auto key=[&](Common::KeyCode code){Common::Event e;e.type=Common::EVENT_KEYDOWN;e.kbd.keycode=code;handleInputEvent(e,last);e.type=Common::EVENT_KEYUP;handleInputEvent(e,last);};
 const auto capture=[&](const char *name)->bool{Graphics::Surface image;image.create(kSceneWidth, screenHeight(_wide),format);drawMap(image);bool ok=true;if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out && Image::writePNG(*out,image);}image.free();return ok;};
 // Reproduce actual ADR transitions; direct loadRoom calls used to hide the
 // regression because doors pass a non-null departure progress snapshot.
 const auto enter=[&](uint destination){
  for(uint d=0;d<_doors.size();++d){const auto door=_doors[d];if(door.stage!=1 || door.room!=destination)continue;
   float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;for(const auto &p:door.polygon){left=MIN(left,p.getX());right=MAX(right,p.getX());top=MIN(top,p.getY());bottom=MAX(bottom,p.getY());}
   for(uint band=0;band<12;++band)for(float x=left-40;x<=right+40;x+=10)for(float z=top-40;z<=bottom+40;z+=10){float ground;
    if(!floorHeight(_collisionMesh,x,z,band*50,40,40,ground))continue;Math::Vector3d feet(x,ground,z);moveInRoom(_collisionMesh,feet,Math::Vector3d());
    for(uint h=0;h<8;++h)if(facingDoor(_doors,feet,h*float(M_PI/4))==int(d)){_playerPosition=feet;_playerYaw=h*float(M_PI/4);useDoor();return _stage==1 && _room==destination;}
   }
  }return false;
 };
 if(!enter(5) || !enter(3) || !enter(18))return fail("Actual hall/dining/Kenneth/onward doorway route failed");
 for(uint room:{6U,5U})if(!_mapData.explored(_progress.campaign,*_mapData.get(1,room)))return fail("Normal door transition lost a visited room");
 //Original103 entered from map105 selects104; this actual ADR arrives at
 //Y400.24, above its395 boundary. Lower stances select221 instead. The
 //physical room number is not its explored map record.
 if(!_mapData.explored(_progress.campaign,*_mapData.get(1,4)))return fail("Kenneth corridor lost its original context/height map record");
 const auto *onward=_mapData.locate(_stage,_room,_playerPosition.y(),_progress.campaign,&_mapRoomContext);
 if(!onward || onward->stage!=1 || onward->room!=0x12 || !_mapData.explored(_progress.campaign,*onward))return fail("Onward corridor failed its source height map alias");
 if(!openMap() || _mapFloor!=2 || _mapArtStage!=1 || !capture("map-door-route-1f.png"))return fail("Onward corridor opened the wrong map floor");mapKey(Common::KEYCODE_ESCAPE);
 const char *routePrefix="openre-hd-map-route-verify";
 if(!saveProgress(routePrefix))return false;const auto savedRoute=_progress.campaign;_progress.startChris();if(!loadProgress(routePrefix))return false;
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(routePrefix)+suffix);
 if(memcmp(savedRoute.words,_progress.campaign.words,sizeof(savedRoute.words)))return fail("Saving/reloading the actual doorway route lost exploration");
 const auto routeFlags=_progress.campaign;if(loadRoom(9,255) || memcmp(routeFlags.words,_progress.campaign.words,sizeof(routeFlags.words)))return fail("Failed doorway load changed map exploration");
 // Source-height records change while walking inside a single loaded room.
 if(!loadRoom(1,6))return fail("Cannot reload hall for height test");
 bool upperFound=false;for(float level=450;level<=750 && !upperFound;level+=50)for(float x=-700;x<=700 && !upperFound;x+=50)for(float z=-700;z<=900 && !upperFound;z+=50){float ground;
  if(floorHeight(_collisionMesh,x,z,level,40,40,ground) && ground>=445){_playerPosition=Math::Vector3d(x,ground,z);upperFound=true;}
 }
 if(!upperFound)return fail("No supported upper main-hall map stance");updatePlayer(1);
 if(!_mapData.explored(_progress.campaign,*_mapData.get(2,0x22)) || !openMap() || _mapFloor!=1 || !capture("map-hall-upper-height.png"))return fail("Walking to upper hall did not record/select its 2F map");mapKey(Common::KEYCODE_ESCAPE);
 // Start the existing clean-state menu tests after the real doorway regression.
 _progress.startChris();if(!loadRoom(1,6))return false;
 key(Common::KEYCODE_i);key(Common::KEYCODE_UP);key(Common::KEYCODE_RIGHT);key(Common::KEYCODE_RIGHT);key(Common::KEYCODE_RETURN);
 if(!_mapOpen || !_inventoryOpen || _mapRegion!=0 || _mapFloor!=2 || _mapArtStage!=1)return fail("Inventory Map header failed to open mansion 1F");
 const auto feet=_playerPosition;const float motion=_motionFrame;const uint health=_progress.health;const auto campaign=_progress.campaign;const float flame=_roomFlames.frame;
 key(Common::KEYCODE_w);key(Common::KEYCODE_SPACE);updatePlayer(100);updateRoomAmbience(100);updateCameraPan(100);
 if(_playerPosition!=feet || _motionFrame!=motion || _progress.health!=health || _roomFlames.frame!=flame || memcmp(campaign.words,_progress.campaign.words,sizeof(campaign.words)))return fail("Map did not freeze simulation or changed progress");
 if(!capture("map-hall-1f.png"))return false;
 _focusPaused=true;key(Common::KEYCODE_ESCAPE);if(!_mapOpen)return fail("Unfocused input closed the map");_focusPaused=false;
 const auto explored=_progress.campaign;for(const auto &r:_mapData.rooms)if(r.stage==1)_progress.campaign.set(7,r.flag);if(!capture("map-mansion-1f-layout.png"))return false;_progress.campaign=explored;
 key(Common::KEYCODE_RIGHT);if(_mapRegion!=0)return fail("Map revealed an unexplored area");
 // Display-only fixture exercises every region/floor/page; this does not
 // grant map pickups or claim the later areas are campaign-reachable.
 for(const auto &r:_mapData.rooms)if(r.drawable())_progress.campaign.set(7,r.flag);
 const uint beforeFloor=_mapFloor,beforeArt=_mapArtStage;const bool beforeWide=_wide;
 for(uint floor:{1U,2U}){_mapFloor=floor;if(!loadMapArt(_mapData.stageFor(0,floor)))return false;
  for(bool wide:{false,true}){_wide=wide;if(!capture(Common::String::format("map-aspect-mansion-%u-%u.png",floor,wide ? 450U : 600U).c_str()))return false;}
 }
 _mapFloor=beforeFloor;_wide=beforeWide;if(!loadMapArt(beforeArt))return false;
 for(uint area=1;area<5;++area){key(Common::KEYCODE_RIGHT);if(_mapRegion!=area)return fail("Known area cycling failed");if(!capture(Common::String::format("map-area-%u.png",area).c_str()))return false;}
 key(Common::KEYCODE_RIGHT);if(_mapRegion!=0)return fail("Area wrap failed");key(Common::KEYCODE_LEFT);if(_mapRegion!=4)return fail("Reverse area selection failed");_progress.campaign=explored;
 key(Common::KEYCODE_ESCAPE);if(_mapOpen || !_inventoryOpen || _inventoryHeader!=2)return fail("Map cancel did not restore inventory header");key(Common::KEYCODE_i);
 key(Common::KEYCODE_m);if(!_mapOpen || _mapReturnInventory)return fail("Direct M shortcut failed");key(Common::KEYCODE_m);if(_inventoryOpen || _mapOpen)return fail("Direct map close did not return to play");
 RoomDoor dining;bool found=false;for(const auto &door:_doors)if(door.stage==1 && door.room==5){dining=door;found=true;break;}
 if(!found || !loadRoom(1,5,&dining.destination,dining.cut,dining.yaw))return false;
 const Math::Vector3d upper(250,400,250);if(!loadRoom(2,2,&upper,0,0))return false;
 if(!_mapData.explored(_progress.campaign,*_mapData.get(1,6)) || !_mapData.explored(_progress.campaign,*_mapData.get(1,5)) || !_mapData.explored(_progress.campaign,*_mapData.get(2,2)))return fail("Room visits were not retained");
 key(Common::KEYCODE_m);if(!_mapOpen || _mapFloor!=1)return fail("Upstairs dining room opened the wrong authored floor");
 // Verify the source floor index against the table, independently of names.
 if(_mapFloor!=_mapData.get(2,2)->floor)return fail("Map floor differs from source");
 key(Common::KEYCODE_PAGEUP);if(_mapFloor!=2 || _mapArtStage!=1)return fail("Visited floor cycling unavailable");key(Common::KEYCODE_PAGEDOWN);if(_mapFloor!=1)return fail("Reverse floor cycling unavailable");
 if(!capture("map-dining-upper.png"))return false;key(Common::KEYCODE_ESCAPE);
 const char *prefix="openre-hd-map-verify";auto *saves=_system->getSavefileManager();const auto cleanup=[&](){for(const char *file:{"openre-hd-map-verify-a.sav","openre-hd-map-verify-b.sav"}){saves->clearError();saves->removeSavefile(file);}};cleanup();
 if(!saveProgress(prefix))return false;_progress.startChris();if(!loadProgress(prefix))return false;cleanup();
 if(!_mapData.explored(_progress.campaign,*_mapData.get(1,6)) || !_mapData.explored(_progress.campaign,*_mapData.get(2,2)))return fail("Disk reload lost explored rooms");
 // Actual mapped controller events, rather than calling the map handler directly.
 const auto tap=[&](GamepadAction action){for(auto type:{Common::EVENT_CUSTOM_ENGINE_ACTION_START,Common::EVENT_CUSTOM_ENGINE_ACTION_END}){Common::Event e;e.type=type;e.customType=kGamepadActionBase+action;_eventMan->pushEvent(e);Common::Event translated;while(pollInputEvent(translated))handleInputEvent(translated,last);}};
 tap(kPadInventory);tap(kPadUp);tap(kPadRight);tap(kPadRight);tap(kPadConfirm);if(!_mapOpen)return fail("Gamepad cannot open Map header");tap(kPadLeftShoulder);if(_mapFloor!=2)return fail("Gamepad floor shoulder failed");tap(kPadCancelRun);if(_mapOpen || !_inventoryOpen)return fail("Gamepad cannot return to inventory");tap(kPadCancelRun);
 _wide=true;initGraphics(kWideWidth, kWideHeight,&format);key(Common::KEYCODE_m);if(!_mapOpen || !capture("map-wide.png"))return false;key(Common::KEYCODE_ESCAPE);_wide=false;initGraphics(kSceneWidth, kSceneHeight,&format);
 // Missing art must preserve the previous usable screen and selection.
 if(!openMap())return false;const uint stage=_mapArtStage;const auto path=ConfMan.getPath("path");ConfMan.setPath("path",Common::Path("/openre-map-verification-missing"));bool rejected=!loadMapArt(stage==1 ? 2 : 1);ConfMan.setPath("path",path);if(!rejected || _mapArtStage!=stage || !_mapOpen)return fail("Failed atlas load discarded the working map");mapKey(Common::KEYCODE_ESCAPE);
 //Explicit map-service fixture in the Residence. This calls the real room
 //map owner; it does not move shelves, set their puzzle bits or prove a route.
 for(uint character=0;character<2;++character){
 if(character)_progress.startJill();else _progress.startChris();_mapRoomContext=MapRoomContext();_automaticCamera=false;
 const Math::Vector3d residence(103.5f,0,-140);
 if(!loadRoom(4,6,&residence,4,0))return fail("Residence map-service fixture cannot load original room/camera");
 const auto beforeLayout=_progress;const auto beforeRandom=_campaignRandom;
 if(!refreshCurrentRoomMapLayout()||_mapRoomContext.stage!=4||_mapRoomContext.room!=24||_progress.campaign.get(5,_mapData.get(4,6)->flag)||!_progress.campaign.get(5,_mapData.get(4,24)->flag))return fail("Residence layout operation did not replace406 with418");
  if(_mapData.visible(_progress.campaign,*_mapData.get(4,6))||!_mapData.visible(_progress.campaign,*_mapData.get(4,24)))return fail("Native map still draws its superseded closed Residence outline");
 for(uint bank=0;bank<8;++bank)if(bank!=5)for(uint bit=0;bit<CampaignFlags::capacity(bank);++bit)if(beforeLayout.campaign.get(bank,bit)!=_progress.campaign.get(bank,bit))return fail("Room map refresh changed a non-map campaign bank");
 if(memcmp(beforeLayout.inventory.slots,_progress.inventory.slots,sizeof(beforeLayout.inventory.slots))||beforeLayout.health!=_progress.health||memcmp(beforeRandom.words,_campaignRandom.words,sizeof(beforeRandom.words)))return fail("Room map refresh changed player resources or RNG");
 for(uint i=0;i<8;++i)updatePlayer(1);
 if(_progress.campaign.get(5,_mapData.get(4,6)->flag)||!openMap()||!capture(Common::String::format("map-residence-open-layout-%u.png",character).c_str()))return fail("Native per-frame update/UI restored the old Residence layout");mapKey(Common::KEYCODE_ESCAPE);
 const char*layoutPrefix="openre-hd-map-layout-verify";
 if(!saveProgress(layoutPrefix))return fail("Residence map-service fixture could not write its private checkpoint");
 _progress.startChris();_mapRoomContext=MapRoomContext();if(!loadProgress(layoutPrefix))return fail("Residence layout checkpoint did not restore");
 for(const char*suffix:{"-a.sav","-b.sav"})saves->removeSavefile(Common::String(layoutPrefix)+suffix);
 if(_mapRoomContext.stage!=4||_mapRoomContext.room!=24||_progress.campaign.get(5,_mapData.get(4,6)->flag)||_progress.campaign.get(1,136)||_progress.campaign.get(1,156))return fail("Map layout reload lost its alias or invented a bookcase solution");
 RoomDoor out;bool foundOut=false;for(const auto&door:_doors)if(door.stage==4&&door.room==5){out=door;foundOut=true;break;}
 if(!foundOut||!loadRoom(out.stage,out.room,&out.destination,out.cut,out.yaw))return fail("Residence map-service fixture could not take its actual ADR exit");
 RoomDoor back;bool foundBack=false;for(const auto&door:_doors)if(door.stage==4&&door.room==6){back=door;foundBack=true;break;}
 if(!foundBack||!loadRoom(back.stage,back.room,&back.destination,back.cut,back.yaw)||_mapRoomContext.room!=24||_progress.campaign.get(5,_mapData.get(4,6)->flag))return fail("Residence return visit re-added its old map outline");
 }
 debug("HD map: PASS: actual hall/dining/Kenneth/onward ADR route, original ordered joined/context/pair/height aliases, upper hall update and failure conservation; 154 original room records/all five atlas sets, UI/pause/persistence/controller/aspect/missing-art checks; actual Residence406->418 bank5-only map operation, native frame/UI/save/reload/return and no puzzle/reward changes. Residence map-service fixture only, not a bookcase/ladder route");return true;
}
} }
