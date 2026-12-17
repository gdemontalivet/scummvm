#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/motionsignals.h"
using namespace Reevengi::HD;
class HDMotionSignalsTestSuite : public CxxTest::TestSuite {
public:
 void testRawExecutedWordsUseThreeEntryFifo(){MotionSignalState s;enqueueMotionSignal(s,1,28);enqueueMotionSignal(s,2,34);enqueueMotionSignal(s,8,0);enqueueMotionSignal(s,4,128);TS_ASSERT_EQUALS(s.queued,3U);TS_ASSERT_EQUALS(s.markers[0],0x2202);TS_ASSERT_EQUALS(s.markers[1],8);TS_ASSERT_EQUALS(s.markers[2],0x8004);}
 void testLowByteRefreshAndHighByteWindowAreSeparate(){MotionSignalState s;enqueueMotionSignal(s,8,128);uint32 value=0;bool present=false;TS_ASSERT(refreshMotionSignal(s,15.75f,0,value));TS_ASSERT_EQUALS(value,8U);TS_ASSERT(queryMotionSignalWindow(s,15.75f,0x80,0,present));TS_ASSERT(present);TS_ASSERT_EQUALS(s.window[0],128U);TS_ASSERT_EQUALS(motionSignalFlags(s,8),8);TS_ASSERT(cachedMotionSignalFlags(s,8));}
 void testRefreshRetainsSameIntegerFrameAndExpiresLater(){MotionSignalState s;uint32 value=0;s.markers[1]=2;TS_ASSERT(refreshMotionSignal(s,4.25f,1,value));s.markers[1]=0;TS_ASSERT(refreshMotionSignal(s,4.9f,1,value));TS_ASSERT_EQUALS(value,2U);TS_ASSERT(refreshMotionSignal(s,5,1,value));TS_ASSERT_EQUALS(value,0U);TS_ASSERT_EQUALS(s.refreshStamp,0U);}
 void testSharedStampPreservesSourceOrderingQuirk(){MotionSignalState s;s.refreshStamp=3;s.refreshed[2]=9;s.markers[0]=1;uint32 value=0;TS_ASSERT(refreshMotionSignal(s,4,0,value));TS_ASSERT(refreshMotionSignal(s,4,2,value));TS_ASSERT_EQUALS(value,9U);}
 void testOutOfRangeSlotAliasesZeroAndFirstFlagsWin(){MotionSignalState s;s.markers[0]=0x8001;s.markers[1]=3;uint32 value=0;bool present=false;TS_ASSERT(refreshMotionSignal(s,1,99,value));TS_ASSERT_EQUALS(value,1U);TS_ASSERT(queryMotionSignalWindow(s,1,128,99,present));TS_ASSERT(present);TS_ASSERT_EQUALS(motionSignalFlags(s,3),1);}
 void testAssignmentResetAndInvalidFramePreserveOwners(){MotionSignalState s;s.markers[0]=99;s.queued=7;TS_ASSERT(resetMotionSignals(s,-1.75f));TS_ASSERT_EQUALS(s.refreshStamp,0xffffffffU);TS_ASSERT_EQUALS(s.windowStamp,0xffffffffU);TS_ASSERT_EQUALS(s.queued,0U);uint32 value=77;TS_ASSERT(!refreshMotionSignal(s,1e20f,0,value));TS_ASSERT_EQUALS(value,77U);TS_ASSERT_EQUALS(s.refreshStamp,0xffffffffU);}
};
