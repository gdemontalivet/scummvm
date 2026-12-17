/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/motionmodelupdate.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool finite(float value){return fabsf(value)<1e12f;}
static float mul(float a,float b){volatile float value=a*b;return value;}
static float add(float a,float b){volatile float value=a+b;return value;}
static float sub(float a,float b){volatile float value=a-b;return value;}
bool evaluateMotionTransitionCurve(float first,float second,float ratio,float &value){
 if(!finite(first) || !finite(second) || !finite(ratio))return false;
 const float a=mul(first,3),b=mul(second,3),c=mul(first,6),square=mul(ratio,ratio);
 const float cubic=mul(square,ratio),linear=mul(a,ratio);
 const float result=add(add(mul(add(sub(a,b),1),cubic),linear),mul(sub(b,c),square));
 if(!finite(result))return false;value=result;return true;
}
static bool valid(const MotionModelUpdateState &s,const MotionControllerModel &m){
 if(s.channelCount>3 || !finite(m.units))return false;
 for(uint i=0;i<s.channelCount;++i){const auto &v=m.slots[i];
  if(!finite(v.frame) || !finite(v.end) || !finite(v.speed) || !finite(s.intervals[i].from) || !finite(s.intervals[i].to))return false;
 }return true;
}
bool updateMotionModel(MotionModelUpdateState &state,MotionControllerModel &model,MotionModelUpdateHost *host){
 if(!valid(state,model))return false;
 if(!state.resourceBound || !state.channelCount)return true;
 if(!host)return false;
 auto next=state;auto staged=model;
 for(uint i=0;i<next.channelCount;++i)if(staged.slots[i].status&2){
  if(!host->refresh(next,staged) || next.channelCount!=state.channelCount || !valid(next,staged))return false;break;
 }
 uint32 options=0;for(uint i=0;i<next.channelCount;++i)options|=staged.slots[i].options;
 next.flags=(next.flags&0xff000000)|(options&0xffffff)|(next.retainedFlags&0xffffff);
 if(!(next.flags&0x20000000)){
  for(uint i=0;i<next.channelCount;++i)if(staged.slots[i].status&0x100){
   if(!host->resetPose(next,staged))return false;break;
  }
 }else{
  for(uint i=0;i<next.channelCount;++i){const auto &slot=staged.slots[i];if(slot.id==0xffff)continue;
   const float predicted=add(mul(slot.speed,staged.units),slot.frame);
   if(!finite(predicted))return false;
   float from=slot.frame<=slot.end ? slot.frame:slot.end;
   float to=predicted<=slot.end ? predicted:slot.end;
   if(from<=0)from=0;if(to<=0)to=0;
   if(slot.options&0x800)from=floorf(from);
   next.intervals[i].from=from;next.intervals[i].to=to;
  }
  if(!host->rootMotion(next,staged))return false;
  if(next.boneCount && !(staged.slots[0].options&0x200)){
   if(!(next.flags&0x82004140)){
    if(!host->ordinaryPose(next,staged))return false;
   }else if(!host->specialPose(next,staged))return false;
  }
 }
 if(!host->advanceClock(next,staged) || !valid(next,staged))return false;
 state=next;model=staged;return true;
}
} }
