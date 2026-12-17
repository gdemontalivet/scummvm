/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionextended.h"
class HDCollisionExtendedTestSuite:public CxxTest::TestSuite {
 struct Recorder:Reevengi::HD::CollisionExtendedExecutor {
  Common::Array<Reevengi::HD::CollisionExtendedCandidate> calls;int refuse=-1;
  bool executeExtended(const Reevengi::HD::CollisionExtendedQuery &,const Reevengi::HD::CollisionExtendedCandidate &c,uint32 &bits)override {
   calls.push_back(c);if(int(calls.size())==refuse)return false;bits=1U<<uint(c.kind);return true;
  }
 };
 Reevengi::HD::CollisionBox box() {return {Math::Vector3d(-10,-10,-10),Math::Vector3d(10,10,10)};}
 void leaf(Reevengi::HD::CollisionRegistryTree &tree,uint payload) {
  uint handle=~0U;TS_ASSERT(Reevengi::HD::insertCollisionRegistryLeaf(tree,box(),payload,handle));
 }
 Reevengi::HD::CollisionPreparedLine line() {
  Reevengi::HD::CollisionPreparedLine q;TS_ASSERT(Reevengi::HD::prepareCollisionLine(Math::Vector3d(0,0,5),Math::Vector3d(0,0,-5),false,false,Reevengi::HD::sourceCollisionLineConfig(),q));return q;
 }
 Reevengi::HD::CollisionExtendedQuery query(const Reevengi::HD::CollisionPreparedLine &line) {
  Reevengi::HD::CollisionExtendedQuery q;q.shape=&line;q.filter.options=15;q.filter.groupMask=q.filter.bucketMask=1;return q;
 }
 void populate(Reevengi::HD::CollisionExtendedScene &s,Reevengi::HD::CollisionStaticRegistry &roots,const Reevengi::HD::SbcCollision &resource) {
  using namespace Reevengi::HD;s.bound=s.c8Enabled=s.c9Enabled=true;s.roots=&roots;CollisionStaticProxy p;p.identity=11;p.enabled=true;p.groupMask=p.bucketMask=1;p.resource=&resource;roots.proxies.push_back(p);
  CollisionSecondaryObject o;o.identity=12;o.proxy=0;o.enabled=true;s.secondary.push_back(o);leaf(s.secondaryTrees[0][0],0);
  CollisionExtendedShape shape;shape.identity=21;shape.flags=0x402;s.shapes.push_back(shape);leaf(s.shapeTrees[0][0],0);
  CollisionExtendedModel m;m.identity=31;m.owner=44;m.flags=0x402;m.groupMask=m.bucketMask=1;m.modelPresent=m.renderDataPresent=m.enabled=true;
  CollisionExtendedMesh mesh;mesh.enabled=true;mesh.primitiveCount=2;CollisionTree tree;tree.nodes.resize(1);tree.bounds=box();tree.nodes[0].flags=0x2010;tree.nodes[0].child[0]=0;tree.nodes[0].child[1]=1;tree.nodes[0].bounds[0]=tree.nodes[0].bounds[1]=box();mesh.trees.push_back(tree);m.meshes.push_back(mesh);s.models.push_back(m);leaf(s.modelTree,0);
  CollisionExtendedFinalEntry e;e.identity=41;e.enabled=e.resourcePresent=true;s.finalEntries.push_back(e);
 }
public:
 void testPopulatedStagesKeepSourceOrderAndOrReturns() {
  using namespace Reevengi::HD;CollisionExtendedScene s;CollisionStaticRegistry roots;SbcCollision resource;populate(s,roots,resource);auto shape=line();auto q=query(shape);Recorder executor;uint32 out=99;
  TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT_EQUALS(out,15U);TS_ASSERT_EQUALS(executor.calls.size(),5U);
  TS_ASSERT_EQUALS(executor.calls[0].kind,kCollisionSecondary);TS_ASSERT_EQUALS(executor.calls[1].kind,kCollisionC8);TS_ASSERT_EQUALS(executor.calls[2].kind,kCollisionC9);TS_ASSERT_EQUALS(executor.calls[2].primitive,0U);TS_ASSERT_EQUALS(executor.calls[3].primitive,1U);TS_ASSERT_EQUALS(executor.calls[4].kind,kCollisionFinal);
 }
 void testStageGatesLeaveFinalUnconditionalAndNoFabricatedClearBinding() {
  using namespace Reevengi::HD;CollisionExtendedScene s;CollisionStaticRegistry roots;SbcCollision resource;populate(s,roots,resource);auto shape=line();auto q=query(shape);q.filter.options=0;q.c8=q.c9=false;Recorder executor;uint32 out=99;
  TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT_EQUALS(out,8U);TS_ASSERT_EQUALS(executor.calls.size(),1U);s.bound=false;out=55;TS_ASSERT(!queryCollisionExtended(s,q,executor,out));TS_ASSERT_EQUALS(out,55U);
 }
 void testSecondaryRawStationaryAndIgnoreKindsAreIndependentOfFamily() {
  using namespace Reevengi::HD;CollisionExtendedScene s;CollisionStaticRegistry roots;SbcCollision resource;populate(s,roots,resource);auto shape=line();auto q=query(shape);q.c8=q.c9=false;s.finalEntries.clear();s.secondary[0].stationary=1;q.filter.options=5;Recorder executor;uint32 out=0;
  TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT(executor.calls.empty());q.filter.options=6;q.filter.ignoreKind=1;q.filter.ignoredObject=12;TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT(executor.calls.empty());q.filter.ignoreKind=3;TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT_EQUALS(executor.calls.size(),1U);
 }
 void testC8ChecksFlagsAndOwnerWithoutInventingGroupMaskFilter() {
  using namespace Reevengi::HD;CollisionExtendedScene s;CollisionStaticRegistry roots;SbcCollision resource;populate(s,roots,resource);s.secondary.clear();s.secondaryTrees[0][0]=CollisionRegistryTree();s.models.clear();s.modelTree=CollisionRegistryTree();s.finalEntries.clear();auto shape=line();auto q=query(shape);q.filter.groupMask=0;Recorder executor;uint32 out=0;
  TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT_EQUALS(executor.calls.size(),1U);s.shapes[0].owner=88;q.filter.owner=88;executor.calls.clear();TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT(executor.calls.empty());s.shapes[0].owner=0;s.shapes[0].flags=0x400;TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT(executor.calls.empty());
 }
 void testC9RequiresActualModelFlagsMasksOwnerAndMeshEnable() {
  using namespace Reevengi::HD;CollisionExtendedScene s;CollisionStaticRegistry roots;SbcCollision resource;populate(s,roots,resource);auto shape=line();auto q=query(shape);q.filter.options=0;q.c8=false;s.finalEntries.clear();Recorder executor;uint32 out=0;
  s.models[0].renderDataPresent=false;TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT(executor.calls.empty());s.models[0].renderDataPresent=true;q.filter.owner=44;TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT(executor.calls.empty());q.filter.owner=0;q.filter.ignoreKind=3;q.filter.ignoredProxy=31;TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT(executor.calls.empty());q.filter.ignoreKind=0;s.models[0].meshes[0].enabled=false;TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT(executor.calls.empty());
 }
 void testSourceShapeOverridesDistinguishRegistryAndGeometry() {
  using namespace Reevengi::HD;CollisionExtendedScene s;CollisionStaticRegistry roots;SbcCollision resource;populate(s,roots,resource);auto shape=line(),broad=line(),geometry=line();auto q=query(shape);q.overrideShape=true;q.registryOverride=&broad;q.geometryOverride=&geometry;Recorder executor;uint32 out=0;
  TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT_EQUALS(executor.calls[0].broadShape,&broad);TS_ASSERT_EQUALS(executor.calls[0].geometryShape,&geometry);TS_ASSERT_EQUALS(executor.calls.back().broadShape,&geometry);q.geometryOverride=nullptr;out=99;TS_ASSERT(!queryCollisionExtended(s,q,executor,out));TS_ASSERT_EQUALS(out,99U);
 }
 void testExecutorRefusalConservesReturnAfterEarlierIssuedWork() {
  using namespace Reevengi::HD;CollisionExtendedScene s;CollisionStaticRegistry roots;SbcCollision resource;populate(s,roots,resource);auto shape=line();auto q=query(shape);Recorder executor;executor.refuse=3;uint32 out=77;TS_ASSERT(!queryCollisionExtended(s,q,executor,out));TS_ASSERT_EQUALS(out,77U);TS_ASSERT_EQUALS(executor.calls.size(),3U);
 }
 void testC8BucketFamilyOrderAndByteReturnAreSourceOwned() {
  using namespace Reevengi::HD;struct ByteExecutor:CollisionExtendedExecutor {
   Common::Array<uint32> ids;bool executeExtended(const CollisionExtendedQuery &,const CollisionExtendedCandidate &c,uint32 &bits)override{ids.push_back(c.identity);bits=0x101;return true;}
  } executor;CollisionExtendedScene s;s.bound=s.c8Enabled=true;auto shape=line();auto q=query(shape);q.c9=false;q.filter.options=8;q.filter.bucketMask=3;
  for(uint bucket=0;bucket<2;++bucket)for(uint family=0;family<2;++family){CollisionExtendedShape p;p.identity=20+s.shapes.size();p.flags=0x402;const uint id=s.shapes.size();s.shapes.push_back(p);leaf(s.shapeTrees[family][bucket],id);}
  uint32 out=0;TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT_EQUALS(out,1U);TS_ASSERT_EQUALS(executor.ids.size(),4U);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(executor.ids[i],20+i);
 }
 void testC9SubtreeGlobalBoundsGatePrecedesItsLeafLanes() {
  using namespace Reevengi::HD;CollisionExtendedScene s;CollisionStaticRegistry roots;SbcCollision resource;populate(s,roots,resource);auto shape=line();auto q=query(shape);q.filter.options=0;q.c8=false;s.finalEntries.clear();s.models[0].meshes[0].trees[0].bounds={Math::Vector3d(100,100,100),Math::Vector3d(200,200,200)};Recorder executor;uint32 out=99;
  TS_ASSERT(queryCollisionExtended(s,q,executor,out));TS_ASSERT_EQUALS(out,0U);TS_ASSERT(executor.calls.empty());
 }

};
