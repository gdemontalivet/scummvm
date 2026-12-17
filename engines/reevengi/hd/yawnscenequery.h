/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_YAWNSCENEQUERY_H
#define REEVENGI_HD_YAWNSCENEQUERY_H
#include "engines/reevengi/hd/collisionlinescenepublish.h"
namespace Reevengi { namespace HD {
// Actor571650's initial11c0 after46ca30's canonical profile copy. Zero is
// the actual triangle mask, not a wildcard. Later profile changes belong to
// the actor owner and are observed by YawnSceneLineQueries through its ref.
CollisionExtendedQuery sourceYawnPathLineProfile();
// Shared real scene backend for path5d6730/5d71e0, the room-ray part of
// cached routing, and frame5d8760 joint0 sight. This does not enumerate the
// route's separate category5/6 actor shapes or choose endpoints/waypoints.
class YawnSceneLineQueries {
 const CollisionLineScene &_scene;
 const CollisionExtendedQuery &_path;
 const CollisionLineSceneNotification &_notification;
 CollisionLineConfig _config;
 CollisionLineSceneHost *_traversal;
 CollisionLineScenePublicationHost *_publication;
 bool pathResult(const Math::Vector3d &from,const Math::Vector3d &to,CollisionSceneSegmentResult &result)const;
public:
 YawnSceneLineQueries(const CollisionLineScene &scene,const CollisionExtendedQuery &path,
  const CollisionLineSceneNotification &notification,const CollisionLineConfig &config,
  CollisionLineSceneHost *traversal=nullptr,CollisionLineScenePublicationHost *publication=nullptr):
  _scene(scene),_path(path),_notification(notification),_config(config),_traversal(traversal),_publication(publication){}
 // Path caller consumes the REPORTED normal, not the geometric plane normal.
 // As source4d4c20, misses retain normal, and query refusal retains both outs.
 bool path(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit,Math::Vector3d &normal)const;
 // Routing consumes hit point instead. Kept separate because its virtual
 // signature happens to match the path normal-output signature.
 bool route(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit,Math::Vector3d &point)const;
 // Fresh canonical group1/bucket1/mask200/optionsF profile per sight call.
 // It does not inherit path mutations or path notification callbacks.
 bool visibility(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit)const;
};
} }
#endif
