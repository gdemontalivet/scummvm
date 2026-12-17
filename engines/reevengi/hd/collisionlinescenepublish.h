/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONLINESCENEPUBLISH_H
#define REEVENGI_HD_COLLISIONLINESCENEPUBLISH_H
#include "engines/reevengi/hd/collisionlinescene.h"
namespace Reevengi { namespace HD {
// Actual source791e20 profile+18/+1c/+20/+24 state, supplied by its owner.
// bound distinguishes confirmed source absence from missing native binding.
// ownerPresent gates both handlers; primary takes precedence over fallback.
struct CollisionLineSceneNotification {
 bool bound=false,ownerPresent=false,primaryPresent=false,fallbackPresent=false;
 uint32 argument=0;
 // Explicit source scope with no terrain, direct pair, custom, or valid model
 // category owner. Only this confirmed None scope uses source3fffffff.
 bool sourceFallbackScope=false;
};
class CollisionLineScenePublicationHost {
public:
 virtual ~CollisionLineScenePublicationHost() {}
 // Primary receives only the selected scope, as source profile+1c does.
 // It may replace identity, frame and variant before world conversion and
 // metadata lookup. Raw contact is not part of this callback's argument.
 virtual bool notifyPrimaryLineSceneSelection(CollisionLineSceneIdentity &scope,
  bool &sourceFallbackScope,uint32 argument)=0;
 // Source profile+20 receives query context and the same selected scope;
 // selected.owner aliases that scope, so no divergent copy is presented.
 virtual bool notifyFallbackLineSceneSelection(CollisionLineSceneResult &selected,
  bool &sourceFallbackScope,uint32 argument)=0;
 // Required actual79ac50/7920f0/78fa30 owner for a selected final terrain
 // cell. Called after world conversion; no generic terrain category exists.
 virtual bool finalLineSceneCategory(const CollisionLineSceneIdentity &scope,uint32 &category)=0;
};
// Source selected category read, after notification. Resources must be bound
// and selected keys unique. Root/secondary use the actual SBC pair word; C8
// uses the primitive category from a3ee30 entry+30; C9 publication790eb0
// uses the LEAF scope+14 material index into resource+88. This deliberately
// differs from a42970 filtering, which adds mesh/subtree primitiveBase.
// Neither primitiveMap nor the previously filtered raw material is used.
// A callback-mutated owner is resolved afresh. Cached selected.category and
// owner.material/geometryPrimitive/rawPrimitive do not replace publication metadata.
bool resolveCollisionLineSceneCategory(const CollisionLineScene &scene,const CollisionLineSceneIdentity &scope,
 bool sourceFallbackScope,CollisionLineScenePublicationHost &host,uint32 &category);
// Complete selected-contact bridge: source791e20 notification -> existing
// proven a4b4d0 world arithmetic -> actual category -> classification/variant.
// A miss publishes0 without callbacks or binding reads. Failure preserves
// selected and classification; issued external callback effects remain.
// A successful transformed result is now world-published; do not publish it
// twice. This binds caller snapshots, not live scene registration/lifetimes.
bool publishCollisionLineSceneContact(const CollisionLineScene &scene,const CollisionSurfaceRules &rules,
 const CollisionLineSceneNotification &notification,CollisionLineScenePublicationHost &host,
 CollisionLineSceneResult &selected,uint32 &classification);
// Room-segment wrapper4d4c20 without its optional extra material-user-data
// output. A miss writes the destination and classification0 but leaves the
// supplied normal unchanged. A hit writes the world-published point/normal.
// The strict tiny-line gate runs before traversal, as in the source wrapper.
// profile.shape is replaced with this line; all other profile/override fields
// and the actual selected-notification binding belong to the caller.
// This typed API refuses nonfinite endpoints; the original COMISS gate also
// returned0 for unordered NaN, outside the valid finite actor domain here.
struct CollisionSceneSegmentResult {
 uint32 classification=0;
 Math::Vector3d point,normal;
 CollisionLineSceneResult selected;
};
// Null publication is explicit absence of notification/category callbacks,
// not a default successful owner. Any reached callback or final terrain still
// refuses without its real owner. Failure preserves all output fields;
// already-issued external callback effects cannot be rolled back.
bool queryCollisionSceneSegment(const CollisionLineScene &scene,const CollisionExtendedQuery &profile,
 const CollisionLineSceneNotification &notification,const CollisionLineConfig &config,
 const Math::Vector3d &first,const Math::Vector3d &second,CollisionLineSceneHost *traversal,
 CollisionLineScenePublicationHost *publication,CollisionSceneSegmentResult &result);
} }
#endif
