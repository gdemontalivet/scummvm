/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanativeplayer.h"
#include "lisanative.h"
#include "lisanativechain.h"
#include "cabinchildcontrol.h"
#include "playerscript.h"
#include "sourceeuler.h"
#include "playerclassification.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::retireNativePlayer(){
 auto&life=_nativePlayer.life;
 if((life.handle.high>>16)!=0xffffU){
  if(!_nativeActorLives.unregister4EC260(life,_status))return false;
  life.handle.high|=0xffff0000U;
 }
 cabinNativeMarkRemovedFlags5356A0(life);life.present=false;return true;
}
bool ProbeEngine::bindNativePlayer(){
 if(!retireNativePlayer())return false;
 _nativePlayer=LisaNativePlayer();auto&life=_nativePlayer.life;
 _nativePlayer.character1580=_playerCharacter;
 _nativePlayer.previousPosition=_playerPosition;
 _nativePlayer.home10C0=_playerPosition;
 cabinNativeConstructIdentity5F66C0(_nativeActorSerial,life);
 //4FAE90 ->5F68D0(1);4E5AD0/4E8C90 requests player execution group12.
 cabinNativeIdentityBits(life,0xfffffc7fU,0x60U);life.handle.high=0xffff0001U;
 life.present=true;life.flags0C=1|0xc00U|(12U<<3);life.query=0x2f;
 bool registered=false;
 if(!_nativeActorLives.register4EC3A0(life,this,life.handle.low,1,registered,_status)||!registered){life.present=false;return false;}
 return _playerScript||publishNativePlayerNormalWorld();
}
void ProbeEngine::publishNativePlayerClass(uint32 primary,uint32 action,uint32 phase,uint32 parameter){
 const auto live=_nativeActorLives.resolve4EC610(_nativePlayer.life.handle);
 if(live.owner!=this||live.life!=&_nativePlayer.life||!live.life->present)return;
 _nativePlayer.primary1430=primary;_nativePlayer.action1434=action;_nativePlayer.phase1438=phase;_nativePlayer.parameter143C=parameter;_nativePlayer.controllerKnown=true;
 _nativePlayer.playerState1A40=sourcePlayerState1a40(int32(_progress.health),primary,action,phase,parameter);
 _nativePlayer.playerState1A40Known=true;
}
bool ProbeEngine::nativePlayerView(CabinChildActorView&out){
 out=CabinChildActorView();if(!_roomMode||_customRoom)return true;
 const auto binding=_nativeActorLives.resolve4EC610(_nativePlayer.life.handle);
 if(!binding.life)return true;
 if(binding.life!=&_nativePlayer.life||binding.owner!=this)return false;
 out.present=true;out.identity=_nativePlayer.life.token();out.position=_playerPosition;out.query=_nativePlayer.life.query;
 out.busy13D8=(_capture.active()&&_capture.playerHeld)||_playerDamage.reaction>=0;
 out.rejectTimer13E0=_playerDamage.invulnerability;
 if(_playerScript){out.query=_playerScript->fields.queryFF4;out.busy13D8=_playerScript->fields.busy13D8;}
 return true;
}
bool LisaNativeActor::currentPlayerTarget(LisaTargetView&out){
 CabinChildActorView player;if(!_engine.nativePlayerView(player))return false;
 if(!player.present){out=LisaTargetView();return true;}
 const auto identity=_engine._nativePlayer.life.handle;
 for(const auto&reference:_engine._nativePlayerReferences){
  const auto binding=_engine._nativeActorLives.resolve4EC610(reference->identity);
  if(binding.life==&_engine._nativePlayer.life&&binding.owner==&_engine)return resolveTarget(reference.get(),out);
 }
 Common::SharedPtr<LisaNativePlayerReference> reference(new LisaNativePlayerReference(identity));
 _engine._nativePlayerReferences.push_back(reference);return resolveTarget(reference.get(),out);
}
bool LisaNativeActor::resolveTarget(LisaActorHandle requested,LisaTargetView&out,CabinNativeHandle *identity){
 if(!requested){out=LisaTargetView();if(identity)*identity=CabinNativeHandle();return true;}
 if(_chain&&requested==_chain.get()){
  const auto handle=_chain->life().handle;const auto binding=_engine._nativeActorLives.resolve4EC610(handle);
  if(!binding.life){out=LisaTargetView();if(identity)*identity=handle;return true;}
  if(binding.life!=&_chain->life()||binding.owner!=_chain.get())return false;
  LisaTargetView result;result.actor=requested;result.query=binding.life->query;result.position=_chain->joints().empty()?_motion.actor.position:_chain->joints()[0].getPosition();out=result;if(identity)*identity=handle;return true;
 }
 // Compare against owned addresses BEFORE dereferencing. Unknown references
 // are unbound; owned references with retired identities are valid absence.
 for(const auto&reference:_engine._nativePlayerReferences)if(reference.get()==requested){
  const auto handle=reference->identity;
  const auto binding=_engine._nativeActorLives.resolve4EC610(handle);
  if(!binding.life){out=LisaTargetView();if(identity)*identity=handle;return true;}
  if(binding.owner!=&_engine||binding.life!=&_engine._nativePlayer.life)return refuse(kLisaResolveTarget);
  CabinChildActorView player;if(!_engine.nativePlayerView(player)||!player.present)return false;
  // Ordinary native pain/death and the current scripted controller are real
  // owners. A captured primary is not exposed as an invented normal action.
  if(!_engine._playerScript&&_engine._capture.active()&&_engine._capture.playerHeld)return refuse(kLisaResolveTarget);
  LisaTargetView result;result.actor=requested;result.position=player.position;result.previousPosition=_engine._nativePlayer.previousPosition;
  result.yaw=_engine._playerYaw;result.health=_engine._progress.health;
  result.damageFlags=player.busy13D8;result.damageValue=player.rejectTimer13E0;result.query=player.query;
  result.main=_engine._playerScript?_engine._playerScript->fields.primary1430:!result.health?3:_engine._playerDamage.reaction>=0?2:1;
  // FC4 includes a cached registry slot.4EC610 may resolve through its
  // original serial/category fallback after the SAME actor re-registers.
  out=result;if(identity)*identity=binding.life->handle;return true;
 }
 return refuse(kLisaResolveTarget);
}
bool LisaNativeActor::targetBonePoint(LisaActorHandle handle,uint16 id,Math::Vector3d&point){
 LisaTargetView target;CabinNativeHandle identity;if(!resolveTarget(handle,target,&identity)||!target.actor)return false;
 if(identity.low!=_engine._nativePlayer.life.handle.low||identity.high!=_engine._nativePlayer.life.handle.high)return false;
 if(_engine._playerScript){Math::Matrix4 joint;if(!_engine.playerScriptWorldJoint(id,false,joint))return false;point=joint.getPosition();return true;}
 // Actual current ordinary-player physical pose plus its source actor world.
 // Animation IDs address the MOD map; an absent ID falls back to actor root.
 Math::Vector4d rotation;if(!sourceEuler78D510(kSourceActorConstructorOrder38,Math::Vector3d(0,_engine._playerYaw,0),kSourceModernPacked,rotation,_engine._status))return false;
 SourceActorWorldState world;for(uint k=0;k<3;++k)world.position[k]=_engine._playerPosition.getData()[k];for(uint k=0;k<4;++k)world.quaternion[k]=rotation.getData()[k];
 if(!sourceLocalMatrix78DFE0(world,_engine._status)||!sourceModelWorld7F41D0(world,nullptr,0,nullptr,_engine._status))return false;
 Math::Matrix4 actor;for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)actor(r,c)=world.world.words[c*4+r];
 for(uint b=0;b<_engine._bones.size();++b)if(_engine._bones[b].animationId==byte(id)){if(b>=_engine._playerBonePose.size())return false;point=(actor*_engine._playerBonePose[b]).getPosition();return true;}
 point=actor.getPosition();return true;
}
bool ProbeEngine::lisaMessagesPending()const{for(const auto&sender:_lisaNative)if(sender&&!sender->_playerMessages.empty())return true;return false;}
void ProbeEngine::prepareLisaPlayerMessageFields(){
 auto&ingress=_nativePlayer.ingress;
 //Canonical Progress clamps HP at0; retain the actual signed source HP
 //across sender queues/frames until its current player owner changes it.
 if(ingress.health>=0||_progress.health)ingress.health=_progress.health;
 ingress.statusFlags=_progress.poisonFlags;ingress.heading=_playerYaw;
 ingress.invulnerability=_playerDamage.invulnerability;
 ingress.latch=(_capture.active()&&_capture.playerHeld)||_playerDamage.reaction>=0;
}
bool ProbeEngine::drainLisaPlayerHits(){prepareLisaPlayerMessageFields();for(const auto&sender:_lisaNative)if(sender&&!dispatchLisaPlayerMessages(*sender))return false;return true;}
bool ProbeEngine::dispatchLisaPlayerMessages(LisaNativeActor&sender){
 //475D50 uses its sender's list even if5F68F0 removed that sender earlier
 //in this SAME post.475C00 resolves only the target; no attacker alive gate.
 auto&messages=sender._playerMessages;auto&native=_nativePlayer;auto&ingress=native.ingress;
 bool animate=false;
 for(uint i=0;i<messages.size();++i){
  const auto packet=messages[i]; //Source handler may append to this same list.
  const auto resolved=_nativeActorLives.resolve4EC610(packet.target);
  if(!resolved.life)continue; //Source475C00 ignores a confirmed stale target.
  if(resolved.life!=&native.life||resolved.owner!=this)return false;
  bool accepted=false;
  if(packet.family==3){
   PlayerDirectDamageState target;target.bound=target.present=true;target.identityLow=native.life.handle.low;target.identityHigh=native.life.handle.high;target.health=ingress.health;
   if(!receivePlayerDirectDamage(_progress,target,packet.direct,_campaignRandom,accepted))return false;
   ingress.health=target.health;native.receivedDirect+=accepted;
  }else if(packet.family==4){
   if(!receivePlayerHit(_progress,ingress,packet.contact,_campaignRandom,accepted))return false;
   if(accepted){
    const uint action=_progress.health?ingress.action:6;
    if(!validDamageReaction(action)){_status="Lisa reaction has no current player action owner";return false;}
    _playerDamage.reaction=action;_playerDamage.frame=0;_playerDamage.invulnerability=ingress.invulnerability;
    _motionIndex=damageMotion(action);_motionFrame=0;_motionBlend=LocomotionBlend();
    _knife=KnifeState();_handgun=HandgunState();_handgunReload=false;_knifeInput=KnifeInput();_running=false;
    if(action<6&&(!_sound||!_sound->playerCombatCue(playerPainCue(_campaignRandom))))return false;
    animate=true;++native.receivedContact;
   }
  }else return false;
 }
 Common::Array<LisaNativePlayerPacket> empty;messages.swap(empty); //475A50(1) releases list storage.
 return !animate||updatePose();
}
} }
