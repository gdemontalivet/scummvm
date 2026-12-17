/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOTIONBINDING_H
#define REEVENGI_HD_MOTIONBINDING_H
#include "engines/reevengi/hd/motionrefresh.h"
#include "engines/reevengi/hd/motionresources.h"
namespace Reevengi { namespace HD {
// Actual descriptor mode0 profile, proven across every installed em03 track.
// Reader word0 is a stable native track handle, not a fabricated source pointer.
struct MotionBindingTrack {
 byte bone=255,service=0,mode=0;
 uint32 handle=0;
 // Descriptor+0c encoded-stream address represented as a stable native file
 // offset/handle; reader word1 is the distinct floating time cursor.
 uint32 initialDataOffset=0;
 float weight=1;
};
class MotionBindingHost {
public:
 virtual ~MotionBindingHost() {}
 // Actual service4/service3 samples through the already-bound channel readers.
 // Null readers must produce the source zero position / identity quaternion.
 virtual bool sampleRoot(MotionRefreshState &,uint channel,float frame,Math::Vector3d &,Math::Vector4d &)=0;
};
//7fed20 ordinary joint-mode0 resource binder, including reader weights/masks,
// scale option40, root loop deltas and previous-root transition baseline.
// A null resource is the genuine source no-op (after refresh reset). Other
// modes refuse before publication. Host sampling must use staged channel data.
bool bindOrdinaryMotionChannel(MotionRefreshState &,MotionControllerModel &,uint channel,
 const MotionChannelResource *resource,const Common::Array<MotionBindingTrack> &tracks,
 const byte *boneMapping,uint auxiliaryCapacity,MotionBindingHost &);
} }
#endif
