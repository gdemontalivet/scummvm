/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/motioncontroller.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool finite(float value){return fabsf(value)<1e12f;}
static bool valid(const MotionControllerState &s,const MotionControllerModel *m){
 if(!finite(s.frame) || !finite(s.publishedFrame) || !finite(s.speed) || !finite(s.publishedSpeed))return false;
 if(m)for(const auto &slot:m->slots)if(!finite(slot.weight) || !finite(slot.speed) || !finite(slot.frame) || !finite(slot.previous) || !finite(slot.end))return false;
 return true;
}
static float product(float a,float b){volatile float value=a*b;return value;}
static uint32 integerFrame(float frame){return uint32(int64(frame));} // SourceC00520 low32 of truncated signed64.
uint32 motionModelOptions(uint32 flags){
 uint32 value=(~flags&1)<<2;if(!(flags&0x10))value|=1;
 if(flags&0x2000)value|=0x400;if(flags&0x4000)value|=2;
 if(flags&0x100)value|=0x100;if(flags&0x8000)value|=0x40;return value;
}
bool synchronizeMotionController(MotionControllerState &s,MotionControllerModel *model){
 if(!valid(s,model))return false;if(!model)return true;
 auto &primary=model->slots[0],&secondary=model->slots[1];
 if(!s.secondaryTransition && secondary.id!=0xffff)secondary.weight=product(float(s.weight),.003921568859368563f);
 if(s.publishedSpeed!=s.speed){s.publishedSpeed=s.speed;primary.speed=s.speed;if(secondary.id!=0xffff)secondary.speed=s.speed;}
 if(s.flags!=s.publishedFlags){const uint32 flags=motionModelOptions(s.flags);primary.options=flags;if(secondary.id!=0xffff)secondary.options=flags;s.publishedFlags=s.flags;}
 if(s.frame!=s.publishedFrame){
  primary.frame=primary.previous=s.frame;if(secondary.id!=0xffff)secondary.frame=secondary.previous=s.frame;
  s.publishedFrame=s.frame;s.sampleChanged=true;
 }
 return true;
}
bool queryMotionCompletion(MotionControllerState &state,MotionControllerModel *model,uint &result){
 if(!valid(state,model))return false;auto next=state;MotionControllerModel staged;if(model)staged=*model;
 if(!synchronizeMotionController(next,model ? &staged:nullptr))return false;
 uint value=1;
 if(model){value=(staged.slots[0].status&5) ? (next.flags&1 ? 2:1):0;next.previousWeight=next.weight;}
 next.result=value;
 if(value){next.integerFrame=next.previousInteger=integerFrame(next.frame);if(next.flags&1)next.displacement=next.pending=Math::Vector3d();}
 state=next;if(model)*model=staged;result=value;return true;
}
bool queryHeadMotionCompletion(const MotionControllerModel *model,bool &finished){
 finished=model && (model->slots[2].status&5);return true;
}
bool publishMotionControllerFrame(MotionControllerState &state,const MotionControllerModel *model){
 if(!valid(state,model) || !finite(state.duration) || (model && !finite(model->units)))return false;
 if(!model)return true;
 state.frame=state.publishedFrame=model->slots[0].frame;
 if(state.duration>0){state.duration-=model->units;if(state.duration<=0)state.duration=0;}
 return true;
}
static bool assignMain(MotionControllerState &s,MotionControllerModel &model,uint32 motion,uint32 start,
 uint32 flags,float duration,const Math::Vector3d &reset,MotionControllerHost &host){
 s.flags=s.publishedFlags=flags;s.frame=s.publishedFrame=float(start);
 s.integerFrame=s.previousInteger=s.sampleInteger=integerFrame(s.frame);s.sampleState=1;
 s.displacement=s.pending=Math::Vector3d();
 for(uint i=0;i<3;++i)s.markers[i]=s.previousMarkers[i]=0;
 s.event50=s.event60=s.result=0;s.duration=duration;s.resetVector=reset;
 s.speed=s.publishedSpeed=flags&0x40 ? -1.f:1.f;
 MotionControllerBinding request;request.main=true;request.motion=motion;request.duration=duration;request.start=s.frame;request.speed=s.speed;request.options=motionModelOptions(flags);
 if(!host.bind(model,request))return false;
 s.motion=model.slots[0].id;s.end=model.slots[0].end;
 if(s.signalsBound){
  if(!host.assignSignals(s,motion,start))return false;s.signalsAssigned=true;
  for(uint channel=0;channel<3;++channel){
   bool present=false;if(!host.refreshSignal(s,channel) || !host.signalWindow(s,0x80,channel,present))return false;
   if(present)s.event50=1;s.markers[channel]&=0x3fff;
  }
 }
 if(model.slots[1].id!=0xffff){
  if(s.secondaryMode==1){s.secondaryFrom=model.slots[1].weight;s.secondaryBlend=1;s.secondaryTransition=1;}
  else{
   request.main=false;request.channel=1;if(!host.bind(model,request))return false;
   model.slots[1].weight=1;s.secondary=model.slots[1].id;s.secondaryTransition=2;
  }
 }
 return true;
}
static bool arguments(const MotionControllerState &s,const MotionControllerModel *m,float duration,const Math::Vector3d &reset){
 return valid(s,m) && finite(duration) && finite(reset.x()) && finite(reset.y()) && finite(reset.z());
}
bool assignControllerMotion(MotionControllerState &state,MotionControllerModel *model,uint32 motion,uint32 start,
 uint32 flags,float duration,const Math::Vector3d &reset,MotionControllerHost *host){
 if(!arguments(state,model,duration,reset))return false;if(!model)return true;if(!host)return false;
 auto next=state;auto staged=*model;if(!assignMain(next,staged,motion,start,flags,duration,reset,*host))return false;
 state=next;*model=staged;return true;
}
bool assignControllerBlend(MotionControllerState &state,MotionControllerModel *model,uint32 first,uint32 second,
 uint32 start,uint32 flags,float duration,byte weight,const Math::Vector3d &reset,MotionControllerHost *host){
 if(!arguments(state,model,duration,reset))return false;if(!model)return true;if(!host)return false;
 auto next=state;auto staged=*model;
 if(staged.slots[0].id!=first && !assignMain(next,staged,first,start,flags,duration,reset,*host))return false;
 if(staged.slots[1].id!=second){
  MotionControllerBinding request;request.channel=1;request.motion=second;request.duration=duration;request.start=float(start);
  request.speed=staged.slots[0].speed;request.options=staged.slots[0].options;
  if(!host->bind(staged,request))return false;next.secondary=staged.slots[1].id;
 }
 next.weight=weight;next.secondaryTransition=0;next.resetVector=reset;state=next;*model=staged;return true;
}
bool assignControllerHead(MotionControllerState &state,MotionControllerModel *model,uint32 motion,uint32 flags,
 uint32 start,MotionControllerHost *host){
 if(!valid(state,model))return false;if(!model)return true;if(!host)return false;
 auto next=state;auto staged=*model;
 if(staged.slots[2].id!=motion){
  MotionControllerBinding request;request.channel=2;request.motion=motion;request.duration=4;request.start=float(start);request.speed=next.speed;request.options=motionModelOptions(flags);
  if(!host->bind(staged,request))return false;
 }
 next.secondary=staged.slots[2].id;staged.slots[2].weight=1;state=next;*model=staged;return true;
}
bool maintainMotionController(MotionControllerState &state,MotionControllerModel *model,MotionControllerHost *host){
 if(!valid(state,model) || !finite(state.secondaryFrom) || !finite(state.secondaryBlend) || (model && !finite(model->units)))return false;
 auto next=state;MotionControllerModel staged;if(model)staged=*model;
 if(!synchronizeMotionController(next,model ? &staged:nullptr))return false;
 next.integerFrame=integerFrame(next.frame);next.sampleState=0;
 if(model){
  bool disable=false;float weight=0;
  if(next.secondaryTransition==2)disable=!(staged.slots[1].status&0x100);
  else if(next.secondaryTransition==1){
   next.secondaryBlend-=product(staged.units,.10000000149011612f);weight=product(next.secondaryBlend,next.secondaryFrom);disable=weight<=.10000000149011612f;
  }
  if(disable){
   if(!host)return false;MotionControllerBinding request;request.channel=1;request.motion=0xffff;
   if(!host->bind(staged,request))return false;
   next.secondary=0xffff;next.secondaryTransition=0;
  }
  // Mode2 returns immediately after disabling; its binding owns any weight
  // side effects. Mode1 always publishes the computed weight (zero on stop).
  if(state.secondaryTransition==1)staged.slots[1].weight=disable ? 0:weight;
 }
 state=next;if(model)*model=staged;return true;
}
} }
