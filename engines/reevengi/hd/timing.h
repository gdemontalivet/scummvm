/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_TIMING_H
#define REEVENGI_HD_TIMING_H
#include "common/scummsys.h"
#include "common/array.h"
namespace Reevengi {
namespace HD {
struct CinematicTime {
	uint64 frequency=0;
	int64 available=0,consumed=0;
	float fps=60,maxFps=120,border=100,limit=16,speed=1,delay=0;
	bool frameWait=false;
};
struct CinematicTimeStep {
	bool ready=false;
	float delta=0,scene=0;
};
// Original application's initialized frame-time arithmetic (0x757140), followed
// by game normalization (0x4dcfe7). Caller supplies monotonic counter deltas.
// A not-ready result retains accumulated time in place of the original OS wait;
// caller must withhold scene execution until ready. No sleep or timer I/O runs.
bool beginCinematicTime(uint64 frequency,CinematicTime &clock);
bool advanceCinematicTime(uint64 ticks,CinematicTime &clock,CinematicTimeStep &step);
// Simulation retains the original step limit. Present after ordinary pending
// ticks have been consumed, so a slow draw cannot stretch the scene clock.
bool cinematicPresentationReady(const CinematicTime &clock);
// Presentation may take longer than the simulation's safe step. Drain the
// original clock's retained ordinary backlog before presenting, with small
// steps for collision/state owners. Original long-interruption policy remains.
struct GameplayTime { CinematicTime source;double remainderMs=0;bool initialized=false; };
bool planGameplayFrame(uint32 elapsed,bool suspended,GameplayTime &clock,Common::Array<uint32> &steps);
} // namespace HD
} // namespace Reevengi
#endif
