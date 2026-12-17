/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_BEEBODY_H
#define REEVENGI_HD_BEEBODY_H
#include "engines/reevengi/hd/collisionextended.h"
namespace Reevengi { namespace HD {
struct BeeBodyActor {
 uint32 identity=0,queryFlags=0;
 float lower=0; // actor1114, root body34
 uint16 mode=0; //actor111e, root body3e
};
struct BeeBodyState {
 bool actorPresent=true;uint32 actor=0,queryFlags=0;
 Math::Vector3d actorPosition,previousActorPosition,storedCenter; //40,10b0,body60
 float radius=25,lower=0,height=20;uint16 bone=1,flags=1;
 // Actor1170 is body90's source HEIGHT-CONTACT NORMAL, not velocity.
 Math::Vector3d contactNormal,movementDirection,resolvedDelta; //90,a0,b0
 uint32 pairContact=0,pairActor=0;
 bool attachedActorPresent=false;uint32 attachedActor=0; // body50/54 lookup result
 CollisionExtendedQuery profile; //actualmutableactor11c0, bodye0
};
class BeeBodyOwner {
public:
 virtual ~BeeBodyOwner() {}
 // Actual4EB650(category3,mask6,-1,self,1) snapshot in original order.
 // An empty bound registry is valid; missing registry is failure.
 virtual bool actors(uint category,uint mask,uint32 self,Common::Array<BeeBodyActor> &actors)=0;
 // Mandatory actual472F20 geometry branch after all source gates pass.
 // The initialized bee lower=0 takes the original early-out before this call.
 virtual bool actorPair(BeeBodyState &state,const BeeBodyActor &other,uint32 &returned)=0;
 // Actual472B50(root node10) using owned bones/root/frame, not mesh bounds.
 virtual bool center(const BeeBodyState &state,Math::Vector3d &position)=0;
 // Actual4D4C20 line wrapper, including its tiny-segment gate and complete
 // typed scene traversal/publication. Miss preserves normal, returns to.
 virtual bool segment(const CollisionExtendedQuery &profile,const Math::Vector3d &from,
  const Math::Vector3d &to,bool &hit,Math::Vector3d &point,Math::Vector3d &normal)=0;
 // Actual799090 sliding zero-offset sphere; radius is body30. Profile is
 // a source copy with triangleMask|6000,bucket1,C8true. All reached
 // C8/C9/final owners are mandatory; unsupported geometry must refuse.
 virtual bool sphere(const CollisionExtendedQuery &profile,const Math::Vector3d &from,
  const Math::Vector3d &to,float radius,Math::Vector3d &resolved)=0;
 // Actual471560: from=(requestedXZ,referenceY+5),to=requested; cloneprofile
 // retains group, usesmask|8000,bucket1,C8true. Misssetsheight=-10000,
 // retainsnormal; sourcequery classification determines hit.
 virtual bool height(const BeeBodyState &state,float referenceY,const Math::Vector3d &requested,
  bool &hit,float &height,Math::Vector3d &normal)=0;
 // Actual4EC610(body50/54). A resolved source invalid handle is a valid
 // absent result, not permission to skip a populated owner.
 virtual bool attached(const BeeBodyState &state,bool &present,uint32 &identity)=0;
 virtual bool separateOther(BeeBodyState &state,uint32 other,const Math::Vector3d &delta)=0;
 // Actual681070(delta,0), including actor/bone translation,10c0 and1440.
 // Caller must update state.actorPosition to the source result.
 virtual bool move(BeeBodyState &state,const Math::Vector3d &delta)=0;
};
// Original471250 actor pair enumeration, and4722F0 source A0 orchestration.
// Owners are mandatory; unsupported geometry refuses. State commits on success;
// issued external owner effects cannot be rolled back.
// Actual472B50 for the authored uEm03 zero-offset body20. Bone mapping and
// world-node translation belong to the live model owner. A zero/missing map
// falls back to actor root; flag10 preserves boneY, otherwise actorY+radius.
// The existing fallback API is bounded to the authored yaw-only root profile;
// general fallback Euler math and nonzero local offsets are separate owners.
bool sourceBeeRootBodyCenter(const BeeBodyState &state,bool mappedBone,
 const Math::Vector3d &boneWorld,Math::Vector3d &center);
bool queryBeeBodyActors(BeeBodyState &state,BeeBodyOwner &owner,uint32 &returned);
bool resolveBeeBodyScene(BeeBodyState &state,BeeBodyOwner &owner);
// Original4726B0 line/slide/line wrapper, exposed for direct owner validation.
bool sweepBeeBody(const BeeBodyState &state,BeeBodyOwner &owner,const Math::Vector3d &from,Math::Vector3d &to);
} }
#endif
