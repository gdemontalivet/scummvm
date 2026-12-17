/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONRESPONSE_H
#define REEVENGI_HD_COLLISIONRESPONSE_H
#include "engines/reevengi/hd/collisionquery.h"
#include "engines/reevengi/hd/collisionrecovery.h"
namespace Reevengi { namespace HD {
struct CollisionSelectionContext {
	CollisionSphereQuery query;
	CollisionRootSphereResult result;
};
// A view into the selected scope inside the query context. Both callback
// forms see the same scope, rather than separate copies that can diverge.
struct CollisionSelectionScope {
	CollisionQueryFrame &frame;
	uint32 &proxy,&subobject,&category,&variant;
	explicit CollisionSelectionScope(CollisionRootSphereResult &result) : frame(result.frame),
		proxy(result.selected.proxy),subobject(result.selected.subobject),
		category(result.selected.object.selected.sweep.category),variant(result.variant) {}
};
struct CollisionSelectionCallbacks {
	void *owner=nullptr;
	uint32 argument=0;
	// Native representation of the original thiscall receiver plus stack
	// arguments. A primary handler takes precedence over the fallback.
	void (*primary)(void *,CollisionSelectionScope &,uint32)=nullptr;
	void (*fallback)(void *,CollisionSelectionContext &,CollisionSelectionScope &,uint32)=nullptr;
};
// Original791e20 dispatch only: nonnull owner enables callbacks. Does not
// infer hit state, actor ownership or registered callback addresses.
void notifyCollisionSelection(const CollisionSelectionCallbacks &callbacks,CollisionSelectionContext &context);
// Selected-contact portion of793b20 after an ordinary root sphere query.
// Calls the profile notification before mapping its possibly changed scope
// and raw contact to the existing recovery arithmetic. Matrix A rotates
// normals WITHOUT normalization; translation applies only to the report point.
// previous is the external original argument, distinct from mutable query
// position; notification changes to query movement affect correction.
// Callbacks must operate on caller-staged owners; this cannot roll back
// arbitrary external callback side effects. Invalid numeric work conserves
// context/state. Query bounds, proxy lifetime and actor binding stay separate.
bool resolveCollisionRootRecoveryContact(const CollisionSurfaceRules &rules,const Math::Vector3d &previous,
	const CollisionSelectionCallbacks &callbacks,bool report,CollisionSelectionContext &context,CollisionRecoveryState &state);
// Ordinary root-SBC recovery query, reset, selected notification and world
// response of793b20. Uses a473f0 initial bounds and the subsequent per-object
// bound preparation. Extended profiles, custom/secondary/extra colliders and
// actor lifetime are still separate; callers must stage callback owners.
bool recoverCollisionRootSphere(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
	uint slotA,uint slotB,const CollisionSurfaceRules &rules,uint16 mode,float tolerance,bool frontOnly,
	const CollisionSelectionCallbacks &callbacks,bool report,CollisionSelectionContext &context,CollisionRecoveryState &state);
} }
#endif
