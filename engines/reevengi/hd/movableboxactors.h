/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOVABLEBOXACTORS_H
#define REEVENGI_HD_MOVABLEBOXACTORS_H
#include "engines/reevengi/hd/movablepushsource.h"
#include "engines/reevengi/hd/sourceeuler.h"
namespace Reevengi { namespace HD {
struct MovableBoxActorGeometry {
 Math::Vector3d position,angles;MovablePushBox box;
 SourcePackedTrigBackend trig=kSourceModernPacked;
};
// Original473140 and46F680, not generic SAT/OBB intersection. Original checks
// the four vertices of each quad and then its literal four-times-first-vertex
// point. Preserve that behavior for crossing outlines with no contained vertex.
// Source499740 compares actor-root floor bands before the planar quad test.
bool intersectOriginalMovableBoxes(const MovableBoxActorGeometry &,const MovableBoxActorGeometry &,bool &hit);
struct PlayerBoxContact {
 uint32 direction=0;Math::Vector3d delta;float deltaW=0;
};
// Original46E1E0, reached by472F20's nonbox-player/box-other branch.
// radius is the player's1110 (not1114); current/previous are actual root-body
// centers. axisYaw is the second78D2B0 yaw read after contour admission.
// Returns the source side1..4 and681070 correction, not a guessed proximity
// contact. The caller publishes the contacted box's actual FC0/FC4 identity.
bool queryOriginalPlayerBoxContact(const Math::Vector3d &previous,const Math::Vector3d &current,
 float radius,const MovableBoxActorGeometry &,float axisYaw,PlayerBoxContact &);
struct MovableBoxSeparation {
 Math::Vector3d delta;bool other=false;uint32 returned=0;
};
//46DB30 AFTER its real473140 admission. Each geometry contains that actor's
//later full Euler read; axis yaw is its preceding independent yaw read.
//previous is the owner's actual10B0 root, not a guessed movement direction.
//The source immovable-owner branch can defer other movement yet return0.
bool separateOriginalMovableBoxes(const MovableBoxActorGeometry &own,float ownAxisYaw,
 const Math::Vector3d &previous,bool immovable,const MovableBoxActorGeometry &other,
 float otherAxisYaw,MovableBoxSeparation &);
struct MovableBoxActorReference {
 void *actor=nullptr;MovableBoxActorGeometry geometry;uint16 shapeFlags=0;
};
class MovableBoxActorsHost {
public:
 virtual ~MovableBoxActorsHost(){}
 // Re-read the actual body2C8 owner. A confirmed absent owner is a valid
 // null, while an unbound actor manager must refuse.
 virtual bool currentBoxOwner(MovableBoxActorReference *&)=0;
 virtual bool boxActorQueryFlags(const MovableBoxActorReference &,uint32 &)=0;
 //4EB650(4,6,FFFFFFFF,actualOwner,1),then4EBB00(0), in source order.
 virtual bool beginOtherBoxes(const MovableBoxActorReference &)=0;
 virtual bool currentOtherBox(MovableBoxActorReference *&)=0;
 virtual bool nextOtherBox()=0;
 virtual bool otherBoxesIntersect(const MovableBoxActorReference &,const MovableBoxActorReference &,bool &hit)=0;
};
// Complete471B10 traversal. Player/enemy nonboxes are skipped by the authored
// flags/radius/shape gates; no dead/visibility/proximity substitute is used.
bool queryOriginalMovableBoxActors(MovableBoxActorsHost &,uint32 &returned);
} }
#endif
