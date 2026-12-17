/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONQUERY_H
#define REEVENGI_HD_COLLISIONQUERY_H
#include "engines/reevengi/hd/collisionqueryframe.h"
#include "engines/reevengi/hd/collisionregistry.h"
namespace Reevengi { namespace HD {
struct CollisionRootSphereResult {
	CollisionRegistrySphereResult selected;
	CollisionQueryFrame frame;
	// Selected query base origin, not the sphere centre. Local to frame A.
	Math::Vector3d position,movement;
	// Original selected scope+18. Ordinary SBC scope constructors leave it
	// zero, including for moving proxies. It is not the stationary byte.
	uint32 variant=0;
};
// Original static then root-transformed stages of a44e50, including its
// options4 gate, a428a0/a426a0 enumeration and ordinary single-object SBC
// sphere folds for profile kind0. Kinds1/2 also change narrow-phase callbacks
// and are refused here until those executors are bound. Bounds derive from
// the supplied sphere; explicit
// query-shape overrides, custom subobject frames, secondary/extra stages and
// selected notifications are separate. Retains raw selected contact/plane
// alongside its frame; it does not yet apply world-space movement response.
// False conserves the entire result, even after earlier valid candidates.
bool queryCollisionRootSphere(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
	const CollisionSphereQuery &query,uint slotA,uint slotB,const CollisionSurfaceRules &rules,
	uint16 mode,float tolerance,bool frontOnly,bool recovery,CollisionRootSphereResult &result);
// Same ordinary stages with the owner's initial query box (e.g. a473f0
// recovery bounds). Static object preparation rewrites the shared box before
// later resource checks/buckets; each bucket traversal uses its own snapshot.
// This is not the original b4 explicit-shape-override/secondary pipeline.
bool queryCollisionRootSphereFromBounds(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
	const CollisionSphereQuery &query,const CollisionBox &initialBounds,uint slotA,uint slotB,const CollisionSurfaceRules &rules,
	uint16 mode,float tolerance,bool frontOnly,bool recovery,CollisionRootSphereResult &result);
} }
#endif
