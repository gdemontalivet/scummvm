/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONRECOVERY_H
#define REEVENGI_HD_COLLISIONRECOVERY_H
#include "engines/reevengi/hd/collisionmotion.h"
namespace Reevengi { namespace HD {
struct CollisionRecoveryContact {
	bool hit=false,transformed=false,dynamic=false;
	Math::Vector3d point,normal;
	CollisionPlane plane;
	float separation=0,travel=0,fraction=0;
	uint32 category=0x3fffffff;
	// Original transform columns; normal vectors never receive translation.
	Math::Vector3d basis[3]={Math::Vector3d(1,0,0),Math::Vector3d(0,1,0),Math::Vector3d(0,0,1)};
	Math::Vector3d translation;
};
struct CollisionRecoveryState {
	Math::Vector3d position;
	uint32 flags=0;
	// The source only replaces this report when its output owner is present.
	bool reported=false;
	Math::Vector3d point,normal;
	CollisionPlane plane;
	float travel=0,penetration=0;
};
// Recovery's original a473f0 swept bounds. Its sphere/capsule endpoint
// addition order differs from the motion owner's a4d310 bounds.
bool collisionRecoveryBounds(const CollisionMotionShape &shape,const Math::Vector3d &previous,
	const Math::Vector3d &movement,CollisionBox &bounds);
// Numeric selected-contact stage of793b20, after the scene query and its
// selection notification. querySbcSphereRecovery supplies the sphere PAIR
// callback a56b50 for one explicit static SBC; ordinary per-triangle motion
// queries cannot substitute for it. This helper neither enumerates proxies nor queries
// geometry. A valid miss clears flags and preserves position/report; invalid
// input preserves the complete state. Correction uses the contact normal;
// mode0 classification uses the independently transformed plane normal.
bool resolveCollisionRecoveryContact(const CollisionSurfaceRules &rules,
	const Math::Vector3d &previous,const Math::Vector3d &movement,
	const CollisionRecoveryContact &contact,bool report,CollisionRecoveryState &state);
} }
#endif
