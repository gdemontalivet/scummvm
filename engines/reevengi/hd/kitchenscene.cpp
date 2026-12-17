/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/collisionlinescenepublish.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/system.h"
#include "video/avi_decoder.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
namespace {
class InsectContact:public AmbientControlHost {
 RoomCollisionScene &_room;CampaignRandom &_rng;uint _action;
public:
 InsectContact(RoomCollisionScene &room,CampaignRandom &rng,uint action):_room(room),_rng(rng),_action(action){}
 uint32_t randomWord()override{return _rng.next();}
 bool playerAction(bool &present,uint32_t &action)override{present=true;action=_action;return true;}
 bool segment(unsigned group,const AmbientPoint &a,const AmbientPoint &b,AmbientPoint &point,AmbientPoint &normal,bool &hit)override{
  CollisionExtendedQuery profile;profile.filter.options=15;profile.filter.groupMask=group;profile.filter.bucketMask=1;profile.filter.triangleMask=0x100;
  CollisionLineSceneNotification notification;notification.bound=true;CollisionSceneSegmentResult result;
  if(!queryCollisionSceneSegment(_room.lineScene,profile,notification,sourceCollisionLineConfig(),Math::Vector3d(a.x,a.y,a.z),Math::Vector3d(b.x,b.y,b.z),nullptr,nullptr,result))return false;
  hit=result.classification!=0;point={result.point.x(),result.point.y(),result.point.z()};normal={result.normal.x(),result.normal.y(),result.normal.z()};return true;
 }
};
bool poseInsect(const SceneActorModel &model,KitchenInsect &insect,Common::String &error){
 SceneActorRoot root;SceneActorTransform actor;const auto &s=insect.control;actor.position=Math::Vector3d(s.position.x,s.position.y,s.position.z);
 actor.rotation=Math::Vector4d(s.orientation.x,s.orientation.y,s.orientation.z,s.orientation.w);MotionClip null;
 return poseSceneActor(model,null,0,root,actor,insect.pose,error,nullptr,&insect.normals);
}
}
bool ProbeEngine::initializeKitchenInsects(KitchenScene &s,RoomCollisionScene &room,CampaignRandom &rng){
 Common::File file;ArcIndex archive;
 if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/efm/efm14.arc"))) || !archive.load(file,_status) || !loadSceneActorModel(file,archive,"model\\em\\em60\\em60",s.insect,_status))return false;
 if(s.insect.bones.size()!=1 || s.insect.bones[0].animationId!=0){_status="Original kitchen insect skeleton differs";return false;}
 //4B7820 creates six type0 em60 actors at each original CBC0D0/E0 anchor.
 const AmbientPoint homes[]={{-620,25,-200},{118,25,78}};
 for(const auto &home:homes)for(uint i=0;i<6;++i){KitchenInsect insect;auto &a=insect.control;
  a.position={home.x+(rng.next()&127)*.0390625f,home.y,home.z+(rng.next()&127)*.0390625f};a.home=a.position;s.insects.push_back(insect);
 }
 InsectContact contact(room,rng,0);
 for(auto &insect:s.insects)if(!initializeAmbientContact(insect.control,contact) || !poseInsect(s.insect,insect,_status))return false;
 return true;
}
bool ProbeEngine::interactKitchen(){
 if(_customRoom || _stage!=2 || _room!=0x1c || !_kitchen.loaded || _events.size()!=12)return false;
 if(kitchenBusy())return true;
 if(_kitchen.elevatorY>0 && canReachEvent(_events[2],_playerPosition,_playerYaw)){
  const GameMessage *message=findMessageById(_roomMessages,_progress.campaign.get(1,34) ? 1:0);
  if(message && showMessage(message->text,_progress.campaign.get(1,34)))_kitchen.question=_progress.campaign.get(1,34);return true;
 }
 return false;
}
bool ProbeEngine::confirmKitchen(bool accept){
 if(!_kitchen.question)return false;_kitchen.question=false;if(!accept)return true;
 if(!beginKitchenLowering(_kitchen,_status))return false;
 _progress.campaign.set(1,43);if(_sound)_sound->kitchenMotor(true);
 memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_running=false;return true;
}
bool ProbeEngine::playKitchenMovie(bool verification,bool verifySkip){
 Video::AVIDecoder movie;
 auto *input=Common::FSNode(ConfMan.getPath("hd_movie_cache").join("kitchen.avi")).createReadStream();
 if(!input || !movie.loadStream(input) || movie.getWidth()!=int(kWideWidth) || movie.getHeight()!=int(kWideHeight) || movie.getFrameCount()!=360){_status="Original kitchen movie cache is missing or invalid";return false;}
 _sound->transitionMusic(true);movie.start();uint frames=0;bool skip=false,focusTest=false,resumed=false;uint32 paused=0;int pausedFrame=-1;
 const auto format=Graphics::PixelFormat::createFormatRGBA32();
 while(!shouldQuit() && !skip && (verification ? movie.getCurFrame()<int(movie.getFrameCount())-1 : !movie.endOfVideo())){
  Common::Event event;
  if(verification && frames==4 && !focusTest){event.type=Common::EVENT_FOCUS_LOST;_eventMan->pushEvent(event);focusTest=true;}
  if(verification && _focusPaused && _system->getMillis()-paused>=100){if(movie.getCurFrame()!=pausedFrame){movie.close();_sound->transitionMusic(false);_status="Kitchen movie advanced without focus";return false;}event.type=Common::EVENT_FOCUS_GAINED;_eventMan->pushEvent(event);resumed=true;}
  if(verification && verifySkip && resumed && frames>=8){event.type=Common::EVENT_KEYDOWN;event.kbd.keycode=Common::KEYCODE_RETURN;_eventMan->pushEvent(event);}
  while(pollInputEvent(event,true)){
   if(event.type==Common::EVENT_QUIT)quitGame();
   if(event.type==Common::EVENT_FOCUS_LOST && !_focusPaused){_focusPaused=true;movie.pauseVideo(true);_sound->pause(true);paused=_system->getMillis();pausedFrame=movie.getCurFrame();}
   if(event.type==Common::EVENT_FOCUS_GAINED && _focusPaused){_focusPaused=false;movie.pauseVideo(false);_sound->pause(false);}
   if(!_focusPaused && event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && (event.kbd.keycode==Common::KEYCODE_RETURN || event.kbd.keycode==Common::KEYCODE_KP_ENTER || event.kbd.keycode==Common::KEYCODE_ESCAPE))skip=true;
  }
  if(skip || shouldQuit())break;
  if(!_focusPaused && (verification || movie.needsUpdate())){const auto *frame=movie.decodeNextFrame();if(frame){Common::ScopedPtr<Graphics::Surface> rgba(frame->convertTo(format));if(!rgba)return false;
   _system->fillScreen(0);_system->copyRectToScreen(rgba->getPixels(),rgba->pitch,0,_wide ? 0:kWidePanCenter,kWideWidth,kWideHeight);_system->updateScreen();++frames;
   if(verification && frames==180 && ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("kitchen-movie.png")).createWriteStream());if(out)Image::writePNG(*out,*rgba);}rgba->free();
  }}else _system->delayMillis(5);
 }
 movie.close();_sound->transitionMusic(false);_richardPlayed=true;
 if(verification && (!focusTest || !resumed || (verifySkip ? !skip:frames!=360))){_status="Kitchen movie focus/completion/skip verification failed";return false;}
 debug("HD kitchen movie: %u frames, original PCM soundtrack, %s",frames,skip ? "skipped":"complete");return !shouldQuit();
}
bool ProbeEngine::beginKitchenAmbush(){
 if(!_kitchen.loaded || kitchenEncounterDone(_progress) || kitchenBusy())return false;
 EnemySpawns spawns=_enemySpawns;if(spawns.patterns.size()<4)return false;
 spawns.patterns[3].count=1;EnemyScene actor;auto rng=_campaignRandom;
 if(!prepareEnemies(2,0x1c,spawns,_progress,actor,rng,3) || actor.actors.size()!=1 || actor.actors[0].persistentId!=138)return false;
 // Preflight original movie and camera before committing actor/RNG/story state.
 if(!playKitchenMovie(ConfMan.getBool("hd_probe_headless"),ConfMan.getBool("hd_verify_kitchen_skip")) || !loadBackground(1))return false;
 const uint offset=_enemies.models.size();for(const auto &model:actor.models)_enemies.models.push_back(model);
 for(auto a:actor.actors){a.model+=offset;a.frozen=true;_kitchen.pendingActor=a;_kitchen.actorPending=true;}
 _campaignRandom=rng;_kitchen.phase=1;_kitchen.wait=40;_kitchen.playerFrame=0;
 _playerPosition=Math::Vector3d(-559.8f,0,-197.1f);_playerYaw=-3.1066861152648926f;
 _motionIndex=0x206;_motionFrame=0;_motionBlend=LocomotionBlend();updatePose();
 memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_knife=KnifeState();_handgun=HandgunState();_running=false;
 if(_sound)_sound->kitchenCue(0x6a);
 //103 releases the under-table actor through its original flag100.
 if(!_progress.character)for(auto &a:_enemies.actors)if(a.persistentId==139 && a.health){a.activationFlags|=0x100;a.frozen=false;}
 debug("HD kitchen ambush: original movie8/21_b, actor138, %s event%u",_progress.character ? "Jill":"Chris",_progress.character ? 104:103);return true;
}
void ProbeEngine::finishKitchenAmbush(){
 if(!_kitchen.phase)return;
 for(auto &a:_enemies.actors)if(a.persistentId==138 && a.health){a.frozen=false;a.controller=1;a.requestedParameter=0;a.motion=a.walkMotion;a.frame=0;a.pursuitInitialized=false;
  if(_progress.character){a.position=Math::Vector3d(-574.1000366f,0,-70.7000046f);a.yaw=.5585053563117981f;}
  poseEnemy(_enemies.models[a.model],a,_status);
 }
 if(_progress.character){_playerPosition=Math::Vector3d(-542.2f,0,134.6f);_playerYaw=-2.775073528289795f;}
 _progress.campaign.set(1,40);if(!_doors.empty())_doors[0].enabled=true;if(_events.size()>1)_events[1].enabled=false;_kitchen.phase=0;_kitchen.wait=0;
 _motionIndex=0;_motionFrame=0;_motionBlend=LocomotionBlend();updatePose();loadBackground(1);
 debug("HD kitchen ambush: complete, bank1/40; normal combat and source reload profile enabled");
}
bool ProbeEngine::updateKitchen(uint32 elapsed){
 if(_customRoom || _stage!=2 || (_room!=0x1c && _room!=0) || !_kitchen.loaded || _kitchen.failed || !elapsed || _paused || _focusPaused || _gameMenuOpen || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active() || !_progress.health)return false;
 auto &s=_kitchen;const float units=MIN<uint32>(elapsed,100)*.03f;bool changed=false;
 if(_room==0){
  // Original612AE0:20/4/100/4-unit elevator ride, then scenario_start
  // selects ADR1 from kitchen, ADR0 from the second-floor shaft.
  s.wait-=units;if(s.wait>0)return true;
  if(s.phase==100){if(_sound)_sound->kitchenMotor(true);s.phase=101;s.wait=4;return true;}
  if(s.phase==101){s.phase=102;s.wait=100;return true;}
  if(s.phase==102){if(_sound){_sound->kitchenMotor(false);_sound->kitchenCue(0xf0);}s.phase=103;s.wait=4;return true;}
  const uint index=s.travelFromKitchen ? 1:0;_doors[index].enabled=true;const auto exit=_doors[index];s.phase=0;
  const bool loaded=loadRoom(exit.stage,exit.room,&exit.destination,exit.cut,exit.yaw);
  if(!loaded){_notice="Elevator destination could not load: "+_status;_noticeUntil=_system->getMillis()+5000;}
  return loaded;
 }
 if(s.returningElevator){_progress.campaign.set(1,43);s.returningElevator=false;}
 if(_progress.campaign.get(3,69))_progress.campaign.set(1,40);
 if(s.lowering){if(!advanceKitchenLowering(s,units,_status)){s.failed=true;return false;}if(!s.lowering && _sound){_sound->kitchenMotor(false);_sound->kitchenCue(0xf0);}changed=true;}
 if(_doors.size()>2)_doors[2].enabled=s.elevatorY<=0 && !s.lowering;
 if(_events.size()>2)_events[2].enabled=s.elevatorY>0 && !s.lowering;
 if(!s.phase && !kitchenEncounterDone(_progress) && _events.size()>1){
  if(kitchenAmbushContact(_events[1],_playerPosition)){if(!beginKitchenAmbush()){_notice="Kitchen encounter could not start: "+_status;_noticeUntil=_system->getMillis()+5000;return changed;}return true;}
 }
 if(s.phase){
  s.wait-=units;s.playerFrame+=units*(s.phase>=6 && _progress.character ? .8f:.7f);
  const uint clip=s.phase>=4 && _progress.character ? 60:0x206;
  if(clip<_motions.size() && _motions[clip].frames){_motionIndex=clip;_motionFrame=MIN(float(_motions[clip].frames-1),s.playerFrame);updatePose();}
  for(auto &a:_enemies.actors)if(a.health && a.motion<_enemies.models[a.model].motions.size()){
   const auto &model=_enemies.models[a.model];a.frame=MIN(float(model.motions[a.motion].frames-1),a.frame+units*.7f);poseEnemy(model,a,_status);
  }
  if(s.wait>0)return true;
  if(s.phase==1 && s.actorPending){_enemies.actors.push_back(s.pendingActor);s.actorPending=false;}
  if(!_progress.character){if(s.phase==1){s.phase=2;s.wait=30;}else finishKitchenAmbush();return true;}
  ++s.phase;s.playerFrame=0;
  static const float waits[]={0,40,10,30,5,25,90,49};
  if(s.phase<ARRAYSIZE(waits))s.wait=waits[s.phase];
  if(s.phase==2)for(auto &a:_enemies.actors)if(a.persistentId==138){a.motion=102;a.frame=0;poseEnemy(_enemies.models[a.model],a,_status);}
  if(s.phase==3){loadBackground(7);for(auto &a:_enemies.actors)if(a.persistentId==138){a.position=Math::Vector3d(-559,0,-353.5f);a.yaw=-.03490658477f;}}
  if(s.phase==5 && _sound)_sound->roomCue(0x18);
  if(s.phase==6){loadBackground(8);for(auto &a:_enemies.actors)if(a.persistentId==138)a.position=Math::Vector3d(-566,0,-353.5f);}
  if(s.phase==7){loadBackground(9);for(auto &a:_enemies.actors)if(a.persistentId==138)a.position=Math::Vector3d(-559,0,-353.5f);}
  if(s.phase>=8)finishKitchenAmbush();return true;
 }
 if(_roomCollision){
  // Source69E3BB classifies forward running (primary1/secondary6/action2/
  // nonzero parameter) as action6. The em60 controller queries only that case.
  const uint action=(_motionIndex==0x204 || _motionIndex==42) && _keys[0] && _running ? 6:0;
  InsectContact contact(*_roomCollision,_campaignRandom,action);
  for(auto &insect:s.insects){if(!advanceAmbientModel(insect.control,units,contact) || !poseInsect(s.insect,insect,_status)){s.failed=true;return false;}changed=true;}
 }
 for(uint i=0;i<2;++i){s.ambientWait[i]-=units;if(s.ambientWait[i]>0)continue;if(s.ambientPost[i]){s.ambientWait[i]=1;s.ambientPost[i]=false;continue;}const uint word=_campaignRandom.next();
  // Source room cut token, not viewport dimensions: tasks105/106.
  const bool enabled=i ? (_cameraIndex==0 || _cameraIndex==2):(_cameraIndex==1 || _cameraIndex==2);
  if(enabled){if(_sound)_sound->roomCue((i ? 0x2b:0x14)+((word>>4)&1));s.ambientWait[i]=(_campaignRandom.next()&0x10) ? 60:90;s.ambientPost[i]=true;}else s.ambientWait[i]=1;
 }
 return changed;
}
void ProbeEngine::drawKitchen(Graphics::Surface &screen,const RoomProjection &p,Common::Array<float> &depth,const ActorFlash &flash){
 if(_customRoom || _stage!=2 || _room!=0x1c || !_kitchen.loaded)return;
 RoomDiffuseLighting light;if(!prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,0x13,light,_status))return;
 auto &s=_kitchen;const auto &e=s.elevator;
 _staticRaster.draw(screen,e.mesh,p,Math::Vector3d(352.7f,s.elevatorY,-124.6f),0,depth,&e.materials,&e.textures,&s.elevatorPose,&flash,&s.elevatorNormals,nullptr,0,&light);
 for(const auto &insect:s.insects)drawPlayer(screen,s.insect.mesh,p,Math::Vector3d(),0,depth,&s.insect.materials,&s.insect.textures,&insect.pose,&flash,&insect.normals,nullptr,0,&light);
}
} }
