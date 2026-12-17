/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_PLAYERPUSHANCHOR_H
#define REEVENGI_HD_PLAYERPUSHANCHOR_H
#include "engines/reevengi/hd/playerpush.h"
#include "engines/reevengi/hd/movablepushsource.h"
namespace Reevengi { namespace HD {
struct PlayerPushAnchorTarget {
 void *actor=nullptr;Math::Vector3d position;MovablePushBox box;
};
class PlayerPushAnchorHost {
public:
 virtual ~PlayerPushAnchorHost(){}
 // Actual4EC610(category,generation), not a proximity search. A resolved
 // stale handle may returnNULL; an unbound registry must refuse.
 virtual bool resolvePushTarget(uint32 category,uint32 identity,PlayerPushAnchorTarget *&)=0;
 // Two distinct source78D2B0 reads, then actualC00920 policy.
 virtual bool pushTargetYaw(const PlayerPushAnchorTarget &,float &)=0;
 virtual bool pushTargetSinCos(float yaw,float &sine,float &cosine)=0;
 // Only originalr20f/r202 reach this scene query. Mandatory791A10 filter
 // (7fffffff,3fffffff,0,0,10,0,1,1,0,1),791DF0(1,6000,1,1).
 virtual bool beginPushAnchorFilter()=0;
 //7931C0(from=to=proposed,offsetXYZ0,radius30). A valid clear is distinct
 // from unavailable physics. Result is source return!=0, not a floor snap.
 virtual bool pushAnchorSphere(const Math::Vector3d &proposed,bool &blocked)=0;
 //6A4230(C5B480 vec4=0,1,1,0), actual current-player owner required.
 virtual bool pushAnchorBlocked(PlayerPushState &)=0;
 virtual bool endPushAnchorFilter()=0;
};
// Full6A3CB0 lateral anchoring. Never invents a forward/normal-axis snap or
// reads rendering bounds. Does not advance player/model/movable-body time.
bool anchorOriginalPlayerPush(PlayerPushState &,uint32 stage,uint32 room,float units,PlayerPushAnchorHost &);
} }
#endif
