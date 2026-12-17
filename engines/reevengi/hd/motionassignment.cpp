/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/motionassignment.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool number(float value){return std::isfinite(value) && fabsf(value)<1e12f;}
static float add32(float a,float b){volatile float value=a+b;return value;}
static int32 truncate32(float value){
 // CVTTSS2SI's integer-indefinite result, also used for out-of-range starts.
 return value>=2147483648.f || value< -2147483648.f ? int32(0x80000000U):int32(value);
}
static bool initialMarkers(const Common::Array<MotionChannelMarkerRun> &runs,int32 low,int32 high,uint32 &flags){
 int64 cursor=0;flags=0;
 for(const auto &run:runs){
  if(run.duration<0 || (cursor+=run.duration)>2147483647)return false;
  if(cursor>low)flags|=run.value;if(cursor>high)break;
 }
 return true;
}
bool assignMotionChannel(MotionChannelSlot &slot,MotionAssignmentState &state,
 const MotionControllerBinding &request,const MotionChannelResource *resource,
 bool modelDataPresent,MotionAssignmentHost &host,bool &resolved){
 if(request.channel>=16 || !number(request.duration) || !number(request.start) || !number(request.speed) ||
  !number(slot.overshoot) || state.auxiliaryCache.size()>100000)return false;
 const bool present=modelDataPresent && request.motion!=0xffff && resource && resource->bound;
 if(present && (!resource->frames || resource->frames>10000 || resource->loopFrame< -1 ||
  resource->loopFrame>=int(resource->frames) || resource->auxiliaryCount>31 || (!state.auxiliaryStorageBound && !state.auxiliaryCache.empty())))return false;
 auto next=slot;auto cache=state;
 const float adjusted=request.options&0x20000 ? add32(request.start,next.overshoot):request.start;
 if(!number(adjusted))return false;
 next.transitionDuration=request.duration;next.status=next.previousStatus=2;
 if(request.channel==0 && next.id==0xffff){next.transitionRemaining=0;next.blend=0;}
 else {next.status=0x102;next.transitionRemaining=request.duration;next.blend=1;}
 next.id=uint16(request.motion);next.speed=request.speed;next.options=request.options;
 next.weight=1;next.loop=0;
 if(present){
  next.end=float(resource->frames-1);next.frame=next.previous=MIN(next.end,adjusted);
  next.interFrame=request.start;if(resource->loopFrame<0)next.options|=4;
  const int32 low=truncate32(MIN(next.end,MAX(request.start,0.f))),high=truncate32(next.frame);
  for(uint lane=0;lane<4;++lane){
   next.markerRuns[lane]=resource->markerRuns[lane];
   if(!initialMarkers(next.markerRuns[lane],low,high,next.markers[lane]))return false;
  }
  next.markerStreamsBound=true;
  for(auto &record:cache.auxiliaryCache){record.previous=record.current;record.current=record.value=0;}
  cache.auxiliaryCount=MIN<uint>(cache.auxiliaryCache.size(),resource->auxiliaryCount);
  cache.auxiliaryOffset=resource->auxiliaryOffset;
  if(!host.sampleAssignedCache(next,cache,request.channel,float(high)))return false;
 }else{
  next.options&=0xffefbfbf;next.frame=next.previous=next.interFrame=next.end=0;next.id=0xffff;
  for(auto &flags:next.markers)flags=0;
  cache.auxiliaryCount=0;cache.auxiliaryOffset=0;
  if(cache.auxiliaryStorageBound)for(auto &record:cache.auxiliaryCache)record.value=0;
  // Existing stream pointers/previous marker words and current/previous aux
  // values survive the source's missing-resource branch.
 }
 slot=next;state=cache;resolved=present;return true;
}
} }
