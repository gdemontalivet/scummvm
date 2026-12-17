/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/chainlifecycle.h"
class HDChainLifecycleTestSuite:public CxxTest::TestSuite{
 Reevengi::HD::ChainCallbackGraph graph(){
  using namespace Reevengi::HD;ChainCallbackGraph g;g.modelOwner=this;memset(g.animationMap,255,256);
  for(uint i=0;i<4;++i){g.animationMap[20+i]=i;g.parents.push_back(i?int(i-1):-1);g.heads.push_back(-1);g.flags94.push_back(0x80);}
  g.nodes.resize(9);return g;
 }
public:
 void testPriorityTiesUnsignedHeadDirtyAndInvalidRebind(){
  using namespace Reevengi::HD;auto g=graph();const uint32 priority[]={1000,1000,1,0xffffffffU};
  for(uint i=0;i<4;++i){g.nodes[i].priority50=priority[i];TS_ASSERT(registerChainCallback7C37A0(g,i,23,1));}
  // Source pairwise exchanges reverse the two tied1000 entries here.
  const int order[]={2,1,0,3};int at=g.heads[3];for(uint i=0;i<4;++i){TS_ASSERT_EQUALS(at,order[i]);TS_ASSERT_EQUALS(g.nodes[at].rank4C,i);at=g.nodes[at].next;}
  TS_ASSERT_EQUALS(at,-1);for(auto f:g.flags94)TS_ASSERT_EQUALS(f,0x10080U);
  TS_ASSERT_EQUALS(g.model498,0x1000000U);
  g.model498=0;for(auto&f:g.flags94)f=0x80;
  TS_ASSERT(detachChainCallback7C3670(g,1,1)); // Middle: no head side effect, no rank compaction.
  TS_ASSERT_EQUALS(g.model498,0U);TS_ASSERT_EQUALS(g.nodes[0].rank4C,2U);
  TS_ASSERT(!registerChainCallback7C37A0(g,2,300,3)); // Detach first, invalid new selector.
  TS_ASSERT_EQUALS(g.heads[3],0);TS_ASSERT_EQUALS(g.nodes[2].physical,-1);TS_ASSERT_EQUALS(g.nodes[2].rank4C,0xffffffffU);
  TS_ASSERT_EQUALS(g.model498,0U);for(auto f:g.flags94)TS_ASSERT_EQUALS(f,0x80U);
  TS_ASSERT(!detachChainCallback7C3670(g,2,1));
 }
 void testHeadMarkVisitsAncestorsEvenWhenChildWasAlreadyMarked(){
  using namespace Reevengi::HD;auto g=graph();g.flags94[3]|=0x10000;
  TS_ASSERT(registerChainCallback7C37A0(g,0,23,2));for(auto f:g.flags94)TS_ASSERT_EQUALS(f,0x10080U);
 }
 void testActualUnitPriorityOverrideAndEmptyHeadEarlyReturn(){
  using namespace Reevengi::HD;
  for(uint overflow=0;overflow<2;++overflow){
   auto g=graph();ChainUnitLife u;u.root=8;ChainGroupLife group;group.count=8;group.owner4=&u;u.groups.push_back(group);
   for(uint i=0;i<8;++i)TS_ASSERT(registerChainCallback7C37A0(g,i,20+i%4,1));
   g.nodes[8].priority50=overflow?0xffffffffU:1000;
   TS_ASSERT(registerChainUnitRoot7C37A0(u,g,20,1));
   for(uint i=0;i<8;++i)TS_ASSERT_EQUALS(g.nodes[i].priority50,overflow?0U:1001U);
   TS_ASSERT_EQUALS(g.heads[0],overflow?0:8);
  }
  auto g=graph();ChainUnitLife u;u.root=8;ChainGroupLife group;group.count=1;u.groups.push_back(group);
  TS_ASSERT(registerChainCallback7C37A0(g,0,20,1));g.nodes[8].priority50=12;
  TS_ASSERT(registerChainUnitRoot7C37A0(u,g,21,1));TS_ASSERT_EQUALS(g.nodes[0].priority50,1000U);
 }
 void testUnitRemovalStatesProtectionAndRetainedOwners(){
  using namespace Reevengi::HD;
  for(uint low=0;low<8;++low)for(uint protect=0;protect<2;++protect)for(uint model=0;model<4;++model){
   auto g=graph();ChainUnitLife u;u.flags0C=0x80000000U|(protect?0x2000:0)|low;u.parent54=this;u.root=8;
   ChainGroupLife group;group.owner4=&u;group.count=8;group.active18=true;u.groups.push_back(group);
   for(uint n=0;n<9;++n)TS_ASSERT(registerChainCallback7C37A0(g,n,20+n%4,1));
   g.model498=0;for(auto&f:g.flags94)f=0x80;
   const uint32 before=u.flags0C;removeChainUnit7C35A0(u,g,model);
   TS_ASSERT_EQUALS(u.flags0C,protect?before:((low==1||low==2)?(before&~7U)|3:before));
   TS_ASSERT_EQUALS(u.groups[0].active18,bool(protect));TS_ASSERT_EQUALS(u.parent54,this);TS_ASSERT_EQUALS(u.groups[0].owner4,&u);TS_ASSERT_EQUALS(g.modelOwner,this);
   for(auto&n:g.nodes){TS_ASSERT_EQUALS(n.physical>=0,bool(protect));if(!protect){TS_ASSERT_EQUALS(n.rank4C,0xffffffffU);TS_ASSERT_EQUALS(n.previous,-1);TS_ASSERT_EQUALS(n.next,-1);}}
   TS_ASSERT_EQUALS(g.model498,(!protect&&(model==1||model==2))?0x1000000U:0U);
   removeChainUnit7C35A0(u,g,model);TS_ASSERT_EQUALS(u.groups.size(),1U);TS_ASSERT_EQUALS(g.nodes.size(),9U);
  }
 }
};
