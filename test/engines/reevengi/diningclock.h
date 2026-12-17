#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/diningclock.h"
#include "engines/reevengi/hd/pianostory.h"
class HDDiningClockTestSuite : public CxxTest::TestSuite {
public:
 void testHandTurnsUseSourceRatesAndFinalSnaps() {
  using namespace Reevengi::HD;
  for(uint hand=0;hand<2;++hand)for(int direction:{-1,1}){
   ClockHands hands;hands.angles[3]=.4f;hands.angles[4]=.7f;const float initial=hands.angles[3+hand];
   TS_ASSERT(beginClockTurn(hands,hand,direction));TS_ASSERT(!beginClockTurn(hands,hand,direction));bool finished=false;
   TS_ASSERT(advanceClockTurn(hands,30,finished));TS_ASSERT(!finished);TS_ASSERT_DELTA(hands.angles[3+hand],initial-direction*.785398185f,.000001f);
   TS_ASSERT(advanceClockTurn(hands,31,finished));TS_ASSERT(!finished);TS_ASSERT(advanceClockTurn(hands,1,finished));TS_ASSERT(finished);
   TS_ASSERT_EQUALS(hands.angles[3+hand],initial-direction*1.5707963705062866f);TS_ASSERT_EQUALS(hands.angles[3+(1-hand)],hand ? .4f : .7f);
   TS_ASSERT_EQUALS(hands.angles[0],direction*.5235987901687622f);TS_ASSERT_EQUALS(hands.angles[1],-direction*.7853981852531433f);TS_ASSERT_EQUALS(hands.angles[2],direction*1.5707963705062866f);
  }
 }
 void testSolutionBoundsAreStrictAndInitialClockIsNotSolved() {
  using namespace Reevengi::HD;ClockHands hands;TS_ASSERT(!diningClockSolved(hands));hands.angles[4]=float(M_PI);TS_ASSERT(diningClockSolved(hands));
  hands.angles[3]=.2617993950843811f;TS_ASSERT(!diningClockSolved(hands));hands.angles[3]=6.02138614654541f;TS_ASSERT(!diningClockSolved(hands));
  hands.angles[3]=-float(M_PI*2);TS_ASSERT(diningClockSolved(hands));hands.angles[4]=2.879793405532837f;TS_ASSERT(!diningClockSolved(hands));hands.angles[4]=3.4033920764923096f;TS_ASSERT(!diningClockSolved(hands));
 }
 void testClockSlideUsesTheOriginalNonuniformCurve() {
  using namespace Reevengi::HD;TS_ASSERT_EQUALS(diningClockSlide(0),252.f);TS_ASSERT_DELTA(diningClockSlide(4),252.4f,.00003f);TS_ASSERT_DELTA(diningClockSlide(7),253.8f,.00003f);
  TS_ASSERT_EQUALS(diningClockSlide(75),315.79998779296875f);TS_ASSERT_EQUALS(diningClockSlide(100),diningClockSlide(75));
  float last=252;for(uint i=0;i<301;++i){const float x=diningClockSlide(i*.25f);TS_ASSERT(x>=last);last=x;}
 }
 void testGoldPlacementAndEarnedKeySurviveSerializationWithoutDuplication() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();TS_ASSERT(p.takeEmblem());p.campaign.set(1,75);p.campaign.set(3,134);
  TS_ASSERT(takePianoEmblem(p,70));uint wood=0;while(p.inventory.slots[wood].item!=69)++wood;TS_ASSERT(placePianoEmblem(p,wood));uint gold=0;while(p.inventory.slots[gold].item!=70)++gold;
  TS_ASSERT(!p.collectPickup(47,1,131));TS_ASSERT(placeDiningGold(p,gold));TS_ASSERT(!placeDiningGold(p,gold));TS_ASSERT(!p.canTakeEmblem());TS_ASSERT(!p.takeEmblem());
  TS_ASSERT(!p.inventory.count(70));TS_ASSERT(!p.collectPickup(47,1,131));p.campaign.set(1,77);TS_ASSERT(p.collectPickup(47,1,131));TS_ASSERT(!p.collectPickup(47,1,131));
  uint key=0;while(p.inventory.slots[key].item!=47)++key;TS_ASSERT_EQUALS(p.inventory.slots[key].uses,1);
  Common::Array<byte> bytes;Common::String error;TS_ASSERT(encodeProgress(p,bytes,error));ProgressState loaded;TS_ASSERT(decodeProgress(bytes,loaded,error));TS_ASSERT(loaded.campaign.get(1,64));TS_ASSERT(loaded.campaign.get(1,77));TS_ASSERT(!loaded.canTakeEmblem());TS_ASSERT_EQUALS(loaded.inventory.count(47),1U);
 }
 void testOnlyKnownOriginalClockMessageProgramsAreAccepted() {
  using namespace Reevengi::HD;Common::Array<Common::String> pages;
  TS_ASSERT(diningClockPages(9,"Clue<PAGE>Try it?<YN><YNJ clock_yes NULL>",pages));TS_ASSERT_EQUALS(pages.size(),2U);
  TS_ASSERT(diningClockPages(13,"Turn which gear?<S 1>",pages));TS_ASSERT(diningClockPages(11,"Which way?<S 2>",pages));
  TS_ASSERT(!diningClockPages(9,"Try it?<YN><YNJ arbitrary NULL>",pages));TS_ASSERT(!diningClockPages(8,"plain",pages));TS_ASSERT(!diningClockPages(13,"Turn?<S 1><CALL anything>",pages));
 }
};
