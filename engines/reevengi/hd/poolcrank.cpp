/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/poolcrank.h"
#include <cmath>
namespace Reevengi { namespace HD {
void requestPoolSquareCrank(PoolCrankPlayer &s,byte water){
 s.anchor1C20=Math::Vector3d(1085.6929931640625f,500,-1143.5159912109375f);
 s.flags1550=uint32(water)*0x40+0x10;s.repeats1D60=3;s.yaw1C48=float(M_PI/2);
 s.script.primary1430=1;s.script.action1434=0x11;s.script.phase1438=0;s.script.parameter143C=0;
}
bool advancePoolCrankAction(PoolCrankPlayer &s,PoolCrankHost &h,Common::String &e){
 if(s.script.primary1430!=1 || s.script.action1434!=0x11){e="Pool crank action is not the current player owner";return false;}
 if(s.script.phase1438==0){if(!h.align6818C0(s.anchor1C20,s.yaw1C48,e))return false;s.script.phase1438=1;}
 else if(s.script.phase1438!=1){
  if(s.script.phase1438!=2){e.clear();return true;}
  uint finished=0;if(!h.completion487290(finished,e))return false;if(!finished){e.clear();return true;}
  // Original signed register decrement, including its 32-bit wrap domain.
  s.repeats1D60=int32(uint32(s.repeats1D60)-1);
  if(s.repeats1D60>0){s.script.phase1438=1;e.clear();return true;}
  s.repeats1D60=0;s.script.phase1438=3;e.clear();return true;
 }
 if(!h.writePosition40(s.anchor1C20,e)||!h.writeYaw78DF50(s.yaw1C48,e)||!h.clearQuery4(e))return false;
 uint32 start=0;
 if(s.flags1550&0x40){float end;if(!h.cachedEnd4F4(end,e))return false;
  volatile float reverse=end-1.f;
  //C00520 truncates signed64 and the assignment uses its low32. Avoid
  //undefined host conversion for malformed external controller data.
  if(!std::isfinite(reverse)||fabsf(reverse)>=float(0x7fffffff)){e="Pool crank cached reverse frame is outside the admitted source range";return false;}
  start=uint32(int64(reverse));
 }
 if(!h.assign680FB0(0x3b,start,s.flags1550,0,e))return false;
 // Other shared-action rooms (notably r307's -20 offset/solver write) require
 // their own room owner. The pool's original branch writes only the X word; authored Y/Z remain unchanged.
 s.offset1A20.x()=0;
 if(s.script.parameter143C==0){if(!h.equipment6A4C50(2,e))return false;}
 else if(s.script.parameter143C==1){if(!h.equipment6A4C50(3,e))return false;s.script.phase1438=2;e.clear();return true;}
 s.script.phase1438=2;e.clear();return true;
}
bool PoolCrankMotionBridge::cachedEnd4F4(float &v,Common::String &e){
 if(!_motion.bound){e="Pool crank has no current motion wrapper";return false;}v=_motion.model.slots[0].end;e.clear();return true;
}
bool PoolCrankMotionBridge::assign680FB0(uint32 m,uint32 start,uint32 flags,uint32 blend,Common::String &e){return assignCabinPlayerMotion(_assets,_motion,m,start,flags,float(blend),e);}
bool PoolCrankMotionBridge::completion487290(uint &v,Common::String &e){return queryCabinPlayerMotionCompletion(_motion,v,e);}
} }
