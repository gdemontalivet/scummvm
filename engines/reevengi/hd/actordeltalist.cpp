/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "actordeltalist.h"
#include "lisabodyframe.h"
namespace Reevengi { namespace HD {
bool publishActorDeltaList46FF10(ActorDeltaList&list,ActorDeltaListHost&host,Common::String&e){
 for(uint32 i=0;i<list.count2C0;++i){auto&entry=list.entries[i<8?i:0];Math::Vector3d *pending=nullptr;
  if(!host.resolveDeltaAccumulator(entry.target,pending)){e="46FF10 current target has no bound6811C0 owner";return false;}
  if(pending&&!accumulateLisaDisplacement6811C0(*pending,entry.delta,e))return false;
  entry.target=CabinNativeHandle();entry.delta=Math::Vector3d();entry.deltaW=0;
 }
 list.count2C0=0;e.clear();return true;
}
} }
