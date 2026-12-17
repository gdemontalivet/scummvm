/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::corpsePositionGuard(const Math::Vector3d &position,bool &guard){
 if((_stage==1 && _room==7) || (_stage==2 && (_room==2 || _room==15))){guard=true;return true;}
 if(!_roomCollision)return false;
 const auto config=sourceCollisionLineConfig();CollisionPreparedLine line;
 if(!prepareCollisionLine(position+Math::Vector3d(0,50,0),position-Math::Vector3d(0,1000,0),false,false,config,line))return false;
 CollisionExtendedQuery query;query.shape=&line;query.filter.options=15;query.filter.groupMask=query.filter.bucketMask=1;query.filter.triangleMask=0x8100;
 CollisionLineSceneResult selected;uint32 returned=0;
 if(!queryCollisionLineScene(_roomCollision->lineScene,query,config.padding,nullptr,selected,returned))return false;
 guard=selected.contact.selected.hit && (selected.contact.selected.category&(1U<<14));return true;
}
bool ProbeEngine::rememberCorpseDeath(ProgressState &progress,CampaignRandom &random,const EnemyActor &actor,const EnemyModel &model){
 if(actor.health || actor.persistentId>=1024 || !progress.campaign.get(2,actor.persistentId))return true;
 if(progress.zombieBurned(actor.persistentId) || progress.zombieHeadDestroyed(actor.persistentId) || crimsonZombieModel(model.name)){
  finishCorpse(progress.corpses,actor.persistentId);return true;
 }
 if(!ordinaryZombieProfile(_stage,_room,actor.persistentId,model.name))return true;
 if(findCorpse(progress.corpses,actor.persistentId)){refreshCorpse(progress.corpses,actor.persistentId,actor.position,actor.yaw,actor.activationFlags|0x8000);return true;}
 if(actor.source>=_enemySpawns.spawns.size())return false;
 bool guard;if(!corpsePositionGuard(actor.position,guard)){_status="Original corpse-position collision query unavailable";return false;}
 if(!armCorpse(progress.corpses,actor.persistentId,actor.position,actor.yaw,_enemySpawns.spawns[actor.source].type,actor.activationFlags,guard,random))return false;
 const auto *record=findCorpse(progress.corpses,actor.persistentId);
 debug("HD corpse deadline: actor%u clock%.2f rank%u due%.2f flags%x; source room-return lookup",actor.persistentId,progress.corpses.clock,progress.corpses.rank,record->deadline,record->flags);return true;
}
bool ProbeEngine::updateCorpseMemory(uint32 elapsed){
 if(!elapsed || _customRoom || !_roomMode || !_progress.health || _paused || _focusPaused || _gameMenuOpen || _gameOver.active ||
    _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active() ||
    residenceBathBusy() || kitchenBusy() || keeperBusy() || armorBusy() || shotgunBusy() || _hallReturnPending || _medicalAftermathPending || _medicalConversationPending || graveyardOpening() || specimenBusy() || yawnBusy() || roofedPassageBusy() || armoryBusy() || galleryBusy() || crestTombsBusy() || windGateBusy() || tigerBusy() || greenhouseBusy() || artRoomBusy() ||
    diningStatueBusy() || darkRoomBusy() || fireplaceBusy() || pianoBusy() || diningClockBusy() || _searchedPickup>=0)return false;
 // The persistent source gameplay clock advances in admitted gameplay only.
 // Never include time spent in another process, a menu or offline save.
 _progress.corpses.clock+=float(elapsed)*.03f;bool changed=false;
 for(const auto &actor:_enemies.actors){
  if(actor.health || actor.model>=_enemies.models.size() || actor.persistentId>=1024 || !_progress.campaign.get(2,actor.persistentId))continue;
  const auto &model=_enemies.models[actor.model];
  if(_progress.zombieBurned(actor.persistentId) || _progress.zombieHeadDestroyed(actor.persistentId) || crimsonZombieModel(model.name)){
   if(const auto *record=findCorpse(_progress.corpses,actor.persistentId))if(record->deadline){finishCorpse(_progress.corpses,actor.persistentId);changed=true;}continue;
  }
  if(!ordinaryZombieProfile(_stage,_room,actor.persistentId,model.name))continue;
  if(findCorpse(_progress.corpses,actor.persistentId)){
   refreshCorpse(_progress.corpses,actor.persistentId,actor.position,actor.yaw,actor.activationFlags|0x8000);continue;
  }
  // Legacy saves predate the manager. Adopt an eligible loaded body once;
  // the historical death time and RNG draws cannot be recovered offline.
  if(rememberCorpseDeath(_progress,_campaignRandom,actor,model))changed=true;
 }
 return changed;
}
bool ProbeEngine::updateRevivedZombie(uint index,uint32 elapsed){
 if(index>=_enemies.actors.size())return false;
 auto &actor=_enemies.actors[index];if(!actor.revivedProne || !actor.frozen || !actor.health || actor.model>=_enemies.models.size())return false;
 if(!actor.corpseWakeInitialized){_campaignRandom.nextByte();actor.corpseWakeInitialized=true;return true;}
 static const float distance[]={50,100,200,300,400,500,600,700,800,900,1000,1100,1200,1300,1400,1500};
 const float radius=distance[actor.activationFlags&15];
 if((_playerPosition-actor.position).getSquareMagnitude()<radius*radius)actor.corpseWakeLatched=true;
 if(!actor.corpseWakeLatched)return true;
 for(uint n=0;n<_enemies.actors.size();++n){const auto &other=_enemies.actors[n];if(n==index || !other.health || other.model>=_enemies.models.size() ||
     other.frozen || other.combatPhase || other.controller==7)continue;
  const auto &name=_enemies.models[other.model].name;
  if((ordinaryZombieModel(name) || crimsonZombieModel(name)) && (other.position-actor.position).getSquareMagnitude()<=62500){actor.corpseWakeLatched=false;return true;}
 }
 auto next=actor;
 if(startZombieWake(next,_enemies.models[actor.model].motions) && poseEnemy(_enemies.models[actor.model],next,_status)){
  if(next.physicalBody.bound)next.physicalBody.enter(OrdinaryZombieBody::kRecovering);
  // Original5EF930/4EB4D0 clears dormancy in BOTH owners. The saved
  // deadline remains due, so later room visits construct a standing Crimson.
  next.activationFlags&=~0x2000;next.revivedProne=false;next.corpseWakeLatched=false;
  for(auto &record:_progress.corpses.records)if(record.id==next.persistentId)record.flags&=~0x2000;
  actor=next;
  debug("HD corpse revival: actor%u original proximity released Crimson get-up118",actor.persistentId);
 }
 return true;
}
} }
