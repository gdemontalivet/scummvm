/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/corpseburn.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
namespace {
int fireAssets(const Common::Array<CorpseFireAssets> &assets,const Common::String &name){
 for(uint i=0;i<assets.size();++i)if(assets[i].model==name)return i;return -1;
}
bool supportedCorpse(const EnemyActor &actor,const EnemyModel &model,const ProgressState &progress){
 if(actor.persistentId>=1024 || progress.zombieBurned(actor.persistentId) ||
    (!ordinaryZombieModel(model.name) && !crimsonZombieModel(model.name)))return false;
 //69aab0 requires +16d4==0 (unburned), not a combat-hit marker.
 // Native burned identity is its retained nonzero/spent equivalent. Authored
 // dead bodies remain eligible; ignition itself sets the defeated bank bit.
 return actor.health ? (actor.combatPhase==1 || actor.combatPhase==2) && !actor.frozen && !actor.waking :
  actor.combatPhase==1 || actor.combatPhase==3;
}
}
float ProbeEngine::corpseBurnShade(const EnemyActor &actor) const{
 for(const auto &body:_burningBodies)if(body.id==actor.persistentId && body.source==actor.source)
  return CLIP(1.f-MAX(0.f,body.frame-90)*0.007843137718737125f,0.f,1.f);
 return 1;
}
int ProbeEngine::currentCorpseBurnTarget() const{
 if(_customRoom || !_progress.health || _playerDamage.reaction>=0 || _capture.active() || corpseBurnBusy() ||
    keeperBusy() || artRoomBusy() || yawnBusy() || roofedPassageBusy() || specimenBusy() || _doorTransition.active())return -1;
 // Original69aab0 visits living prone first, intact defeated bodies second,
 // then its fallback also admits headless defeated bodies.
 for(uint pass=0;pass<3;++pass)for(uint i=0;i<_enemies.actors.size();++i){
  const auto &actor=_enemies.actors[i];if(actor.model>=_enemies.models.size() || !supportedCorpse(actor,_enemies.models[actor.model],_progress))continue;
  if(pass==0 ? !actor.health : actor.health || (pass==1 && actor.headDestroyed))continue;
  if(!corpseBurnContains(_playerPosition,_playerYaw,actor.position,actor.yaw))continue;
  if(pass && !roomSegmentClear(_collisionMesh,_playerPosition+Math::Vector3d(0,30,0),actor.position+Math::Vector3d(0,30,0)))continue;
  return i;
 }
 return -1;
}
bool ProbeEngine::loadCorpseBurnAssets(uint index){
 if(index>=_enemies.actors.size() || _enemies.actors[index].model>=_enemies.models.size())return false;
 for(uint clip:{1U,2U,63U})if(clip>=_motions.size() || !_motions[clip].frames){_status="Original canteen action motion is absent";return false;}
 const auto &model=_enemies.models[_enemies.actors[index].model];
 const bool needsFire=fireAssets(_corpseFireAssets,model.name)<0;
 CorpseFireAssets fire;if(needsFire && !loadCorpseFire(ConfMan.getPath("path"),model.name,fire,_status))return false;
 if(_burnPlayerCharacter!=_playerCharacter){
  Common::File file;ArcIndex arc;const auto name=Common::String::format("pl%02u",_playerCharacter);
  SceneActorModel player,canteen;Common::Array<Math::Vector3d> rest,normals;
  Common::Array<uint> groups;for(uint group:{0U,10U,35U})groups.push_back(group);
  if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/pl/"+name+".arc"))) || !arc.load(file,_status) ||
    !loadSceneActorModel(file,arc,"model\\pl\\"+name+"\\"+name,player,_status,&groups) ||
    !loadSceneActorModel(file,arc,"model\\wep\\lh05\\lh05",canteen,_status) ||
    !posePlayerWithNormals(canteen.mesh,canteen.bones,nullptr,0,rest,normals,_status))return false;
  uint hands=0;for(const auto &bone:player.bones)hands+=bone.animationId==14;
  if(hands!=1 || player.bones.size()!=_bones.size()){_status="Original canteen hand binding is ambiguous";return false;}
  _burnPlayerModel=player;_burnCanteenModel=canteen;_burnCanteenRest=rest;_burnCanteenNormals=normals;_burnPlayerCharacter=_playerCharacter;
 }
 if(needsFire)_corpseFireAssets.push_back(fire);
 return true;
}
bool ProbeEngine::useFuelCanteen(){
 if(!_inventoryOpen || _progress.inventory.count(27)!=1 || corpseBurnBusy())return false;
 if(!_progress.fuelCanteenCharges){_inventoryNotice="The Fuel Canteen is empty.";return false;}
 const int target=currentCorpseBurnTarget();if(target<0){_inventoryNotice="This item cannot be used here.";return false;}
 if(_progress.personalItem!=77 && !_progress.inventory.count(77)){_inventoryNotice="You need a Lighter to burn the body.";return false;}
 if(!loadCorpseBurnAssets(target)){_inventoryNotice="Cannot use the Fuel Canteen: "+_status;return false;}
 const auto &actor=_enemies.actors[target];CorpseBurnAction action;action.phase=1;action.id=actor.persistentId;action.source=actor.source;action.living=actor.health!=0;
 _corpseBurn=action;_inventoryOpen=false;_inventoryMenu=_inventoryHeader=_combineSource=-1;_inventoryNotice.clear();
 _motionBlend=LocomotionBlend();_motionIndex=1;_motionFrame=0;_animate=true;
 memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_running=false;_handgunReload=false;_knife=KnifeState();_handgun=HandgunState();
 updatePose();
 debug("HD corpse burn: selected original enemy%u/source%u, common1, held LH05/group35, %s",action.id,action.source,action.living ? "living prone wake/abort":"defeated body");return true;
}
bool ProbeEngine::updateCorpseBurn(uint32 elapsed){
 if(!elapsed || _paused || _focusPaused || _gameMenuOpen || _gameOver.active || !_roomMode || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || _saveMenuMode!=kSaveMenuNone || !_dialogPages.empty() || _doorTransition.active())return false;
 const float units=MIN<uint32>(elapsed,100)*.03f;bool changed=false;
 for(auto &body:_burningBodies){
  for(const auto &actor:_enemies.actors)if(actor.persistentId==body.id && actor.source==body.source && actor.model<_enemies.models.size()){
   const auto &model=_enemies.models[actor.model];const int assets=fireAssets(_corpseFireAssets,model.name);if(assets<0)continue;
   const float previous=body.frame;body.frame=MIN(255.f,body.frame+units);
   if(previous<90 && body.frame>=90 && _sound)_sound->corpseBurnCue();
   //5f0620's four actual effect23 requests. Each bounded instance emits
   // one particle per original layer, rather than inventing a full generator
   // scheduler. External attachment composition/velocity/light remain pending.
   const uint thresholds[]={90,108,128,148};
   for(uint burst=0;burst<4;++burst){
    if(!(body.effects&(1U<<burst))){
     if(body.frame<thresholds[burst])continue;
     body.effects|=1U<<burst;
     if(updateCorpseFire(_corpseFireAssets[assets],body.fire[burst],actor,model,34,true,_status))changed=true;
    }else{
     bool active=false;for(const auto &particle:body.fire[burst].particles)active|=particle.active;
     if(active && updateCorpseFire(_corpseFireAssets[assets],body.fire[burst],actor,model,elapsed,false,_status))changed=true;
    }
   }
   changed|=previous!=body.frame;
   break;
  }
 }
 if(!corpseBurnBusy())return changed;
 int target=-1;for(uint i=0;i<_enemies.actors.size();++i)if(_enemies.actors[i].persistentId==_corpseBurn.id && _enemies.actors[i].source==_corpseBurn.source)target=i;
 const auto finish=[&](){_corpseBurn=CorpseBurnAction();_motionIndex=playerLocomotionMotion(_progress.health,_progress.maxHealth,_progress.poisonFlags,0,false);_motionFrame=0;updatePose();return true;};
 if(target<0 || !_progress.health || _playerDamage.reaction>=0)return finish();
 auto &actor=_enemies.actors[target];const auto &model=_enemies.models[actor.model];
 if(_corpseBurn.phase==2){
  _corpseBurn.hold=MAX(0.f,_corpseBurn.hold-units);
  if(!_corpseBurn.hold){_corpseBurn.phase=3;_motionIndex=2;_motionFrame=0;updatePose();}
  return true;
 }
 const float previous=_motionFrame;
 _motionFrame=MIN<float>(_motions[_motionIndex].frames-1,_motionFrame+units);updatePose();
 if(_corpseBurn.phase==1){
  //487770(30) is the source frame-crossing test, not a guessed MSL cue.
  if(_corpseBurn.living && previous<30 && _motionFrame>=30 && actor.health && (actor.combatPhase==1 || actor.combatPhase==2)){
   actor.downTimer=0;actor.combatPhase=0;actor.controller=8;actor.frame=0;actor.secondaryWeight=actor.ordinaryBlend=0;actor.recoiling=false;actor.actionInitialized=false;
   const bool crimson=crimsonZombieModel(model.name);actor.motion=actor.downOrientation ? (crimson ? 118:10):(crimson ? 117:9);actor.waking=crimson;
   poseEnemy(model,actor,_status);
   _corpseBurn.phase=4;_motionIndex=63;_motionFrame=0;updatePose();return true;
  }
  if(_motionFrame>=_motions[1].frames-1){
   if(actor.health || !supportedCorpse(actor,model,_progress) || !_progress.fuelCanteenCharges || _progress.inventory.count(27)!=1 ||
      (_progress.personalItem!=77 && !_progress.inventory.count(77))){_corpseBurn.phase=4;_motionIndex=63;_motionFrame=0;updatePose();return true;}
   BurningBody body;body.id=actor.persistentId;body.source=actor.source;body.frame=1;
   const int assets=fireAssets(_corpseFireAssets,model.name);
   if(assets<0 || !updateCorpseFire(_corpseFireAssets[assets],body.fire[0],actor,model,1,false,_status))return finish();
   ProgressState next=_progress;
   if(!next.campaign.set(2,actor.persistentId) || !next.markZombieBurned(actor.persistentId))return finish();
   --next.fuelCanteenCharges;_progress=next;_burningBodies.push_back(body);
   if(_sound)_sound->lighterCue();
   _corpseBurn.phase=2;_corpseBurn.hold=15;
   debug("HD corpse burn: ignited enemy%u, consumed exactly one charge (%u/2), saved independent burn identity",actor.persistentId,_progress.fuelCanteenCharges);
  }
 }else if(_motionFrame>=_motions[_motionIndex].frames-1)return finish();
 return true;
}
void ProbeEngine::drawCorpseBurnPlayer(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 const bool holding=_corpseBurn.phase==1 || _corpseBurn.phase==2;
 if(!holding){Common::Array<Math::Vector3d> normals;poseNormals(_playerMesh,_bones,_playerBonePose,normals);drawPlayer(screen,_playerMesh,projection,_playerPosition,_playerYaw,depth,&_playerMaterials,&_playerTextures,&_pose,&flash,&normals);return;}
 if(!posePlayerWithNormals(_burnPlayerModel.mesh,_burnPlayerModel.bones,&_motions[_motionIndex],_motionFrame,_burnPlayerPose,_burnPlayerNormals,_status))return;
 drawPlayer(screen,_burnPlayerModel.mesh,projection,_playerPosition,_playerYaw,depth,&_burnPlayerModel.materials,&_burnPlayerModel.textures,&_burnPlayerPose,&flash,&_burnPlayerNormals);
 int hand=-1;for(uint i=0;i<_bones.size();++i)if(_bones[i].animationId==14)hand=i;
 if(hand<0 || uint(hand)>=_playerBonePose.size())return;
 auto pose=_burnCanteenRest,normals=_burnCanteenNormals;
 for(auto &v:pose)_playerBonePose[hand].transform(&v,true);
 for(auto &v:normals)_playerBonePose[hand].transform(&v,false);
 drawPlayer(screen,_burnCanteenModel.mesh,projection,_playerPosition,_playerYaw,depth,&_burnCanteenModel.materials,&_burnCanteenModel.textures,&pose,&flash,&normals);
}
void ProbeEngine::drawCorpseBurnFire(Graphics::Surface &screen,const RoomProjection &projection,const Common::Array<float> &depth){
 for(const auto &body:_burningBodies)for(const auto &actor:_enemies.actors)if(actor.persistentId==body.id && actor.source==body.source && actor.model<_enemies.models.size()){
  const int index=fireAssets(_corpseFireAssets,_enemies.models[actor.model].name);if(index>=0)for(const auto &fire:body.fire)drawCorpseFire(_corpseFireAssets[index],fire,screen,projection,depth);break;
 }
}
} }
