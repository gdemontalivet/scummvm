/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/lisacurves.h"
#include <limits>
using namespace Reevengi::HD;
class HDLisaCurveBankTestSuite:public CxxTest::TestSuite {
 static LisaActorCall request(LisaActorOperation op,uint axis,float value=0,uint flag=1){
  LisaActorCall r(op);r.a=axis;r.x=value;r.b=flag;
  r.sourceAddress=op==kLisaCurveBegin?0x4816d0:op==kLisaCurveAppend?0x4815c0:op==kLisaCurveValue?0x481630:0x481710;
  return r;
 }
public:
 void testEachActorOwnsIndependentXZYCurvesAndOnlyRequestedAxisAdvances(){
  LisaCurveBank a,b;LisaActorReply out;Common::String e;
  for(uint axis=0;axis<3;++axis){TS_ASSERT(dispatchLisaCurveCall(a,request(kLisaCurveBegin,axis,float(axis*100)),out,e));TS_ASSERT(dispatchLisaCurveCall(a,request(kLisaCurveAppend,axis,float(8+axis)),out,e));}
  TS_ASSERT(dispatchLisaCurveCall(a,request(kLisaCurveSample,2,.5f),out,e));TS_ASSERT_EQUALS(out.x,205.f);
  TS_ASSERT_EQUALS(a.axis[0].clock,0.f);TS_ASSERT_EQUALS(a.axis[1].clock,0.f);TS_ASSERT_EQUALS(a.axis[2].clock,.5f);
  TS_ASSERT(dispatchLisaCurveCall(a,request(kLisaCurveValue,1),out,e));TS_ASSERT_EQUALS(out.x,109.f);TS_ASSERT_EQUALS(a.axis[1].clock,0.f);
  for(uint axis=0;axis<3;++axis)TS_ASSERT(b.axis[axis].offsets.empty());
 }
 void testSourceAddressesAndFiniteAdmissionPreserveBankAndReplyOnRefusal(){
  LisaCurveBank bank;LisaActorReply out;Common::String e;out.a=777;out.x=99;
  TS_ASSERT(dispatchLisaCurveCall(bank,request(kLisaCurveBegin,2,100),out,e));TS_ASSERT_EQUALS(out.a,777U);TS_ASSERT_EQUALS(out.x,99.f);
  for(uint mode=0;mode<4;++mode){auto r=request(kLisaCurveAppend,2,8);if(mode==0)r.a=3;if(mode==1)r.sourceAddress=0;if(mode==2)r.x=std::numeric_limits<float>::infinity();if(mode==3)r.operation=kLisaRandomWord;
   TS_ASSERT(!dispatchLisaCurveCall(bank,r,out,e));TS_ASSERT_EQUALS(bank.axis[2].offsets.size(),1U);TS_ASSERT_EQUALS(bank.axis[2].clock,0.f);TS_ASSERT_EQUALS(out.a,777U);TS_ASSERT_EQUALS(out.x,99.f);
  }
 }
 void testValueDoesNotSampleAndRepeatedSampleCallsAreNotCoalesced(){
  LisaCurveBank bank;LisaActorReply out;Common::String e;
  TS_ASSERT(dispatchLisaCurveCall(bank,request(kLisaCurveBegin,0,100),out,e));TS_ASSERT(dispatchLisaCurveCall(bank,request(kLisaCurveAppend,0,8),out,e));TS_ASSERT_EQUALS(out.a,1U);
  TS_ASSERT(dispatchLisaCurveCall(bank,request(kLisaCurveValue,0,0,0x100),out,e));TS_ASSERT_EQUALS(out.x,8.f);TS_ASSERT_EQUALS(bank.axis[0].clock,0.f);
  TS_ASSERT(dispatchLisaCurveCall(bank,request(kLisaCurveSample,0,.5f),out,e));TS_ASSERT_EQUALS(out.x,104.f);
  TS_ASSERT(dispatchLisaCurveCall(bank,request(kLisaCurveSample,0,.5f),out,e));TS_ASSERT_EQUALS(out.x,108.f);TS_ASSERT_EQUALS(bank.axis[0].clock,1.f);TS_ASSERT(bank.axis[0].complete);
 }
};
