#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionregistry.h"
class HDCollisionProxyTestSuite : public CxxTest::TestSuite {
	Reevengi::HD::SbcCollision resource() {
		Reevengi::HD::SbcCollision s;s.mesh.minimum=Math::Vector3d(-5,-5,-5);s.mesh.maximum=Math::Vector3d(5,5,5);return s;
	}
	uint add(Reevengi::HD::CollisionStaticRegistry &r,const Reevengi::HD::SbcCollision &s,uint identity,uint bucket=0) {
		Reevengi::HD::CollisionStaticProxy p;p.resource=&s;p.identity=identity;p.objectIdentity=identity+100;p.groupMask=7;p.owner=200;p.enabled=p.objectEnabled=true;uint id=~0U;
		TS_ASSERT(addCollisionProxy(r,p,bucket,id));return id;
	}
	void sameTree(const Reevengi::HD::CollisionRegistryTree &a,const Reevengi::HD::CollisionRegistryTree &b) {
		TS_ASSERT_EQUALS(a.root,b.root);TS_ASSERT_EQUALS(a.leafCount,b.leafCount);TS_ASSERT_EQUALS(a.freeNodes,b.freeNodes);TS_ASSERT_EQUALS(a.nodes.size(),b.nodes.size());
		for(uint i=0;i<MIN(a.nodes.size(),b.nodes.size());++i){TS_ASSERT_EQUALS(a.nodes[i].left,b.nodes[i].left);TS_ASSERT_EQUALS(a.nodes[i].right,b.nodes[i].right);TS_ASSERT_EQUALS(a.nodes[i].parent,b.nodes[i].parent);TS_ASSERT_EQUALS(a.nodes[i].active,b.nodes[i].active);TS_ASSERT_EQUALS(a.nodes[i].bounds.minimum,b.nodes[i].bounds.minimum);TS_ASSERT_EQUALS(a.nodes[i].bounds.maximum,b.nodes[i].bounds.maximum);}
	}
public:
	void testRegistrationRetainsIdentityOwnerAndSourceBucketMask() {
		using namespace Reevengi::HD;auto s=resource();CollisionStaticRegistry r;
		for(uint bucket:{0U,1U,31U}){uint id=add(r,s,bucket+1,bucket);const auto &p=r.proxies[id];TS_ASSERT_EQUALS(p.bucketMask,1U<<bucket);TS_ASSERT_EQUALS(p.bucket,bucket);TS_ASSERT_EQUALS(p.family,-1);TS_ASSERT_EQUALS(p.owner,200U);TS_ASSERT_EQUALS(p.resource,&s);TS_ASSERT_EQUALS(r.buckets[bucket].nodes[p.leaf].left,id);}
		CollisionStaticProxy duplicate=r.proxies[0];uint refused=77;TS_ASSERT(!addCollisionProxy(r,duplicate,0,refused));TS_ASSERT_EQUALS(refused,77U);TS_ASSERT_EQUALS(r.proxies.size(),3U);duplicate.identity=1000;duplicate.objectIdentity=2000;TS_ASSERT(!addCollisionProxy(r,duplicate,32,refused));TS_ASSERT_EQUALS(r.proxies.size(),3U);
	}
	void testPublicFrameUpdateMigratesAllThreeFamiliesAndClearRestoresStatic() {
		using namespace Reevengi::HD;auto s=resource();CollisionStaticRegistry r;uint id=add(r,s,1);CollisionTransform m;m.value[12]=10;
		TS_ASSERT(updateCollisionProxyFrame(r,id,&m,0));TS_ASSERT_EQUALS(r.proxies[id].family,0);TS_ASSERT_EQUALS(r.buckets[0].leafCount,0U);TS_ASSERT_EQUALS(r.stationary[0].leafCount,1U);
		m.value[12]=20;TS_ASSERT(updateCollisionProxyFrame(r,id,&m,0));TS_ASSERT_EQUALS(r.proxies[id].family,1);TS_ASSERT_EQUALS(r.stationary[0].leafCount,0U);TS_ASSERT_EQUALS(r.moving[0].leafCount,1U);TS_ASSERT_EQUALS(r.proxies[id].frame.matrix[2].value[12],10);TS_ASSERT_EQUALS(r.proxies[id].frame.matrix[1].value[12],15);
		TS_ASSERT(updateCollisionProxyFrame(r,id,&m,0));TS_ASSERT_EQUALS(r.proxies[id].family,0);TS_ASSERT_EQUALS(r.moving[0].leafCount,0U);
		TS_ASSERT(updateCollisionProxyFrame(r,id,nullptr,0));TS_ASSERT_EQUALS(r.proxies[id].family,-1);TS_ASSERT_EQUALS(r.buckets[0].leafCount,1U);TS_ASSERT_EQUALS(r.stationary[0].leafCount,0U);TS_ASSERT(!r.proxies[id].frame.transformed);TS_ASSERT_EQUALS(r.proxies[id].frame.autoHold,0);
		const auto tree=r.buckets[0];TS_ASSERT(updateCollisionProxyFrame(r,id,nullptr,0));sameTree(r.buckets[0],tree);
	}
	void testRawStationaryByteTwoDoesNotSelectByteOneRegistry() {
		using namespace Reevengi::HD;auto s=resource();CollisionStaticRegistry r;uint id=add(r,s,1);CollisionTransform m;
		TS_ASSERT(updateCollisionProxyFrame(r,id,&m,2));TS_ASSERT_EQUALS(r.proxies[id].frame.stationary,3);TS_ASSERT_EQUALS(r.proxies[id].family,1);TS_ASSERT_EQUALS(r.moving[0].leafCount,1U);
		TS_ASSERT(updateCollisionProxyFrame(r,id,&m,1));TS_ASSERT_EQUALS(r.proxies[id].frame.stationary,1);TS_ASSERT_EQUALS(r.proxies[id].family,0);
	}
	void testDisabledProxyRefusesAssignmentButMayClearAndCustomFramesRefuse() {
		using namespace Reevengi::HD;auto s=resource();CollisionStaticRegistry r;uint id=add(r,s,1);CollisionTransform m;m.value[12]=10;TS_ASSERT(updateCollisionProxyFrame(r,id,&m,0));const auto frame=r.proxies[id].frame;
		r.proxies[id].enabled=false;m.value[12]=20;TS_ASSERT(!updateCollisionProxyFrame(r,id,&m,0));TS_ASSERT_EQUALS(r.proxies[id].frame.matrix[0].value[12],frame.matrix[0].value[12]);TS_ASSERT(updateCollisionProxyFrame(r,id,nullptr,0));TS_ASSERT_EQUALS(r.proxies[id].family,-1);
		r.proxies[id].enabled=true;r.proxies[id].objectExcluded=true;const auto tree=r.buckets[0];TS_ASSERT(!updateCollisionProxyFrame(r,id,&m,0));sameTree(r.buckets[0],tree);TS_ASSERT(!updateCollisionProxyFrame(r,~0U,&m,0));
	}
	void testDestinationParentRefusalPreservesBothTreesFrameAndFreePools() {
		using namespace Reevengi::HD;auto s=resource();CollisionStaticRegistry r;uint a=add(r,s,1),b=add(r,s,2);CollisionTransform m;m.value[12]=10;TS_ASSERT(updateCollisionProxyFrame(r,b,&m,1));
		const auto oldStatic=r.buckets[0],oldStationary=r.stationary[0];const auto old=r.proxies[a];
		TS_ASSERT(!updateCollisionProxyFrame(r,a,&m,1,2));sameTree(r.buckets[0],oldStatic);sameTree(r.stationary[0],oldStationary);TS_ASSERT_EQUALS(r.proxies[a].family,old.family);TS_ASSERT_EQUALS(r.proxies[a].leaf,old.leaf);TS_ASSERT_EQUALS(r.proxies[a].frame.transformed,old.frame.transformed);TS_ASSERT_EQUALS(r.proxies[a].frame.autoHold,old.frame.autoHold);
		m.value[4]=NAN;TS_ASSERT(!updateCollisionProxyFrame(r,a,&m,1));sameTree(r.buckets[0],oldStatic);sameTree(r.stationary[0],oldStationary);
	}
	void testSameMovingFamilyUpdateRetainsLeafAndOtherActors() {
		using namespace Reevengi::HD;auto s=resource();CollisionStaticRegistry r;
		for(uint i=0;i<3;++i){uint id=add(r,s,i+1);CollisionTransform m;m.value[12]=i*20+10;TS_ASSERT(updateCollisionProxyFrame(r,id,&m,0));m.value[12]+=5;TS_ASSERT(updateCollisionProxyFrame(r,id,&m,0));}
		const uint leaf=r.proxies[0].leaf;CollisionTransform m;m.value[12]=100;TS_ASSERT(updateCollisionProxyFrame(r,0,&m,0));TS_ASSERT_EQUALS(r.proxies[0].leaf,leaf);TS_ASSERT_EQUALS(r.moving[0].leafCount,3U);TS_ASSERT_EQUALS(r.moving[0].nodes.size(),5U);
		TS_ASSERT(updateCollisionProxyFrame(r,0,nullptr,0));TS_ASSERT_EQUALS(r.moving[0].leafCount,2U);TS_ASSERT_EQUALS(r.buckets[0].leafCount,1U);TS_ASSERT_EQUALS(r.proxies[1].family,1);TS_ASSERT_EQUALS(r.proxies[2].family,1);
	}
	void testQueueCopiesMatricesAndFlushesByLaneThenFifo() {
		using namespace Reevengi::HD;auto s=resource();CollisionStaticRegistry r;uint id=add(r,s,1);CollisionTransform m;m.value[12]=40;TS_ASSERT(queueCollisionProxyFrame(r,id,m,0,40));m.value[12]=10;TS_ASSERT(queueCollisionProxyFrame(r,id,m,0,0));m.value[12]=20;TS_ASSERT(queueCollisionProxyFrame(r,id,m,0,0));m.value[12]=99;
		TS_ASSERT(!r.proxies[id].frame.transformed);TS_ASSERT(flushCollisionProxyFrames(r));TS_ASSERT_EQUALS(r.proxies[id].frame.matrix[0].value[12],40);TS_ASSERT_EQUALS(r.proxies[id].frame.matrix[2].value[12],20);TS_ASSERT_EQUALS(r.proxies[id].family,1);
		for(uint lane=0;lane<41;++lane){TS_ASSERT(r.frameCommands[lane].empty());TS_ASSERT_EQUALS(r.frameCursor[lane],0U);}
	}
	void testDisabledAfterSubmissionKeepsFrameButMigratesOriginalFamily() {
		using namespace Reevengi::HD;auto s=resource();CollisionStaticRegistry r;uint id=add(r,s,1);CollisionTransform m;m.value[12]=40;TS_ASSERT(queueCollisionProxyFrame(r,id,m,0,0));r.proxies[id].enabled=false;
		TS_ASSERT(flushCollisionProxyFrames(r));TS_ASSERT(!r.proxies[id].frame.transformed);TS_ASSERT_EQUALS(r.proxies[id].frame.matrix[0].value[12],0);TS_ASSERT_EQUALS(r.proxies[id].family,0);TS_ASSERT_EQUALS(r.buckets[0].leafCount,0U);TS_ASSERT_EQUALS(r.stationary[0].leafCount,1U);
		const auto tree=r.stationary[0];TS_ASSERT(updateCollisionProxyFrame(r,id,nullptr,0));TS_ASSERT_EQUALS(r.proxies[id].family,0);sameTree(r.stationary[0],tree);
		TS_ASSERT(!queueCollisionProxyFrame(r,id,m,0,0));
	}
	void testFailedQueueFlushRetainsSuffixWithoutReplayingCommittedPrefix() {
		using namespace Reevengi::HD;auto s=resource();CollisionStaticRegistry r;uint a=add(r,s,1),b=add(r,s,2);CollisionTransform m;m.value[12]=10;TS_ASSERT(queueCollisionProxyFrame(r,a,m,0,0));m.value[12]=20;TS_ASSERT(queueCollisionProxyFrame(r,b,m,0,0));r.proxies[b].objectExcluded=true;
		TS_ASSERT(!flushCollisionProxyFrames(r));TS_ASSERT_EQUALS(r.frameCursor[0],1U);TS_ASSERT_EQUALS(r.proxies[a].frame.matrix[0].value[12],10);const uint leaf=r.proxies[a].leaf;
		r.proxies[b].objectExcluded=false;TS_ASSERT(flushCollisionProxyFrames(r));TS_ASSERT_EQUALS(r.proxies[a].family,0);TS_ASSERT_EQUALS(r.proxies[a].leaf,leaf);TS_ASSERT_EQUALS(r.proxies[b].frame.matrix[0].value[12],20);TS_ASSERT(r.frameCommands[0].empty());
		TS_ASSERT(!queueCollisionProxyFrame(r,a,m,0,41));TS_ASSERT(queueCollisionProxyFrame(r,a,m,0,0,1));TS_ASSERT(!queueCollisionProxyFrame(r,a,m,0,0,1));TS_ASSERT_EQUALS(r.frameCommands[0].size(),1U);
	}
};
