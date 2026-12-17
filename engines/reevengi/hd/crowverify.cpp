/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "common/savefile.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyCrows(){
 const ProgressState original=_progress;const CampaignRandom random=_campaignRandom,ambient=_ambientRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
 const auto fail=[&](const char *message){warning("HD crow detail: %s; birds%u",_status.c_str(),_crows.birds.size());_status=message;return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth,screenHeight(_wide),&format);
 const auto png=[&](const char *name,const Graphics::Surface &image){if(!ConfMan.hasKey("hd_transition_capture"))return true;Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());return out && Image::writePNG(*out,image);};
 // The source query boundaries are controlled here; real RTP data, original
 // crow clips and the route->joint/height->movement adapter are exercised.
 uint routeBindings=0,routeResumes=0;
 const auto verifyRoutes=[&](){
  struct Queries: CrowRouteObstructionQueries {
   uint calls=0,segments=0;bool clear=false;
   Queries(uint room,const CrowRouteFilter &filter):CrowRouteObstructionQueries(room,filter) {}
   bool actors(const Math::Vector3d &,const Math::Vector3d &,bool &blocked)override{blocked=!clear && calls++==0;return true;}
   bool segment(const Math::Vector3d &,const Math::Vector3d &,bool &hit,Math::Vector3d &)override{++segments;hit=false;return true;}
  };
  if(_roomRoutes.points.empty() || _crows.birds.empty())return false;
  for(uint a=0;a<_roomRoutes.points.size();++a)for(uint b=0;b<_roomRoutes.points.size();++b){
   const auto position=_roomRoutes.points[a].position,feet=_roomRoutes.points[b].position;CrowRouteState route;CrowRouteFilter filter;Queries queries((_stage<<8)|_room,filter);Math::Vector3d waypoint;
   if(!selectCrowRoute(_roomRoutes,(_stage<<8)|_room,position,feet,filter,queries,route,waypoint) || !route.cached || route.start!=int(a) || route.destination!=int(b))return false;
   if(route.current>=0 && waypoint!=_roomRoutes.points[route.current].position)return false;
   if(route.current>=0){queries.calls=0;
    if(!selectCrowRoute(_roomRoutes,(_stage<<8)|_room,position,feet,filter,queries,route,waypoint) || !queries.segments)return false;++routeResumes;
   }
   queries.clear=true;
   if(!selectCrowRoute(_roomRoutes,(_stage<<8)|_room,position,feet,filter,queries,route,waypoint) || route.cached || waypoint!=feet)return false;
   auto bird=_crows.birds[(a+b)%_crows.birds.size()];bird.routing=CrowRouteState();bird.actor.position=position;bird.lift.phase=4;bird.actor.motion=16;bird.actor.frame=0;queries=Queries((_stage<<8)|_room,filter);
   if(!advanceCrowRoutedPresentation(bird,_crows.model,_roomRoutes,queries,filter,(_stage<<8)|_room,false,feet,feet+Math::Vector3d(0,90,0),200,0,Math::Vector3d(),1) || bird.actor.motion!=4 || bird.part!=1 || !poseEnemy(_crows.model,bird.actor,_status))return false;
   ++routeBindings;
  }
  return true;
 };
 _progress.startChris();const Math::Vector3d arrival(0,0,40);
 if(!loadRoom(1,18,&arrival,0,0) || _crows.loaded || !_crows.birds.empty())return fail("Crows were added before the original Book of Curses gate");
 _progress.campaign.set(3,106);if(!loadRoom(1,18,&arrival,0,0) || !_crows.loaded || _crows.birds.size()!=7 || _crows.model.name!="em01")return fail("Original seven-crow stair-hall profile is absent");
 for(uint i=0;i<7;++i)if(_crows.birds[i].actor.persistentId!=uint(576+_enemySpawns.spawns[i].number) || _crows.birds[i].actor.position.y()!=264.600006103515625f || _crows.birds[i].actor.scale!=.6992999911308289f)return fail("Crow identities/raised perches/scale differ from source initializer");
 for(const auto &bird:_crows.birds)if(bird.idle.choice || bird.flight.speedScale<.92f || bird.flight.speedScale>1.070001f || bird.flight.attackCooldown<90 || bird.flight.attackCooldown>106 || bird.flight.perchCooldown<210 || bird.flight.perchCooldown>299)return fail("Crow source initial choice and independent timers differ");
 for(const auto &bird:_crows.birds){Math::Vector3d low(1e9,1e9,1e9),high(-1e9,-1e9,-1e9);for(const auto &point:bird.actor.pose)for(uint axis=0;axis<3;++axis){low.getData()[axis]=MIN(low.getData()[axis],point.getData()[axis]);high.getData()[axis]=MAX(high.getData()[axis],point.getData()[axis]);}debug("HD crow bounds: id%u pos%.2f %.2f %.2f, local%.2f %.2f %.2f..%.2f %.2f %.2f",bird.actor.persistentId,bird.actor.position.x(),bird.actor.position.y(),bird.actor.position.z(),low.x(),low.y(),low.z(),high.x(),high.y(),high.z());}
 if(!_sound->verifyCrowAudio(_status))return false;
 const CrowScene initial=_crows;const uint voices=_sound->crowSoundsPlayed();
 for(uint i=0;i<80;++i)updateCrows(100);
 for(const auto &bird:_crows.birds)if(bird.flight.attackCooldown || bird.flight.perchCooldown<0 || bird.flight.contactCooldown)return fail("Crow source update timers did not clamp independently");
 if(_sound->crowSoundsPlayed()<=voices)return fail("Original perched animation markers did not produce crow calls");
 const CrowScene animated=_crows;uint visible=0,animatedPixels=0;uint bestCut=0,best=0;
 for(uint view=0;view<_cameras.size();++view){
  if(!loadBackground(view))return false;Graphics::Surface a,b;a.copyFrom(_background);b.copyFrom(_background);Common::Array<float> za=_roomDepth,zb=_roomDepth;
  ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=view;
  _crows=initial;drawCrows(a,RoomProjection(_cameras[view],kSceneWidth,kSceneHeight),za,flash);_crows=animated;drawCrows(b,RoomProjection(_cameras[view],kSceneWidth,kSceneHeight),zb,flash);
  int left=kSceneWidth,top=kSceneHeight,right=0,bottom=0;
  uint count=0,changed=0;for(uint y=0;y<kSceneHeight;++y)for(uint x=0;x<kSceneWidth;++x){if(READ_UINT32(b.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y))){left=MIN(left,int(x));right=MAX(right,int(x));top=MIN(top,int(y));bottom=MAX(bottom,int(y));}count+=READ_UINT32(b.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));changed+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(b.getBasePtr(x,y));}
  debug("HD crows visible: cut%u %u original-depth pixels, %u animated pixels",view,count,changed);debug("HD crow screen bounds: %d %d..%d %d",left,top,right,bottom);visible+=count;animatedPixels+=changed;if(count>best){best=count;bestCut=view;}
  bool ok=png(Common::String::format("stair-hall-crows-%u.png",view).c_str(),b);a.free();b.free();if(!ok)return false;
 }
 if(visible<100 || animatedPixels<20)return fail("Animated crows are not visible through original stair-hall depth");
 if(!loadBackground(bestCut))return false;
 // Find a grounded, source-selected gameplay view that retains the ceiling
 // inside the ordinary widescreen pan, rather than proving full-frame pixels only.
 uint widePixels=0;Math::Vector3d visibleFeet;uint visibleTop=0;
 for(float x=-350;x<=200;x+=20)for(float z=-420;z<=80;z+=20)for(uint band=0;band<=8;++band){
  float ground;if(!floorHeight(_collisionMesh,x,z,band*50,20,20,ground))continue;
  Math::Vector3d point(x,ground,z);moveInRoom(_collisionMesh,point,Math::Vector3d());if(selectCamera(_cameraRegions,point,0)!=int(bestCut))continue;
  ProjectedPoint anchor;if(!RoomProjection(_cameras[bestCut],kSceneWidth,kSceneHeight).project(point+Math::Vector3d(0,90,0),anchor))continue;
  WidescreenPan pan;pan.update(anchor.y,0,true,_cutScreen);if(pan.top()>127)continue;
  Graphics::Surface layer;layer.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=bestCut;drawCrows(layer,RoomProjection(_cameras[bestCut],kSceneWidth,kSceneHeight),depth,flash);
  uint pixels=0;for(uint y=pan.top();y<pan.top()+kWideHeight;++y)for(uint px=0;px<kSceneWidth;++px)pixels+=READ_UINT32(layer.getBasePtr(px,y))!=READ_UINT32(_background.getBasePtr(px,y));layer.free();
  if(pixels>widePixels){widePixels=pixels;visibleFeet=point;visibleTop=pan.top();}
 }
 debug("HD crow widescreen: %u pixels at feet%.2f %.2f %.2f crop%u",widePixels,visibleFeet.x(),visibleFeet.y(),visibleFeet.z(),visibleTop);
 if(widePixels<100)return fail("Crows are absent from every grounded widescreen camera view");
 _playerPosition=visibleFeet;_cameraPan.reset();updateCameraPan(0);draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();png("stair-hall-crows-gameplay.png",image);image.free();
 // Real runtime modal/focus/zero-time ownership, independent of the pure clock.
 const float frame=_crows.birds[0].idle.frame,cooldown=_crows.callCooldown,perchCooldown=_crows.birds[0].flight.perchCooldown;const CampaignRandom before=_campaignRandom;const uint calls=_sound->crowSoundsPlayed();
 for(uint mode=0;mode<6;++mode){_focusPaused=mode==0;_paused=mode==1;_inventoryOpen=mode==2;_gameMenuOpen=mode==3;_examineOpen=mode==4;if(updateCrows(mode==5 ? 0 : 100))return fail("Crow simulation advanced during modal/focus/zero-time pause");_focusPaused=_paused=_inventoryOpen=_gameMenuOpen=_examineOpen=false;}
 if(frame!=_crows.birds[0].idle.frame || cooldown!=_crows.callCooldown || perchCooldown!=_crows.birds[0].flight.perchCooldown || calls!=_sound->crowSoundsPlayed())return fail("Paused crow clocks or sound advanced");for(uint i=0;i<4;++i)if(before.words[i]!=_campaignRandom.words[i])return fail("Paused crows consumed campaign randomness");
 // Native saved defeat flags skip source IDs; live decorative idle clocks
 // restart on room entry, as original actor creation does.
 const char *prefix="hd-crows-verify";for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 _progress.campaign.set(2,576);if(!saveProgress(prefix) || !loadProgress(prefix) || _crows.birds.size()!=6)return fail("Saved crow identity was respawned");for(const auto &bird:_crows.birds)if(bird.actor.persistentId==576)return fail("Defeated original crow identity was recreated");
 if(!loadRoom(1,6) || _crows.loaded || !_crows.birds.empty() || _sound->crowVoiceActive() || updateCrows(100))return fail("Crow models or voices leaked into the next room");
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 // Audit every other original crow-bearing room, including source height
 // overrides and the pre-Helmet Key selectors; never create unused EMS rows.
 for(const auto &profile:{Math::Vector2d(1,0x17),Math::Vector2d(3,2),Math::Vector2d(3,0x12)}){
  const uint flockStage=uint(profile.getX()),flockRoom=uint(profile.getY());const auto name=Common::String::format("r%u%02x",flockStage,flockRoom);Common::File file;ArcIndex arc;SceneMesh collision;
  if(!file.open(Common::FSNode(ConfMan.getPath("path").join(Common::String::format("nativePC/arc/room/st%02u/%s.arc",flockStage,name.c_str())))) || !arc.load(file,_status))return false;
  for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==Common::String::format("room\\sbc\\st%02u\\%s\\%s",flockStage,name.c_str(),name.c_str())){Common::Array<byte> bytes;if(!arc.readEntry(file,i,bytes,_status) || !decodeCollisionMesh(bytes,collision,_status))return false;break;}
  Math::Vector3d flockArrival;bool grounded=false;for(const auto &t:collision.triangles){const auto center=(collision.vertices[t.vertex[0]]+collision.vertices[t.vertex[1]]+collision.vertices[t.vertex[2]])/3;float y;
   if(floorHeight(collision,center.x(),center.z(),center.y(),40,40,y)){flockArrival=Math::Vector3d(center.x(),y,center.z());grounded=true;break;}}
  _progress.startChris();CrowPlacementProfile placement;if(!grounded || !crowPlacementProfile(flockStage,flockRoom,_progress,placement) || !loadRoom(flockStage,flockRoom,&flockArrival) || !_crows.loaded || _crows.birds.size()!=placement.count)return fail("Original crow room profile did not load");
  for(uint i=0;i<placement.count;++i){const auto &spawn=_enemySpawns.spawns[placement.first+i];if(_crows.birds[i].actor.persistentId!=uint(placement.identityBase+spawn.number) || _crows.birds[i].actor.position!=crowPerchPosition(placement,i,spawn))return fail("Original crow room placements or identities differ");}
  if(!verifyRoutes())return fail("Original outdoor crow RTP routing/presentation binding failed");
  uint pixels=0;for(uint view=0;view<_cameras.size();++view){bool used=false;for(const auto &region:_cameraRegions)used |= region.enabled && region.cut==view;if(!used)continue;
   if(!loadBackground(view))return false;Graphics::Surface layer;layer.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=view;drawCrows(layer,RoomProjection(_cameras[view],kSceneWidth,kSceneHeight),depth,flash);
   uint changed=0;for(uint y=0;y<kSceneHeight;++y)for(uint x=0;x<kSceneWidth;++x)changed+=READ_UINT32(layer.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));pixels+=changed;
   const bool ok=png(Common::String::format("crows-%s-%u.png",name.c_str(),view).c_str(),layer);layer.free();if(!ok)return false;
  }
  if(pixels<50)return fail("Original crow flock is absent from its enabled camera views");debug("HD crows all rooms: %s %u original birds, %u visible pixels",name.c_str(),placement.count,pixels);
  if(flockStage==3){_progress.campaign.set(3,69);if(!loadRoom(flockStage,flockRoom,&flockArrival) || _crows.loaded || !_crows.birds.empty())return fail("Helmet Key gate retained the earlier crow flock");}
 }
 // Isolated original takeoff presentation. Encounter dispatch is still
 // separate: this fixture does not pretend to prove gallery combat.
 _progress.startChris();const Math::Vector3d liftArrival(-500,3.92f,-200);
 if(!loadRoom(1,0x17,&liftArrival,1,0) || _crows.birds.size()!=6)return fail("Original gallery takeoff flock did not load");
 bool parts[3]={};for(const auto &triangle:_crows.model.mesh.triangles)if(triangle.part<3)parts[triangle.part]=true;
 if(!parts[0] || !parts[1] || !parts[2])return fail("Original common, flying and perched crow parts are not all loaded");
 const CrowScene perched=_crows;uint lifts=0,flaps=0,ticks=0;bool clips[17]={};
 for(;ticks<300 && lifts<_crows.birds.size();++ticks)for(auto &bird:_crows.birds){
  if(bird.lift.phase==4)continue;bool flap=false,started=false;
  if(!advanceCrowLiftPresentation(bird,_crows.model,1,_campaignRandom,flap,started) || !poseEnemy(_crows.model,bird.actor,_status))return fail("Original crow takeoff motion could not advance");
  clips[bird.actor.motion]=true;flaps+=flap;
  if(bird.lift.phase<2 && bird.part!=2)return fail("Crow changed mesh before its staggered takeoff delay");
  if(bird.lift.phase>=3 && bird.part!=1)return fail("Crow retained the perched mesh during takeoff");
  if(started){++lifts;if(bird.flight.speed!=8 || bird.flight.vertical<.4f || bird.flight.vertical>1.100001f)return fail("Crow takeoff did not seed original flight velocity");}
 }
 if(lifts!=6 || flaps!=6 || !clips[5] || !clips[16])return fail("Crow takeoff clips or one-time flap requests were skipped");
 const CrowScene flying=_crows;uint takeoffPixels=0,bestLift=0,bodyPixels=0,bestBody=0;
 for(uint view=0;view<10;++view){
  if(!loadBackground(view))return false;Graphics::Surface a,b;a.copyFrom(_background);b.copyFrom(_background);auto za=_roomDepth,zb=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=view;
  _crows=perched;drawCrows(a,RoomProjection(_cameras[view],kSceneWidth,kSceneHeight),za,flash);_crows=flying;drawCrows(b,RoomProjection(_cameras[view],kSceneWidth,kSceneHeight),zb,flash);
  Graphics::Surface missingBody;missingBody.copyFrom(_background);auto missingDepth=_roomDepth;
  for(const auto &bird:perched.birds)drawPlayer(missingBody,perched.model.mesh,RoomProjection(_cameras[view],kSceneWidth,kSceneHeight),bird.actor.position,bird.actor.yaw,missingDepth,&perched.model.materials,&perched.model.textures,&bird.actor.pose,&flash,&bird.actor.normalPose,nullptr,~uint64(4));
  uint restoredBody=0;for(uint y=0;y<kSceneHeight;++y)for(uint x=0;x<kSceneWidth;++x)restoredBody+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(missingBody.getBasePtr(x,y));bodyPixels+=restoredBody;
  if(restoredBody>bestBody){bestBody=restoredBody;if(!png("crow-common-body.png",a) || !png("crow-missing-body.png",missingBody))return false;}missingBody.free();
  uint changed=0;for(uint y=0;y<kSceneHeight;++y)for(uint x=0;x<kSceneWidth;++x)changed+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(b.getBasePtr(x,y));takeoffPixels+=changed;
  if(changed>bestLift){bestLift=changed;if(!png("crow-takeoff-flight.png",b) || !png("crow-takeoff-perched.png",a))return false;}a.free();b.free();
 }
 if(takeoffPixels<50 || bodyPixels<50)return fail("Original takeoff or common crow mesh has no visible output");
 debug("HD crow common body: PASS source masks3/5, %u restored pixels; original part0 remains visible with parts1/2",bodyPixels);
 debug("HD crow takeoff fixture: PASS %u staggered birds, original5/16 clips, %u flap requests, %u updates, %u changed pixels; encounter dispatch remains pending",lifts,flaps,ticks,takeoffPixels);
 // Explicit resolved targets and zero collision response isolate57f840's
 // movement/presentation from the unfinished room route/encounter manager.
 _crows=flying;const CrowScene flightStart=_crows;bool recovered=false,accelerated=false;
 for(uint tick=0;tick<120;++tick)for(uint i=0;i<_crows.birds.size();++i){auto &bird=_crows.birds[i];
  const float angle=tick*.03f+i;const auto target=flightStart.birds[i].actor.position+Math::Vector3d(sinf(angle)*100,-40,cosf(angle)*100);
  if(!advanceCrowGalleryPresentation(bird,_crows.model,target,0,Math::Vector3d(),1) || !poseEnemy(_crows.model,bird.actor,_status))return fail("Original gallery-flight coordinator could not advance");
  recovered|=bird.flightControl.recovery>0;accelerated|=bird.playback>1;
  if(bird.actor.motion!=4 || bird.part!=1 || bird.blendFrames!=2)return fail("Crow flight motion/part/blend request differs from source");
 }
 if(!recovered || !accelerated)return fail("Controlled crow flight did not exercise source turn recovery");
 for(uint i=0;i<_crows.birds.size();++i){auto &bird=_crows.birds[i];const auto flightPoint=bird.actor.position;const float flightFrame=bird.actor.frame;
  if((flightPoint-flightStart.birds[i].actor.position).length()<10)return fail("Crow flight remained frozen at its perch");
  if(!advanceCrowGalleryPresentation(bird,_crows.model,Math::Vector3d(),0,Math::Vector3d(),0) || bird.actor.position!=flightPoint || bird.actor.frame!=flightFrame)return fail("No-time crow flight changed pose or position");
 }
 const CrowScene flightEnd=_crows;uint flightPixels=0,bestFlight=0;
 for(uint view=0;view<10;++view){
  if(!loadBackground(view))return false;Graphics::Surface a,b;a.copyFrom(_background);b.copyFrom(_background);auto za=_roomDepth,zb=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=view;
  _crows=flightStart;drawCrows(a,RoomProjection(_cameras[view],kSceneWidth,kSceneHeight),za,flash);_crows=flightEnd;drawCrows(b,RoomProjection(_cameras[view],kSceneWidth,kSceneHeight),zb,flash);
  uint changed=0;for(uint y=0;y<kSceneHeight;++y)for(uint x=0;x<kSceneWidth;++x)changed+=READ_UINT32(a.getBasePtr(x,y))!=READ_UINT32(b.getBasePtr(x,y));flightPixels+=changed;
  if(changed>bestFlight){bestFlight=changed;if(!png("crow-controlled-flight.png",b))return false;}a.free();b.free();
 }
 if(flightPixels<50)return fail("Controlled crow flight has no visible movement");
 debug("HD crow flight fixture: PASS 6 birds/720 movement updates, turn recovery/playback, %u changed pixels; resolved-target and collision inputs are controlled, normal attack dispatch remains pending",flightPixels);
 uint targets=0,floorInputs=0;
 const Math::Vector3d heightProbes[]={Math::Vector3d(-200,300,250),Math::Vector3d(0,300,500),Math::Vector3d(100,300,-600),Math::Vector3d(-100,300,-600),Math::Vector3d(-50,300,-150),Math::Vector3d(700,300,1000),Math::Vector3d(-600,300,100)};
 for(uint heightRoom:{0x12U,0x17U}){
  _progress.startChris();_progress.campaign.set(3,106);const Math::Vector3d heightArrival=heightRoom==0x12 ? Math::Vector3d(0,0,40):Math::Vector3d(-500,3.92f,-200);
  if(!loadRoom(1,heightRoom,&heightArrival,0,0) || !updatePose() || _roomRoutes.points.size()!=(heightRoom==0x12 ? 14U:25U))return fail("Original crow room route points or player pose are absent");
  if(!verifyRoutes())return fail("Original mansion crow RTP routing/presentation binding failed");
  Math::Vector3d crowJointLocal;bool crowJointFound=false;
  for(uint b=0;b<_bones.size() && b<_playerBonePose.size();++b)if(_bones[b].animationId==4){_playerBonePose[b].transform(&crowJointLocal,true);crowJointFound=true;break;}
  if(!crowJointFound)return fail("Original player joint4 for crow targeting is absent");
  const float sy=sinf(_playerYaw),cy=cosf(_playerYaw);const auto crowJointWorld=_playerPosition+Math::Vector3d(crowJointLocal.x()*cy+crowJointLocal.z()*sy,crowJointLocal.y(),crowJointLocal.z()*cy-crowJointLocal.x()*sy);
  for(const auto &route:_roomRoutes.points)for(const auto &bird:_crows.birds)for(uint probe=0;probe<ARRAYSIZE(heightProbes);++probe){CrowHeightState heightState;
   for(uint opened:{0U,1U,0U}){Math::Vector3d target;
    // Floor result is an explicit471420 query fixture, not a claim that
    // the original actor query profile has been bound to the native scene.
    if(!resolveCrowFlightTarget(heightState,0x100|heightRoom,heightProbes[probe],opened,route.position,_playerPosition,crowJointWorld,bird.flight.targetOffset,200,target))return fail("Original route/joint/height crow target could not be composed");
    if(fabsf((target.x()-route.position.x()-bird.flight.targetOffset.x())-(crowJointWorld.x()-_playerPosition.x()))>.001f || fabsf((target.z()-route.position.z()-bird.flight.targetOffset.z())-(crowJointWorld.z()-_playerPosition.z()))>.001f)return fail("Crow route target lost the player joint offset");
    const float offset=bird.flight.targetOffset.y();
    if(heightRoom==0x12){
     if(probe==3){if(!crowHeightNeedsFloor(0x112,heightProbes[probe]) || target.y()<300+offset)return fail("Crow stair slope target did not honor its floor input");++floorInputs;}
     else{const float extra=probe==0 ? 0:probe==2 ? 500:probe==4 ? 60:100;if(target.y()!=offset+extra)return fail("Original stair-hall crow height-region priority differs");}
    }else if(probe==6 && heightState.galleryLow && target.y()!=offset+75)return fail("Opened gallery wall did not lower the crow target");
    ++targets;
   }
  }
 }
 debug("HD crow target fixture: PASS %u original route-point/player-joint/height bindings, %u supplied floor results; original floor-query profile remains pending",targets,floorInputs);
 debug("HD crow route fixture: PASS %u original RTP start/destination bindings across all4 crow rooms, %u cached resumes, direct-route release and original model presentation; source obstruction ordering is live in the adapter; actor/segment/floor query backends remain controlled",routeBindings,routeResumes);
 _progress=original;_campaignRandom=random;_ambientRandom=ambient;if(!loadRoom(stage,room,&feet,cut,yaw))return false;
 debug("HD crows: PASS 24 original em01/part2 perched placements across r112/r117/r302/r312 and source gates; r112: %u visible/%u animated pixels across eight cuts, source idle choices/MSL calls/PCM/shared voice/mixer pause, runtime modal/focus clocks, saved IDs and room exit cleanup",visible,animatedPixels);return true;
}
} }
