/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "common/array.h"
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/actorbodypost.h"
class HDActorBodyPostTestSuite:public CxxTest::TestSuite{
 struct Host:Reevengi::HD::ActorBodyPostHost{
  Common::Array<uint> trace;uint fail=99;Reevengi::HD::GameControlWords*globals=nullptr;
  bool step(uint n,Common::String&e){trace.push_back(n);if(n==0&&globals)globals->word34|=2;if(n!=fail)return true;e="reached unbound owner";return false;}
  bool deferred5F68F0(Common::String&e)override{return step(0,e);}bool deltas46FF10(Common::String&e)override{return step(1,e);}
  bool messages475D50(Common::String&e)override{return step(2,e);}bool capture4E52E0(Common::String&e)override{return step(3,e);}
  bool controller1574(Common::String&e)override{return step(4,e);}bool controller1570(Common::String&e)override{return step(5,e);}
 };
public:
 void testSourceControlConstructionAndExactPostGate(){
  using namespace Reevengi::HD;GameControlWords initial;TS_ASSERT_EQUALS(initial.word28|initial.word2C|initial.word30|initial.word34,0U);
  const uint32 flags[]={0,1,2,3,4,0x20,0x100,0x200,0x80000000U,0xffffffffU};
  for(auto a:flags)for(auto b:flags){GameControlWords g;g.word28=g.word2C=0xffffffffU;g.word30=a;g.word34=b;Host h;Common::String e="old";TS_ASSERT(postActorBody5E2D70(g,h,e));TS_ASSERT(e.empty());TS_ASSERT_EQUALS(h.trace.size(),((a|b)&2)?0U:6U);}
 }
 void testEnteredPostFinishesAfterRemovalAndDoesNotRecheckGlobals(){
  using namespace Reevengi::HD;GameControlWords g;Host h;h.globals=&g;Common::String e;
  TS_ASSERT(postActorBody5E2D70(g,h,e));TS_ASSERT_EQUALS(g.word34,2U);TS_ASSERT_EQUALS(h.trace.size(),6U);for(uint i=0;i<6;++i)TS_ASSERT_EQUALS(h.trace[i],i);
  TS_ASSERT(postActorBody5E2D70(g,h,e));TS_ASSERT_EQUALS(h.trace.size(),6U);
 }
 void testReachedMissingOwnerPreservesEarlierIssuedWork(){
  using namespace Reevengi::HD;for(uint fail=0;fail<6;++fail){GameControlWords g;Host h;h.fail=fail;Common::String e;TS_ASSERT(!postActorBody5E2D70(g,h,e));TS_ASSERT(!e.empty());TS_ASSERT_EQUALS(h.trace.size(),fail+1);for(uint i=0;i<=fail;++i)TS_ASSERT_EQUALS(h.trace[i],i);}
 }
};
