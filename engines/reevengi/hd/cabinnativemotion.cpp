/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinnativemotion.h"
namespace Reevengi { namespace HD {
const CabinMotionBank *CabinNativeMotionHost::bank()const{return !_assets.loaded||!_runtime.bound||_runtime.child< -1||_runtime.child>=5?nullptr:_runtime.child<0?&_assets.lisaMotions:&_assets.children[_runtime.child].motions;}
bool CabinNativeMotionHost::sync(const MotionControllerModel&m){
 if(!bank()||_runtime.modelChannelCount!=2||_runtime.refresh.channelCount!=2){_error="Cabin concrete controller has no actual two-channel resource owner";return false;}auto&i=_runtime.intervals;i.bound=i.modelPresent=i.enabled=true;i.channelCount=2;for(uint b=0;b<16;++b)i.resourcePresent[b]=b==0;for(uint c=0;c<2;++c){i.channels[c].frame=m.slots[c].frame;i.channels[c].weight=m.slots[c].weight;i.channels[c].end=m.slots[c].end;}return true;
}
bool CabinNativeMotionHost::bind(MotionControllerModel&m,const MotionControllerBinding&r){
 const auto*b=bank();if(!b||r.channel>=2){_error="Cabin controller model/resource/channel is unbound";return false;}const uint resourceBank=(r.motion>>8)&15,clip=r.motion&255;const MotionChannelResource*resource=resourceBank==0&&clip<b->channels.size()?&b->channels[clip]:nullptr;bool resolved=false;if(!assignMotionChannel(m.slots[r.channel],_runtime.assignment[r.channel],r,resource,true,*this,resolved))return false;_signalModel=m;_signalModelBound=true;return true;
}
bool CabinNativeMotionHost::sampleAssignedCache(MotionChannelSlot&,MotionAssignmentState&a,uint,float){if(a.auxiliaryCount||a.auxiliaryOffset||a.auxiliaryCache.size()!=4){_error="Cabin controller reached an unbound nonordinary auxiliary stream";return false;}return true;}
bool CabinNativeMotionHost::assignSignals(MotionControllerState&c,uint32 motion,uint32 start){
 if(((motion>>8)&15)||!_signalModelBound){_error="Cabin signal assignment lacks its actual newly bound model/MSL bank";return false;}if(!sync(_signalModel)||!resetMotionSignals(_runtime.signals,c.frame)||!resetMotionSignalInterval(_runtime.intervals,0))return false;_runtime.intervals.channels[0].motion=motion;return executeMotionSignalInterval(_runtime.intervals,0,int32(start),int32(uint32(start)+1),true,*this);
}
bool CabinNativeMotionHost::refreshSignal(MotionControllerState&c,uint index){uint32 flags;if(!refreshMotionSignal(_runtime.signals,c.frame,index,flags))return false;if(index<3)c.markers[index]=_runtime.signals.markers[index];return true;}
bool CabinNativeMotionHost::signalWindow(MotionControllerState&c,byte mask,uint index,bool&out){return queryMotionSignalWindow(_runtime.signals,c.frame,mask,index,out);}
bool CabinNativeMotionHost::executeFrame(uint resourceBank,uint clip,int32 frame){if(resourceBank){_error="Cabin controller requested an unbound actual MSL bank";return false;}if(clip>=_assets.lisaSignals.size())return true;for(const auto&command:_assets.lisaSignals[clip])if(int32(command.frame)==frame)enqueueMotionSignal(_runtime.signals,command.flags,command.sound);return true;}
bool CabinNativeMotionHost::loopStart(uint32 motion,bool&present,int32&frame){const auto*b=bank();if(!b||((motion>>8)&15)){_error="Cabin controller interval has no actual LMT bank";return false;}const uint clip=motion&255;present=clip<b->clips.size()&&b->clips[clip].frames;frame=present?b->clips[clip].loopFrame:0;return true;}
} }
