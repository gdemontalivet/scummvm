/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONEXTENDED_H
#define REEVENGI_HD_COLLISIONEXTENDED_H
#include "engines/reevengi/hd/collisionlineframe.h"
#include "engines/reevengi/hd/collisionlinebounds.h"
namespace Reevengi { namespace HD {
struct CollisionSecondaryObject {
 uint32 identity=0;
 uint proxy=~0U,object=0;
 bool enabled=false;
 byte stationary=0; // Object+20, independent of registry family.
 CollisionFrame frame;
};
struct CollisionExtendedShape {
 uint32 identity=0,flags=0,owner=0; // Source flags+c and owner+30.
};
struct CollisionExtendedMesh {
 bool enabled=false; // Actual model+a8+mesh flag-offset byte.
 uint primitiveCount=0;
 Common::Array<CollisionTree> trees; // Source mesh+4 subtree array, count+54.
};
struct CollisionExtendedModel {
 uint32 identity=0,owner=0,flags=0,groupMask=0,bucketMask=0;
 bool modelPresent=false,renderDataPresent=false,enabled=false;
 Common::Array<CollisionExtendedMesh> meshes;
};
struct CollisionExtendedFinalEntry {
 uint32 identity=0;
 bool enabled=false,resourcePresent=false; //79ac50 entry+4 and7920f0.
};
// Registries are populated by actual registration owners. A bound scene can
// legitimately contain empty families; absence of binding is NOT a clear query.
struct CollisionExtendedScene {
 bool bound=false,c8Enabled=false,c9Enabled=false;
 const CollisionStaticRegistry *roots=nullptr;
 Common::Array<CollisionSecondaryObject> secondary;
 CollisionRegistryTree secondaryTrees[2][32]; //1a80 then2280.
 Common::Array<CollisionExtendedShape> shapes;
 CollisionRegistryTree shapeTrees[2][32]; //3128 then3928.
 Common::Array<CollisionExtendedModel> models;
 CollisionRegistryTree modelTree; //4128.
 Common::Array<CollisionExtendedFinalEntry> finalEntries; // Global source index.
};
struct CollisionExtendedQuery {
 CollisionRegistryFilter filter;
 const CollisionPreparedLine *shape=nullptr;
 bool overrideShape=false,c8=true,c9=true;
 const CollisionPreparedLine *registryOverride=nullptr; // Owner B8.
 const CollisionPreparedLine *geometryOverride=nullptr; // Owner C0.
 uint slotA=0,slotB=2;
 // Profile+28 optional primitive acceptance callback, distinct from owner+10.
 bool primitiveFilter=false;
};
enum CollisionExtendedKind { kCollisionSecondary,kCollisionC8,kCollisionC9,kCollisionFinal };
struct CollisionExtendedCandidate {
 CollisionExtendedKind kind=kCollisionSecondary;
 uint32 identity=0,proxy=0;
 uint object=~0U,mesh=~0U,tree=~0U,primitive=~0U,globalIndex=~0U;
 uint bucket=0,family=0;
 const CollisionPreparedLine *broadShape=nullptr,*geometryShape=nullptr;
 const CollisionFrame *frame=nullptr;
 const SbcCollision *resource=nullptr;
 uint slotA=0,slotB=2;
 bool primitiveFilter=false;
};
class CollisionExtendedExecutor {
public:
 virtual ~CollisionExtendedExecutor() {}
 // Required actual geometry owner. Secondary owns a45f90 scope/frame setup
 // and ordinary SBC object traversal; C8 owns row+5/a4ad30 generic shape;
 // C9 owns a42970 singleton dispatch for this exact mesh/tree/leaf.
 // Final owns790490/a3a240 source terrain traversal and a42f50/a42f70 cell
 // ignore-kind4/exclusion/material/profile-predicate/flat-pair dispatch, then row+6.
 // The final terrain BVH is NOT represented as a guessed binary/AABB tree.
 // Calls are synchronous and ordered; false may leave prior external effects.
 virtual bool executeExtended(const CollisionExtendedQuery &query,
  const CollisionExtendedCandidate &candidate,uint32 &returned)=0;
};
// Remaining a44e50 stages in source order: options4 secondary; C8&&options8;
// C9; final entries unconditionally. Raw masks/options and ignore kinds differ
// by family. A missing executor is a refusal, never an unobstructed answer.
// returned is OR-folded only after all stages succeed; callbacks are not undone.
bool queryCollisionExtended(const CollisionExtendedScene &scene,const CollisionExtendedQuery &query,
 CollisionExtendedExecutor &executor,uint32 &returned);
} }
#endif
