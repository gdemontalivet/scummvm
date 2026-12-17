/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONFRAME_H
#define REEVENGI_HD_COLLISIONFRAME_H
#include "engines/reevengi/hd/collisiontree.h"
namespace Reevengi { namespace HD {
// Original matrix storage: consecutive basis vectors, then translation.
// This is transposed relative to Math::Matrix4's engine-facing layout.
struct CollisionTransform {
	float value[16];
	CollisionTransform();
};
struct CollisionFrame {
	// Slots0/1/2 are current/midpoint/previous. Midpoint interpolation is
	// component-wise, including the basis; do not substitute quaternion slerp.
	CollisionTransform matrix[3],inverse[3];
	bool transformed=false;
	byte stationary=1,autoHold=1;
	bool fullInverse=false;
};
// Original a42290/a41610. Status0 unchanged classification,1 first static,
// 2 clear static,3 first moving,4 clear moving,5 static->moving,6 moving->static.
// Automatic classification uses the source epsilon and one-shot hold flag.
// Null clears transforms while retaining hold/inverse settings. False refuses
// nonfinite/unbounded input without replacing the frame or status.
bool assignCollisionFrame(CollisionFrame &frame,const CollisionTransform *matrix,
	byte stationaryHint,bool automatic,uint &status);
// Original a5a850 with excluded-object expansion disabled (the proxy update
// caller uses that mode). Current bounds are unioned with previous bounds
// only for a moving frame. The source normalizes basis vectors separately
// from extent scaling, including its unscaled local-centre calculation.
bool collisionFrameBounds(const CollisionBox &local,const CollisionFrame &frame,CollisionBox &world);
} }
#endif
