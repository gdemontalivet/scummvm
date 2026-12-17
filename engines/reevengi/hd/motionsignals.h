/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOTIONSIGNALS_H
#define REEVENGI_HD_MOTIONSIGNALS_H
#include "common/scummsys.h"
namespace Reevengi { namespace HD {
// Actual actor1000 marker FIFO and frame-stamped caches. These three entries
// are executed MSL commands, not model channel indices. Source offsets are
// 54/56/58,24/28..30,34/38..40,60 respectively.
struct MotionSignalState {
 uint16 markers[3]={};
 uint32 refreshStamp=0,refreshed[3]={};
 uint32 windowStamp=0,window[3]={};
 uint32 queued=0;
};
// Reset performed by487370 before492EE0 assigns a source sequence.
bool resetMotionSignals(MotionSignalState &state,float frame);
//487AF0: command+8 is adjacent seq_free (low) and seq_se (high) bytes.
void enqueueMotionSignal(MotionSignalState &state,byte flags,byte sound);
//4879A0 and487880. Indices>=3 alias FIFO entry0, as in the source.
// The frame is actual controller18, truncated to its signed64 low32.
bool refreshMotionSignal(MotionSignalState &state,float frame,uint index,uint32 &value);
bool queryMotionSignalWindow(MotionSignalState &state,float frame,uint32 mask,uint index,bool &present);
byte motionSignalFlags(const MotionSignalState &state,byte mask); //487950
bool cachedMotionSignalFlags(const MotionSignalState &state,uint32 mask); //487980
} }
#endif
