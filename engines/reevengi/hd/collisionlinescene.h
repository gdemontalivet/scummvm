/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONLINESCENE_H
#define REEVENGI_HD_COLLISIONLINESCENE_H
#include "engines/reevengi/hd/collisionlinequery.h"
#include "engines/reevengi/hd/collisionextended.h"
#include "engines/reevengi/hd/collisionlinemodel.h"
namespace Reevengi { namespace HD {
// a45f90 addresses an indexed object of a resource. SbcCollision represents
// one decoded object; the registration owner must supply that exact slice.
struct CollisionLineSecondaryResource {
 uint32 identity=0,proxy=0;uint object=0;
 const SbcCollision *resource=nullptr;
};
struct CollisionLineShapePrimitive {
 bool enabled=false;
 uint32 category=0; // a3ee20 ->4f4370 entry+30.
 CollisionBox bounds; // Primitive entry+10, in the object's current scope.
 CollisionLineCustomShape shape; // Actual a3ede0 entry+c geometric payload.
};
struct CollisionLineShapeResource {
 uint32 identity=0,groupMask=0,bucketMask=0;
 CollisionBox bounds; // a3ed60 object+50, WORLD bounds.
 CollisionFrame frame; //7917d0 object87/88 and8c/98 frame slots.
 Common::Array<CollisionLineShapePrimitive> primitives; // Source order.
};
struct CollisionLineModelBinding {
 uint32 identity=0;
 const CollisionLineModelResource *resource=nullptr;
};
// Explicit caller-owned registration snapshot. Registries must be bound;
// bound empty families are valid. This does not register live scene actors or
// infer missing collision geometry from render meshes. Keys must be unique
// among resources reached by a query; missing/ambiguous owners refuse.
struct CollisionLineScene {
 const CollisionExtendedScene *registries=nullptr;
 Common::Array<CollisionLineSecondaryResource> secondary;
 Common::Array<CollisionLineShapeResource> shapes;
 Common::Array<CollisionLineModelBinding> models;
};
enum CollisionLineSceneKind { kCollisionLineNone,kCollisionLineRoot,kCollisionLineSecondary,
 kCollisionLineC8,kCollisionLineC9,kCollisionLineFinal };
struct CollisionLineSceneIdentity {
 CollisionLineSceneKind kind=kCollisionLineNone;
 uint32 identity=0,proxy=0,subobject=0,variant=0;
 uint object=~0U,pair=~0U,face=~0U,mesh=~0U,tree=~0U,primitive=~0U;
 uint rawPrimitive=~0U,geometryPrimitive=~0U,material=~0U,globalIndex=~0U;
 CollisionQueryFrame frame;
};
struct CollisionLineSceneResult {
 CollisionLineCustomSelection contact;
 CollisionLineSceneIdentity owner;
};
struct CollisionLineScenePrimitive {
 CollisionLineSceneIdentity owner;
 const SbcCollision *sbc=nullptr;
 const CollisionLineShapeResource *shape=nullptr;
 const CollisionLineModelResource *model=nullptr;
};
class CollisionLineSceneHost {
public:
 virtual ~CollisionLineSceneHost() {}
 // Actual profile+28/+2c owner. For SBC pairs the source calls both face
 // predicates BEFORE choosing paired vs singleton narrow phase. Geometry is
 // not read before acceptance; source scope/resource/pair/face are supplied.
 virtual bool acceptLinePrimitive(const CollisionLineScenePrimitive &primitive,bool &accepted)=0;
 // Mandatory owner for each active final entry:790490/a3a240 terrain BVH,
 // a42f50/a42f70 cell filtering, material/profile callback and row+6 geometry.
 // No default empty traversal exists. It must fold into the SAME raw contact
 // and set selected identity/frame only when the source accepts a contact.
 // Returned bits are the original callback fold, not a fabricated clear ray.
 virtual bool executeFinalLineTerrain(const CollisionExtendedQuery &query,
  const CollisionExtendedCandidate &candidate,const Math::Vector3d &padding,
  CollisionLineSceneResult &result,uint32 &returned)=0;
};
// Ordinary nearest a44e50: root static/dynamic, secondary, C8, C9, final.
// B8 overrides outer culling; C0 overrides inner culling, NEVER the actual
// narrow-phase line from query.shape. Scope preparation still uses the line
// and slots0/2 (or explicit slots). Separation/travel/e0/e8 and prior selected
// payload are shared and preserved exactly by each family's fold. SBC/model
// equal fractions replace; generic shape ordering uses a478b0.
// A host is required when an encountered primitive predicate or final entry
// needs it. Unsupported shapes/owners refuse. Failure preserves result AND
// returned, but issued external callback effects cannot be rolled back.
// Notification and selected metadata/world publication are separate owners.
bool queryCollisionLineScene(const CollisionLineScene &scene,const CollisionExtendedQuery &query,
 const Math::Vector3d &padding,CollisionLineSceneHost *host,CollisionLineSceneResult &result,uint32 &returned);
} }
#endif
