/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/residencebridge.h"
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/residencebookcase.h"
#include "engines/reevengi/hd/roomcollision.h"
#include "engines/reevengi/hd/lisabodyqueries.h"
#include <cmath>
namespace Reevengi { namespace HD {
Residence40dOwner::~Residence40dOwner(){_push.interrupt();}
bool Residence40dOwner::eligible(uint32 elapsed)const{
 const auto &e=_e;
 return elapsed&&!_failed&&!e._customRoom&&e._stage==4&&e._room==0x0d&&e._progress.health&&!e._paused&&!e._focusPaused&&!e._gameMenuOpen&&!e._inventoryOpen&&!e._examineOpen&&!e._filesOpen&&!e._boxOpen&&!e._mapOpen&&e._saveMenuMode==ProbeEngine::kSaveMenuNone&&!e._doorTransition.active();
}
bool Residence40dOwner::load(const ProgressState &p,uint prevStage,uint prevRoom,bool restoring){
 auto &e=_e;
 if(e._stage!=4||e._room!=0x0d||e._doors.size()<5||e._events.size()<14||!e._roomCollision)return false;
 CampaignFlags flags=p.campaign;
 if(!restoring){
  if((prevStage==0&&prevRoom==0)||(prevStage==4&&prevRoom==0x10))flags.set(1,201);
  else if(prevStage==4&&prevRoom==0x0d){if(flags.get(1,201))flags.set(1,201,false);else flags.set(1,201);}
  else flags.set(1,201,false);
  e._progress.campaign=flags;
 }
 // ADR 1 (r406) uses AEV 8 ladder prompt; ADR 3 & 4 are reciprocal sides of the internal gate.
 e._doors[1].enabled=false;
 e._doors[3].enabled=!flags.get(1,201);
 e._doors[4].enabled=flags.get(1,201);
 const bool drained=flags.get(1,320);
 e._events[2].enabled=drained;
 e._events[12].enabled=drained;
 e._events[9].enabled=drained;
 e._events[1].enabled=!drained&&!flags.get(1,198);
 const Math::Vector3d undrainedStarts[3]={
  Math::Vector3d(-1106.0f,900.0f,-2044.9000244140625f),
  Math::Vector3d(-1320.4000244140625f,900.0f,-2044.9000244140625f),
  Math::Vector3d(-1302.0999755859375f,900.0f,-1607.5120849609375f)
 };
 const Math::Vector3d drainedPositions[3]={
  Math::Vector3d(-610.0f,200.0f,-2044.9029541015625f),
  Math::Vector3d(-740.0f,200.0f,-2044.9029541015625f),
  Math::Vector3d(-870.0f,200.0f,-2044.9029541015625f)
 };
 const Math::Vector3d crateEuler(0.f,-1.5707963705062866f,0.f);
 for(uint i=0;i<3;++i){
  Common::SharedPtr<ResidenceBookcase> b(new ResidenceBookcase(e._nativeActorLives,e._nativeActorSerial));
  const Math::Vector3d startPos=drained?drainedPositions[i]:undrainedStarts[i];
  if(!b->construct(0x43,0x13,startPos,e._status)||!b->create(e._file,e._archive,e._status)||!b->setEuler(crateEuler,e._status)||!b->loadMotions(e._file,e._archive,"motion\\ido\\ido068",e._status))return false;
  b->life().query|=0x210;
  if(drained){
   b->controller().flags|=1;
   b->life().query&=~8U;
   if(!b->poseMotion(0,0,e._status))return false;
  }else if(!b->publishWorld(e._status)){
   return false;
  }
  e._residenceBookcases[i]=b;
 }
 const bool needBarrier=drained||!flags.get(1,198);
 if(needBarrier){
  if(!bindRoomAuxiliaryCollision(e._file,e._archive,"room\\sbc\\st04\\r40d\\r40d0_emob",0,0x21,*e._roomCollision,e._status))return false;
  _auxBound=true;
 }
 rebuildRoomPlayerCollision(*e._roomCollision,false,e._collisionMesh);
 if(_auxBound)for(auto &v:e._collisionMesh.vertices)if(fabsf(v.y()-950.f)<.05f&&fabsf(v.x()+857.4f)<25.f)v.y()=955.f;
 if(!drained&&!applyBridgePositions(flags,false))return false;
 return true;
}
bool Residence40dOwner::applyBridgePositions(const CampaignFlags &flags,bool animateNewest){
 auto &e=_e;
 const bool c0=flags.get(1,196),c1=flags.get(1,197),c2=flags.get(1,198);
 auto lockAt=[&](uint idx,float x,bool fullDrop)->bool{
  auto &b=e._residenceBookcases[idx];
  if(!b||!b->ready())return false;
  b->controller().flags|=1;
  b->life().query&=~8U;
  const Math::Vector3d target(x,900.0f,-2044.9000244140625f);
  if(!b->move681070(target-b->controller().position,false,e._status))return false;
  return b->poseMotion(1,fullDrop?-1.f:0.f,e._status);
 };
 if(c2){
  if(!lockAt(0,-870.0f,true)||!lockAt(1,-740.0f,true)||!lockAt(2,-610.0f,!animateNewest))return false;
 }else if(c1){
  if(!lockAt(0,-810.0f,true)||!lockAt(1,-650.0f,!animateNewest))return false;
 }else if(c0){
  if(!lockAt(0,-810.0f,!animateNewest))return false;
 }
 return true;
}
bool Residence40dOwner::checkCrateDrop(){
 auto &e=_e;
 if(_droppingCrate>=0||e._progress.campaign.get(1,320)||e._progress.campaign.get(1,198))return true;
 const auto &dropArea=e._events[1];
 if(!dropArea.enabled)return true;
 for(uint i=0;i<3;++i){
  auto &b=e._residenceBookcases[i];
  if(!b||!b->ready()||(b->controller().flags&1))continue;
  const auto &pos=b->controller().position;
  int32 band=0;if(!sourceLisaHeightBand(pos,band))return false;
  if(dropArea.height&&(band<dropArea.floor||band>=dropArea.floor+int(dropArea.height)))continue;
  if(!insidePolygon(dropArea.polygon,pos.x(),pos.z()))continue;
  _push.interrupt();
  uint bit=196;
  if(!e._progress.campaign.get(1,196))bit=196;
  else if(!e._progress.campaign.get(1,197))bit=197;
  else bit=198;
  e._progress.campaign.set(1,bit);
  // Swap slot if player pushed crate i out of order so slots 0,1,2 match bridge progression.
  const uint targetSlot=bit-196;
  if(i!=targetSlot){
   auto tmp=e._residenceBookcases[targetSlot];
   e._residenceBookcases[targetSlot]=e._residenceBookcases[i];
   e._residenceBookcases[i]=tmp;
  }
  if(bit==198){
   e._events[1].enabled=false;
   if(_auxBound){
    if(!unbindRoomAuxiliaryCollision(0,*e._roomCollision,e._status))return false;
    _auxBound=false;
    rebuildRoomPlayerCollision(*e._roomCollision,false,e._collisionMesh);
 if(_auxBound)for(auto &v:e._collisionMesh.vertices)if(fabsf(v.y()-950.f)<.05f&&fabsf(v.x()+857.4f)<25.f)v.y()=955.f;
   }
  }
  if(!applyBridgePositions(e._progress.campaign,true))return false;
  _droppingCrate=int(targetSlot);_dropFrame=0;
  if(e._sound)e._sound->cabinEncounterSound(1,0x14,e._status);
  break;
 }
 return true;
}
bool Residence40dOwner::interact(){
 auto &e=_e;
 if(busy()||!e._dialogPages.empty())return false;
 // AEV 8: ladder up to r406
 if(e._events[8].enabled&&canReachEvent(e._events[8],e._playerPosition,e._playerYaw)){
  const auto *m=findMessageById(e._roomMessages,2);
  if(!m||!e.showMessage(m->text,true))return false;
  _pendingClimbUp=true;return true;
 }
 // Drained internal ladder between y=900 (AEV 2) and y=200 (AEV 12)
 if(e._progress.campaign.get(1,320)){
  if(e._events[2].enabled&&canReachEvent(e._events[2],e._playerPosition,e._playerYaw)){
   Math::Vector3d dest(-885.7000122070312f,200.0f,-1756.0f);float g=200.0f;
   if(floorHeight(e._collisionMesh,dest.x(),dest.z(),200.0f,60.0f,60.0f,g))dest.y()=g;
   e._playerPosition=dest;e._playerYaw=1.57079637f;
   if(e._automaticCamera){const uint cut=selectCamera(e._cameraRegions,e._playerPosition,e._cameraIndex);if(cut!=e._cameraIndex)e.loadBackground(cut);}
   return e.updatePose();
  }
  if(e._events[12].enabled&&canReachEvent(e._events[12],e._playerPosition,e._playerYaw)){
   Math::Vector3d dest(-825.7000122070312f,900.0f,-1756.0f);float g=900.0f;
   if(floorHeight(e._collisionMesh,dest.x(),dest.z(),900.0f,60.0f,60.0f,g))dest.y()=g;
   e._playerPosition=dest;e._playerYaw=-1.57079637f;
   if(e._automaticCamera){const uint cut=selectCamera(e._cameraRegions,e._playerPosition,e._cameraIndex);if(cut!=e._cameraIndex)e.loadBackground(cut);}
   return e.updatePose();
  }
 }
 return false;
}
bool Residence40dOwner::dialog(bool accept){
 if(!_pendingClimbUp)return false;
 _pendingClimbUp=false;
 _e._dialogPages.clear();_e._dialogPage=0;
 if(!accept)return true;
 _e._doors[1].enabled=true;
 _e.useDoor(-1,1);
 return true;
}
bool Residence40dOwner::beforePlayer(uint32 elapsed){
 _playerPrepared=false;if(!eligible(elapsed)||!_e._dialogPages.empty())return false;
 if(_droppingCrate>=0){
  auto &b=_e._residenceBookcases[_droppingCrate];
  const uint frames=(b&&b->motions().size()>1)?b->motions()[1].frames:30;
  _dropFrame+=MIN<uint32>(elapsed,100)*.03f;
  if(b&&b->ready())b->poseMotion(1,MIN(_dropFrame,float(frames-1)),_e._status);
  if(_dropFrame>=float(frames-1))_droppingCrate=-1;
  return true;
 }
 if(_e._capture.active()||_e._playerDamage.reaction>=0){if(!_push.interrupt())_failed=true;return false;}
 if(!_e.prepareResidenceBookcasePlayer()){_failed=true;return false;}
 _playerPrepared=true;
 if(_push.active()){_push.update(MIN<uint32>(elapsed,100)*.03f,residenceMovablePushInput(_e));if(_push.failed())_failed=true;}
 return _push.active();
}
bool Residence40dOwner::afterPlayer(uint32 elapsed){
 if(!eligible(elapsed)||!_playerPrepared||!_e._dialogPages.empty())return false;
 bool changed=false;if(!_e.resolveResidenceBookcasePlayer(changed))_failed=true;return changed;
}
bool Residence40dOwner::update(uint32 elapsed){
 if(!eligible(elapsed)||!_e._dialogPages.empty()||_droppingCrate>=0)return false;
 const float units=MIN<uint32>(elapsed,100)*.03f;
 for(auto &book:_e._residenceBookcases)if(book&&book->ready()){
  book->controller().units=units;
  if(!book->beginBodyFrame(_e._status)){_failed=true;return false;}
  if(book->life().query&0x20){
   if(!runResidenceBookcaseController(_e,_push,*book)||!book->publishBodyFrameModel(_e._status)||!_e.resolveResidenceBookcaseBodies(*book)){_failed=true;return false;}
   bool scene=false;uint32 hit=0;
   if(!book->bodyFrameSceneRequired(scene,_e._status)||(!(book->controller().flags&1)&&scene&&!book->resolveScene(*_e._roomCollision,hit,_e._status))){_failed=true;return false;}
  }
  if(!book->finishBodyFrame(_e._status)){_failed=true;return false;}
 }
 return checkCrateDrop();
}
bool Residence40dOwner::resolvePushTarget(uint32 low,uint32 high,PlayerPushAnchorTarget *&out){return resolveResidencePushTarget(_e,_targets,low,high,out);}
bool Residence40dOwner::pushTargetYaw(const PlayerPushAnchorTarget &t,float &yaw){return residencePushTargetYaw(_e,t,yaw);}
bool Residence40dOwner::pushTargetSinCos(float yaw,float &sy,float &cy){return residencePushTargetSinCos(_e,yaw,sy,cy);}
} }
