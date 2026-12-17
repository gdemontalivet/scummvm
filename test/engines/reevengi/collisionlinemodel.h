/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionlinemodel.h"
#include "engines/reevengi/hd/collisionextended.h"
class HDCollisionLineModelTestSuite:public CxxTest::TestSuite {
 static Reevengi::HD::CollisionLineModelResource resource() {
  using namespace Reevengi::HD;CollisionLineModelResource r;
  r.posedVertices.push_back(Math::Vector3d(-10,-10,0));r.posedVertices.push_back(Math::Vector3d(0,10,0));r.posedVertices.push_back(Math::Vector3d(10,-10,0));
  r.primitives.resize(2);r.primitives[0].material=0;r.primitives[1].material=1;
  r.primitives[1].vertex[0]=0;r.primitives[1].vertex[1]=1;r.primitives[1].vertex[2]=2;
  r.materialCategories.push_back(0x400);r.materialCategories.push_back(0x100);
  r.meshes.resize(1);r.meshes[0].primitiveMap.push_back(1);r.meshes[0].subtrees.resize(1);return r;
 }
 static Reevengi::HD::CollisionPreparedLine line(bool reverse=false,bool two=false) {
  using namespace Reevengi::HD;CollisionPreparedLine q;
  prepareCollisionLine(Math::Vector3d(0,0,reverse ? -10:10),Math::Vector3d(0,0,reverse ? 10:-10),two,false,sourceCollisionLineConfig(),q);return q;
 }
 struct Host:Reevengi::HD::CollisionLineModelHost {
  bool valid=true,allow=true;uint calls=0,raw=~0U,material=~0U;
  bool acceptModelPrimitive(uint,uint,uint,uint rawIndex,uint mat,bool &accepted) override {
   ++calls;raw=rawIndex;material=mat;if(!valid)return false;accepted=allow;return true;
  }
 };
public:
 void testPrimitiveMapSwapsWindingAndMaterialUsesRawIndex() {
  using namespace Reevengi::HD;const auto r=resource();CollisionLineModelTriangle t;
  TS_ASSERT(resolveCollisionLineModelTriangle(r,0,0,t));TS_ASSERT_EQUALS(t.geometryPrimitive,1U);
  TS_ASSERT_EQUALS(t.vertices[0],r.posedVertices[0]);TS_ASSERT_EQUALS(t.vertices[1],r.posedVertices[2]);TS_ASSERT_EQUALS(t.vertices[2],r.posedVertices[1]);
  TS_ASSERT_EQUALS(t.normal,Math::Vector3d(0,0,1));CollisionLineModelResult out;bool accepted=false;
  TS_ASSERT(executeCollisionLineModelPrimitive(r,0,0,0,line(),Math::Vector3d(1,1,1),0x400,false,nullptr,out,accepted));
  TS_ASSERT(accepted);TS_ASSERT_EQUALS(out.material,0U);TS_ASSERT_EQUALS(out.geometryPrimitive,1U);TS_ASSERT_EQUALS(out.rawPrimitive,0U);
  TS_ASSERT_EQUALS(out.contact.selected.point,Math::Vector3d());TS_ASSERT_EQUALS(out.contact.selected.fraction,.5f);
 }
 void testModelVerticesAreAlreadyPosedAndKeepCustomSelectionPayload() {
  using namespace Reevengi::HD;auto r=resource();for(auto &v:r.posedVertices)v+=Math::Vector3d(100,40,20);
  CollisionPreparedLine q;TS_ASSERT(prepareCollisionLine(Math::Vector3d(100,40,30),Math::Vector3d(100,40,10),false,false,sourceCollisionLineConfig(),q));
  CollisionLineModelResult out;out.contact.separation=-7;out.contact.travel=123;out.contact.travelAssigned=true;out.contact.initialContact=true;
  out.contact.selected.category=0xdeadbeef;bool accepted=false;
  TS_ASSERT(executeCollisionLineModelPrimitive(r,0,0,0,q,Math::Vector3d(1,1,1),0x400,false,nullptr,out,accepted));TS_ASSERT(accepted);
  TS_ASSERT_EQUALS(out.contact.selected.point,Math::Vector3d(100,40,20));TS_ASSERT(out.contact.customScope);
  TS_ASSERT_EQUALS(out.contact.separation,-7.f);TS_ASSERT_EQUALS(out.contact.travel,123.f);TS_ASSERT(out.contact.travelAssigned);TS_ASSERT(out.contact.initialContact);
  TS_ASSERT_EQUALS(out.contact.selected.category,0xdeadbeefU);
 }
 void testBackfaceCallbackAndEqualFractionFollowSourceSingleton() {
  using namespace Reevengi::HD;const auto r=resource();CollisionLineModelResult out;bool accepted=true;
  TS_ASSERT(executeCollisionLineModelPrimitive(r,0,0,0,line(true),Math::Vector3d(1,1,1),0x400,false,nullptr,out,accepted));TS_ASSERT(!accepted);
  out.contact.selected.fraction=.5f;
  TS_ASSERT(executeCollisionLineModelPrimitive(r,0,0,0,line(true,true),Math::Vector3d(1,1,1),0x400,false,nullptr,out,accepted));TS_ASSERT(accepted);
  TS_ASSERT_EQUALS(out.contact.selected.normal,Math::Vector3d(0,0,-1));
  out.contact.selected.fraction=.49f;accepted=true;
  TS_ASSERT(executeCollisionLineModelPrimitive(r,0,0,0,line(),Math::Vector3d(1,1,1),0x400,false,nullptr,out,accepted));TS_ASSERT(!accepted);
 }
 void testCategoryBeforePredicateBeforeGeometry() {
  using namespace Reevengi::HD;auto r=resource();r.meshes[0].primitiveMap[0]=999;Host h;CollisionLineModelResult out;bool accepted=true;
  TS_ASSERT(executeCollisionLineModelPrimitive(r,0,0,0,line(),Math::Vector3d(1,1,1),0x100,true,&h,out,accepted));TS_ASSERT(!accepted);TS_ASSERT_EQUALS(h.calls,0U);
  h.allow=false;accepted=true;
  TS_ASSERT(executeCollisionLineModelPrimitive(r,0,0,0,line(),Math::Vector3d(1,1,1),0x400,true,&h,out,accepted));TS_ASSERT(!accepted);TS_ASSERT_EQUALS(h.calls,1U);TS_ASSERT_EQUALS(h.raw,0U);TS_ASSERT_EQUALS(h.material,0U);
  h.allow=true;accepted=true;
  TS_ASSERT(!executeCollisionLineModelPrimitive(r,0,0,0,line(),Math::Vector3d(1,1,1),0x400,true,&h,out,accepted));TS_ASSERT(accepted);TS_ASSERT(!out.contact.selected.hit);
 }
 void testDegenerateEdgesCollinearityAndTinyAreaAreValidMisses() {
  using namespace Reevengi::HD;
  for(uint mode=0;mode<3;++mode){auto r=resource();
   if(mode==0)r.posedVertices[2]=r.posedVertices[0];
   if(mode==1){r.posedVertices[0]=Math::Vector3d();r.posedVertices[1]=Math::Vector3d(1,0,0);r.posedVertices[2]=Math::Vector3d(2,0,0);}
   if(mode==2){r.posedVertices[0]=Math::Vector3d();r.posedVertices[1]=Math::Vector3d(.01f,0,0);r.posedVertices[2]=Math::Vector3d(0,.01f,0);}
   CollisionLineModelResult out;out.contact.customScope=false;bool accepted=true;
   TS_ASSERT(executeCollisionLineModelPrimitive(r,0,0,0,line(),Math::Vector3d(1,1,1),0x400,false,nullptr,out,accepted));TS_ASSERT(!accepted);TS_ASSERT(!out.contact.customScope);TS_ASSERT(!out.contact.selected.hit);
  }
 }
 void testMissingOwnersAndInvalidIndicesRefuseWithoutPublishing() {
  using namespace Reevengi::HD;auto r=resource();CollisionLineModelResult out;out.mesh=99;out.contact.selected.point=Math::Vector3d(4,5,6);bool accepted=true;Host host;host.valid=false;
  TS_ASSERT(!executeCollisionLineModelPrimitive(r,0,0,0,line(),Math::Vector3d(1,1,1),0x400,true,nullptr,out,accepted));
  TS_ASSERT(!executeCollisionLineModelPrimitive(r,0,0,0,line(),Math::Vector3d(1,1,1),0x400,true,&host,out,accepted));
  r.meshes[0].subtrees[0].primitiveBase=~0U;
  TS_ASSERT(!executeCollisionLineModelPrimitive(r,0,0,0,line(),Math::Vector3d(1,1,1),0x400,false,nullptr,out,accepted));
  TS_ASSERT_EQUALS(out.mesh,99U);TS_ASSERT_EQUALS(out.contact.selected.point,Math::Vector3d(4,5,6));TS_ASSERT(accepted);
 }
 void testSubtreeBaseRemainsDistinctFromMeshAndMappedGeometry() {
  using namespace Reevengi::HD;auto r=resource();r.meshes[0].subtrees.resize(2);r.meshes[0].subtrees[1].primitiveBase=1;
  r.meshes[0].primitiveMap.push_back(1);CollisionLineModelResult out;bool accepted=false;
  TS_ASSERT(executeCollisionLineModelPrimitive(r,0,1,0,line(),Math::Vector3d(1,1,1),0x100,false,nullptr,out,accepted));TS_ASSERT(accepted);
  TS_ASSERT_EQUALS(out.tree,1U);TS_ASSERT_EQUALS(out.primitive,0U);TS_ASSERT_EQUALS(out.rawPrimitive,1U);TS_ASSERT_EQUALS(out.material,1U);
 }
};
