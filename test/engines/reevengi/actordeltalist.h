#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/actordeltalist.h"
using namespace Reevengi::HD;
class ActorDeltaListTestSuite:public CxxTest::TestSuite {
 struct Host:ActorDeltaListHost {
  Math::Vector3d first,second;uint calls=0;bool thirdBound=false;
  bool resolveDeltaAccumulator(CabinNativeHandle h,Math::Vector3d*&out)override{++calls;out=nullptr;if(h.low==1)out=&first;if(h.low==2)out=&second;if(h.low==3){if(!thirdBound)return false;out=&second;}return true;}
 };
public:
 void testConstructorMatchesEightOriginalEmptyEntries(){ActorDeltaList a;TS_ASSERT_EQUALS(a.count2C0,0U);for(const auto&e:a.entries){TS_ASSERT_EQUALS(e.target.low,0xffffffffU);TS_ASSERT_EQUALS(e.target.high,0xffff0000U);TS_ASSERT(e.delta==Math::Vector3d());TS_ASSERT_EQUALS(e.deltaW,0U);}}
 void testListAccumulatesInSourceOrderAndClearsOnlyReachedSlots(){ActorDeltaList a;Host h;Common::String e;a.count2C0=3;a.entries[0].target.low=a.entries[1].target.low=1;a.entries[0].delta=Math::Vector3d(1.25f,2,-3);a.entries[1].delta=Math::Vector3d(-.25f,1,2);a.entries[2].delta=Math::Vector3d(99,99,99);a.entries[2].deltaW=42;a.entries[4].delta=Math::Vector3d(4,5,6);TS_ASSERT(publishActorDeltaList46FF10(a,h,e));TS_ASSERT(h.first==Math::Vector3d(1,3,-1));TS_ASSERT_EQUALS(a.count2C0,0U);TS_ASSERT_EQUALS(a.entries[2].deltaW,0U);TS_ASSERT(a.entries[4].delta==Math::Vector3d(4,5,6));TS_ASSERT_EQUALS(h.calls,3U);}
 void testOriginalOutOfRangeIndexAliasesEntryZeroAfterItWasCleared(){ActorDeltaList a;Host h;Common::String e;a.count2C0=10;a.entries[0].target.low=1;a.entries[0].delta=Math::Vector3d(2,3,4);TS_ASSERT(publishActorDeltaList46FF10(a,h,e));TS_ASSERT(h.first==Math::Vector3d(2,3,4));TS_ASSERT_EQUALS(h.calls,10U);TS_ASSERT_EQUALS(a.count2C0,0U);}
 void testUnboundReceiverRetainsItsEntryWithoutRepeatingEarlierContribution(){ActorDeltaList a;Host h;Common::String e;a.count2C0=2;a.entries[0].target.low=1;a.entries[1].target.low=3;a.entries[0].delta=a.entries[1].delta=Math::Vector3d(1,0,0);TS_ASSERT(!publishActorDeltaList46FF10(a,h,e));TS_ASSERT_EQUALS(a.count2C0,2U);TS_ASSERT_EQUALS(a.entries[0].target.low,0xffffffffU);TS_ASSERT_EQUALS(a.entries[1].target.low,3U);h.thirdBound=true;TS_ASSERT(publishActorDeltaList46FF10(a,h,e));TS_ASSERT_EQUALS(h.first.x(),1);TS_ASSERT_EQUALS(h.second.x(),1);TS_ASSERT_EQUALS(a.count2C0,0U);}
};
