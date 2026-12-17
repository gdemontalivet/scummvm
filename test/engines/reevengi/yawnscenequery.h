/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/yawnscenequery.h"
#include <limits>
#include <cmath>
class HDYawnSceneQueryTestSuite:public CxxTest::TestSuite {
 struct Scene {
  Reevengi::HD::SbcCollision wall;Reevengi::HD::CollisionStaticRegistry roots;
  Reevengi::HD::CollisionExtendedScene registry;Reevengi::HD::CollisionLineScene scene;
  Reevengi::HD::CollisionExtendedQuery profile;
  Reevengi::HD::CollisionLineSceneNotification notification;
  Scene(){
   using namespace Reevengi::HD;registry.bound=registry.c8Enabled=registry.c9Enabled=true;registry.roots=&roots;scene.registries=&registry;
   notification.bound=true;profile=sourceYawnPathLineProfile();
   wall.objectBounds={Math::Vector3d(-20,-20,-1),Math::Vector3d(20,20,1)};wall.trees[0].bounds=wall.objectBounds;wall.trees[0].nodes.resize(1);
   wall.trees[0].nodes[0].flags=0x10;wall.trees[0].nodes[0].bounds[0]=wall.objectBounds;
   wall.mesh.vertices.push_back(Math::Vector3d(-20,-20,0));wall.mesh.vertices.push_back(Math::Vector3d(20,-20,0));wall.mesh.vertices.push_back(Math::Vector3d(0,20,0));
   SceneTriangle face;face.vertex[0]=0;face.vertex[1]=1;face.vertex[2]=2;face.surfaceNormal=Math::Vector3d(0,0,1);wall.mesh.triangles.push_back(face);
   CollisionPair pair;pair.face[1]=65535;pair.category=0x200;wall.pairs.push_back(pair);
   CollisionStaticProxy p;p.identity=11;p.objectIdentity=12;p.enabled=p.objectEnabled=true;p.resource=&wall;p.groupMask=p.bucketMask=1;
   uint handle;TS_ASSERT(addCollisionProxy(roots,p,0,handle));
  }
 };
 struct Host:Reevengi::HD::CollisionLineScenePublicationHost {
  uint calls=0;bool accepted=false;
  bool notifyPrimaryLineSceneSelection(Reevengi::HD::CollisionLineSceneIdentity &scope,bool &,uint32)override{++calls;scope.variant=1;return accepted;}
  bool notifyFallbackLineSceneSelection(Reevengi::HD::CollisionLineSceneResult &,bool &,uint32)override{++calls;return false;}
  bool finalLineSceneCategory(const Reevengi::HD::CollisionLineSceneIdentity &,uint32 &)override{++calls;return false;}
 };
public:
 void testActualPathZeroMaskAndFreshSightMaskAreDistinct(){
  using namespace Reevengi::HD;Scene s;YawnSceneLineQueries queries(s.scene,s.profile,s.notification,sourceCollisionLineConfig());
  const Math::Vector3d from(4,0,10),to(-4,0,-10);bool hit=true;Math::Vector3d normal(7,8,9);
  TS_ASSERT(queries.path(from,to,hit,normal));TS_ASSERT(!hit);TS_ASSERT_EQUALS(normal,Math::Vector3d(7,8,9));
  TS_ASSERT(queries.visibility(from,to,hit));TS_ASSERT(hit);
  // The live path profile changes are not reset by its backend. Sight still
  // constructs its own mask200 and ignores path notification/ignore fields.
  s.profile.filter.triangleMask=0x200;TS_ASSERT(queries.path(from,to,hit,normal));TS_ASSERT(hit);
  s.profile.filter.groupMask=2;TS_ASSERT(queries.path(from,to,hit,normal));TS_ASSERT(!hit);
  TS_ASSERT(queries.visibility(from,to,hit));TS_ASSERT(hit);
 }
 void testPathGetsReportedNormalWhileRouteGetsWorldHitPoint(){
  using namespace Reevengi::HD;Scene s;s.profile.filter.triangleMask=0x200;
  YawnSceneLineQueries queries(s.scene,s.profile,s.notification,sourceCollisionLineConfig());
  const Math::Vector3d from(4,0,10),to(-4,0,-10);bool hit=false;Math::Vector3d normal,point;
  TS_ASSERT(queries.path(from,to,hit,normal));TS_ASSERT(hit);
  TS_ASSERT_DELTA(normal.x(),4.f/sqrtf(116.f),.000001f);TS_ASSERT_DELTA(normal.z(),10.f/sqrtf(116.f),.000001f);
  TS_ASSERT(queries.route(from,to,hit,point));TS_ASSERT(hit);TS_ASSERT_EQUALS(point,Math::Vector3d());
  TS_ASSERT_DIFFERS(normal,point);TS_ASSERT_DIFFERS(normal,Math::Vector3d(0,0,1));
 }
 void testZeroMaskStillHonoursSourceInvertedSurfaceCategories(){
  using namespace Reevengi::HD;Scene s;s.wall.pairs[0].category=0x40000000;
  YawnSceneLineQueries queries(s.scene,s.profile,s.notification,sourceCollisionLineConfig());bool hit=false;Math::Vector3d normal;
  TS_ASSERT(queries.path(Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),hit,normal));TS_ASSERT(hit);
 }
 void testWrapperMissKeepsNormalAndWritesDestinationAndZeroClassification(){
  using namespace Reevengi::HD;Scene s;CollisionSceneSegmentResult result;result.classification=99;result.point=Math::Vector3d(7,8,9);result.normal=Math::Vector3d(3,4,5);
  TS_ASSERT(queryCollisionSceneSegment(s.scene,s.profile,s.notification,sourceCollisionLineConfig(),Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),nullptr,nullptr,result));
  TS_ASSERT_EQUALS(result.classification,0U);TS_ASSERT_EQUALS(result.point,Math::Vector3d(0,0,-10));TS_ASSERT_EQUALS(result.normal,Math::Vector3d(3,4,5));TS_ASSERT(!result.selected.contact.selected.hit);
 }
 void testTinyGatePrecedesSceneBindingAndIsStrict(){
  using namespace Reevengi::HD;CollisionLineScene absent;CollisionExtendedQuery profile;CollisionLineSceneNotification notification;CollisionSceneSegmentResult result;result.normal=Math::Vector3d(3,4,5);
  TS_ASSERT(queryCollisionSceneSegment(absent,profile,notification,sourceCollisionLineConfig(),Math::Vector3d(),Math::Vector3d(1.f/4096,0,0),nullptr,nullptr,result));
  TS_ASSERT_EQUALS(result.point,Math::Vector3d(1.f/4096,0,0));TS_ASSERT_EQUALS(result.normal,Math::Vector3d(3,4,5));
  const auto before=result;TS_ASSERT(!queryCollisionSceneSegment(absent,profile,notification,sourceCollisionLineConfig(),Math::Vector3d(),Math::Vector3d(1.f/2048,0,0),nullptr,nullptr,result));TS_ASSERT_EQUALS(result.point,before.point);TS_ASSERT_EQUALS(result.normal,before.normal);
  TS_ASSERT(!queryCollisionSceneSegment(absent,profile,notification,sourceCollisionLineConfig(),Math::Vector3d(),Math::Vector3d(1.f/4096,1.f/4096,0),nullptr,nullptr,result));TS_ASSERT_EQUALS(result.point,before.point);
 }
 void testMissingReachedOwnerRefusesWithoutPublishingPartialOutputs(){
  using namespace Reevengi::HD;Scene s;s.profile.filter.triangleMask=0x200;s.notification.ownerPresent=s.notification.primaryPresent=true;
  CollisionSceneSegmentResult result;result.classification=99;result.point=Math::Vector3d(7,8,9);result.normal=Math::Vector3d(3,4,5);
  const auto invoke=[&](CollisionLineScenePublicationHost *host){return queryCollisionSceneSegment(s.scene,s.profile,s.notification,sourceCollisionLineConfig(),Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),nullptr,host,result);};
  TS_ASSERT(!invoke(nullptr));TS_ASSERT_EQUALS(result.classification,99U);TS_ASSERT_EQUALS(result.point,Math::Vector3d(7,8,9));
  Host host;TS_ASSERT(!invoke(&host));TS_ASSERT_EQUALS(host.calls,1U);TS_ASSERT_EQUALS(result.normal,Math::Vector3d(3,4,5));
  host.accepted=true;TS_ASSERT(invoke(&host));TS_ASSERT(result.classification&0x20);TS_ASSERT_EQUALS(result.point,Math::Vector3d());
 }
 void testTransformedSceneAndMalformedInputAreNotRawOrClear(){
  using namespace Reevengi::HD;Scene s;s.profile.filter.triangleMask=0x200;CollisionTransform transform;transform.value[14]=30;
  TS_ASSERT(updateCollisionProxyFrame(s.roots,0,&transform,1));YawnSceneLineQueries queries(s.scene,s.profile,s.notification,sourceCollisionLineConfig());
  bool hit=false;Math::Vector3d point;TS_ASSERT(queries.route(Math::Vector3d(0,0,40),Math::Vector3d(0,0,20),hit,point));TS_ASSERT(hit);TS_ASSERT_EQUALS(point,Math::Vector3d(0,0,30));
  point=Math::Vector3d(7,8,9);hit=false;
  TS_ASSERT(!queries.route(Math::Vector3d(std::numeric_limits<float>::quiet_NaN(),0,40),Math::Vector3d(0,0,20),hit,point));TS_ASSERT(!hit);TS_ASSERT_EQUALS(point,Math::Vector3d(7,8,9));
  CollisionExtendedFinalEntry terrain;terrain.identity=99;terrain.enabled=terrain.resourcePresent=true;s.registry.finalEntries.push_back(terrain);
  TS_ASSERT(!queries.visibility(Math::Vector3d(0,0,40),Math::Vector3d(0,0,20),hit));TS_ASSERT(!hit);
 }
};
