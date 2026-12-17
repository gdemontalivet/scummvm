/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/nativeexecution.h"
using namespace Reevengi::HD;
class NativeExecutionTestSuite:public CxxTest::TestSuite {
public:
 struct Actor:NativeExecutionCallbacks {
  CabinNativeLife life;NativeExecutionNode node;Common::Array<uint>&trace;uint id;
  uint64 base=0,extra=0x20;bool ready=true;Actor *removeOther=nullptr,*spawn=nullptr;NativeExecution *manager=nullptr;
  Actor(uint i,Common::Array<uint>&t):node(life,*this),trace(t),id(i){life.flags0C=1;life.present=true;}
  ~Actor()override{trace.push_back(id*100+99);}
  bool phaseMask18(uint64 &v,Common::String&)override{trace.push_back(id*100+18);v=base;return true;}
  bool phaseMask1C(uint64 &v,Common::String&)override{trace.push_back(id*100+28);v=extra;return true;}
  bool load14(Common::String&)override{trace.push_back(id*100+14);life.flags0C|=0x400;return ready;}
  bool update20(float,Common::String &e)override{trace.push_back(id*100+20);if(removeOther)removeOther->life.flags0C=(removeOther->life.flags0C&~7U)|3;
   if(spawn){bool added=false;if(!manager->register753BB0(19,&spawn->node,0,added,e)||!added)return false;spawn=nullptr;}return true;}
  bool remove3C(Common::String&)override{trace.push_back(id*100+60);life.flags0C=(life.flags0C&~7U)|3;return true;}
  bool destroy00(Common::String&)override{trace.push_back(id*100);life.present=false;return true;}
 };
 void testFirstGroupPassLoadsAndUpdatesInSourceBatchOrder(){Common::String e;Common::Array<uint> t;NativeExecution x(64,64);Actor a(1,t),b(2,t);bool r;
  TS_ASSERT(x.register753BB0(19,&a.node,0,r,e)&&r);TS_ASSERT(x.register753BB0(19,&b.node,0,r,e)&&r);t.clear();
  TS_ASSERT(x.updateGroup754730(19,1,0,0,e));TS_ASSERT_EQUALS(t.size(),4U);TS_ASSERT_EQUALS(t[0],114U);TS_ASSERT_EQUALS(t[1],214U);TS_ASSERT_EQUALS(t[2],120U);TS_ASSERT_EQUALS(t[3],220U);TS_ASSERT_EQUALS(a.node.units1C,1.f);TS_ASSERT_EQUALS(x.phase(5).size(),2U);
 }
 void testImmediateAndQueuedRemovalHaveDifferentReachedCallbacks(){for(uint batch=0;batch<2;++batch){Common::String e;Common::Array<uint> t;NativeExecution x(64,64);Actor a(1,t),b(2,t);bool r;a.removeOther=&b;x.group(19).flags28=batch;
  TS_ASSERT(x.register753BB0(19,&a.node,0,r,e));TS_ASSERT(x.register753BB0(19,&b.node,0,r,e));t.clear();TS_ASSERT(x.updateGroup754730(19,1,0,0,e));
  TS_ASSERT_EQUALS(b.life.stateLow3(),batch?3U:4U);TS_ASSERT_EQUALS(t.size(),batch?4U:2U);if(batch)TS_ASSERT_EQUALS(t.back(),220U);
 }}
 void testRemovalUnlinksOnlyOnSecondPassAndThenReleasesThePhase(){Common::String e;Common::Array<uint> t;NativeExecution x(64,64);Actor a(1,t),b(2,t);bool r;
  TS_ASSERT(x.register753BB0(19,&a.node,0,r,e));TS_ASSERT(x.register753BB0(19,&b.node,0,r,e));TS_ASSERT(x.removeGroup754630(19,e));t.clear();
  TS_ASSERT(x.updateGroup754730(19,2,0,0,e));TS_ASSERT_EQUALS(a.life.stateLow3(),4U);TS_ASSERT_EQUALS(x.count754500(19),2U);TS_ASSERT(t.empty());
  TS_ASSERT(x.updateGroup754730(19,2,0,0,e));TS_ASSERT_EQUALS(a.life.executionGroup(),127U);TS_ASSERT(!a.node.linked());TS_ASSERT(!b.node.linked());TS_ASSERT_EQUALS(x.count754500(19),0U);TS_ASSERT(x.phase(5).empty());TS_ASSERT_EQUALS(t[0],100U);TS_ASSERT_EQUALS(t[1],200U);
 }
 void testPauseMasksAndGroupScalePreserveUntouchedActors(){Common::String e;Common::Array<uint> t;NativeExecution x(64,64);Actor a(1,t);bool r;TS_ASSERT(x.register753BB0(19,&a.node,0,r,e));t.clear();x.group(19).scale34=.5f;
  TS_ASSERT(x.updateGroup754730(19,3,0,1,e));TS_ASSERT(t.empty());TS_ASSERT_EQUALS(a.life.stateLow3(),1U);x.allowedD30&=~uint64(0x20);TS_ASSERT(x.updateGroup754730(19,3,1,1,e));TS_ASSERT(t.empty());TS_ASSERT_EQUALS(a.node.units1C,0.f);
  x.allowedD30=~uint64(0);x.group(19).flags28|=2;TS_ASSERT(x.updateGroup754730(19,3,1,1,e));TS_ASSERT(t.empty());x.group(19).flags28&=~2U;TS_ASSERT(x.updateGroup754730(19,3,1,1,e));TS_ASSERT_EQUALS(a.node.units1C,1.5f);TS_ASSERT_EQUALS(t.size(),2U);
 }
 void testNewTailCreatedByUpdateWaitsForTheNextGroupPass(){for(uint batch=0;batch<2;++batch){Common::String e;Common::Array<uint> t;NativeExecution x(64,64);x.group(19).flags28=batch;Actor a(1,t),b(2,t);a.spawn=&b;a.manager=&x;bool r;TS_ASSERT(x.register753BB0(19,&a.node,0,r,e));
  TS_ASSERT(x.updateGroup754730(19,1,0,0,e));TS_ASSERT_EQUALS(b.life.stateLow3(),1U);TS_ASSERT_EQUALS(x.count754500(19),2U);TS_ASSERT(x.updateGroup754730(19,1,0,0,e));TS_ASSERT_EQUALS(b.life.stateLow3(),2U);
 }}
 void testExplicitAndDefaultPhaseMasksKeepSourceHighWord(){Common::String e;Common::Array<uint> t;NativeExecution x(64,64);Actor a(1,t);a.base=uint64(1)<<40;bool r;TS_ASSERT(x.register753BB0(19,&a.node,0,r,e));TS_ASSERT_EQUALS(x.phase(40).size(),1U);TS_ASSERT_EQUALS(x.phase(5).size(),1U);
  t.clear();TS_ASSERT(x.bind754E60(&a.node,uint64(1)<<63,e));TS_ASSERT_EQUALS(t.size(),1U);TS_ASSERT(x.phase(40).empty());TS_ASSERT_EQUALS(x.phase(63).size(),1U);TS_ASSERT_EQUALS(x.phase(5).size(),1U);TS_ASSERT_EQUALS(a.node.mask20,(uint64(1)<<63)|0x20);
 }
 void testMissingLoadOwnerRefusesWithoutInventingUpdate(){Common::String e;Common::Array<uint> t;NativeExecution x(64,64);Actor a(1,t);a.ready=false;bool r;TS_ASSERT(x.register753BB0(19,&a.node,0,r,e));t.clear();TS_ASSERT(!x.updateGroup754730(19,1,0,0,e));TS_ASSERT_EQUALS(t.size(),1U);TS_ASSERT_EQUALS(t[0],114U);TS_ASSERT_EQUALS(a.life.stateLow3(),2U);}
 void testHeapActorSurvivesItsFactoryUntilTheDeletingCallback(){Common::String e;Common::Array<uint> t;NativeExecution x(64,64);bool r;
  {Common::SharedPtr<Actor> actor(new Actor(1,t));Common::SharedPtr<NativeExecutionCallbacks> owner(actor);TS_ASSERT(x.registerOwned753BB0(19,actor->node,owner,0,r,e)&&r);}
  t.clear();TS_ASSERT(x.updateGroup754730(19,1,0,0,e));TS_ASSERT_EQUALS(t.size(),2U);TS_ASSERT_EQUALS(t.back(),120U);
  TS_ASSERT(x.removeGroup754630(19,e));TS_ASSERT(x.updateGroup754730(19,1,0,0,e));TS_ASSERT_EQUALS(t.back(),160U);TS_ASSERT_EQUALS(x.count754500(19),1U);
  TS_ASSERT(x.updateGroup754730(19,1,0,0,e));TS_ASSERT_EQUALS(t[t.size()-2],100U);TS_ASSERT_EQUALS(t.back(),199U);TS_ASSERT_EQUALS(x.count754500(19),0U);TS_ASSERT(x.phase(5).empty());
 }
};
