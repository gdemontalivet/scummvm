/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/beescenequeries.h"
#include <limits>
class HDBeeSceneQueriesTestSuite:public CxxTest::TestSuite {
 struct Scene {
  Reevengi::HD::SbcCollision wall;Reevengi::HD::CollisionStaticRegistry roots;
  Reevengi::HD::CollisionExtendedScene registry;Reevengi::HD::CollisionLineScene scene;
  Reevengi::HD::CollisionExtendedQuery profile;Reevengi::HD::CollisionLineSceneNotification notification;
  Reevengi::HD::RouteActorRegistry actors;
  Scene(){
   using namespace Reevengi::HD;registry.bound=registry.c8Enabled=registry.c9Enabled=true;
   registry.roots=&roots;scene.registries=&registry;notification.bound=true;actors.bound=true;profile=sourceBeePathLineProfile();
   wall.objectBounds={Math::Vector3d(-20,-20,-1),Math::Vector3d(20,20,1)};
   wall.trees[0].bounds=wall.objectBounds;wall.trees[0].nodes.resize(1);
   wall.trees[0].nodes[0].flags=0x10;wall.trees[0].nodes[0].bounds[0]=wall.objectBounds;
   wall.mesh.vertices.push_back(Math::Vector3d(-20,-20,0));wall.mesh.vertices.push_back(Math::Vector3d(20,-20,0));
   wall.mesh.vertices.push_back(Math::Vector3d(0,20,0));SceneTriangle face;face.vertex[0]=0;face.vertex[1]=1;face.vertex[2]=2;
   face.surfaceNormal=Math::Vector3d(0,0,1);wall.mesh.triangles.push_back(face);
   CollisionPair pair;pair.face[1]=65535;pair.category=0x40000000;wall.pairs.push_back(pair);
   CollisionStaticProxy p;p.identity=11;p.objectIdentity=12;p.enabled=p.objectEnabled=true;p.resource=&wall;
   p.groupMask=p.bucketMask=1;uint handle;TS_ASSERT(addCollisionProxy(roots,p,0,handle));
  }
 };
public:
 void testAllAuthoredFlightAndDeathAreasIncludeTheirEdgesAndIgnoreHeight(){
  using namespace Reevengi::HD;const float bounds[5][4]={{-835,180,-1068,-676},{77,370,-784,-220},{253,1260,-268,394},{355,1130,470,630},{-145,145,40,350}};
  for(uint i=0;i<5;++i){const auto &b=bounds[i];bool inside=false;
   TS_ASSERT(sourceBeeArea(0xcce3d0+i*64,Math::Vector3d(b[0],-9000,b[2]),inside));TS_ASSERT(inside);
   TS_ASSERT(sourceBeeArea(0xcce3d0+i*64,Math::Vector3d(b[1],9000,b[3]),inside));TS_ASSERT(inside);
   TS_ASSERT(sourceBeeArea(0xcce3d0+i*64,Math::Vector3d(b[1]+.01f,0,b[3]),inside));TS_ASSERT(!inside);
  }
 }
 void testUnknownAreaAndMalformedCoordinatesDoNotMasqueradeAsOutside(){
  using namespace Reevengi::HD;bool inside=true;
  TS_ASSERT(!sourceBeeArea(0xcce3d1,Math::Vector3d(),inside));TS_ASSERT(inside);
  TS_ASSERT(!sourceBeeArea(0xcce510,Math::Vector3d(),inside));TS_ASSERT(inside);
  TS_ASSERT(!sourceBeeArea(0xcce3d0,Math::Vector3d(std::numeric_limits<float>::quiet_NaN(),0,0),inside));TS_ASSERT(inside);
 }
 void testRealRoomHitPublishesPointAndReportedNormal(){
  using namespace Reevengi::HD;Scene s;BeeSceneQueries q(0x20a,CrowRouteFilter(),s.scene,s.profile,s.notification,s.actors,sourceCollisionLineConfig());
  CollisionSceneSegmentResult r;r.normal=Math::Vector3d(3,4,5);
  TS_ASSERT(q.probe(Math::Vector3d(4,0,10),Math::Vector3d(-4,0,-10),r));TS_ASSERT(r.classification!=0);
  TS_ASSERT_EQUALS(r.point,Math::Vector3d());TS_ASSERT_DIFFERS(r.normal,Math::Vector3d(0,0,1));
  s.profile.filter.groupMask=2;TS_ASSERT(q.probe(Math::Vector3d(4,0,10),Math::Vector3d(-4,0,-10),r));
  TS_ASSERT_EQUALS(r.classification,0U);TS_ASSERT_EQUALS(r.point,Math::Vector3d(-4,0,-10));
 }
 void testInitialZeroMaskAndLiveProfileMutationAreObserved(){
  using namespace Reevengi::HD;Scene s;s.wall.pairs[0].category=0x200;
  BeeSceneQueries q(0x20a,CrowRouteFilter(),s.scene,s.profile,s.notification,s.actors,sourceCollisionLineConfig());
  bool hit=true;Math::Vector3d point;TS_ASSERT(q.segment(Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),hit,point));TS_ASSERT(!hit);
  s.profile.filter.triangleMask=0x200;TS_ASSERT(q.segment(Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),hit,point));TS_ASSERT(hit);
 }
 void testActualRuntimePreparePublishesMask100WithoutResettingOtherOwners(){
  using namespace Reevengi::HD;Scene s;s.wall.pairs[0].category=0x100;
  s.profile.filter.ignoreKind=4;s.profile.filter.ignoredProxy=77;s.profile.c8=false;s.profile.c9=false;
  prepareBeePathLineProfile(s.profile);TS_ASSERT(s.profile.c8);TS_ASSERT(!s.profile.c9);
  TS_ASSERT_EQUALS(s.profile.filter.triangleMask,0x100U);TS_ASSERT_EQUALS(s.profile.filter.ignoreKind,4U);
  TS_ASSERT_EQUALS(s.profile.filter.ignoredProxy,77U);
  BeeSceneQueries q(0x20a,CrowRouteFilter(),s.scene,s.profile,s.notification,s.actors,sourceCollisionLineConfig());
  bool hit=false;Math::Vector3d point;TS_ASSERT(q.segment(Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),hit,point));TS_ASSERT(hit);
 }
 void testActualCategorySixBodyBlocksRouteAndLifetimeChangesAreImmediate(){
  using namespace Reevengi::HD;Scene s;RouteActorBox b;b.position=Math::Vector3d(4,0,0);b.shapeFlags=2;b.extentX=.25f;b.extentY=b.extentZ=1;
  RouteActorRegistryEntry e;e.identity=5;e.packedCategory=6<<5;e.stateLow3=2;e.queryFlags=1;e.body=&b;
  TS_ASSERT(registerRouteActor(s.actors,e));BeeSceneQueries q(0x20a,CrowRouteFilter(),s.scene,s.profile,s.notification,s.actors,sourceCollisionLineConfig());
  bool blocked=false;TS_ASSERT(q.required(Math::Vector3d(),Math::Vector3d(20,0,0),blocked));TS_ASSERT(blocked);
  e.body=nullptr;TS_ASSERT(updateRouteActor(s.actors,e));blocked=false;
  TS_ASSERT(!q.required(Math::Vector3d(),Math::Vector3d(20,0,0),blocked));TS_ASSERT(!blocked);
  e.queryFlags=0;TS_ASSERT(updateRouteActor(s.actors,e));TS_ASSERT(q.required(Math::Vector3d(),Math::Vector3d(20,0,0),blocked));TS_ASSERT(!blocked);
 }
 void testUnboundActorsRefuseCachedRouteWithoutCommittingState(){
  using namespace Reevengi::HD;Scene s;s.actors.bound=false;
  BeeSceneQueries q(0x20a,CrowRouteFilter(),s.scene,s.profile,s.notification,s.actors,sourceCollisionLineConfig());
  RouteGraph graph;CrowRouteState state;state.flags=0x10;Math::Vector3d point(7,8,9);
  TS_ASSERT(!q.cached(&graph,Math::Vector3d(),Math::Vector3d(20,0,0),state,point));
  TS_ASSERT_EQUALS(state.flags,0x10);TS_ASSERT_EQUALS(state.current,-1);TS_ASSERT_EQUALS(point,Math::Vector3d(7,8,9));
  TS_ASSERT(q.cached(nullptr,Math::Vector3d(),Math::Vector3d(20,0,0),state,point));TS_ASSERT_EQUALS(point,Math::Vector3d(20,0,0));
 }
 void testMissingReachedSceneOrNotificationOwnerRefusesProbe(){
  using namespace Reevengi::HD;Scene s;s.registry.bound=false;
  BeeSceneQueries q(0x20a,CrowRouteFilter(),s.scene,s.profile,s.notification,s.actors,sourceCollisionLineConfig());
  CollisionSceneSegmentResult r;r.classification=99;r.point=Math::Vector3d(7,8,9);
  TS_ASSERT(!q.probe(Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),r));TS_ASSERT_EQUALS(r.classification,99U);
  s.registry.bound=true;s.notification.ownerPresent=s.notification.primaryPresent=true;
  TS_ASSERT(!q.probe(Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),r));TS_ASSERT_EQUALS(r.point,Math::Vector3d(7,8,9));
 }
 void testActualBodyHeightUsesMask8000AndOwnVerticalRay(){
  using namespace Reevengi::HD;Scene s;s.wall.objectBounds={Math::Vector3d(-20,-1,-20),Math::Vector3d(20,1,20)};
  s.wall.trees[0].bounds=s.wall.objectBounds;s.wall.trees[0].nodes[0].bounds[0]=s.wall.objectBounds;
  s.wall.mesh.vertices[0]=Math::Vector3d(-20,0,-20);s.wall.mesh.vertices[1]=Math::Vector3d(0,0,20);s.wall.mesh.vertices[2]=Math::Vector3d(20,0,-20);
  s.wall.mesh.triangles[0].surfaceNormal=Math::Vector3d(0,1,0);s.wall.pairs[0].category=0x8000;
  // Re-register actual resource bounds rather than leaving stale tree bounds.
  s.roots=CollisionStaticRegistry();CollisionStaticProxy p;p.identity=11;p.objectIdentity=12;p.enabled=p.objectEnabled=true;p.resource=&s.wall;
  p.groupMask=p.bucketMask=1;uint handle;TS_ASSERT(addCollisionProxy(s.roots,p,0,handle));
  s.profile.filter.bucketMask=2;s.profile.filter.triangleMask=0;
  BeeSceneQueries q(0x20a,CrowRouteFilter(),s.scene,s.profile,s.notification,s.actors,sourceCollisionLineConfig());
  BeeHeightContact r;r.normal=Math::Vector3d(3,4,5);
  TS_ASSERT(q.bodyHeight(2,Math::Vector3d(0,-10,0),r));TS_ASSERT(r.classification);TS_ASSERT_EQUALS(r.height,0);
  TS_ASSERT_EQUALS(r.normal,Math::Vector3d(0,1,0));TS_ASSERT_EQUALS(s.profile.filter.bucketMask,2U);TS_ASSERT_EQUALS(s.profile.filter.triangleMask,0U);
  r.normal=Math::Vector3d(3,4,5);TS_ASSERT(q.bodyHeight(2,Math::Vector3d(100,-10,100),r));
  TS_ASSERT_EQUALS(r.classification,0U);TS_ASSERT_EQUALS(r.height,-10000);TS_ASSERT_EQUALS(r.normal,Math::Vector3d(3,4,5));
 }
 void testBodyHeightDoesNotTurnTinyOrDegenerateQueriesIntoAReportedClear(){
  using namespace Reevengi::HD;Scene s;s.registry.bound=false;
  BeeSceneQueries q(0x20a,CrowRouteFilter(),s.scene,s.profile,s.notification,s.actors,sourceCollisionLineConfig());
  BeeHeightContact r;r.classification=99;r.height=123;r.normal=Math::Vector3d(3,4,5);
  // The4D4C20 wrapper would return a successful clear before binding reads.
  TS_ASSERT(!q.bodyHeight(0,Math::Vector3d(0,5.0001f,0),r));TS_ASSERT_EQUALS(r.height,123);
  TS_ASSERT(!q.bodyHeight(0,Math::Vector3d(0,5,0),r));TS_ASSERT_EQUALS(r.classification,99U);
 }
};
