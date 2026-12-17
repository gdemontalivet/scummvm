#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/roomcollision.h"
#include "engines/reevengi/hd/weaponvisibility.h"
#include "common/endian.h"
#include "common/memstream.h"
class HDRoomCollisionTestSuite : public CxxTest::TestSuite {
	Reevengi::HD::SbcCollision resource() {
		using namespace Reevengi::HD;SbcCollision s;
		s.mesh.minimum=Math::Vector3d(-20,-10,-20);s.mesh.maximum=Math::Vector3d(30,10,30);
		s.objectBounds.minimum=Math::Vector3d(0,0,0);s.objectBounds.maximum=Math::Vector3d(20,0,20);
		s.mesh.vertices.push_back(Math::Vector3d(0,0,0));s.mesh.vertices.push_back(Math::Vector3d(0,0,20));s.mesh.vertices.push_back(Math::Vector3d(20,0,0));
		SceneTriangle t;t.vertex[0]=0;t.vertex[1]=1;t.vertex[2]=2;t.surfaceNormal=Math::Vector3d(0,1,0);s.mesh.triangles.push_back(t);
		CollisionPair p;p.face[1]=65535;p.category=2;s.pairs.push_back(p);
		CollisionTreeNode n;n.flags=0x10;n.bounds[0]=s.objectBounds;s.trees[0].nodes.push_back(n);return s;
	}
public:
	void testMainExtraRegistrationUsesOriginalOrderGroupsAndGlobalBounds() {
		using namespace Reevengi::HD;auto main=resource(),extra=resource();CollisionStaticRegistry r;
		TS_ASSERT(registerRoomCollisionResources(&main,&extra,~0U,r));TS_ASSERT_EQUALS(r.proxies.size(),2U);TS_ASSERT_EQUALS(r.buckets[0].leafCount,2U);
		const auto &a=r.proxies[0],&b=r.proxies[1];TS_ASSERT_EQUALS(a.groupMask,1U);TS_ASSERT_EQUALS(b.groupMask,2U);TS_ASSERT_EQUALS(a.bucketMask,1U);TS_ASSERT_EQUALS(b.bucketMask,1U);
		TS_ASSERT_EQUALS(a.owner,0U);TS_ASSERT(a.enabled && b.enabled && a.objectEnabled && b.objectEnabled);TS_ASSERT(!a.objectExcluded && !b.objectExcluded);TS_ASSERT_EQUALS(a.resource,&main);TS_ASSERT_EQUALS(b.resource,&extra);
		CollisionRegistryFilter f;f.options=2;f.groupMask=3;f.bucketMask=1;Common::Array<uint> ids;
		TS_ASSERT(selectCollisionStaticProxies(r,f,CollisionBox{main.mesh.minimum,main.mesh.maximum},ids));TS_ASSERT_EQUALS(ids.size(),2U);TS_ASSERT_EQUALS(ids[0],1U);TS_ASSERT_EQUALS(ids[1],0U);
		TS_ASSERT_EQUALS(r.buckets[0].nodes[r.buckets[0].root].bounds.minimum,main.mesh.minimum);
		for (uint i=1;i<32;++i) TS_ASSERT_EQUALS(r.buckets[i].root,~0U);
	}
	void testObjectMaskDisablesSubobjectWithoutRemovingBroadPhaseProxy() {
		using namespace Reevengi::HD;auto main=resource();CollisionStaticRegistry r;CollisionRegistryFilter f;f.options=2;f.groupMask=f.bucketMask=1;f.triangleMask=2;
		CollisionSurfaceRules rules;CollisionBox box{main.mesh.minimum,main.mesh.maximum};
		for (uint32 mask:{0U,2U,1U,0xffffffffU}) {
			TS_ASSERT(registerRoomCollisionResources(&main,nullptr,mask,r));CollisionRegistrySphereResult hit;
			TS_ASSERT(queryCollisionStaticSphere(r,f,box,Math::Vector3d(5,1,5),2,Math::Vector3d(),rules,0,.01f,false,true,hit));TS_ASSERT_EQUALS(hit.object.selected.hit,bool(mask&1));TS_ASSERT_EQUALS(r.buckets[0].leafCount,1U);
		}
	}
	void testExtraOnlyKeepsGroupTwoAndEmptyRegistrationClearsOldRoom() {
		using namespace Reevengi::HD;auto extra=resource();CollisionStaticRegistry r;TS_ASSERT(registerRoomCollisionResources(nullptr,&extra,~0U,r));TS_ASSERT_EQUALS(r.proxies.size(),1U);TS_ASSERT_EQUALS(r.proxies[0].groupMask,2U);
		TS_ASSERT(registerRoomCollisionResources(nullptr,nullptr,0,r));TS_ASSERT(r.proxies.empty());TS_ASSERT_EQUALS(r.buckets[0].root,~0U);
	}
	void testMalformedExtraDoesNotReplacePriorRegistryOrResources() {
		using namespace Reevengi::HD;auto main=resource(),extra=resource();CollisionStaticRegistry r;TS_ASSERT(registerRoomCollisionResources(&main,nullptr,~0U,r));extra.mesh.minimum.x()=NAN;
		TS_ASSERT(!registerRoomCollisionResources(&main,&extra,~0U,r));TS_ASSERT_EQUALS(r.proxies.size(),1U);TS_ASSERT_EQUALS(r.proxies[0].resource,&main);TS_ASSERT_EQUALS(r.buckets[0].leafCount,1U);
	}
	void testBadNamedResourcePreservesSharedSceneButUnrelatedResourceIsIgnored() {
		using namespace Reevengi::HD;
		static const byte packed[]={0x78,0x9c,0x8b,0x70,0x0b,0x66,0x28,0x49,0x2d,0x2e,0xd1,0x2d,0xca,0xcf,0xcf,0x05,0x00,0x1d,0xb8,0x04,0x9c};
		Common::Array<byte> data;data.resize(88+sizeof(packed));memset(data.data(),0,data.size());memcpy(data.data(),"ARC",3);WRITE_LE_UINT16(data.data()+4,7);WRITE_LE_UINT16(data.data()+6,1);
		const char *path="room\\sbc\\st01\\r106\\r106";memcpy(data.data()+8,path,strlen(path));WRITE_LE_UINT32(data.data()+72,0x51fc779f);WRITE_LE_UINT32(data.data()+76,sizeof(packed));WRITE_LE_UINT32(data.data()+80,13|(2U<<29));WRITE_LE_UINT32(data.data()+84,88);memcpy(data.data()+88,packed,sizeof(packed));
		Common::MemoryReadStream stream(data.data(),data.size());ArcIndex a;Common::String error;TS_ASSERT(a.load(stream,error));Common::SharedPtr<RoomCollisionScene> scene(new RoomCollisionScene()),kept=scene;
		TS_ASSERT(!scene->lineRegistries.bound);TS_ASSERT_EQUALS(scene->lineScene.registries,&scene->lineRegistries);
		TS_ASSERT(!loadRoomCollision(stream,a,1,6,scene,error));TS_ASSERT_EQUALS(scene.get(),kept.get());TS_ASSERT(!error.empty());TS_ASSERT(!scene->lineRegistries.bound);
		TS_ASSERT(loadRoomCollision(stream,a,1,5,scene,error));TS_ASSERT_DIFFERS(scene.get(),kept.get());TS_ASSERT(scene->registry.proxies.empty());TS_ASSERT_EQUALS(scene->objectMask,0xffffffffU);
		TS_ASSERT(scene->lineRegistries.bound);TS_ASSERT_EQUALS(scene->lineRegistries.roots,&scene->registry);TS_ASSERT_EQUALS(scene->lineScene.registries,&scene->lineRegistries);TS_ASSERT(scene->lineRegistries.c8Enabled && scene->lineRegistries.c9Enabled);
	}
	void testLiveLineViewUsesOwnedResourceAndImmediateRegistryChanges() {
		using namespace Reevengi::HD;Common::SharedPtr<RoomCollisionScene> scene(new RoomCollisionScene());
		scene->resources[1]=resource();scene->resources[1].trees[0].bounds=scene->resources[1].objectBounds;scene->resources[1].pairs[0].category=0x400;
		TS_ASSERT(registerRoomCollisionResources(nullptr,&scene->resources[1],~0U,scene->registry));scene->lineRegistries.bound=true;
		WeaponSceneVisibility visibility(scene->lineScene,sourceCollisionLineConfig());bool clear=true;
		TS_ASSERT(visibility.targetClear(1,Math::Vector3d(5,10,5),Math::Vector3d(5,-10,5),clear));TS_ASSERT(!clear);
		scene->registry.proxies[0].objectEnabled=false;
		TS_ASSERT(visibility.targetClear(1,Math::Vector3d(5,10,5),Math::Vector3d(5,-10,5),clear));TS_ASSERT(clear);
		scene->registry.proxies[0].objectEnabled=true;scene->resources[1].pairs[0].category=0x100;
		TS_ASSERT(visibility.targetClear(1,Math::Vector3d(5,10,5),Math::Vector3d(5,-10,5),clear));TS_ASSERT(clear);
	}
};
