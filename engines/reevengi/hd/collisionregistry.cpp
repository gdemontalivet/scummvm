/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionregistry.h"
namespace Reevengi { namespace HD {
static bool validBox(const CollisionBox &b) {
	for (uint i=0;i<3;++i) {
		const float lo=b.minimum.getData()[i],hi=b.maximum.getData()[i];
		if (!(lo>=-1000000 && hi<=1000000 && lo<=hi)) return false;
	}
	return true;
}
static bool overlaps(const CollisionBox &a,const CollisionBox &b) {
	for (uint i=0;i<3;++i) if (a.minimum.getData()[i]>b.maximum.getData()[i] || b.minimum.getData()[i]>a.maximum.getData()[i]) return false;
	return true;
}
bool queryCollisionRegistryTree(const CollisionRegistryTree &tree,const CollisionBox &bounds,
		uint proxyCount,Common::Array<uint> &proxies) {
	if (!validBox(bounds)) return false;
	Common::Array<uint> next,stack;
	if (tree.root==~0U) { proxies=next;return true; }
	if (tree.root>=tree.nodes.size() || !tree.nodes[tree.root].active || !validBox(tree.nodes[tree.root].bounds)) return false;
	if (!overlaps(bounds,tree.nodes[tree.root].bounds)) { proxies=next;return true; }
	stack.push_back(tree.root);uint visits=0;
	while (!stack.empty()) {
		const uint id=stack.back();stack.pop_back();
		if (id>=tree.nodes.size() || !tree.nodes[id].active || ++visits>1000000) return false;
		const auto &node=tree.nodes[id];
		if (node.right==~0U) {
			if (node.left>=proxyCount) return false;
			next.push_back(node.left);
		} else {
			const uint children[]={node.left,node.right};
			for (uint child:children) {
				if (child>=tree.nodes.size() || !tree.nodes[child].active || !validBox(tree.nodes[child].bounds)) return false;
				if (overlaps(bounds,tree.nodes[child].bounds)) stack.push_back(child);
			}
		}
	}
	proxies=next;return true;
}
bool selectCollisionStaticBucket(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
		uint bucket,const CollisionBox &bounds,Common::Array<uint> &proxies) {
	if(bucket>=32)return false;
	Common::Array<uint> next;
	if ((filter.options&2) && (filter.bucketMask&(1U<<bucket))) {
		Common::Array<uint> candidates;
		if (!queryCollisionRegistryTree(registry.buckets[bucket],bounds,registry.proxies.size(),candidates)) return false;
		for (uint id:candidates) {
			const auto &p=registry.proxies[id];
			if (!p.enabled || (p.owner && p.owner==filter.owner) ||
			    (filter.ignoreKind==1 && p.identity==filter.ignoredProxy) ||
			    !(p.groupMask&filter.groupMask) || !(p.bucketMask&filter.bucketMask) || !p.resource) continue;
			if (!p.identity) return false;
			next.push_back(id);
		}
	}
	proxies=next;return true;
}
bool selectCollisionStaticProxies(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
		const CollisionBox &bounds,Common::Array<uint> &proxies) {
	Common::Array<uint> next;
	for(uint bucket=0;bucket<32;++bucket) {
		Common::Array<uint> candidates;
		if(!selectCollisionStaticBucket(registry,filter,bucket,bounds,candidates))return false;
		for(uint id:candidates)next.push_back(id);
	}
	proxies=next;return true;
}
bool selectCollisionDynamicProxies(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
		const CollisionBox &bounds,Common::Array<uint> &proxies) {
	Common::Array<uint> next;
	for(uint bucket=0;bucket<32;++bucket) {
		if(!(filter.bucketMask&(1U<<bucket)))continue;
		const CollisionRegistryTree *families[]={&registry.stationary[bucket],&registry.moving[bucket]};
		for(const auto *tree:families) {
			Common::Array<uint> candidates;
			if(!queryCollisionRegistryTree(*tree,bounds,registry.proxies.size(),candidates))return false;
			for(uint id:candidates) {
				const auto &p=registry.proxies[id];
				if(!p.enabled || (p.owner && p.owner==filter.owner) ||
				   (filter.ignoreKind==1 && p.identity==filter.ignoredProxy) ||
				   !(p.groupMask&filter.groupMask) || !(p.bucketMask&filter.bucketMask) || !p.resource ||
				   !(filter.options&(p.frame.stationary ? 2:1)))continue;
				if(!p.identity)return false;next.push_back(id);
			}
		}
	}
	proxies=next;return true;
}
bool queryCollisionStaticSphere(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
		const CollisionBox &bounds,const Math::Vector3d &position,float radius,const Math::Vector3d &movement,
		const CollisionSurfaceRules &rules,uint16 mode,float tolerance,bool frontOnly,bool recovery,
		CollisionRegistrySphereResult &result) {
	Common::Array<uint> proxies;if (!selectCollisionStaticProxies(registry,filter,bounds,proxies)) return false;
	auto next=result;
	for (uint id:proxies) {
		const auto &p=registry.proxies[id];
		if (!p.objectEnabled || p.objectExcluded || (filter.ignoreKind==1 && p.objectIdentity==filter.ignoredObject)) continue;
		if (!p.objectIdentity || !validBox(p.resource->objectBounds)) return false;
		if (!overlaps(bounds,p.resource->objectBounds)) continue;
		bool changed=false;
		const bool valid=recovery ? querySbcSphereRecovery(*p.resource,bounds,position,radius,movement,filter.triangleMask,rules,mode,tolerance,frontOnly,next.object,&changed):
			querySbcSphere(*p.resource,bounds,position,radius,movement,filter.triangleMask,rules,mode,tolerance,frontOnly,next.object,&changed);
		if (!valid) return false;
		if (changed) { next.proxy=p.identity;next.subobject=p.objectIdentity; }
	}
	result=next;return true;
}
} }
