/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONROOTMOTION_H
#define REEVENGI_HD_COLLISIONROOTMOTION_H
#include "engines/reevengi/hd/collisionresponse.h"
namespace Reevengi { namespace HD {
// Connect7971f0's numerical owner to ordinary kind0 root-SBC sphere queries,
// selected notifications, world contact data and793fc0 sphere recovery.
// The original profile (including its low16 mode) supplies both recovery
// calls; the overlap copy only resets unused vector W components. Query
// passes use the evolving owner filterFlags. Final796a10 sphere validation
// constructs a fresh owner with the saved profile and CB disabled. The
// caller's state.slide.adjustContact supplies original profile C3. Callbacks
// require caller-staged owners. Missing extended/variant executors refuse,
// preserving state; actor profiles and resource lifetimes remain explicit.
bool resolveCollisionRootSphereMotion(const CollisionStaticRegistry &registry,
	const CollisionRegistryFilter &filter,uint slotA,uint slotB,bool frontOnly,
	const CollisionSelectionCallbacks &callbacks,const CollisionMotionConfig &config,
	CollisionMotionState &state);
struct CollisionSplitSphereState {
	// Input target and current owner frame slots; successful796780 restores
	// the slots to0/2. The caller owns and commits this frame-selection state.
	Math::Vector3d position;
	uint slotA=0,slotB=2;
	bool adjustContact=false; // Original saved profile C3.
	uint32 flags=0,firstFlags=0;
	uint firstSlides=0,secondIterations=0,queries=0,slides=0;
};
// Original796780 two fresh sphere owners. Preserve the original requested
// displacement for the second target; only a nonzero first result replaces
// the second iteration budget with max(minimumIterations,first slide count).
// Copies the profile before the first query, refreshing only its primary
// handler after a first hit. Failure preserves state, with staged callback
// owners still required for external side effects.
bool resolveCollisionSplitSphereMotion(const CollisionStaticRegistry &registry,
	const CollisionRegistryFilter &filter,bool frontOnly,const CollisionSelectionCallbacks &callbacks,
	const CollisionMotionConfig &config,const Math::Vector3d &previous,uint minimumIterations,float split,
	CollisionSplitSphereState &state);
// Original799090 setup: copied profile,791d70(0,.1), then796780(3,.5).
// This supplies the facade used by Yawn, not its actor/default profile.
bool resolveCollisionSlidingSphereMotion(const CollisionStaticRegistry &registry,
	const CollisionRegistryFilter &filter,bool frontOnly,const CollisionSelectionCallbacks &callbacks,
	const CollisionMotionConfig &config,const Math::Vector3d &previous,CollisionSplitSphereState &state);
} }
#endif
