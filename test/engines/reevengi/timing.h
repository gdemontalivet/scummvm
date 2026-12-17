#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/timing.h"
class HDCinematicTimingTestSuite : public CxxTest::TestSuite {
public:
 void testCinematicPresentationDrainsRetainedTicksWithoutChangingSimulationLimits(){
  using namespace Reevengi::HD;CinematicTime clock;CinematicTimeStep step;TS_ASSERT(beginCinematicTime(1000,clock));
  TS_ASSERT(advanceCinematicTime(700,clock,step));TS_ASSERT_EQUALS(step.scene,8);const auto available=clock.available,consumed=clock.consumed;
  TS_ASSERT(!cinematicPresentationReady(clock));TS_ASSERT_EQUALS(clock.available,available);TS_ASSERT_EQUALS(clock.consumed,consumed);
  TS_ASSERT(advanceCinematicTime(0,clock,step));TS_ASSERT_EQUALS(step.scene,8);TS_ASSERT(!cinematicPresentationReady(clock));
  TS_ASSERT(advanceCinematicTime(0,clock,step));TS_ASSERT_EQUALS(step.scene,5);TS_ASSERT(cinematicPresentationReady(clock));TS_ASSERT_EQUALS(clock.available,clock.consumed);
  clock=CinematicTime();TS_ASSERT(beginCinematicTime(1000,clock));TS_ASSERT(advanceCinematicTime(2000,clock,step));TS_ASSERT_EQUALS(step.scene,.5f);TS_ASSERT(cinematicPresentationReady(clock));
 }

	void testVariableTimingRetainsSubframeCounterTimeUntilReady() {
		using namespace Reevengi::HD; CinematicTime clock; CinematicTimeStep step;
		TS_ASSERT(beginCinematicTime(1000000,clock));
		TS_ASSERT(advanceCinematicTime(5000,clock,step)); TS_ASSERT(!step.ready); TS_ASSERT_EQUALS(clock.available,300000); TS_ASSERT_EQUALS(clock.consumed,0);
		TS_ASSERT(advanceCinematicTime(4000,clock,step)); TS_ASSERT(step.ready); TS_ASSERT_EQUALS(clock.available,540000); TS_ASSERT_EQUALS(clock.consumed,540000);
		TS_ASSERT_DELTA(step.delta,0.54f,0.000001f); TS_ASSERT_DELTA(step.scene,0.27f,0.000001f);
		TS_ASSERT(advanceCinematicTime(0,clock,step)); TS_ASSERT(!step.ready); TS_ASSERT_EQUALS(clock.consumed,540000);
	}
	void testFixedTimingAndOriginalHitchPoliciesRemainDistinct() {
		using namespace Reevengi::HD; CinematicTime clock; CinematicTimeStep step; clock.frameWait=true;
		TS_ASSERT(beginCinematicTime(1000000,clock)); TS_ASSERT(advanceCinematicTime(0,clock,step)); TS_ASSERT(step.ready); TS_ASSERT_EQUALS(step.delta,1); TS_ASSERT_EQUALS(step.scene,0.5f);
		TS_ASSERT(advanceCinematicTime(10000,clock,step)); TS_ASSERT(!step.ready);
		TS_ASSERT(advanceCinematicTime(10000,clock,step)); TS_ASSERT(step.ready); TS_ASSERT_EQUALS(step.scene,0.5f);
		clock=CinematicTime(); TS_ASSERT(beginCinematicTime(1000000,clock));
		TS_ASSERT(advanceCinematicTime(500000,clock,step)); TS_ASSERT_EQUALS(step.delta,16); TS_ASSERT_EQUALS(step.scene,8); TS_ASSERT_EQUALS(clock.consumed,16000000);
		TS_ASSERT(advanceCinematicTime(2000000,clock,step)); TS_ASSERT_EQUALS(step.delta,1); TS_ASSERT_EQUALS(step.scene,0.5f); TS_ASSERT_EQUALS(clock.delay,133); TS_ASSERT_EQUALS(clock.consumed,151000000);
	}
	void testNominalRateNormalizationAndInvalidInputPreservation() {
		using namespace Reevengi::HD;
		for (float fps:{30.0f,60.0f,120.0f}) {
			CinematicTime clock; clock.fps=fps; CinematicTimeStep step; TS_ASSERT(beginCinematicTime(1000000,clock));
			TS_ASSERT(advanceCinematicTime(100000,clock,step)); TS_ASSERT(step.ready); TS_ASSERT_EQUALS(step.scene,3);
			const int64 before=clock.available; const float published=step.scene;
			TS_ASSERT(!advanceCinematicTime(~uint64(0),clock,step)); TS_ASSERT_EQUALS(clock.available,before); TS_ASSERT_EQUALS(step.scene,published);
			TS_ASSERT(!beginCinematicTime(0,clock)); TS_ASSERT_EQUALS(clock.available,before);
		}
	}
 void testGameplayClockDrainsSlowRenderFramesWithoutDiscardingOrdinaryTime(){
  using namespace Reevengi::HD;
  for(uint32 interval:{16U,33U,100U,250U,700U}){GameplayTime clock;Common::Array<uint32> steps;uint64 total=0;
   for(uint frame=0;frame<30;++frame){TS_ASSERT(planGameplayFrame(interval,false,clock,steps));for(uint32 step:steps){TS_ASSERT(step>0 && step<=33);total+=step;}}
   TS_ASSERT(total<=uint64(interval)*30+1);TS_ASSERT(total+1>=uint64(interval)*30);
  }
 }
 void testGameplayClockPauseResetsDebtAndKeepsOriginalLongGapPolicy(){
  using namespace Reevengi::HD;GameplayTime clock;Common::Array<uint32> steps;
  TS_ASSERT(planGameplayFrame(700,false,clock,steps));TS_ASSERT(!steps.empty());
  TS_ASSERT(planGameplayFrame(700,true,clock,steps));TS_ASSERT(steps.empty());TS_ASSERT(!clock.initialized);
  TS_ASSERT(planGameplayFrame(16,false,clock,steps));uint total=0;for(uint step:steps)total+=step;TS_ASSERT(total>=15 && total<=16);
  clock=GameplayTime();TS_ASSERT(planGameplayFrame(2000,false,clock,steps));total=0;for(uint step:steps)total+=step;TS_ASSERT(total>=16 && total<=17);TS_ASSERT_EQUALS(clock.source.delay,119);
  clock.source.fps=0;const auto before=steps;TS_ASSERT(!planGameplayFrame(250,false,clock,steps));TS_ASSERT_EQUALS(steps,before);TS_ASSERT_EQUALS(clock.source.fps,0);
 }

};
