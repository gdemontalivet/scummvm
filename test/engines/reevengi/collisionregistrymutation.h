/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionregistry.h"
class HDCollisionRegistryMutationTestSuite : public CxxTest::TestSuite {
	Reevengi::HD::CollisionBox box(float left,float right) {
		Reevengi::HD::CollisionBox b;b.minimum=Math::Vector3d(left,0,0);b.maximum=Math::Vector3d(right,10,10);return b;
	}
	Common::Array<uint> order(const Reevengi::HD::CollisionRegistryTree &tree) {
		Common::Array<uint> ids;TS_ASSERT(queryCollisionRegistryTree(tree,box(-100,100),64,ids));return ids;
	}
public:
	void testSourceEqualCentreInsertionTiesChooseLeftChild() {
		using namespace Reevengi::HD;CollisionRegistryTree tree;uint a=99,b=99,c=99;
		TS_ASSERT(insertCollisionRegistryLeaf(tree,box(0,10),0,a));TS_ASSERT(insertCollisionRegistryLeaf(tree,box(0,10),1,b));TS_ASSERT(insertCollisionRegistryLeaf(tree,box(0,10),2,c));
		const auto ids=order(tree);TS_ASSERT_EQUALS(ids.size(),3U);TS_ASSERT_EQUALS(ids[0],1U);TS_ASSERT_EQUALS(ids[1],2U);TS_ASSERT_EQUALS(ids[2],0U);TS_ASSERT_EQUALS(tree.leafCount,3U);
		TS_ASSERT_EQUALS(tree.nodes[a].left,0U);TS_ASSERT_EQUALS(tree.nodes[b].left,1U);TS_ASSERT_EQUALS(tree.nodes[c].left,2U);
	}
	void testRefitAndEscapeModesRetainDifferentAncestorBounds() {
		using namespace Reevengi::HD;CollisionRegistryTree initial;uint a,b;
		TS_ASSERT(insertCollisionRegistryLeaf(initial,box(-20,0),0,a));TS_ASSERT(insertCollisionRegistryLeaf(initial,box(0,20),1,b));
		auto refit=initial,escape=initial;
		TS_ASSERT(updateCollisionRegistryLeaf(refit,a,box(-5,-1),0));TS_ASSERT(updateCollisionRegistryLeaf(escape,a,box(-5,-1),1));
		TS_ASSERT_EQUALS(refit.nodes[refit.root].bounds.minimum.x(),-5);TS_ASSERT_EQUALS(escape.nodes[escape.root].bounds.minimum.x(),-20);
		TS_ASSERT_EQUALS(order(refit),order(escape));
	}
	void testRootReattachmentMovesLeafWithoutChangingHandleOrCount() {
		using namespace Reevengi::HD;CollisionRegistryTree tree;uint a,b,c;
		TS_ASSERT(insertCollisionRegistryLeaf(tree,box(-10,-5),0,a));TS_ASSERT(insertCollisionRegistryLeaf(tree,box(0,5),1,b));TS_ASSERT(insertCollisionRegistryLeaf(tree,box(10,15),2,c));
		TS_ASSERT(updateCollisionRegistryLeaf(tree,a,box(20,25),2));const auto ids=order(tree);
		TS_ASSERT_EQUALS(ids[0],0U);TS_ASSERT_EQUALS(ids[1],2U);TS_ASSERT_EQUALS(ids[2],1U);TS_ASSERT_EQUALS(tree.nodes[a].left,0U);TS_ASSERT(tree.nodes[a].active);
		TS_ASSERT_EQUALS(tree.leafCount,3U);TS_ASSERT_EQUALS(tree.nodes.size(),5U);TS_ASSERT(tree.freeNodes.empty());
	}
	void testRemovalCollapsesTreeAndRecyclesSlotsInSourceOrder() {
		using namespace Reevengi::HD;CollisionRegistryTree tree;uint a,b,next;
		TS_ASSERT(insertCollisionRegistryLeaf(tree,box(0,5),0,a));TS_ASSERT(insertCollisionRegistryLeaf(tree,box(10,15),1,b));
		TS_ASSERT(removeCollisionRegistryLeaf(tree,b));TS_ASSERT_EQUALS(tree.root,a);TS_ASSERT(!tree.nodes[b].active);TS_ASSERT_EQUALS(tree.freeNodes.size(),2U);
		TS_ASSERT(removeCollisionRegistryLeaf(tree,a));TS_ASSERT_EQUALS(tree.root,~0U);TS_ASSERT_EQUALS(tree.leafCount,0U);TS_ASSERT_EQUALS(tree.freeNodes.size(),3U);
		TS_ASSERT(insertCollisionRegistryLeaf(tree,box(20,25),5,next));TS_ASSERT_EQUALS(next,a);TS_ASSERT_EQUALS(tree.nodes.size(),3U);TS_ASSERT_EQUALS(order(tree)[0],5U);
	}
	void testSecondAllocationRefusalCannotPublishLeafOrPoolChanges() {
		using namespace Reevengi::HD;CollisionRegistryTree tree;uint a,refused=99;
		TS_ASSERT(insertCollisionRegistryLeaf(tree,box(0,5),0,a));
		TS_ASSERT(!insertCollisionRegistryLeaf(tree,box(10,15),1,refused,2)); // New leaf fits; required parent does not.
		TS_ASSERT_EQUALS(refused,99U);TS_ASSERT_EQUALS(tree.nodes.size(),1U);TS_ASSERT_EQUALS(tree.root,a);TS_ASSERT_EQUALS(tree.leafCount,1U);TS_ASSERT(tree.freeNodes.empty());TS_ASSERT_EQUALS(order(tree)[0],0U);
	}
	void testInvalidUpdateAndRemovedHandleConserveRemainingTree() {
		using namespace Reevengi::HD;CollisionRegistryTree tree;uint a,b;
		TS_ASSERT(insertCollisionRegistryLeaf(tree,box(0,5),0,a));TS_ASSERT(insertCollisionRegistryLeaf(tree,box(10,15),1,b));
		TS_ASSERT(!updateCollisionRegistryLeaf(tree,a,box(20,25),3));auto invalid=box(20,25);invalid.minimum.x()=NAN;TS_ASSERT(!updateCollisionRegistryLeaf(tree,a,invalid,0));
		TS_ASSERT_EQUALS(tree.nodes[a].bounds.minimum.x(),0);TS_ASSERT(removeCollisionRegistryLeaf(tree,b));const auto pool=tree.freeNodes;
		TS_ASSERT(!updateCollisionRegistryLeaf(tree,b,box(20,25),2));TS_ASSERT(!removeCollisionRegistryLeaf(tree,b));TS_ASSERT_EQUALS(tree.freeNodes,pool);TS_ASSERT_EQUALS(tree.root,a);TS_ASSERT_EQUALS(tree.leafCount,1U);
	}
};
