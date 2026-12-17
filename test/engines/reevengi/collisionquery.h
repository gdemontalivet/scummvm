/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionquery.h"
class HDCollisionRootQueryTestSuite : public CxxTest::TestSuite {
 Reevengi::HD::SbcCollision floor(float y=0) {
  using namespace Reevengi::HD;SbcCollision s;s.mesh.vertices.push_back(Math::Vector3d(0,y,0));s.mesh.vertices.push_back(Math::Vector3d(0,y,20));s.mesh.vertices.push_back(Math::Vector3d(20,y,0));SceneTriangle f;f.vertex[0]=0;f.vertex[1]=1;f.vertex[2]=2;f.surfaceNormal=Math::Vector3d(0,1,0);s.mesh.triangles.push_back(f);s.objectBounds.minimum=s.mesh.minimum=Math::Vector3d(0,y,0);s.objectBounds.maximum=s.mesh.maximum=Math::Vector3d(20,y,20);CollisionTreeNode node;node.flags=0x10;node.bounds[0]=s.objectBounds;s.trees[0].nodes.push_back(node);s.trees[0].bounds=s.objectBounds;CollisionPair pair;pair.face[1]=65535;pair.category=0x6100;s.pairs.push_back(pair);return s;
 }
 bool add(Reevengi::HD::CollisionStaticRegistry &r,const Reevengi::HD::SbcCollision &s,uint identity,uint &handle) {
  using namespace Reevengi::HD;CollisionStaticProxy p;p.identity=identity;p.objectIdentity=identity+100;p.enabled=p.objectEnabled=true;p.groupMask=1;p.resource=&s;return addCollisionProxy(r,p,0,handle);
 }
 Reevengi::HD::CollisionRegistryFilter filter(){Reevengi::HD::CollisionRegistryFilter f;f.options=7;f.bucketMask=f.groupMask=1;f.triangleMask=0x6100;return f;}
 Reevengi::HD::CollisionSurfaceRules rules(){Reevengi::HD::CollisionSurfaceRules r;r.upperY=.7f;r.middleY=.3f;r.lowerY=-.3f;return r;}
 bool query(const Reevengi::HD::CollisionStaticRegistry &r,const Reevengi::HD::CollisionSphereQuery &q,Reevengi::HD::CollisionRootSphereResult &out,bool recovery=false,uint slot=0){return queryCollisionRootSphere(r,filter(),q,slot,2,rules(),0,.01f,false,recovery,out);}
public:
 void testTranslatedContactRetainsFrameAndBaseDistinctFromSphereCenter() {
  using namespace Reevengi::HD;auto s=floor();CollisionStaticRegistry r;uint handle;TS_ASSERT(add(r,s,10,handle));CollisionTransform m;m.value[12]=100;m.value[13]=10;TS_ASSERT(updateCollisionProxyFrame(r,handle,&m,1));CollisionSphereQuery q;q.position=Math::Vector3d(102,12,2);q.offset=Math::Vector3d(3,1,3);q.movement=Math::Vector3d(0,-5,0);q.radius=1;
  for(bool recovery:{false,true}){CollisionRootSphereResult out;out.variant=33;TS_ASSERT(query(r,q,out,recovery));TS_ASSERT_EQUALS(out.variant,0U);TS_ASSERT(out.selected.object.selected.hit);TS_ASSERT_EQUALS(out.selected.proxy,10U);TS_ASSERT_EQUALS(out.selected.subobject,110U);TS_ASSERT_EQUALS(out.position,Math::Vector3d(2,2,2));TS_ASSERT_EQUALS(out.movement,q.movement);TS_ASSERT_EQUALS(out.frame.matrix[0].value[12],100);TS_ASSERT_EQUALS(out.selected.object.selected.contact.point.y(),0);TS_ASSERT_DELTA(out.selected.object.selected.sweep.fraction,.4f,.00001f);}
 }
 void testStaticFirstThenDynamicRetainsNearestObjectAndRawNormal() {
  using namespace Reevengi::HD;auto a=floor(),b=floor();CollisionStaticRegistry r;uint one,two;TS_ASSERT(add(r,a,1,one));TS_ASSERT(add(r,b,2,two));CollisionTransform m;m.value[13]=1;TS_ASSERT(updateCollisionProxyFrame(r,two,&m,1));CollisionSphereQuery q;q.position=Math::Vector3d(5,3,5);q.radius=1;q.movement=Math::Vector3d(0,-5,0);CollisionRootSphereResult out;
  TS_ASSERT(query(r,q,out));TS_ASSERT_EQUALS(out.selected.proxy,2U);TS_ASSERT_EQUALS(out.selected.object.selected.plane.offset,0);TS_ASSERT_EQUALS(out.selected.object.selected.sweep.outwardNormal,Math::Vector3d(0,1,0));TS_ASSERT_EQUALS(out.frame.matrix[0].value[13],1);
  const auto kept=out;r.proxies[two].enabled=false;q.position.x()=500;TS_ASSERT(query(r,q,out));TS_ASSERT_EQUALS(out.selected.proxy,kept.selected.proxy);TS_ASSERT_EQUALS(out.frame.matrix[0].value[13],1);TS_ASSERT_EQUALS(out.selected.object.selected.sweep.outwardNormal,kept.selected.object.selected.sweep.outwardNormal);
 }
 void testMidpointAndPreviousSlotsUseTheirOwnQueryOrigin() {
  using namespace Reevengi::HD;auto s=floor();CollisionStaticRegistry r;uint handle;TS_ASSERT(add(r,s,1,handle));CollisionTransform m;m.value[13]=10;TS_ASSERT(updateCollisionProxyFrame(r,handle,&m,0));m.value[13]=12;TS_ASSERT(updateCollisionProxyFrame(r,handle,&m,0));CollisionSphereQuery q;q.position=Math::Vector3d(5,13,5);q.radius=1;q.movement=Math::Vector3d(0,-5,0);
  for(uint slot=0;slot<3;++slot){CollisionRootSphereResult out;TS_ASSERT(query(r,q,out,false,slot));TS_ASSERT(out.selected.object.selected.hit);TS_ASSERT_EQUALS(out.frame.matrix[0].value[13],12-float(slot));TS_ASSERT_EQUALS(out.position.y(),1+float(slot));}
 }
 void testObjectIgnoreDisableAndProfileGate() {
  using namespace Reevengi::HD;auto s=floor();CollisionStaticRegistry r;uint handle;TS_ASSERT(add(r,s,1,handle));CollisionTransform m;TS_ASSERT(updateCollisionProxyFrame(r,handle,&m,1));CollisionSphereQuery q;q.position=Math::Vector3d(5,3,5);q.radius=1;q.movement=Math::Vector3d(0,-5,0);CollisionRootSphereResult out;auto f=filter();f.ignoreKind=1;f.ignoredObject=101;
  TS_ASSERT(queryCollisionRootSphere(r,f,q,0,2,rules(),0,.01f,false,false,out));TS_ASSERT(!out.selected.object.selected.hit);f.ignoreKind=0;r.proxies[handle].objectExcluded=true;TS_ASSERT(query(r,q,out));TS_ASSERT(!out.selected.object.selected.hit);r.proxies[handle].objectExcluded=false;r.proxies[handle].objectEnabled=false;TS_ASSERT(query(r,q,out));TS_ASSERT(!out.selected.object.selected.hit);
  f.options=3;out.selected.proxy=99;TS_ASSERT(queryCollisionRootSphere(r,f,q,0,2,rules(),0,.01f,false,false,out));TS_ASSERT_EQUALS(out.selected.proxy,99U);
 }
 void testFailureAfterEarlierContactConservesWholeResult() {
  using namespace Reevengi::HD;auto a=floor(),bad=floor();CollisionStaticRegistry r;uint one,two;TS_ASSERT(add(r,a,1,one));TS_ASSERT(add(r,bad,2,two));CollisionTransform m;TS_ASSERT(updateCollisionProxyFrame(r,two,&m,1));bad.mesh.triangles[0].vertex[2]=999;CollisionSphereQuery q;q.position=Math::Vector3d(5,3,5);q.radius=1;q.movement=Math::Vector3d(0,-5,0);CollisionRootSphereResult out;out.selected.proxy=77;out.position=Math::Vector3d(8,9,10);out.frame.matrix[0].value[12]=123;
  TS_ASSERT(!query(r,q,out));TS_ASSERT_EQUALS(out.selected.proxy,77U);TS_ASSERT_EQUALS(out.position,Math::Vector3d(8,9,10));TS_ASSERT_EQUALS(out.frame.matrix[0].value[12],123);TS_ASSERT(!out.selected.object.selected.hit);
 }
 void testUnboundExtendedNarrowProfilesAndInvalidSlotsRefuse() {
  using namespace Reevengi::HD;CollisionStaticRegistry r;CollisionSphereQuery q;q.radius=1;CollisionRootSphereResult out;out.selected.proxy=77;for(uint kind:{1U,2U}){q.frameKind=kind;TS_ASSERT(!query(r,q,out));TS_ASSERT_EQUALS(out.selected.proxy,77U);}q.frameKind=0;TS_ASSERT(!query(r,q,out,false,3));TS_ASSERT_EQUALS(out.selected.proxy,77U);
 }
 void testMissDoesNotPublishConvertedPriorNormal() {
  using namespace Reevengi::HD;auto s=floor();CollisionRootSphereResult out;out.frame.transformed=true;out.frame.matrix[0].value[5]=2;out.selected.object.selected.sweep.outwardNormal=Math::Vector3d(0,3,0);out.selected.object.selected.sweep.fraction=.1f;
  CollisionStaticRegistry r;uint handle;TS_ASSERT(add(r,s,1,handle));CollisionSphereQuery q;q.position=Math::Vector3d(5,10,5);q.radius=1;q.movement=Math::Vector3d(0,-1,0);TS_ASSERT(query(r,q,out));TS_ASSERT_EQUALS(out.selected.object.selected.sweep.outwardNormal,Math::Vector3d(0,3,0));TS_ASSERT_EQUALS(out.frame.matrix[0].value[5],2);
 }
 void testAcceptedLocalNormalIsConvertedAgainBeforeTheNextTriangle() {
  using namespace Reevengi::HD;auto s=floor();s.mesh.vertices[0]=Math::Vector3d();s.mesh.vertices[1]=Math::Vector3d(0,20,0);s.mesh.vertices[2]=Math::Vector3d(0,0,20);s.mesh.triangles[0].surfaceNormal=Math::Vector3d(1,0,0);s.mesh.triangles.push_back(s.mesh.triangles[0]);s.pairs.push_back(s.pairs[0]);s.pairs[1].face[0]=1;
  CollisionBox box{Math::Vector3d(-10,-10,-10),Math::Vector3d(30,30,30)};auto &node=s.trees[0].nodes[0];node.flags=0x2010;node.child[1]=1;node.bounds[0]=node.bounds[1]=box;
  CollisionQueryFrame frame;frame.transformed=true;frame.matrix[0].value[0]=frame.matrix[0].value[5]=0;frame.matrix[0].value[1]=1;frame.matrix[0].value[4]=-1;
  for(bool recovery:{false,true}){SbcSphereResult out;bool changed=false;const bool valid=recovery ? querySbcSphereRecovery(s,box,Math::Vector3d(3,5,5),1,Math::Vector3d(-5,0,0),0x6100,rules(),0,.01f,false,out,&changed,nullptr,&frame):querySbcSphere(s,box,Math::Vector3d(3,5,5),1,Math::Vector3d(-5,0,0),0x6100,rules(),0,.01f,false,out,&changed,nullptr,&frame);
   TS_ASSERT(valid);TS_ASSERT(changed);TS_ASSERT_EQUALS(out.face,0U);TS_ASSERT_EQUALS(out.selected.sweep.outwardNormal,Math::Vector3d(1,0,0));}
 }
};
