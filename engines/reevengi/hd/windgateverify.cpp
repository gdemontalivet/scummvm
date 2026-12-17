/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "common/config-manager.h"
#include "common/file.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "common/savefile.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyWindGate(){
 const auto fail=[&](const char *text){warning("HD wind gate detail: %s",_status.c_str());_status=text;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=false;_roomMode=true;_progress.startChris();
 Common::File file;ArcIndex arc;SceneMesh collision;
 if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/room/st03/r311.arc"))) || !arc.load(file,_status))return false;
 for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path=="room\\sbc\\st03\\r311\\r311"){Common::Array<byte> bytes;if(!arc.readEntry(file,i,bytes,_status) || !decodeCollisionMesh(bytes,collision,_status))return false;break;}
 Math::Vector3d entry;bool floor=false;
 for(const auto &face:collision.triangles){const auto p=(collision.vertices[face.vertex[0]]+collision.vertices[face.vertex[1]]+collision.vertices[face.vertex[2]])/3;float y;if(floorHeight(collision,p.x(),p.z(),p.y(),40,40,y)){entry=Math::Vector3d(p.x(),y,p.z());floor=true;break;}}
 const uint32 roomStart=_system->getMillis();
 if(!floor || !loadRoom(3,0x11,&entry,7,0) || !_windGate.loaded || _events.size()!=8)return fail("Original r311 puzzle objects failed to load");
 debug("HD wind gate profile: room initialization %u ms",_system->getMillis()-roomStart);
 if(!_windGate.weather || !_sound->verifyForestEnvironment(_status))return fail("Forest weather/audio assets are absent");
 const auto weatherRng=_campaignRandom;
 const float weatherStart=_windGate.weatherFrame;updateWindGate(100);
 if(_windGate.weatherFrame<=weatherStart)return fail("Forest rainfall/runoff clock never advances");
 const float weatherPaused=_windGate.weatherFrame;
 for(uint state=0;state<3;++state){_focusPaused=state==0;_gameMenuOpen=state==1;_inventoryOpen=state==2;updateWindGate(100);}
 _focusPaused=_gameMenuOpen=_inventoryOpen=false;
 if(_windGate.weatherFrame!=weatherPaused || memcmp(&weatherRng,&_campaignRandom,sizeof(weatherRng)))return fail("Paused weather advanced or changed combat RNG");
 for(uint cut:{3U,4U,5U,7U,9U,10U,14U}){
  if(!loadBackground(cut))return false;Graphics::Surface base;base.copyFrom(_background);auto depth=_roomDepth;RoomProjection projection(_cameras[cut], kSceneWidth, kSceneHeight);projection.setLinearSampling(true);
  if(!renderRoomGeometry(_roomGeometry,cut,true,base,projection,depth,_status,nullptr,6))return false;
  ActorFlash flash;drawWindGate(base,projection,depth,flash);
  for(uint parts:{1U,2U,4U,7U}){
   Graphics::Surface a,b;a.copyFrom(base);b.copyFrom(base);auto da=depth,db=depth;
   const uint32 start=_system->getMillis();drawForestWeather(*_windGate.weather,cut,0,_cameras[cut],a,projection,da,parts);
   const uint32 ms=_system->getMillis()-start;drawForestWeather(*_windGate.weather,cut,13,_cameras[cut],b,projection,db,parts);
   uint pixels=0,moving=0;for (int y = 0; y < int(kSceneHeight); ++y)for (int x = 0; x < int(kSceneWidth); ++x){pixels+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(base.getBasePtr(x,y));moving+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(b.getBasePtr(x,y));}
   debug("HD forest weather cut%u parts%u: visible%u animated%u pixels, %u ms",cut,parts,pixels,moving,ms);
   if((parts==1 && (cut==4 || cut==14)) || (parts==2 && cut<8) || parts==4){if(pixels<5 || moving<5)return fail("Original water or native rainfall is invisible/static");}
   if(da!=depth || db!=depth)return fail("Transparent forest weather modified collision/occlusion depth");
   if(ConfMan.hasKey("hd_transition_capture") && parts==7){
    for(uint frame=0;frame<2;++frame){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("forest-weather-cut%u-frame%u.png",cut,frame))).createWriteStream());if(!out || !Image::writePNG(*out,frame ? b:a))return false;}
   }
   // A fully foreground surface must occlude both original water and rain.
   a.copyFrom(base);auto front=depth;for(auto &z:front)z=0;drawForestWeather(*_windGate.weather,cut,0,_cameras[cut],a,projection,front,parts);
   for (int y = 0; y < int(kSceneHeight); ++y)for (int x = 0; x < int(kSceneWidth); ++x)if(READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(base.getBasePtr(x,y)))return fail("Forest weather draws through a foreground surface");
   a.free();b.free();
  }
  base.free();
 }

 const auto before=_progress;const auto rng=_campaignRandom;
 // Match the visible blue/red arrows to source cRoom311 slots1/0, rather
 // than only inspecting controller angles (which hid the swapped mapping).
 if(_windGate.models[0].resource!="model\\ido\\ido040\\ido040" || _windGate.models[1].resource!="model\\ido\\ido039\\ido039" ||
    windGateOrigin(0)!=Math::Vector3d(148.40000915527344f,386.1000061035156f,-631.5f) ||
    windGateOrigin(1)!=Math::Vector3d(41,743.7000122070312f,104.30000305175781f))return fail("Blue/red switches address the wrong visible vane");
 const float blueYaw=_windGate.yaw[0];updateWindGate(34);
 const float blueStep=_windGate.yaw[0]-blueYaw;
 if(!(blueStep>0 && blueStep<=7.f*float(M_PI)/180))return fail("Native vane pacing exceeds the slower interaction rate");
 const float partialYaw=_windGate.yaw[0];updateWindGate(8);
 if(!(_windGate.yaw[0]>partialYaw))return fail("Free vane still waits for a whole30Hz unit before moving");
 const auto finish=[&](bool accept){for(uint i=0;i<20 && !_dialogPages.empty();++i){const bool last=_dialogPage+1>=_dialogPages.size();closeDialog(accept);if(last)break;}};
 const auto stance=[&](uint index){
  const auto &area=_events[index];float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;for(const auto &v:area.polygon){left=MIN(left,v.getX());right=MAX(right,v.getX());top=MIN(top,v.getY());bottom=MAX(bottom,v.getY());}
  for(float x=left-70;x<=right+70;x+=10)for(float z=top-70;z<=bottom+70;z+=10){const Math::Vector3d p(x,0,z);float y;if(!floorHeight(_collisionMesh,p.x(),p.z(),area.floor*50,80,80,y))continue;for(uint h=0;h<16;++h){_playerPosition=Math::Vector3d(p.x(),y,p.z());_playerYaw=h*float(M_PI)/8;if(canReachEvent(area,_playerPosition,_playerYaw))return true;}}return false;
 };
 const auto capture=[&](uint cut,const char *name){
  const uint32 coldStart=_system->getMillis();if(!loadBackground(cut))return false;const uint32 coldMs=_system->getMillis()-coldStart;
  const uint32 warmStart=_system->getMillis();if(!loadBackground(cut))return false;const uint32 warmMs=_system->getMillis()-warmStart;
  uint32 drawTotal=0,drawMax=0;for(uint i=0;i<12;++i){const uint32 start=_system->getMillis();draw();const uint32 elapsed=_system->getMillis()-start;drawTotal+=elapsed;drawMax=MAX(drawMax,elapsed);}
  debug("HD wind gate profile cut%u: camera cold%u/warm%u ms; 12 native draws average%.2f/max%u ms",cut,coldMs,warmMs,drawTotal/12.,drawMax);
  Graphics::Surface frame;frame.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=cut;RoomProjection projection(_cameras[cut], kSceneWidth, kSceneHeight);
  const uint32 geometryStart=_system->getMillis();if(!renderRoomGeometry(_roomGeometry,cut,true,frame,projection,depth,_status,&flash)){frame.free();return false;}const uint32 geometryMs=_system->getMillis()-geometryStart;
  Graphics::Surface base;base.copyFrom(frame);const auto baseDepth=depth;const uint32 propsStart=_system->getMillis();drawWindGate(frame,projection,depth,flash);const uint32 propsMs=_system->getMillis()-propsStart;
  debug("HD wind gate profile cut%u: 800x600 CPU geometry%u/props%u ms (no presentation)",cut,geometryMs,propsMs);
  // The live props combine worker-rendered vanes and cached stationary dogs.
  // Compare with the single-thread reference, including a moved statue and
  // lightning (which must bypass the opaque cache).
  const float originalYaw=_windGate.yaw[2];const uint originalAction=_windGate.action,originalPhase=_windGate.phase;
  for(uint variant=0;variant<3;++variant){
   if(variant==1)_windGate.yaw[2]+=.37f;
   if(variant==2){_windGate.action=1;_windGate.phase=1;flash.strength=.6f;flash.color=Math::Vector3d(.4f,.5f,.6f);flash.direction=Math::Vector3d(0,1,0);}
   Graphics::Surface direct,optimized;direct.copyFrom(base);optimized.copyFrom(base);auto directDepth=baseDepth,optimizedDepth=baseDepth;
   for(uint slot=0;slot<4;++slot){const auto&m=_windGate.models[slot];RoomDiffuseLighting light;if(!prepareWindGateLighting(_roomGeometry,cut,slot,light,_status))return false;drawPlayer(direct,m.mesh,projection,windGateOrigin(slot),_windGate.yaw[slot],directDepth,&m.materials,&m.textures,&_windGate.pose[slot],&flash,&_windGate.normals[slot],nullptr,0,&light);}
   drawWindGate(optimized,projection,optimizedDepth,flash);
   for(int y=0;y<direct.h;++y)for(int x=0;x<direct.w;++x){const uint i=y*direct.w+x;if(READ_UINT32(direct.getBasePtr(x,y))!=READ_UINT32(optimized.getBasePtr(x,y)) || directDepth[i]!=optimizedDepth[i])return fail("Vane/statue workers or raster cache changed colour/depth");}
   direct.free();optimized.free();
  }
  _windGate.yaw[2]=originalYaw;_windGate.action=originalAction;_windGate.phase=originalPhase;
  uint pixels=0;for(int y=0;y<frame.h;++y)for(int x=0;x<frame.w;++x)pixels+=READ_UINT32(base.getBasePtr(x,y))!=READ_UINT32(frame.getBasePtr(x,y));base.free();
  debug("HD wind gate view%u: %u prop pixels",cut,pixels);
  bool ok=pixels>100;if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=ok && out && Image::writePNG(*out,frame);}frame.free();return ok;
 };
 if(!capture(7,"wind-gate-reported.png") || !capture(9,"wind-gate-red.png") || !capture(10,"wind-gate-blue.png") || !capture(11,"wind-gate-blue-dog.png") || !capture(12,"wind-gate-red-dog.png"))return fail("Reported missing statues or either vane is still invisible");
 const uint timingReturnCut=_cameraIndex;const bool showPlayer=_showPlayer;const auto timingReturnPosition=_playerPosition;
 for(uint cut=0;cut<_cameras.size();++cut){
  if(!loadBackground(cut))return false;
  bool supported=false;
  if(cut<9)for(const auto &face:collision.triangles){const auto p=(collision.vertices[face.vertex[0]]+collision.vertices[face.vertex[1]]+collision.vertices[face.vertex[2]])/3;float y;if(!floorHeight(collision,p.x(),p.z(),p.y(),40,40,y))continue;const Math::Vector3d stance(p.x(),y,p.z());if(selectCamera(_cameraRegions,stance,-1)==int(cut)){_playerPosition=stance;supported=true;break;}}
  _showPlayer=supported;uint32 total=0,maximum=0;
  for(uint repeat=0;repeat<6;++repeat){const uint32 start=_system->getMillis();draw();const uint32 ms=_system->getMillis()-start;total+=ms;maximum=MAX(maximum,ms);}
  debug("HD wind gate gameplay profile cut%u: 6 complete frames average%.2f/max%u ms; scenery800x600, characters1600x1200; native camera/floor actor%u",cut,total/6.,maximum,supported);
  Graphics::Surface architecture;architecture.copyFrom(_background);auto sceneryDepth=_roomDepth;RoomProjection view(_cameras[cut], kSceneWidth, kSceneHeight);view.setLinearSampling(true);
  if(!renderRoomGeometry(_roomGeometry,cut,true,architecture,view,sceneryDepth,_status,nullptr,6))return false;
  for(uint vane=0;vane<2;++vane){const auto &model=_windGate.models[vane];uint counts[2]={};
   for(uint pass=0;pass<2;++pass){Graphics::Surface mask;mask.create(kSceneWidth, kSceneHeight,format);mask.fillRect(mask.getRect(),0x12345678);auto z=sceneryDepth;if(!pass)for(auto &value:z)value=1;
    drawPlayer(mask,model.mesh,view,windGateOrigin(vane),_windGate.yaw[vane],z,&model.materials,&model.textures,&_windGate.pose[vane]);
    for (int y = 0; y < int(kSceneHeight); ++y)for (int x = 0; x < int(kSceneWidth); ++x)counts[pass]+=READ_UINT32(mask.getBasePtr(x,y))!=0x12345678;mask.free();
   }
   debug("HD wind vane visibility cut%u vane%u: projected%u visible%u pixels",cut,vane,counts[0],counts[1]);
   if((cut==9 && vane==1) || (cut==10 && vane==0)){if(counts[1]<1000)return fail("Switch controls a different vane from its coloured closeup");}
   if((cut==3 && vane==1) || (cut==5 && vane==0)){if(counts[1]<50)return fail("Distant coloured vane is no longer visible");}
  }
  architecture.free();
  if((cut==3 || cut==5) && ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("wind-gate-distant-%u.png",cut))).createWriteStream());if(!out || !Image::writePNG(*out,_scene))return false;}
 }
 _playerPosition=timingReturnPosition;_showPlayer=showPlayer;if(!loadBackground(timingReturnCut))return false;
 // Reach the original sign AEV through ordinary interaction. Inspect from
 // different incoming views, paginate/cancel, and keep movement/progress owned
 // by the dialog until its last page. The sign is not a vane confirmation.
 for(uint incoming:{0U,6U}){
  if(!stance(0) || !loadBackground(incoming))return fail("Forest sign examination is unreachable");
  updatePlayer(0); // Visit this supported floor, as an actual approach does.
  const auto feet=_playerPosition;const float heading=_playerYaw;
  Common::Array<byte> saved,after;Common::String error;if(!encodeProgress(_progress,saved,error))return false;
  interact();
  if(_cameraIndex!=8 || _windGate.dialog!=3 || _windGate.returnCut!=incoming || _dialogPages.empty() || dialogChoice())return fail("Forest sign did not open its original closeup and message");
  _keys[0]=true;updatePlayer(100);_keys[0]=false;
  Common::Event saveKey;saveKey.type=Common::EVENT_KEYDOWN;saveKey.kbd.keycode=Common::KEYCODE_F5;uint32 last=_system->getMillis();handleInputEvent(saveKey,last);
  if((_playerPosition-feet).length()>.001f || _playerYaw!=heading || _saveMenuMode!=kSaveMenuNone || _pendingTypewriter)return fail("Sign examination released player or save ownership");
  interactWindGate();if(_windGate.returnCut!=incoming)return fail("Repeated sign input overwrote its return camera");
  if(incoming==0 && ConfMan.hasKey("hd_transition_capture")){
   for(uint tick=0;tick<600 && dialogRevealing();++tick)updateDialogPresentation(100);
   const bool info=_showInfo;_showInfo=false;draw();_showInfo=info;
   Graphics::Surface frame;const auto *screen=_system->lockScreen();if(!screen)return false;frame.copyFrom(*screen);_system->unlockScreen();
   Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("forest-sign-examination.png")).createWriteStream());
   const bool ok=out && Image::writePNG(*out,frame);frame.free();if(!ok)return false;
  }
  finish(incoming==0);
  if(_windGate.dialog || !_dialogPages.empty() || _cameraIndex!=incoming || (_playerPosition-feet).length()>.001f ||
     !encodeProgress(_progress,after,error) || saved!=after || memcmp(&_campaignRandom,&rng,sizeof(rng)))return fail("Closing the sign lost its camera or changed campaign state");
  debug("HD forest sign: PASS original AEV0/event102 camera8/message1, incoming%u, message ownership, camera/feet/progress/RNG conservation",incoming);
 }
 // The source gate stays shut before both wind directions are satisfied.
 if(!stance(3))return fail("Gate interaction is unreachable");
 useDoor();if(_stage!=3 || _room!=0x11 || _dialogPages.empty())return fail("Unsolved gate permitted travel");finish(false);
 if(!stance(2))return fail("Blue switch unreachable");interact();if(_windGate.dialog!=1 || _cameraIndex!=10)return fail("Blue switch was not reached through ordinary interaction");finish(false);
 if(_windGate.action || _progress.campaign.get(1,76))return fail("Declining the switch changed the puzzle");
 if(!stance(2))return false;interact();_playerPosition=Math::Vector3d(2000,0,2000);finish(true);if(windGateBusy() || _progress.campaign.get(1,76))return fail("Stale switch confirmation changed the puzzle");
 // Exercise the timing game rather than setting completion flags. Source stops
 // at the next cardinal direction. Begin with an incorrect blue facing.
 const auto stop=[&](uint vane,float angle){
  if(!stance(vane ? 1:2))return false;
  bool timed=false;for(uint i=0;i<1000;++i){if(_windGate.yaw[vane]>=angle && _windGate.yaw[vane]<angle+float(M_PI)/4){timed=true;break;}updateWindGate(33);}if(!timed)return false;interact();if(_windGate.dialog!=vane+1)return false;finish(true);
  if(!windGateBusy())return false;const auto start=_playerPosition;_keys[0]=true;updatePlayer(100);_keys[0]=false;
  if((_playerPosition-start).length()>.001f || saveProgress("openre-windgate-midaction"))return false;
  const float clock=_windGate.frame;_focusPaused=true;updateWindGate(100);_focusPaused=false;if(_windGate.frame!=clock)return false;
  for(uint i=0;i<500 && windGateBusy();++i)updateWindGate(100);
  if(windGateBusy() || !_windGate.stopped[vane])return false;
  if(_windGate.dialog)finish(false);
  const float stoppedYaw=_windGate.yaw[vane];const auto direction=_windGate.direction[vane];
  for(uint tick=0;tick<150;++tick)updateWindGate(34);
  return _windGate.stopped[vane] && _windGate.yaw[vane]==stoppedYaw && _windGate.direction[vane]==direction;
 };
 if(!stop(0,float(M_PI)/4) || _progress.campaign.get(1,76) || _windGate.direction[0]!=90)return fail("Incorrect blue direction unlocked the gate");finish(false);
 if(!stance(2))return false;interact();finish(true);if(_windGate.stopped[0] || _windGate.dialog!=1)return fail("A stopped vane could not restart");finish(false);
 if(!stop(0,float(M_PI)*1.75f) || _windGate.direction[0] || _progress.campaign.get(1,76))return fail("Blue north alone unlocked the gate");finish(false);
 if(!stop(1,float(M_PI)/4) || !_progress.campaign.get(1,76) || !_progress.campaign.get(4,68))return fail("Blue north and red west did not release the gate");
 const char *prefix="openre-windgate-verify";if(!saveProgress(prefix) || !loadProgress(prefix) || !_windGate.loaded || !_windGate.stopped[0] || !_windGate.stopped[1] || fabsf(_windGate.yaw[2]-float(M_PI))>.001f || fabsf(_windGate.yaw[3])>.001f)return fail("Source statue directions or gate state did not survive saved reload");
 if(_progress.health!=before.health || memcmp(_progress.inventory.slots,before.inventory.slots,sizeof(before.inventory.slots)) || memcmp(&_campaignRandom,&rng,sizeof(rng)))return fail("Puzzle changed health, inventory or campaign combat RNG");
 if(!stance(3))return false;
 interact();if(_stage!=3 || _room!=0x12)return fail("Solved gate did not permit normal travel to r312");
 bool returned=false;
 for(uint i=0;i<_doors.size() && !returned;++i){const auto &door=_doors[i];if(door.stage!=3 || door.room!=0x11)continue;
  float left=1e6f,right=-1e6f,top=1e6f,bottom=-1e6f;for(const auto &v:door.polygon){left=MIN(left,v.getX());right=MAX(right,v.getX());top=MIN(top,v.getY());bottom=MAX(bottom,v.getY());}
  for(float x=left-120;x<=right+120 && !returned;x+=10)for(float z=top-120;z<=bottom+120 && !returned;z+=10){float y;if(!floorHeight(_collisionMesh,x,z,door.floor*50,80,80,y))continue;
   for(uint h=0;h<32 && !returned;++h){_playerPosition=Math::Vector3d(x,y,z);_playerYaw=h*float(M_PI)/16;if(facingDoor(_doors,_playerPosition,_playerYaw)==int(i)){useDoor();returned=_stage==3 && _room==0x11;break;}}
  }
 }
 if(!returned || !_progress.campaign.get(1,76) || !_windGate.loaded || !_windGate.stopped[1])return fail("Completed gate could not be re-entered from r312");
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 debug("HD wind gate: PASS four original props visible, switches/cancel/restart/wrong and correct directions, input/pause/save ownership, source1/76 and4/68 persistence, ordinary r312 gate travel, bag/HP/combat RNG conserved");return true;
}
} }
