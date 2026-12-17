/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ATTICROUTEACTORS_H
#define REEVENGI_HD_ATTICROUTEACTORS_H
#include "engines/reevengi/hd/routeactorbox.h"
#include "engines/reevengi/hd/routeactorregistry.h"
#include "engines/reevengi/hd/room.h"
namespace Reevengi { namespace HD {
struct ProgressState;
// Chrisr210's two authored item actors only. This is not proof that every
// other category5/6 helper is absent from the live room. Synchronize between
// queries; registry body pointers remain owned by this nonmoving instance.
class AtticRouteActors {
 RouteActorBox _bodies[2];
 RouteActorRegistry _registry;
 AtticRouteActors(const AtticRouteActors &);
 AtticRouteActors &operator=(const AtticRouteActors &);
public:
 AtticRouteActors() {}
 // Exact mask127/event0/page17 first, then allowed shells18/event4/page20.
 // Collected owners disappear; missing uncollected or unknown metadata
 // refuses without changing prior registry, bodies or pointer identities.
 bool synchronize(const Common::Array<RoomPickup> &pickups,const ProgressState &progress);
 const RouteActorRegistry &registry() const {return _registry;}
};
} }
#endif
