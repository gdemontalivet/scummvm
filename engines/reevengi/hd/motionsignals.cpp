/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/motionsignals.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool frameWord(float frame,uint32 &word){
 if(!(fabsf(frame)<1e12f))return false;
 word=uint32(int64(frame));return true;
}
bool resetMotionSignals(MotionSignalState &s,float frame){
 uint32 word;if(!frameWord(frame,word))return false;
 s=MotionSignalState();s.refreshStamp=s.windowStamp=word;return true;
}
void enqueueMotionSignal(MotionSignalState &s,byte flags,byte sound){
 if(s.queued>=3){s.markers[0]=s.markers[1];s.markers[1]=s.markers[2];s.queued=2;}
 s.markers[s.queued++]=uint16(flags)|(uint16(sound)<<8);
}
bool refreshMotionSignal(MotionSignalState &s,float frame,uint index,uint32 &value){
 uint32 word;if(!frameWord(frame,word))return false;const uint i=index<3 ? index:0;
 if(s.refreshStamp!=word)s.refreshed[i]=0;
 const byte flags=byte(s.markers[i]);
 if(flags){s.refreshStamp=word;s.refreshed[i]=flags;}
 else if(s.refreshStamp!=word){s.refreshStamp=0;s.refreshed[i]=0;}
 value=s.refreshed[i];return true;
}
bool queryMotionSignalWindow(MotionSignalState &s,float frame,uint32 mask,uint index,bool &present){
 uint32 word;if(!frameWord(frame,word))return false;const uint i=index<3 ? index:0;
 if(s.windowStamp!=word)s.window[i]=0;
 const byte high=byte(s.markers[i]>>8);
 if(high&byte(mask)){s.windowStamp=word;s.window[i]|=uint32(high)&mask;present=true;}
 else if(s.windowStamp!=word){s.windowStamp=0;s.window[i]=0;present=false;}
 else present=(s.window[i]&mask)!=0;
 return true;
}
byte motionSignalFlags(const MotionSignalState &s,byte mask){
 for(uint i=0;i<3;++i){const byte bits=byte(s.markers[i])&mask;if(bits)return bits;}return 0;
}
bool cachedMotionSignalFlags(const MotionSignalState &s,uint32 mask){
 for(uint i=0;i<3;++i)if(s.refreshed[i]&mask)return true;return false;
}
} }
