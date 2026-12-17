/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::publishNativeDeltaList(ActorDeltaList&list){
 class Host final:public ActorDeltaListHost {
  ProbeEngine&_e;
 public:explicit Host(ProbeEngine&e):_e(e){}
  bool resolveDeltaAccumulator(CabinNativeHandle h,Math::Vector3d*&out)override{
   out=nullptr;const auto binding=_e._nativeActorLives.resolve4EC610(h);if(!binding.life)return true;
   for(const auto&actor:_e._lisaNative)if(actor&&actor->valid()&&actor->_created&&actor->_life.present&&binding.life==&actor->_life&&binding.owner==actor.get()){out=&actor->_displacement10D0;return true;}
   return false; //Other live classes need their actual root/cache owners.
  }
 }host(*this);
 Common::String error;if(!publishActorDeltaList46FF10(list,host,error)){_status=error;return false;}return true;
}
} }
