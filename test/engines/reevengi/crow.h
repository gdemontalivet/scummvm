#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/crow.h"
class HDCrowRouteQueries : public Reevengi::HD::CrowRouteQueries {
public:
 uint requiredMask=1,segmentMask=0,requiredCalls=0,segmentCalls=0,failAt=~0U;
 Math::Vector3d from,to;
 bool required(const Math::Vector3d &,const Math::Vector3d &,bool &blocked)override{if(requiredCalls==failAt)return false;blocked=(requiredMask>>(requiredCalls++%32))&1;return true;}
 bool segment(const Math::Vector3d &a,const Math::Vector3d &b,bool &hit,Math::Vector3d &point)override{from=a;to=b;hit=(segmentMask>>(segmentCalls++%32))&1;point=a+(b-a)*.25f;return true;}
};
class HDCrowObstructionQueries : public Reevengi::HD::CrowRouteObstructionQueries {
public:
 uint actorMask=0,segmentMask=0,actorCalls=0,segmentCalls=0,failActor=~0U,failSegment=~0U;
 Math::Vector3d actorFrom,actorTo,segmentFrom,segmentTo;
 HDCrowObstructionQueries(uint room,const Reevengi::HD::CrowRouteFilter &filter):CrowRouteObstructionQueries(room,filter) {}
 bool actors(const Math::Vector3d &a,const Math::Vector3d &b,bool &blocked)override{if(actorCalls==failActor)return false;actorFrom=a;actorTo=b;blocked=(actorMask>>(actorCalls++%32))&1;return true;}
 bool segment(const Math::Vector3d &a,const Math::Vector3d &b,bool &hit,Math::Vector3d &point)override{if(segmentCalls==failSegment)return false;segmentFrom=a;segmentTo=b;hit=(segmentMask>>(segmentCalls++%32))&1;point=a+(b-a)*.25f;return true;}
};
class HDCrowTestSuite : public CxxTest::TestSuite {
public:
 void testCrowObstructionChecksActorsBeforeRaisedRoomRays(){
  using namespace Reevengi::HD;CrowRouteFilter filter;const Math::Vector3d from(0,300,0),to(200,300,0);
  for(uint actorMask:{0U,1U,2U}){HDCrowObstructionQueries q(0x112,filter);q.actorMask=actorMask;bool blocked=true;
   TS_ASSERT(q.required(from,to,blocked));TS_ASSERT_EQUALS(blocked,actorMask!=0);TS_ASSERT_EQUALS(q.actorCalls,actorMask==1 ? 1U:2U);TS_ASSERT_EQUALS(q.segmentCalls,actorMask ? 0U:2U);
   if(actorMask!=1){TS_ASSERT_EQUALS(q.actorFrom,to);TS_ASSERT_EQUALS(q.actorTo,from);}
   if(!actorMask){TS_ASSERT_EQUALS(q.segmentFrom,Math::Vector3d(200,325,0));TS_ASSERT_EQUALS(q.segmentTo,Math::Vector3d(0,325,0));}
  }
 }
 void testCrowObstructionRoom107BypassesActorEnumeration(){
  using namespace Reevengi::HD;CrowRouteFilter filter;HDCrowObstructionQueries q(0x107,filter);q.actorMask=3;q.failActor=0;q.segmentMask=2;bool blocked=false;
  TS_ASSERT(q.required(Math::Vector3d(0,300,0),Math::Vector3d(200,300,0),blocked));TS_ASSERT(blocked);TS_ASSERT_EQUALS(q.actorCalls,0U);TS_ASSERT_EQUALS(q.segmentCalls,2U);
 }
 void testCrowObstructionRayRangeAndFailedBackendPreserveResult(){
  using namespace Reevengi::HD;CrowRouteFilter filter;filter.limited=true;
  for(float range:{49.9f,50.f}){filter.range=range;HDCrowObstructionQueries q(0x112,filter);q.segmentMask=3;bool blocked=false;
   TS_ASSERT(q.required(Math::Vector3d(0,300,0),Math::Vector3d(200,300,0),blocked));TS_ASSERT_EQUALS(blocked,range==50);TS_ASSERT_EQUALS(q.segmentCalls,range==50 ? 1U:2U);
  }
  HDCrowObstructionQueries q(0x112,filter);q.failSegment=1;bool blocked=true;
  TS_ASSERT(!q.required(Math::Vector3d(0,300,0),Math::Vector3d(200,300,0),blocked));TS_ASSERT(blocked);TS_ASSERT_EQUALS(q.actorCalls,2U);TS_ASSERT_EQUALS(q.segmentCalls,1U);
 }
 void testCrowRouteTriangleRetainsDirectedFaceAndEdgeOutputs(){
  using namespace Reevengi::HD;const Math::Vector3d a(-100,0,-100),b(100,0,-100),c(0,0,100),from(0,-100,0),to(0,100,0);Math::Vector3d out(13,17,19);bool hit=false;
  TS_ASSERT(intersectCrowRouteTriangle(a,b,c,from,to,hit,out));TS_ASSERT(hit);TS_ASSERT_EQUALS(out,Math::Vector3d());
  out=Math::Vector3d(13,17,19);TS_ASSERT(intersectCrowRouteTriangle(c,b,a,from,to,hit,out));TS_ASSERT(!hit);TS_ASSERT_EQUALS(out,to);
  out=Math::Vector3d(13,17,19);TS_ASSERT(intersectCrowRouteTriangle(a,b,c,Math::Vector3d(0,-100,0),Math::Vector3d(0,-50,0),hit,out));TS_ASSERT(!hit);TS_ASSERT_EQUALS(out,Math::Vector3d(13,17,19));
 }
 void testCrowRouteTrianglePreservesOriginalCoplanarAndDegenerateHits(){
  using namespace Reevengi::HD;const Math::Vector3d a(-100,0,-100),b(100,0,-100),c(0,0,100),point(-101,0,-101);Math::Vector3d out(13,17,19);bool hit=false;
  TS_ASSERT(intersectCrowRouteTriangle(a,b,c,point,point,hit,out));TS_ASSERT(hit);TS_ASSERT_EQUALS(out,point);
  const Math::Vector3d from(0,-100,0),to(0,100,0);TS_ASSERT(intersectCrowRouteTriangle(a,a,a,from,to,hit,out));TS_ASSERT(hit);TS_ASSERT_EQUALS(out,to);
  out=Math::Vector3d(13,17,19);hit=true;TS_ASSERT(!intersectCrowRouteTriangle(Math::Vector3d(100001,0,0),b,c,from,to,hit,out));TS_ASSERT(hit);TS_ASSERT_EQUALS(out,Math::Vector3d(13,17,19));
 }
 static Reevengi::HD::RouteGraph crowGraph(){
  Reevengi::HD::RouteGraph g;g.points.resize(3);g.points[0].position=Math::Vector3d(0,300,0);g.points[1].position=Math::Vector3d(100,450,0);g.points[2].position=Math::Vector3d(200,700,0);
  for(int from=0;from<3;++from)for(int to=0;to<3;++to)g.next.push_back(from==to ? from:(from+1)%3);return g;
 }
 void testCachedActorRouteInitialArrivalAdvancesAndKeepsSourceHeight(){
  using namespace Reevengi::HD;auto g=crowGraph();CrowRouteState s;s.enabled=false;HDCrowRouteQueries q;Math::Vector3d out;
  TS_ASSERT(selectCachedActorRoute(&g,0x117,Math::Vector3d(0,320,0),g.points[2].position,q,s,out));TS_ASSERT_EQUALS(s.start,0);TS_ASSERT_EQUALS(s.current,1);TS_ASSERT_EQUALS(s.destination,2);TS_ASSERT_EQUALS(s.flags,19);TS_ASSERT(!s.cached);TS_ASSERT(!s.enabled);TS_ASSERT_EQUALS(out,g.points[1].position);TS_ASSERT_EQUALS(q.requiredCalls,1U);TS_ASSERT_EQUALS(q.segmentCalls,0U);
 }
 void testCachedActorRouteRetainsStartUntilBit10IsCleared(){
  using namespace Reevengi::HD;auto g=crowGraph();CrowRouteState s;s.flags=16;s.start=0;HDCrowRouteQueries q;Math::Vector3d out;
  TS_ASSERT(selectCachedActorRoute(&g,0x117,g.points[2].position,g.points[2].position,q,s,out));TS_ASSERT_EQUALS(s.start,0);TS_ASSERT_EQUALS(s.current,1);TS_ASSERT_EQUALS(q.requiredCalls,2U);
  s.flags&=~16;q.requiredCalls=0;TS_ASSERT(selectCachedActorRoute(&g,0x117,g.points[2].position,g.points[2].position,q,s,out));TS_ASSERT_EQUALS(s.start,2);TS_ASSERT_EQUALS(s.current,2);TS_ASSERT_EQUALS(q.requiredCalls,1U);
 }
 void testCachedActorRouteArrivalIsStrict25AndPlanar(){
  using namespace Reevengi::HD;auto g=crowGraph();
  for(float x:{24.999f,25.f,25.001f}){CrowRouteState s;s.flags=16;s.start=0;HDCrowRouteQueries q;q.requiredMask=~0U;Math::Vector3d out;
   TS_ASSERT(selectCachedActorRoute(&g,0x117,Math::Vector3d(x,10000,0),g.points[2].position,q,s,out));TS_ASSERT_EQUALS(s.current,x<25 ? 1:0);TS_ASSERT_EQUALS(q.requiredCalls,x<25 ? 1U:2U);
  }
 }
 void testCachedActorRouteRetargetsDestinationAndPreservesOtherCacheByte(){
  using namespace Reevengi::HD;auto g=crowGraph();CrowRouteState s;s.flags=16;s.start=0;s.cached=true;HDCrowRouteQueries q;Math::Vector3d out;
  TS_ASSERT(selectCachedActorRoute(&g,0x117,g.points[0].position,g.points[2].position,q,s,out));TS_ASSERT_EQUALS(s.destination,2);TS_ASSERT(s.cached);
  q.requiredCalls=0;TS_ASSERT(selectCachedActorRoute(&g,0x117,g.points[0].position,g.points[0].position,q,s,out));TS_ASSERT_EQUALS(s.destination,0);TS_ASSERT_EQUALS(s.current,0);TS_ASSERT(s.cached);
 }
 void testCachedActorRouteAbsentAndEmptyGraphsHaveDifferentQueries(){
  using namespace Reevengi::HD;RouteGraph g;const Math::Vector3d target(30,40,50);Math::Vector3d out;HDCrowRouteQueries q;CrowRouteState s;s.cached=true;
  TS_ASSERT(selectCachedActorRoute(nullptr,0x210,Math::Vector3d(),target,q,s,out));TS_ASSERT_EQUALS(q.requiredCalls,0U);TS_ASSERT_EQUALS(s.flags,4);TS_ASSERT(!s.cached);TS_ASSERT_EQUALS(out,target);
  s=CrowRouteState();TS_ASSERT(selectCachedActorRoute(&g,0x210,Math::Vector3d(),target,q,s,out));TS_ASSERT_EQUALS(q.requiredCalls,1U);TS_ASSERT_EQUALS(s.flags,23);TS_ASSERT_EQUALS(s.start,-1);TS_ASSERT_EQUALS(s.destination,-1);TS_ASSERT_EQUALS(out,target);
 }
 void testCachedActorRoutePublishesDestinationOnlyAfterNearestQueries(){
  using namespace Reevengi::HD;auto g=crowGraph();CrowRouteState s;s.destination=27;
  class Observing : public HDCrowRouteQueries {public:CrowRouteState *state;Common::Array<int> current,destination;Common::Array<byte> flags;
   bool required(const Math::Vector3d &a,const Math::Vector3d &b,bool &blocked)override{current.push_back(state->current);destination.push_back(state->destination);flags.push_back(state->flags);return HDCrowRouteQueries::required(a,b,blocked);}
  } q;q.state=&s;Math::Vector3d out;
  TS_ASSERT(selectCachedActorRoute(&g,0x210,g.points[0].position,g.points[2].position,q,s,out));TS_ASSERT_EQUALS(q.requiredCalls,3U);TS_ASSERT_EQUALS(q.current[0],-1);TS_ASSERT_EQUALS(q.current[1],-1);TS_ASSERT_EQUALS(q.current[2],0);TS_ASSERT_EQUALS(q.destination[2],27);TS_ASSERT_EQUALS(q.flags[0],0);TS_ASSERT_EQUALS(q.flags[1],19);TS_ASSERT_EQUALS(s.destination,2);
 }
 void testCachedActorRouteRefusalRestoresStateAndOutput(){
  using namespace Reevengi::HD;auto g=crowGraph();CrowRouteState s;s.destination=27;HDCrowRouteQueries q;q.failAt=2;Math::Vector3d out(1,2,3);
  TS_ASSERT(!selectCachedActorRoute(&g,0x210,g.points[0].position,g.points[2].position,q,s,out));TS_ASSERT_EQUALS(s.flags,0);TS_ASSERT_EQUALS(s.start,-1);TS_ASSERT_EQUALS(s.current,-1);TS_ASSERT_EQUALS(s.destination,27);TS_ASSERT_EQUALS(out,Math::Vector3d(1,2,3));
  g.next[0]=127;q.requiredCalls=0;TS_ASSERT(!selectCachedActorRoute(&g,0x210,g.points[0].position,g.points[2].position,q,s,out));TS_ASSERT_EQUALS(q.requiredCalls,0U);
 }
 void testCrowRouteBeginsWithSourceHopAndPreservesAltitude(){
  using namespace Reevengi::HD;auto g=crowGraph();CrowRouteState s;CrowRouteFilter f;HDCrowRouteQueries q;Math::Vector3d out;
  TS_ASSERT(selectCrowRoute(g,0x117,Math::Vector3d(0,320,0),g.points[2].position,f,q,s,out));TS_ASSERT_EQUALS(out,g.points[1].position);TS_ASSERT_EQUALS(s.start,0);TS_ASSERT_EQUALS(s.current,1);TS_ASSERT_EQUALS(s.destination,2);TS_ASSERT(s.cached);TS_ASSERT_EQUALS(s.flags,3);TS_ASSERT_EQUALS(q.requiredCalls,2U);
  q.requiredCalls=0;TS_ASSERT(selectCrowRoute(g,0x117,Math::Vector3d(100,100,0),g.points[0].position,f,q,s,out));TS_ASSERT_EQUALS(s.destination,2);TS_ASSERT_EQUALS(s.current,2);TS_ASSERT_EQUALS(out.y(),700.f);TS_ASSERT_EQUALS(q.segmentCalls,2U);TS_ASSERT_EQUALS(q.from.y(),475.f);TS_ASSERT_EQUALS(q.to.y(),125.f);
 }
 void testCrowRouteArrivalThresholdsAreStrictAndPlanar(){
  using namespace Reevengi::HD;auto g=crowGraph();CrowRouteFilter f;
  for(float x:{49.999f,50.f,100.f}){CrowRouteState s;s.cached=true;s.current=0;s.destination=2;HDCrowRouteQueries q;q.requiredMask=~0U;Math::Vector3d out;
   TS_ASSERT(selectCrowRoute(g,0x117,Math::Vector3d(x,10000,0),g.points[2].position,f,q,s,out));TS_ASSERT_EQUALS(s.current,x<50 ? 1:0);TS_ASSERT_EQUALS(q.requiredCalls,x==50 ? 2U:1U);TS_ASSERT_EQUALS(out.y(),x<50 ? 450.f:300.f);
  }
 }
 void testCrowRouteSegmentDistanceGateIncludesEquality(){
  using namespace Reevengi::HD;auto g=crowGraph();
  for(float range:{49.9f,50.f}){CrowRouteState s;s.cached=true;s.current=0;s.destination=2;CrowRouteFilter f;f.limited=true;f.range=range;HDCrowRouteQueries q;q.segmentMask=3;Math::Vector3d out;
   TS_ASSERT(selectCrowRoute(g,0x117,Math::Vector3d(-200,300,0),g.points[2].position,f,q,s,out));TS_ASSERT_EQUALS(s.current,range==50 ? 1:0);TS_ASSERT_EQUALS(q.segmentCalls,range==50 ? 1U:2U);TS_ASSERT_EQUALS(q.requiredCalls,range==50 ? 2U:1U);
  }
 }
 void testCrowRouteNearestIsStableAndUsesThreeDimensions(){
  using namespace Reevengi::HD;auto g=crowGraph();g.points[0].position=Math::Vector3d(-100,0,0);g.points[1].position=Math::Vector3d(100,0,0);g.points[2].position=Math::Vector3d(0,1000,0);CrowRouteState s;CrowRouteFilter f;HDCrowRouteQueries q;q.requiredMask=~0U;Math::Vector3d out;
  TS_ASSERT(selectCrowRoute(g,0x117,Math::Vector3d(),Math::Vector3d(0,999,0),f,q,s,out));TS_ASSERT_EQUALS(s.start,0);TS_ASSERT_EQUALS(s.destination,2);TS_ASSERT_EQUALS(s.current,0);TS_ASSERT_EQUALS(q.requiredCalls,2U);
  s=CrowRouteState();q.requiredCalls=0;TS_ASSERT(selectCrowRoute(g,0x112,Math::Vector3d(),Math::Vector3d(0,999,0),f,q,s,out));TS_ASSERT_EQUALS(s.start,0);TS_ASSERT_EQUALS(q.requiredCalls,8U);
 }
 void testCrowDirectTargetClearsCacheButRetainsIndices(){
  using namespace Reevengi::HD;auto g=crowGraph();CrowRouteState s;s.cached=true;s.current=1;s.destination=2;s.start=0;s.flags=3;CrowRouteFilter f;HDCrowRouteQueries q;q.requiredMask=0;Math::Vector3d target(5,400,7),out;
  TS_ASSERT(selectCrowRoute(g,0x117,Math::Vector3d(),target,f,q,s,out));TS_ASSERT_EQUALS(out,target);TS_ASSERT(!s.cached);TS_ASSERT_EQUALS(s.current,1);TS_ASSERT_EQUALS(s.flags,7);
  s.enabled=false;q.requiredCalls=0;TS_ASSERT(selectCrowRoute(g,0x117,Math::Vector3d(),target,f,q,s,out));TS_ASSERT_EQUALS(q.requiredCalls,0U);
 }
 void testCrowRouteFailureConservesStateAndPresentation(){
  using namespace Reevengi::HD;auto g=crowGraph();CrowRouteState s;CrowRouteFilter f;HDCrowRouteQueries q;q.failAt=1;Math::Vector3d out(1,2,3);
  TS_ASSERT(!selectCrowRoute(g,0x117,Math::Vector3d(),g.points[2].position,f,q,s,out));TS_ASSERT_EQUALS(s.current,-1);TS_ASSERT_EQUALS(s.flags,0);TS_ASSERT(!s.cached);TS_ASSERT_EQUALS(out,Math::Vector3d(1,2,3));
  q.failAt=~0U;q.requiredCalls=0;g.next[0]=127;TS_ASSERT(!selectCrowRoute(g,0x117,Math::Vector3d(),g.points[2].position,f,q,s,out));TS_ASSERT_EQUALS(q.requiredCalls,0U);
  g=crowGraph();CrowBird bird;bird.actor.position=Math::Vector3d(0,300,0);EnemyModel missing;
  TS_ASSERT(!advanceCrowRoutedPresentation(bird,missing,g,q,f,0x117,true,g.points[2].position,Math::Vector3d(200,800,0),0,0,Math::Vector3d(),1));TS_ASSERT(!bird.routing.cached);TS_ASSERT(!bird.height.galleryLow);TS_ASSERT_EQUALS(bird.actor.position,Math::Vector3d(0,300,0));
  q.requiredCalls=0;TS_ASSERT(advanceCrowRoutedPresentation(bird,missing,g,q,f,0x117,true,g.points[2].position,Math::Vector3d(),0,0,Math::Vector3d(),0));TS_ASSERT_EQUALS(q.requiredCalls,0U);
 }
 void testOriginalCrowCommonMeshRemainsVisibleAcrossVariantChanges(){
  using namespace Reevengi::HD;TS_ASSERT_EQUALS(crowVisibleParts(1),uint64(3));TS_ASSERT_EQUALS(crowVisibleParts(2),uint64(5));TS_ASSERT_EQUALS(crowVisibleParts(0),uint64(0));TS_ASSERT_EQUALS(crowVisibleParts(64),uint64(0));
 }
 void testOriginalStairHallHeightAreaPriority(){
  using namespace Reevengi::HD;CrowHeightState s;float height=0;
  TS_ASSERT(resolveCrowHeight(s,0x112,Math::Vector3d(-200,300,250),false,150,400,0,height));TS_ASSERT_EQUALS(height,150.f);TS_ASSERT(!crowHeightNeedsFloor(0x112,Math::Vector3d(-200,300,250)));
  TS_ASSERT(resolveCrowHeight(s,0x112,Math::Vector3d(100,300,-600),false,150,400,0,height));TS_ASSERT_EQUALS(height,650.f);TS_ASSERT(!crowHeightNeedsFloor(0x112,Math::Vector3d(100,300,-600)));
  TS_ASSERT(resolveCrowHeight(s,0x112,Math::Vector3d(-50,300,-150),false,150,400,0,height));TS_ASSERT_EQUALS(height,210.f);
 }
 void testOriginalStairHallFloorClampAndMissSentinel(){
  using namespace Reevengi::HD;CrowHeightState s;const Math::Vector3d point(-100,300,-600);float height=0;
  TS_ASSERT(crowHeightNeedsFloor(0x112,point));TS_ASSERT(resolveCrowHeight(s,0x112,point,false,150,600,200,height));TS_ASSERT_EQUALS(height,550.f);
  TS_ASSERT(resolveCrowHeight(s,0x112,point,false,150,600,500,height));TS_ASSERT_EQUALS(height,750.f);
  TS_ASSERT(resolveCrowHeight(s,0x112,point,false,150,600,-10000,height));TS_ASSERT_EQUALS(height,550.f);
  TS_ASSERT(resolveCrowHeight(s,0x112,Math::Vector3d(1000,0,-1000),false,150,600,0,height));TS_ASSERT_EQUALS(height,250.f);
 }
 void testGalleryHeightLatchesOpenedWallAndIncludesQuadEdges(){
  using namespace Reevengi::HD;CrowHeightState s;float height=0;
  TS_ASSERT(resolveCrowHeight(s,0x117,Math::Vector3d(-600,300,100),false,150,400,0,height));TS_ASSERT_EQUALS(height,400.f);TS_ASSERT(!s.galleryLow);
  TS_ASSERT(resolveCrowHeight(s,0x117,Math::Vector3d(0,300,0),true,150,400,0,height));TS_ASSERT_EQUALS(height,400.f);TS_ASSERT(s.galleryLow);
  TS_ASSERT(resolveCrowHeight(s,0x117,Math::Vector3d(-750,300,35),false,150,400,0,height));TS_ASSERT_EQUALS(height,225.f);
  TS_ASSERT(resolveCrowHeight(s,0x117,Math::Vector3d(-500,300,225),false,150,400,0,height));TS_ASSERT_EQUALS(height,225.f);
  TS_ASSERT(resolveCrowHeight(s,0x117,Math::Vector3d(-750.001f,300,35),false,150,400,0,height));TS_ASSERT_EQUALS(height,400.f);
 }
 void testOtherCrowRoomsPreserveResolvedHeight(){
  using namespace Reevengi::HD;CrowHeightState s;float height=0;
  TS_ASSERT(resolveCrowHeight(s,0x302,Math::Vector3d(-600,300,100),true,150,371,0,height));TS_ASSERT_EQUALS(height,371.f);TS_ASSERT(!s.galleryLow);
  TS_ASSERT(resolveCrowHeight(s,0x312,Math::Vector3d(-600,300,100),true,150,371,0,height));TS_ASSERT_EQUALS(height,371.f);
 }
 void testCrowRouteJointAndOffsetComposition(){
  using namespace Reevengi::HD;Math::Vector3d target(1,2,3);const Math::Vector3d route(100,50,-20),feet(5,0,10),joint(7,90,9),offset(20,150,-20);
  TS_ASSERT(composeCrowTarget(route,feet,joint,offset,target));TS_ASSERT_EQUALS(target,Math::Vector3d(122,290,-41));
  CrowHeightState s;TS_ASSERT(resolveCrowFlightTarget(s,0x117,Math::Vector3d(-600,300,100),true,route,feet,joint,offset,0,target));TS_ASSERT_EQUALS(target,Math::Vector3d(122,225,-41));TS_ASSERT(s.galleryLow);
 }
 void testCrowTargetRefusalPreservesHeightLatchAndOutput(){
  using namespace Reevengi::HD;CrowHeightState s;float height=999;
  TS_ASSERT(!resolveCrowHeight(s,0x112,Math::Vector3d(-100,300,-600),false,150,600,-10001,height));TS_ASSERT_EQUALS(height,999.f);
  Math::Vector3d target(1,2,3);TS_ASSERT(!resolveCrowFlightTarget(s,0x117,Math::Vector3d(-600,300,100),true,Math::Vector3d(100001,0,0),Math::Vector3d(),Math::Vector3d(),Math::Vector3d(0,150,0),0,target));TS_ASSERT_EQUALS(target,Math::Vector3d(1,2,3));TS_ASSERT(!s.galleryLow);
  CrowBird bird;bird.lift.phase=4;bird.actor.position=Math::Vector3d(-600,300,100);bird.flight.targetOffset=Math::Vector3d(0,150,0);EnemyModel model;
  TS_ASSERT(!advanceCrowTargetPresentation(bird,model,0x117,true,Math::Vector3d(),Math::Vector3d(),Math::Vector3d(0,100,0),0,0,Math::Vector3d(),1));TS_ASSERT(!bird.height.galleryLow);TS_ASSERT_EQUALS(bird.actor.position,Math::Vector3d(-600,300,100));
 }
 void testGalleryFlightStartsRecoveryForDistantTargetBehindTurnLimit(){
  using namespace Reevengi::HD;CrowFlightControl c;c.entered=true;CrowFlight f;f.speed=8;Math::Vector3d p(0,200,0);float yaw=0;CrowFlightStep step;
  TS_ASSERT(advanceCrowGalleryFlight(c,f,p,yaw,Math::Vector3d(300,180,0),0,Math::Vector3d(),1,step));TS_ASSERT_EQUALS(c.recovery,15.f);TS_ASSERT_EQUALS(yaw,0.f);TS_ASSERT_EQUALS(step.playback,1.f);TS_ASSERT_EQUALS(step.blendFrames,2.f);TS_ASSERT_EQUALS(step.motion,4U);TS_ASSERT_EQUALS(step.flags,1U);
 }
 void testGalleryFlightRecoveryExitsWhenHeadingAligns(){
  using namespace Reevengi::HD;CrowFlightControl c;c.entered=true;c.recovery=15;CrowFlight f;Math::Vector3d p(0,200,0);float yaw=0;CrowFlightStep step;
  TS_ASSERT(advanceCrowGalleryFlight(c,f,p,yaw,Math::Vector3d(10,180,200),0,Math::Vector3d(),1,step));TS_ASSERT_EQUALS(c.recovery,0.f);TS_ASSERT_EQUALS(step.playback,1.2999999523f);TS_ASSERT(yaw>0);
  c.recovery=1;TS_ASSERT(advanceCrowGalleryFlight(c,f,p,yaw,Math::Vector3d(200,180,100),0,Math::Vector3d(),3,step));TS_ASSERT_EQUALS(c.recovery,0.f);
 }
 void testGalleryFlightEntryAndRefusalConserveControl(){
  using namespace Reevengi::HD;CrowFlightControl c;c.recovery=15;CrowFlight f;Math::Vector3d p(0,200,0);float yaw=0;CrowFlightStep step;
  TS_ASSERT(advanceCrowGalleryFlight(c,f,p,yaw,Math::Vector3d(80,180,-20),0,Math::Vector3d(),1,step));TS_ASSERT(c.entered);TS_ASSERT_EQUALS(c.recovery,0.f);TS_ASSERT_EQUALS(yaw,0.f);
  const auto before=p;const float speed=f.speed;TS_ASSERT(!advanceCrowGalleryFlight(c,f,p,yaw,Math::Vector3d(100001,0,0),0,Math::Vector3d(),1,step));TS_ASSERT_EQUALS(p,before);TS_ASSERT_EQUALS(f.speed,speed);
  c.entered=false;TS_ASSERT(advanceCrowGalleryFlight(c,f,p,yaw,Math::Vector3d(),0,Math::Vector3d(),0,step));TS_ASSERT(!c.entered);TS_ASSERT_EQUALS(p,before);
 }
 void testMotionBlendDurationIsSeparateFromPlayback(){
  using namespace Reevengi::HD;TS_ASSERT_EQUALS(crowMotionPlayback(0x18),1.f);TS_ASSERT_EQUALS(crowMotionPlayback(0x10),1.f);TS_ASSERT_EQUALS(crowMotionPlayback(1),1.f);TS_ASSERT_EQUALS(crowMotionPlayback(0x40),-1.f);
  CrowBird b;b.lift.phase=4;b.actor.motion=16;b.actor.position=Math::Vector3d(0,200,0);b.flightControl.entered=true;b.flightControl.recovery=15;EnemyModel model;model.motions.resize(17);for(auto &clip:model.motions)clip.frames=100;
  TS_ASSERT(advanceCrowGalleryPresentation(b,model,Math::Vector3d(200,180,200),0,Math::Vector3d(),1));TS_ASSERT_EQUALS(b.actor.motion,4U);TS_ASSERT_EQUALS(b.actor.frame,0.f);TS_ASSERT_EQUALS(b.playback,1.f);TS_ASSERT_EQUALS(b.blendFrames,2.f);
  TS_ASSERT(advanceCrowGalleryPresentation(b,model,Math::Vector3d(200,180,200),0,Math::Vector3d(),1));TS_ASSERT_EQUALS(b.playback,1.2999999523f);TS_ASSERT_EQUALS(b.actor.frame,1.2999999523f);
 }
 void testOriginalLiftDelayClipsAndFlightSeed(){
  using namespace Reevengi::HD;CrowLift lift;CrowFlight flight;CrowLiftStep step;
  TS_ASSERT(advanceCrowLift(lift,flight,3,3,false,255,0,step));TS_ASSERT_EQUALS(lift.phase,1U);TS_ASSERT_EQUALS(lift.delay,7.f);TS_ASSERT(step.advancePrevious);TS_ASSERT(!step.requestFlap);TS_ASSERT_EQUALS(flight.contactCooldown,30.f);
  TS_ASSERT(advanceCrowLift(lift,flight,3,3,false,14,0,step));TS_ASSERT_EQUALS(lift.delay,4.f);
  TS_ASSERT(advanceCrowLift(lift,flight,3,3,false,14,0,step));TS_ASSERT_EQUALS(lift.delay,1.f);
  TS_ASSERT(advanceCrowLift(lift,flight,3,1,false,14,0,step));TS_ASSERT_EQUALS(lift.phase,2U);TS_ASSERT(step.requestFlap);TS_ASSERT_EQUALS(flight.contactCooldown,44.f);
  TS_ASSERT(advanceCrowLift(lift,flight,3,1,true,0,0,step));TS_ASSERT_EQUALS(lift.phase,3U);TS_ASSERT_EQUALS(step.part,1U);TS_ASSERT_EQUALS(step.motion,5U);TS_ASSERT_EQUALS(step.flags,16U);TS_ASSERT_EQUALS(step.blendFrames,3.f);
  TS_ASSERT(advanceCrowLift(lift,flight,3,1,true,0,255,step));TS_ASSERT_EQUALS(lift.phase,4U);TS_ASSERT_EQUALS(step.motion,16U);TS_ASSERT(step.startedFlight);TS_ASSERT_EQUALS(step.randomDraws,2U);TS_ASSERT_EQUALS(flight.speed,8.f);TS_ASSERT_DELTA(flight.vertical,1.1f,.000001f);
 }
 void testLiftPresentationUsesActualClipCompletionAndConditionalRandomDraw(){
  using namespace Reevengi::HD;CrowBird bird;CampaignRandom rng,expected;TS_ASSERT(initializeCrowIdle(1,rng,bird.idle,&bird.flight));expected=rng;
  EnemyModel model;model.motions.resize(17);for(auto &clip:model.motions)clip.frames=3;
  uint flaps=0;bool flap=false,started=false;
  for(uint i=0;i<8;++i){TS_ASSERT(advanceCrowLiftPresentation(bird,model,1,rng,flap,started));flaps+=flap;if(i==2){TS_ASSERT_EQUALS(bird.actor.motion,5U);TS_ASSERT_EQUALS(bird.actor.frame,0.f);TS_ASSERT_EQUALS(bird.part,1U);}if(i<7)TS_ASSERT(!started);}
  TS_ASSERT(started);TS_ASSERT_EQUALS(flaps,1U);TS_ASSERT_EQUALS(bird.actor.motion,16U);TS_ASSERT_EQUALS(bird.lift.phase,4U);
  for(uint i=0;i<9;++i)expected.nextByte();for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(rng.words[i],expected.words[i]);
  TS_ASSERT(advanceCrowLiftPresentation(bird,model,1,rng,flap,started));TS_ASSERT(!flap);TS_ASSERT(!started);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(rng.words[i],expected.words[i]);
 }
 void testRepeatedLiftAndInvalidMotionPreserveOwnershipAndRandomness(){
  using namespace Reevengi::HD;CrowLift lift;lift.flown=true;CrowFlight flight;CrowLiftStep step;TS_ASSERT(advanceCrowLift(lift,flight,1,3,false,0,0,step));TS_ASSERT(!step.requestFlap);
  CrowBird bird;CampaignRandom rng;TS_ASSERT(initializeCrowIdle(1,rng,bird.idle,&bird.flight));const CampaignRandom before=rng;EnemyModel model;model.motions.resize(17);for(auto &clip:model.motions)clip.frames=3;model.motions[16].frames=0;bool flap=false,started=false;
  TS_ASSERT(!advanceCrowLiftPresentation(bird,model,1,rng,flap,started));TS_ASSERT_EQUALS(bird.lift.phase,0U);TS_ASSERT_EQUALS(bird.part,2U);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(rng.words[i],before.words[i]);
  model.motions[16].frames=3;TS_ASSERT(advanceCrowLiftPresentation(bird,model,0,rng,flap,started));TS_ASSERT_EQUALS(bird.lift.phase,0U);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(rng.words[i],before.words[i]);
 }
 void testOriginalFlightInitializationRetainsSeparateTimers(){
  using namespace Reevengi::HD;const byte samples[]={15,255,255,255,255};CrowFlight s;
  TS_ASSERT(initializeCrowFlight(7,samples,s));TS_ASSERT_EQUALS(s.targetOffset,Math::Vector3d(20,150,-20));TS_ASSERT_DELTA(s.speedScale,1.07f,.000001f);
  TS_ASSERT_EQUALS(s.attackCooldown,90.f);TS_ASSERT_EQUALS(s.perchCooldown,285.f);TS_ASSERT_EQUALS(s.routeTimer,165.f);TS_ASSERT_EQUALS(s.flapTimer,255.f);
  s.contactCooldown=2;TS_ASSERT(advanceCrowTimers(s,3));TS_ASSERT_EQUALS(s.attackCooldown,87.f);TS_ASSERT_EQUALS(s.contactCooldown,0.f);TS_ASSERT_EQUALS(s.flapTimer,255.f);
 }
 void testOriginalVerticalBrakingKeepsMomentumPastNearbyTarget(){
  using namespace Reevengi::HD;CrowFlight s;Math::Vector3d p(0,100,0);s.vertical=6;
  TS_ASSERT(advanceCrowVertical(s,p,101,.8f,7,3));TS_ASSERT_DELTA(s.vertical,1.199999809f,.000001f);TS_ASSERT_DELTA(p.y(),110.800003052f,.00001f);
  p.y()=100;s.vertical=-6;TS_ASSERT(advanceCrowVertical(s,p,99,.8f,7,3));TS_ASSERT_DELTA(s.vertical,-1.199999809f,.000001f);TS_ASSERT_DELTA(p.y(),89.199996948f,.00001f);
  p.y()=100;s.vertical=-9;TS_ASSERT(advanceCrowVertical(s,p,99,.8f,7,1));TS_ASSERT_DELTA(s.vertical,-7.400000095f,.000001f);
 }
 void testOriginalTurnBrakesWithIndependentAngularVelocity(){
  using namespace Reevengi::HD;CrowFlight s;s.turn=.15f;float yaw=0;
  TS_ASSERT(advanceCrowTurn(s,yaw,.05f,.0130899694f,.157079637f,3));TS_ASSERT_DELTA(s.turn,.0714601874f,.000001f);TS_ASSERT_DELTA(yaw,.332190275f,.000001f);
  s.turn=.1f;yaw=3.13f;TS_ASSERT(advanceCrowTurn(s,yaw,.01f,.0130899694f,.157079637f,1));TS_ASSERT_EQUALS(s.turn,.1f);TS_ASSERT_EQUALS(yaw,3.13f);
 }
 void testFlightSpeedUsesPitchAndRefusalsPreserveState(){
  using namespace Reevengi::HD;CrowFlight s;s.speed=10;Math::Vector3d p(10,100,20);
  TS_ASSERT(advanceCrowSpeed(s,p,1.5707963705f,0,.4f,0,1));TS_ASSERT_DELTA(s.speed,9.6f,.000001f);TS_ASSERT_DELTA(p.y(),90.2f,.00001f);TS_ASSERT_DELTA(p.z(),20.f,.00001f);
  const auto before=p;const float speed=s.speed;TS_ASSERT(!advanceCrowSpeed(s,p,0,0,-1,10,1));TS_ASSERT_EQUALS(p,before);TS_ASSERT_EQUALS(s.speed,speed);
  TS_ASSERT(advanceCrowSpeed(s,p,0,0,.4f,10,0));TS_ASSERT_EQUALS(p,before);TS_ASSERT_EQUALS(s.speed,speed);
 }
 void testCrowsFollowOriginalRoomAndBookGate(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();TS_ASSERT(!stairHallCrowsAvailable(1,18,p));p.campaign.set(3,106);
  TS_ASSERT(stairHallCrowsAvailable(1,18,p));TS_ASSERT(!stairHallCrowsAvailable(1,3,p));TS_ASSERT(!stairHallCrowsAvailable(2,18,p));
 }
 void testAllOriginalCrowSelectorsExcludeUnusedRecordsAndRelocatePerches(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();CrowPlacementProfile c;EnemySpawn spawn;spawn.position=Math::Vector3d(1,2,3);
  TS_ASSERT(crowPlacementProfile(1,0x17,p,c));TS_ASSERT_EQUALS(c.count,6U);TS_ASSERT_EQUALS(c.identityBase,512U);TS_ASSERT_EQUALS(crowPerchPosition(c,0,spawn).y(),307.5f);
  TS_ASSERT(crowPlacementProfile(3,2,p,c));TS_ASSERT_EQUALS(c.pattern,1U);TS_ASSERT_EQUALS(c.first,2U);TS_ASSERT_EQUALS(c.count,5U);TS_ASSERT_EQUALS(crowPerchPosition(c,0,spawn),spawn.position);
  TS_ASSERT(crowPlacementProfile(3,0x12,p,c));TS_ASSERT_EQUALS(c.first,1U);TS_ASSERT_EQUALS(c.count,6U);TS_ASSERT_EQUALS(c.identityBase,167U);TS_ASSERT_DELTA(crowPerchPosition(c,0,spawn).y(),86.3f,.001f);TS_ASSERT_DELTA(crowPerchPosition(c,5,spawn).z(),-568.2f,.001f);
  p.campaign.set(3,69);TS_ASSERT(!crowPlacementProfile(3,2,p,c));TS_ASSERT(!crowPlacementProfile(3,0x12,p,c));TS_ASSERT(crowPlacementProfile(1,0x17,p,c));
  p.campaign.set(3,106);TS_ASSERT(crowPlacementProfile(1,0x12,p,c));TS_ASSERT_EQUALS(c.first,0U);TS_ASSERT_EQUALS(c.count,7U);
 }
 void testPerchedSourceChoiceWrapsAsByteAndUsesActorToken(){
  using namespace Reevengi::HD;CampaignRandom rng,expected=rng;CrowIdle s;
  CrowFlight flight;TS_ASSERT(initializeCrowIdle(7,rng,s,&flight));byte samples[5];for(byte &sample:samples)sample=expected.nextByte();TS_ASSERT_EQUALS(s.choice,0U);TS_ASSERT_EQUALS(flight.flapTimer,float(samples[4]));TS_ASSERT_EQUALS(flight.attackCooldown,float(samples[1]%17+90));
  Common::Array<MotionClip> clips;clips.resize(4);for(auto &c:clips)c.frames=100;Common::Array<Common::Array<EnemyModel::Signal>> signals;signals.resize(4);
  const uint choice=(s.choice+(expected.nextByte()&1))&255;bool call=false;TS_ASSERT(advanceCrowIdle(s,clips,signals,1,rng,call));TS_ASSERT_EQUALS(s.motion,(7+choice)&3);TS_ASSERT_EQUALS(s.choice,choice);TS_ASSERT_EQUALS(s.frame,1.f);TS_ASSERT(!call);
  s.choose=true;s.choice=255;s.frame=0;const uint wrapped=(255+(expected.nextByte()&1))&255;TS_ASSERT(advanceCrowIdle(s,clips,signals,1,rng,call));TS_ASSERT_EQUALS(s.choice,wrapped);
 }
 void testCawMarkerIsReleasedOnceWhenCrossed(){
  using namespace Reevengi::HD;CampaignRandom rng;CrowIdle s;s.token=1;s.choose=false;s.motion=2;
  Common::Array<MotionClip> clips;clips.resize(4);for(auto &c:clips)c.frames=19;Common::Array<Common::Array<EnemyModel::Signal>> signals;signals.resize(4);EnemyModel::Signal mark;mark.frame=6;mark.flags=2;signals[2].push_back(mark);
  bool call=false;TS_ASSERT(advanceCrowIdle(s,clips,signals,3,rng,call));TS_ASSERT(!call);TS_ASSERT(advanceCrowIdle(s,clips,signals,3,rng,call));TS_ASSERT(!call);TS_ASSERT(advanceCrowIdle(s,clips,signals,1,rng,call));TS_ASSERT(call);TS_ASSERT(advanceCrowIdle(s,clips,signals,1,rng,call));TS_ASSERT(!call);
  s.frame=17;TS_ASSERT(advanceCrowIdle(s,clips,signals,1,rng,call));TS_ASSERT(s.choose);TS_ASSERT_EQUALS(s.frame,18.f);
 }
 void testNoTimeAndBadProfilesConserveIdleAndRandomState(){
  using namespace Reevengi::HD;CampaignRandom rng;CrowIdle s;s.token=1;
  Common::Array<MotionClip> clips;clips.resize(4);for(auto &c:clips)c.frames=19;Common::Array<Common::Array<EnemyModel::Signal>> signals;signals.resize(4);
  const CampaignRandom before=rng;bool call=true;TS_ASSERT(advanceCrowIdle(s,clips,signals,0,rng,call));TS_ASSERT(!call);TS_ASSERT(s.choose);TS_ASSERT_EQUALS(s.frame,0.f);
  clips[2].frames=0;TS_ASSERT(!advanceCrowIdle(s,clips,signals,1,rng,call));TS_ASSERT(s.choose);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(rng.words[i],before.words[i]);
  CrowIdle bad=s;TS_ASSERT(!initializeCrowIdle(0,rng,bad));TS_ASSERT(!initializeCrowIdle(8,rng,bad));TS_ASSERT_EQUALS(bad.token,1U);
 }
};
