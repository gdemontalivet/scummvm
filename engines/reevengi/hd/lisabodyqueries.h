/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISABODYQUERIES_H
#define REEVENGI_HD_LISABODYQUERIES_H
#include "lisabody.h"
#include "engines/reevengi/hd/yawnsphere.h"
#include "engines/reevengi/hd/collisionlinescenepublish.h"
namespace Reevengi { namespace HD {
// Source499740 signed truncation,including .125 bias. No guessed floorlabels.
bool sourceLisaHeightBand(const Math::Vector3d &,int32 &);
// Exact authored46F5B0 CCF5E0 quad;unknown profile refuses.
bool sourceLisaArea(uint32 profile,const Math::Vector3d &,bool &);
class LisaBodySceneQueries {
 const RoomCollisionScene &_room;const CollisionLineSceneNotification &_notification;
 CollisionLineConfig _config;const YawnSphereManager &_manager;YawnSphereFrames &_frames;
 CollisionLineSceneHost *_traversal;CollisionLineScenePublicationHost *_publication;
public:
 LisaBodySceneQueries(const RoomCollisionScene&r,const CollisionLineSceneNotification&n,
 const YawnSphereManager&m,YawnSphereFrames&f,CollisionLineSceneHost*t=nullptr,CollisionLineScenePublicationHost*p=nullptr):
 _room(r),_notification(n),_config(sourceCollisionLineConfig()),_manager(m),_frames(f),_traversal(t),_publication(p){}
 //792220 direct vs4D4C20 tiny-gated wrapper. Both publish actual scope,
 // reported normal and actual source selected word+4(category).
 bool line(const CollisionExtendedQuery &,const Math::Vector3d &,const Math::Vector3d &,
  bool tinyGate,LisaGroundHit &)const;
 //Shared799090 via existing proven YawnSceneSphere. Copies actual source
 //filter and constructor scalar config; retained mutableworker slots.
 bool sphere(const CollisionExtendedQuery &,const Math::Vector3d &,const Math::Vector3d &,
  float radius,Math::Vector3d &)const;
 //471420 actual +50/-floorReach directed query;miss -10000 preservesnormal.
 bool floorHeight(const CollisionExtendedQuery &,float floorReach,const Math::Vector3d &,
  float &height,Math::Vector3d &normal)const;
 //4E33E0: actual directed4D4C20 queries using the source sound profile.
 bool soundRoomScale(const Math::Vector3d &camera,const Math::Vector3d &sound,float &)const;
};
} }
#endif
