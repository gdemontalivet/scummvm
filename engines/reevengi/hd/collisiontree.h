/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONTREE_H
#define REEVENGI_HD_COLLISIONTREE_H
#include "engines/reevengi/hd/collision.h"
#include "engines/reevengi/hd/geometry.h"
namespace Reevengi { namespace HD {
struct CollisionQueryFrame;
struct CollisionBox { Math::Vector3d minimum,maximum; };
struct CollisionTreeNode {
 uint32 flags=0;
 uint16 child[4]={};
 CollisionBox bounds[4];
};
struct CollisionTree {
 CollisionBox bounds;
 Common::Array<CollisionTreeNode> nodes;
};
struct CollisionPair {
	// For paired faces, the first three edgeData bytes select a seam
	// triangle among the six face vertices. Keep the fourth byte too.
 uint16 face[2]={},edgeData[2]={},attribute=0;
 uint32 category=0;
 uint32 materialFlags=0;bool materialFlagsKnown=false; // SBC attribute+4, distinct from category+0.
};
// Observed single-object SBC2011120600 with both original BVHC4-way float
// hierarchies and its10-byte pair table. Not a replacement for scene proxies.
struct SbcCollision {
 SceneMesh mesh;
 CollisionBox objectBounds;
 CollisionTree trees[2];
 Common::Array<CollisionPair> pairs;
};
bool decodeSbcCollision(const Common::Array<byte> &data,SbcCollision &scene,Common::String &error);
// Original87c400 inclusive AABB traversal. Leaf callbacks run immediately in
// lane0..3 order; internal children are deferred on the source LIFO stack.
// This is deliberately not recursive depth-first lane0 traversal.
bool queryCollisionTree(const CollisionTree &tree,const CollisionBox &box,uint leafCount,Common::Array<uint> &leaves);
struct SbcSphereResult {
 CollisionTriangleSelection selected;
 uint pair=~0U,face=~0U;
};
// Fold the individual-triangle callback path for one explicitly supplied
// object-space SBC into an existing contact selection. Bounds, mask, surface
// rules and modes come from the owner. Full callback dispatch, proxy ownership,
// movement/sliding and dynamic transformations remain separate executors.
// changed reports acceptance even if all numerical fields equal the prior
// contact. It is published only on success, like the result itself. Optional
// frames convert the prior raw selected normal for each candidate comparison;
// after acceptance the candidate frame supplies subsequent prior normals.
// Stored contact/plane/normals always remain raw in the selected object's space.
bool querySbcSphere(const SbcCollision &scene,const CollisionBox &bounds,
 const Math::Vector3d &position,float radius,const Math::Vector3d &movement,uint32 mask,
 const CollisionSurfaceRules &rules,uint16 mode,float tolerance,bool frontOnly,SbcSphereResult &result,bool *changed=nullptr,
 const CollisionQueryFrame *priorFrame=nullptr,const CollisionQueryFrame *candidateFrame=nullptr);
// Recovery callback layout: singleton faces use a563a0, paired faces use
// a56b50/a43a80 seam selection. Still one explicit object-space SBC; original
// scene proxy registry, dynamic transforms and notification remain separate.
bool querySbcSphereRecovery(const SbcCollision &scene,const CollisionBox &bounds,
 const Math::Vector3d &position,float radius,const Math::Vector3d &movement,uint32 mask,
 const CollisionSurfaceRules &rules,uint16 mode,float tolerance,bool frontOnly,SbcSphereResult &result,bool *changed=nullptr,
 const CollisionQueryFrame *priorFrame=nullptr,const CollisionQueryFrame *candidateFrame=nullptr);
} }
#endif
