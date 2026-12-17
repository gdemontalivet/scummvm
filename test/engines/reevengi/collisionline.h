/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionline.h"
class HDCollisionLineTestSuite : public CxxTest::TestSuite {
 void vertices(Math::Vector3d *v) {
  v[0]=Math::Vector3d(0,0,0);v[1]=Math::Vector3d(0,0,20);v[2]=Math::Vector3d(20,0,0);
  v[3]=v[1];v[4]=Math::Vector3d(20,0,20);v[5]=v[2];
 }
 Reevengi::HD::CollisionLineQuery query(float x=5,float z=5) {
  Reevengi::HD::CollisionLineQuery q;q.origin=Math::Vector3d(x,5,z);q.movement=Math::Vector3d(0,-10,0);q.direction=Math::Vector3d(0,-1,0);q.length=10;return q;
 }
 Reevengi::HD::SbcCollision scene() {
  using namespace Reevengi::HD;SbcCollision s;Math::Vector3d v[6];vertices(v);
  for(auto &p:v)s.mesh.vertices.push_back(p);
  for(uint face=0;face<2;++face){SceneTriangle t;for(uint j=0;j<3;++j)t.vertex[j]=face*3+j;t.surfaceNormal=Math::Vector3d(0,1,0);s.mesh.triangles.push_back(t);}
  CollisionPair p;p.face[0]=0;p.face[1]=1;p.category=0x400;p.edgeData[0]=0x201;p.edgeData[1]=0x100;s.pairs.push_back(p);
  s.objectBounds.minimum=Math::Vector3d(0,0,0);s.objectBounds.maximum=Math::Vector3d(20,0,20);
  CollisionTreeNode node;node.flags=0x10;node.bounds[0]=s.objectBounds;s.trees[0].nodes.push_back(node);s.trees[0].bounds=s.objectBounds;return s;
 }
public:
 void testSingletonSeparatesReportedNormalFromPlaneAndKeepsFraction() {
  using namespace Reevengi::HD;Math::Vector3d v[6];vertices(v);auto q=query();q.direction=Math::Vector3d(0,-2,0);
  CollisionLineSelection out;bool hit=false;TS_ASSERT(accumulateCollisionLineTriangle(v,Math::Vector3d(0,1,0),q,out,hit));TS_ASSERT(hit);TS_ASSERT(out.hit);TS_ASSERT_EQUALS(out.fraction,.5f);TS_ASSERT_EQUALS(out.point,Math::Vector3d(5,0,5));TS_ASSERT_EQUALS(out.normal,Math::Vector3d(0,2,0));TS_ASSERT_EQUALS(out.plane.normal,Math::Vector3d(0,1,0));TS_ASSERT_EQUALS(out.plane.offset,0);
 }
 void testBackfaceRequiresAlternateCallbackAndEndpointIsInclusive() {
  using namespace Reevengi::HD;Math::Vector3d v[6];vertices(v);auto q=query();q.origin.y()=-5;q.movement.y()=5;q.direction.y()=1;
  CollisionLineSelection out;bool hit=true;TS_ASSERT(accumulateCollisionLineTriangle(v,Math::Vector3d(0,1,0),q,out,hit));TS_ASSERT(!hit);TS_ASSERT(!out.hit);
  q.twoSided=true;TS_ASSERT(accumulateCollisionLineTriangle(v,Math::Vector3d(0,1,0),q,out,hit));TS_ASSERT(hit);TS_ASSERT_EQUALS(out.fraction,1);TS_ASSERT_EQUALS(out.normal,Math::Vector3d(0,-1,0));
 }
 void testSingletonEdgeToleranceDiffersFromStrictPairRegion() {
  using namespace Reevengi::HD;Math::Vector3d v[6];vertices(v);auto q=query(-.004f,5);CollisionLineSelection out;bool hit=false;
  TS_ASSERT(accumulateCollisionLineTriangle(v,Math::Vector3d(0,1,0),q,out,hit));TS_ASSERT(hit);
  out=CollisionLineSelection();uint selected=99;const byte seam[]={1,2,0,1};TS_ASSERT(accumulateCollisionLinePair(v,Math::Vector3d(0,1,0),seam,q,out,selected,hit));TS_ASSERT(!hit);TS_ASSERT_EQUALS(selected,99U);TS_ASSERT(!out.hit);
 }
 void testPairFourthByteSelectsSecondFaceAndRetainsFirstPlane() {
  using namespace Reevengi::HD;Math::Vector3d v[6];vertices(v);v[3]=Math::Vector3d(0,0,-20);const byte seam[]={1,2,0,1};auto q=query(15,15);CollisionLineSelection out;bool hit=false;uint selected=99;
  TS_ASSERT(accumulateCollisionLinePair(v,Math::Vector3d(0,1,0),seam,q,out,selected,hit));TS_ASSERT(hit);TS_ASSERT_EQUALS(selected,1U);TS_ASSERT_EQUALS(out.plane.normal,Math::Vector3d(0,1,0));
  const byte other[]={1,2,0,0};out=CollisionLineSelection();selected=99;TS_ASSERT(accumulateCollisionLinePair(v,Math::Vector3d(0,1,0),other,q,out,selected,hit));TS_ASSERT(!hit);TS_ASSERT_EQUALS(selected,99U);
 }
 void testPairedFacingUsesUnitDirectionWhileSingletonUsesDisplacement() {
  using namespace Reevengi::HD;Math::Vector3d v[6];vertices(v);auto q=query();q.direction.y()=-.00001f;const byte seam[]={1,2,0,1};CollisionLineSelection out;bool hit=false;uint selected=99;
  TS_ASSERT(accumulateCollisionLineTriangle(v,Math::Vector3d(0,1,0),q,out,hit));TS_ASSERT(hit);out=CollisionLineSelection();TS_ASSERT(accumulateCollisionLinePair(v,Math::Vector3d(0,1,0),seam,q,out,selected,hit));TS_ASSERT(!hit);
 }
 void testSourceEqualFractionReplacesIdentityInBvhLaneOrder() {
  using namespace Reevengi::HD;auto s=scene();s.pairs.push_back(s.pairs[0]);s.pairs[1].face[0]=1;s.pairs[1].face[1]=0;auto &node=s.trees[0].nodes[0];node.flags=0x2010;node.child[1]=1;node.bounds[1]=node.bounds[0];SbcLineResult out;bool changed=false;
  TS_ASSERT(querySbcLine(s,s.objectBounds,query(10,10),0x400,out,&changed));TS_ASSERT(changed);TS_ASSERT_EQUALS(out.pair,1U);TS_ASSERT_EQUALS(out.face,1U);TS_ASSERT_EQUALS(out.selected.category,0x400U);
  out=SbcLineResult();TS_ASSERT(querySbcLine(s,s.objectBounds,query(10,10),0x100,out,&changed));TS_ASSERT(!changed);TS_ASSERT(!out.selected.hit);
 }
 void testLaterMalformedPairPreservesEarlierResultAndChanged() {
  using namespace Reevengi::HD;auto s=scene();s.pairs.push_back(s.pairs[0]);s.pairs[1].face[0]=999;auto &node=s.trees[0].nodes[0];node.flags=0x2010;node.child[1]=1;node.bounds[1]=node.bounds[0];SbcLineResult out;out.pair=77;out.selected.point=Math::Vector3d(1,2,3);bool changed=true;
  TS_ASSERT(!querySbcLine(s,s.objectBounds,query(),0x400,out,&changed));TS_ASSERT(changed);TS_ASSERT_EQUALS(out.pair,77U);TS_ASSERT_EQUALS(out.selected.point,Math::Vector3d(1,2,3));TS_ASSERT(!out.selected.hit);
 }
 void testUnsupportedProfileAndInvalidFourthSeamRefuse() {
  using namespace Reevengi::HD;Math::Vector3d v[6];vertices(v);auto q=query();q.edgeContact=true;CollisionLineSelection out;out.fraction=.75f;bool hit=true;
  TS_ASSERT(!accumulateCollisionLineTriangle(v,Math::Vector3d(0,1,0),q,out,hit));TS_ASSERT(hit);TS_ASSERT_EQUALS(out.fraction,.75f);q.edgeContact=false;byte seam[]={1,2,0,3};uint selected=88;
  TS_ASSERT(!accumulateCollisionLinePair(v,Math::Vector3d(0,1,0),seam,q,out,selected,hit));TS_ASSERT(hit);TS_ASSERT_EQUALS(selected,88U);TS_ASSERT_EQUALS(out.fraction,.75f);
 }
 void testLongSegmentSatRejectsAabbOnlyOverlapAndKeepsOrderedEndpoints() {
  using namespace Reevengi::HD;CollisionTree tree;CollisionTreeNode node;node.flags=0x10;
  node.bounds[0].minimum=Math::Vector3d(0,9,-1);node.bounds[0].maximum=Math::Vector3d(1,10,1);tree.nodes.push_back(node);
  Common::Array<uint> ids;TS_ASSERT(queryCollisionLineTree(tree,Math::Vector3d(),Math::Vector3d(10,10,0),1,ids));TS_ASSERT(ids.empty());
  tree.nodes[0].bounds[0].minimum=Math::Vector3d(4,4,-1);tree.nodes[0].bounds[0].maximum=Math::Vector3d(6,6,1);
  TS_ASSERT(queryCollisionLineTree(tree,Math::Vector3d(10,10,0),Math::Vector3d(),1,ids));TS_ASSERT_EQUALS(ids.size(),1U);TS_ASSERT_EQUALS(ids[0],0U);
 }
 void testLongTraversalImmediateLeavesPrecedeDeferredInternalNodes() {
  using namespace Reevengi::HD;CollisionTree tree;CollisionTreeNode root,child;CollisionBox box;box.minimum=Math::Vector3d(-2,-2,-2);box.maximum=Math::Vector3d(2,2,2);
  root.flags=0x2001;root.child[0]=1;root.child[1]=1;root.bounds[0]=root.bounds[1]=box;child.flags=0x10;child.child[0]=0;child.bounds[0]=box;tree.nodes.push_back(root);tree.nodes.push_back(child);
  Common::Array<uint> ids;TS_ASSERT(queryCollisionLineTree(tree,Math::Vector3d(0,-5000,0),Math::Vector3d(0,5000,0),2,ids));TS_ASSERT_EQUALS(ids.size(),2U);TS_ASSERT_EQUALS(ids[0],1U);TS_ASSERT_EQUALS(ids[1],0U);
  tree.nodes[1].child[0]=99;TS_ASSERT(!queryCollisionLineTree(tree,Math::Vector3d(0,-5000,0),Math::Vector3d(0,5000,0),2,ids));TS_ASSERT_EQUALS(ids.size(),2U);TS_ASSERT_EQUALS(ids[0],1U);
 }
 void testLongSbcFoldUsesSegmentCullingAndRejectsUnsupportedKind() {
  using namespace Reevengi::HD;auto s=scene();auto q=query();q.origin.y()=4000;q.movement.y()=-8000;q.length=8000;Math::Vector3d endpoints[]={q.origin,q.origin+q.movement};SbcLineResult out;bool changed=false;
  TS_ASSERT(querySbcLine(s,CollisionBox(),endpoints,2,q,0x400,out,&changed));TS_ASSERT(changed);TS_ASSERT(out.selected.hit);TS_ASSERT_EQUALS(out.selected.fraction,.5f);TS_ASSERT_EQUALS(out.selected.point,Math::Vector3d(5,0,5));
  out.pair=88;changed=false;TS_ASSERT(!querySbcLine(s,s.objectBounds,endpoints,6,q,0x400,out,&changed));TS_ASSERT_EQUALS(out.pair,88U);TS_ASSERT(!changed);
 }

};
