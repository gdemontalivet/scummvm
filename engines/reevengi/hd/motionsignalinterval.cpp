/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/motionsignalinterval.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool frameRange(int32 v){return v>=-1000000 && v<=1000000;}
static bool modelFrame(float v){return fabsf(v)<=1000000.f;}
static void clearHistory(MotionSignalIntervalChannel &c){for(uint i=0;i<4;++i)c.historyFrames[i]=c.historyMotions[i]=-1000;}
bool resetMotionSignalInterval(MotionSignalIntervals &s,uint channel){
 if(!s.bound || channel>=8)return false;auto &c=s.channels[channel];clearHistory(c);c.last=c.next=-1;c.flags=0;return true;
}
bool executeMotionSignalInterval(MotionSignalIntervals &s,uint channel,int32 begin,int32 end,bool deduplicate,MotionSignalIntervalHost &host){
 if(!s.bound || channel>=8)return false;
 if(!s.modelPresent || !s.enabled)return true;
 auto &c=s.channels[channel];if(c.motion==0xffff || begin==end)return true;
 const uint bank=(c.motion>>8)&255,resource=bank<16 ? bank:0;
 if(!s.resourcePresent[resource])return true;
 if(!(fabsf(c.weight)<1e12f))return false;if(c.weight<1)return true;
 if(!frameRange(begin) || !frameRange(end) || !modelFrame(c.end))return false;
 s.activeChannel=channel;
 const int32 limit=end<begin ? int32(float(c.end+1.f)):end;
 if(deduplicate){
  for(int32 frame=begin;frame<limit;++frame)for(uint i=0;i<4;++i)
   if(c.historyFrames[i]==frame && uint32(c.historyMotions[i])==c.motion)return true;
  clearHistory(c);
  for(int32 frame=begin;frame<limit;++frame)for(uint i=0;i<4;++i)if(c.historyFrames[i]==-1000){c.historyFrames[i]=frame;c.historyMotions[i]=int32(c.motion);break;}
 }
 for(int32 frame=begin;frame<limit;++frame)if(!host.executeFrame(resource,c.motion&255,frame))return false;
 if(end<begin){bool present=false;int32 frame=0;if(!host.loopStart(c.motion,present,frame))return false;if(!present || frame<1)frame=0;if(!frameRange(frame))return false;for(;frame<end;++frame)if(!host.executeFrame(resource,c.motion&255,frame))return false;}
 return true;
}
bool sampleMotionSignalFrame(MotionSignalIntervals &s,uint channel,int32 frame,MotionSignalIntervalHost &host){
 if(!s.bound || channel>=8)return false;
 if(s.channels[channel].motion==0xffff)return true;
 if(!frameRange(frame))return false;
 if(!resetMotionSignalInterval(s,channel))return false;
 return executeMotionSignalInterval(s,channel,frame,frame+1,true,host);
}
bool advanceMotionSignalIntervals(MotionSignalIntervals &s,MotionSignalIntervalHost &host){
 if(!s.bound || s.channelCount>8)return false;
 if(!s.modelPresent || !s.enabled)return true;
 for(uint channel=0;channel<s.channelCount;++channel){
  auto &c=s.channels[channel];if(c.motion==0xffff)continue;
  if(!modelFrame(c.frame) || !frameRange(c.last) || !frameRange(c.next))return false;
  const int32 current=int32(c.frame);int32 begin=current;
  if(c.flags&1){if(current<c.next)continue;begin=c.next;c.flags&=~1U;}
  const int32 end=begin+1;
  if(c.flags&2){const int32 delta=begin-c.last;if(delta>1){begin=c.last+1;c.flags|=4;}else if(delta==1)c.flags&=~4U;else if(delta<0){begin=c.last+1;c.flags|=1;}}
  c.last=current;c.next=end;c.flags|=2;
  if(!executeMotionSignalInterval(s,channel,begin,end,true,host))return false;
 }
 return true;
}
} }
