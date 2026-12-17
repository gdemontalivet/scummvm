/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOTIONMODELUPDATE_H
#define REEVENGI_HD_MOTIONMODELUPDATE_H
#include "engines/reevengi/hd/motioncontroller.h"
namespace Reevengi { namespace HD {
struct MotionModelSampleInterval { float from=0,to=0; }; // Slot64/68.
struct MotionModelUpdateState {
 bool resourceBound=false;
 uint boneCount=0,channelCount=3;
 uint32 flags=0,retainedFlags=0; // Model498/49c, not per-channel options.
 MotionModelSampleInterval intervals[3];
};
class MotionModelUpdateHost {
public:
 virtual ~MotionModelUpdateHost() {}
 // Source7fe5d0: changed-channel binding, root/cache reset and per-bone
 // transition capture. This callback owns those effects completely.
 virtual bool refresh(MotionModelUpdateState &,MotionControllerModel &)=0;
 // Source7c7c30 restores the original model pose when no motion remains.
 virtual bool resetPose(MotionModelUpdateState &,MotionControllerModel &)=0;
 virtual bool rootMotion(MotionModelUpdateState &,MotionControllerModel &)=0; //802f80.
 virtual bool ordinaryPose(MotionModelUpdateState &,MotionControllerModel &)=0; //801160.
 virtual bool specialPose(MotionModelUpdateState &,MotionControllerModel &)=0; //801aa0 (decompiler interior label801d8d).
 // Source8000e0 executes LAST, after root and skeletal sampling. A query of
 // the actor wrapper does not substitute for this model update phase.
 virtual bool advanceClock(MotionModelUpdateState &,MotionControllerModel &)=0;
};
// Original6c3b90 with its two explicit slot6c/70 curve parameters. The slot
// constructor copies both from original BSS globalsD50D88/D50D8C (zero/zero).
// The default curve is t^3, not linear or smoothstep. No implicit clamping.
bool evaluateMotionTransitionCurve(float first,float second,float ratio,float &value);
// Typed translation of7fdef0 for the three actor-wrapper model channels.
// The source's selected channel count must be supplied, never inferred from
// non-FFFF IDs. Model/interval state publishes together after success. Hosts
// must stage their external effects; failed callbacks are not rolled back.
bool updateMotionModel(MotionModelUpdateState &state,MotionControllerModel &model,
 MotionModelUpdateHost *host);
} }
#endif
