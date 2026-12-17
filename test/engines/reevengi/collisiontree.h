#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisiontree.h"
#include "common/endian.h"
class HDCollisionTreeTestSuite : public CxxTest::TestSuite {
private:
 Common::Array<byte> fixture(){
  Common::Array<byte> b;b.resize(164+2*(64+112)+64+64+32+10);for(auto &v:b)v=0;
  WRITE_BE_UINT32(b.data(),MKTAG('S','B','C',0xff));WRITE_LE_UINT32(b.data()+4,2011120600);WRITE_LE_UINT16(b.data()+16,1);WRITE_LE_UINT16(b.data()+18,1);WRITE_LE_UINT32(b.data()+20,1);WRITE_LE_UINT32(b.data()+24,2);WRITE_LE_UINT32(b.data()+28,4);
  WRITE_LE_UINT32(b.data()+132,1);WRITE_LE_UINT32(b.data()+140,2);WRITE_LE_UINT32(b.data()+148,4);WRITE_LE_FLOAT32(b.data()+64,20);WRITE_LE_FLOAT32(b.data()+72,20);
  WRITE_LE_FLOAT32(b.data()+100,20);WRITE_LE_FLOAT32(b.data()+108,20);
  uint offset=164;
  for(uint t=0;t<2;++t){WRITE_BE_UINT32(b.data()+offset,MKTAG('B','V','H','C'));WRITE_LE_UINT32(b.data()+offset+4,2008120100);WRITE_LE_UINT32(b.data()+offset+8,1);WRITE_LE_UINT32(b.data()+offset+48,1);WRITE_LE_FLOAT32(b.data()+offset+32,20);WRITE_LE_FLOAT32(b.data()+offset+40,20);
   WRITE_LE_UINT32(b.data()+offset+64,0x10);WRITE_LE_FLOAT32(b.data()+offset+64+64,20);WRITE_LE_FLOAT32(b.data()+offset+64+96,20);offset+=176;
  }
  const uint16 indices[2][3]={{0,1,2},{1,3,2}};
  for(uint f=0;f<2;++f){WRITE_LE_FLOAT32(b.data()+offset+f*32+4,1);for(uint c=0;c<3;++c){WRITE_LE_UINT16(b.data()+offset+f*32+12+c*2,indices[f][c]);b[offset+f*32+24+c]=2;}}
  offset+=64;const float points[4][3]={{0,0,0},{0,0,20},{20,0,0},{20,0,20}};
  for(uint v=0;v<4;++v)for(uint a=0;a<3;++a)WRITE_LE_FLOAT32(b.data()+offset+v*16+a*4,points[v][a]);
  offset+=64;WRITE_LE_UINT32(b.data()+offset,2);offset+=32;WRITE_LE_UINT16(b.data()+offset+2,1);WRITE_LE_UINT16(b.data()+offset+4,0x201);WRITE_LE_UINT16(b.data()+offset+6,0x100);return b;
 }
public:
 void testActualSbcMaterialFlagsRemainDistinctFromSurfaceCategory(){
  using namespace Reevengi::HD;auto bytes=fixture();WRITE_LE_UINT32(bytes.data()+bytes.size()-10-32+4,0x12345640);
  SbcCollision scene;Common::String error;TS_ASSERT(decodeSbcCollision(bytes,scene,error));TS_ASSERT_EQUALS(scene.pairs[0].category,2U);TS_ASSERT(scene.pairs[0].materialFlagsKnown);TS_ASSERT_EQUALS(scene.pairs[0].materialFlags,0x12345640U);
 }
 void testOriginalPairTableAndBothFloatTreesAreRetained(){
  using namespace Reevengi::HD;SbcCollision scene;Common::String error;TS_ASSERT(decodeSbcCollision(fixture(),scene,error));TS_ASSERT_EQUALS(scene.mesh.triangles.size(),2U);TS_ASSERT_EQUALS(scene.pairs.size(),1U);TS_ASSERT_EQUALS(scene.pairs[0].face[1],1U);TS_ASSERT_EQUALS(scene.pairs[0].edgeData[0],0x201U);TS_ASSERT_EQUALS(scene.pairs[0].category,2U);TS_ASSERT_EQUALS(scene.trees[0].nodes[0].flags,0x10U);TS_ASSERT_EQUALS(scene.trees[1].nodes.size(),1U);TS_ASSERT_EQUALS(scene.objectBounds.maximum,Math::Vector3d(20,0,20));
 }
 void testSourceTraversalEmitsLeavesBeforeDeferredInternalLanes(){
  using namespace Reevengi::HD;CollisionTree tree;tree.nodes.resize(3);CollisionBox box;box.minimum=Math::Vector3d(-1,-1,-1);box.maximum=Math::Vector3d(1,1,1);
  auto &r=tree.nodes[0];r.flags=(1U<<0)|(1U<<13)|(1U<<18)|(1U<<31);r.child[0]=1;r.child[1]=1;r.child[2]=2;r.child[3]=3;
  tree.nodes[1].flags=(1U<<4)|(1U<<13);tree.nodes[1].child[0]=0;tree.nodes[1].child[1]=2;
  tree.nodes[2].flags=(1U<<4)|(1U<<13);tree.nodes[2].child[0]=4;tree.nodes[2].child[1]=5;
  Common::Array<uint> leaves;TS_ASSERT(queryCollisionTree(tree,box,6,leaves));const uint expected[]={1,3,4,5,0,2};TS_ASSERT_EQUALS(leaves.size(),6U);for(uint i=0;i<leaves.size();++i)TS_ASSERT_EQUALS(leaves[i],expected[i]);
 }
 void testTouchingBoundsAreInclusiveAndMalformedQueriesPreserveOutput(){
  using namespace Reevengi::HD;SbcCollision s;Common::String error;TS_ASSERT(decodeSbcCollision(fixture(),s,error));CollisionBox q;q.minimum=q.maximum=Math::Vector3d(20,0,20);Common::Array<uint> ids;TS_ASSERT(queryCollisionTree(s.trees[0],q,1,ids));TS_ASSERT_EQUALS(ids.size(),1U);q.minimum=q.maximum=Math::Vector3d(20.001f,0,20);TS_ASSERT(queryCollisionTree(s.trees[0],q,1,ids));TS_ASSERT(ids.empty());
  ids.push_back(99);q.minimum.x()=NAN;TS_ASSERT(!queryCollisionTree(s.trees[0],q,1,ids));TS_ASSERT_EQUALS(ids[0],99U);
 }
 void testDecoderRejectsCyclesBadReferencesWrongRangesAndTruncationTransactionally(){
  using namespace Reevengi::HD;SbcCollision s;Common::String error;TS_ASSERT(decodeSbcCollision(fixture(),s,error));
  for(uint mode=0;mode<9;++mode){auto b=fixture();if(mode==0)b.pop_back();if(mode==1)WRITE_LE_UINT32(b.data()+132,9);if(mode==2)WRITE_LE_UINT32(b.data()+164+64,1);if(mode==3)WRITE_LE_UINT16(b.data()+164+64+4,2);if(mode==4)WRITE_LE_FLOAT32(b.data()+164+64+16,NAN);if(mode==5)WRITE_LE_UINT16(b.data()+b.size()-10,9);if(mode==6)WRITE_LE_UINT16(b.data()+b.size()-2,1);if(mode==7)b[b.size()-6]=6;if(mode==8)WRITE_LE_FLOAT32(b.data()+100,-1);
   TS_ASSERT(!decodeSbcCollision(b,s,error));TS_ASSERT_EQUALS(s.mesh.triangles.size(),2U);TS_ASSERT_EQUALS(s.pairs[0].category,2U);
  }
 }
 void testRealTrianglePairFoldingPreservesContactAndAttributeExclusion(){
  using namespace Reevengi::HD;SbcCollision s;Common::String error;TS_ASSERT(decodeSbcCollision(fixture(),s,error));CollisionBox q;q.minimum=Math::Vector3d(-10,-10,-10);q.maximum=Math::Vector3d(30,20,30);CollisionSurfaceRules rules;SbcSphereResult r;
  bool changed=false;TS_ASSERT(querySbcSphere(s,q,Math::Vector3d(5,1,5),2,Math::Vector3d(),2,rules,0,.01f,false,r,&changed));TS_ASSERT(changed);TS_ASSERT(r.selected.hit);TS_ASSERT_EQUALS(r.pair,0U);TS_ASSERT_EQUALS(r.face,0U);TS_ASSERT_DELTA(r.selected.contact.separation,-1.001f,.0001f);
  SbcSphereResult excluded;TS_ASSERT(querySbcSphere(s,q,Math::Vector3d(5,1,5),2,Math::Vector3d(),4,rules,0,.01f,false,excluded));TS_ASSERT(!excluded.selected.hit);TS_ASSERT_EQUALS(excluded.face,~0U);
  TS_ASSERT(querySbcSphere(s,q,Math::Vector3d(5,1,5),2,Math::Vector3d(),0x40000004,rules,0,.01f,false,excluded));TS_ASSERT(excluded.selected.hit);
  const auto saved=r;s.mesh.triangles[0].vertex[0]=999;changed=true;TS_ASSERT(!querySbcSphere(s,q,Math::Vector3d(5,1,5),2,Math::Vector3d(),2,rules,0,.01f,false,r,&changed));TS_ASSERT(changed);TS_ASSERT_EQUALS(r.face,saved.face);TS_ASSERT_EQUALS(r.selected.contact.point,saved.selected.contact.point);
 }
 void testRecoveryQueryUsesPairSeamAndRejectsBadSeamTransactionally(){
  using namespace Reevengi::HD;SbcCollision s;Common::String error;TS_ASSERT(decodeSbcCollision(fixture(),s,error));CollisionBox box;box.minimum=Math::Vector3d(-10,-10,-10);box.maximum=Math::Vector3d(30,20,30);
  CollisionSurfaceRules rules;SbcSphereResult result;TS_ASSERT(querySbcSphereRecovery(s,box,Math::Vector3d(18,1.5f,18),1,Math::Vector3d(),2,rules,0,.01f,false,result));
  TS_ASSERT(result.selected.hit);TS_ASSERT(result.selected.contact.hit);TS_ASSERT_EQUALS(result.pair,0U);TS_ASSERT_EQUALS(result.face,1U);
  const auto saved=result;s.pairs[0].edgeData[1]=6;
  TS_ASSERT(!querySbcSphereRecovery(s,box,Math::Vector3d(18,1.5f,18),1,Math::Vector3d(),2,rules,0,.01f,false,result));TS_ASSERT_EQUALS(result.face,saved.face);TS_ASSERT_EQUALS(result.selected.contact.point,saved.selected.contact.point);
 }
};
