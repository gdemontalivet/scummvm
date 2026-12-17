/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionregistry.h"
class HDCollisionRegistryTestSuite : public CxxTest::TestSuite {
	Reevengi::HD::CollisionBox box() {
		Reevengi::HD::CollisionBox b;b.minimum=Math::Vector3d(-10,-10,-10);b.maximum=Math::Vector3d(30,10,30);return b;
	}
	Reevengi::HD::SbcCollision scene(float height) {
		using namespace Reevengi::HD;SbcCollision s;s.mesh.vertices.push_back(Math::Vector3d(0,height,0));s.mesh.vertices.push_back(Math::Vector3d(0,height,20));s.mesh.vertices.push_back(Math::Vector3d(20,height,0));
		SceneTriangle face;face.vertex[0]=0;face.vertex[1]=1;face.vertex[2]=2;face.surfaceNormal=Math::Vector3d(0,1,0);s.mesh.triangles.push_back(face);
		s.objectBounds.minimum=Math::Vector3d(0,height,0);s.objectBounds.maximum=Math::Vector3d(20,height,20);CollisionTreeNode node;node.flags=0x10;node.bounds[0]=s.objectBounds;s.trees[0].nodes.push_back(node);
		CollisionPair pair;pair.face[1]=65535;pair.category=0x6100;s.pairs.push_back(pair);return s;
	}
	Reevengi::HD::CollisionStaticRegistry registry(const Reevengi::HD::SbcCollision &a,const Reevengi::HD::SbcCollision &b) {
		using namespace Reevengi::HD;CollisionStaticRegistry r;r.proxies.resize(2);
		for (uint i=0;i<2;++i) { auto &p=r.proxies[i];p.identity=(i+1)*10;p.owner=(i+1)*100;p.groupMask=p.bucketMask=1;p.enabled=p.objectEnabled=true;p.objectIdentity=p.identity+1000;p.resource=i ? &b:&a; }
		auto &tree=r.buckets[0];tree.root=0;tree.nodes.resize(3);tree.nodes[0].left=1;tree.nodes[0].right=2;
		for (auto &n:tree.nodes) n.bounds=box();tree.nodes[1].left=0;tree.nodes[2].left=1;return r;
	}
	Reevengi::HD::CollisionRegistryFilter filter() {
		Reevengi::HD::CollisionRegistryFilter f;f.options=2;f.groupMask=f.bucketMask=1;f.triangleMask=0x6100;return f;
	}
	bool query(const Reevengi::HD::CollisionStaticRegistry &r,const Reevengi::HD::CollisionRegistryFilter &f,
		bool recovery,Reevengi::HD::CollisionRegistrySphereResult &out) {
		Reevengi::HD::CollisionSurfaceRules rules;rules.upperY=.7f;rules.middleY=.3f;rules.lowerY=-.3f;
		return queryCollisionStaticSphere(r,f,box(),Math::Vector3d(5,3,5),1,Math::Vector3d(0,-5,0),rules,0,.01f,false,recovery,out);
	}
public:
	void testBinaryTraversalIsRightFirstAndBucketsAreLowBitFirst() {
		using namespace Reevengi::HD;auto a=scene(0),b=scene(1);auto r=registry(a,b);r.buckets[31]=r.buckets[0];auto f=filter();f.bucketMask=0x80000001U;
		Common::Array<uint> ids;TS_ASSERT(selectCollisionStaticProxies(r,f,box(),ids));const uint expected[]={1,0,1,0};TS_ASSERT_EQUALS(ids.size(),4U);for (uint i=0;i<ids.size();++i)TS_ASSERT_EQUALS(ids[i],expected[i]);
	}
	void testOwnerIgnoreAndRawMasksPreserveOriginalLeafFilters() {
		using namespace Reevengi::HD;auto a=scene(0),b=scene(1);auto r=registry(a,b);auto f=filter();Common::Array<uint> ids;
		f.owner=200;TS_ASSERT(selectCollisionStaticProxies(r,f,box(),ids));TS_ASSERT_EQUALS(ids.size(),1U);TS_ASSERT_EQUALS(ids[0],0U);
		f.owner=0;f.ignoreKind=1;f.ignoredProxy=10;TS_ASSERT(selectCollisionStaticProxies(r,f,box(),ids));TS_ASSERT_EQUALS(ids.size(),1U);TS_ASSERT_EQUALS(ids[0],1U);
		f.ignoreKind=2;TS_ASSERT(selectCollisionStaticProxies(r,f,box(),ids));TS_ASSERT_EQUALS(ids.size(),2U);
		f.groupMask=0x40000002;TS_ASSERT(selectCollisionStaticProxies(r,f,box(),ids));TS_ASSERT(ids.empty()); // Raw AND, no exclusion-list interpretation.
		f.groupMask=1;r.proxies[1].owner=0;f.owner=0;r.proxies[0].enabled=false;TS_ASSERT(selectCollisionStaticProxies(r,f,box(),ids));TS_ASSERT_EQUALS(ids.size(),1U);TS_ASSERT_EQUALS(ids[0],1U);
		f.options=0;TS_ASSERT(selectCollisionStaticProxies(r,f,box(),ids));TS_ASSERT(ids.empty());
	}
	void testNearestContactCarriesProxyAndObjectIdentityAcrossResources() {
		using namespace Reevengi::HD;auto a=scene(0),b=scene(1);auto r=registry(a,b);auto f=filter();
		for (bool recovery:{false,true}) { CollisionRegistrySphereResult out;TS_ASSERT(query(r,f,recovery,out));TS_ASSERT_EQUALS(out.proxy,20U);TS_ASSERT_EQUALS(out.subobject,1020U);TS_ASSERT_EQUALS(out.object.face,0U);TS_ASSERT_EQUALS(out.object.selected.plane.offset,-1); }
	}
	void testEqualNumericContactStillReplacesSourceProxyIdentity() {
		using namespace Reevengi::HD;auto a=scene(0);auto r=registry(a,a);CollisionRegistrySphereResult out;
		TS_ASSERT(query(r,filter(),false,out));TS_ASSERT_EQUALS(out.proxy,10U); // Both equal-fraction contacts accepted; left is visited last.
		TS_ASSERT_EQUALS(out.object.pair,0U);TS_ASSERT_EQUALS(out.object.face,0U);
	}
	void testObjectExclusionAndBoundsDoNotEraseEarlierContact() {
		using namespace Reevengi::HD;auto a=scene(0),b=scene(1);auto r=registry(a,b);auto f=filter();CollisionRegistrySphereResult out;
		r.proxies[1].objectExcluded=true;TS_ASSERT(query(r,f,true,out));TS_ASSERT_EQUALS(out.proxy,10U);
		r.proxies[1].objectExcluded=false;f.ignoreKind=1;f.ignoredObject=1020;out=CollisionRegistrySphereResult();TS_ASSERT(query(r,f,true,out));TS_ASSERT_EQUALS(out.proxy,10U);
		f.ignoreKind=0;b.objectBounds.minimum=Math::Vector3d(100,100,100);b.objectBounds.maximum=Math::Vector3d(110,110,110);out=CollisionRegistrySphereResult();TS_ASSERT(query(r,f,true,out));TS_ASSERT_EQUALS(out.proxy,10U);
	}
	void testTouchingBoundsAndInvalidTreePreserveTransaction() {
		using namespace Reevengi::HD;auto a=scene(0);auto r=registry(a,a);CollisionBox touch;touch.minimum=touch.maximum=Math::Vector3d(30,10,30);Common::Array<uint> ids;
		TS_ASSERT(queryCollisionRegistryTree(r.buckets[0],touch,2,ids));TS_ASSERT_EQUALS(ids.size(),2U);
		r.buckets[0].nodes[0].left=99;ids.clear();ids.push_back(77);TS_ASSERT(!queryCollisionRegistryTree(r.buckets[0],box(),2,ids));TS_ASSERT_EQUALS(ids[0],77U);
		CollisionRegistrySphereResult out;out.proxy=42;TS_ASSERT(!query(r,filter(),false,out));TS_ASSERT_EQUALS(out.proxy,42U);
	}
};
