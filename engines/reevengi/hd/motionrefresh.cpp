/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/motionrefresh.h"
#include <cmath>
namespace Reevengi { namespace HD {
static void capture(MotionTransitionBone &to,const MotionRefreshBone &from,bool position){
 to.rotation=from.rotation;
 if(position){to.position=from.position;to.scale=from.scale;}
}
bool refreshMotionChannels(MotionRefreshState &state,MotionControllerModel &model,MotionRefreshHost &host){
 if(state.channelCount>4 || state.bones.size()>4096 || state.transitions.size()!=state.bones.size())return false;
 for(uint channel=0;channel<state.channelCount;++channel){
  if(state.channels[channel].bones.size()!=state.bones.size())return false;
  const auto &slot=motionRefreshSlot(state,model,channel);
  if(!std::isfinite(slot.transitionDuration) || !std::isfinite(slot.transitionRemaining) || !std::isfinite(slot.weight))return false;
 }
 int firstChanged=-1,firstActive=-1;
 for(int channel=0;channel<state.channelCount;++channel){
  if(firstChanged<0 && (motionRefreshSlot(state,model,channel).status&2))firstChanged=channel;
  if(firstActive<0 && motionRefreshSlot(state,model,channel).id!=0xffff)firstActive=channel;
 }
 if(firstChanged<0)return true;
 auto next=state;auto controller=model;
 if(firstActive>=0){
  next.flags|=0x20000000;
  for(int channel=int(state.channelCount)-1;channel>=firstChanged;--channel){
   auto &slot=motionRefreshSlot(next,controller,channel);auto &data=next.channels[channel];
   if(!(slot.status&2)){
    if(slot.id!=0xffff && slot.weight==1)for(uint bone=0;bone<next.bones.size();++bone){
     auto &transition=next.transitions[bone];
     if(!(transition.flags&0x38))transition.flags|=(data.bones[bone].flags>>4)&7;
    }
    continue;
   }
   slot.status&=~2;
   const bool blend=slot.transitionDuration>1.1920928955078125e-7f && (slot.weight>0 || channel==firstActive);
   if(blend)for(uint bone=0;bone<next.bones.size();++bone){
    auto &transition=next.transitions[bone];
    if(!(transition.flags&0x38) && (transition.owner==channel || (data.bones[bone].flags&~(transition.flags&7)&15)))transition.flags|=8;
   }
   //7fe5d0 clears reader pointer/weight pairs, roots and metadata, retaining
   // the predictive step20/30 and reader cursor words for their real owners.
   const auto stepPosition=data.roots.stepPosition;const auto stepRotation=data.roots.stepRotation;
   data.roots=MotionRootState();data.roots.stepPosition=stepPosition;data.roots.stepRotation=stepRotation;
   data.loopPosition=Math::Vector3d();data.loopRotation=Math::Vector4d(0,0,0,1);
   data.auxiliaryCount=0;data.auxiliaryOffset=0;
   data.positionReader.words[0]=data.positionReader.words[3]=0;
   data.rotationReader.words[0]=data.rotationReader.words[3]=0;
   for(auto &bone:data.bones){bone.flags=0;for(auto &reader:bone.readers)reader.words[0]=reader.words[3]=0;}
   for(uint lane=0;lane<4;++lane)slot.markerRuns[lane].clear();slot.markerStreamsBound=false;
   if(!host.bindChannel(next,controller,channel))return false;
   if(slot.transitionRemaining!=0)slot.status|=0x100;
   if(blend)for(uint bone=0;bone<next.bones.size();++bone){
    auto &transition=next.transitions[bone];
    if(!(transition.flags&0x30) && ((transition.flags&8) || (data.bones[bone].flags&~(transition.flags&7)&15))){
     capture(transition,next.bones[bone],slot.transitionRemaining!=0);
     if(slot.transitionRemaining!=0){transition.flags|=0x10;transition.owner=channel;}
     else transition.owner=-1;
    }
   }
  }
  next.retainedFlags|=next.flags&0xffffff;
  for(auto &transition:next.transitions)transition.flags&=0x20;
 }else{
  next.flags&=~0x20000000;
  if(next.resourceBound){
   // Source clears changed bits at/below the highest changed channel and
   // captures every joint even though all three IDs are FFFF.
   int owner=-1;
   for(int channel=int(state.channelCount)-1;channel>=firstChanged;--channel)if(motionRefreshSlot(next,controller,channel).status&2){owner=channel;break;}
   for(int channel=owner;channel>=firstChanged;--channel)motionRefreshSlot(next,controller,channel).status&=~2;
   for(uint bone=0;bone<next.bones.size();++bone){auto &transition=next.transitions[bone];capture(transition,next.bones[bone],true);transition.flags&=0x20;transition.owner=owner;}
   next.retainedFlags|=next.flags&0xffffff;
   if(!host.resetPose(next,controller))return false;
  }
 }
 state=next;model=controller;return true;
}
} }
