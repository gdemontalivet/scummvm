/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ACTORBODYPOST_H
#define REEVENGI_HD_ACTORBODYPOST_H
#include "gamecontrol.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
class ActorBodyPostHost {
public:
 virtual ~ActorBodyPostHost(){}
 virtual bool deferred5F68F0(Common::String&)=0;
 virtual bool deltas46FF10(Common::String&)=0;
 virtual bool messages475D50(Common::String&)=0;
 virtual bool capture4E52E0(Common::String&)=0;
 virtual bool controller1574(Common::String&)=0;
 virtual bool controller1570(Common::String&)=0;
};
// Whole5E2D70 ->572B10 ->681B40 orchestration. The global gate is read
// once, before ANY actor access. Invoking3C does not end this entered post.
// Concrete leaves must use the retained actor and actual current receivers.
// No20/24 clock, AI, allocation, scheduler or implicit player preparation.
bool postActorBody5E2D70(const GameControlWords&,ActorBodyPostHost&,Common::String&);
} }
#endif
