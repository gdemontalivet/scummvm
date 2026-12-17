#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/routeactorregistry.h"
using namespace Reevengi::HD;
class RouteActorRegistryTestSuite:public CxxTest::TestSuite {
 RouteActorRegistryEntry actor(uint32 id,uint category,uint slot,byte state=1){
  RouteActorRegistryEntry e;e.identity=id;e.packedCategory=category<<5;e.slot=slot;e.stateLow3=state;return e;
 }
public:
 void testBindingAndRefusalAreAtomic(){
  RouteActorRegistry r;Common::Array<uint32> ids;ids.push_back(99);
  TS_ASSERT(!enumerateRouteActors(r,5,6,~0U,0,true,ids));TS_ASSERT_EQUALS(ids[0],99U);
  TS_ASSERT(!registerRouteActor(r,actor(1,5,0)));r.bound=true;
  TS_ASSERT(enumerateRouteActors(r,5,6,~0U,0,true,ids));TS_ASSERT(ids.empty());
  TS_ASSERT(!registerRouteActor(r,actor(1,10,0)));TS_ASSERT(!registerRouteActor(r,actor(1,5,3)));TS_ASSERT(r.entries.empty());
 }
 void testRegistrationRemovalAndDirection(){
  RouteActorRegistry r;r.bound=true;
  TS_ASSERT(registerRouteActor(r,actor(1,5,1)));TS_ASSERT(registerRouteActor(r,actor(2,5,1)));
  TS_ASSERT(registerRouteActor(r,actor(3,5,0)));TS_ASSERT(!registerRouteActor(r,actor(1,6,2)));
  Common::Array<uint32> ids;TS_ASSERT(enumerateRouteActors(r,5,6,~0U,0,true,ids));
  TS_ASSERT_EQUALS(ids.size(),3U);TS_ASSERT_EQUALS(ids[0],3U);TS_ASSERT_EQUALS(ids[1],1U);TS_ASSERT_EQUALS(ids[2],2U);
  TS_ASSERT(enumerateRouteActors(r,5,6,~0U,0,false,ids));TS_ASSERT_EQUALS(ids[0],3U);TS_ASSERT_EQUALS(ids[1],2U);TS_ASSERT_EQUALS(ids[2],1U);
  TS_ASSERT(removeRouteActor(r,1));TS_ASSERT(!removeRouteActor(r,1));TS_ASSERT(registerRouteActor(r,actor(1,5,1)));
  TS_ASSERT(enumerateRouteActors(r,5,6,~0U,0,true,ids));TS_ASSERT_EQUALS(ids[1],2U);TS_ASSERT_EQUALS(ids[2],1U);
 }
 void testSlotZeroMaskAndCategoryClamping(){
  RouteActorRegistry r;r.bound=true;TS_ASSERT(registerRouteActor(r,actor(1,0,0)));TS_ASSERT(registerRouteActor(r,actor(2,0,1)));TS_ASSERT(registerRouteActor(r,actor(3,9,2)));
  Common::Array<uint32> ids;TS_ASSERT(enumerateRouteActors(r,-3,14,1,0,true,ids));TS_ASSERT_EQUALS(ids.size(),1U);TS_ASSERT_EQUALS(ids[0],1U);
  TS_ASSERT(enumerateRouteActors(r,-3,14,2,0,true,ids));TS_ASSERT_EQUALS(ids.size(),2U);TS_ASSERT_EQUALS(ids[1],2U);
  TS_ASSERT(enumerateRouteActors(r,-3,14,4,0,true,ids));TS_ASSERT_EQUALS(ids.size(),2U);TS_ASSERT_EQUALS(ids[1],3U);
  TS_ASSERT(enumerateRouteActors(r,0,9,0,0,true,ids));TS_ASSERT(ids.empty());TS_ASSERT(enumerateRouteActors(r,8,2,~0U,0,true,ids));TS_ASSERT(ids.empty());
 }
 void testConstructorBypassesStateGateOnlyOnce(){
  RouteActorRegistry r;r.bound=true;TS_ASSERT(registerRouteActor(r,actor(1,5,0,7)));TS_ASSERT(registerRouteActor(r,actor(2,5,1,0)));TS_ASSERT(registerRouteActor(r,actor(3,6,0,2)));TS_ASSERT(registerRouteActor(r,actor(4,6,0,1)));
  Common::Array<uint32> ids;TS_ASSERT(enumerateRouteActors(r,5,6,~0U,0,true,ids));TS_ASSERT_EQUALS(ids.size(),3U);TS_ASSERT_EQUALS(ids[0],1U);TS_ASSERT_EQUALS(ids[1],3U);TS_ASSERT_EQUALS(ids[2],4U);
  TS_ASSERT(enumerateRouteActors(r,5,6,~0U,1,true,ids));TS_ASSERT_EQUALS(ids.size(),3U);TS_ASSERT_EQUALS(ids[0],2U);
 }
 void testStateAndFlagsUpdatePreservePosition(){
  RouteActorRegistry r;r.bound=true;TS_ASSERT(registerRouteActor(r,actor(1,5,1)));auto e=actor(2,5,1,0);TS_ASSERT(registerRouteActor(r,e));
  const RouteActorRegistryEntry *found=nullptr;TS_ASSERT(lookupRouteActor(r,2,found));TS_ASSERT_EQUALS(found->queryFlags,0U);
  e.stateLow3=2;e.queryFlags=0x201;TS_ASSERT(updateRouteActor(r,e));TS_ASSERT(lookupRouteActor(r,2,found));TS_ASSERT_EQUALS(found->queryFlags,0x201U);
  Common::Array<uint32> ids;TS_ASSERT(enumerateRouteActors(r,5,6,~0U,0,true,ids));TS_ASSERT_EQUALS(ids[1],2U);
  e.slot=2;TS_ASSERT(!updateRouteActor(r,e));TS_ASSERT_EQUALS(r.entries[1].slot,1U);
 }
 void testActualNodeCapacity(){
  RouteActorRegistry r;r.bound=true;for(uint n=0;n<64;++n)TS_ASSERT(registerRouteActor(r,actor(n+1,5,0)));
  TS_ASSERT(!registerRouteActor(r,actor(65,5,0)));TS_ASSERT(removeRouteActor(r,32));TS_ASSERT(registerRouteActor(r,actor(65,5,0)));TS_ASSERT_EQUALS(r.entries.back().identity,65U);
 }
 void testSourceHighestSlotRemovalRefitQuirk(){
  RouteActorRegistry r;r.bound=true;TS_ASSERT(registerRouteActor(r,actor(1,5,1)));TS_ASSERT(registerRouteActor(r,actor(2,5,2)));
  TS_ASSERT(removeRouteActor(r,2));TS_ASSERT_EQUALS(r.minimumSlot[5],1);TS_ASSERT_EQUALS(r.maximumSlot[5],0);
  Common::Array<uint32> ids;TS_ASSERT(enumerateRouteActors(r,5,6,~0U,0,true,ids));TS_ASSERT(ids.empty());
  TS_ASSERT(registerRouteActor(r,actor(3,5,2)));TS_ASSERT(enumerateRouteActors(r,5,6,~0U,0,true,ids));TS_ASSERT_EQUALS(ids.size(),2U);TS_ASSERT_EQUALS(ids[0],1U);
 }
};
