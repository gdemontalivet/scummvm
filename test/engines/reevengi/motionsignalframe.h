#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/motionsignalframe.h"
using namespace Reevengi::HD;
class HDMotionSignalFrameTestSuite:public CxxTest::TestSuite {
 struct Host:MotionSignalFrameHost {uint frameCalls=0,advanceCalls=0;int32 frame=0;bool executeFrame(MotionSignalState&s,uint channel,int32 value)override{++frameCalls;frame=value;enqueueMotionSignal(s,8,128);return channel==0;}bool advanceIntervals(MotionSignalState&s)override{++advanceCalls;enqueueMotionSignal(s,1,0);return true;}};
public:
 void testNormalFrameMovesPreviousWordsAndExecutesIntervals(){MotionSignalState s;s.markers[0]=99;s.queued=1;MotionSignalFrameState f;f.signalsBound=f.modelBound=true;Host h;TS_ASSERT(advanceMotionSignalFrame(s,f,h));TS_ASSERT_EQUALS(h.advanceCalls,1U);TS_ASSERT_EQUALS(f.previousMarkers[0],99);TS_ASSERT_EQUALS(s.markers[0],1);TS_ASSERT_EQUALS(s.queued,1U);}
 void testAssignRetainsAlreadyExecutedWordsWithoutDuplicateDispatch(){MotionSignalState s;enqueueMotionSignal(s,8,128);MotionSignalFrameState f;f.signalsBound=f.modelBound=f.signalsAssigned=true;Host h;TS_ASSERT(advanceMotionSignalFrame(s,f,h));TS_ASSERT_EQUALS(h.advanceCalls,0U);TS_ASSERT_EQUALS(h.frameCalls,0U);TS_ASSERT_EQUALS(s.markers[0],8);TS_ASSERT_EQUALS(f.event50,1U);TS_ASSERT(!f.signalsAssigned);}
 void testReverseOrChangedUsesActualCurrentSingleFrame(){for(uint i=0;i<2;++i){MotionSignalState s;MotionSignalFrameState f;f.signalsBound=f.modelBound=true;f.sampleChanged=i;f.modelSpeed=i?1:-1;f.modelFrame=13.75f;Host h;TS_ASSERT(advanceMotionSignalFrame(s,f,h));TS_ASSERT_EQUALS(h.frameCalls,1U);TS_ASSERT_EQUALS(h.advanceCalls,0U);TS_ASSERT_EQUALS(h.frame,13);TS_ASSERT_EQUALS(s.markers[0],8);TS_ASSERT_EQUALS(f.event50,1U);TS_ASSERT(!f.sampleChanged);}}
 void testAbsentSignalOwnerIsRealNoOpAndMissingModelRefuses(){MotionSignalState s;s.markers[0]=77;MotionSignalFrameState f;f.sampleChanged=true;Host h;TS_ASSERT(advanceMotionSignalFrame(s,f,h));TS_ASSERT_EQUALS(s.markers[0],77);TS_ASSERT(f.sampleChanged);f.signalsBound=true;TS_ASSERT(!advanceMotionSignalFrame(s,f,h));TS_ASSERT_EQUALS(s.markers[0],77);}
};
