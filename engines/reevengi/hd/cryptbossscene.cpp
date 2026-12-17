/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::interactCryptCoffin() {
 if(_customRoom || !_graveyard.loaded || !_graveyard.tomb.opened || graveyardOpening() || cryptMaskCount(_progress)!=4 || _events.size()!=30)return false;
 if(!_progress.campaign.get(2,166)){
  if(_graveyard.bossPhase || !insideAutomaticEvent(_events[17],_playerPosition))return false;
  if(!beginCryptBoss()){_notice="Cannot begin the crypt encounter: "+_status;_noticeUntil=_system->getMillis()+4000;}return true;
 }
 if(_progress.campaign.get(3,107)){
  if(!canReachEvent(_events[22],_playerPosition,_playerYaw))return false;
  const auto *message=findMessageById(_roomMessages,16);if(message)showMessage(message->text);return true;
 }
 if(!canReachEvent(_events[19],_playerPosition,_playerYaw))return false;
 const auto *message=findMessageById(_roomMessages,14);if(message && showMessage(message->text,true))_graveyard.bossRewardQuestion=true;return true;
}
bool ProbeEngine::cryptBossDialog(bool accept) {
 if(!_graveyard.bossRewardQuestion)return false;
 if(accept && _dialogPage+1<_dialogPages.size())return false;
 _graveyard.bossRewardQuestion=false;_dialogPages.clear();_dialogPage=0;
 if(!accept || !_graveyard.loaded || !_progress.campaign.get(2,166) || _progress.campaign.get(3,107) || !canReachEvent(_events[19],_playerPosition,_playerYaw))return true;
 if(!_roomCollision || !setCryptGate(_graveyard,_collisionMesh,*_roomCollision,false,_status))return true;
 _progress.campaign.set(4,85);
 for(uint p=0;p<_pickups.size();++p)if(_pickups[p].item==53){
  const auto *name=itemMessage(53),*description=findMessageById(_roomMessages,13);
  if(name && description && showMessage(description->text+"<PAGE>Take the "+name->text+"?")){_pendingPickup=true;_pendingWorldPickup=p;_pendingUseItem=0;}
  return true;
 }
 return true;
}
bool ProbeEngine::beginCryptBoss() {
 if(_customRoom || !_graveyard.loaded || cryptMaskCount(_progress)!=4 || _progress.campaign.get(2,166) || _graveyard.bossPhase || !_progress.health || _events.size()!=30 || !insideAutomaticEvent(_events[17],_playerPosition))return false;
 EnemyScene scene;auto random=_campaignRandom;
 if(!prepareEnemies(1,11,_enemySpawns,_progress,scene,random,16) || scene.actors.size()!=1 || scene.models.size()!=1 || scene.models[0].name!="em1b" || scene.actors[0].persistentId!=166){_status="Original crypt boss pattern16 differs";return false;}
 auto &actor=scene.actors[0];const auto &model=scene.models[0];
 if(model.motions.size()<=117 || !model.motions[110].frames || !model.motions[117].frames){_status="Original crypt boss emergence motions are absent";return false;}
 const Math::Vector3d player(-666,0,-3990);float floor;
 if(!floorHeight(_collisionMesh,player.x(),player.z(),0,40,40,floor) || fabsf(floor)>.01f){_status="Original crypt encounter handoff has no floor";return false;}
 actor.motion=117;actor.frame=0;actor.controller=1;actor.position=Math::Vector3d(-74.026f,0,-4195.371094f);actor.yaw=-1.753008842f;
 if(!poseEnemy(model,actor,_status) || !loadBackground(20))return false;
 if(!_roomCollision || !setCryptGate(_graveyard,_collisionMesh,*_roomCollision,true,_status))return false;
 _enemies=scene;_campaignRandom=random;_graveyard.bossPhase=1;_graveyard.bossFrame=0;_progress.campaign.set(4,85,false);_events[17].enabled=false;
 _playerPosition=player;_playerYaw=-1.029744267f;_motionIndex=0;_motionFrame=0;_playerDamage=PlayerDamageState();
 _knife=KnifeState();_knifeInput=KnifeInput();_handgun=HandgunState();_handgunReload=false;memset(_keys,0,sizeof(_keys));_running=false;_cameraPan.reset();updatePose();
 _sound->zombieCue(0,0xac,(actor.position-player).length(),true);
 debug("HD crypt boss: original family34/type11/pattern16/identity166/em1b; emergence started, no reward");return true;
}
bool ProbeEngine::updateCryptBoss(uint32 elapsed) {
 if(!_graveyard.loaded || !_roomMode || _customRoom || !elapsed || _paused || _focusPaused || _gameMenuOpen || _gameOver.active || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active())return false;
 if(!_graveyard.bossPhase && cryptMaskCount(_progress)==4 && !_progress.campaign.get(2,166) && _events.size()==30 && insideAutomaticEvent(_events[17],_playerPosition))return beginCryptBoss();
 if(_progress.campaign.get(2,166)){
  if(_graveyard.bossPhase!=3)return false;
  _graveyard.bossPhase=4;configureCryptMaskEvents(_events,_progress,_status);
  debug("HD crypt boss: source enemy166 defeated; Stone & Metal Object offered, not collected");return true;
 }
 if(!_graveyard.bossBusy() || _enemies.actors.size()!=1)return false;
 auto &actor=_enemies.actors[0];const auto &model=_enemies.models[actor.model];
 const float units=MIN<uint32>(elapsed,100)*.03f;
 _graveyard.bossFrame+=units;
 if(_graveyard.bossPhase==1){
  actor.frame=MIN<float>(_graveyard.bossFrame*.8f,model.motions[117].frames-1);
  if(_graveyard.bossFrame>=55){_graveyard.bossPhase=2;_graveyard.bossFrame=0;actor.motion=110;actor.frame=0;actor.position=Math::Vector3d(-212,12,-4219.9f);actor.yaw=-1.40970242f;loadBackground(20);_sound->zombieCue(0,0xac,(actor.position-_playerPosition).length(),true);}
 }else{
  actor.frame=MIN<float>(_graveyard.bossFrame,model.motions[110].frames-1);
  if(_graveyard.bossFrame>=60){
   _graveyard.bossPhase=3;_graveyard.bossFrame=0;actor.position=Math::Vector3d(-73,0,-4160.237305f);actor.yaw=-1.343903542f;actor.motion=111;actor.frame=0;actor.controller=1;actor.pursuitInitialized=false;actor.activationFlags|=0x80000000U;
   loadBackground(11);_cameraPan.reset();debug("HD crypt boss: emergence complete; live pursuit, weapon contacts and exit lock enabled");
  }
 }
 return poseEnemy(model,actor,_status);
}
void ProbeEngine::skipCryptBoss() {
 for(uint i=0;i<50 && _graveyard.bossBusy();++i)updateCryptBoss(100);
}
} }
