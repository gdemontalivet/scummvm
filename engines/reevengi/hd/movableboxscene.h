/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOVABLEBOXSCENE_H
#define REEVENGI_HD_MOVABLEBOXSCENE_H
#include "engines/reevengi/hd/movablepushsource.h"
#include "engines/reevengi/hd/collisionextended.h"
namespace Reevengi { namespace HD {
struct MovableBoxSceneState {
 bool bound=false,actorPresent=true;uint32 queryFlags=0;uint16 shapeFlags=0;
 Math::Vector3d position,resolvedDelta;float resolvedW=0;MovablePushBox box;
 CollisionExtendedQuery profile;
};
class MovableBoxSceneHost {
public:
 virtual ~MovableBoxSceneHost(){}
 virtual bool boxYaw(float &yaw)=0;
 virtual bool boxSinCos(float yaw,float &sine,float &cosine)=0;
 // Actual4D4C20 with this body's CURRENT profile. Missing world traversal
 // is failure, not a valid clear ray. Miss point/normal are not consumed.
 virtual bool boxSceneSegment(const CollisionExtendedQuery &,const Math::Vector3d &from,
  const Math::Vector3d &to,bool &hit,Math::Vector3d &point,Math::Vector3d &normal)=0;
 //681070(delta,0), including the actual root/cached model/home/dirty owners.
 // Source calls this once after all twelve rays, even with a zero delta.
 virtual bool moveBoxSceneActor(MovableBoxSceneState &,const Math::Vector3d &)=0;
};
// Original4728B0: yaw-only local segment, fixed rootY+30 query plane, source
// endpoint+normal*.1 correction and signed per-component accumulation.
bool queryOriginalMovableBoxSegment(MovableBoxSceneState &,const Math::Vector3d &localFrom,
 const Math::Vector3d &localTo,MovableBoxSceneHost &,uint32 &returned);
// Original471C20 flag2 branch. Twelve rays always run in source order; no
// early-out, guessed corner sweeps, floor snap or mesh-derived box dimensions.
// Non-box branch remains owned by its existing ground-node controller.
bool resolveOriginalMovableBoxScene(MovableBoxSceneState &,MovableBoxSceneHost &,uint32 &returned);
} }
#endif
