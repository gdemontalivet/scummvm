/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "playerscript.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool ProbeEngine::publishNativePlayerNormalWorld(){
 if(_playerScript||_bones.empty()||_playerBonePose.size()!=_bones.size()||_pose.size()!=_playerMesh.vertices.size()){
  _status="Normal player world publication lacks its actual current physical pose";return false;
 }
 SourceActorWorldState world;Math::Vector4d rotation;
 if(!sourceEuler78D510(kSourceActorConstructorOrder38,Math::Vector3d(0,_playerYaw,0),kSourceModernPacked,rotation,_status))return false;
 for(uint i=0;i<3;++i)world.position[i]=_playerPosition.getData()[i];for(uint i=0;i<4;++i)world.quaternion[i]=rotation.getData()[i];
 if(!sourceLocalMatrix78DFE0(world,_status)||!sourceModelWorld7F41D0(world,nullptr,0,nullptr,_status))return false;
 Common::SharedPtr<CabinParentPoseFrame> frame(new CabinParentPoseFrame());
 frame->modelClockAndHierarchyComplete=true;frame->epoch=_nativePlayer.normalWorldRevision+1;
 memcpy(frame->root.words,world.world.words,sizeof(frame->root.words));
 Math::Matrix4 root;for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)root(r,c)=world.world.words[c*4+r];
 for(uint b=0;b<_bones.size();++b){
  const byte id=_bones[b].animationId;
  if(id!=255){if(b>=255||frame->animationMap[id]!=255){_status="Normal player physical animation-ID map is invalid";return false;}frame->animationMap[id]=b;}
  const auto matrix=root*_playerBonePose[b];CabinSourceWorldMatrix physical;
  for(uint r=0;r<4;++r)for(uint c=0;c<4;++c){const float value=matrix(r,c);if(!std::isfinite(value)){_status="Normal player world joint is nonfinite";return false;}physical.words[c*4+r]=value;}
  frame->physicalJoints.push_back(physical);
 }
 _nativePlayer.normalPhysical=frame;_nativePlayer.normalRotation=rotation;_nativePlayer.normalWorldRevision=frame->epoch;return true;
}
bool ProbeEngine::requestNativePlayerPushYaw(float delta){
 const auto live=_nativeActorLives.resolve4EC610(_nativePlayer.life.handle);
 if(live.life!=&_nativePlayer.life||live.owner!=this||!live.life->present||!std::isfinite(delta)||fabsf(delta)>10000){_status="Deferred player yaw requires a current registered actor and finite source delta";return false;}
 //Original6A5130 overwrites1C48, not an accumulated angular impulse.
 _nativePlayer.deferredYaw1C48=delta;_nativePlayer.deferredFlags153C|=2;return true;
}
bool ProbeEngine::applyNativePlayerPushYaw(){
 auto&p=_nativePlayer;
 //Original6A5460 handles controller-request4 and translation1 BEFORE yaw.
 //These distinct services are not produced by this push-yaw owner. Refuse
 //rather than erase/acknowledge either service if another owner reaches them.
 if(p.deferredFlags153C&5){_status="Player common frame reached unbound queued movement/controller services";return false;}
 if(!(p.deferredFlags153C&2))return true;
 const auto live=_nativeActorLives.resolve4EC610(p.life.handle);
 if(live.life!=&p.life||live.owner!=this||!live.life->present){_status="Deferred player yaw lost its actual actor generation";return false;}
 const auto current=_playerScript?_playerScript->motion.actor.rotation:p.normalRotation;
 if(!_playerScript&&!p.normalPhysical){_status="Deferred yaw has no current normal player quaternion owner";return false;}
 Math::Vector3d angles;Math::Vector4d rotation;
 if(!sourceEuler78D2B0(kSourceActorConstructorOrder38,current,angles,_status))return false;
 volatile float heading=p.deferredYaw1C48+angles.y();
 if(!sourceYaw78DF50(kSourceActorConstructorOrder38,current,heading,kSourceModernPacked,rotation,_status))return false;
 if(_playerScript)_playerScript->motion.actor.rotation=rotation;else p.normalRotation=rotation;
 _playerYaw=heading;p.deferredYaw1C48=0;p.deferredFlags153C&=~2U;
 //Quaternion-only78DF50: no world/root cache, physical nodes or model clock.
 return true;
}
} }
