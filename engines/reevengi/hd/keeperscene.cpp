/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/opening.h"
#include "engines/reevengi/hd/cupboard.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::keeperBusy() const {return !_customRoom && _stage==1 && _room==14 && _keeper.loaded && _keeper.event.locked;}
static bool keeperContains(const RoomEvent &event,const Math::Vector3d &point){
 RoomEvent area=event;area.enabled=true;area.areaType=0;return insideAutomaticEvent(area,point);
}
bool ProbeEngine::interactKeeperRoom(){
 if(_customRoom || _stage!=1 || _room!=14 || !_keeper.loaded || _events.size()!=16)return false;
 if(_keeper.event.locked)return true;
 // 207 is the original file encoding200+7, never a bag item. Reading and
 // collecting it must succeed even with all six/eight bag slots occupied.
 if(!_progress.campaign.get(3,480) && canReachEvent(_events[10],_playerPosition,_playerYaw)){
  Common::String text;if(!collectedFileText(7,text) || !showMessage(text))return true;
  _progress.campaign.set(3,480);_keeper.diaryPresented=true;_events[12].enabled=true;
  _bookRead=3;_fileReturnMode=0;_inventoryOpen=false;_examineOpen=false;return true;
 }
 if(!_keeper.opened && !_keeper.alternate && canReachEvent(_events[13],_playerPosition,_playerYaw)){
  _keeper.event.phase=0; // The next update preflights the complete encounter.
  _keeper.manualPending=true;return true;
 }
 return false;
}
bool ProbeEngine::updateKeeperRoom(uint32 elapsed){
 if(_customRoom || _stage!=1 || _room!=14 || !_keeper.loaded || !elapsed || _paused || _focusPaused || _gameMenuOpen || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active() || !_progress.health)return false;
 auto &s=_keeper;bool changed=false;const float units=MIN<uint32>(elapsed,100)*.03f;
 if(s.gatePending && keeperContains(_events[14],_playerPosition)){
  _events[12].enabled=true;_events[4].enabled=true;s.gatePending=false;changed=true;
 }
 const bool automatic=!s.opened && _events[4].enabled && insideAutomaticEvent(_events[4],_playerPosition);
 // Chris examines AEV13; Jill's original alternate initializer enables the
 // AEV4 automatic trigger after crossing AEV14 (event100). Diary acquisition
 // itself is not a new invented trigger.
 const bool manual=!s.opened && !s.alternate && s.manualPending && canReachEvent(_events[13],_playerPosition,_playerYaw);
 if(!s.event.active && (automatic || manual)){
  EnemyScene prepared;CampaignRandom random=_campaignRandom;
  if(_enemies.actors.size()>=8 || !prepareEnemies(1,14,_enemySpawns,_progress,prepared,random,16) || prepared.actors.size()!=1 || prepared.models.size()!=1 || prepared.actors[0].persistentId!=519 ||
     (_sound && !_sound->prepareRoomCue(32,_status)))return changed;
  // Stage the source pattern before committing bank1/141 or camera/control.
  // The actor is published at source phase2 after the61-unit camera hold.
  // Re-preparation then uses this same untouched RNG stream.
  if(!loadBackground(5))return changed;
  beginKeeperEvent(s.event);s.opened=true;s.diaryPresented=false;s.manualPending=false;s.rattlePhase=0;s.rattleWait=0;
  _progress.campaign.set(1,141);memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_running=false;
  _motionBlend=LocomotionBlend();_motionIndex=0;_motionFrame=0;changed=true;
 }
 if(!s.event.active){
  // Source callback1/event102 starts the closed-door clip0 and child103
  // rattle sequence when its original automatic AEV6 is crossed.
  if(!s.opened && !s.rattlePhase && insideAutomaticEvent(_events[6],_playerPosition)){
   if(_sound && (!_sound->prepareRoomCue(34,_status) || !_sound->prepareRoomCue(36,_status)))return changed;
   s.rattlePhase=1;s.rattleWait=0;s.frame=0;s.opening=false;changed=true;
  }
  if(s.rattlePhase && !s.staticOpen && s.frame<s.motions[0].frames-1){
   s.frame=MIN(float(s.motions[0].frames-1),s.frame+units);
   posePlayerWithNormals(s.closed.mesh,s.closed.bones,&s.motions[0],s.frame,s.closedPose,s.closedNormals,_status);changed=true;
  }
  if(s.rattlePhase && s.rattlePhase<=4){
   s.rattleWait-=units;if(s.rattleWait<=0){
    const uint cue=s.rattlePhase==1 ? 34:36;const float waits[]={11,24,15,24};
    if(_sound)_sound->roomCue(cue);s.rattleWait=waits[s.rattlePhase-1];++s.rattlePhase;changed=true;
   }
  }
  return changed;
 }
 if(s.opening){
  const float last=s.motions[1].frames-1,frame=MIN(last,s.frame+units);
  Common::Array<Math::Vector3d> pose,normals;
  if(!posePlayerWithNormals(s.closed.mesh,s.closed.bones,&s.motions[1],frame,pose,normals,_status))return changed;
  s.frame=frame;s.closedPose=pose;s.closedNormals=normals;s.opening=frame<last;changed=true;
 }
 s.taskClock+=units;
 while(s.taskClock>=1 && s.event.active){s.taskClock-=1;
  EnemyActor *closet=nullptr;for(auto &a:_enemies.actors)if(a.persistentId==519)closet=&a;
  const bool inside=!closet || keeperContains(_events[1],closet->position);
  KeeperEvent next=s.event;uint actions=0;
  if(!advanceKeeperEvent(next,1,!s.opening && s.frame>0,inside,actions))break;
  EnemyScene prepared;CampaignRandom random=_campaignRandom;
  if(actions&kKeeperSpawn){
   if(!prepareEnemies(1,14,_enemySpawns,_progress,prepared,random,16) || prepared.actors.size()!=1 || prepared.models.size()!=1 || prepared.actors[0].persistentId!=519)break;
  }
  if(actions&kKeeperRestore){
   const bool remapped=s.remapped;s.remapped=false;
   if(!loadBackground(4)){s.remapped=remapped;break;}
  }
  if(actions&kKeeperAlign){_playerPosition=Math::Vector3d(33.6f,0,157.7f);_playerYaw=-1.3439035415649414f;_motionIndex=0;_motionFrame=0;_motionBlend=LocomotionBlend();updatePose();}
  if(actions&kKeeperSpawn){
   auto actor=prepared.actors[0];actor.model=_enemies.models.size();_enemies.models.push_back(prepared.models[0]);_enemies.actors.push_back(actor);_campaignRandom=random;s.controlled=true;
  }
  if(actions&kKeeperOpen){
   s.opening=true;s.frame=0;if(_sound)_sound->roomCue(32);
   posePlayerWithNormals(s.closed.mesh,s.closed.bones,&s.motions[1],0,s.closedPose,s.closedNormals,_status);
  }
  if(actions&kKeeperRelease){
   for(auto &a:_enemies.actors){
    if(a.persistentId==519){a.controller=1;a.requestedParameter=1;a.motion=a.walkMotion;a.frame=0;a.secondaryWeight=0;a.pursuitInitialized=false;a.activationFlags|=0x80000000U;poseEnemy(_enemies.models[a.model],a,_status);rememberZombieAwareness(a,_progress);}
    if(a.persistentId==520)a.activationFlags|=0x100;
   }s.controlled=false;s.entering=true;
  }
  if(actions&kKeeperReward)_events[7].enabled=true;
  if(actions&kKeeperFinish){s.controlled=false;for(const auto &a:_enemies.actors)if(a.persistentId==519)debug("HD Keeper room: actor519(%.3f,%.3f,%.3f) controller%u frame%.3f entry%u",a.position.x(),a.position.y(),a.position.z(),a.controller,a.frame,s.entering);debug("HD Keeper room: event101 complete; original clip1,61/1/70/10 clocks, actors519/520, AEV7 reward");}
  s.event=next;changed=true;
 }
 return changed;
}
bool ProbeEngine::updateKeeperActor(uint index,uint32 elapsed){
 if(_customRoom || _stage!=1 || _room!=14 || !_keeper.loaded || index>=_enemies.actors.size())return false;
 auto &actor=_enemies.actors[index];
 // The source explicitly publishes primary1/sub1 at counter70. Native
 // ordinary pursuit is withheld before that handoff; no cupboard controller
 // is substituted for source setting7's primary1/sub2.
 if(actor.persistentId!=519)return false;
 if(_keeper.controlled)return true;
 if(!_keeper.entering)return false;
 if(!actor.health || actor.combatPhase || actor.recoiling){_keeper.entering=false;return false;}
 // This original spawn begins behind the closet threshold, outside the
 // route graph's ordinary floor anchors. Use the existing translated
 // one-sided source finite-face query until event101 observes AEV1 exit.
 // No barrier is erased and the actor follows its actual authored gait roots.
 auto next=actor;auto random=_campaignRandom;Math::Vector3d delta,position;
 const auto &model=_enemies.models[actor.model];
 const Math::Vector3d eye(0,100,0);
 const bool visible=roomSegmentClear(_collisionMesh,actor.position+eye,_playerPosition+eye);
 if(!advanceOpeningZombie(next,model,_playerPosition,_playerPosition,visible,_progress.health!=0,elapsed,random,delta) ||
    !cupboardEntryMove(_collisionMesh,actor.position,delta,20*actor.scale,position))return true;
 next.position=position;if(!poseEnemy(model,next,_status))return true;
 if(next.controller==11)beginFrontCapture(index,next);
 applyEnemyHandContact(actor,next,random);actor=next;_campaignRandom=random;
 if(!keeperContains(_events[1],actor.position)){
  _keeper.entering=false;debug("HD Keeper room: original AEV1 exit at(%.3f,%.3f,%.3f), source gait%u and ordinary navigation handoff",actor.position.x(),actor.position.y(),actor.position.z(),actor.walkMotion);
 }
 return true;
}
void ProbeEngine::drawKeeperRoom(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_customRoom || _stage!=1 || _room!=14 || !_keeper.loaded)return;
 RoomDiffuseLighting lighting;if(!prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,0x13,lighting,_status))return;
 const auto &s=_keeper;const auto &model=s.staticOpen ? s.open:s.closed;const auto &pose=s.staticOpen ? s.openPose:s.closedPose;const auto &normals=s.staticOpen ? s.openNormals:s.closedNormals;
 const bool cached=_staticRaster.enabled;_staticRaster.enabled=cached && !s.opening && !(s.rattlePhase && s.frame<s.motions[0].frames-1);
 _staticRaster.draw(screen,model.mesh,projection,s.position,0,depth,&model.materials,&model.textures,&pose,&flash,&normals,nullptr,0,&lighting);_staticRaster.enabled=cached;
}
} }
