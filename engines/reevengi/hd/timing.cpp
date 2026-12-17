/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/timing.h"
namespace Reevengi {
namespace HD {
static bool timeConfig(const CinematicTime &clock) {
	return clock.fps>0 && clock.fps<=1000 && clock.maxFps>0 && clock.maxFps<=1000000 &&
		clock.border>0 && clock.border<=1000000 && clock.limit>0 && clock.limit<=1000000 &&
		clock.speed>=0 && clock.speed<=1000 && clock.delay>=-1000000000 && clock.delay<=1000000000;
}
bool beginCinematicTime(uint64 frequency,CinematicTime &clock) {
	if (!frequency || frequency>1000000000000ULL || !timeConfig(clock)) return false;
	clock.frequency=frequency; clock.available=clock.consumed=0; clock.delay=0; return true;
}
bool advanceCinematicTime(uint64 ticks,CinematicTime &clock,CinematicTimeStep &step) {
	if (!clock.frequency || clock.frequency>1000000000000ULL || ticks>1000000000000ULL || !timeConfig(clock) ||
		clock.available<0 || clock.available>10000000000000000LL || clock.consumed<0 || clock.consumed>10000000000000000LL) return false;
	CinematicTime next=clock; CinematicTimeStep result;
	next.available+=int64(double(ticks)*double(next.fps));
	float delta=1;
	if (next.frameWait) {
		if (next.available<next.consumed) { clock=next; step=result; return true; }
		next.consumed+=next.frequency;
		if (next.consumed<next.available) next.available=next.consumed;
	} else {
		const double reciprocal=1.0/double(next.frequency);
		delta=float(double(next.available-next.consumed)*reciprocal);
		if (delta<next.fps/next.maxFps) { clock=next; step=result; return true; }
		if (delta<0) delta=0;
		int64 base=next.consumed;
		if (delta>next.border) { base=next.available; next.delay=(delta+next.delay)-1; delta=1; }
		if (delta>next.limit) delta=next.limit;
		next.consumed=base+int64(double(delta)*double(next.frequency));
	}
	volatile float scaled=delta*next.speed;
	volatile float divisor=next.fps*0.03333333507180214f;
	float scene=scaled/divisor;
	if (scene<=1.1920928955078125e-7f) scene=1.1920928955078125e-7f;
	if (!(scene>=0 && scene<=1000000000) || !(next.delay>=-1000000000 && next.delay<=1000000000)) return false;
	result.ready=true; result.delta=scaled; result.scene=scene;
	clock=next; step=result; return true;
}
bool cinematicPresentationReady(const CinematicTime &clock){
 CinematicTime preview=clock;CinematicTimeStep step;
 return !advanceCinematicTime(0,preview,step) || !step.ready;
}
bool planGameplayFrame(uint32 elapsed,bool suspended,GameplayTime &clock,Common::Array<uint32> &steps){
 GameplayTime next=clock;Common::Array<uint32> planned;
 if(suspended){clock=GameplayTime();steps.clear();return true;}
 if(!next.initialized){if(!beginCinematicTime(1000,next.source))return false;next.initialized=true;}
 double milliseconds=next.remainderMs;
 if(!(milliseconds>=0 && milliseconds<1))return false;
 // At most100 original60Hz ticks can survive border100, so eight limit16
 // batches suffice. A ninth not-ready query normally ends the drain.
 for(uint batch=0;batch<16;++batch){CinematicTimeStep sample;
  if(!advanceCinematicTime(batch ? 0:elapsed,next.source,sample))return false;
  if(!sample.ready)break;
  milliseconds+=double(sample.scene)*(1000.0/30.0);
 }
 const uint32 total=uint32(milliseconds);next.remainderMs=milliseconds-total;
 uint32 remaining=total;while(remaining){const uint32 step=MIN<uint32>(remaining,33);planned.push_back(step);remaining-=step;}
 clock=next;steps=planned;return true;
}
} // namespace HD
} // namespace Reevengi
