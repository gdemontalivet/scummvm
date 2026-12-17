/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOTIONCONTROLLER_H
#define REEVENGI_HD_MOTIONCONTROLLER_H
#include "engines/reevengi/hd/motionchannelclock.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
// Fields used by the actor1000 motion wrapper. Model clocks are separate:
// calling completion synchronizes fields but NEVER advances a channel clock.
struct MotionControllerState {
 uint32 motion=0xffff,secondary=0xffff;
 byte weight=0,previousWeight=0;
 float speed=1,end=0,frame=0,publishedFrame=0,publishedSpeed=1,duration=0;
 uint32 integerFrame=0,previousInteger=0,sampleInteger=0,result=0,flags=0,publishedFlags=0; // +1C,+24,+34 respectively.
 byte sampleState=0;
 Math::Vector3d displacement,pending,resetVector;
 uint32 event50=0,event60=0;
 uint16 markers[3]={},previousMarkers[3]={};
 uint32 secondaryMode=0,secondaryTransition=0;
 float secondaryFrom=0,secondaryBlend=0;
 bool sampleChanged=false,signalsAssigned=false,signalsBound=false;
};
// The three model channels used by Yawn. Absent model is a null pointer;
// absent channel is idFFFF, not a fabricated completed clip.
struct MotionControllerModel { MotionChannelSlot slots[3];float units=0; };
struct MotionControllerBinding {
 uint channel=0;uint32 motion=0xffff,options=0;
 float duration=0,start=0,speed=1;
 bool main=false;
};
class MotionControllerHost {
public:
 virtual ~MotionControllerHost() {}
 // Execute the actual model binding against the staged channel owners.
 // Main is source virtual68; other channels are virtual6c. Callbacks may
 // mutate that model snapshot; they must not retain references to it.
 virtual bool bind(MotionControllerModel &model,const MotionControllerBinding &request)=0;
 // Source492ee0/4879a0/487880. Signal resource state is a mandatory owner,
 // not a generic OR of crossed MSL markers. Called only when signalsBound.
 virtual bool assignSignals(MotionControllerState &state,uint32 motion,uint32 start)=0;
 virtual bool refreshSignal(MotionControllerState &state,uint channel)=0;
 virtual bool signalWindow(MotionControllerState &state,byte mask,uint channel,bool &present)=0;
};
uint32 motionModelOptions(uint32 flags); //487be0, also inline in487370.
bool synchronizeMotionController(MotionControllerState &state,MotionControllerModel *model); //487da0.
bool queryMotionCompletion(MotionControllerState &state,MotionControllerModel *model,uint &result); //487290.
bool queryHeadMotionCompletion(const MotionControllerModel *model,bool &finished); //487340.
bool publishMotionControllerFrame(MotionControllerState &state,const MotionControllerModel *model); //487d50.
//487370/487190/4875f0. Successful assignment means original return0, not
// motion completion. Reset vector is the supplied source global D58DF0.
// Owned state/model publish together; refused callbacks do not undo any
// external work already issued by the host.
bool assignControllerMotion(MotionControllerState &state,MotionControllerModel *model,
 uint32 motion,uint32 start,uint32 flags,float duration,const Math::Vector3d &reset,MotionControllerHost *host);
bool assignControllerBlend(MotionControllerState &state,MotionControllerModel *model,
 uint32 first,uint32 second,uint32 start,uint32 flags,float duration,byte weight,
 const Math::Vector3d &reset,MotionControllerHost *host);
bool assignControllerHead(MotionControllerState &state,MotionControllerModel *model,
 uint32 motion,uint32 flags,uint32 start,MotionControllerHost *host);
bool maintainMotionController(MotionControllerState &state,MotionControllerModel *model,MotionControllerHost *host); //487c40.
} }
#endif
