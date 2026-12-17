/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/routeactorquery.h"
#include "engines/reevengi/hd/crowroute.h"
class HDRouteActorQueryTestSuite:public CxxTest::TestSuite {
 Reevengi::HD::RouteActorBox body(float x){
  Reevengi::HD::RouteActorBox b;b.position=Math::Vector3d(x,0,0);b.shapeFlags=2;b.extentX=.25f;b.extentY=b.extentZ=1;return b;
 }
 Reevengi::HD::RouteActorRegistryEntry entry(uint32 id,const Reevengi::HD::RouteActorBox *b,uint category=5,byte state=2){
  Reevengi::HD::RouteActorRegistryEntry e;e.identity=id;e.packedCategory=category<<5;e.stateLow3=state;e.queryFlags=1;e.body=b;return e;
 }
public:
 void testBoundEmptyMissAndUnboundRefusalAreDifferent(){
  using namespace Reevengi::HD;RouteActorRegistry registry;RouteActorQueryResult result;result.hit=true;result.identity=99;result.point=Math::Vector3d(1,2,3);
  TS_ASSERT(!queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT(result.hit);TS_ASSERT_EQUALS(result.identity,99U);
  registry.bound=true;TS_ASSERT(queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT(!result.hit);TS_ASSERT_EQUALS(result.identity,0U);TS_ASSERT_EQUALS(result.point,Math::Vector3d(20,0,0));
 }
 void testActualActorCategoriesFlagsAndMissingReachedBody(){
  using namespace Reevengi::HD;RouteActorRegistry registry;registry.bound=true;auto b=body(4);
  TS_ASSERT(registerRouteActor(registry,entry(1,&b,3)));TS_ASSERT(registerRouteActor(registry,entry(2,&b,4)));
  auto disabled=entry(3,nullptr,5);disabled.queryFlags=0;TS_ASSERT(registerRouteActor(registry,disabled));
  auto active=entry(4,&b,6);TS_ASSERT(registerRouteActor(registry,active));RouteActorQueryResult result;
  TS_ASSERT(queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT(result.hit);TS_ASSERT_EQUALS(result.identity,4U);
  const auto saved=result;active.body=nullptr;TS_ASSERT(updateRouteActor(registry,active));
  TS_ASSERT(!queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT_EQUALS(result.point,saved.point);TS_ASSERT_EQUALS(result.identity,saved.identity);
 }
 void testSourceAccumulatorCanReplaceNearHitWithFartherHit(){
  using namespace Reevengi::HD;RouteActorRegistry registry;registry.bound=true;auto near=body(3),far=body(4);
  TS_ASSERT(registerRouteActor(registry,entry(1,&near)));TS_ASSERT(registerRouteActor(registry,entry(2,&far)));RouteActorQueryResult result;
  TS_ASSERT(queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT(result.hit);TS_ASSERT_EQUALS(result.identity,2U);TS_ASSERT_DELTA(result.point.x(),3.75f,.0001f);
  TS_ASSERT(removeRouteActor(registry,1));TS_ASSERT(registerRouteActor(registry,entry(1,&near)));
  TS_ASSERT(queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT_EQUALS(result.identity,1U);
 }
 void testSubunitFirstHitCanRejectAnEvenNearerHit(){
  using namespace Reevengi::HD;RouteActorRegistry registry;registry.bound=true;auto first=body(.5f),nearer=body(.4f);
  TS_ASSERT(registerRouteActor(registry,entry(1,&first)));TS_ASSERT(registerRouteActor(registry,entry(2,&nearer)));RouteActorQueryResult result;
  TS_ASSERT(queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT(result.hit);TS_ASSERT_EQUALS(result.identity,1U);TS_ASSERT_DELTA(result.point.x(),.25f,.0001f);
 }
 void testInitialTenThousandDistanceGateAndDirectedFaces(){
  using namespace Reevengi::HD;RouteActorRegistry registry;registry.bound=true;auto b=body(12000);TS_ASSERT(registerRouteActor(registry,entry(1,&b)));RouteActorQueryResult result;
  TS_ASSERT(queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20000,0,0),result));TS_ASSERT(!result.hit);TS_ASSERT_EQUALS(result.point,Math::Vector3d(20000,0,0));
  b.position.x()=4;
  TS_ASSERT(queryRouteActors(registry,Math::Vector3d(20,0,0),Math::Vector3d(),result));TS_ASSERT(result.hit);TS_ASSERT_DELTA(result.point.x(),4.25f,.0001f);
 }
 void testNonboxOwnerAndBodyChangesFollowActualLifetime(){
  using namespace Reevengi::HD;RouteActorRegistry registry;registry.bound=true;auto b=body(4);b.shapeFlags=0;TS_ASSERT(registerRouteActor(registry,entry(1,&b)));RouteActorQueryResult result;
  TS_ASSERT(queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT(!result.hit);TS_ASSERT_EQUALS(registry.entries.size(),1U);
  b.shapeFlags=2;TS_ASSERT(queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT(result.hit);
  b.position.z()=10;TS_ASSERT(queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT(!result.hit);
  TS_ASSERT(removeRouteActor(registry,1));TS_ASSERT(queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT(!result.hit);TS_ASSERT(registry.entries.empty());
 }
 void testConstructorFirstStateExceptionReachesGeometryOnlyOnce(){
  using namespace Reevengi::HD;RouteActorRegistry registry;registry.bound=true;auto a=body(4),b=body(5);
  TS_ASSERT(registerRouteActor(registry,entry(1,&a,5,7)));TS_ASSERT(registerRouteActor(registry,entry(2,&b,6,7)));RouteActorQueryResult result;
  TS_ASSERT(queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT_EQUALS(result.identity,1U);
  auto updated=entry(2,&b,6,2);TS_ASSERT(updateRouteActor(registry,updated));TS_ASSERT(queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT_EQUALS(result.identity,2U);
 }
 void testRefusalAfterEarlierHitDoesNotPublishPartialAnswer(){
  using namespace Reevengi::HD;RouteActorRegistry registry;registry.bound=true;auto a=body(4),bad=body(5);bad.extentX=NAN;
  TS_ASSERT(registerRouteActor(registry,entry(1,&a)));TS_ASSERT(registerRouteActor(registry,entry(2,&bad)));RouteActorQueryResult result;result.hit=true;result.identity=99;result.point=Math::Vector3d(91,92,93);
  TS_ASSERT(!queryRouteActors(registry,Math::Vector3d(),Math::Vector3d(20,0,0),result));TS_ASSERT_EQUALS(result.identity,99U);TS_ASSERT_EQUALS(result.point,Math::Vector3d(91,92,93));
 }
 void testSourceRequiredUsesActorOwnerBeforeRaisedRoomRays(){
  using namespace Reevengi::HD;
  class Query:public CrowRouteObstructionQueries {
   const RouteActorRegistry &_registry;
  public:
   uint rays=0,actorsCalled=0;
   Query(const RouteActorRegistry &registry,uint room):CrowRouteObstructionQueries(room,CrowRouteFilter()),_registry(registry){}
   bool actors(const Math::Vector3d &a,const Math::Vector3d &b,bool &blocked)override{++actorsCalled;RouteActorQueryResult result;if(!queryRouteActors(_registry,a,b,result))return false;blocked=result.hit;return true;}
   bool segment(const Math::Vector3d &a,const Math::Vector3d &b,bool &hit,Math::Vector3d &point)override{++rays;TS_ASSERT_EQUALS(a.y(),25);TS_ASSERT_EQUALS(b.y(),25);hit=false;point=b;return true;}
  };
  RouteActorRegistry registry;registry.bound=true;auto b=body(4);TS_ASSERT(registerRouteActor(registry,entry(1,&b)));bool blocked=false;Query normal(registry,0x210);
  TS_ASSERT(normal.required(Math::Vector3d(),Math::Vector3d(20,0,0),blocked));TS_ASSERT(blocked);TS_ASSERT_EQUALS(normal.actorsCalled,1U);TS_ASSERT_EQUALS(normal.rays,0U);
  Query omitted(registry,0x107);TS_ASSERT(omitted.required(Math::Vector3d(),Math::Vector3d(20,0,0),blocked));TS_ASSERT(!blocked);TS_ASSERT_EQUALS(omitted.actorsCalled,0U);TS_ASSERT_EQUALS(omitted.rays,2U);
  b.shapeFlags=0;Query nonbox(registry,0x210);TS_ASSERT(nonbox.required(Math::Vector3d(),Math::Vector3d(20,0,0),blocked));TS_ASSERT(!blocked);TS_ASSERT_EQUALS(nonbox.actorsCalled,2U);TS_ASSERT_EQUALS(nonbox.rays,2U);
 }
};
