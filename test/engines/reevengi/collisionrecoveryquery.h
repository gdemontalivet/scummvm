/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionresponse.h"
class HDCollisionRecoveryQueryTestSuite : public CxxTest::TestSuite {
 Reevengi::HD::SbcCollision floor(float lo=0,float hi=20,uint32 category=0x6100) {
  using namespace Reevengi::HD;SbcCollision s;s.mesh.vertices.push_back(Math::Vector3d(lo,0,lo));s.mesh.vertices.push_back(Math::Vector3d(lo,0,hi));s.mesh.vertices.push_back(Math::Vector3d(hi,0,lo));SceneTriangle f;f.vertex[0]=0;f.vertex[1]=1;f.vertex[2]=2;f.surfaceNormal=Math::Vector3d(0,1,0);s.mesh.triangles.push_back(f);s.objectBounds.minimum=s.mesh.minimum=Math::Vector3d(lo,0,lo);s.objectBounds.maximum=s.mesh.maximum=Math::Vector3d(hi,0,hi);s.trees[0].bounds=s.objectBounds;CollisionTreeNode node;node.flags=0x10;node.bounds[0]=s.objectBounds;s.trees[0].nodes.push_back(node);CollisionPair pair;pair.face[1]=65535;pair.category=category;s.pairs.push_back(pair);return s;
 }
 bool add(Reevengi::HD::CollisionStaticRegistry &r,const Reevengi::HD::SbcCollision &s,uint bucket,uint &handle) {
  using namespace Reevengi::HD;CollisionStaticProxy p;p.identity=r.proxies.size()+1;p.objectIdentity=p.identity+100;p.enabled=p.objectEnabled=true;p.resource=&s;p.groupMask=1;return addCollisionProxy(r,p,bucket,handle);
 }
 Reevengi::HD::CollisionRegistryFilter filter() {Reevengi::HD::CollisionRegistryFilter f;f.options=7;f.groupMask=1;f.bucketMask=3;f.triangleMask=0x6100;return f;}
 Reevengi::HD::CollisionSurfaceRules rules(){Reevengi::HD::CollisionSurfaceRules r;r.upperY=.7f;r.middleY=.3f;r.lowerY=-.3f;return r;}
 Reevengi::HD::CollisionSphereQuery query(){Reevengi::HD::CollisionSphereQuery q;q.position=Math::Vector3d(5,3,5);q.radius=1;q.movement=Math::Vector3d(0,-5,0);return q;}
 struct Notice {uint calls=0;static void selected(void *owner,Reevengi::HD::CollisionSelectionScope &,uint32){++static_cast<Notice *>(owner)->calls;}};
public:
 void testRecoveryInitialOrderingSentinelIsAccepted() {
  using namespace Reevengi::HD;CollisionSweepSelection previous;previous.fraction=3.4028234663852886e+38f;bool accept=false;
  TS_ASSERT(acceptCollisionSweep(rules(),0,previous,.4f,0x6100,Math::Vector3d(0,-1,0),Math::Vector3d(0,1,0),.01f,accept));TS_ASSERT(accept);
 }
 void testConnectedQueryOffsetMovingScopeAndWorldReport() {
  using namespace Reevengi::HD;auto s=floor();CollisionStaticRegistry r;uint handle;TS_ASSERT(add(r,s,0,handle));CollisionTransform matrix;matrix.value[12]=95;matrix.value[13]=10;TS_ASSERT(updateCollisionProxyFrame(r,handle,&matrix,0));matrix.value[12]=100;TS_ASSERT(updateCollisionProxyFrame(r,handle,&matrix,0));
  CollisionSelectionContext c;c.query=query();c.query.position=Math::Vector3d(102,12,2);c.query.offset=Math::Vector3d(3,1,3);CollisionRecoveryState state;state.position=c.query.position+c.query.movement;Notice notice;CollisionSelectionCallbacks callbacks;callbacks.owner=&notice;callbacks.primary=Notice::selected;
  TS_ASSERT(recoverCollisionRootSphere(r,filter(),0,2,rules(),0,.01f,false,callbacks,true,c,state));TS_ASSERT_EQUALS(notice.calls,1U);TS_ASSERT_EQUALS(c.result.selected.proxy,1U);TS_ASSERT_EQUALS(c.result.frame.stationary,0);TS_ASSERT_EQUALS(c.result.variant,0U);TS_ASSERT_EQUALS(c.result.position,Math::Vector3d(2,2,2));TS_ASSERT_DELTA(c.result.selected.object.selected.sweep.fraction,.4f,.00001f);TS_ASSERT_DELTA(state.position.y(),10.1f,.00001f);TS_ASSERT_EQUALS(state.point,Math::Vector3d(105,10,5));TS_ASSERT_EQUALS(state.plane.offset,-10);TS_ASSERT_EQUALS(state.flags,1U);
 }
 void testStaticPreparationAffectsNextBucketButNotItsOwnTraversalSnapshot() {
  using namespace Reevengi::HD;auto first=floor(0,20,0x8000),target=floor(4,6);CollisionBox initial{Math::Vector3d(),Math::Vector3d()};
  for(uint bucket:{0U,1U}){CollisionStaticRegistry r;uint a,b;TS_ASSERT(add(r,first,0,a));TS_ASSERT(add(r,target,bucket,b));CollisionRootSphereResult result;TS_ASSERT(queryCollisionRootSphereFromBounds(r,filter(),query(),initial,0,2,rules(),0,.01f,false,true,result));TS_ASSERT_EQUALS(result.selected.object.selected.hit,bucket==1);if(bucket)TS_ASSERT_EQUALS(result.selected.proxy,2U);}
 }
 void testDisabledObjectDoesNotRewriteTheLaterBucketBounds() {
  using namespace Reevengi::HD;auto first=floor(0,20,0x8000),target=floor(4,6);CollisionStaticRegistry r;uint a,b;TS_ASSERT(add(r,first,0,a));TS_ASSERT(add(r,target,1,b));CollisionBox initial{Math::Vector3d(),Math::Vector3d()};r.proxies[a].objectEnabled=false;CollisionRootSphereResult result;
  TS_ASSERT(queryCollisionRootSphereFromBounds(r,filter(),query(),initial,0,2,rules(),0,.01f,false,true,result));TS_ASSERT(!result.selected.object.selected.hit);r.proxies[a].objectEnabled=true;r.proxies[a].objectExcluded=true;TS_ASSERT(queryCollisionRootSphereFromBounds(r,filter(),query(),initial,0,2,rules(),0,.01f,false,true,result));TS_ASSERT(!result.selected.object.selected.hit);
 }
 void testBucketSelectorRetainsFullRawProfileMaskAndRefusesInvalidBucket() {
  using namespace Reevengi::HD;auto s=floor();CollisionStaticRegistry r;uint handle;TS_ASSERT(add(r,s,0,handle));r.proxies[handle].bucketMask=2;Common::Array<uint> ids;TS_ASSERT(selectCollisionStaticBucket(r,filter(),0,s.objectBounds,ids));TS_ASSERT_EQUALS(ids.size(),1U);TS_ASSERT_EQUALS(ids[0],handle);ids[0]=77;TS_ASSERT(!selectCollisionStaticBucket(r,filter(),32,s.objectBounds,ids));TS_ASSERT_EQUALS(ids[0],77U);
 }
 void testObjectTreeHeaderCullsBeforeLeafCallbacks() {
  using namespace Reevengi::HD;auto s=floor();s.trees[0].bounds.minimum=s.trees[0].bounds.maximum=Math::Vector3d();CollisionStaticRegistry r;uint handle;TS_ASSERT(add(r,s,0,handle));CollisionRootSphereResult result;TS_ASSERT(queryCollisionRootSphere(r,filter(),query(),0,2,rules(),0,.01f,false,true,result));TS_ASSERT(!result.selected.object.selected.hit);
 }
 void testResetAndMissRetainRawPayloadAndPreviousReportWithoutNotification() {
  using namespace Reevengi::HD;CollisionStaticRegistry r;CollisionSelectionContext c;c.query=query();auto &s=c.result.selected.object.selected;s.hit=s.contact.hit=s.backSide=s.sweep.normalChanged=true;s.sweep.fraction=.2f;s.sweep.separation=-1;s.contact.point=Math::Vector3d(8,9,10);s.contact.travel=2;c.result.variant=99;CollisionRecoveryState state;state.flags=77;state.position=Math::Vector3d(20,30,40);state.reported=true;state.point=Math::Vector3d(1,2,3);Notice notice;CollisionSelectionCallbacks callbacks;callbacks.owner=&notice;callbacks.primary=Notice::selected;
  TS_ASSERT(recoverCollisionRootSphere(r,filter(),0,2,rules(),0,.01f,false,callbacks,true,c,state));TS_ASSERT_EQUALS(notice.calls,0U);TS_ASSERT_EQUALS(state.flags,0U);TS_ASSERT_EQUALS(state.position,Math::Vector3d(20,30,40));TS_ASSERT(state.reported);TS_ASSERT_EQUALS(state.point,Math::Vector3d(1,2,3));TS_ASSERT(s.hit);TS_ASSERT(!s.contact.hit);TS_ASSERT(!s.backSide);TS_ASSERT(!s.sweep.normalChanged);TS_ASSERT_EQUALS(s.sweep.fraction,3.4028234663852886e+38f);TS_ASSERT_EQUALS(s.contact.travel,3.4028234663852886e+38f);TS_ASSERT_EQUALS(s.contact.point,Math::Vector3d(8,9,10));TS_ASSERT_EQUALS(c.result.variant,99U);
 }
 void testLaterRefusalDoesNotNotifyOrPublishResetOrEarlierContact() {
  using namespace Reevengi::HD;auto a=floor(),bad=floor();CollisionStaticRegistry r;uint one,two;TS_ASSERT(add(r,a,0,one));TS_ASSERT(add(r,bad,1,two));bad.mesh.triangles[0].vertex[1]=999;CollisionSelectionContext c;c.query=query();c.result.selected.object.selected.sweep.fraction=.2f;c.result.selected.proxy=77;CollisionRecoveryState state;state.flags=99;state.position=Math::Vector3d(20,30,40);Notice notice;CollisionSelectionCallbacks callbacks;callbacks.owner=&notice;callbacks.primary=Notice::selected;
  TS_ASSERT(!recoverCollisionRootSphere(r,filter(),0,2,rules(),0,.01f,false,callbacks,true,c,state));TS_ASSERT_EQUALS(notice.calls,0U);TS_ASSERT_EQUALS(c.result.selected.proxy,77U);TS_ASSERT_EQUALS(c.result.selected.object.selected.sweep.fraction,.2f);TS_ASSERT_EQUALS(state.flags,99U);TS_ASSERT_EQUALS(state.position,Math::Vector3d(20,30,40));
 }
 void testUnboundProfileAndMalformedInitialBoxConserveSelection() {
  using namespace Reevengi::HD;CollisionStaticRegistry r;CollisionSelectionContext c;c.query=query();c.query.frameKind=1;c.result.selected.proxy=77;CollisionRecoveryState state;state.flags=99;CollisionSelectionCallbacks callbacks;TS_ASSERT(!recoverCollisionRootSphere(r,filter(),0,2,rules(),0,.01f,false,callbacks,true,c,state));TS_ASSERT_EQUALS(state.flags,99U);TS_ASSERT_EQUALS(c.result.selected.proxy,77U);c.query.frameKind=0;CollisionBox bad{Math::Vector3d(10,10,10),Math::Vector3d()};TS_ASSERT(!queryCollisionRootSphereFromBounds(r,filter(),c.query,bad,0,2,rules(),0,.01f,false,true,c.result));TS_ASSERT_EQUALS(c.result.selected.proxy,77U);
 }
};
