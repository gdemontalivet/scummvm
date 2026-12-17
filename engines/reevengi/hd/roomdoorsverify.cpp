/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/backdrop.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/memstream.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyEastDoor() {
 const auto fail=[&](const char *text){debug("HD east door detail: %s",_status.c_str());_status=text;return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_progress.startChris();
 const Math::Vector3d stair(-140.072617f,.001486f,-405.881683f);
 uint32 inputClock=_system->getMillis();
 const auto key=[&](bool yes,bool repeat){Common::Event input;input.type=Common::EVENT_KEYDOWN;input.kbd.keycode=yes ? Common::KEYCODE_RETURN : Common::KEYCODE_ESCAPE;input.kbdRepeat=repeat;handleInputEvent(input,inputClock);input.type=Common::EVENT_KEYUP;handleInputEvent(input,inputClock);};
 const auto finish=[&](bool yes){uint guard=0;while(!_dialogPages.empty() && guard++<12){_dialogRevealAll=true;key(yes,false);}return _dialogPages.empty();};
 const auto approach=[&](uint index){
  if(index>=_doors.size())return false;Math::Vector3d center;for(const auto &p:_doors[index].polygon)center+=Math::Vector3d(p.getX(),0,p.getY());center/=_doors[index].polygon.size();
  for(int x=-160;x<=160;x+=10)for(int z=-160;z<=160;z+=10){float ground;const Math::Vector3d p=center+Math::Vector3d(x,0,z);
   if(!floorHeight(_collisionMesh,p.x(),p.z(),0,40,40,ground))continue;
   for(uint heading=0;heading<32;++heading){_playerPosition=Math::Vector3d(p.x(),ground,p.z());_playerYaw=heading*float(M_PI/16);if(facingDoor(_doors,_playerPosition,_playerYaw)==int(index))return true;}
  }return false;
 };
 const auto capture=[&](const char *name){
  if(!ConfMan.hasKey("hd_transition_capture"))return true;Graphics::Surface frame;frame.copyFrom(_background);_dialogRevealAll=true;drawDialog(frame);
  Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());const bool ok=out && Image::writePNG(*out,frame);frame.free();return ok;
 };
 const char *prefix="openre-east-door-verify";
 const auto cleanup=[&](){for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);};cleanup();
 if(!loadRoom(2,7,&stair,3,0) || _doors.size()!=7 || _doors[6].stage!=1 || _doors[6].room!=10 || !approach(6))return fail("Original eastern stairwell exit is unreachable");
 const auto start=_progress.campaign;
 interact();if(_pendingFragileDoor!=6 || !dialogChoice() || _stage!=2 || _room!=7 || memcmp(start.words,_progress.campaign.words,sizeof(start.words)))return fail("Warning did not precede travel without consuming wear");
 if(!capture("east-door-warning.png"))return false;
 _dialogRevealAll=true;key(true,true);if(_dialogPage || _room!=7 || _progress.campaign.get(1,355))return fail("Repeated Enter advanced the warning");
 useDoor();if(_pendingFragileDoor!=6 || _room!=7 || _progress.campaign.get(1,355))return fail("Repeated input bypassed the warning");
 if(!finish(false) || _pendingFragileDoor>=0 || _progress.campaign.get(1,355))return fail("No consumed a fragile use");
 // A stale confirmation must not open another doorway or consume wear.
 interact();_playerYaw+=float(M_PI);if(!finish(true) || _room!=7 || _progress.campaign.get(1,355))return fail("Stale-facing confirmation opened a door");
 if(!approach(6))return false;interact();
 const Common::Path gamePath=ConfMan.getPath("path");ConfMan.setPath("path",gamePath.join("openre-missing-door-fixture"));
 const bool finished=finish(true);ConfMan.setPath("path",gamePath);
 if(!finished || _stage!=2 || _room!=7 || _progress.campaign.get(1,355))return fail("Missing destination consumed wear or left the source room");
 if(!loadRoom(2,7,&stair,3,0))return false;
 for(uint pass=0;pass<2;++pass){
  if(!approach(6))return fail("Stairwell exit could not be approached");interact();
  if(pass==0){_dialogRevealAll=true;key(true,false);if(_dialogPage!=1 || !capture("east-door-choice.png"))return fail("Original Yes/No choice did not follow the warning page");}
  if(_pendingFragileDoor!=6 || !finish(true) || _stage!=1 || _room!=10 || !_progress.campaign.get(1,355) || _progress.campaign.get(1,356)!=(pass==1) || !_progress.campaign.get(4,14))return fail("Accepted departure did not consume exactly one original wear flag");
  const MapRoom *visited=_mapData.get(1,10);if(!visited || !_mapData.explored(_progress.campaign,*visited))return fail("Wear commit erased the destination map visit");
  if(!saveProgress(prefix) || !loadProgress(prefix))return false;
  if(!approach(2))return fail("Hallway return door is unreachable");interact();
  if(_stage!=2 || _room!=7 || !_dialogPages.empty() || _pendingFragileDoor>=0)return fail("Hallway entry was incorrectly blocked or warned");
 }
 if(!approach(6))return false;interact();
 if(_pendingFragileDoor>=0 || dialogChoice() || _dialogPages.empty() || _progress.campaign.get(4,14) || !_progress.campaign.get(4,240) || !capture("east-door-broken.png") || !finish(true) || _room!=7)return fail("Third stairwell departure was not refused with original broken-knob text");
 if(!saveProgress(prefix) || !loadProgress(prefix) || eastDoorAction(2,7,1,10,_progress)!=kEastDoorBroken)return fail("Saved broken door reopened");
 if(!approach(2))return fail("The broken shortcut blocked the separate save-room doorway");interact();
 if(_stage!=1 || _room!=24 || !_itemBoxScene.loaded || !approach(1))return fail("Eastern storage/typewriter room lost its independent access");interact();
 if(_stage!=2 || _room!=7 || eastDoorAction(2,7,1,10,_progress)!=kEastDoorBroken)return fail("Save-room return reset the broken shortcut");
 // An explicit later-story fixture: no Helmet Key acquisition is invented.
 _progress.campaign.set(3,69);
 if(!approach(6))return false;interact();
 if(!_pendingEastDoorRepair || _dialogPages.empty() || !capture("east-door-repaired.png") || !finish(false) || _progress.campaign.get(1,357))return fail("Cancelled repair acknowledgement changed state");
 interact();if(!_pendingEastDoorRepair || !finish(true) || !_progress.campaign.get(1,357) || !_progress.campaign.get(4,14) || _progress.campaign.get(4,240) || _room!=7)return fail("Original repair acknowledgement did not restore the shortcut");
 if(!saveProgress(prefix) || !loadProgress(prefix))return false;
 for(uint pass=0;pass<3;++pass){if(!approach(6))return false;interact();if(_stage!=1 || _room!=10 || !_dialogPages.empty())return fail("Repaired exit still prompted or refused travel");if(!approach(2))return false;interact();if(_stage!=2 || _room!=7 || !_dialogPages.empty())return fail("Repaired return failed");}
 cleanup();_progress.startChris();if(eastDoorAction(2,7,1,10,_progress)!=kEastDoorWarning)return fail("New Game retained door wear");
 debug("HD east door: PASS original warning/No/stale/repeated/missing-resource handling, two accepted exits, unlimited reverse entry, broken refusal, native disk restore, explicit Helmet-story repair acknowledgement and repeated repaired crossings");return true;
}
bool ProbeEngine::verifyRoomDoors(){
 const auto fail=[&](const char *message){warning("HD room doors detail: %s",_status.c_str());_status=message;warning("HD room doors: %s",message);return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_progress.startChris();_paused=false;_automaticCamera=true;
 const Math::Vector3d arrival(204.4764099f,.000006f,580.3431396f);
 if(!loadRoom(2,4,&arrival,2,-9.6342182f) || !_roomGeometry.bakedObjects || _roomGeometry.objects.size()!=2)return fail("Original r204 door profiles are absent");
 const auto png=[&](const char *name,const Graphics::Surface &image){if(!ConfMan.hasKey("hd_transition_capture"))return true;Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());return out && Image::writePNG(*out,image);};
 Graphics::Surface rawTarget;Common::Array<float> rawTargetDepth;uint changedTotal=0,nearerTotal=0,views=0;
 for(uint cut=0;cut<_cameras.size();++cut){bool used=false;for(const auto &region:_cameraRegions)used|=region.enabled && region.cut==cut;if(!used)continue;
  Graphics::Surface raw;Common::Array<float> rawDepth;CutScreenParams params;Common::Array<byte> alternate;
  if(!loadSceneBackdrop(ConfMan.getPath("path"),2,4,cut,raw,rawDepth,params,_status,&alternate) || !loadBackground(cut))return false;
  uint changed=0,nearer=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x){const uint i=y * kSceneWidth + x;changed+=READ_UINT32(raw.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));nearer+=_roomDepth[i]<rawDepth[i];}
  const auto depth=_roomDepth;Common::Array<byte> pixels;pixels.resize(kScenePixels * 4);memcpy(pixels.data(),_background.getPixels(),pixels.size());if(!loadBackground(cut) || depth!=_roomDepth || memcmp(pixels.data(),_background.getPixels(),pixels.size()))return fail("Cached door color/depth changed");
  debug("HD room doors: r204 cut%u restored%u pixels, %u nearer depth samples",cut,changed,nearer);
  if(cut==2){if(changed<500 || nearer<500)return fail("Reported doorway remains unfilled");rawTarget.copyFrom(raw);rawTargetDepth=rawDepth;if(!png("room-door-r204-02-before.png",raw) || !png("room-door-r204-02-after.png",_background))return false;}
  if(!png(Common::String::format("room-door-r204-%02u.png",cut).c_str(),_background))return false;
  changedTotal+=changed;nearerTotal+=nearer;++views;raw.free();
 }
 if(!rawTarget.getPixels() || !loadBackground(2))return fail("Reported camera is not a walking view");
 // A small diagnostic actor behind the leaf must disappear, while the same
 // actor in front must remain visible. Compare with the original empty hole.
 const auto &door=_roomGeometry.objects[1].views[2].model->mesh;Math::Vector3d minimum=door.vertices[0],maximum=minimum;
 for(const auto &p:door.vertices)for(uint c=0;c<3;++c){minimum.getData()[c]=MIN(minimum.getData()[c],p.getData()[c]);maximum.getData()[c]=MAX(maximum.getData()[c],p.getData()[c]);}
 const Math::Vector3d center=(minimum+maximum)*.5f;Math::Vector3d direction=center-Math::Vector3d(_cameras[2].position[0],_cameras[2].position[1],_cameras[2].position[2]);direction.normalize();Math::Vector3d right=Math::Vector3d::crossProduct(direction,Math::Vector3d(0,1,0));right.normalize();
 const auto actorPixels=[&](const Graphics::Surface &base,const Common::Array<float> &depth,float offset){SceneMesh actor;const auto p=center+direction*offset;const Math::Vector3d up(0,12,0);right*=12;
  actor.vertices.push_back(p-right-up);actor.vertices.push_back(p+right-up);actor.vertices.push_back(p+right+up);actor.vertices.push_back(p-right+up);right/=12;
  for(uint half=0;half<2;++half){SceneTriangle face;face.vertex[0]=0;face.vertex[1]=half ? 2 : 1;face.vertex[2]=half ? 3 : 2;face.color[0]=255;face.color[1]=0;face.color[2]=255;actor.triangles.push_back(face);}
  Graphics::Surface result;result.copyFrom(base);auto z=depth;drawPlayer(result,actor,RoomProjection(_cameras[2], kSceneWidth, kSceneHeight),Math::Vector3d(),0,z);uint pixels=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)pixels+=READ_UINT32(result.getBasePtr(x,y))!=READ_UINT32(base.getBasePtr(x,y));result.free();return pixels;
 };
 const uint hole=actorPixels(rawTarget,rawTargetDepth,35),behind=actorPixels(_background,_roomDepth,35),front=actorPixels(_background,_roomDepth,-35);
 debug("HD room doors: test actor raw-hole%u, behind%u, front%u; door center %.2f %.2f %.2f",hole,behind,front,center.x(),center.y(),center.z());
 rawTarget.free();if(hole<10 || behind || front<10)return fail("Restored door has incorrect actor occlusion");
 // No repeated static-door rasterization in idle gameplay; composition is
 // retained by the backdrop cache. Save/load must restore the same leaf.
 _roomMode=true;_animate=false;const float frame=_roomGeometry.frame;updatePlayer(100);if(_roomGeometry.frame!=frame)return fail("Static leaves acquired a live animation clock");_animate=true;
 const char *prefix="openre-hd-room-doors-verify";auto *saves=_system->getSavefileManager();const auto cleanup=[&](){for(const char *name:{"openre-hd-room-doors-verify-a.sav","openre-hd-room-doors-verify-b.sav"}){saves->clearError();saves->removeSavefile(name);}};cleanup();if(!saveProgress(prefix) || !loadProgress(prefix))return false;cleanup();if(!_roomGeometry.bakedObjects || _roomGeometry.objects.size()!=2)return fail("Door models did not survive room reload");
 // Missing resources cannot replace a previously prepared scene.
 RoomGeometryScene preserved=_roomGeometry;Common::MemoryReadStream empty(nullptr,0);ArcIndex missing;
 if(appendRoomDoorGeometry(empty,missing,2,4,12,&_progress,preserved,_status) || preserved.objects.size()!=2 || !preserved.bakedObjects)return fail("Missing door resources replaced working geometry");
 // The upper leaf in the first-zombie corridor has an original state gate.
 Common::File file;ArcIndex archive;SceneMesh collision;
 if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/room/st01/r103.arc"))) || !archive.load(file,_status))return false;
 for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="room\\sbc\\st01\\r103\\r103"){Common::Array<byte> bytes;if(!archive.readEntry(file,i,bytes,_status) || !decodeCollisionMesh(bytes,collision,_status))return false;break;}
 Math::Vector3d spawn;bool supported=false;for(const auto &t:collision.triangles){auto p=(collision.vertices[t.vertex[0]]+collision.vertices[t.vertex[1]]+collision.vertices[t.vertex[2]])/3;float ground;if(floorHeight(collision,p.x(),p.z(),p.y(),40,40,ground)){spawn=Math::Vector3d(p.x(),ground,p.z());supported=true;break;}}
 if(!supported || !loadRoom(1,3,&spawn) || !_roomGeometry.bakedObjects || _roomGeometry.objects.size()!=1)return fail("First-corridor original door is absent");
 const auto &corridorDoor=_roomGeometry.objects[0].doorSource->mesh;
 if(!corridorDoor.streams || corridorDoor.streams->batches.size()!=4 || corridorDoor.vertices.size()!=1116 || corridorDoor.triangles.size()!=348)return fail("Corridor door mixed shadow bridge coverage into its original Common pass");
 uint changedCut=~0U,corridorViews=0;bool corridorUsed[256]={};for(const auto &region:_cameraRegions)if(region.enabled)corridorUsed[region.cut]=true;
 for(uint cut=0;cut<_cameras.size();++cut)if(corridorUsed[cut]){Graphics::Surface raw;Common::Array<float> z;CutScreenParams params;Common::Array<byte> alternate;if(!loadSceneBackdrop(ConfMan.getPath("path"),1,3,cut,raw,z,params,_status,&alternate) || !loadBackground(cut))return false;uint changed=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)changed+=READ_UINT32(raw.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));raw.free();++corridorViews;if(changed>100){if(changedCut==~0U)changedCut=cut;if(!png(Common::String::format("room-door-r103-%02u.png",cut).c_str(),_background))return false;}}
 if(changedCut==~0U)return fail("First-corridor leaf is not visible in any walking camera");
 // Exercise the actual interaction path in the overlapping ADR area. The
 // original entry controller disables the other section's ADR before hit
 // selection; changing a self-room destination would conceal this defect.
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();recordCorridorDoorEntry(1,1,_progress);
  const Math::Vector3d inner(-170.956665f,400.240417f,59.285900f);
  if(!loadRoom(1,3,&inner,3,0) || _doors[1].enabled || !_doors[2].enabled || facingDoor(_doors,_playerPosition,0)!=2)return fail("Corridor inner-side entry selected its overlapping reverse ADR");
  useDoor();if(!_progress.campaign.get(4,12) || _dialogPages.empty() || _playerPosition.z()!=inner.z())return fail("Corridor one-sided unlock failed or travelled before acknowledgement");
  uint32 corridorClock=_system->getMillis();uint pages=0;while(!_dialogPages.empty() && pages++<12){_dialogRevealAll=true;Common::Event input;input.type=Common::EVENT_KEYDOWN;input.kbd.keycode=Common::KEYCODE_RETURN;handleInputEvent(input,corridorClock);input.type=Common::EVENT_KEYUP;handleInputEvent(input,corridorClock);}
  if(!_dialogPages.empty())return fail("Corridor unlock acknowledgement did not finish");
  for(uint crossing=0;crossing<4;++crossing){
   _playerYaw=crossing%2 ? float(M_PI):0;const uint expected=crossing%2 ? 1:2;
   if(facingDoor(_doors,_playerPosition,_playerYaw)!=int(expected))return fail("Corridor active side did not alternate after passage");
   const RoomDoor target=_doors[expected];useDoor();
   if(_stage!=1 || _room!=3 || _cameraIndex!=corridorDoorView(target.cut,false) || fabsf(_playerPosition.x()-target.destination.x())>.1f || fabsf(_playerPosition.z()-target.destination.z())>.1f || _progress.campaign.get(1,1)!=(crossing%2==1) || _doors[1].enabled!=(crossing%2==0) || _doors[2].enabled!=(crossing%2==1))return fail("Corridor passage returned to the same section");
   if(!saveProgress(prefix) || !loadProgress(prefix))return false;
   if(_doors[1].enabled!=(crossing%2==0) || _doors[2].enabled!=(crossing%2==1) || !_progress.campaign.get(4,12))return fail("Corridor disk restore lost its active side or unlock");
  }
  debug("HD corridor door: character%u PASS one-sided unlock, four alternating real useDoor crossings, original destination/camera and four private disk restores",character);
 }
 cleanup();
 _progress.campaign.set(1,16);RoomGeometryScene replacement;if(!loadRoomGeometry(_file,_archive,1,3,_cameras.size(),replacement,_status,&_progress) || replacement.bakedObjects)return fail("Later replacement flag retained the closed leaf");_roomGeometry=replacement;
 if(!loadBackground(changedCut))return false;Graphics::Surface raw;Common::Array<float> z;CutScreenParams params;Common::Array<byte> alternate;if(!loadSceneBackdrop(ConfMan.getPath("path"),1,3,changedCut,raw,z,params,_status,&alternate))return false;
 for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)if(READ_UINT32(raw.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y)))return fail("Backdrop cache reused the removed door");raw.free();
 uint otherViews=0;
 for(const auto &profile:{Math::Vector2d(1,1),Math::Vector2d(1,10),Math::Vector2d(2,7),Math::Vector2d(1,9)}){
  _progress.startChris();const uint stage=profile.getX(),room=profile.getY();const Common::String stem=Common::String::format("r%u%02x",stage,room);
  Common::File source;ArcIndex arc;SceneMesh floorMesh;
  if(!source.open(Common::FSNode(ConfMan.getPath("path").join(Common::String::format("nativePC/arc/room/st%02u/%s.arc",stage,stem.c_str())))) || !arc.load(source,_status))return false;
  for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==Common::String::format("room\\sbc\\st%02u\\%s\\%s",stage,stem.c_str(),stem.c_str())){Common::Array<byte> data;if(!arc.readEntry(source,i,data,_status) || !decodeCollisionMesh(data,floorMesh,_status))return false;break;}
  bool valid=false;Math::Vector3d feet;for(const auto &face:floorMesh.triangles){const auto center=(floorMesh.vertices[face.vertex[0]]+floorMesh.vertices[face.vertex[1]]+floorMesh.vertices[face.vertex[2]])/3;float height;if(floorHeight(floorMesh,center.x(),center.z(),center.y(),40,40,height)){feet=Math::Vector3d(center.x(),height,center.z());valid=true;break;}}
  if(!valid || !loadRoom(stage,room,&feet) || !_roomGeometry.bakedObjects || _roomGeometry.objects.size()!=1)return fail("Additional mansion door profile failed to load");
  if((stage==1 && room==1) || (stage==2 && room==7)) {
   bool reached[256]={};uint samples=0;
   for(const auto &region:_cameraRegions){
    if(!region.enabled)continue;Math::Vector3d center;for(const auto &p:region.polygon)center+=Math::Vector3d(p.getX(),0,p.getY());center/=region.polygon.size();
    for(uint band=6;band<=11;++band){float ground;if(!floorHeight(_collisionMesh,center.x(),center.z(),band*50.f,40,40,ground) || ground<300)continue;
     const Math::Vector3d landing(center.x(),ground,center.z());const int selected=selectCamera(_cameraRegions,landing,-1);if(selected<0)continue;
     _playerPosition=landing;if(!loadBackground(stage==1 ? 8:5))return false;updatePlayerControl(0);
     if(_cameraIndex!=uint(selected))return fail("Upper stair camera failed to follow a grounded player");
     reached[selected]=true;++samples;
    }
   }
   const uint west[]={7,8,9,10,12,13},east[]={5,6,7,8,9,10};
   for(uint expectedIndex=0;expectedIndex<6;++expectedIndex){const uint expected=stage==1 ? west[expectedIndex]:east[expectedIndex];
    if(!reached[expected]){warning("HD stair cameras missing: r%u%02x cut%u",stage,room,expected);return fail("An authored upper-floor camera cannot be selected on the real landing");}}
   debug("HD stair cameras: r%u%02x %u real SBC landing samples select all upper-floor views through updatePlayerControl",stage,room,samples);
   if(stage==1){
    float ground;if(!floorHeight(_collisionMesh,-400,70,400,5,5,ground))return fail("Reported upper landing has no floor");
    _playerPosition=Math::Vector3d(-400,ground,70);_automaticCamera=true;_automaticMotion=true;_paused=false;_knifeInput=KnifeInput();_handgun=HandgunState();_knife=KnifeState();_playerDamage=PlayerDamageState();_capture=FrontCaptureState();memset(_keys,0,sizeof(_keys));
    if(!loadBackground(8))return false;uint steps=0,changes=0;bool walkViews[256]={};walkViews[8]=true;
    const auto walk=[&](float x,float z){
     for(uint tick=0;tick<500;++tick){const float dx=x-_playerPosition.x(),dz=z-_playerPosition.z();if(dx*dx+dz*dz<100)return true;
      _playerYaw=atan2f(dx,dz);_keys[0]=true;const auto before=_playerPosition;const uint previous=_cameraIndex;updatePlayerControl(100);++steps;
      if(previous!=_cameraIndex){++changes;walkViews[_cameraIndex]=true;debug("HD stair walking cut: %u -> %u at %.2f %.2f %.2f",previous,_cameraIndex,_playerPosition.x(),_playerPosition.y(),_playerPosition.z());}
      if((_playerPosition-before).length()<.001f && tick>2){warning("HD stair walk blocked toward %.2f %.2f at %.2f %.2f %.2f",x,z,_playerPosition.x(),_playerPosition.y(),_playerPosition.z());return false;}
     }return false;
    };
    for(const auto &point:{Math::Vector2d(150,70),Math::Vector2d(150,-300),Math::Vector2d(150,-600),Math::Vector2d(150,-300),Math::Vector2d(150,70),Math::Vector2d(-400,70)})if(!walk(point.getX(),point.getY()))return fail("Continuous upper-floor camera walking route failed");
    memset(_keys,0,sizeof(_keys));if(changes<6 || !walkViews[7] || !walkViews[8] || !walkViews[9] || !walkViews[10])return fail("Walking did not cross all reported upper corridor camera boundaries");
    if(!png("stair-camera-r101-return.png",_background))return false;
    debug("HD stair walking: PASS %u real-control updates/%u camera changes, both directions, upper floor %.5f",steps,changes,_playerPosition.y());
   }
  }
  uint pixels=0;bool used[256]={};for(const auto &region:_cameraRegions)if(region.enabled)used[region.cut]=true;
  for(uint cut=0;cut<_cameras.size();++cut)if(used[cut]){Graphics::Surface before;Common::Array<float> depth;CutScreenParams params;Common::Array<byte> alternate;
   if(!loadSceneBackdrop(ConfMan.getPath("path"),stage,room,cut,before,depth,params,_status,&alternate) || !loadBackground(cut))return false;
   uint changed=0,nearer=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x){changed+=READ_UINT32(before.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));nearer+=_roomDepth[y * kSceneWidth + x]<depth[y * kSceneWidth + x];}
   if(stage==1 && room==9 && cut==3){
    if(changed<500 || nearer<500)return fail("Reported bathroom doorway remains unfilled");
    if(!png("room-door-r109-03-before.png",before) || !png("room-door-r109-03-after.png",_background))return false;
    const auto cachedDepth=_roomDepth;Common::Array<byte> cachedPixels;cachedPixels.resize(kScenePixels * 4);memcpy(cachedPixels.data(),_background.getPixels(),cachedPixels.size());
    if(!loadBackground(cut) || cachedDepth!=_roomDepth || memcmp(cachedPixels.data(),_background.getPixels(),cachedPixels.size()))return fail("Bathroom door color/depth cache changed");
    debug("HD bathroom door: cut3 restored %u pixels/%u nearer depth samples; cache agrees",changed,nearer);
   }
   before.free();pixels+=changed;++otherViews;
   if(changed>100 && !png(Common::String::format("room-door-%s-%02u.png",stem.c_str(),cut).c_str(),_background))return false;
  }
  debug("HD room doors: %s restored %u walking-view pixels",stem.c_str(),pixels);if(pixels<100)return fail("Additional door never filled a visible opening");
  if(stage==1 && room==9){
   // Both bathroom sides are ADR destinations in the same archive. Keep
   // using their interaction/arrival rules when adding the closed model.
   const Math::Vector3d outside(270,-1.87594f,238);
   if(!loadRoom(1,9,&outside,3,float(M_PI)))return false;
   _playerPosition=outside;_playerYaw=float(M_PI);
   debug("HD bathroom overlapping entry: selected ADR%d",facingDoor(_doors,_playerPosition,_playerYaw));
   if(facingDoor(_doors,_playerPosition,_playerYaw)!=3)return fail("Bathroom entrance ADR is unreachable");
   const auto enter=_doors[3];useDoor();
   if(_stage!=1 || _room!=9 || (_playerPosition-enter.destination).length()>.1f || !_roomGeometry.bakedObjects || _roomGeometry.objects.size()!=1)return fail("Closed bathroom leaf blocks original entrance travel");
   if(!_doors[1].enabled || _doors[3].enabled)return fail("Bathroom arrival did not select its original return ADR");
   memset(_keys,0,sizeof(_keys));_keys[0]=true;
   for(uint tick=0;tick<12;++tick)updateGameplayStep(33);
   _keys[0]=false;
   debug("HD bathroom entrance walking: ADR %.2f/%.2f/%.2f yaw%.3f -> %.2f/%.2f/%.2f cut%u",enter.destination.x(),enter.destination.y(),enter.destination.z(),enter.yaw,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_cameraIndex);
   if(_playerPosition.z()>=195 || (_playerPosition-enter.destination).length()<1)return fail("Bathroom arrival cannot walk into the room after the doorway handoff");
   _playerPosition=Math::Vector3d(270,-1.87594f,175);_playerYaw=0;
   if(facingDoor(_doors,_playerPosition,_playerYaw)!=1)return fail("Bathroom return ADR is unreachable");
   const auto leave=_doors[1];useDoor();
   if(_stage!=1 || _room!=9 || (_playerPosition-leave.destination).length()>.1f || !_roomGeometry.bakedObjects || _roomGeometry.objects.size()!=1)return fail("Bathroom return lost the closed leaf");
   if(_doors[1].enabled || !_doors[3].enabled)return fail("Corridor arrival did not restore its original bathroom entrance ADR");
   cleanup();if(!saveProgress(prefix) || !loadProgress(prefix)){cleanup();return false;}cleanup();
   if(!_roomGeometry.bakedObjects || _roomGeometry.objects.size()!=1 || _progress.campaign.get(3,69))return fail("Bathroom closed state did not survive saved reload");
   debug("HD bathroom door: PASS original same-room entrance/return ADR and saved closed state");
  }
 }
 debug("HD room doors: PASS: %u r204 walking views, %u restored pixels/%u depth samples, cached color/depth replay, front/behind occlusion, saved reload, missing-resource conservation and source-gated r103 leaf/cache replacement and %u additional views in r103/r101/r10a/r207/r109; inter-room transition models and later scripted doors remain separate",views,changedTotal,nearerTotal,otherViews+corridorViews);return true;
}
} }
