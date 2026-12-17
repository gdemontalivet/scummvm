/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONLINE_H
#define REEVENGI_HD_COLLISIONLINE_H
#include "engines/reevengi/hd/collisiontree.h"
namespace Reevengi { namespace HD {
struct CollisionLineQuery {
 // Source f8+10,160,164: origin, full displacement, normalized direction.
 // Keep these independently: a transformed scope need not preserve length.
 Math::Vector3d origin,movement,direction;
 float length=0;
 bool twoSided=false; // a4bcc0's alternate callback row.
 bool edgeContact=false; // Profile40; its near-parallel executor is unbound.
};
struct CollisionLineSelection {
 Math::Vector3d point,normal; // Source180 and190; normal is -query.direction.
 CollisionPlane plane; // Source1a0: raw face plane, not the reported normal.
 float fraction=3.4028234663852886e+38f; // Source1b4, equal candidates replace.
 uint32 category=0x3fffffff;
 bool hit=false;
};
struct SbcLineResult {
 CollisionLineSelection selected;
 uint pair=~0U,face=~0U;
};
// Source a481f0/a49160 singleton callbacks. Coordinates and normals are raw
// scope-local values supplied by the owner. No category/profile mode is
// inferred here; the enclosing SBC filter owns category matching. Ordinary
// SBC scopes skip the custom-triangle degeneracy checks. Profile40 refuses.
// False preserves both state and accepted; a valid miss preserves state.
bool accumulateCollisionLineTriangle(const Math::Vector3d vertices[3],const Math::Vector3d &normal,
 const CollisionLineQuery &query,CollisionLineSelection &state,bool &accepted);
// Source a49810/a49da0 paired SBC callbacks: first-face plane, exact region
// tests, and face0-before-face1 selection. seam[0..2] index six vertices;
// seam[3] indexes face1's three vertices. Plane remains face0's on either hit.
// selected is0/1 and is only published on acceptance.
bool accumulateCollisionLinePair(const Math::Vector3d vertices[6],const Math::Vector3d &firstNormal,
 const byte seam[4],const CollisionLineQuery &query,CollisionLineSelection &state,uint &selected,bool &accepted);
// Original8782e0 ordinary segment/BVHC traversal. Segment-vs-lane SAT uses
// source broadcast0.5 and FLT_EPSILON, immediate leaf lanes and internal LIFO.
// This is not the alternate any-hit8762e0 traversal. Failure conserves leaves.
bool queryCollisionLineTree(const CollisionTree &tree,const Math::Vector3d &from,const Math::Vector3d &to,
 uint leafCount,Common::Array<uint> &leaves);
// Ordinary single-object SBC line callback fold, with existing87c400 AABB
// traversal order and79ace0 attribute predicate. Does not implement the
// long-line BVH broad phase, scene registry/owner dispatch, shape overrides,
// custom per-object frames, selected notifications or world publication.
// bounds is the actual owner's broad-phase box, not recomputed here. Equal
// fractions replace identity even when all numerical values are unchanged.
// Failure preserves the complete result and changed flag.
bool querySbcLine(const SbcCollision &scene,const CollisionBox &bounds,const CollisionLineQuery &query,
 uint32 mask,SbcLineResult &result,bool *changed=nullptr);
// Root owner cullingKind7 uses bounds; kind2 uses the ordered endpoints and
// original8782e0 SAT traversal. The narrow query may be in a different frame.
// Other source shape kinds refuse without publishing a clear result.
bool querySbcLine(const SbcCollision &scene,const CollisionBox &bounds,const Math::Vector3d endpoints[2],
 uint cullingKind,const CollisionLineQuery &query,uint32 mask,SbcLineResult &result,bool *changed=nullptr);
} }
#endif
