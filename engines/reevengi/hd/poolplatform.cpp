/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "poolnative.h"
#include "playerscript.h"
#include "common/debug.h"
#include "collisionlinescenepublish.h"
#include "collision.h"
namespace Reevengi { namespace HD {
bool PoolNativeOwner::loadPlatform(const ProgressState&progress){
 auto&e=_e;
 if(bool(progress.campaign.get(1,361))!=_waterfall)return true;
 if(!loadSceneActorModel(e._file,e._archive,"model\\ido\\ido036\\ido036",_platformModel,e._status))return false;
 _platformLoaded=true;return true;
}
bool PoolNativeOwner::loadWaterfall(const ProgressState&progress,uint sourceContext){
 auto&e=_e;
 if(e._doors.size()!=4||e._doors[3].stage!=3||e._doors[3].room!=7||e._events.size()!=14){e._status="Original waterfall courtyard layout differs";return false;}
 //4B8150: the drained pool feeds the waterfall.48DEB0(6,0) installs
 //r3026_no across its descent; it is not an AEV to disable or a new wall.
 Common::Array<byte> bytes;bool found=false;
 for(uint i=0;i<e._archive.entries().size();++i){const auto&a=e._archive.entries()[i];if(a.path!="room\\sbc\\st03\\r302\\r3026_no")continue;
  if(found||a.type!=0x51fc779f||!e._archive.readEntry(e._file,i,bytes,e._status)||!decodeCollisionMesh(bytes,_barrier,e._status))return false;found=true;
 }
 if(!found){e._status="Original waterfall descent collision is missing";return false;}
 _waterfall=true;_waterfallFlowing=progress.campaign.get(1,44);_loaded=true;_viewDrained=true;_platformPosition=Math::Vector3d(625,65,-483);
 _baseCollision=e._collisionMesh;
 const auto view=[&](uint32 mask){SceneMesh next=_baseCollision;next.triangles.clear();
  for(const auto&t:_baseCollision.triangles)if(collisionAttributeMatches(mask,t.collisionFlags))next.triangles.push_back(t);
  if(_waterfallFlowing){const uint offset=next.vertices.size();for(const auto&p:_barrier.vertices)next.vertices.push_back(p);
   for(auto t:_barrier.triangles)if(collisionAttributeMatches(mask,t.collisionFlags)){for(auto&v:t.vertex)v+=offset;next.triangles.push_back(t);}
  }return next;
 };
 e._collisionMesh=view(0x200);_enemyCollision=view(0x100);
 //Prevent a saved position already below the descent from bypassing the
 //same water barrier through the generic ADR path.
 e._doors[3].enabled=!_waterfallFlowing;e._events[3].enabled=_waterfallFlowing;
 //47B8B0 selects CCH cut numbers, not the CCH array indices.
 for(auto&r:e._cameraRegions)if(_waterfallFlowing?(r.cut==9||r.cut==10):(r.cut==1||r.cut==2))r.enabled=false;
 if(sourceContext==0x301&&progress.campaign.get(1,361))_arrivalEvent=108;
 return loadPlatform(progress);
}
int PoolNativeOwner::currentPlatform()const{
 const auto&e=_e;
 if(!_loaded||!_platformLoaded||busy()||e._stage!=3||e._room!=(_waterfall?2:1))return -1;
 const uint index=_waterfall?4:5;
 if(bool(e._progress.campaign.get(1,361))!=_waterfall||e._events.size()<=index)return -1;
 const auto&a=e._events[index];return a.type==0&&a.number==(_waterfall?2:1)&&a.enabled&&canReachEvent(a,e._playerPosition,e._playerYaw)?int(index):-1;
}
const SceneMesh &ProbeEngine::enemyRoomCollision()const{return _poolNative?_poolNative->enemyCollision():!_customRoom&&_stage==4&&(_room==0x07||_room==0x0e||_room==0x11)?_residenceEnemyCollision:_collisionMesh;}
int ProbeEngine::currentPoolPlatform()const{return _poolNative?_poolNative->currentPlatform():-1;}
bool PoolNativeOwner::startPlatform(uint event){
 auto&e=_e;
 if((event==104&&currentPlatform()<0)||e.playerScriptOwned()||e._playerDamage.reaction>=0||!e._progress.health)return false;
 // Preflight the actual character/core platform motor recording.
 // The existing bank helper owns/pauses/stops the submitted PCM stream.
 if(!e._sound->preparePlayerCoreCue(event==100||event==108?0xf6:0xf7,e._status))return false;
 if(!e.assignPlayerScript(e._motionIndex,uint(e._motionFrame),0x11,0))return false;
 _platformTask=PoolR301Task();
 const bool initialized=event==100?initializePoolR301ArrivalLift(_platformTask,this):_waterfall?initializePoolR302LiftTask(event==104?106:event,_platformTask,this):initializePoolR301Task(event,_platformTask,this);
 if(!initialized){e.releasePlayerScript();return false;}
 _platformActive=true;_platformTicks=0;_scenarioDoor=-1;_failed=false;
 memset(e._keys,0,sizeof(e._keys));e._knifeInput=KnifeInput();e._running=false;
 debug("HD pool platform: r%u%02x original event%u accepted; playerY%.3f platformY%.3f",e._stage,e._room,_platformTask.event,e._playerPosition.y(),_platformPosition.y());
 return true;
}
bool PoolNativeOwner::call(const PoolR301Call&r,PoolR301Reply&o){
 auto&e=_e;const bool player=r.actor==&e,platform=r.actor==&_platformModel;
 switch(r.operation){
 case kPoolSharedDispatch:return !_platformActive&&(_waterfall?(r.a==106||r.a==108):(r.a==100||r.a==104));
 case kPoolPauseWords:o.a=e._nativeControl.word30;o.b=e._nativeControl.word34;return true;
 case kPoolCampaignClear:return _waterfall&&r.a==1&&r.b==361&&e._progress.campaign.set(1,361,false);
 case kPoolCampaignSet:return r.a==1&&r.b==361&&e._progress.campaign.set(1,361);
 case kPoolGlobalBit:{if(r.b>=32||r.c>1)return false;uint32*word=r.a==0x30?&e._nativeControl.word30:r.a==0x2c?&e._nativeControl.word2C:nullptr;if(!word)return false;if(r.c)*word|=1U<<r.b;else *word&=~(1U<<r.b);return true;}
 case kPoolPlayer:o.actor=&e;return true;
 case kPoolItem:if(r.a!=(_waterfall?2:1)||!_platformLoaded)return false;o.actor=&_platformModel;return true;
 case kPoolPlayerResume:{
  if(!player||r.a!=10||!e._playerScript)return false;
  const uint clip=playerLocomotionMotion(e._progress.health,e._progress.maxHealth,e._progress.poisonFlags,0,false);
  if(!e.assignPlayerScript(clip,0,0x11,r.a))return false;
  auto&f=e._playerScript->fields;f.primary1430=1;f.action1434=0;f.phase1438=1;f.parameter143C=0;f.queryFF4=(f.queryFF4|12)&~0x40U;
  e._nativePlayer.life.query=f.queryFF4;return true;
 }
 case kPoolActorQueryRead:if(!player||!e._playerScript)return false;o.a=e._nativePlayer.life.query;return true;
 case kPoolActorQueryWrite:if(!player||!e._playerScript)return false;e._nativePlayer.life.query=e._playerScript->fields.queryFF4=r.a;return true;
 case kPoolPositionRead:if(player)o.p=e._playerPosition;else if(platform)o.p=_platformPosition;else return false;return true;
 case kPoolPositionWrite:if(platform){_platformPosition=r.p;return true;}if(player)return e.placePlayerScript(r.p,Math::Vector3d(0,e._playerYaw,0));return false;
 case kPoolYawRead:if(!player)return false;o.x=e._playerYaw;return true;
 case kPoolPlayerAlign:if(!player)return false;return e.placePlayerScript(r.p,Math::Vector3d(0,r.x,0));
 case kPoolActorPost:if(!player||!e._playerScript)return false;++_platformPosts;return e.publishPlayerScript();
 case kPoolFloorProbe:{
  if(!e._roomCollision)return false;
  CollisionExtendedQuery profile;profile.filter.options=15;profile.filter.groupMask=profile.filter.bucketMask=1;profile.filter.triangleMask=0xc000;
  CollisionLineSceneNotification notification;notification.bound=true;CollisionSceneSegmentResult result;
  if(!queryCollisionSceneSegment(e._roomCollision->lineScene,profile,notification,sourceCollisionLineConfig(),r.p,r.q,nullptr,nullptr,result))return false;
  o.a=result.classification!=0;o.x=result.point.y();return true;
 }
 case kPoolPlayerVirtual44:
  return player&&r.a==0&&r.b==0xffffffffU; //Native normal-player release follows the returned shared task.
 case kPoolRumbleStart:
  if(r.a!=0x18||r.b!=0xffffffffU||r.c!=1)return false;_platformRumble=true;return true; //Request retained; host haptic transport remains separate.
 case kPoolRumbleStop:_platformRumble=false;return true;
 case kPoolRoomSound:return e._sound->cabinEncounterSound(r.a,r.b,e._status);
 case kPoolAdrEnabled:if(r.a>=e._doors.size()||r.b>1)return false;e._doors[r.a].enabled=r.b;return true;
 case kPoolScenarioStart:{
  const uint index=_waterfall?2:1;
  if(r.a!=index||e._doors.size()<=index||!e._doors[index].enabled||e._doors[index].stage!=3||e._doors[index].room!=(_waterfall?1:2))return false;
  _scenarioDoor=index;return true; //Consume the queued source ADR after its caller returns.
 }
 case kPoolRemoveEvent:return _waterfall?(r.sourceEvent==106||r.sourceEvent==108):r.sourceEvent==104;
 default:e._status=Common::String::format("Unbound pool platform operation%u",uint(r.operation));return false;
 }
}
bool PoolNativeOwner::updatePlatform(uint32 elapsed){
 auto&e=_e;if(!_platformActive||!e._playerScript||!elapsed)return false;
 const auto fail=[&](){_failed=true;warning("HD pool platform update: %s",e._status.c_str());return false;};
 if(!advancePoolR301Task(_platformTask,MIN<uint32>(elapsed,100)*.03f,this))return fail();
 ++_platformTicks;
 //The source curve owns rootY. The selected idle still samples/advances once;
 //restore only its scripted world anchor after that normal model publication.
 const auto feet=e._playerPosition;const float yaw=e._playerYaw;
 if(!e.advancePlayerScript(elapsed)||!e.placePlayerScript(feet,Math::Vector3d(0,yaw,0)))return fail();
 if(!_platformTask.removed)return true;
 if(_platformRumble||!e.releasePlayerScript())return fail();
 _platformActive=false;e.publishNativePlayerClass(1,0,0,1);
 debug("HD pool platform: original event%u completed in%u ticks at playerY%.3f/platformY%.3f; queued ADR%d",_platformTask.event,_platformTicks,e._playerPosition.y(),_platformPosition.y(),_scenarioDoor);
 if(_scenarioDoor>=0){
  const uint destination=_waterfall?1:2;e.useDoor(-1,_scenarioDoor);
  if(e._stage!=3||e._room!=destination){e._status="Original lift ADR transition failed";return fail();}
 }else{
  if(_platformTask.event!=100&&_platformTask.event!=108)return fail();
  float ground;if(!floorHeight(e._collisionMesh,e._playerPosition.x(),e._playerPosition.z(),e._playerPosition.y(),1,1,ground)||fabsf(ground-e._playerPosition.y())>.01f){e._status="Shared lift did not finish on its queried floor";return fail();}
 }

 return true;
}
} }
