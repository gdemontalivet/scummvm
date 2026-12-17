/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONMOTION_H
#define REEVENGI_HD_COLLISIONMOTION_H
#include "engines/reevengi/hd/collisionslide.h"
#include "engines/reevengi/hd/collisiontree.h"
namespace Reevengi { namespace HD {
struct CollisionMotionShape {
	uint type=5; // Original5 sphere,6 capsule,7 box.
	Math::Vector3d first,second;
	float radius=0;
};
struct CollisionMotionConfig {
	CollisionSlideInput slide;
	CollisionMotionShape shape;
	uint iterations=0,overlapRetries=0;
	float margin=0,overlapAllowance=0;
	float speedBoundary=0,slowDot=0,fastDot=0,smallMotionSquared=0;
	float finalMotionSquared=0,finalDot=0;
	bool optionC1=false,optionC6=false,optionCB=false;
	uint frameKind=0,frameLevels=0;
	// The source frame owner supplies the first-pass additional bounds.
	// Its swept sphere/axis getters and transforms are not guessed here.
	bool hasFrameBounds=false;
	CollisionBox frameBounds;
};
struct CollisionMotionContact {
	CollisionSlideInput proxy;
	bool hit=false,initialContact=false;
	float separation=0,travel=0,overlap=3.4028234663852886e+38f;
};
struct CollisionMotionState {
	CollisionSlideState slide;
	uint32 flags=0,filterFlags=0;
	uint frameLevel=0,passes=0,slides=0;
	Math::Vector3d resolved;
};
// Boundary to the original query/selected-proxy owner. Implementations stage
// all writes and notifications; a failed call must not mutate the live world.
// query publishes the selected world normal/point/category and source contact
// fields after its selection notification. It may update the staged context's
// mode/surface/plane fields, just as that owner does in the original.
class CollisionMotionBackend {
public:
	virtual ~CollisionMotionBackend() {}
	virtual bool query(const CollisionBox &bounds,const CollisionMotionConfig &config,
		CollisionMotionState &state,CollisionMotionContact &contact) const=0;
	// Original793fc0: initial-overlap correction or post-contact validation.
	virtual bool recover(bool initial,const Math::Vector3d &previous,const CollisionMotionConfig &config,
		Math::Vector3d &position,bool &hit) const=0;
	// Optional final source sphere/capsule vertical query, with original flags.
	virtual bool vertical(const Math::Vector3d &previous,const CollisionMotionConfig &config,
		Math::Vector3d &position,uint32 &flags) const=0;
};
// Numeric owner loop of7971f0. Query/proxy registration, scene defaults,
// transforms and callbacks remain explicit backend duties. No prototype
// capsule movement substitutes for a missing backend. Failure preserves state.
bool resolveCollisionMotion(const CollisionMotionConfig &config,const CollisionMotionBackend &backend,
	CollisionMotionState &state);
} }
#endif
