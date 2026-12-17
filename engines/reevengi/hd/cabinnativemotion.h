/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINNATIVEMOTION_H
#define REEVENGI_HD_CABINNATIVEMOTION_H
#include "cabinmotion.h"
#include "engines/reevengi/hd/motionassignment.h"
#include "engines/reevengi/hd/motionsignalinterval.h"
namespace Reevengi { namespace HD {
// Concrete four-primitive adapter for the frozen child controller,which
// calls MotionControllerHost directly with its staged controller/model.
// Uses the SAME actual LMT/MSL/assignment/interval owners as CabinMotionRuntime.
// One instance must span bind→assignSignals; the actual newly bound model is
// retained only as a value snapshot,not a pointer to caller-owned state.
class CabinNativeMotionHost final:public MotionControllerHost,public MotionAssignmentHost,public MotionSignalIntervalHost {
 const CabinAssets &_assets;CabinMotionRuntime &_runtime;Common::String &_error;
 MotionControllerModel _signalModel;bool _signalModelBound=false;
 const CabinMotionBank *bank()const;
 bool sync(const MotionControllerModel &);
public:
 CabinNativeMotionHost(const CabinAssets&a,CabinMotionRuntime&r,Common::String&e):_assets(a),_runtime(r),_error(e){}
 bool bind(MotionControllerModel &,const MotionControllerBinding &)override;
 bool assignSignals(MotionControllerState &,uint32 motion,uint32 start)override;
 bool refreshSignal(MotionControllerState &,uint index)override;
 bool signalWindow(MotionControllerState &,byte mask,uint index,bool &)override;
 bool sampleAssignedCache(MotionChannelSlot &,MotionAssignmentState &,uint,float)override;
 bool executeFrame(uint bank,uint clip,int32 frame)override;
 bool loopStart(uint32 motion,bool &present,int32 &frame)override;
};
} }
#endif
