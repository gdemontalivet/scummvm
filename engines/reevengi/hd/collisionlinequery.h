/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONLINEQUERY_H
#define REEVENGI_HD_COLLISIONLINEQUERY_H
#include "engines/reevengi/hd/collisionlineframe.h"
#include "engines/reevengi/hd/collisionlinebounds.h"
namespace Reevengi { namespace HD {
struct CollisionRootLineResult {
 SbcLineResult object;
 CollisionQueryFrame frame;
 uint32 proxy=0,subobject=0,variant=0;
};
// Ordinary a44e50 static/root-frame stages (a428a0/a426a0), including exact
// short-box/long-segment registry and SBC traversal, masks, object gates and
// frame preparation. No enclosing-AABB replacement is used for long rays.
// Query owner cc is the source ordinary0; alternate-any1 is not this API.
// Secondary/custom-object, C8/C9/final-extra registries, notification and
// metadata/world publication are separate owners. This is not a complete
// scene-manager query. Null resources are skipped as in the source; malformed
// traversed data refuses instead of being reported as a clear ray.
// False conserves the entire selection; raw contact retains its chosen frame.
bool queryCollisionRootLine(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
 const CollisionPreparedLine &query,uint slotA,uint slotB,const Math::Vector3d &padding,
 CollisionRootLineResult &result);
} }
#endif
