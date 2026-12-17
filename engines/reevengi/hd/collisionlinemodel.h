/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONLINEMODEL_H
#define REEVENGI_HD_COLLISIONLINEMODEL_H
#include "engines/reevengi/hd/collisionlinecustom.h"
namespace Reevengi { namespace HD {
// Source model resource+68 entries. Material selection uses the RAW index;
// vertex selection follows mesh primitiveMap first. These are not MOD render
// strip indices and must be supplied by the actual collision resource owner.
struct CollisionLineModelPrimitive {
 uint16 vertex[3]={0,0,0},material=0;
};
struct CollisionLineModelSubtree { uint primitiveBase=0; };
struct CollisionLineModelMesh {
 Common::Array<uint32> primitiveMap;
 Common::Array<CollisionLineModelSubtree> subtrees;
};
struct CollisionLineModelResource {
 // Current model+60 posed vertices, already in world space (stride16 source).
 Common::Array<Math::Vector3d> posedVertices;
 Common::Array<CollisionLineModelPrimitive> primitives;
 Common::Array<uint32> materialCategories; // Resource+88 entry+0.
 Common::Array<CollisionLineModelMesh> meshes;
};
struct CollisionLineModelTriangle {
 Math::Vector3d vertices[3],normal; // Source791100 order a,c,b.
 uint geometryPrimitive=~0U;
};
// Actual791100/790ee0 indirection and arithmetic. Failure preserves output.
bool resolveCollisionLineModelTriangle(const CollisionLineModelResource &resource,
 uint mesh,uint rawPrimitive,CollisionLineModelTriangle &triangle);
class CollisionLineModelHost {
public:
 virtual ~CollisionLineModelHost() {}
 // Required owner of profile+28/+2c predicate when enabled. A false return
 // refuses execution; accepted=false represents the source callback's veto.
 virtual bool acceptModelPrimitive(uint mesh,uint tree,uint primitive,
  uint rawPrimitive,uint material,bool &accepted)=0;
};
struct CollisionLineModelResult {
 CollisionLineCustomSelection contact;
 uint mesh=~0U,tree=~0U,primitive=~0U,rawPrimitive=~0U,geometryPrimitive=~0U,material=~0U;
};
// Sourcea42970 ->791760 ->a4abd0 ->79ace0 ->optional profile predicate
// ->a481f0/a49160. The model scope is untransformed; posed vertices already
// contain its transform. Geometry degeneracy gates apply only to this model
// path, not ordinary SBCs. Equal fractions replace, e8 becomes true; separation,
// travel and initialContact retain their previous values. Material metadata
// remains separate until the source post-notification publication owner.
// Unsupported/malformed traversed data refuses atomically. A valid filtered
// primitive does not read its geometry. External host effects cannot roll back.
bool executeCollisionLineModelPrimitive(const CollisionLineModelResource &resource,
 uint mesh,uint tree,uint primitive,const CollisionPreparedLine &query,
 const Math::Vector3d &padding,uint32 triangleMask,bool primitiveFilter,
 CollisionLineModelHost *host,CollisionLineModelResult &result,bool &accepted);
} }
#endif
