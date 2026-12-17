/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ROUTEACTORBOX_H
#define REEVENGI_HD_ROUTEACTORBOX_H
#include "common/scummsys.h"
#include "math/vector3d.h"
#include "engines/reevengi/hd/sourceeuler.h"
namespace Reevengi { namespace HD {
struct RouteActorBox {
 Math::Vector3d position,offset;
 float yaw=0,extentX=0,extentZ=0,extentY=0;
 byte shapeFlags=0;
 SourcePackedTrigBackend trig=kSourceLegacyPacked;
};
// Original470230 with query mode1. Actor111e bit2 selects the box; a
// nonbox is a valid miss. Shape dimensions/offset/yaw are live actor values,
// not rendering bounds. Six directed faces/two triangles retain source order.
// A miss writes point.X=to.X; triangle misses may also change point.Y/Z.
// Numeric refusal preserves both outputs; a successful calculation publishes
// the original first-hit point, or its original miss-side output effects.
bool queryRouteActorBox(const RouteActorBox &box,const Math::Vector3d &from,
 const Math::Vector3d &to,bool &hit,Math::Vector3d &point);
// Full470230 mode gate: bit1 selects the six box faces, bit2 selects the
// nonbox vertical root capsule. Capsule hits return the actor ROOT, not the
// closest ray point or animated body center. A mode-rejected box leaves the
// output untouched; a nonbox miss writes only destination.X.
bool queryRouteActorBody(const RouteActorBox &body,const Math::Vector3d &from,
 const Math::Vector3d &to,uint32 mode,bool &hit,Math::Vector3d &point);
} }
#endif
