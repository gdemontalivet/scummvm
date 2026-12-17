/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_BEEFLIGHT_H
#define REEVENGI_HD_BEEFLIGHT_H
#include "common/scummsys.h"
namespace Reevengi { namespace HD {
// Source5897f0: actor16a8 turn rate; orientation accessor/setter own yaw.
// scale=16ac, frameStep=actor1c. The early braking/counter-turn branches do
// NOT request an orientation update. yawRequested records that distinction.
struct BeeFlightSteeringState { float turnRate=0,yaw=0;bool yawRequested=false; };
bool advanceBeeFlightSteering(BeeFlightSteeringState &state,float angle,
 float scale,float accelerationFactor,float maximumFactor,float frameStep);
// Source5899a0: previous/current vertical velocities are1694/169c.
// This primitive only changes velocities; position integration is a separate
// source controller using their trapezoid and frameStep.
struct BeeFlightHeightState { float previousVelocity=0,velocity=0; };
bool advanceBeeFlightHeight(BeeFlightHeightState &state,float height,float target,
 float scale,float accelerationFactor,float maximumFactor,float frameStep);

enum BeeFlightMotionOperation {
 kBeeFlightAuxiliary,kBeeFlightPrimary,kBeeFlightBlend,kBeeFlightWeight,
 kBeeFlightSecondaryComplete,kBeeFlightPrimaryComplete
};
struct BeeFlightMotionRequest {
 BeeFlightMotionOperation operation=kBeeFlightAuxiliary;
 uint a=0,b=0,c=0,d=0,e=0,f=0;
};
class BeeFlightMotionOwner {
 public:
 virtual ~BeeFlightMotionOwner() {}
 // Called in original order, including a fresh secondary lookup after base
 // assignment and the two separate zero-turn direction branches.
 virtual bool currentMotion(uint slot,uint &motion)=0;
 virtual bool request(const BeeFlightMotionRequest &request)=0;
};
// Source5896b0: frames at1018/1048 are truncated through signed64 then used
// as low32 words by680fb0/680f60. Auxiliary is4875f0(14,1,0), primary request
// is680fb0(a,b,c,d), blend680f60(a,b,c,d,e,f). Finish queries retain their
// original side effects. Callback owner effects cannot be rolled back.
bool synchronizeBeeFlightMotion(float primaryFrame,float secondaryFrame,float turnRate,
 BeeFlightMotionOwner &owner);
} }
#endif
