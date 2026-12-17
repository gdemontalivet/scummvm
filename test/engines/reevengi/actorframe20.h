/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/actorframe20.h"
class HDActorFrame20TestSuite:public CxxTest::TestSuite{
 struct Host:Reevengi::HD::ActorFrame20Host {
  uint managers=0,lookups=0,joints=0,logic=0,players=0;bool manager=true,player=false;uint32 family=19;
  int32 hp=1;uint32 target=0,primary=1;float units=1;Common::Array<uint>seen;
  Reevengi::HD::GameControlWords*globals=nullptr;
  bool effectManager(bool&p,Common::String&)override{++managers;p=manager;return true;}
  bool effectExists(Reevengi::HD::SourceEffectHandle h,bool&p,Common::String&)override{++lookups;seen.push_back(h.low);p=h.low&1;return true;}
  bool joint50Zero(Math::Vector3d&p,Common::String&)override{++joints;p=Math::Vector3d(11,22,33);return true;}
  bool logic681410(Common::String&)override{++logic;if(globals)globals->word28^=0x10;return true;}
  bool primaryActor(bool&p,int32&h,Common::String&)override{++players;p=player;h=hp;return true;}
  void overlayInputs(uint32&t,uint32&p)const override{t=target;p=primary;}
  uint32 family1460()const override{return family;}
  float units1C()const override{return units;}
 };
public:
 void testSuppressedCallbackReadsNoActorOwners(){
  using namespace Reevengi::HD;for(uint word=0;word<2;++word){GameControlWords g;(word?g.word34:g.word30)=2;ActorRemovalFields removal;removal.effects1610[0].low=2;ActorFrame20Fields f;f.anchorW167C=99;CrowRouteState route;route.flags=2;route.cached=true;uint32 query=0xffffffff;Host h;Common::String e;
   TS_ASSERT(advanceActorFrame20(g,removal,query,f,route,h,e));TS_ASSERT_EQUALS(h.managers+h.joints+h.logic+h.players,0U);TS_ASSERT_EQUALS(query,0xffffffffU);TS_ASSERT_EQUALS(f.anchorW167C,99);TS_ASSERT_EQUALS(route.flags,2);TS_ASSERT(route.cached);}
 }
 void testActualHandleValidationAndSnapshotPrecedeLogic(){
  using namespace Reevengi::HD;GameControlWords g;ActorRemovalFields removal;for(uint i=0;i<4;++i){removal.effects1610[i].low=i;removal.effects1610[i].high=0;}ActorFrame20Fields f;f.anchorW167C=99;CrowRouteState route;route.flags=2;route.cached=true;uint32 q=0x80000002;Host h;Common::String e;
  TS_ASSERT(advanceActorFrame20(g,removal,q,f,route,h,e));TS_ASSERT_EQUALS(h.managers,1U);TS_ASSERT_EQUALS(h.lookups,4U);for(uint i=0;i<4;++i){TS_ASSERT_EQUALS(h.seen[i],i);TS_ASSERT_EQUALS(removal.effects1610[i].low,i&1?i:0xffffffffU);}
  TS_ASSERT_EQUALS(f.anchor1670,Math::Vector3d(11,22,33));TS_ASSERT_EQUALS(f.anchorW167C,0);TS_ASSERT_EQUALS(h.logic,1U);TS_ASSERT_EQUALS(route.flags,0);TS_ASSERT(!route.cached);TS_ASSERT_EQUALS(q,0x80000002U);
 }
 void testNullEffectManagerPreservesHandlesAndRouteLowBitPreservesCache(){
  using namespace Reevengi::HD;GameControlWords g;ActorRemovalFields removal;removal.effects1610[0].low=8;ActorFrame20Fields f;CrowRouteState route;route.flags=1;route.cached=true;uint32 q=0;Host h;h.manager=false;Common::String e;
  TS_ASSERT(advanceActorFrame20(g,removal,q,f,route,h,e));TS_ASSERT_EQUALS(h.lookups,0U);TS_ASSERT_EQUALS(removal.effects1610[0].low,8U);TS_ASSERT(route.cached);TS_ASSERT_EQUALS(route.flags,0);
 }
 void testLogicGlobalChangesAreRereadAndOverlayClampsBothDirections(){
  using namespace Reevengi::HD;GameControlWords g;ActorRemovalFields removal;ActorFrame20Fields f;CrowRouteState route;uint32 q=0x80000002;Host h;h.globals=&g;h.target=1;h.units=20;Common::String e;
  TS_ASSERT(advanceActorFrame20(g,removal,q,f,route,h,e));TS_ASSERT_EQUALS(f.overlay1660,1);TS_ASSERT_EQUALS(f.fade1664,15);TS_ASSERT_EQUALS(f.normalized1668,1);TS_ASSERT_EQUALS(f.active1662,0);
  h.globals=nullptr;h.target=0;TS_ASSERT(advanceActorFrame20(g,removal,q,f,route,h,e));TS_ASSERT_EQUALS(q,2U);TS_ASSERT_EQUALS(f.fade1664,0);TS_ASSERT_EQUALS(f.normalized1668,0);TS_ASSERT_EQUALS(f.active1662,0);
 }
 void testOverlayDecisionAndUnsupportedFamilyDoNotAlterFade(){
  using namespace Reevengi::HD;for(uint condition=0;condition<5;++condition){GameControlWords g;g.word28=0x10;ActorRemovalFields removal;ActorFrame20Fields f;f.fade1664=7;f.normalized1668=.25f;CrowRouteState route;uint32 q=0;Host h;h.family=0;
   if(condition==1)h.target=1;if(condition==2){h.player=true;h.hp=0;}if(condition==3)h.primary=4;if(condition==4)g.word2C=1U<<17;Common::String e;
   TS_ASSERT(advanceActorFrame20(g,removal,q,f,route,h,e));TS_ASSERT_EQUALS(q,condition?0x80000000U:0U);TS_ASSERT_EQUALS(f.fade1664,7);TS_ASSERT_EQUALS(f.normalized1668,.25f);}
 }
};
