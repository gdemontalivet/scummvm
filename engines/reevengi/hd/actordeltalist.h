/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ACTORDELTALIST_H
#define REEVENGI_HD_ACTORDELTALIST_H
#include "cabinnativelife.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
//Actual body10E0+1C0: eight32-byte source records, count at+2C0.
//Only represented fields are read/reset; vtable and reserved+C stay untouched.
struct ActorDeltaEntry {CabinNativeHandle target;Math::Vector3d delta;uint32 deltaW=0;};
struct ActorDeltaList {ActorDeltaEntry entries[8];uint32 count2C0=0;};
class ActorDeltaListHost {
public:
 virtual ~ActorDeltaListHost(){}
 //Actual4EC610 -> actual current actor10D0, without a second actor lookup.
 //Null is confirmed absent/stale; false is an unbound receiver class.
 virtual bool resolveDeltaAccumulator(CabinNativeHandle,Math::Vector3d *&)=0;
};
//Literal46FF10; each reached slot clears only AFTER its receiver/absence.
//Source index>=8 aliases entry0. No movement/cache/model/clock/RNG here.
bool publishActorDeltaList46FF10(ActorDeltaList&,ActorDeltaListHost&,Common::String&);
} }
#endif
