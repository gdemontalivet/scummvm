/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/motionframeevent.h"
#include "engines/reevengi/hd/motioncontroller.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool crossedMotionFrame(const MotionFrameEventState &s,uint32 frame,bool &crossed){
 if(!(s.currentFrame18>=0 && s.currentFrame18<4294967296.f))return false;
 const uint32 now=uint32(s.currentFrame18);
 if(s.initial20 && !now && !frame){crossed=true;return true;}
 bool special=false;
 if(s.flags4C&1){if(!s.modelSlotPresent)return false;special=(s.modelSlotFlags4A6&4)!=0;}
 if(s.previousInteger1C==now){crossed=false;return true;}
 const bool reverse=(s.flags4C&0x40)!=0;
 if(!special){crossed=reverse ? now<=frame && frame<s.previousInteger1C : s.previousInteger1C<frame && frame<=now;return true;}
 if(!std::isfinite(s.frameCount14))return false;
 volatile float last=s.frameCount14-1.f;const float requested=float(frame);
 crossed=reverse ? ((frame<s.previousInteger1C && frame>=now) || (requested<=last && frame>=now)) :
  ((frame>s.previousInteger1C && requested<=last) || frame<=now);
 return true;
}
bool crossedControllerMotionFrame(const MotionControllerState &state,const MotionControllerModel *model,uint32 frame,bool &crossed){
 MotionFrameEventState view;view.frameCount14=state.end;view.currentFrame18=state.frame;
 view.previousInteger1C=state.integerFrame;view.flags4C=state.flags;view.initial20=state.sampleState;
 view.modelSlotPresent=model!=nullptr;if(model)view.modelSlotFlags4A6=model->slots[0].status;
 return crossedMotionFrame(view,frame,crossed);
}
} }
