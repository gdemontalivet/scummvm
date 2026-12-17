/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ROUTEACTORQUERY_H
#define REEVENGI_HD_ROUTEACTORQUERY_H
#include "engines/reevengi/hd/routeactorregistry.h"
#include "engines/reevengi/hd/routeactorbox.h"
namespace Reevengi { namespace HD {
struct RouteActorQueryResult {
 bool hit=false;
 uint32 identity=0;
 Math::Vector3d point;
};
// Original4719d0, mode1: category5..6, all slots, forward registration order,
// active FF4 bit1, then470230's directed box test. The source stores squared
// distance in its accumulator but squares it again for the next comparison;
// this deliberately does not select the mathematically nearest intersection.
// A valid miss publishes the destination. Missing/malformed reached owners
// refuse atomically; rendering bounds never stand in for actor body data.
bool queryRouteActors(const RouteActorRegistry &registry,const Math::Vector3d &from,
 const Math::Vector3d &to,RouteActorQueryResult &result);
} }
#endif
