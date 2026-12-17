/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/motionsignalframe.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool advanceMotionSignalFrame(MotionSignalState &s,MotionSignalFrameState &f,MotionSignalFrameHost &host){
 if(!f.signalsBound)return true;
 if(!f.modelBound || !(fabsf(f.controllerFrame)<1e12f) || !(fabsf(f.modelFrame)<2147483648.f) || !(fabsf(f.modelSpeed)<1e12f))return false;
 if(!f.signalsAssigned){
  for(uint i=0;i<3;++i){f.previousMarkers[i]=s.markers[i];s.markers[i]=0;}
  f.event50=0;s.queued=0;
 }
 if(f.sampleChanged || f.modelSpeed<0){if(!host.executeFrame(s,0,int32(f.modelFrame)))return false;}
 else if(!f.signalsAssigned && !host.advanceIntervals(s))return false;
 f.sampleChanged=f.signalsAssigned=false;
 for(uint i=0;i<3;++i){
  uint32 value;bool present;
  if(!refreshMotionSignal(s,f.controllerFrame,i,value) || !queryMotionSignalWindow(s,f.controllerFrame,0x80,i,present))return false;
  if(present)f.event50=1;s.markers[i]&=0x3fff;
 }
 return true;
}
} }
