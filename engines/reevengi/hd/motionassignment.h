/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOTIONASSIGNMENT_H
#define REEVENGI_HD_MOTIONASSIGNMENT_H
#include "engines/reevengi/hd/motioncontroller.h"
#include "engines/reevengi/hd/motionresources.h"
namespace Reevengi { namespace HD {
// Model+f34 records owned by this channel. Source7fe290 shifts previous=current,
// then clears value/current before7fa900. A missing source clears only value.
struct MotionAssignmentCache {uint32 value=0,current=0,previous=0;};
struct MotionAssignmentState {
 bool auxiliaryStorageBound=true;
 Common::Array<MotionAssignmentCache> auxiliaryCache;
 uint auxiliaryCount=0;
 uint32 auxiliaryOffset=0;
};
class MotionAssignmentHost {
public:
 virtual ~MotionAssignmentHost() {}
 // Actual7fa900 at the TRUNCATED assigned frame, after cache reset and source
 // binding. Metadata with no source offset has a proven immediate return;
 // any nonzero source requires its real sampler owner.
 virtual bool sampleAssignedCache(MotionChannelSlot &,MotionAssignmentState &,uint channel,float frame)=0;
};
// Actual7fe290, shared by primary/other model channel assignment. Virtual68
// (47f4a0) only forwards to virtual6c with channel0. Resource
// lookup(bank=(motion>>8)&15,index=motion&255) is caller-owned. A null/unbound
// resource or absent model data takes the source's failed-resolution branch.
// `resolved` is the source AL result; false is a valid completed assignment
// (e.g. disabling idFFFF), distinct from this function's refusal return.
// This is assignment only: slot.loop is initially0;7fe5d0/7fed20 must later
// refresh root/bone/transition owners and publish the resource's loop/options.
// No same-ID shortcut: every invocation resets exactly the source fields.
// Refusal conserves slot/state/resolved; external callback effects need staging.
bool assignMotionChannel(MotionChannelSlot &slot,MotionAssignmentState &state,
 const MotionControllerBinding &request,const MotionChannelResource *resource,
 bool modelDataPresent,MotionAssignmentHost &host,bool &resolved);
} }
#endif
