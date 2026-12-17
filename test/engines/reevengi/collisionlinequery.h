#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionlinequery.h"
class HDCollisionLineQueryTestSuite:public CxxTest::TestSuite {
 static Reevengi::HD::SbcCollision scene() {
  using namespace Reevengi::HD;SbcCollision s;s.objectBounds={Math::Vector3d(-10,-10,-1),Math::Vector3d(10,10,1)};
  s.trees[0].bounds=s.objectBounds;s.trees[0].nodes.resize(1);auto &node=s.trees[0].nodes[0];node.flags=0x10;node.bounds[0]=s.objectBounds;node.child[0]=0;
  s.mesh.vertices.push_back(Math::Vector3d(-10,-10,0));s.mesh.vertices.push_back(Math::Vector3d(10,-10,0));s.mesh.vertices.push_back(Math::Vector3d(0,10,0));
  SceneTriangle t;t.vertex[0]=0;t.vertex[1]=1;t.vertex[2]=2;t.surfaceNormal=Math::Vector3d(0,0,1);s.mesh.triangles.push_back(t);
  CollisionPair p;p.face[0]=0;p.face[1]=65535;p.category=0x100;s.pairs.push_back(p);return s;
 }
 static Reevengi::HD::CollisionStaticProxy proxy(const Reevengi::HD::SbcCollision &s,uint id) {
  Reevengi::HD::CollisionStaticProxy p;p.identity=id;p.objectIdentity=100+id;p.groupMask=p.bucketMask=1;p.enabled=p.objectEnabled=true;p.resource=&s;return p;
 }
public:
 void testRealSourceFilterAndLaterEqualProxyOwnership() {
  using namespace Reevengi::HD;const auto s=scene();CollisionStaticRegistry r;uint handle;
  TS_ASSERT(addCollisionProxy(r,proxy(s,1),0,handle));TS_ASSERT(addCollisionProxy(r,proxy(s,2),0,handle));
  CollisionPreparedLine q;TS_ASSERT(prepareCollisionLine(Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),false,false,sourceCollisionLineConfig(),q));
  CollisionRegistryFilter f;f.options=7;f.groupMask=f.bucketMask=1;f.triangleMask=0x100;CollisionRootLineResult out;
  TS_ASSERT(queryCollisionRootLine(r,f,q,2,0,Math::Vector3d(1,1,1),out));TS_ASSERT(out.object.selected.hit);
  TS_ASSERT_EQUALS(out.object.selected.fraction,.5f);TS_ASSERT_EQUALS(out.object.face,0U);TS_ASSERT_EQUALS(out.subobject,out.proxy+100);
  Common::Array<uint> order;TS_ASSERT(selectCollisionStaticBucket(r,f,0,q.bounds,order));TS_ASSERT_EQUALS(order.size(),2U);
  TS_ASSERT_EQUALS(out.proxy,r.proxies[order.back()].identity);
  f.triangleMask=0;CollisionRootLineResult no;TS_ASSERT(queryCollisionRootLine(r,f,q,2,0,Math::Vector3d(1,1,1),no));TS_ASSERT(!no.object.selected.hit);
 }
 void testLongSegmentAndRootFrameKeepFractionAndRawSpace() {
  using namespace Reevengi::HD;const auto s=scene();CollisionStaticRegistry r;uint h;TS_ASSERT(addCollisionProxy(r,proxy(s,7),0,h));
  CollisionTransform matrix;matrix.value[12]=100;matrix.value[14]=20;TS_ASSERT(updateCollisionProxyFrame(r,h,&matrix,1));
  CollisionPreparedLine q;TS_ASSERT(prepareCollisionLine(Math::Vector3d(100,0,2020),Math::Vector3d(100,0,-1980),false,false,sourceCollisionLineConfig(),q));TS_ASSERT_EQUALS(q.cullingKind,2U);
  CollisionRegistryFilter f;f.options=7;f.groupMask=f.bucketMask=1;f.triangleMask=0x100;CollisionRootLineResult out;
  TS_ASSERT(queryCollisionRootLine(r,f,q,0,2,Math::Vector3d(1,1,1),out));TS_ASSERT(out.object.selected.hit);TS_ASSERT(out.frame.transformed);
  TS_ASSERT_EQUALS(out.object.selected.point,Math::Vector3d());TS_ASSERT_EQUALS(out.object.selected.fraction,.5f);TS_ASSERT_EQUALS(out.proxy,7U);
 }
 void testObjectExclusionOwnerAndOptionsNeverPretendUnsupportedStage() {
  using namespace Reevengi::HD;const auto s=scene();CollisionStaticRegistry r;uint h;auto p=proxy(s,3);p.owner=55;TS_ASSERT(addCollisionProxy(r,p,0,h));
  CollisionPreparedLine q;TS_ASSERT(prepareCollisionLine(Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),false,false,sourceCollisionLineConfig(),q));
  CollisionRegistryFilter f;f.options=7;f.groupMask=f.bucketMask=1;f.triangleMask=0x100;f.owner=55;CollisionRootLineResult out;
  TS_ASSERT(queryCollisionRootLine(r,f,q,0,2,Math::Vector3d(1,1,1),out));TS_ASSERT(!out.object.selected.hit);
  f.owner=0;f.ignoreKind=1;f.ignoredObject=103;TS_ASSERT(queryCollisionRootLine(r,f,q,0,2,Math::Vector3d(1,1,1),out));TS_ASSERT(!out.object.selected.hit);
  f.ignoreKind=0;f.options=4;TS_ASSERT(queryCollisionRootLine(r,f,q,0,2,Math::Vector3d(1,1,1),out));TS_ASSERT(!out.object.selected.hit);
 }
 void testFailureAfterCandidatePreservesWholePriorSelection() {
  using namespace Reevengi::HD;const auto s=scene();CollisionStaticRegistry r;uint h;TS_ASSERT(addCollisionProxy(r,proxy(s,1),0,h));TS_ASSERT(addCollisionProxy(r,proxy(s,2),1,h));r.proxies[h].objectIdentity=0;
  CollisionPreparedLine q;TS_ASSERT(prepareCollisionLine(Math::Vector3d(0,0,10),Math::Vector3d(0,0,-10),false,false,sourceCollisionLineConfig(),q));
  CollisionRegistryFilter f;f.options=7;f.groupMask=f.bucketMask=3;f.triangleMask=0x100;CollisionRootLineResult out;out.proxy=88;out.object.selected.point=Math::Vector3d(3,4,5);
  TS_ASSERT(!queryCollisionRootLine(r,f,q,0,2,Math::Vector3d(1,1,1),out));TS_ASSERT_EQUALS(out.proxy,88U);TS_ASSERT_EQUALS(out.object.selected.point,Math::Vector3d(3,4,5));
 }
};
