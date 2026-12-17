/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/residenceentrance.h"
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/residencebookcase.h"
#include "engines/reevengi/hd/lisabodyqueries.h"
#include "engines/reevengi/hd/beecombat.h"
#include "common/config-manager.h"
#include "common/file.h"
#include <cmath>
namespace Reevengi { namespace HD {
Residence400Owner::~Residence400Owner(){_push.interrupt();}
bool Residence400Owner::eligible(uint32 elapsed)const{
 const auto &e=_e;
 return elapsed&&!_failed&&!e._customRoom&&e._stage==4&&e._room==0&&e._progress.health&&!e._paused&&!e._focusPaused&&!e._gameMenuOpen&&!e._inventoryOpen&&!e._examineOpen&&!e._filesOpen&&!e._boxOpen&&!e._mapOpen&&e._saveMenuMode==ProbeEngine::kSaveMenuNone&&!e._doorTransition.active();
}
uint Residence400Owner::activeTentacleCount()const{
 uint n=0;for(const auto &t:_tentacles)if(t.present)++n;return n;
}
bool Residence400Owner::startTask(uint32 event){
 if(event<100||event>104)return false;
 const uint idx=event-100;
 if(_queued[idx]&&!_tasks[idx].removed)return true;
 if(!initializeResidence400Task(event,_tasks[idx],this))return false;
 if(event>=102)return advanceResidence400Task(_tasks[idx],this);
 _queued[idx]=true;return true;
}
bool Residence400Owner::load(const ProgressState &p){
 auto &e=_e;
 if(e._stage!=4||e._room!=0||e._events.size()<10||e._doors.size()<5)return false;
 _pendingProgress=p;
 _loading=&_pendingProgress;
 const bool ok=initializeResidence400(_room,this);
 _loading=nullptr;
 if(!ok)return false;
 e._progress.campaign=_pendingProgress.campaign;
 if(_cameraMapped6To0){
  for(auto &reg:e._cameraRegions)if(reg.cut==6)reg.cut=0;
  if(e._cameraIndex==6&&!e.loadBackground(0))return false;
 }
 return true;
}
bool Residence400Owner::call(const Residence400Call &r,Residence400Reply &o){
 auto &e=_e;
 auto &prog=_loading?*_loading:e._progress;
 ResidenceBookcase *book=e._residenceBookcases[0].get();
 switch(r.operation){
 case kR400SharedDispatch:return r.a>=100&&r.a<=104;
 case kR400PauseWords:o.a=e._nativeControl.word30|e._nativeControl.word34;return true;
 case kR400SupplyCreate:{
  for(auto &item:e._pickups)if(item.event==r.e&&item.collectedBit==r.d){
   e._events[r.e].areaType|=0x40;
   o.actor=prog.campaign.get(3,r.d)?nullptr:&item;
   return true;
  }
  o.actor=nullptr;return true;
 }
 case kR400BindItem:if(r.a>=4)return false;_boundItems[r.a]=r.actor;return true;
 case kR400CampaignRead:o.a=prog.campaign.get(r.a,r.b)?1:0;return true;
 case kR400CampaignSet:return prog.campaign.set(r.a,r.b);
 case kR400CampaignClear:return prog.campaign.set(r.a,r.b,false);
 case kR400Factory:{
  if(r.a!=0x37||r.b!=0x13||e._residenceBookcases[0])return false;
  Common::SharedPtr<ResidenceBookcase> b(new ResidenceBookcase(e._nativeActorLives,e._nativeActorSerial));
  if(!b->construct(r.a,r.b,r.p,e._status))return false;
  e._residenceBookcases[0]=b;o.actor=b.get();return true;
 }
 case kR400ActorCreate:return book&&r.actor==book&&book->create(e._file,e._archive,e._status);
 case kR400ActorRotate:return book&&r.actor==book&&book->setEuler(r.p,e._status);
 case kR400ActorQueryOr:if(!book||r.actor!=book)return false;book->life().query|=r.a;return true;
 case kR400ActorPost:return book&&r.actor==book&&book->publishWorld(e._status);
 case kR400RoomWordRead:if(r.a!=0x66c)return false;o.a=_word66c;return true;
 case kR400RoomWordWrite:if(r.a!=0x66c)return false;_word66c=r.b;return true;
 case kR400EnemyIds:return r.a==412&&r.b==1;
 case kR400EnemySpawn:{
  if(r.a!=0||r.b>=2)return false;
  if(!_tentacleModelLoaded){
   Common::File f;ArcIndex arc;
   if(!f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em05.arc")))||!arc.load(f,e._status)||!loadEnemyModel(f,arc,"em05",_tentacleModel,e._status))return false;
   _tentacleModelLoaded=true;
  }
  auto &t=_tentacles[r.b];
  t=FloorTentacle();t.present=true;t.setting=4+r.b;
  t.position=r.b==0?Math::Vector3d(70.f,0.f,190.f):Math::Vector3d(170.f,0.f,97.f);
  t.yaw=0;t.motion=40;t.frame=0;
  if(prog.campaign.get(1,119+r.b))t.flags1444|=(r.b==0?0x20U:0x40U);
  EnemyActor poseScratch;poseScratch.motion=t.motion;poseScratch.frame=0;poseScratch.scale=1;
  if(!poseEnemy(_tentacleModel,poseScratch,e._status))return false;
  t.pose=poseScratch.pose;t.normals=poseScratch.normalPose;
  o.actor=&t;return true;
 }
 case kR400BindEnemy:return r.a<2&&r.actor==&_tentacles[r.a];
 case kR400RegisterCallback:if(r.a<1||r.a>3||r.b<102||r.b>104)return false;_pointCallbacks[r.a]=r.b;return true;
 case kR400QueueTask:return r.a==15&&startTask(r.b);
 case kR400CameraSet:
  if(r.a!=6||r.b!=0)return false;
  _cameraMapped6To0=true;
  for(auto &reg:e._cameraRegions)if(reg.cut==6)reg.cut=0;
  return true;
 case kR400CurrentCut:o.a=e._cameraIndex;return true;
 case kR400Item:if(r.a>=4)return false;o.actor=_boundItems[r.a];return true;
 case kR400Enemy:if(r.a>=2)return false;o.actor=_tentacles[r.a].present?&_tentacles[r.a]:nullptr;return true;
 case kR400EnemyFlagOr:{
  for(auto &t:_tentacles)if(t.present&&r.actor==&t){t.flags1444|=r.a;return true;}
  return false;
 }
 case kR400AevEnabled:if(r.a>=e._events.size()||r.b>1)return false;e._events[r.a].enabled=(r.b!=0);return true;
 case kR400AevPointUpdate:{
  if(!book||r.actor!=book)return false;
  memset(_contextBits,0,sizeof(_contextBits));
  const auto &pos=book->controller().position;
  int32 band=0;if(!sourceLisaHeightBand(pos,band))return false;
  for(const auto &area:e._events){
   if(!area.enabled||area.areaType!=3)continue;
   if(area.height&&(band<area.floor||band>=area.floor+int(area.height)))continue;
   if(!insidePolygon(area.polygon,pos.x(),pos.z()))continue;
   if(area.type==0&&area.number>=1&&area.number<=3&&_pointCallbacks[area.number]){
    if(!startTask(_pointCallbacks[area.number]))return false;
   }else if(area.type==1&&area.number>=129&&area.number<=131){
    _contextBits[area.number-129]=true;
   }
  }
  return true;
 }
 case kR400ContextBit:if(r.a<129||r.a>131)return false;o.a=_contextBits[r.a-129]?1:0;return true;
 case kR400RemoveEvent:return r.event>=100&&r.event<=104;
 default:return false;
 }
}
bool Residence400Owner::crateBlocksCrack(uint index)const{
 const auto *book=_e._residenceBookcases[0].get();
 if(!book||!book->ready())return false;
 const auto &t=_tentacles[index];
 if(t.flags1444&(index==0?0x20U:0x40U))return true;
 const auto &pos=book->controller().position;
 const auto &origin=t.position;
 const float dx=pos.x()-origin.x(),dz=pos.z()-origin.z();
 return fabsf(dx)<=65.f&&fabsf(dz)<=65.f;
}
bool Residence400Owner::updateTentacles(float units){
 if(!_tentacleModelLoaded)return true;
 auto &e=_e;
 if(e._progress.campaign.get(2,163)||e._progress.campaign.get(1,126)){
  for(auto &t:_tentacles)t.present=t.visible=false;
  return true;
 }
 for(uint i=0;i<2;++i){
  auto &t=_tentacles[i];
  if(!t.present)continue;
  if(t.cooldown>0)t.cooldown=MAX(0.f,t.cooldown-units);
  const bool blocked=crateBlocksCrack(i);
  if(blocked){
   t.visible=false;t.phase=0;t.frame=0;t.dealtDamage=false;continue;
  }
  const auto &pp=e._playerPosition;
  const bool inZone=fabsf(pp.y())<=15.f&&(i==0?(pp.x()>=0.f&&pp.x()<=150.f&&pp.z()>=140.f&&pp.z()<=240.f):(pp.x()>=0.f&&pp.x()<=260.f&&pp.z()>=0.f&&pp.z()<=480.f));
  if(t.phase==0){
   t.visible=false;
   if(inZone&&t.cooldown<=0&&!e._capture.active()&&e._playerDamage.reaction<0){
    t.phase=1;t.motion=40;t.frame=0;t.dealtDamage=false;t.visible=true;
    t.yaw=atan2f(pp.x()-t.position.x(),pp.z()-t.position.z());
   }
  }else if(t.phase==1){
   const uint maxFrames=(t.motion<_tentacleModel.motions.size()&&_tentacleModel.motions[t.motion].frames)?_tentacleModel.motions[t.motion].frames:30;
   t.frame+=units;
   if(t.frame>=float(maxFrames-1)){t.phase=2;t.motion=41;t.frame=0;}
  }else if(t.phase==2){
   const uint maxFrames=(t.motion<_tentacleModel.motions.size()&&_tentacleModel.motions[t.motion].frames)?_tentacleModel.motions[t.motion].frames:35;
   t.frame+=units;
   if(!t.dealtDamage&&t.frame>=10.f){
    const float distSq=(pp.x()-t.position.x())*(pp.x()-t.position.x())+(pp.z()-t.position.z())*(pp.z()-t.position.z());
    if(distSq<=130.f*130.f&&e._progress.health>0){
     const uint dmg=beeCaptureDamage(true,e._progress.supplyDifficulty,14,40);
     e._progress.health=e._progress.health>dmg?(e._progress.health-dmg):1U;
     e._playerDamage.invulnerability=30.f;
     if(e._sound)e._sound->playerCombatCue(playerPainCue(e._campaignRandom));
     t.dealtDamage=true;
    }
   }
   if(t.frame>=float(maxFrames-1)){t.phase=3;t.motion=42;t.frame=0;}
  }else{
   const uint maxFrames=(t.motion<_tentacleModel.motions.size()&&_tentacleModel.motions[t.motion].frames)?_tentacleModel.motions[t.motion].frames:30;
   t.frame+=units;
   if(t.frame>=float(maxFrames-1)){t.phase=0;t.visible=false;t.cooldown=90.f;}
  }
  if(t.visible){
   EnemyActor scratch;scratch.motion=t.motion<_tentacleModel.motions.size()?t.motion:0;
   scratch.frame=t.frame;scratch.scale=1;scratch.position=t.position;scratch.yaw=t.yaw;
   if(poseEnemy(_tentacleModel,scratch,e._status)){t.pose=scratch.pose;t.normals=scratch.normalPose;}
  }
 }
 return true;
}
bool Residence400Owner::beforePlayer(uint32 elapsed){
 _playerPrepared=false;if(!eligible(elapsed)||!_e._dialogPages.empty())return false;
 for(uint i=0;i<2;++i)if(_queued[i]&&!_tasks[i].removed)if(!advanceResidence400Task(_tasks[i],this)){_failed=true;return false;}
 if(_e._capture.active()||_e._playerDamage.reaction>=0){if(!_push.interrupt())_failed=true;return false;}
 if(!_e.prepareResidenceBookcasePlayer()){_failed=true;return false;}
 _playerPrepared=true;
 if(_push.active()){_push.update(MIN<uint32>(elapsed,100)*.03f,residenceMovablePushInput(_e));if(_push.failed())_failed=true;}
 return _push.active();
}
bool Residence400Owner::afterPlayer(uint32 elapsed){
 if(!eligible(elapsed)||!_playerPrepared||!_e._dialogPages.empty())return false;
 bool changed=false;if(!_e.resolveResidenceBookcasePlayer(changed))_failed=true;return changed;
}
bool Residence400Owner::update(uint32 elapsed){
 if(!eligible(elapsed)||!_e._dialogPages.empty())return false;
 const float units=MIN<uint32>(elapsed,100)*.03f;
 auto &book=_e._residenceBookcases[0];
 if(book&&book->ready()){
  book->controller().units=units;
  if(!book->beginBodyFrame(_e._status)){_failed=true;return false;}
  if(book->life().query&0x20){
   if(!runResidenceBookcaseController(_e,_push,*book)||!book->publishBodyFrameModel(_e._status)||!_e.resolveResidenceBookcaseBodies(*book)){_failed=true;return false;}
   bool scene=false;uint32 hit=0;
   if(!book->bodyFrameSceneRequired(scene,_e._status)||(scene&&!book->resolveScene(*_e._roomCollision,hit,_e._status))){_failed=true;return false;}
  }
  if(!book->finishBodyFrame(_e._status)){_failed=true;return false;}
 }
 return updateTentacles(units);
}
void Residence400Owner::draw(Graphics::Surface &surface,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_e._customRoom||_e._stage!=4||_e._room!=0||!_tentacleModelLoaded)return;
 bool any=false;for(const auto &t:_tentacles)any|=t.present&&t.visible&&!t.pose.empty();
 if(!any)return;
 RoomDiffuseLighting lighting;if(!prepareRoomDiffuseLighting(_e._roomGeometry,flash.roomCut,flash.lightGroup,lighting,_e._status))return;
 SceneActorModel model;model.mesh=_tentacleModel.mesh;model.materials=_tentacleModel.materials;model.textures=_tentacleModel.textures;
 for(const auto &t:_tentacles){
  if(!t.present||!t.visible||t.pose.empty())continue;
  drawRoomModelBanded(surface,model,projection,t.position,t.yaw,depth,t.pose,t.normals,lighting,flash);
 }
}
bool Residence400Owner::resolvePushTarget(uint32 low,uint32 high,PlayerPushAnchorTarget *&out){return resolveResidencePushTarget(_e,_targets,low,high,out);}
bool Residence400Owner::pushTargetYaw(const PlayerPushAnchorTarget &t,float &yaw){return residencePushTargetYaw(_e,t,yaw);}
bool Residence400Owner::pushTargetSinCos(float yaw,float &sy,float &cy){return residencePushTargetSinCos(_e,yaw,sy,cy);}
} }
