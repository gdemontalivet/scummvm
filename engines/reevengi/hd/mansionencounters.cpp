/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/opening.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::updateMansionEncounters(uint32 elapsed) {
 if(!elapsed || _customRoom || _stage!=1 || _room!=9 || !_bathroomAmbush.loaded)return false;
 const float units=MIN<uint32>(elapsed,100)*.03f;
 if(_bathroomAmbush.phase==1){
  _bathroomAmbush.wait-=units;if(_bathroomAmbush.wait>0)return false;
  // Event105 phase1: noticed, original ROOM cue32, ido080 motion1.
  // Remove the baked closed leaf once; moving poses render in the live pass.
  const auto previous=_roomGeometry;
  if(!poseRoomDoorGeometry(_roomGeometry,80,1,0,true,_status) || !loadBackground(_cameraIndex)){
   _roomGeometry=previous;return false;
  }
  for(auto &actor:_enemies.actors)if(actor.persistentId==132)actor.activationFlags|=0x80000000U;
  _bathroomAmbush.control.flags|=0x80000000U;
  if(_sound && _sound->roomCue(0x20))++_bathroomAmbush.cues;
  _bathroomAmbush.phase=2;_bathroomAmbush.wait=1;
  debug("HD bathroom ambush: original ido080 motion1 and ROOM cue32; actor132 noticed");return true;
 }
 if(_bathroomAmbush.phase==2){
  _bathroomAmbush.wait-=units;
  for(const auto &object:_roomGeometry.objects)if(object.doorSource && object.door.model==80){
   const float end=object.doorMotions[1].frames-1,frame=MIN(end,object.doorFrame+units);
   const auto previous=_roomGeometry;
   if(!poseRoomDoorGeometry(_roomGeometry,80,1,frame,frame<end,_status))return false;
   if(frame>=end){
    if(!loadBackground(_cameraIndex)){_roomGeometry=previous;return false;}
    if(_bathroomAmbush.wait<=0){
     if(!_roomCollision || !setBathroomAmbushCollision(_bathroomAmbush,*_roomCollision,false))return false;
     _doors[3].enabled=true;_bathroomAmbush.phase=3;
     debug("HD bathroom ambush: open/close swing finished at59; original2_no collision and ADR3 restored");
    }
   }
   return true;
  }
  return false;
 }
 if(_bathroomAmbush.phase || !_progress.health || !_progress.campaign.get(1,37) ||
    _progress.campaign.get(1,36) || _progress.campaign.get(2,132) || _progress.campaign.get(3,69))return false;
 // Event103 waits for operation1/no12, not AEV array index12. Source
 // helper5f8490 is SBC removal; it does not lock player input or the camera.
 bool contact=false;
 for(const auto &event:_events)if(event.type==1 && event.number==12 && insideAutomaticEvent(event,_playerPosition))contact=true;
 if(!contact || _doors.size()<=3 || !_roomCollision)return false;
 ProgressState next=_progress;next.campaign.set(1,36);
 EnemyScene scene;CampaignRandom random=_campaignRandom;
 const uint pattern=next.supplyDifficulty==0 || next.supplyDifficulty==3 ? 17:1;
 if(!prepareEnemies(1,9,_enemySpawns,next,scene,random,pattern) || scene.actors.size()!=1 || scene.actors[0].persistentId!=132 || scene.actors[0].controller!=8)return false;
 // Preflight all door/backdrop resources before publishing the event flag,
 // actor, ADR disable, RNG or auxiliary swap. Failed retries keep the gate.
 const auto previous=_roomGeometry;
 const bool ready=poseRoomDoorGeometry(_roomGeometry,80,1,0,true,_status) && loadBackground(_cameraIndex);
 _roomGeometry=previous;if(!loadBackground(_cameraIndex) || !ready)return false;
 if(!setBathroomAmbushCollision(_bathroomAmbush,*_roomCollision,true))return false;
 _enemies=scene;_campaignRandom=random;_progress=next;_doors[3].enabled=false;
 _bathroomAmbush.control=CupboardState();_bathroomAmbush.control.flags=scene.actors[0].activationFlags;
 _bathroomAmbush.entry=true;_bathroomAmbush.phase=1;_bathroomAmbush.wait=1;
 debug("HD bathroom ambush: contact12, EMS%u actor132 primary8/1, bank1/36, original2_em collision/ADR3 disabled",pattern);
 return true;
}
bool ProbeEngine::updateBathroomAmbushActor(uint index,uint32 elapsed){
 if(!_bathroomAmbush.loaded || !_bathroomAmbush.entry || _stage!=1 || _room!=9 || index>=_enemies.actors.size())return false;
 auto &actor=_enemies.actors[index];if(actor.persistentId!=132)return false;
 if(!actor.health || actor.combatPhase || actor.recoiling){_bathroomAmbush.entry=false;return false;}
 auto next=actor;auto control=_bathroomAmbush.control;control.flags|=actor.activationFlags;Math::Vector3d delta,position;
 const auto &model=_enemies.models[actor.model];const auto &mesh=_bathroomAmbush.enemyCollision[_bathroomAmbush.phase<3 ? 1:0];
 if(control.primary!=8){
  CampaignRandom random=_campaignRandom;
  const bool visible=roomSegmentClear(mesh,actor.position+Math::Vector3d(0,100,0),_playerPosition+Math::Vector3d(0,100,0));
  if(!advanceOpeningZombie(next,model,_playerPosition,_playerPosition,visible,_progress.health!=0,elapsed,random,delta) || !cupboardEntryMove(mesh,actor.position,delta,20*actor.scale,position))return true;
  next.position=position;if(!poseEnemy(model,next,_status))return true;
  applyEnemyHandContact(actor,next,random);actor=next;_campaignRandom=random;
  _bathroomAmbush.entry=next.controller==11 && next.requestedParameter==2;return true;
 }
 if(!advanceCupboardActor(control,next,model,elapsed,delta) || !cupboardEntryMove(mesh,actor.position,delta,20*actor.scale,position))return true;
 next.position=position;if(!poseEnemy(model,next,_status))return true;
 actor=next;_bathroomAmbush.control=control;_bathroomAmbush.entry=control.primary==8 || (next.controller==11 && next.requestedParameter==2);
 return true;
}
} }
