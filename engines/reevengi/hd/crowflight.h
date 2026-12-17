/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CROWFLIGHT_H
#define REEVENGI_HD_CROWFLIGHT_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
// Original em01 +169c/+16a0/+16a4/+16a8 and independent update timers.
struct CrowFlight {
 float speed=0,vertical=0,speedScale=1,turn=0;
 float attackCooldown=0,perchCooldown=0,contactCooldown=0;
 float flapTimer=0,routeTimer=0;
 Math::Vector3d targetOffset;
};
bool initializeCrowFlight(uint token,const byte random[5],CrowFlight &state);
bool advanceCrowTimers(CrowFlight &state,float units);
// 487370: its final argument is blend duration; flags0x40 reverse playback.
float crowMotionPlayback(uint flags);
// 581ce0 keeps common part0 on;580da0 switches only parts1/2.
uint64 crowVisibleParts(uint variant);
// These original movement stages do not choose routes, attacks or collisions.
bool advanceCrowVertical(CrowFlight &state,Math::Vector3d &position,float targetHeight,float acceleration,float maximumSpeed,float units);
bool advanceCrowSpeed(CrowFlight &state,Math::Vector3d &position,float pitch,float yaw,float acceleration,float targetSpeed,float units);
bool advanceCrowTurn(CrowFlight &state,float &yaw,float difference,float acceleration,float maximumRate,float units);
struct CrowLift {
 uint phase=0;
 float delay=0;
 bool flown=false;
};
struct CrowLiftStep {
 uint part=0,motion=0,flags=0;
 float blendFrames=0;
 bool advancePrevious=false,requestFlap=false,startedFlight=false;
 uint randomDraws=0;
};
// 580bd0. Motion completion and the original RNG bytes are caller boundaries.
bool advanceCrowLift(CrowLift &state,CrowFlight &flight,uint token,float units,bool motionComplete,byte timerRandom,byte flightRandom,CrowLiftStep &step);
struct CrowFlightControl {
 bool entered=false;
 float recovery=0;
};
struct CrowFlightStep {
 uint motion=4,flags=1;
 float blendFrames=2,playback=1;
};
// 57f840 after source route/joint/room-height target resolution.
bool advanceCrowGalleryFlight(CrowFlightControl &control,CrowFlight &flight,Math::Vector3d &position,float &yaw,const Math::Vector3d &resolvedTarget,float pitch,const Math::Vector3d &collision,float units,CrowFlightStep &step);
} }
#endif
