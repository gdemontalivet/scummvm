/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/specimenbeerelease.h"
#include <cmath>
namespace Reevengi { namespace HD {
Math::Vector3d specimenBeeReleasePosition(bool paired){return paired ? Math::Vector3d(197.3920135498047f,0,-302.1910095214844f):Math::Vector3d(194.9949951171875f,234.3000030517578f,-368.7439880371094f);}
Math::Vector3d specimenBeeReleaseScale(bool paired){return Math::Vector3d(paired ? 1.f:.44999998807907104f,paired ? 1.f:.44999998807907104f,paired ? 1.f:.44999998807907104f);}
float specimenBeeReleaseYaw(bool paired){return paired ? -2.7950000762939453f:0;}
bool advanceSpecimenBeeRelease(SpecimenBeeReleaseState &state,const SpecimenBeeReleaseInput &i,Common::Array<SpecimenBeeReleaseRequest> &requests){
 if(state.phase>6 || !std::isfinite(state.painDelay) || state.painDelay<0 || !std::isfinite(i.frameStep) || i.frameStep<0 || i.sex>1)return false;
 auto next=state;Common::Array<SpecimenBeeReleaseRequest> out;
 const auto emit=[&](SpecimenBeeReleaseOperation operation,uint a=0,uint b=0,uint c=0,uint d=0){SpecimenBeeReleaseRequest r;r.operation=operation;r.a=a;r.b=b;r.c=c;r.d=d;out.push_back(r);};
 if(!next.complete)switch(next.phase){
 case 0:
  next.painDelay=118;
  emit(kSpecimenReleaseFlag,1,79);emit(kSpecimenReleaseControlSet,17);emit(kSpecimenReleaseGameSet,8);emit(kSpecimenReleaseControlSet,18);
  emit(kSpecimenReleaseSpawn,0,0);if(i.spawnSucceeded)emit(kSpecimenReleaseBind,0);
  if(i.playerPresent)emit(kSpecimenReleaseResetPlayer);
  if(i.beePresent){emit(kSpecimenReleaseDisableBee);emit(kSpecimenReleasePlaceBee,0);emit(kSpecimenReleaseBeeScale,0);}
  emit(kSpecimenReleaseGameSet,3);emit(kSpecimenReleaseCamera,2,0,0);emit(kSpecimenReleaseFrameSync,0xffffffff);
  next.phase=1;break;
 case 1:
  emit(kSpecimenReleaseScreen,0);if(i.playerPresent)emit(kSpecimenReleaseResetPlayerHealth);
  if(i.specimenPresent){emit(kSpecimenReleaseRemoveSpecimen,4);emit(kSpecimenReleaseBind,4,0xffffffff,0xffff0000);}
  if(i.beePresent)emit(kSpecimenReleaseBeeMotion,31,0,16,0);
  next.phase=2;
  // Source falls through to the current-motion completion query.
  // fall through
 case 2:
  if(i.beePresent && !i.beeMotionFinished)break;
  next.phase=3;
  // fall through
 case 3:
  emit(kSpecimenReleaseGameSet,3);emit(kSpecimenReleaseCamera,4,0,0);emit(kSpecimenReleaseFrameSync,0xffffffff);next.phase=4;break;
 case 4:{
  emit(kSpecimenReleaseScreen,1);if(i.playerPresent)emit(kSpecimenReleaseResetPlayerHealth);
  const bool male=!i.playerPresent || i.sex==0;
  if(i.playerPresent){emit(kSpecimenReleasePlacePlayer,1);emit(kSpecimenReleasePlayerQueryClear,0xfffffff3);emit(kSpecimenReleasePlayerMotion,male ? 56:25,0,16,0);}
  if(i.beePresent){
   emit(kSpecimenReleasePlaceBee,1);emit(kSpecimenReleaseBeeScale,1);
   if(male){emit(kSpecimenReleaseBeeMotion,30,0,24,0);emit(kSpecimenReleaseRoomSound,1,24);}
   else {emit(kSpecimenReleaseEnableBee);emit(kSpecimenReleaseRoomSound,1,25);emit(kSpecimenReleaseBeeAction,1,7,0,0);}
  }
  next.phase=5;
  // Same-frame source phase5 tail is shared below.
  if(i.playerPresent && !i.playerMotionFinished){
   if(!i.sex && next.painDelay>0){next.painDelay-=i.frameStep;if(next.painDelay<=0){emit(kSpecimenReleaseRoomSound,2,8);next.painDelay=0;}}
   break;
  }
  next.phase=6;
  // All completion requests are shared after switch.
  break;
 }
 case 5:
  if(i.playerPresent && !i.playerMotionFinished){
   if(!i.sex && next.painDelay>0){next.painDelay-=i.frameStep;if(next.painDelay<=0){emit(kSpecimenReleaseRoomSound,2,8);next.painDelay=0;}}
  }else next.phase=6;
  break;
 case 6:break;
 }
 if(!next.complete && next.phase==6){
  if(i.playerPresent){emit(kSpecimenReleasePlayerDamage,10);emit(kSpecimenReleasePlayerQuerySet,12);}
  if(i.beePresent){if(!i.playerPresent || !i.sex)emit(kSpecimenReleaseEnableBee);emit(kSpecimenReleaseBeeAction,1,0,0,0);}
  emit(kSpecimenReleaseEnableArea,13);emit(kSpecimenReleaseControlClear,18);emit(kSpecimenReleaseControlClear,17);emit(kSpecimenReleaseGameClear,8);emit(kSpecimenReleaseGameClear,3);emit(kSpecimenReleaseFinish,1);next.complete=true;
 }
 state=next;requests=out;return true;
}
} }
