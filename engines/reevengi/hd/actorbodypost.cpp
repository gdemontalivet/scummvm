/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "actorbodypost.h"
namespace Reevengi { namespace HD {
bool postActorBody5E2D70(const GameControlWords&g,ActorBodyPostHost&host,Common::String&e){
 if(g.suppressesActorPost()){e.clear();return true;}
 if(!host.deferred5F68F0(e)||!host.deltas46FF10(e)||!host.messages475D50(e)||!host.capture4E52E0(e)||!host.controller1574(e)||!host.controller1570(e))return false;
 e.clear();return true;
}
} }
