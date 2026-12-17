/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/roofedpassage.h"
#include "engines/reevengi/hd/cinematic.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/system.h"
namespace Reevengi { namespace HD {
class RoofedPassageNativeOwner final:public SocketR11aHost {
 ProbeEngine &_e;RoofedPassageScene &_n;ProgressState &_progress;CampaignRandom &_random;
 Common::Array<RoomEvent> &_events;Common::Array<RoomDoor> &_doors;Common::Array<RoomPickup> &_pickups;EnemyScene &_enemies;
 EnemyActor *dog(){for(auto &a:_enemies.actors)if(a.persistentId==583)return &a;return nullptr;}
 bool pickup(){
  if(_events.size()!=8 || _events[4].type!=4)return false;
  RoomPickup p;p.item=53;p.quantity=1;p.collectedBit=320;p.event=4;p.hasModel=false;p.sourceFlags=0;
  for(auto &old:_pickups)if(old.event==4){if(old.item!=53 || old.collectedBit!=320)return false;old=p;return true;}
  if(_pickups.size()>=16)return false;_pickups.push_back(p);return true;
 }
 bool task(uint event){
  if(event<100 || event>110 || event==104)return false;const uint index=event-100;
  if(_n.active[index])return false;
  if(!initializeSocketR11aTask(event,_n.tasks[index]))return false;_n.active[index]=true;return true;
 }
public:
 RoofedPassageNativeOwner(ProbeEngine &e,RoofedPassageScene &n,ProgressState &progress,CampaignRandom &random,
  Common::Array<RoomEvent> &events,Common::Array<RoomDoor> &doors,Common::Array<RoomPickup> &pickups,EnemyScene &enemies):
  _e(e),_n(n),_progress(progress),_random(random),_events(events),_doors(doors),_pickups(pickups),_enemies(enemies){}
 bool call(const SocketR11aCall &r,SocketR11aReply &out)override{
  switch(r.operation){
  case kSocketPauseWords:
   out.a=_n.global30;out.b=_n.global34;
   if(_e._paused || _e._focusPaused || _e._gameMenuOpen || _e._inventoryOpen || _e._boxOpen || _e._examineOpen || _e._filesOpen || _e._saveMenuMode!=ProbeEngine::kSaveMenuNone || _e._doorTransition.active())out.b|=0x20;
   return true;
  case kSocketCharacter:out.a=_progress.character;return true;
  case kSocketPreviousRoom:out.a=_n.sourcePrevious;return true;
  case kSocketCampaignRead:out.a=_progress.campaign.get(r.a,r.b);return true;
  case kSocketCampaignWrite:return _progress.campaign.set(r.a,r.b,r.c!=0);
  case kSocketMailboxRead:out.a=_n.usedItem;return true;
  case kSocketMailboxWrite:_n.usedItem=r.a;return true;
  case kSocketDisplay:
   if(r.a!=53 || r.b!=19 || !_n.display.loaded || !poseRoofedPassageDisplay(_n.display,r.p,r.q,_n.displayPose,_n.displayNormals,_e._status))return false;
   _n.displayPosition=r.p;_n.displayEuler=r.q;out.actor=&_n.display;return true;
  case kSocketBindItem:return r.a==0 && r.actor==&_n.display;
  case kSocketItem:if(r.a)return false;out.actor=&_n.display;return true;
  case kSocketActorQuery:if(r.actor!=&_n.display)return false;if(r.b)_n.displayQuery|=r.a;else _n.displayQuery&=~r.a;return true;
  case kSocketActorPose:
   if(r.actor!=&_n.display || !poseRoofedPassageDisplay(_n.display,r.p,r.q,_n.displayPose,_n.displayNormals,_e._status))return false;
   _n.displayPosition=r.p;_n.displayEuler=r.q;if(!_n.initializing)_e._staticRaster.clear();return true;
  case kSocketPickupFixed:return r.a==53 && r.b==1 && r.c==320 && r.d==4 && !r.e && r.f==19 && pickup();
  case kSocketAevEnabled:if(r.a>=_events.size())return false;_events[r.a].enabled=r.b!=0;return true;
  case kSocketAdrEnabled:if(r.a>=_doors.size())return false;_doors[r.a].enabled=r.b!=0;return true;
  case kSocketIdentityBind:return r.a==583 && r.b==1;
  case kSocketEnemyPreload:return r.a==9 && !_n.dogModel.mesh.vertices.empty();
  case kSocketEnemyRevisit:
   // prepareEnemies selected the original return pattern before publication.
   return r.a==1 && (_progress.campaign.get(2,583) ? dog()==nullptr:dog()!=nullptr);
  case kSocketRegisterCallback:if(r.a>=4 || r.b<100 || r.b>110 || r.b==104 || r.c || r.d)return false;_n.callbacks[r.a]=r.b;return true;
  case kSocketQueueTask:return (r.a==15 || r.a==3) && !r.c && !r.d && task(r.b);
  case kSocketAmbientSpawn:{
   if(r.a!=0 && r.a!=2 && r.a!=3)return false;
   // Retain the exact source request and lifetime separately from gameplay.
   // em60/efm12 presentation execution is not claimed by this room bridge.
   RoofedPassageAmbient a;a.type=r.a;a.position=r.p;a.w=r.x;_n.ambient.push_back(a);return true;
  }
  case kSocketRandomWord:out.a=_random.next();return true;
  case kSocketCurrentCamera:out.a=_n.initializing ? _n.requestedCamera:_e._cameraIndex;return true;
  case kSocketSelectCamera:
   if(r.b || r.c || r.a>=_e._cameras.size() || !_e.loadBackground(r.a))return false;_n.requestedCamera=r.a;_e._cameraPan.reset();return true;
  case kSocketCameraNotification:_n.cameraWaiting=r.a!=0;return true;
  case kSocketCameraSettled:out.a=_e._cameraIndex==_n.requestedCamera;return true;
  case kSocketGlobalBit:if(r.a!=0x30 || r.b>=32)return false;if(r.c)_n.global30|=1U<<r.b;else _n.global30&=~(1U<<r.b);return true;
  case kSocketRoomPresentation:
   if(r.a>1)return false;
   if(r.a){_n.playerPresentation=r.b!=0;if(r.b)_n.playerQuery|=0x12;else _n.playerQuery&=~0x12U;}
   else{_n.otherPresentation=r.b!=0;if(!r.b)_n.enemyQuery&=~0x12U;else if(_n.enemyQuery&0x20)_n.enemyQuery|=0x12;}
   return true;
  case kSocketPlayer:out.actor=&_e._playerPosition;return true;
  case kSocketPlayerControllerReset:
   if(r.actor!=&_e._playerPosition)return false;
   _n.playerQuery=(_n.playerQuery|12)&~0x40U;
   _e._motionIndex=0;_e._motionFrame=0;_e._motionBlend=LocomotionBlend();_e._knife=KnifeState();_e._handgun=HandgunState();_e._knifeInput=KnifeInput();_e._handgunReload=false;
   memset(_e._keys,0,sizeof(_e._keys));++_n.controllerResets;return _e.updatePose();
  case kSocketRoomMessage:{const auto *m=findMessageById(_e._roomMessages,r.a);return !r.b && m && _e.showMessage(m->text);}
  case kSocketMessageSettled:out.a=_e._dialogPages.empty();return true;
  case kSocketAevMode480360:if(r.a!=4 || r.b)return false;_n.pickupAreaMode=r.b;return true;
  case kSocketPickupBegin:{
   if(r.a!=2 || r.b || r.c!=4 || r.d || r.e || r.f!=1 || !_e._dialogPages.empty())return false;
   int index=-1;for(uint i=0;i<_pickups.size();++i)if(_pickups[i].event==4 && _pickups[i].item==53)index=i;
   const auto *name=_e.itemMessage(53);if(index<0 || !name || !_e.showMessage("Take the "+name->text+"?"))return false;
   _e._pendingPickup=true;_e._pendingWorldPickup=index;_e._pendingUseItem=0;_e._pendingTypewriter=false;
   _n.pickupUiActive=_n.pickupUiOpened=true;_n.pickupUiSettled=false;return true;
  }
  case kSocketPickupSettled:
   if(!_n.pickupUiOpened)return false;
   out.a=_e._dialogPages.empty() && !_e._pendingPickup && _e._pendingWorldPickup<0;
   if(out.a){_n.pickupUiActive=false;_n.pickupUiSettled=true;}return true;
  case kSocketFadeIn:if(r.x!=5 || r.b)return false;_n.fadeRemaining=5;return true;
  case kSocketRoomSound:
   if(r.a!=1 || !_e._sound || !_e._sound->roomCue(r.b))return false;
   if(r.b==0x14)++_n.placedSounds;else if(r.b==0x29)++_n.unlockSounds;else if(r.b==0x15)++_n.removedSounds;return true;
  case kSocketPositionSound:return r.a==1 && r.b==0x1a && r.c==1 && _e._sound && _e._sound->roomCue(r.b);
  case kSocketEnemySpawn:{
   if(r.a!=1 || r.b)return false;if(_progress.campaign.get(2,583)){out.actor=nullptr;return true;}
   if(dog())return false;
   if(!_e._sound->prepareDogMotionAudio(_n.dogModel,_e._status))return false;
   EnemyActor a;a.source=_n.dogSource;a.model=_enemies.models.size();a.persistentId=583;a.position=_n.dogSpawn.position;a.yaw=_n.dogSpawn.angles.y();a.scale=1;
   if(!initializeDog(_n.dogSpawn,_n.dogModel,a,_random,_progress.supplyDifficulty) || !poseEnemy(_n.dogModel,a,_e._status))return false;
   _enemies.models.push_back(_n.dogModel);_enemies.actors.push_back(a);out.actor=&_enemies.actors.back();return true;
  }
  case kSocketBindEnemy:if(r.a || r.actor!=dog())return false;_n.enemyBound=true;_n.enemyHandle=583;return true;
  case kSocketEnemyBits:if(r.actor!=dog() || r.a!=0x1444 || r.b!=0x8000)return false;dog()->activationFlags|=r.b;return true;
  case kSocketEnemySound:
   if(r.actor!=dog() || !dog() || r.a!=2 || r.b!=0xb || r.c!=0xffffffffU || r.d!=1 || !_e._sound)return false;
   _n.dogSoundPosition=dog()->position+r.p;
   // Original4e0d10 adds the root translation without rotating this offset.
   // Geometry occlusion/spatial gain remain separate native audio work.
   if(!_e._sound->dogCue(r.b,255,0))return false;++_n.dogSounds;return true;
  case kSocketScenePrepare:
   if(_progress.character!=1)return false;
   _n.scenePrepared=true;_n.sceneCompleted=false;return true;
  case kSocketSceneRequest:{
   if(!_n.scenePrepared || _n.sceneCompleted || r.a || r.b || r.c!=_e._cameraIndex || r.d!=8 || _progress.character!=1)return false;
   _n.sceneReturnCamera=r.c;
   const bool verification=ConfMan.getBool("hd_probe_headless");
   if(!_e.playCinematicScene("e11a_00",verification,verification && ConfMan.getBool("hd_verify_roofed_radio_skip")) || _e.shouldQuit() ||
      !_e.loadBackground(_n.sceneReturnCamera))return false;
   // Source507750 publishes slot status2 only after actual scene execution,
   // camera restoration and controller cleanup. The radio is a story flag;
   // source105, rather than the cinematic, owns its acquisition.
   SocketR11aCall reset(kSocketPlayerControllerReset);reset.actor=&_e._playerPosition;SocketR11aReply ignored;
   if(!call(reset,ignored))return false;
   _n.requestedCamera=_n.sceneReturnCamera;_n.cameraWaiting=false;_n.fadeRemaining=5;
   _n.sceneCompleted=true;++_n.sceneCompletions;return true;
  }
  case kSocketSceneSettled:
   if(r.a || r.b!=2)return false;out.a=_n.sceneCompleted && _e._cameraIndex==_n.sceneReturnCamera;return true;
  case kSocketPlayerResume:
   if(r.actor!=&_e._playerPosition)return false;
   _e._motionIndex=0;_e._motionFrame=0;_e._motionBlend=LocomotionBlend();_n.playerQuery=(_n.playerQuery|0xc)&~0x40U;
   return _e.updatePose();
  case kSocketRemoveEvent:return r.sourceEvent>=100 && r.sourceEvent<=110;
  default:return false;
  }
 }
};
bool ProbeEngine::prepareRoofedPassage(uint stage,uint room,uint cut,const EnemySpawns &spawns,const ProgressState &progress,const Common::Array<GameMessage> &messages,
 Common::Array<RoomEvent> &events,Common::Array<RoomDoor> &doors,Common::Array<RoomPickup> &pickups,
 EnemyScene &enemies,CampaignRandom &random,Common::SharedPtr<RoofedPassageScene> &scene,bool restoring){
 if(stage!=1 || room!=0x1a){scene.reset();return true;}
 if(events.size()!=8 || doors.size()!=2 || doors[0].stage!=1 || doors[0].room!=0x0a || doors[1].stage!=1 || doors[1].room!=0x1b ||
  events[0].type!=11 || events[0].number!=53 || events[5].type!=11 || events[5].number!=53 || events[1].type!=9 || events[1].number!=2 ||
  events[4].type!=4 || events[6].type!=0 || events[6].number!=3 || cut>=9){_status="Original roofed-passage event/door profile differs";return false;}
 if(!findMessageById(messages,0) || !findMessageById(messages,1) || !loadInventoryIcon(53)){_status="Original roofed-passage messages or object icon are absent";return false;}
 Common::SharedPtr<RoofedPassageScene> n(new RoofedPassageScene());
 if(!loadRoofedPassageDisplay(ConfMan.getPath("path"),n->display,_status) || !_sound || !_sound->prepareRoofedPassageAudio(_status))return false;
 if(spawns.patterns.size()<2 || spawns.patterns[1].count!=1 || spawns.patterns[1].first>=spawns.spawns.size())return false;
 const auto &group=spawns.patterns[1];n->dogSource=group.first;n->dogSpawn=spawns.spawns[group.first];
 DogPresentation presentation;
 if(n->dogSpawn.index>=4 || !dogPresentation(group.resources[n->dogSpawn.index],n->dogSpawn,presentation) || presentation.model!="em00" || n->dogSpawn.number!=0)return false;
 Common::File file;ArcIndex archive;
 if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em00.arc"))) || !archive.load(file,_status) ||
  !loadEnemyModel(file,archive,"em00",n->dogModel,_status,&presentation.groups))return false;
 // 4897F0/4897E0 expose the original stage and room fields separately.
 // Preserve the script's literal comparison, even when it does not match
 // an ordinary r10a arrival; the native packed-room identifier differs.
 n->sourcePrevious=restoring ? (stage<<16)|room:(_stage<<16)|_room;
 n->requestedCamera=cut;n->playerQuery=0x3f;n->enemyQuery=0x3f;n->initializing=true;
 ProgressState candidate=progress;CampaignRandom rng=random;
 RoofedPassageNativeOwner owner(*this,*n,candidate,rng,events,doors,pickups,enemies);
 if(!initializeSocketR11aRoom(0x11a,n->room,&owner)){_status="Original roofed-passage initializer refused its native owner";return false;}
 if(n->callbacks[1]==106){
  CinematicDefinition definition;CinematicState state;
  if(!loadCinematicDefinition(ConfMan.getPath("path"),"e11a_00",progress.character,0,definition,_status) || !beginCinematic(definition,state,_status))return false;
 }
 n->initializing=false;n->loaded=true;scene=n;random=rng;return true;
}
bool ProbeEngine::roofedPassageBusy()const{
 if(!_roofedPassage || !_roofedPassage->loaded)return false;const auto &n=*_roofedPassage;
 return n.failed || n.usedItem==53 || (n.global30&0x10b) || n.active[1] || n.active[5];
}
bool ProbeEngine::roofedPassagePlayerVisible()const{return !_roofedPassage || (_roofedPassage->playerQuery&2);}
bool ProbeEngine::roofedPassagePlayerUpdate()const{return !_roofedPassage || (_roofedPassage->playerQuery&0x10);}
bool ProbeEngine::roofedPassageEnemiesVisible()const{return !_roofedPassage || (_roofedPassage->enemyQuery&2);}
bool ProbeEngine::roofedPassageEnemiesUpdate()const{return !_roofedPassage || (_roofedPassage->enemyQuery&0x10);}
bool ProbeEngine::interactRoofedPassage(){
 if(_customRoom || !_roofedPassage || !_roofedPassage->loaded || _events.size()!=8 || !canReachEvent(_events[1],_playerPosition,_playerYaw))return false;
 auto &n=*_roofedPassage;if(roofedPassageBusy())return true;
 if(!n.callbacks[2] || n.callbacks[2]!=101 || n.active[1] || !initializeSocketR11aTask(101,n.tasks[1]))return true;
 n.active[1]=true;_events[1].enabled=false;n.global2c&=~32U;
 memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();return true;
}
bool ProbeEngine::useRoofedPassageItem(uint item){
 if(item!=53 || _customRoom || !_roofedPassage || !_roofedPassage->loaded || _events.size()!=8 || !_inventoryOpen)return false;
 auto &n=*_roofedPassage;
 if(roofedPassageBusy() || _inventorySelection>=_progress.inventory.capacity || _progress.inventory.slots[_inventorySelection].item!=53 ||
  _progress.campaign.get(1,139) || !n.active[0] || n.tasks[0].callback!=100 || n.tasks[0].phase || n.displayPose.empty() ||
  (!canReachEvent(_events[0],_playerPosition,_playerYaw) && !canReachEvent(_events[5],_playerPosition,_playerYaw)))return false;
 // 54df30 clears the selected unique item, then closes the inventory. The
 // source monitor consumes only the accepted-use mailbox on its next tick.
 ProgressState candidate=_progress;if(!candidate.inventory.remove(_inventorySelection,1))return false;
 _progress=candidate;n.usedItem=53;_inventoryOpen=false;_inventoryNotice.clear();_combineSource=-1;
 memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_handgunReload=false;return true;
}
bool ProbeEngine::updateRoofedPassage(uint32 elapsed){
 if(_customRoom || !_roofedPassage || !_roofedPassage->loaded || !_roomMode || !elapsed || _roofedPassage->failed)return false;
 auto &n=*_roofedPassage;
 if(_paused || _focusPaused || _gameMenuOpen || _gameOver.active || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || _saveMenuMode!=kSaveMenuNone || _doorTransition.active())return false;
 RoofedPassageNativeOwner owner(*this,n,_progress,_campaignRandom,_events,_doors,_pickups,_enemies);
 const float units=MIN<uint32>(elapsed,100)*.03f;
 if(n.fadeRemaining>0)n.fadeRemaining=MAX(0.f,n.fadeRemaining-units);
 // Source operation0 dispatches the registered callback of the contacted
 // automatic area. Only accepted dispatch consumes that area's enable bit.
 if(!roofedPassageBusy() && _progress.health && _playerDamage.reaction<0 && _events.size()==8){
  for(uint area:{3U,6U}){const auto &a=_events[area];if(!a.enabled || a.areaType || a.type || a.number>=4 || !n.callbacks[a.number] || !insideAutomaticEvent(a,_playerPosition))continue;
   const uint event=n.callbacks[a.number];if(event>=100 && event<=110 && event!=104 && !n.active[event-100] && initializeSocketR11aTask(event,n.tasks[event-100])){n.active[event-100]=true;_events[area].enabled=false;n.global2c&=~32U;}
  }
 }
 for(uint i=0;i<11;++i)if(n.active[i]){
  if(!advanceSocketR11aTask(n.tasks[i],units,&owner)){n.failed=true;_notice="The roofed passage could not complete its original event: "+_status;_noticeUntil=_system->getMillis()+8000;warning("HD roofed passage event%u callback%u phase%u refused: %s",n.tasks[i].event,n.tasks[i].callback,n.tasks[i].phase,_status.c_str());return true;}
  if(n.tasks[i].removed)n.active[i]=false;
 }
 ++n.nativeTicks;return true;
}
void ProbeEngine::drawRoofedPassage(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_customRoom || !_roofedPassage || !_roofedPassage->loaded || !(_roofedPassage->displayQuery&2))return;
 const auto &n=*_roofedPassage;const auto &m=n.display.model;RoomDiffuseLighting lighting;
 if(!prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,19,lighting,_status))return;
 Math::Vector3d offset;
 if(!roofedPassageBusy() && !roofedPassageDisplayOffset(_cameraIndex,projection,screen.w,screen.h,n.displayPosition,offset))return;
 _staticRaster.draw(screen,m.mesh,projection,offset,0,depth,&m.materials,&m.textures,&n.displayPose,&flash,&n.displayNormals,nullptr,0,&lighting);
}
} }
