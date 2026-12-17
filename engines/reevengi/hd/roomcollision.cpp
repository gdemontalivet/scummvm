/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/roomcollision.h"
namespace Reevengi { namespace HD {
bool bindRoomAuxiliaryCollision(Common::SeekableReadStream&file,const ArcIndex&archive,
		const Common::String&name,uint slot,uint32 group,RoomCollisionScene&scene,Common::String&error){
	if(!scene.lineRegistries.bound||!group||name.empty()){error="Auxiliary SBC requires a bound room, original resource and group";return false;}
	for(const auto&owned:scene.auxiliary)if(owned->slot==slot||owned->resource==name){error="Duplicate room auxiliary SBC slot/resource";return false;}
	Common::SharedPtr<RoomCollisionScene::Auxiliary> owned(new RoomCollisionScene::Auxiliary());
	owned->slot=slot;owned->resource=name;bool found=false;
	for(uint i=0;i<archive.entries().size();++i){const auto&entry=archive.entries()[i];if(entry.path!=name)continue;
		if(found||entry.type!=0x51fc779f){error="Duplicate or unexpected auxiliary SBC resource";return false;}
		found=true;Common::Array<byte> bytes;
		if(!archive.readEntry(file,i,bytes,error)||!decodeSbcCollision(bytes,owned->collision,error))return false;
	}
	if(!found){error="Original auxiliary SBC resource is missing: "+name;return false;}
	CollisionStaticProxy proxy;uint32 identity=1;
	for(const auto&p:scene.registry.proxies){const uint32 high=MAX(p.identity,p.objectIdentity);if(high==0xffffffffU){error="Auxiliary SBC proxy identity overflow";return false;}identity=MAX(identity,high+1);}
	proxy.identity=proxy.objectIdentity=identity;proxy.resource=&owned->collision;
	proxy.enabled=proxy.objectEnabled=true;proxy.groupMask=group;proxy.bucketMask=1;
	if(!addCollisionProxy(scene.registry,proxy,0,owned->proxy)){error="Auxiliary SBC registration refused";return false;}
	scene.auxiliary.push_back(owned);error.clear();return true;
}
bool unbindRoomAuxiliaryCollision(uint slot,RoomCollisionScene&scene,Common::String&error){
	for(uint i=0;i<scene.auxiliary.size();++i){
		const auto&owned=scene.auxiliary[i];
		if(owned->slot!=slot)continue;
		if(owned->proxy>=scene.registry.proxies.size()){error="Auxiliary SBC proxy handle is out of range";return false;}
		auto&p=scene.registry.proxies[owned->proxy];
		if(p.leaf!=~0U&&!removeCollisionRegistryLeaf(scene.registry.buckets[p.bucket],p.leaf)){error="Auxiliary SBC leaf removal refused";return false;}
		p.enabled=p.objectEnabled=false;p.leaf=~0U;p.resource=nullptr;
		scene.auxiliary.remove_at(i);error.clear();return true;
	}
	error="Auxiliary SBC slot is not bound";return false;
}
void rebuildRoomPlayerCollision(const RoomCollisionScene&scene,bool filterPlayerCategory,SceneMesh&out){
	out=SceneMesh();
	const auto appendMesh=[&](const SceneMesh&src){
		const uint base=out.vertices.size();
		for(const auto&v:src.vertices)out.vertices.push_back(v);
		for(const auto&t:src.triangles){
			if(filterPlayerCategory&&!collisionAttributeMatches(0x200,t.collisionFlags))continue;
			auto copy=t;
			for(uint k=0;k<3;++k)copy.vertex[k]+=base;
			out.triangles.push_back(copy);
		}
	};
	if(scene.present[0])appendMesh(scene.resources[0].mesh);
	for(const auto&aux:scene.auxiliary)if(aux&&aux->proxy<scene.registry.proxies.size()&&scene.registry.proxies[aux->proxy].enabled&&(scene.registry.proxies[aux->proxy].groupMask&0x23))appendMesh(aux->collision.mesh);
	if(!out.vertices.empty()){
		out.minimum=out.maximum=out.vertices[0];
		for(const auto&v:out.vertices)for(uint a=0;a<3;++a){out.minimum.getData()[a]=MIN(out.minimum.getData()[a],v.getData()[a]);out.maximum.getData()[a]=MAX(out.maximum.getData()[a],v.getData()[a]);}
	}
}
bool registerRoomCollisionResources(const SbcCollision *main,const SbcCollision *extra,
		uint32 objectMask,CollisionStaticRegistry &registry) {
	CollisionStaticRegistry next;
	const SbcCollision *resources[]={main,extra};
	for (uint slot=0;slot<2;++slot) {
		if (!resources[slot]) continue;
		CollisionStaticProxy proxy;
		proxy.identity=proxy.objectIdentity=next.proxies.size()+1;
		proxy.enabled=true;proxy.objectEnabled=(objectMask&1)!=0;
		proxy.resource=resources[slot];proxy.groupMask=1U<<slot;proxy.bucketMask=1;
		uint handle;
		if (!addCollisionProxy(next,proxy,0,handle)) return false;
	}
	registry=next;return true;
}
bool loadRoomCollision(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,
		Common::SharedPtr<RoomCollisionScene> &scene,Common::String &error) {
	Common::SharedPtr<RoomCollisionScene> next(new RoomCollisionScene());
	const Common::String stem=Common::String::format("r%u%02x",stage,room);
	const Common::String main=Common::String::format("room\\sbc\\st%02u\\%s\\%s",stage,stem.c_str(),stem.c_str());
	for (uint i=0;i<archive.entries().size();++i) {
		const auto &entry=archive.entries()[i];
		if (entry.path!=main && entry.path!=main+"e") continue;
		const uint slot=entry.path==main ? 0:1;
		if (next->present[slot] || entry.type!=0x51fc779f) {error="Duplicate or unexpected room SBC resource";return false;}
		Common::Array<byte> bytes;
		if (!archive.readEntry(file,i,bytes,error) || !decodeSbcCollision(bytes,next->resources[slot],error)) return false;
		next->present[slot]=true;
	}
	if (!registerRoomCollisionResources(next->present[0] ? &next->resources[0]:nullptr,
		next->present[1] ? &next->resources[1]:nullptr,next->objectMask,next->registry)) {error="Room collision registration failed";return false;}
	// Publish the complete owned snapshot only after both resources/registries
	// load successfully. New scenes start with no extra registered owners, as
	// do their source managers; absent asset-driven families are audited for
	// this installation, rather than inferred from a failed query.
	next->lineRegistries.bound=true;
	scene=next;error.clear();return true;
}
} }
