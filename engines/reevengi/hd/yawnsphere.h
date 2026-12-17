/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_YAWNSPHERE_H
#define REEVENGI_HD_YAWNSPHERE_H
#include "engines/reevengi/hd/yawn.h"
#include "engines/reevengi/hd/roomcollision.h"
#include "engines/reevengi/hd/collisionrootmotion.h"
namespace Reevengi { namespace HD {
// Source manager79c110/79bc90/79bd10/79ba60 values, kept separate from the
// mutable actor11c0 profile. Frame selection belongs to the scene worker.
struct YawnSphereManager {
 CollisionSurfaceRules rules;
 float staticStop=0,dynamicStop=0,speedBoundary=0,smallMotionSquared=0,slowDot=0,fastDot=0;
 bool bound=false;
};
YawnSphereManager sourceYawnSphereManager();
struct YawnSphereProfile {
 CollisionRegistryFilter filter;
 CollisionMotionConfig motion;
 CollisionSelectionCallbacks callbacks;
 bool bound=false,c8=true,c9=true,frontOnly=true,adjustContact=true;
};
// Original5d6370's temporary791a10 profile, then791df0(1,6100,1,1).
YawnSphereProfile sourceYawnSegmentSphereProfile();
// Constructor state only:680cf0->46ca30 copiesCE81b0 toactor11c0;
//571650 sets masks1/0/1. Later actor initialization/query flag writes must
// update this caller-owned profile before using it as a live actor owner.
YawnSphereProfile sourceYawnConstructedRootSphereProfile();
struct YawnSphereFrames { uint slotA=0,slotB=2; };
// Source4d4910: copy supplied profile, OR6000, zero-offset sphere,799090.
// Endpoints are already raised by the body/front owner; output hit means
// changed X or Z, even when the solver reports only a vertical correction.
// Uses the actual owned room registry. This adapter supports its ordinary
// root-SBC stages only and refuses any populated secondary/C8/C9/final family,
// including disabled entries, rather than silently dropping an executor.
// Callback owners must be staged by the caller; external effects cannot be
// rolled back. Profile copies remain isolated, while successful frame reset
// is published to the caller-owned worker slots.
class YawnSceneSphere final:public YawnBodyCollision,public YawnMotionCollision {
 const RoomCollisionScene &_scene;
 const YawnSphereManager &_manager;
 const YawnSphereProfile &_profile;
 YawnSphereFrames &_frames;
public:
 YawnSceneSphere(const RoomCollisionScene &scene,const YawnSphereManager &manager,
  const YawnSphereProfile &profile,YawnSphereFrames &frames):_scene(scene),_manager(manager),_profile(profile),_frames(frames) {}
 bool sweep(const Math::Vector3d &from,const Math::Vector3d &to,float radius,
  Math::Vector3d &resolved,bool &hit) const override;
 // Original5d6fb0: stationary scene sphere at supplied point+(0,100,0),
 // using this Yawn root profile. Returns clearance, not hit polarity;
 // vertical-only correction is clear. A failed owner preserves clear.
 // This is unrelated to the route category5/6 actor-body iterator.
 bool clearArea(const Math::Vector3d &point,float radius,bool &clear) const;
};
} }
#endif
