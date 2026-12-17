/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/backdrop.h"
#include "engines/reevengi/hd/opening.h"
#include "common/config-manager.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
class HallWindowRuntimeHost:public HallWindowHost,public HallWindowEventHost {
 ProbeEngine &e;EnemyScene *prepared;CampaignRandom *preparedRandom;
 EnemyActor *actor(uint slot){const uint id=slot ? 20:523;for(auto &a:e._enemies.actors)if(a.persistentId==id)return &a;return nullptr;}
public:
 HallWindowRuntimeHost(ProbeEngine &engine,EnemyScene *scene=nullptr,CampaignRandom *rng=nullptr):e(engine),prepared(scene),preparedRandom(rng){}
 uint32 nextRandom()override{return e._campaignRandom.next();}
 bool contact(uint n)override{
  if(n<32 && (e._hallWindows.modes&(1U<<n)))return true;
  for(const auto &area:e._events)if(area.type==1 && area.number==n && insideAutomaticEvent(area,e._playerPosition))return true;
  return false;
 }
 void request(uint event)override{queue(event,0);}
 void finish()override{}
 uint identity(uint slot)override{return slot ? 523:20;}
 bool defeated(uint id)override{return e._progress.campaign.get(2,id);}
 void flag(uint bank,uint bit)override{e._progress.campaign.set(bank,bit);}
 void barrier(uint slot,bool enabled)override{if(slot<e._doors.size())e._doors[slot].enabled=enabled;}
 void spawn(uint pattern,uint slot)override{
  assert(prepared && preparedRandom && prepared->actors.size()==1 && prepared->models.size()==1);
  auto next=prepared->actors[0];next.model=e._enemies.models.size();
  e._enemies.models.push_back(prepared->models[0]);e._enemies.actors.push_back(next);e._campaignRandom=*preparedRandom;
  e._hallWindows.entry[slot]=CupboardState();e._hallWindows.entry[slot].flags=next.activationFlags;e._hallWindows.emerging[slot]=true;++e._hallWindows.spawned;
  debug("HD hallway ambush: source EMS%u/global%u spawned at(%.2f,%.2f,%.2f), primary8/1",pattern,next.persistentId,next.position.x(),next.position.y(),next.position.z());
 }
 void scenery(uint index,bool enabled)override{
  if(index>=5)return;
  if(enabled)e._hallWindows.auxiliaryMask|=1U<<index;else e._hallWindows.auxiliaryMask&=~(1U<<index);
  buildHallWindowCollision(e._hallWindows,e._collisionMesh);
 }
 void signal(uint slot,uint32 mask)override{if(auto *a=actor(slot))a->activationFlags|=mask;e._hallWindows.entry[slot].flags|=mask;}
 void protection(uint slot,float units)override{if(auto *a=actor(slot))a->hitInvulnerability=units;}
 void mode(uint bit,bool enabled)override{if(enabled)e._hallWindows.modes|=1U<<bit;else e._hallWindows.modes&=~(1U<<bit);}
 void silence()override{if(e._sound)e._sound->hallMusicSilence(false);}
 void fadeOut()override{if(e._sound)e._sound->hallMusicSilence(true);}
 void voice(uint slot,uint cue)override{sound(slot,cue);}
 void sound(uint slot,uint cue)override{if(e._sound && e._sound->roomCue(cue))++e._hallWindows.cues;}
 void motion(uint slot,uint clip)override{
  const auto previous=e._roomGeometry;
  if(poseRoomDoorGeometry(e._roomGeometry,slot ? 104:82,clip,0,true,e._status) && e.loadBackground(e._cameraIndex))e._hallWindows.moving[slot]=true;
  else {e._roomGeometry=previous;warning("HD hallway ambush door: %s",e._status.c_str());}
 }
 bool ready(uint slot)override{return !e._hallWindows.moving[slot];}
 void queue(uint event,uint parameter)override{
  // Each source gate owns one entry/rattle; sound children may overlap it.
  if(event<114)for(const auto &task:e._hallWindows.tasks)if(!task.finished && task.event==event)return;
  if(e._hallWindows.tasks.size()+e._hallWindows.pending.size()>=16)return;
  HallWindowEvent next;next.event=event;next.parameter=parameter;e._hallWindows.pending.push_back(next);
 }
};
bool ProbeEngine::updateHallWindows(uint32 elapsed){
 if(!elapsed || _customRoom || _stage!=2 || _room!=4 || !_hallWindows.loaded || !_progress.health)return false;
 const float units=MIN<uint32>(elapsed,100)*.03f;bool changed=false;
 for(uint slot=0;slot<2;++slot)if(_hallWindows.moving[slot]){
  for(const auto &object:_roomGeometry.objects)if(object.doorSource && object.door.model==(slot ? 104U:82U)){
   const float end=object.doorMotions[object.doorMotion].frames-1,frame=MIN(end,object.doorFrame+units);const uint motion=object.doorMotion;
   const auto previous=_roomGeometry;
   if(!poseRoomDoorGeometry(_roomGeometry,slot ? 104:82,motion,frame,frame<end,_status))break;
   if(frame>=end){if(!loadBackground(_cameraIndex)){_roomGeometry=previous;break;}_hallWindows.moving[slot]=false;}
   changed=true;break;
  }
 }
 _hallWindows.taskClock+=units;
 while(_hallWindows.taskClock>=1){_hallWindows.taskClock-=1;
 HallWindowRuntimeHost gateHost(*this);
 for(uint n=0;n<2;++n)if(_hallWindows.gateEnabled[n] && !_hallWindows.gates[n].finished){
  auto &gate=_hallWindows.gates[n];if(gate.waiting)advanceHallWindowWait(gate,1);if(!gate.waiting)advanceHallWindowGate(gate,gateHost);changed=true;
 }
 for(uint n=0;n<_hallWindows.tasks.size();++n){
  auto task=_hallWindows.tasks[n];if(task.finished)continue;
  if(task.waiting)advanceHallWindowWait(task,1);
  if(task.waiting){_hallWindows.tasks[n]=task;continue;}
  EnemyScene prepared;CampaignRandom random=_campaignRandom;
  const bool entry=task.event==104 || task.event==105 || task.event==109 || task.event==110;
  if(!task.phase){
   // Preflight assets before publishing the original flags, door disable or
   // RNG changes. Missing-resource retries leave the queued event intact.
   if(entry){
    const uint pattern=task.event==104 ? 28:task.event==105 ? 30:31,id=task.event<109 ? 523:20;
    bool present=false;for(const auto &a:_enemies.actors)present|=a.persistentId==id;
    if(present){task.finished=true;_hallWindows.tasks[n]=task;continue;}
    if(_enemies.actors.size()>=8 || !prepareEnemies(2,4,_enemySpawns,_progress,prepared,random,pattern) || prepared.actors.size()!=1 || prepared.models.size()!=1 || prepared.actors[0].persistentId!=id)continue;
   }
   if(task.event<114 && task.event!=106 && task.event!=111){
    Graphics::Surface backdrop;Common::Array<float> depth;CutScreenParams params;
    const bool ok=loadSceneBackdrop(ConfMan.getPath("path"),2,4,_cameraIndex,backdrop,depth,params,_status);backdrop.free();if(!ok)continue;
   }
  }
  HallWindowRuntimeHost host(*this,&prepared,&random);
  if(advanceHallWindowEvent(task,host)){_hallWindows.tasks[n]=task;changed=true;}
 }
 for(int n=int(_hallWindows.tasks.size())-1;n>=0;--n)if(_hallWindows.tasks[n].finished)_hallWindows.tasks.remove_at(n);
 for(const auto &task:_hallWindows.pending)_hallWindows.tasks.push_back(task);_hallWindows.pending.clear();
 }
 return changed;
}
bool ProbeEngine::updateHallWindowActor(uint index,uint32 elapsed){
 if(!_hallWindows.loaded || _customRoom || _stage!=2 || _room!=4 || index>=_enemies.actors.size())return false;
 auto &actor=_enemies.actors[index];const int slot=actor.persistentId==523 ? 0:actor.persistentId==20 ? 1:-1;
 if(slot<0 || !_hallWindows.emerging[slot])return false;
 if(!actor.health || actor.combatPhase || actor.recoiling){_hallWindows.emerging[slot]=false;return false;}
 auto next=actor;auto control=_hallWindows.entry[slot];control.flags|=actor.activationFlags;Math::Vector3d delta,position;
 const auto &model=_enemies.models[actor.model];
 if(control.primary!=8){
  CampaignRandom random=_campaignRandom;
  const bool visible=roomSegmentClear(_collisionMesh,actor.position+Math::Vector3d(0,100,0),_playerPosition+Math::Vector3d(0,100,0));
  if(!advanceOpeningZombie(next,model,_playerPosition,_playerPosition,visible,_progress.health!=0,elapsed,random,delta) || !cupboardEntryMove(_collisionMesh,actor.position,delta,20*actor.scale,position))return true;
  next.position=position;if(!poseEnemy(model,next,_status))return true;
  applyEnemyHandContact(actor,next,random);actor=next;_campaignRandom=random;
  _hallWindows.emerging[slot]=next.controller==11 && next.requestedParameter==2;return true;
 }
 if(!advanceCupboardActor(control,next,model,elapsed,delta) || !cupboardEntryMove(_collisionMesh,actor.position,delta,20*actor.scale,position))return true;
 next.position=position;if(!poseEnemy(model,next,_status))return true;
 actor=next;_hallWindows.entry[slot]=control;_hallWindows.emerging[slot]=control.primary==8 || (next.controller==11 && next.requestedParameter==2);
 return true;
}
} }
