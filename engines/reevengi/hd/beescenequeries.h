/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_BEESCENEQUERIES_H
#define REEVENGI_HD_BEESCENEQUERIES_H
#include "engines/reevengi/hd/collisionlinescenepublish.h"
#include "engines/reevengi/hd/crowroute.h"
#include "engines/reevengi/hd/routeactorquery.h"
namespace Reevengi { namespace HD {
// uEm03 inherits571650's actual11C0: CE81B0 copy, masks(1,0,1,1).
// The zero triangle mask is deliberate. Owners may subsequently mutate it.
CollisionExtendedQuery sourceBeePathLineProfile();
// Runtime prepare589B00->5E2D30->791DF0. Only these three masks and C8
// enable are assigned; the remaining mutable profile state is retained.
void prepareBeePathLineProfile(CollisionExtendedQuery &profile);
// Original46F5B0 over the five authored uEm03 XZ quads. VA identifies an
// original profile, not a native pointer. Y is ignored, edges are inclusive.
// Unknown profiles/nonfinite input refuse and preserve the supplied result.
bool sourceBeeArea(uint32 profile,const Math::Vector3d &point,bool &inside);
struct BeeHeightContact {
 uint32 classification=0;
 float height=-10000;
 Math::Vector3d normal;
};
// Real line/route geometry facade for uEm03. Caller supplies the actual live
// scene, mutable11C0 and its notification owner, and category5/6 manager
// snapshot. An unbound/malformed reached owner refuses, never a clear ray.
class BeeSceneQueries : public CrowRouteObstructionQueries {
 uint _room;
 CrowRouteFilter _filter;
 const CollisionLineScene &_scene;
 const CollisionExtendedQuery &_profile;
 const CollisionLineSceneNotification &_notification;
 const RouteActorRegistry &_actors;
 CollisionLineConfig _config;
 CollisionLineSceneHost *_traversal;
 CollisionLineScenePublicationHost *_publication;
 bool actors(const Math::Vector3d &from,const Math::Vector3d &to,bool &blocked)override;
public:
 BeeSceneQueries(uint room,const CrowRouteFilter &filter,const CollisionLineScene &scene,
  const CollisionExtendedQuery &profile,const CollisionLineSceneNotification &notification,
  const RouteActorRegistry &actors,const CollisionLineConfig &config,
  CollisionLineSceneHost *traversal=nullptr,CollisionLineScenePublicationHost *publication=nullptr):
  CrowRouteObstructionQueries(room,filter),_room(room),_filter(filter),_scene(scene),_profile(profile),
  _notification(notification),_actors(actors),_config(config),_traversal(traversal),_publication(publication){}
 // Original4D4C20 point AND reported normal, as idle/action2 require.
 // A valid miss writes destination and retains the prior normal.
 bool probe(const Math::Vector3d &from,const Math::Vector3d &to,CollisionSceneSegmentResult &result)const;
 // Original471560, called on actor10E0. Its E0 aliases actor11C0 above.
 // Copies profile; sets group=currentGroup, mask|8000,bucket1,C8=true.
 // Queries (requested.X,referenceY+5,requested.Z)->requested DIRECTLY,
 // without4D4C20's tiny-line gate. Miss writes height=-10000 and retains
 // prior normal; numeric/owner refusal preserves all result fields.
 bool bodyHeight(float referenceY,const Math::Vector3d &requested,BeeHeightContact &result)const;
 bool segment(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit,Math::Vector3d &point)override;
 // Original4F09F0 and4F0110 are distinct algorithms over actor1578..157D.
 // Position/target are source world points; no floor/render-bound projection.
 bool cached(const RouteGraph *graph,const Math::Vector3d &position,const Math::Vector3d &target,
  CrowRouteState &state,Math::Vector3d &waypoint);
 bool prediction(const RouteGraph &graph,const Math::Vector3d &position,const Math::Vector3d &playerFeet,
  CrowRouteState &state,Math::Vector3d &waypoint);
};
} }
#endif
