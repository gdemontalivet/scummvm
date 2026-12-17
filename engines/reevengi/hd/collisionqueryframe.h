/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONQUERYFRAME_H
#define REEVENGI_HD_COLLISIONQUERYFRAME_H
#include "engines/reevengi/hd/collisionframe.h"
namespace Reevengi { namespace HD {
// Original791900 root scope. Own snapshots so a later queued proxy update
// cannot invalidate a retained contact's coordinate system. Frame slots are
// supplied by the owner query pass, not inferred from stationary membership.
struct CollisionQueryFrame {
	CollisionTransform matrix[2],inverse[2];
	bool transformed=false;
	byte stationary=1;
};
bool bindCollisionQueryFrame(const CollisionFrame &frame,uint slotA,uint slotB,CollisionQueryFrame &scope);
struct CollisionSphereQuery {
	Math::Vector3d position,offset,movement;
	float radius=0;
	// Original profile+70:0 ordinary,1 additional segment,2 additional
	// sphere/motion. These are explicit query data, not proxy motion modes.
	uint frameKind=0;
	Math::Vector3d endpoints[2],extraCenter,extraMovement;
	float extraRadius=0;
};
struct CollisionPreparedSphere : CollisionSphereQuery {
	CollisionBox bounds;
};
// Original a55e90/a56130 plus799400/430/4f0/520 extra-profile callbacks.
// Null scope selects the world/static callback. A supplied scope selects
// inverse A even for a temporarily untransformed deferred proxy. Origin is
// a point, offset/movement are vectors; radii retain their original values.
// False leaves output unchanged. This prepares a query, not contact response.
bool prepareCollisionSphereQuery(const CollisionSphereQuery &query,const CollisionQueryFrame *scope,
	CollisionPreparedSphere &prepared);
// Original a4eb50: convert a previously selected RAW normal to world space
// and normalize after the basis transform. Translation never affects it.
bool collisionQueryWorldNormal(const CollisionQueryFrame &scope,const Math::Vector3d &normal,
	Math::Vector3d &world);
} }
#endif
