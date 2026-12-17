/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisanativelegs.h"
#include "engine.h"
#include "lisanative.h"
#include "lisanativechild.h"
#include "lisanativechain.h"
#include "actorremoval.h"
#include "cabinnativepost.h"
namespace Reevengi { namespace HD {
class NativeActorRemovalHost final:public LisaMainRemovalHost,public CabinNativeRemovalHost {
 ProbeEngine&_engine;CabinNativeLife&_life;ActorRemovalFields&_fields;LisaNativeLeg1570*_legs;LisaNativeActor*_main;
public:
 NativeActorRemovalHost(ProbeEngine&e,CabinNativeLife&life,ActorRemovalFields&f,LisaNativeLeg1570*legs,LisaNativeActor*main):_engine(e),_life(life),_fields(f),_legs(legs),_main(main){}
 bool effectManager(bool&,Common::String&e)override{e="Reached1610 effect handles need the actual4D6AF0 manager";return false;}
 bool removeEffect(SourceEffectHandle,Common::String&e)override{e="Reached effect virtual3C is unbound";return false;}
 bool remove1570(Common::String&)override{return !_legs||_legs->removeVirtual3C();}
 bool remove1574(Common::String&e)override{if(!_fields.controller1574)return true;e="Reached retained1574 virtual3C is unbound";return false;}
 bool actorManager(bool&present,Common::String&)override{present=true;return true;} //Actual Engine registry exists.
 bool removeActor(CabinNativeHandle h,bool&found,Common::String&e)override{return _engine.removeNativeActorHandle3C(h,found,e);}
 bool removeLinkedFB4(Common::String&e)override{if(!_fields.linkedFB4)return true;e="Reached linkedFB4 virtual3C is unbound";return false;}
 bool removeBase681400(Common::String&e)override{return removeCabinNative5F6880(_life,&_engine._nativeActorLives,*this,e);}
 bool removePointer17C8(uint i,Common::String&e)override{if(!_main)return false;return _engine.removeNativePointer17C8(*_main,i,e);}
};
bool ProbeEngine::removeNativeLisaMain3C(LisaNativeActor&actor){
 if(!actor.valid()||!actor._created||!actor._life.present)return false;
 NativeActorRemovalHost host(*this,actor._life,actor._removal,actor._legs.get(),&actor);Common::String error;
 if(!removeLisaMain5B4020(actor._removal,actor._chain1738,host,error)){if(!error.empty())_status=error;return false;}return true;
}
bool ProbeEngine::removeNativeLisaChild3C(LisaNativeChild&child){
 if(!child._alive||child._retired)return false;
 NativeActorRemovalHost host(*this,child._life,child._removal,nullptr,nullptr);Common::String error;
 if(!removeActorCommon5E26B0(child._removal,host,error)){if(!error.empty())_status=error;return false;}return true;
}
bool ProbeEngine::removeNativeActorHandle3C(CabinNativeHandle handle,bool&found,Common::String&e){
 const auto binding=_nativeActorLives.resolve4EC610(handle);found=bool(binding.life);if(!found)return true;
 for(auto&actor:_lisaNative)if(actor){
  if(binding.life==&actor->_life&&binding.owner==actor.get())return removeNativeLisaMain3C(*actor);
  if(actor->_chain&&binding.life==&actor->_chain->life()&&binding.owner==actor->_chain.get())return actor->_chain->removeVirtual3C();
  for(auto&child:actor->_children)if(child&&binding.life==&child->_life&&binding.owner==child.get())return removeNativeLisaChild3C(*child);
  for(auto&child:actor->_removedChildren)if(child&&binding.life==&child->_life&&binding.owner==child.get())return removeNativeLisaChild3C(*child);
 }
 e="Reached actor virtual3C requires its actual retained owner";return false;
}
bool ProbeEngine::removeNativePointer17C8(LisaNativeActor&actor,uint i,Common::String&){
 if(i>=5)return false;auto child=actor._children[i];if(!child)return true;
 if(!removeNativeLisaChild3C(*child))return false;
 actor._removedChildren.push_back(child);actor._children[i].reset();return true;
}
} }
