/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOTIONRESOURCES_H
#define REEVENGI_HD_MOTIONRESOURCES_H
#include "engines/reevengi/hd/motionchannelclock.h"
#include "common/str.h"
#include "math/vector3d.h"
#include "math/vector4d.h"
namespace Reevengi { namespace HD {
// Original LMT67 motion header. These raw root deltas are the source's
// nonloop/fallback values. For a looping clip7fed20 derives its actual delta
// from the service-bone255 start/end samples kept by MotionClip.
struct MotionChannelResource {
 bool bound=false;
 uint frames=0;
 int32 loopFrame=-1;
 Math::Vector3d rootTranslationDelta;
 Math::Vector4d rootRotationDelta;
 uint16 motionFlags=0,auxiliaryFlags=0;
 uint auxiliaryCount=0;
 uint32 auxiliaryOffset=0;
 Common::Array<MotionChannelMarkerRun> markerRuns[4];
};
// Extracts the actual four72-byte run descriptors at header+34, including
// their run count(+40) and array offset(+44), never the external MSL signals.
// Sparse clip indices remain sparse. Descriptor prefix fields are preserved
// by refusing unsupported nonzero prefix data, not silently dropping them.
// Nonzero auxiliary count/offset is retained for its separate required owner.
// Refusal preserves the destination resource array.
bool decodeMotionChannelResources(const Common::Array<byte> &data,
 Common::Array<MotionChannelResource> &resources,Common::String &error);
// Resource-only binding: clip end/loop, source option flags and four run arrays. Does not invent
// virtual68/6c assignment clocks/status/transition state or root callbacks.
bool bindMotionChannelResource(const MotionChannelResource &resource,MotionChannelSlot &slot);
// Source8000e0 B0/B4/B8 accumulation ONLY, under an explicitly proven identity
// root quaternion owner (both accumulated80 and loopdelta90). The caller must
// derive delta from the authored service4 start/end samples. This does not
// update the source's other quaternion/sample/cache/pose fields. Float32 order
// differs between forward and reverse, including multiple-wrap rounding.
// Refuses nonfinite inputs/intermediates or count>100000 without publication.
bool advanceIdentityMotionRootTranslation(Math::Vector3d &accumulated,
 const Math::Vector3d &delta,bool reverse,uint count);
} }
#endif
