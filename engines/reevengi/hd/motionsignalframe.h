/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOTIONSIGNALFRAME_H
#define REEVENGI_HD_MOTIONSIGNALFRAME_H
#include "engines/reevengi/hd/motionsignals.h"
namespace Reevengi { namespace HD {
struct MotionSignalFrameState {
 bool signalsBound=false,modelBound=false,sampleChanged=false,signalsAssigned=false;
 float controllerFrame=0,modelFrame=0,modelSpeed=1;
 uint16 previousMarkers[3]={};
 uint32 event50=0;
};
class MotionSignalFrameHost {
public:
 virtual ~MotionSignalFrameHost() {}
 //492F30: execute actual channel0 command frame [frame,frame+1), with
 // original interval/history owner. Neither callback may invent an MSL.
 virtual bool executeFrame(MotionSignalState &signals,uint channel,int32 frame)=0;
 //492A20: advance actual registered signal channels using their model
 // frames and original interval/history owner.
 virtual bool advanceIntervals(MotionSignalState &signals)=0;
};
//487ED0. External dispatch effects already issued are not rolled back on
// host refusal. Source markers remain raw FIFO words until final masking.
bool advanceMotionSignalFrame(MotionSignalState &signals,MotionSignalFrameState &frame,MotionSignalFrameHost &host);
} }
#endif
