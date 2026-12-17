/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/motionchannelclock.h"
#include <cmath>
namespace Reevengi { namespace HD {
static float mul(float a,float b){volatile float value=a*b;return value;}
static bool number(float v){return fabsf(v)<=1000000;}
static bool valid(const MotionChannelSlot &s){
 // Assignment retains the raw unsigned start here, even when the actual
 // frame is clamped to the clip. FFFFFFFF is a genuine wrapper start value.
 if(!(fabsf(s.interFrame)<1e12f))return false;
 for(float v:{s.overshoot,s.previousStep,s.transitionDuration,s.transitionRemaining,s.weight,s.frame,s.previous,s.end,s.loop,s.speed,s.blend})if(!number(v))return false;
 return true;
}
static bool scan(const Common::Array<MotionChannelMarkerRun> &runs,int low,int high,uint32 &flags){
 int64 cursor=0;flags=0;
 for(const auto &run:runs){cursor+=run.duration;if(cursor<(-2147483647LL-1) || cursor>2147483647LL)return false;
  if(cursor>low)flags|=run.value;if(cursor>high)break;
 }return true;
}
bool advanceMotionChannel(MotionChannelSlot &slot,float units,uint channel,MotionChannelClockHost &host){
 if(!valid(slot) || !(units>=0 && units<=1000000) || channel>=16)return false;
 auto s=slot;const float step=mul(units,s.speed),epsilon=.0005000000237487257f;if(!number(step))return false;
 if((s.status&0x100) && (s.transitionRemaining!=0 || s.blend!=0)){
  s.transitionRemaining-=units;
  if(s.transitionRemaining<=0){s.transitionRemaining=0;s.status&=~0x100;s.blend=0;if(!host.releaseBoneOwners(s,channel))return false;}
  else if(s.transitionDuration!=0){float value=0;if(!host.transitionCurve(s,channel,s.transitionRemaining/s.transitionDuration,value) || !number(value))return false;s.blend=value;}
  else s.blend=0;
 }
 if(s.id==0xffff){s.status|=5;slot=s;return true;}
 if((s.status&4) && !(s.previousStatus&1))s.overshoot=(s.previous+s.previousStep)+step-s.end;
 else if(s.status&1){s.overshoot=(s.frame+step)-s.end;if(s.overshoot<0)s.overshoot=(s.frame+s.previousStep)-s.end;}
 else s.overshoot=0;
 if(s.overshoot<0)s.overshoot=0;
 s.previous=s.frame;if(!(s.options&0x10))s.frame+=step;
 const float current=s.frame;const int end=int(s.end),truncated=int(current);
 s.previousStatus=s.status;s.status&=0xff02;
 int currentIndex=0,lookAhead=0;bool wrapped=false;uint wraps=0;
 if(step>=0){
  currentIndex=int(current+epsilon);lookAhead=int((current+step)+epsilon);
  if(truncated!=currentIndex)s.frame=float(currentIndex);
  if(lookAhead>=end)s.status|=1;
  if(s.options&4){if(currentIndex>=end){s.frame=s.end;s.status=(s.status&0xff06)|4;}}
  else if(end>0 && currentIndex>=end){
   s.status=(s.status&0xff06)|4;wrapped=true;const float period=s.end-s.loop;
   if(period<=0)s.frame=s.end;
   else do {s.frame-=period;currentIndex=int(s.frame+epsilon);if(++wraps>100000)return false;}while(currentIndex>=end);
  }
 }else{
  currentIndex=int(current-epsilon);float boundary=current;
  if(truncated!=currentIndex){s.frame=float(truncated);boundary=s.frame;}
  if(boundary+step<0)s.status|=1;
  if(s.options&4){if(boundary<0){s.frame=0;s.status|=4;}}
  else if(end>0 && boundary<0){
   s.status|=4;const float period=s.end-s.loop;if(!(period>0))return false;
   do{s.frame=period+s.frame;if(++wraps>100000)return false;}while(s.frame<0);
   currentIndex=int(s.frame+epsilon);
  }else if(end>0)currentIndex=int(s.frame+epsilon);
 }
 if(wraps && !host.wrapRoot(s,channel,step<0,wraps))return false;
 if(s.end==1)s.status|=1;
 if(!(s.options&0x10)){
  if(!s.markerStreamsBound)return false;
  int low=0,high=0,secondLow=0,secondHigh=0;bool first=true,second=false;
  const int previous=int(s.previous);
  if(step<0){low=currentIndex;high=previous;}
  else if(wrapped){low=previous+(end>previous ? 1:0);high=end;first=end>previous;secondLow=int(s.loop);secondHigh=currentIndex;second=true;}
  else{low=previous+(currentIndex>previous ? 1:0);high=MIN(currentIndex,end);low=MIN(low,end);
   if((s.status&1) && !(s.options&0x200000)){secondLow=high;secondHigh=end;second=true;}}
  if(low>=end)low=end-1;if(high>=end)high=end-1;if(secondLow>=end)secondLow=end-1;if(secondHigh>=end)secondHigh=end-1;
  for(uint lane=0;lane<4;++lane){s.previousMarkers[lane]=s.markers[lane];s.markers[lane]=0;uint32 flags=0;
   if(first){if(!scan(s.markerRuns[lane],low,high,flags))return false;s.markers[lane]=flags;}
   if(second){if(!scan(s.markerRuns[lane],secondLow,secondHigh,flags))return false;s.markers[lane]|=flags;}
  }
  if(!host.sampleCache(s,channel,s.frame))return false;
 }
 s.previousStep=step;if(!valid(s))return false;slot=s;return true;
}
} }
