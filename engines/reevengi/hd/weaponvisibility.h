/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_WEAPONVISIBILITY_H
#define REEVENGI_HD_WEAPONVISIBILITY_H
#include "engines/reevengi/hd/enemycombat.h"
#include "engines/reevengi/hd/collisionlinescenepublish.h"
namespace Reevengi { namespace HD {
// Source6aa990 origin. Player X/Z remain actor coordinates; only Y uses
// the mapped animation ID at player+13b0 when present. Native bone matrices
// are model-space (ordinary unscaled player). A missing ID retains feet Y.
// An unbound/malformed pose is a refusal, not an absent bone.
bool prepareWeaponVisibilityOrigin(const Math::Vector3d &feet,byte animationId,
 const Common::Array<PlayerBone> &bones,const Common::Array<Math::Matrix4> &pose,Math::Vector3d &origin);
// Source6aa990 temporary profile: group2, triangle400, bucket1, optionsF,
// canonical C8/C9 enabled, no primitive predicate or selected notification.
// Requires an actually bound scene snapshot. No actor is ignored because it
// happens to be the target. Final terrain traversal/category owners, if
// populated, remain mandatory. Caller supplies actual manager settings.
class WeaponSceneVisibility:public WeaponTargetVisibility {
 const CollisionLineScene &_scene;
 CollisionLineConfig _config;
 CollisionLineScenePublicationHost *_publication;
 CollisionLineSceneHost *_traversal;
public:
 // No notification callbacks exist in this source profile. This form also
 // refuses populated final terrain, which needs its own traversal/category
 // owner. It never supplies an absent family or a successful no-op.
 WeaponSceneVisibility(const CollisionLineScene &scene,const CollisionLineConfig &config):
  _scene(scene),_config(config),_publication(nullptr),_traversal(nullptr){}
 WeaponSceneVisibility(const CollisionLineScene &scene,const CollisionLineConfig &config,
  CollisionLineScenePublicationHost &publication,CollisionLineSceneHost *traversal=nullptr):
  _scene(scene),_config(config),_publication(&publication),_traversal(traversal){}
 bool targetClear(uint actor,const Math::Vector3d &origin,const Math::Vector3d &midpoint,bool &clear) const override;
};
} }
#endif
