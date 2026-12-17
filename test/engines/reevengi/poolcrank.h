/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/poolcrank.h"
#include "common/array.h"
#include <limits>
using namespace Reevengi::HD;
class PoolCrankTestSuite:public CxxTest::TestSuite {
public:
 struct Host:PoolCrankHost {
  Common::Array<uint32> calls;float end=91.75f;uint32 start=0,flags=0,mode=0,finished=0;int fail=-1;
  bool op(uint32 n){calls.push_back(n);return int(n)!=fail;}
  bool align6818C0(const Math::Vector3d &,float,Common::String &)override{return op(0);}
  bool writePosition40(const Math::Vector3d &,Common::String &)override{return op(1);}
  bool writeYaw78DF50(float,Common::String &)override{return op(2);}
  bool clearQuery4(Common::String &)override{return op(3);}
  bool cachedEnd4F4(float &v,Common::String &)override{v=end;return op(4);}
  bool assign680FB0(uint32 m,uint32 s,uint32 f,uint32 b,Common::String &)override{start=s;flags=f;return m==0x3b&&!b&&op(5);}
  bool equipment6A4C50(uint32 m,Common::String &)override{mode=m;return op(6);}
  bool completion487290(uint &v,Common::String &)override{v=finished;return op(7);}
 };
 void testRequestChangesOnlyOriginalActionFields(){PoolCrankPlayer s;s.script.busy13D8=123;s.script.queryFF4=45;requestPoolSquareCrank(s,1);TS_ASSERT_EQUALS(s.flags1550,0x50U);TS_ASSERT_EQUALS(s.repeats1D60,3);TS_ASSERT_EQUALS(s.script.action1434,17U);TS_ASSERT_EQUALS(s.script.phase1438,0U);TS_ASSERT_EQUALS(s.script.busy13D8,123U);TS_ASSERT_EQUALS(s.script.queryFF4,45U);TS_ASSERT_EQUALS(s.anchor1C20.y(),500.f);}
 void testForwardSourceOrderAndPropSelection(){Common::String e;Host h;PoolCrankPlayer s;requestPoolSquareCrank(s,0);s.offset1A20=Math::Vector3d(1,2,3);TS_ASSERT(advancePoolCrankAction(s,h,e));const uint32 order[]={0,1,2,3,5,6};TS_ASSERT_EQUALS(h.calls.size(),6U);for(uint i=0;i<h.calls.size();++i)TS_ASSERT_EQUALS(h.calls[i],order[i]);TS_ASSERT_EQUALS(h.start,0U);TS_ASSERT_EQUALS(h.flags,0x10U);TS_ASSERT_EQUALS(h.mode,2U);TS_ASSERT_EQUALS(s.script.phase1438,2U);TS_ASSERT_EQUALS(s.offset1A20.x(),0.f);TS_ASSERT_EQUALS(s.offset1A20.y(),2.f);TS_ASSERT_EQUALS(s.offset1A20.z(),3.f);}
 void testReverseUsesPreviousWrapperEndBeforeMotionAssignment(){Common::String e;Host h;PoolCrankPlayer s;requestPoolSquareCrank(s,1);TS_ASSERT(advancePoolCrankAction(s,h,e));TS_ASSERT_EQUALS(h.start,90U);TS_ASSERT_EQUALS(h.flags,0x50U);TS_ASSERT_EQUALS(h.calls[4],4U);TS_ASSERT_EQUALS(h.calls[5],5U);}
 void testThreeActualCompletionsWithSeparateReplayUpdates(){Common::String e;Host h;PoolCrankPlayer s;requestPoolSquareCrank(s,0);TS_ASSERT(advancePoolCrankAction(s,h,e));for(uint cycle=0;cycle<3;++cycle){h.finished=0;const uint n=h.calls.size();TS_ASSERT(advancePoolCrankAction(s,h,e));TS_ASSERT_EQUALS(h.calls.size(),n+1);TS_ASSERT_EQUALS(s.repeats1D60,int(3-cycle));h.finished=2;TS_ASSERT(advancePoolCrankAction(s,h,e));TS_ASSERT_EQUALS(s.repeats1D60,int(2-cycle));TS_ASSERT_EQUALS(s.script.phase1438,cycle<2?1U:3U);if(cycle<2)TS_ASSERT(advancePoolCrankAction(s,h,e));}const uint n=h.calls.size();TS_ASSERT(advancePoolCrankAction(s,h,e));TS_ASSERT_EQUALS(n,h.calls.size());}
 void testEquipmentParameterIsNotCharacterOrWater(){Common::String e;for(uint p=0;p<4;++p){Host h;PoolCrankPlayer s;requestPoolSquareCrank(s,0);s.script.parameter143C=p;TS_ASSERT(advancePoolCrankAction(s,h,e));TS_ASSERT_EQUALS(h.mode,p<2?2+p:0U);TS_ASSERT_EQUALS(s.script.phase1438,2U);}}
 void testMissingOwnersStopAtReachedSourceWrite(){Common::String e;for(int fail=0;fail<8;++fail){Host h;h.fail=fail;PoolCrankPlayer s;requestPoolSquareCrank(s,1);if(fail==7)s.script.phase1438=2;TS_ASSERT(!advancePoolCrankAction(s,h,e));TS_ASSERT_EQUALS(s.repeats1D60,3);TS_ASSERT_EQUALS(h.calls.back(),uint(fail));TS_ASSERT_EQUALS(s.script.phase1438,fail==0?0U:fail==7?2U:1U);}}
 void testMalformedReverseCacheAndNonOwnedActionCannotAssign(){Common::String e;Host h;PoolCrankPlayer s;requestPoolSquareCrank(s,1);h.end=std::numeric_limits<float>::quiet_NaN();TS_ASSERT(!advancePoolCrankAction(s,h,e));TS_ASSERT_EQUALS(h.calls.back(),4U);h.calls.clear();s.script.action1434=0;TS_ASSERT(!advancePoolCrankAction(s,h,e));TS_ASSERT(h.calls.empty());}
};
