/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOTIONREFRESH_H
#define REEVENGI_HD_MOTIONREFRESH_H
#include "engines/reevengi/hd/motioncontroller.h"
#include "engines/reevengi/hd/motionrootsample.h"
namespace Reevengi { namespace HD {
// Source model+ef0 entries, stride40. Captured local pose is preserved when
// flags are cleared: it is consumed by ordinary/special pose transition code.
struct MotionTransitionBone {
 int32 owner=-1;
 uint32 flags=0;
 Math::Vector4d rotation=Math::Vector4d(0,0,0,1);
 Math::Vector3d position,scale;
};
// Source joint stridea0: rotation60, current position80, scale70, bind position50.
struct MotionRefreshBone {
 Math::Vector4d rotation=Math::Vector4d(0,0,0,1);
 Math::Vector3d position,scale,bindPosition;
 byte mode=0;
};
// Per-bone channel-cache stride34. Reader identities belong to the host;
// this helper owns the source presence/unit/procedural flags at+30.
struct MotionRefreshReader {uint32 words[4]={};};
struct MotionRefreshBoneChannel {MotionRefreshReader readers[3];uint32 flags=0;};
struct MotionRefreshChannel {
 Common::Array<MotionRefreshBoneChannel> bones;
 MotionRefreshReader positionReader,rotationReader;
 MotionRootState roots;
 Math::Vector3d loopPosition;
 Math::Vector4d loopRotation=Math::Vector4d(0,0,0,1);
 uint auxiliaryCount=0;
 uint32 auxiliaryOffset=0;
};
struct MotionRefreshState {
 bool resourceBound=false;
 // Bee source constructor owns4 model slots; the actor wrapper exposes3.
 // Retain the fourth separately without changing the shared wrapper model.
 uint channelCount=3;
 MotionChannelSlot fourthSlot;
 MotionRefreshState(){fourthSlot.weight=1;fourthSlot.previousStep=1;}
 uint32 flags=0,retainedFlags=0; // model498/49c
 Common::Array<MotionRefreshBone> bones;
 Common::Array<MotionTransitionBone> transitions;
 MotionRefreshChannel channels[4];
};
inline MotionChannelSlot &motionRefreshSlot(MotionRefreshState&s,MotionControllerModel&m,uint channel){return channel==3 ? s.fourthSlot:m.slots[channel];}
inline const MotionChannelSlot &motionRefreshSlot(const MotionRefreshState&s,const MotionControllerModel&m,uint channel){return channel==3 ? s.fourthSlot:m.slots[channel];}
class MotionRefreshHost {
public:
 virtual ~MotionRefreshHost() {}
 // Actual7fed20. Caches/readers are reset first. Resolve id bank=(id>>8)&15,
 // clip=id&255 using genuine model ef4 resources; missing id/resource still
 // calls the binder with null. Must publish roots, authored flags/loop, bone
 // readers/masks and joint modes; success cannot stand for absent ownership.
 virtual bool bindChannel(MotionRefreshState &,MotionControllerModel &,uint channel)=0;
 // Actual7c7c30, only in the all-idFFFF branch with resourceBound.
 virtual bool resetPose(MotionRefreshState &,MotionControllerModel &)=0;
};
// Original7fe5d0, up to4 owned model slots: reverse changed-slot refresh, previous pose capture and
// transition owner selection. No source calls occur when no status bit2.
// The host receives staged values; external reader allocations must also stage.
bool refreshMotionChannels(MotionRefreshState &,MotionControllerModel &,MotionRefreshHost &);
} }
#endif
