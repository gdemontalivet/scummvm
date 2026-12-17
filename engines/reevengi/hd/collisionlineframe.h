/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONLINEFRAME_H
#define REEVENGI_HD_COLLISIONLINEFRAME_H
#include "engines/reevengi/hd/collisionline.h"
#include "engines/reevengi/hd/collisionqueryframe.h"
namespace Reevengi { namespace HD {
struct CollisionLineConfig {
 CollisionSurfaceRules rules;
 float shortRaySquared=0;
 Math::Vector3d padding;
};
// Proven79c110 defaults: slope sin30/sin10/sin(-10), mask priority
//0/80000000/0, short-ray squared threshold9000000 and ce43d0 padding(1,1,1).
// Ordinary construction above supplies no implicit scene settings.
CollisionLineConfig sourceCollisionLineConfig();
struct CollisionPreparedLine {
 CollisionLineQuery query;
 Math::Vector3d endpoints[2];
 float lengthSquared=0;
 // Original shape kind7 is a padded AABB; kind2 is the ordered segment.
 // bounds is valid for kind7. A kind2 consumer must use endpoints, not a
 // replacement AABB predicate. The world threshold choice survives frames.
 uint cullingKind=2;
 CollisionBox bounds;
};
// Complete numeric root a4b4d0 preparation. twoSided/edgeContact are explicit
// profile callback choices. Coincident endpoints refuse: source generates
// nonfinite direction there; the typed room wrapper gates tiny rays first.
// No collision radius is part of this line query.
bool prepareCollisionLine(const Math::Vector3d &first,const Math::Vector3d &second,
 bool twoSided,bool edgeContact,const CollisionLineConfig &config,CollisionPreparedLine &prepared);
// Source a4a8f0/a4abd0 ordinary SBC scope preparation. A transformed frame
// uses inverse A on both endpoints, rebuilds local displacement and length,
// and uses source DOUBLE reciprocal-square-root before rounding direction.
// Untransformed/null frames retain the world query. Short/long selection is
// inherited from root preparation, with bounds rebuilt in local coordinates.
bool prepareCollisionLineFrame(const CollisionPreparedLine &world,const CollisionQueryFrame *frame,
 const Math::Vector3d &padding,CollisionPreparedLine &prepared);
struct CollisionLineSelectionContext {
 CollisionLineSelection selected;
 CollisionQueryFrame frame;
 // Original selected scope+18. Distinct from stationary byte; nonzero ORs20
// into classification even for a currently untransformed selected scope.
 uint32 variant=0;
};
class CollisionLinePublicationHost {
public:
 virtual ~CollisionLinePublicationHost() {}
 // Actual791e20 notification, before ANY raw-contact world conversion.
 // The owner must execute its selected profile callbacks or explicit source
 // absence. A refused owner is failure, not a successful no-op.
 virtual bool notifyLineSelection(CollisionLineSelectionContext &context)=0;
 // Actual post-notification selected metadata resolution (79ac50/78fa30,
 //790e40/790eb0 or explicit3fffffff source fallback). Called AFTER raw point,
 // both normals and plane become world values. Must resolve the current
 // owner/scope, including changes made by notification.
 virtual bool lineSelectionCategory(CollisionLineSelectionContext &context,uint32 &category)=0;
};
// Complete selected-contact arithmetic/classification from a4b4d0. Calls
// notification first, transforms point with translation and BOTH normals
// without normalization, recomputes plane offset, leaves fraction unchanged,
// then resolves category and applies mask/slope priority plus variant20.
// A miss publishes classification0 with no callbacks or context change.
// Failure conserves context/classification; external callback effects cannot
// be undone. A successful transformed context is world-published: do not
// publish the same raw contact twice.
bool publishCollisionLineContact(const CollisionSurfaceRules &rules,CollisionLinePublicationHost &host,
 CollisionLineSelectionContext &context,uint32 &classification);
} }
#endif
