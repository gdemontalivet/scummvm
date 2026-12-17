/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOTIONFRAMEEVENT_H
#define REEVENGI_HD_MOTIONFRAMEEVENT_H
#include "common/scummsys.h"
namespace Reevengi { namespace HD {
struct MotionControllerState;
struct MotionControllerModel;
// Exact motion-slot inputs consumed by487770. These are not MOT run bits.
// flags4C bit1 requires the actual +A8 slot owner and its uint16 +4A6 word;
// modelSlotPresent distinguishes an absent native binding from a zero word.
struct MotionFrameEventState {
 float frameCount14=0,currentFrame18=0;
 uint32 previousInteger1C=0,flags4C=0;
 byte initial20=0;
 bool modelSlotPresent=false;
 uint16 modelSlotFlags4A6=0;
};
// Original487770 queries whether an UNSIGNED frame number is crossed.
// Reverse and resource-bit4 branches retain the source's literal intervals.
// Current frame uses truncation, not rounding; the valid native frame domain
// is finite/nonnegative/<2^32. Missing reached model metadata or nonfinite
// reached frame-count refuses and preserves the supplied result.
bool crossedMotionFrame(const MotionFrameEventState &state,uint32 frame,bool &crossed);
// Read the real wrapper fields: +1C is integerFrame; previousInteger is +24
// and belongs to a different owner. Queries never maintain or tick the model.
bool crossedControllerMotionFrame(const MotionControllerState &state,const MotionControllerModel *model,
 uint32 frame,bool &crossed);
} }
#endif
