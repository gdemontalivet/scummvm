/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionlinescene.h"
class HDCollisionLineSceneTestSuite:public CxxTest::TestSuite {
 using Box=Reevengi::HD::CollisionBox;
 static Box box(float y=0){return {Math::Vector3d(-20,y-1,-20),Math::Vector3d(20,y+1,20)};}
 static Box wide(){return {Math::Vector3d(-20,-20,-20),Math::Vector3d(20,20,20)};}
 static void leaf(Reevengi::HD::CollisionRegistryTree &tree,uint id){uint handle=~0U;insertCollisionRegistryLeaf(tree,wide(),id,handle);}
 static Reevengi::HD::SbcCollision sbc(){
  using namespace Reevengi::HD;SbcCollision s;s.objectBounds=box();s.mesh.minimum=s.objectBounds.minimum;s.mesh.maximum=s.objectBounds.maximum;s.trees[0].bounds=box();s.trees[0].nodes.resize(1);auto &node=s.trees[0].nodes[0];node.flags=0x10;node.bounds[0]=box();
  s.mesh.vertices.push_back(Math::Vector3d(-10,0,-10));s.mesh.vertices.push_back(Math::Vector3d(-10,0,10));s.mesh.vertices.push_back(Math::Vector3d(10,0,-10));
  SceneTriangle t;t.vertex[0]=0;t.vertex[1]=1;t.vertex[2]=2;t.surfaceNormal=Math::Vector3d(0,1,0);s.mesh.triangles.push_back(t);CollisionPair p;p.face[1]=65535;p.category=1;p.attribute=7;s.pairs.push_back(p);return s;
 }
 static Reevengi::HD::CollisionPreparedLine line(){using namespace Reevengi::HD;CollisionPreparedLine q;prepareCollisionLine(Math::Vector3d(-2,10,-2),Math::Vector3d(-2,-10,-2),false,false,sourceCollisionLineConfig(),q);return q;}
 static Reevengi::HD::CollisionExtendedQuery query(const Reevengi::HD::CollisionPreparedLine &shape){Reevengi::HD::CollisionExtendedQuery q;q.shape=&shape;q.filter.options=15;q.filter.groupMask=q.filter.bucketMask=q.filter.triangleMask=1;return q;}
 struct Fixture {
  Reevengi::HD::SbcCollision resource=sbc();Reevengi::HD::CollisionStaticRegistry roots;
  Reevengi::HD::CollisionExtendedScene extended;Reevengi::HD::CollisionLineScene scene;
  Reevengi::HD::CollisionLineModelResource model;
  Fixture(){
   using namespace Reevengi::HD;extended.bound=extended.c8Enabled=extended.c9Enabled=true;extended.roots=&roots;scene.registries=&extended;
   CollisionStaticProxy p;p.identity=11;p.objectIdentity=12;p.enabled=p.objectEnabled=true;p.groupMask=p.bucketMask=1;p.resource=&resource;uint h;addCollisionProxy(roots,p,0,h);
   CollisionSecondaryObject o;o.identity=22;o.proxy=0;o.enabled=true;o.frame.transformed=true;o.frame.matrix[0].value[13]=2;o.frame.inverse[0].value[13]=-2;extended.secondary.push_back(o);leaf(extended.secondaryTrees[0][0],0);
   CollisionLineSecondaryResource sr;sr.identity=22;sr.proxy=11;sr.resource=&resource;scene.secondary.push_back(sr);
   CollisionExtendedShape shape;shape.identity=33;shape.flags=0x402;extended.shapes.push_back(shape);leaf(extended.shapeTrees[0][0],0);
   CollisionLineShapeResource shapes;shapes.identity=33;shapes.groupMask=shapes.bucketMask=1;shapes.bounds=wide();CollisionLineShapePrimitive primitive;primitive.enabled=true;primitive.category=1;primitive.bounds=wide();primitive.shape.kind=5;primitive.shape.data.push_back(-2);primitive.shape.data.push_back(5);primitive.shape.data.push_back(-2);primitive.shape.data.push_back(1);shapes.primitives.push_back(primitive);scene.shapes.push_back(shapes);
   CollisionExtendedModel m;m.identity=44;m.owner=99;m.flags=0x402;m.groupMask=m.bucketMask=1;m.modelPresent=m.renderDataPresent=m.enabled=true;CollisionExtendedMesh mesh;mesh.enabled=true;mesh.primitiveCount=1;CollisionTree tree;tree.bounds=box(8);tree.nodes.resize(1);tree.nodes[0].flags=0x10;tree.nodes[0].bounds[0]=box(8);mesh.trees.push_back(tree);m.meshes.push_back(mesh);extended.models.push_back(m);leaf(extended.modelTree,0);
   model.posedVertices.push_back(Math::Vector3d(-10,8,-10));model.posedVertices.push_back(Math::Vector3d(10,8,-10));model.posedVertices.push_back(Math::Vector3d(-10,8,10));model.primitives.resize(2);model.primitives[1].vertex[1]=1;model.primitives[1].vertex[2]=2;model.primitives[1].material=1;model.materialCategories.push_back(1);model.materialCategories.push_back(2);model.meshes.resize(1);model.meshes[0].primitiveMap.push_back(1);model.meshes[0].subtrees.resize(1);CollisionLineModelBinding binding;binding.identity=44;binding.resource=&model;scene.models.push_back(binding);
   CollisionExtendedFinalEntry final;final.identity=55;final.enabled=final.resourcePresent=true;extended.finalEntries.push_back(final);
  }
 };
 struct Host:Reevengi::HD::CollisionLineSceneHost {
  Common::Array<Reevengi::HD::CollisionLineScenePrimitive> calls;uint finalCalls=0;bool allow=true,valid=true,terrain=true;
  Reevengi::HD::CollisionLineSceneKind prior=Reevengi::HD::kCollisionLineNone;int face=-1;
  bool acceptLinePrimitive(const Reevengi::HD::CollisionLineScenePrimitive &p,bool &accepted)override{calls.push_back(p);if(!valid)return false;accepted=allow && (face<0 || int(p.owner.face)==face);return true;}
  bool executeFinalLineTerrain(const Reevengi::HD::CollisionExtendedQuery &q,const Reevengi::HD::CollisionExtendedCandidate &c,const Math::Vector3d &,Reevengi::HD::CollisionLineSceneResult &out,uint32 &bits)override{
   using namespace Reevengi::HD;++finalCalls;prior=out.owner.kind;if(!valid)return false;if(!terrain){bits=0;return true;}
   // Explicit populated fixture owner supplies an actual flat terrain cell.
   CollisionPreparedLineHeightCell cell;cell.flat=true;cell.corners[0]=Math::Vector3d(-10,9,-10);cell.corners[1]=Math::Vector3d(-10,9,10);cell.corners[2]=Math::Vector3d(10,9,-10);cell.corners[3]=Math::Vector3d(10,9,10);bool accepted=false;
   if(!accumulateCollisionLineHeightCell(cell,*q.shape,out.contact,accepted))return false;
   if(accepted){out.owner=CollisionLineSceneIdentity();out.owner.kind=kCollisionLineFinal;out.owner.identity=c.identity;out.owner.globalIndex=c.globalIndex;}bits=accepted ? 1:0;return true;
  }
 };
 static Math::Vector3d padding(){return Math::Vector3d(1,1,1);}
public:
 void testPopulatedAllStagesShareNearestAndFullPayload(){
  using namespace Reevengi::HD;Fixture f;auto shape=line();auto q=query(shape);Host host;CollisionLineSceneResult out;out.contact.travel=123;uint32 bits=77;
  TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),&host,out,bits));TS_ASSERT_EQUALS(bits,1U);TS_ASSERT_EQUALS(host.finalCalls,1U);TS_ASSERT_EQUALS(host.prior,kCollisionLineC9);
  TS_ASSERT_EQUALS(out.owner.kind,kCollisionLineFinal);TS_ASSERT_EQUALS(out.owner.identity,55U);TS_ASSERT_DELTA(out.contact.selected.fraction,.05f,1e-6f);TS_ASSERT_EQUALS(out.contact.selected.point,Math::Vector3d(-2,9,-2));
  TS_ASSERT_DELTA(out.contact.travel,4.f,1e-6f);TS_ASSERT(out.contact.travelAssigned);TS_ASSERT(out.contact.initialContact);TS_ASSERT(!out.contact.customScope);
 }
 void testMissingFinalAndPrimitiveOwnersRefuseAtomically(){
  using namespace Reevengi::HD;Fixture f;auto shape=line();auto q=query(shape);CollisionLineSceneResult out;out.owner.identity=77;out.contact.travel=123;uint32 bits=99;
  TS_ASSERT(!queryCollisionLineScene(f.scene,q,padding(),nullptr,out,bits));TS_ASSERT_EQUALS(out.owner.identity,77U);TS_ASSERT_EQUALS(out.contact.travel,123.f);TS_ASSERT_EQUALS(bits,99U);
  f.extended.finalEntries.clear();q.primitiveFilter=true;TS_ASSERT(!queryCollisionLineScene(f.scene,q,padding(),nullptr,out,bits));TS_ASSERT_EQUALS(out.owner.identity,77U);TS_ASSERT_EQUALS(bits,99U);
 }
 void testModelRawMaterialAndMetadataRemainDistinct(){
  using namespace Reevengi::HD;Fixture f;f.extended.finalEntries.clear();auto shape=line();auto q=query(shape);Host host;CollisionLineSceneResult out;uint32 bits=0;
  TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),&host,out,bits));TS_ASSERT_EQUALS(out.owner.kind,kCollisionLineC9);TS_ASSERT_EQUALS(out.owner.rawPrimitive,0U);TS_ASSERT_EQUALS(out.owner.geometryPrimitive,1U);TS_ASSERT_EQUALS(out.owner.material,0U);TS_ASSERT_EQUALS(out.owner.mesh,0U);TS_ASSERT_EQUALS(out.owner.tree,0U);TS_ASSERT_DELTA(out.contact.selected.fraction,.1f,1e-6f);TS_ASSERT(out.contact.customScope);
 }
 void testSecondaryFrameAndSbcPreserveUnwrittenPayload(){
  using namespace Reevengi::HD;Fixture f;f.extended.finalEntries.clear();f.extended.c8Enabled=f.extended.c9Enabled=false;auto shape=line();auto q=query(shape);CollisionLineSceneResult out;out.contact.separation=-7;out.contact.travel=123;out.contact.initialContact=out.contact.travelAssigned=true;uint32 bits=0;
  TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),nullptr,out,bits));TS_ASSERT_EQUALS(out.owner.kind,kCollisionLineSecondary);TS_ASSERT_EQUALS(out.owner.identity,22U);TS_ASSERT_EQUALS(out.owner.proxy,11U);TS_ASSERT_EQUALS(out.owner.subobject,22U);TS_ASSERT(out.owner.frame.transformed);TS_ASSERT_EQUALS(out.owner.frame.stationary,0U);TS_ASSERT_EQUALS(out.contact.selected.point,Math::Vector3d(-2,0,-2));TS_ASSERT_DELTA(out.contact.selected.fraction,.4f,1e-6f);TS_ASSERT_EQUALS(out.contact.separation,-7.f);TS_ASSERT_EQUALS(out.contact.travel,123.f);TS_ASSERT(out.contact.initialContact);TS_ASSERT(out.contact.customScope);
 }
 void testBoundEmptyIsValidAndUnboundIsNotClear(){
  using namespace Reevengi::HD;CollisionStaticRegistry roots;CollisionExtendedScene registry;registry.bound=true;registry.roots=&roots;CollisionLineScene scene;scene.registries=&registry;auto shape=line();auto q=query(shape);CollisionLineSceneResult out;out.owner.identity=77;uint32 bits=99;
  TS_ASSERT(queryCollisionLineScene(scene,q,padding(),nullptr,out,bits));TS_ASSERT_EQUALS(bits,0U);TS_ASSERT_EQUALS(out.owner.identity,77U);registry.bound=false;bits=99;TS_ASSERT(!queryCollisionLineScene(scene,q,padding(),nullptr,out,bits));TS_ASSERT_EQUALS(bits,99U);
 }
 void testMissingOrDuplicateReachedGeometryAndUnsupportedShapeRefuse(){
  using namespace Reevengi::HD;Fixture f;f.extended.finalEntries.clear();auto shape=line();auto q=query(shape);CollisionLineSceneResult out;out.owner.identity=77;uint32 bits=99;
  f.scene.shapes[0].primitives[0].shape.kind=10;TS_ASSERT(!queryCollisionLineScene(f.scene,q,padding(),nullptr,out,bits));TS_ASSERT_EQUALS(out.owner.identity,77U);TS_ASSERT_EQUALS(bits,99U);
  f.scene.shapes[0].primitives[0].shape.kind=5;f.scene.models.clear();TS_ASSERT(!queryCollisionLineScene(f.scene,q,padding(),nullptr,out,bits));TS_ASSERT_EQUALS(out.owner.identity,77U);
  f.extended.c9Enabled=false;f.scene.shapes.push_back(f.scene.shapes[0]);TS_ASSERT(!queryCollisionLineScene(f.scene,q,padding(),nullptr,out,bits));TS_ASSERT_EQUALS(out.owner.identity,77U);
 }
 void testC8ContainerMaskIgnoreMaterialAndPredicateGates(){
  using namespace Reevengi::HD;Fixture f;f.extended.finalEntries.clear();f.extended.c9Enabled=false;f.extended.secondaryTrees[0][0]=CollisionRegistryTree();auto shape=line();auto q=query(shape);q.filter.options=8;CollisionLineSceneResult out;uint32 bits=0;Host host;
  q.filter.ignoreKind=2;q.filter.ignoredProxy=33;TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),&host,out,bits));TS_ASSERT(!out.contact.selected.hit);
  q.filter.ignoreKind=0;f.scene.shapes[0].groupMask=0;TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),&host,out,bits));TS_ASSERT(!out.contact.selected.hit);
  f.scene.shapes[0].groupMask=1;f.scene.shapes[0].primitives[0].category=2;q.primitiveFilter=true;TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),&host,out,bits));TS_ASSERT(host.calls.empty());
  f.scene.shapes[0].primitives[0].category=1;host.allow=false;TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),&host,out,bits));TS_ASSERT_EQUALS(host.calls.size(),1U);TS_ASSERT(!out.contact.selected.hit);
  host.allow=true;TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),&host,out,bits));TS_ASSERT_EQUALS(out.owner.kind,kCollisionLineC8);TS_ASSERT_EQUALS(out.owner.variant,33U);TS_ASSERT_EQUALS(out.owner.primitive,0U);TS_ASSERT_DELTA(out.contact.selected.fraction,.2f,1e-6f);
 }
 void testSbcPairPredicateSelectsSingletonBeforeReadingRejectedFace(){
  using namespace Reevengi::HD;Fixture f;f.extended.finalEntries.clear();f.extended.c8Enabled=f.extended.c9Enabled=false;f.extended.secondaryTrees[0][0]=CollisionRegistryTree();
  f.resource.pairs[0].face[1]=1;f.resource.mesh.triangles.push_back(f.resource.mesh.triangles[0]);f.resource.mesh.triangles[0].vertex[0]=9999;
  auto shape=line();auto q=query(shape);q.primitiveFilter=true;Host host;host.face=1;CollisionLineSceneResult out;uint32 bits=0;
  TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),&host,out,bits));TS_ASSERT_EQUALS(host.calls.size(),2U);if(host.calls.size()!=2)return;TS_ASSERT_EQUALS(host.calls[0].owner.face,0U);TS_ASSERT_EQUALS(host.calls[1].owner.face,1U);TS_ASSERT_EQUALS(out.owner.face,1U);TS_ASSERT_EQUALS(out.owner.pair,0U);TS_ASSERT_EQUALS(out.owner.material,7U);TS_ASSERT(out.contact.customScope);
 }
 void testOverrideChangesCullingWithoutReplacingActualLine(){
  using namespace Reevengi::HD;Fixture f;f.extended.finalEntries.clear();f.extended.c8Enabled=f.extended.c9Enabled=false;f.extended.secondaryTrees[0][0]=CollisionRegistryTree();auto shape=line(),broad=line(),geometry=line();auto q=query(shape);q.overrideShape=true;q.registryOverride=&broad;q.geometryOverride=&geometry;
  geometry.query.origin=Math::Vector3d(999,999,999);geometry.query.movement=Math::Vector3d(1,0,0);geometry.query.direction=Math::Vector3d(1,0,0);
  CollisionLineSceneResult out;uint32 bits=0;TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),nullptr,out,bits));TS_ASSERT_EQUALS(out.owner.kind,kCollisionLineRoot);TS_ASSERT_EQUALS(out.contact.selected.point,Math::Vector3d(-2,0,-2));TS_ASSERT_EQUALS(out.contact.selected.fraction,.5f);
 }
 void testFinalRefusalAfterEarlierCallbacksKeepsCallerResult(){
  using namespace Reevengi::HD;Fixture f;auto shape=line();auto q=query(shape);Host host;host.valid=false;CollisionLineSceneResult out;out.owner.identity=77;uint32 bits=99;
  TS_ASSERT(!queryCollisionLineScene(f.scene,q,padding(),&host,out,bits));TS_ASSERT_EQUALS(host.finalCalls,1U);TS_ASSERT_EQUALS(host.prior,kCollisionLineC9);TS_ASSERT_EQUALS(out.owner.identity,77U);TS_ASSERT_EQUALS(bits,99U);
 }
 void testCrossFamilyEqualFractionsUseEachSourcesOrdering(){
  using namespace Reevengi::HD;Fixture f;f.extended.finalEntries.clear();f.extended.c9Enabled=false;f.extended.secondary[0].frame.transformed=false;
  f.scene.shapes[0].primitives[0].shape.data[1]=-1;auto shape=line();auto q=query(shape);CollisionLineSceneResult out;uint32 bits=0;
  TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),nullptr,out,bits));TS_ASSERT_EQUALS(out.owner.kind,kCollisionLineSecondary);TS_ASSERT_EQUALS(out.contact.selected.fraction,.5f);
  // Generic C8 rejects equal positive fractions; C9 singleton replaces them.
  f.extended.c9Enabled=true;for(auto &v:f.model.posedVertices)v.getData()[1]=0;
  CollisionLineSceneResult next;TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),nullptr,next,bits));TS_ASSERT_EQUALS(next.owner.kind,kCollisionLineC9);TS_ASSERT_EQUALS(next.contact.selected.fraction,.5f);
 }
 void testOrderedPrimitiveCallbacksAndFrameAwareC8(){
  using namespace Reevengi::HD;Fixture f;f.extended.finalEntries.clear();auto shape=line();auto q=query(shape);q.primitiveFilter=true;Host host;CollisionLineSceneResult out;uint32 bits=0;
  TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),&host,out,bits));TS_ASSERT_EQUALS(host.calls.size(),4U);if(host.calls.size()!=4)return;
  TS_ASSERT_EQUALS(host.calls[0].owner.kind,kCollisionLineRoot);TS_ASSERT_EQUALS(host.calls[1].owner.kind,kCollisionLineSecondary);TS_ASSERT_EQUALS(host.calls[2].owner.kind,kCollisionLineC8);TS_ASSERT_EQUALS(host.calls[3].owner.kind,kCollisionLineC9);
  TS_ASSERT_EQUALS(host.calls[3].owner.rawPrimitive,0U);TS_ASSERT_EQUALS(host.calls[3].owner.material,0U);
  f.extended.c9Enabled=false;q.primitiveFilter=false;f.scene.shapes[0].frame.transformed=true;f.scene.shapes[0].frame.matrix[0].value[13]=2;f.scene.shapes[0].frame.inverse[0].value[13]=-2;
  CollisionLineSceneResult transformed;TS_ASSERT(queryCollisionLineScene(f.scene,q,padding(),nullptr,transformed,bits));TS_ASSERT_EQUALS(transformed.owner.kind,kCollisionLineC8);TS_ASSERT(transformed.owner.frame.transformed);TS_ASSERT_DELTA(transformed.contact.selected.fraction,.1f,1e-6f);TS_ASSERT_EQUALS(transformed.contact.selected.point,Math::Vector3d(-2,6,-2));
 }

};
