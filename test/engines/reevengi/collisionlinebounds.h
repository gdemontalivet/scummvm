#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionlinebounds.h"
#include <limits>
class HDCollisionLineBoundsTestSuite:public CxxTest::TestSuite {public:
 void testOrderedSegmentRejectsEnclosingBoxFalsePositiveAndBeyondEndpoint() {
  using namespace Reevengi::HD;CollisionBox b{Math::Vector3d(-1,-1,-1),Math::Vector3d(1,1,1)};bool hit=false;
  TS_ASSERT(collisionLineIntersectsBox(b,Math::Vector3d(-2,0,-2),Math::Vector3d(2,0,2),hit));TS_ASSERT(hit);
  TS_ASSERT(collisionLineIntersectsBox(b,Math::Vector3d(-2,0,.9f),Math::Vector3d(.9f,0,2),hit));TS_ASSERT(!hit);
  TS_ASSERT(collisionLineIntersectsBox(b,Math::Vector3d(-3,0,0),Math::Vector3d(-2,0,0),hit));TS_ASSERT(!hit);
  TS_ASSERT(collisionLineIntersectsBox(b,Math::Vector3d(3,0,0),Math::Vector3d(2,0,0),hit));TS_ASSERT(!hit);
 }
 void testTinyPointAndInclusiveBoundaryAndParallelThreshold() {
  using namespace Reevengi::HD;CollisionBox b{Math::Vector3d(-1,-1,-1),Math::Vector3d(1,1,1)};bool hit=false;
  TS_ASSERT(collisionLineIntersectsBox(b,Math::Vector3d(1,1,1),Math::Vector3d(1,1,1),hit));TS_ASSERT(hit);
  TS_ASSERT(collisionLineIntersectsBox(b,Math::Vector3d(1.01f,0,0),Math::Vector3d(1.01f,0,0),hit));TS_ASSERT(!hit);
  TS_ASSERT(collisionLineIntersectsBox(b,Math::Vector3d(-2,1,0),Math::Vector3d(2,1,0),hit));TS_ASSERT(hit);
  // Near-parallel components use the source start-coordinate gate.
  TS_ASSERT(collisionLineIntersectsBox(b,Math::Vector3d(-10000,1.01f,0),Math::Vector3d(10000,.99f,0),hit));TS_ASSERT(!hit);
 }
 void testSegmentRegistryOrderAndMissDoNotBecomeBoxQueries() {
  using namespace Reevengi::HD;CollisionRegistryTree tree;tree.root=0;tree.nodes.resize(3);
  tree.nodes[0].bounds={Math::Vector3d(-5,-5,-5),Math::Vector3d(5,5,5)};tree.nodes[0].left=1;tree.nodes[0].right=2;
  tree.nodes[1].bounds=tree.nodes[2].bounds=tree.nodes[0].bounds;tree.nodes[1].left=0;tree.nodes[2].left=1;
  Common::Array<uint> ids;
  TS_ASSERT(queryCollisionLineRegistryTree(tree,Math::Vector3d(-10,0,0),Math::Vector3d(10,0,0),2,ids));
  TS_ASSERT_EQUALS(ids.size(),2U);TS_ASSERT_EQUALS(ids[0],1U);TS_ASSERT_EQUALS(ids[1],0U);
  TS_ASSERT(queryCollisionLineRegistryTree(tree,Math::Vector3d(-10,0,4.9f),Math::Vector3d(4.9f,0,10),2,ids));TS_ASSERT(ids.empty());
 }
 void testMalformedTraversalAndNonfinitePredicateConserveOutput() {
  using namespace Reevengi::HD;CollisionRegistryTree tree;tree.root=0;tree.nodes.resize(1);
  tree.nodes[0].bounds={Math::Vector3d(-1,-1,-1),Math::Vector3d(1,1,1)};tree.nodes[0].left=99;
  Common::Array<uint> ids;ids.push_back(7);
  TS_ASSERT(!queryCollisionLineRegistryTree(tree,Math::Vector3d(-2,0,0),Math::Vector3d(2,0,0),2,ids));TS_ASSERT_EQUALS(ids[0],7U);
  bool hit=true;TS_ASSERT(!collisionLineIntersectsBox(tree.nodes[0].bounds,Math::Vector3d(std::numeric_limits<float>::infinity(),0,0),Math::Vector3d(),hit));TS_ASSERT(hit);
 }
};
