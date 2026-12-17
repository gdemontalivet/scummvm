/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "nativeplayerpush.h"
#include "engine.h"
#include "playerscript.h"
#include "motionframeevent.h"
#include "sourceeuler.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool NativePlayerPush::request(uint32 direction,uint32 category,uint32 identity){
 auto&e=_e;if(_active||_failed||e.playerScriptOwned()||!e._nativePlayer.controllerKnown||!e._progress.health||e._capture.active()||e._playerDamage.reaction>=0)return false;
 const auto player=e._nativeActorLives.resolve4EC610(e._nativePlayer.life.handle);
 if(player.life!=&e._nativePlayer.life||player.owner!=&e)return false;
 _state=PlayerPushState();_state.position=e._playerPosition;_state.bodyOffset=e._nativePlayer.rootOffset1100;
 if(!requestOriginalPlayerPush(_state,direction,category,identity,*this)){_failed=true;return false;}
 _active=true;return publish();
}
bool NativePlayerPush::publish(){
 auto&e=_e;e._playerPosition=_state.position;
 if(e._playerScript){
  if(!e._playerScript->directControl)return false;
  auto&s=*e._playerScript;s.motion.actor.position=_state.position;s.motion.actor.motionScale=_state.motionScale;
  s.fields.primary1430=_state.primary;s.fields.action1434=_state.action;s.fields.phase1438=_state.phase;s.fields.parameter143C=_state.parameter;
 }
 e.publishNativePlayerClass(_state.primary,_state.action,_state.phase,_state.parameter);
 if(_state.primary!=1||_state.action!=7)_active=false;
 return true;
}
bool NativePlayerPush::release(){
 if(!_active||_failed)return false;
 if(!releaseOriginalPlayerPush(_state,*this)||!publish()){_failed=true;return false;}return true;
}
bool NativePlayerPush::interrupt(){
 if(!_active)return true;
 auto&e=_e;if(e._sound)e._sound->stopShelfCue();
 if(e._playerScript&&e._playerScript->directControl&&!e.releasePlayerScript())return false;
 // The actual capture/pain/death controller publishes its own state in the
 // following normal player phase. Do not overwrite it with a push release.
 _active=false;return true;
}
bool NativePlayerPush::update(float units,uint32 input){
 if(!_active||_failed||!std::isfinite(units)||units<=0)return false;auto&e=_e;
 if(e._paused||e._focusPaused||e._gameMenuOpen||e._inventoryOpen||e._mapOpen||e._boxOpen||e._examineOpen||e._filesOpen||!e._dialogPages.empty()||e._saveMenuMode!=ProbeEngine::kSaveMenuNone)return false;
 if(((e._nativeControl.word30|e._nativeControl.word34)&1)||!(e._nativePlayer.life.query&0x20))return false;
 if(!e._progress.health||e._capture.active()||e._playerDamage.reaction>=0)return interrupt();
 if(!e._nativePlayer.controllerKnown||e._nativePlayer.primary1430!=1||e._nativePlayer.action1434!=7)return interrupt();
 _units=units;_state.position=e._playerPosition;_state.input=input;_state.bodyOffset=e._nativePlayer.rootOffset1100;
 if(!advanceOriginalPlayerPush(_state,e._stage,e._room,*this)||!publish()){_failed=true;return false;}return true;
}
bool NativePlayerPush::pushCall(PlayerPushState&s,const PlayerPushCall&r,PlayerPushReply&o){
 auto&e=_e;auto runtime=[&]()->CabinPlayerMotionRuntime*{return e._playerScript&&e._playerScript->directControl?&e._playerScript->motion:nullptr;};
 switch(r.operation){
 case kPushController:
  if(r.a!=1)return false;
  if(r.b!=7&&e._playerScript){if(!e._playerScript->directControl||!e.releasePlayerScript())return false;}
  e.publishNativePlayerClass(r.a,r.b,r.c,r.d);
  if(e._playerScript){auto&f=e._playerScript->fields;f.primary1430=r.a;f.action1434=r.b;f.phase1438=r.c;f.parameter143C=r.d;}
  return true;
 case kPushRootMatrix:{
  if(auto*m=runtime()){if(!m->currentWorldCache)return false;memcpy(o.matrix,m->currentWorldCache->root.words,sizeof(o.matrix));return true;}
  if(e.playerScriptOwned()||!e._nativePlayer.normalPhysical)return false;
  memcpy(o.matrix,e._nativePlayer.normalPhysical->root.words,sizeof(o.matrix));return true;
 }
 case kPushMotion:e._playerPosition=s.position;return e.assignPlayerControlledMotion(r.a,r.b,r.c,r.d);
 case kPushYawRead:{auto*m=runtime();if(!m)return false;Math::Vector3d angles;if(!sourceEuler78D2B0(kSourceActorConstructorOrder38,m->actor.rotation,angles,e._status))return false;o.x=angles.y();return true;}
 case kPushYawWrite:{auto*m=runtime();if(!m)return false;Math::Vector4d q;if(!sourceYaw78DF50(kSourceActorConstructorOrder38,m->actor.rotation,r.x,kSourceModernPacked,q,e._status))return false;m->actor.rotation=q;e._playerYaw=r.x;return true;}
 case kPushMotionComplete:{auto*m=runtime();if(!m)return false;uint result=0;if(!queryCabinPlayerMotionCompletion(*m,result,e._status))return false;o.a=result;return true;}
 case kPushFrameRead:if(auto*m=runtime()){o.x=m->controller.frame;return true;}return false;
 case kPushFrameCrossed:{auto*m=runtime();if(!m)return false;bool crossed=false;if(!crossedControllerMotionFrame(m->controller,&m->model,r.a,crossed))return false;o.a=crossed;return true;}
 case kPushSoundStart:{
  if(r.a!=1||r.b!=0x2d||r.c!=0x13||r.d!=1||!e._sound)return false;
  Math::Matrix4 joint;if(!e.playerScriptWorldJoint(0x13,false,joint))return false;_soundPoint=joint.getPosition();
  return e._sound->shelfCue();
 }
 case kPushSoundStop:if(r.a!=1||r.b!=0x2d||!e._sound)return false;e._sound->stopShelfCue();return true;
 case kPushVibration:
  // Retain the source feedback request just as the native platform controller
  // does. This backend exposes no force-feedback device API; its absent motor
  // does not participate in controller progression or animation completion.
  _lastVibration=r.a;++_vibrationRequests;return true;
 case kPushAnchor:return anchorOriginalPlayerPush(s,e._stage,e._room,_units,_anchor);
 default:return false;
 }
}
} }
