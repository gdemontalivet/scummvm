/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOTIONCHANNELCLOCK_H
#define REEVENGI_HD_MOTIONCHANNELCLOCK_H
#include "common/array.h"
#include "common/scummsys.h"
namespace Reevengi { namespace HD {
struct MotionChannelMarkerRun {uint32 value=0;int32 duration=0;};
// Source model4a0+140*channel. Wrapper and model clock share these fields.
struct MotionChannelSlot {
 uint16 id=0xffff,status=0,previousStatus=0;
 uint32 options=0;
 float interFrame=0,overshoot=0,previousStep=0;
 float transitionDuration=0,transitionRemaining=0,weight=0;
 float frame=0,previous=0,end=0,loop=0,speed=1,blend=0;
 bool markerStreamsBound=false;
 Common::Array<MotionChannelMarkerRun> markerRuns[4];
 uint32 markers[4]={},previousMarkers[4]={};
};
class MotionChannelClockHost {
public:
 virtual ~MotionChannelClockHost() {}
 // Original6c3b90 evaluates the slot+6c transition curve at this ratio.
 virtual bool transitionCurve(MotionChannelSlot &,uint channel,float ratio,float &value)=0;
 // Original8001b7..1f4 clears only model bone-cache owners equal to channel.
 virtual bool releaseBoneOwners(MotionChannelSlot &,uint channel)=0;
 // Original embedded root quaternion/position adjustment on loop wrapping.
 // This boundary owns the COMPLETE source root work, including setup and
 // final translation accumulation. Clock state has its resulting frame;
 // reverse/count retain the original number and direction of wraps.
 virtual bool wrapRoot(MotionChannelSlot &,uint channel,bool reverse,uint count)=0;
 // Original auxiliary cache previous-value shift, then7fa900(frame). Actual
 // channel bindings/curves are required; a successful no-op is valid only
 // when that owner's source resources are genuinely absent.
 virtual bool sampleCache(MotionChannelSlot &,uint channel,float frame)=0;
};
// Scalar timeline/status/transition clocks and four original marker streams
// from8000e0. This advances once in the model-update phase;487290/487340 are
// separate completion queries. Required host owners are never fake-cleared.
// Numeric refusal conserves slot; external callback effects require staging.
bool advanceMotionChannel(MotionChannelSlot &slot,float units,uint channel,MotionChannelClockHost &host);
} }
#endif
