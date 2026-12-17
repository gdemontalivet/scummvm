/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionregistry.h"
namespace Reevengi { namespace HD {
static CollisionRegistryTree *familyTree(CollisionStaticRegistry &registry,int family,uint bucket) {
	if (bucket>=32) return nullptr;
	if (family==-1) return &registry.buckets[bucket];
	if (family==0) return &registry.stationary[bucket];
	if (family==1) return &registry.moving[bucket];
	return nullptr;
}
bool addCollisionProxy(CollisionStaticRegistry &registry,const CollisionStaticProxy &proxy,uint bucket,
		uint &handle,uint limit) {
	if (!proxy.resource || !proxy.identity || !proxy.objectIdentity || bucket>=32 || limit>1000000) return false;
	for (const auto &p:registry.proxies) if (p.identity==proxy.identity || p.objectIdentity==proxy.objectIdentity) return false;
	CollisionStaticProxy next=proxy;next.frame=CollisionFrame();next.family=-1;next.bucket=bucket;next.bucketMask=1U<<bucket;
	const CollisionBox bounds{proxy.resource->mesh.minimum,proxy.resource->mesh.maximum};
	const uint id=registry.proxies.size();
	if (!insertCollisionRegistryLeaf(registry.buckets[bucket],bounds,id,next.leaf,limit)) return false;
	registry.proxies.push_back(next);handle=id;return true;
}
static bool applyProxyFrame(CollisionStaticRegistry &registry,uint handle,
		const CollisionTransform *matrix,byte hint,uint limit,bool queued) {
	if (handle>=registry.proxies.size() || limit>1000000) return false;
	auto &proxy=registry.proxies[handle];
	if (!proxy.resource || proxy.objectExcluded || (matrix && !proxy.enabled && !queued)) return false;
	auto *source=familyTree(registry,proxy.family,proxy.bucket);
	if (!source || proxy.leaf>=source->nodes.size()) return false;
	const auto &leaf=source->nodes[proxy.leaf];
	if (!leaf.active || leaf.right!=~0U || leaf.left!=handle) return false;
	if (!matrix && !proxy.frame.transformed) return true;
	CollisionFrame next=proxy.frame;uint status;
	if ((!matrix || proxy.enabled) && !assignCollisionFrame(next,matrix,matrix ? hint:1,true,status)) return false;
	const int family=matrix ? (next.stationary==1 ? 0:1):-1;
	CollisionBox bounds;
	if (!collisionFrameBounds(CollisionBox{proxy.resource->mesh.minimum,proxy.resource->mesh.maximum},next,bounds)) return false;
	auto *destination=familyTree(registry,family,proxy.bucket);uint newLeaf=proxy.leaf;
	if (source==destination) {
		if (!updateCollisionRegistryLeaf(*source,proxy.leaf,bounds,2,limit)) return false;
	} else if (!transferCollisionRegistryLeaf(*source,proxy.leaf,*destination,bounds,handle,newLeaf,limit)) return false;
	proxy.frame=next;proxy.family=family;proxy.leaf=newLeaf;return true;
}
bool updateCollisionProxyFrame(CollisionStaticRegistry &registry,uint handle,
		const CollisionTransform *matrix,byte hint,uint limit) {
	return applyProxyFrame(registry,handle,matrix,hint,limit,false);
}
bool queueCollisionProxyFrame(CollisionStaticRegistry &registry,uint handle,
		const CollisionTransform &matrix,byte hint,uint lane,uint limit) {
	if (lane>=41 || handle>=registry.proxies.size() || limit>1000000) return false;
	const auto &proxy=registry.proxies[handle];
	if (!proxy.resource || !proxy.enabled || registry.frameCursor[lane]>registry.frameCommands[lane].size() || registry.frameCommands[lane].size()-registry.frameCursor[lane]>=limit) return false;
	for(float v:matrix.value)if(!(v>=-1000000 && v<=1000000))return false;
	CollisionFrameCommand command;command.handle=handle;command.matrix=matrix;command.stationaryHint=hint;
	registry.frameCommands[lane].push_back(command);return true;
}
bool flushCollisionProxyFrames(CollisionStaticRegistry &registry,uint limit) {
	if (limit>1000000) return false;
	for(uint lane=0;lane<41;++lane) {
		auto &commands=registry.frameCommands[lane];auto &cursor=registry.frameCursor[lane];
		if(cursor>commands.size())return false;
		while(cursor<commands.size()) {
			const auto &command=commands[cursor];
			if(!applyProxyFrame(registry,command.handle,&command.matrix,command.stationaryHint,limit,true))return false;
			++cursor;
		}
		commands.clear();cursor=0;
	}
	return true;
}
} }
