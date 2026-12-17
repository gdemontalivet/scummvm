/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/poolnative.h"
#include "engines/reevengi/hd/poolr301.h"
#include "engines/reevengi/hd/playerscript.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
int PoolNativeOwner::currentLadder()const{return ladderAt(_e._playerPosition,_e._playerYaw);}
int PoolNativeOwner::ladderAt(const Math::Vector3d&feet,float yaw)const{
 const auto&e=_e;
 if(!_loaded||!_viewDrained||busy()||e._customRoom||e._stage!=3||e._room!=1)return -1;
 for(uint i=0;i<4&&i<e._events.size();++i){const auto&a=e._events[i];
  if(a.type!=7||a.number>=4||!a.enabled||a.areaType!=17||a.polygon.size()!=4)continue;
  //47FE80/46C060 selects the55-unit forward POINT for authored flags11.
  //These ladders never get the item-owner's segment flag40.
  const auto point=feet+Math::Vector3d(sinf(yaw)*55,0,cosf(yaw)*55);
  const int band=int(point.y()*.02f+.125f);
  if(a.height&&(band<a.floor||band>=a.floor+int(a.height)))continue;
  if(insidePolygon(a.polygon,point.x(),point.z()))return i;
 }
 return -1;
}
int ProbeEngine::currentPoolLadder()const{return _poolNative?_poolNative->currentLadder():-1;}
bool PoolNativeOwner::startLadder(uint event){
 auto&e=_e;
 if(currentLadder()!=int(event)||e.playerScriptOwned()||e._playerDamage.reaction>=0||!e._progress.health)return false;
 const auto&a=e._events[event];Math::Vector3d vector;
 if(!poolR301LadderVector(a.number,vector)||a.value>3)return false;
 const float yaw=float(a.value)*1.5707963705062866f;
 volatile float scaled=vector.y()*.009999999776482582f;
 const int32 height=int8(int32(scaled));
 for(uint clip=8;clip<=13;++clip)if(clip>=e._motions.size()||!e._motions[clip].frames)return false;
 for(uint cue:{0x62U,0x63U})if(!e._sound->prepareRoomCue(cue,e._status))return false;
 // Enter the already selected player/bank at its actual current motion/frame.
 // The source action then captures its ordinary four-frame transition.
 _savedQuery=e._nativePlayer.life.query;
 if(!e.assignPlayerScript(e._motionIndex,uint(e._motionFrame),0x11,0))return false;
 _climb=PlayerClimbState();_climb.position=e._playerPosition;_climb.yaw=e._playerYaw;
 _climb.queryFF4=_savedQuery;_climb.character1580=e._playerCharacter;
 if(!requestPlayerClimb(_climb,Math::Vector3d(vector.x(),yaw,vector.z()),height,*this)){
  e.releasePlayerScript();return false;
 }
 _climbing=true;_failed=false;_ladderEvent=event;_ladderTicks=0;
 e._playerScript->equipmentVisible=false;
 e._knife=KnifeState();e._handgun=HandgunState();e._knifePose.clear();e._handgunPose.clear();e._running=false;
 memset(e._keys,0,sizeof(e._keys));e._knifeInput=KnifeInput();
 debug("HD pool ladder: begin AEV%u vector%u height%d feet%.3f,%.3f,%.3f yaw%.3f",event,a.number,height,e._playerPosition.x(),e._playerPosition.y(),e._playerPosition.z(),yaw);
 return true;
}
bool PoolNativeOwner::publishClimb(){
 auto&e=_e;if(!e._playerScript)return false;
 auto&f=e._playerScript->fields;
 f.primary1430=_climb.primary1430;f.action1434=_climb.action1434;f.phase1438=_climb.phase1438;f.parameter143C=_climb.parameter143C;
 f.busy13D8=_climb.busy13D8;f.queryFF4=_climb.queryFF4;
 e._nativePlayer.life.query=_climb.queryFF4;
 e.publishNativePlayerClass(f.primary1430,f.action1434,f.phase1438,f.parameter143C);
 return e.placePlayerScript(_climb.position,Math::Vector3d(0,_climb.yaw,0));
}
bool PoolNativeOwner::climbCall(PlayerClimbState&s,const PlayerClimbRequest&r){
 auto&e=_e;_climb=s;if(!publishClimb())return false;
 switch(r.operation){
 case kPlayerClimbMotion:return e.assignPlayerScript(r.a,r.b,r.c,r.d);
 case kPlayerClimbMotionFlags:e._playerScript->motion.controller.flags=r.a;return true;
 case kPlayerClimbQueryAnd:e._playerScript->fields.queryFF4&=r.a;e._nativePlayer.life.query&=r.a;return true;
 case kPlayerClimbQueryOr:e._playerScript->fields.queryFF4|=r.a;e._nativePlayer.life.query|=r.a;return true;
 case kPlayerClimbController:{auto&f=e._playerScript->fields;f.primary1430=r.a;f.action1434=r.b;f.phase1438=r.c;f.parameter143C=r.d;e.publishNativePlayerClass(r.a,r.b,r.c,r.d);return true;}
 case kPlayerClimbGameFlagClear:if(r.a>=32)return false;e._nativeControl.word2C&=~(1U<<r.a);return true;
 case kPlayerClimbBodyShape:
  if(r.c)return false;e._nativePlayer.radius1110=r.a;e._nativePlayer.radius1114=r.b;return true;
 case kPlayerClimbSound:{
  Math::Matrix4 joint;if(!e.playerScriptWorldJoint(r.b,false,joint))return false;
  if(!e._sound->roomCue(r.a))return false;++_ladderSounds;return true;
 }
 default:return false;
 }
}
bool PoolNativeOwner::climbMarker(uint frame,bool&crossed){
 if(!_e._playerScript)return false;auto&m=_e._playerScript->motion;
 return crossedControllerMotionFrame(m.controller,&m.model,frame,crossed);
}
bool PoolNativeOwner::climbModelStatus(uint16&status){
 if(!_e._playerScript)return false;auto&m=_e._playerScript->motion;uint result=0;
 if(!queryCabinPlayerMotionCompletion(m,result,_e._status))return false;status=m.model.slots[0].status;return true;
}
bool PoolNativeOwner::updateLadder(uint32 elapsed){
 auto&e=_e;if(!_climbing||!elapsed||!e._playerScript||e._mapOpen)return false;
 const auto fail=[&](){_failed=true;warning("HD pool ladder update: %s",e._status.c_str());return false;};
 _climb.position=e._playerPosition;_climb.yaw=e._playerYaw;
 if(!advancePlayerClimb(_climb,0x301,MIN<uint32>(elapsed,100)*.03f,*this)||!publishClimb()||!e.advancePlayerScript(elapsed))return fail();
 ++_ladderTicks;_climb.position=e._playerPosition;_climb.yaw=e._playerYaw;
 if(_climb.action1434==0){
  // The original controller enables the floor body here. Use the room's
  // actual floor under the resulting model root, never a guessed endpoint.
  float y;if(!floorHeight(e._collisionMesh,e._playerPosition.x(),e._playerPosition.z(),e._playerPosition.y(),35,40,y)){e._status="Ladder animation did not finish on a supported room floor";return fail();}
  auto feet=e._playerPosition;feet.y()=y;
  if(!e.placePlayerScript(feet,Math::Vector3d(0,e._playerYaw,0))||!e.releasePlayerScript())return fail();
  e._nativePlayer.life.query=_climb.queryFF4;_climbing=false;
  e.publishNativePlayerClass(1,0,0,1);
  debug("HD pool ladder: complete AEV%u ticks%u feet%.3f,%.3f,%.3f",_ladderEvent,_ladderTicks,feet.x(),feet.y(),feet.z());
 }
 if(e._automaticCamera){const int cut=selectCamera(e._cameraRegions,e._playerPosition,e._cameraIndex);if(cut!=int(e._cameraIndex)&&!e.loadBackground(cut))return fail();}
 return true;
}
} }
