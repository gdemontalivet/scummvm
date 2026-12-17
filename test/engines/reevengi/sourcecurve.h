/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/sourcecurve.h"
#include <limits>
using namespace Reevengi::HD;
class HDSourceCurveTestSuite:public CxxTest::TestSuite {
static uint32 word(float x){uint32 w;memcpy(&w,&x,4);return w;}
static bool same(const SourceScalarCurve&a,const SourceScalarCurve&b){if(word(a.base)!=word(b.base)||word(a.clock)!=word(b.clock)||a.complete!=b.complete||a.offsets.size()!=b.offsets.size())return false;return a.offsets.empty()||memcmp(a.offsets.data(),b.offsets.data(),4*a.offsets.size())==0;}

public:
 void testBeginReplacesPriorKeysAndRetainsSignedZero(){Common::String e;const float nan=std::numeric_limits<float>::quiet_NaN();const float inf=std::numeric_limits<float>::infinity();
SourceScalarCurve c;c.base=nan;c.clock=inf;c.complete=true;c.offsets.push_back(17);TS_ASSERT(beginSourceScalarCurve4816D0(c,-0.f,e)&&word(c.base)==0x80000000U&&word(c.clock)==0&&!c.complete&&c.offsets.size()==1&&word(c.offsets[0])==0);
 }
 void testAppendReturnsIndexAndCumulativeOffset(){Common::String e;int32 key=-99;
SourceScalarCurve c;TS_ASSERT(appendSourceScalarCurve4815C0(c,7,key,e)&&key==0&&c.offsets.size()==1&&c.offsets[0]==7);TS_ASSERT(appendSourceScalarCurve4815C0(c,-2,key,e)&&key==1&&c.offsets[1]==5);
 }
 void testValueReadsLastKeyWithoutSamplingClock(){Common::String e;float out=777;int32 key=-99;
SourceScalarCurve c;TS_ASSERT(beginSourceScalarCurve4816D0(c,100,e)&&appendSourceScalarCurve4815C0(c,8,key,e)&&appendSourceScalarCurve4815C0(c,-3,key,e));c.clock=.25;c.complete=true;const auto before=c;TS_ASSERT(valueSourceScalarCurve481630(c,1,out,e)&&out==105&&same(c,before));TS_ASSERT(valueSourceScalarCurve481630(c,0,out,e)&&out==5&&same(c,before));
 }
 void testEmptyValueIgnoresUnconsumedClock(){Common::String e;float out=777;const float nan=std::numeric_limits<float>::quiet_NaN();
SourceScalarCurve c;c.base=100;c.clock=nan;TS_ASSERT(valueSourceScalarCurve481630(c,1,out,e)&&out==100&&word(c.clock)==word(nan));TS_ASSERT(valueSourceScalarCurve481630(c,256,out,e)&&out==0);
 }
 void testNegativeClockExtrapolatesBeforeZeroThenSelectsNoKey(){Common::String e;float out=777;int32 key=-99;
SourceScalarCurve c;TS_ASSERT(beginSourceScalarCurve4816D0(c,100,e)&&appendSourceScalarCurve4815C0(c,8,key,e));TS_ASSERT(sampleSourceScalarCurve481710(c,-.25,1,out,e)&&out==98&&c.clock==-.25&&!c.complete);TS_ASSERT(sampleSourceScalarCurve481710(c,-1,1,out,e)&&out==100&&c.clock==-1.25&&!c.complete);
 }
 void testCompletionCanClearOnRewind(){Common::String e;float out=777;int32 key=-99;
SourceScalarCurve c;TS_ASSERT(beginSourceScalarCurve4816D0(c,100,e)&&appendSourceScalarCurve4815C0(c,8,key,e));TS_ASSERT(sampleSourceScalarCurve481710(c,4,1,out,e)&&out==108&&c.complete);TS_ASSERT(sampleSourceScalarCurve481710(c,-3.5,1,out,e)&&out==104&&c.clock==.5&&!c.complete);
 }
 void testAppendDoesNotResetClockOrStickyFlagUntilSample(){Common::String e;float out=777;int32 key=-99;
SourceScalarCurve c;TS_ASSERT(beginSourceScalarCurve4816D0(c,100,e)&&appendSourceScalarCurve4815C0(c,8,key,e)&&sampleSourceScalarCurve481710(c,1,1,out,e)&&c.complete);TS_ASSERT(appendSourceScalarCurve4815C0(c,4,key,e)&&key==2&&c.complete&&c.clock==1);TS_ASSERT(valueSourceScalarCurve481630(c,1,out,e)&&out==112&&c.complete);TS_ASSERT(sampleSourceScalarCurve481710(c,0,1,out,e)&&out==108&&!c.complete&&c.clock==1);
 }
 void testRelativeFlagUsesOnlyLowByte(){Common::String e;float out=777;int32 key=-99;
for(uint flag:{0U,1U,2U,255U,256U,257U,0xffffffffU}){SourceScalarCurve c;TS_ASSERT(beginSourceScalarCurve4816D0(c,100,e)&&appendSourceScalarCurve4815C0(c,8,key,e));TS_ASSERT(valueSourceScalarCurve481630(c,flag,out,e)&&out==((flag&255)?108:8));TS_ASSERT(sampleSourceScalarCurve481710(c,.5,flag,out,e)&&out==((flag&255)?104:4));}
 }
 void testSignedZeroAtEmptyAndNegativeClockBoundaries(){Common::String e;float out=777;
SourceScalarCurve c;c.base=-0.f;TS_ASSERT(valueSourceScalarCurve481630(c,1,out,e)&&word(out)==0x80000000U);TS_ASSERT(sampleSourceScalarCurve481710(c,0,1,out,e)&&word(out)==0x80000000U&&c.complete);TS_ASSERT(beginSourceScalarCurve4816D0(c,-0.f,e)&&sampleSourceScalarCurve481710(c,-1.25,1,out,e)&&word(out)==0x80000000U);c.clock=0;TS_ASSERT(sampleSourceScalarCurve481710(c,-.25,1,out,e)&&word(out)==0);
 }
 void testSingleKeyCompletesOnlyOnActualSample(){Common::String e;float out=777;
SourceScalarCurve c;TS_ASSERT(beginSourceScalarCurve4816D0(c,9,e)&&!c.complete);TS_ASSERT(sampleSourceScalarCurve481710(c,0,1,out,e)&&out==9&&c.complete);TS_ASSERT(beginSourceScalarCurve4816D0(c,20,e)&&c.offsets.size()==1&&c.clock==0&&!c.complete&&c.base==20);
 }
 void testOriginalBinary32InterpolationGolden(){Common::String e;float out=777;int32 key=-99;
SourceScalarCurve c;TS_ASSERT(appendSourceScalarCurve4815C0(c,527.5492553710938f,key,e)&&appendSourceScalarCurve4815C0(c,-489.8619384765625f,key,e));TS_ASSERT(sampleSourceScalarCurve481710(c,.25,0,out,e)&&word(out)==0x43ca8ab9U);
 }
 void testCvttOverflowUsesOriginalIntMinSelection(){Common::String e;float out=777;int32 key=-99;
SourceScalarCurve c;TS_ASSERT(beginSourceScalarCurve4816D0(c,10,e)&&appendSourceScalarCurve4815C0(c,8,key,e));c.clock=2147483520.f;TS_ASSERT(sampleSourceScalarCurve481710(c,0,1,out,e)&&out==18&&c.complete);c.clock=2147483648.f;TS_ASSERT(sampleSourceScalarCurve481710(c,0,1,out,e)&&out==10&&!c.complete);c.clock=1e30f;TS_ASSERT(sampleSourceScalarCurve481710(c,0,1,out,e)&&out==10&&!c.complete);
 }
 void testNonfiniteRequestsPreserveStateAndOutputs(){Common::String e;float out=777;int32 key=-99;const float nan=std::numeric_limits<float>::quiet_NaN();const float inf=std::numeric_limits<float>::infinity();
SourceScalarCurve c;TS_ASSERT(beginSourceScalarCurve4816D0(c,17,e));const auto before=c;out=777;key=-99;TS_ASSERT(!beginSourceScalarCurve4816D0(c,nan,e)&&same(c,before));TS_ASSERT(!appendSourceScalarCurve4815C0(c,inf,key,e)&&key==-99&&same(c,before));TS_ASSERT(!sampleSourceScalarCurve481710(c,nan,1,out,e)&&out==777&&same(c,before));
 }
 void testCumulativeOverflowPreservesIndexAndKeys(){Common::String e;int32 key=-99;
SourceScalarCurve c;c.offsets.push_back(std::numeric_limits<float>::max());const auto before=c;key=-99;TS_ASSERT(!appendSourceScalarCurve4815C0(c,std::numeric_limits<float>::max(),key,e)&&key==-99&&same(c,before));
 }
 void testClockOverflowPreservesOutputAndState(){Common::String e;float out=777;
SourceScalarCurve c;c.clock=std::numeric_limits<float>::max();const auto before=c;out=777;TS_ASSERT(!sampleSourceScalarCurve481710(c,std::numeric_limits<float>::max(),0,out,e)&&out==777&&same(c,before));
 }
 void testUnconsumedNonfiniteBaseAndClockAreIgnored(){Common::String e;float out=777;const float nan=std::numeric_limits<float>::quiet_NaN();
SourceScalarCurve c;c.base=nan;c.clock=nan;c.offsets.push_back(2);const auto before=c;out=777;TS_ASSERT(valueSourceScalarCurve481630(c,256,out,e)&&out==2&&same(c,before));out=777;TS_ASSERT(!valueSourceScalarCurve481630(c,1,out,e)&&out==777&&same(c,before));
 }
 void testCapacityRefusesAppendButStillAllowsRead(){Common::String e;float out=777;int32 key=-99;
SourceScalarCurve c;c.offsets.resize(kSourceScalarCurveMaximumKeys);for(float&v:c.offsets)v=0;const auto before=c;key=-99;TS_ASSERT(!appendSourceScalarCurve4815C0(c,1,key,e)&&key==-99&&same(c,before));TS_ASSERT(valueSourceScalarCurve481630(c,0,out,e)&&out==0);
 }
 void testOversizedStateRefusesReadAndSampleButBeginResets(){Common::String e;float out=777;
SourceScalarCurve c;c.offsets.resize(kSourceScalarCurveMaximumKeys+1);for(float&v:c.offsets)v=0;const auto before=c;out=777;TS_ASSERT(!valueSourceScalarCurve481630(c,0,out,e)&&out==777&&same(c,before));TS_ASSERT(!sampleSourceScalarCurve481710(c,0,0,out,e)&&out==777&&same(c,before));TS_ASSERT(beginSourceScalarCurve4816D0(c,3,e)&&c.offsets.size()==1);
 }
 void testTwoSamplesAdvanceTheSameOwnedClockTwice(){Common::String e;float out=777;int32 key=-99;
SourceScalarCurve c;TS_ASSERT(beginSourceScalarCurve4816D0(c,0,e)&&appendSourceScalarCurve4815C0(c,8,key,e));TS_ASSERT(sampleSourceScalarCurve481710(c,.5,1,out,e)&&out==4);TS_ASSERT(sampleSourceScalarCurve481710(c,.5,1,out,e)&&out==8&&c.clock==1);
 }
};
