/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
namespace Reevengi { namespace HD {
bool LisaNativeActor::pairBody(const CabinNativeLifeBinding&binding,LisaPairActor&out){
 if(!binding.life||!binding.owner)return false;
 LisaPairActor next;next.packedCategory=binding.life->flags0C;
 next.identityBound=true;next.identityLow=binding.life->handle.low;next.identityHigh=binding.life->handle.high;
 for(const auto&actor:_engine._lisaNative)if(actor&&binding.owner==actor.get()&&binding.life==&actor->_life){
  if(!actor->bound())return false;
  next.body=actor->_body;next.body.position=actor->position();next.body.angles=actor->_euler;next.body.queryFlags=actor->_life.query;
  next.previousRootBound=true;next.previousRoot=actor->_previous10B0;
  next.addressOrder=uint64(reinterpret_cast<uintptr_t>(actor.get()));out=next;return true;
 }
 if(binding.life==&_engine._nativePlayer.life&&binding.owner==&_engine){
  // Intro/script/capture body mutations require their actual controller
  // owner. Do not reconstruct one from the normal player's initial shape.
  if(_engine._playerScript||(_engine._capture.active()&&_engine._capture.playerHeld)||_engine._playerDamage.reaction>=0||!_engine._progress.health){
   _engine._status="Lisa pair reached an unbound script/capture/pain/death body controller";return false;
  }
  const auto&player=_engine._nativePlayer;auto&body=next.body;
  body.bound=true;body.actor=player.life.handle.low;body.queryFlags=player.life.query;
  body.position=_engine._playerPosition;body.angles=Math::Vector3d(0,_engine._playerYaw,0);body.trig=kSourceModernPacked;
  body.root.offset=player.rootOffset1100;body.root.radius=player.radius1110;body.root.lower=player.radius1114;
  body.root.height=player.height1118;body.root.bone=player.rootBone111C;body.root.flags=player.rootFlags111E;
  body.attachedLow=player.attached1130.low;body.attachedHigh=player.attached1130.high;
  next.addressOrder=uint64(reinterpret_cast<uintptr_t>(&player));out=next;return true;
 }
 _engine._status="Lisa pair reached a registered actor without its live body owner";return false;
}
bool LisaNativeActor::bone(uint32 actor,uint16 id,bool&mapped,Math::Vector3d&point){
 if(!bound())return false;
 for(const auto&target:_engine._lisaNative)if(target&&target->_life.handle.low==actor&&target->bound())return target->bone(id,mapped,point);
 if(_engine._nativePlayer.life.handle.low==actor){
  LisaTargetView player;if(!currentPlayerTarget(player)||!player.actor)return false;
  mapped=false;for(const auto&b:_engine._bones)if(b.animationId==byte(id)){mapped=true;break;}
  return !mapped||targetBonePoint(player.actor,id,point);
 }
 _engine._status="Lisa pair bone has no current physical actor owner";return false;
}
bool LisaNativeActor::attached(uint32 low,uint32 high,LisaBodyAttached&out){
 if(!valid())return false;CabinNativeHandle handle;handle.low=low;handle.high=high;
 const auto binding=_engine._nativeActorLives.resolve4EC610(handle);
 if(!binding.life){out=LisaBodyAttached();return true;}
 LisaPairActor actor;if(!pairBody(binding,actor))return false;
 LisaBodyAttached result;result.present=true;result.identity=actor.body.actor;result.flags=actor.body.root.flags;result.position=actor.body.position;out=result;return true;
}
bool LisaNativeActor::queryBodyActors(uint32&returned){
 if(!bound())return false;
 //471250 clears its own contact/identity BEFORE the query8 gate, even
 // for a scripted actor. These are not the attachment at1130/1134.
 _body.pairContact11B0=0;_body.pairLow11B4=0xffffffffU;_body.pairHigh11B8=0xffff0000U;
 if(!_body.actorPresent||!(_life.query&8)){returned=0;return true;}
 Common::Array<CabinNativeLifeBinding> actors;
 if(!_engine._nativeActorLives.enumerate4EB650(3,6,0xffffffffU,_life.handle.low,true,actors,_engine._status))return false;
 uint32 result=0;
 for(const auto&binding:actors){
  result=0; //Source returns the LAST pair's result, not an OR of contacts.
  if(!binding.life||!binding.owner)return false;
  if(!(binding.life->query&1)||binding.owner==this||!(_life.query&8)||!(binding.life->query&8))continue;
  LisaPairActor self,other;CabinNativeLifeBinding own;own.life=&_life;own.owner=this;
  if(!pairBody(own,self)||!pairBody(binding,other)||!resolveLisaCirclePair(self,other,*this,result,_engine._status))return false;
  // Native moveOwn has already moved physical caches. Publish only the
  // body fields; never apply the returned delta a second time.
  _body=self.body;
 }
 if(_childParentControl.initialized)importSourceBodyFields();returned=result;return true;
}
bool LisaNativeActor::advanceSourceBody(){
 if(!bound()||!advanceYawnBodyDimensions(_dimensions))return false;
 _body.position=_motion.actor.position;_body.angles=_euler;_body.queryFlags=_life.query;
 _body.root.radius=_dimensions.radius;_body.root.lower=_dimensions.offset;
 uint32 ignored;if(!queryBodyActors(ignored))return false;
 bool changed;if(!sourceLisaMoved681390(_motion.actor.position,_previous10B0,_flags1440,changed,_engine._status))return false;
 if(changed){
  const bool ok=resolveLisaBodySkipOwner(_body,*this,_engine._status);
  if(_childParentControl.initialized)importSourceBodyFields();if(!ok)return false;
 }
 return true;
}
} }
