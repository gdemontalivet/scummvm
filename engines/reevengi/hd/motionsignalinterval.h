/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOTIONSIGNALINTERVAL_H
#define REEVENGI_HD_MOTIONSIGNALINTERVAL_H
#include "common/scummsys.h"
namespace Reevengi { namespace HD {
struct MotionSignalIntervalChannel {
 uint32 motion=0xffff,flags=0;
 int32 last=-1,next=-1;
 int32 historyFrames[4]={-1000,-1000,-1000,-1000};
 int32 historyMotions[4]={-1000,-1000,-1000,-1000};
 // Actual model4A0+140*channel: frame4C,weight48,end54.
 float frame=0,weight=0,end=0;
};
struct MotionSignalIntervals {
 bool bound=false,modelPresent=false,enabled=false;
 uint channelCount=0,activeChannel=0;
 bool resourcePresent[16]={}; // Actual MSL banks14+4*bank, explicitly bound.
 MotionSignalIntervalChannel channels[8];
};
class MotionSignalIntervalHost {
public:
 virtual ~MotionSignalIntervalHost() {}
 // Source492DC0 uses fixed selected resource bank and live LOWBYTE motion.
 // A missing command frame in an actually loaded MSL is a valid no-op.
 virtual bool executeFrame(uint resourceBank,uint clip,int32 frame)=0;
 // Source7FDB60(full motion): actual bound MOT record+C, or confirmed null.
 // An unbound metadata owner must returnfalse, not present=false.
 virtual bool loopStart(uint32 motion,bool &present,int32 &frame)=0;
};
//492940's per-channel history/last/next reset. mSinglePlay commandpointer
// owners are separate; decodeEnemySignals rejects those command variants.
bool resetMotionSignalInterval(MotionSignalIntervals &state,uint channel);
//492BA0. Exact half-open source ranges, four-pair dedup, wrapped tail.
bool executeMotionSignalInterval(MotionSignalIntervals &state,uint channel,int32 begin,int32 end,bool deduplicate,MotionSignalIntervalHost &host);
//492F30: reset channel then execute exactly[current,current+1).
bool sampleMotionSignalFrame(MotionSignalIntervals &state,uint channel,int32 frame,MotionSignalIntervalHost &host);
//492A20: actual registered model channels in order, source last/next/flags.
bool advanceMotionSignalIntervals(MotionSignalIntervals &state,MotionSignalIntervalHost &host);
} }
#endif
