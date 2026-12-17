/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONLINEBOUNDS_H
#define REEVENGI_HD_COLLISIONLINEBOUNDS_H
#include "engines/reevengi/hd/collisionregistry.h"
namespace Reevengi { namespace HD {
// Original6e32c0/6e32e0 boolean box/ordered-segment predicate. Keeps the
// source squared tiny-segment gate, .001 normalized parallel threshold and
// X/Z/Y interval order. This is not an enclosing-AABB approximation.
// Invalid numeric inputs conserve hit; a valid miss sets it false.
bool collisionLineIntersectsBox(const CollisionBox &box,const Math::Vector3d &first,
 const Math::Vector3d &second,bool &hit);
// Originala5f880 binary-tree traversal. Tests root and each child with the
// segment predicate, pushes left then right, and enumerates every leaf in
// right-first order. Callers own per-proxy filtering/notification semantics.
bool queryCollisionLineRegistryTree(const CollisionRegistryTree &tree,
 const Math::Vector3d &first,const Math::Vector3d &second,uint proxyCount,
 Common::Array<uint> &proxies);
} }
#endif
