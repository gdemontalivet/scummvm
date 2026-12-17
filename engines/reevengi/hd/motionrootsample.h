/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOTIONROOTSAMPLE_H
#define REEVENGI_HD_MOTIONROOTSAMPLE_H
#include "engines/reevengi/hd/motionchannelclock.h"
#include "engines/reevengi/hd/scene.h"
namespace Reevengi { namespace HD {
// Original model4a0+140*channel root fields. The clock's loop owner adjusts
// previousRotation(+80) / previousPosition(+b0); current samples are +a0/+d0.
// The +6c/+70 fields are transition-curve coefficients, not root positions.
struct MotionRootState {
 Math::Vector4d previousRotation=Math::Vector4d(0,0,0,1),currentRotation=Math::Vector4d(0,0,0,1),stepRotation=Math::Vector4d(0,0,0,1);
 Math::Vector3d previousPosition,currentPosition,stepPosition;
 // Authored service reader cache+0c, not model slot blend/weight.
 float positionWeight=0,rotationWeight=0;
};
struct MotionRootResult {
 Math::Vector3d displacement; // Model+ed0.
 Math::Vector4d rotation=Math::Vector4d(0,0,0,1); // Model+ee0.
};
class MotionRootSampleHost {
public:
 virtual ~MotionRootSampleHost() {}
 // Genuine service4/service3 samples, with null-reader zero/identity defaults.
 virtual bool sampleRoot(uint channel,float frame,Math::Vector3d &position,Math::Vector4d &rotation)=0;
};
// Original7fdef0 sampling interval before802f80 and BEFORE8000e0 advances.
// Option800 floors only the current sample, not the predicted next sample.
bool motionRootSampleFrames(const MotionChannelSlot &slot,float units,float &current,float &next);
// Original7fed20 previous-root baseline after the genuine7fe5d0 reset.
// Keeps prior predictive step20/30 for option10000, resets currentA0/D0,
// and handles zero-origin2, previous-step400 and mirrored roots. Resource
// readers/weights and loop deltaC0/90 must already have their actual owners.
bool bindMotionRootState(const MotionChannelSlot &slot,uint channel,float units,
 MotionRootSampleHost &host,MotionRootState &state);
// Original802f80 service-root samples, channel predictive root steps, ordinary
// and additive root layering, mirrored/absolute roots and model application.
// Run after genuine assignment/refresh, before skeletal pose and model clock.
// Refusal conserves roots, actor and result; sampler must not publish effects.
bool sampleMotionRoots(const MotionChannelSlot *slots,MotionRootState *roots,uint count,float units,
 MotionRootSampleHost &host,SceneActorTransform &actor,MotionRootResult &result);
} }
#endif
