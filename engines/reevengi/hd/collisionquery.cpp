/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionquery.h"
namespace Reevengi { namespace HD {
static bool validBox(const CollisionBox &box) {
	for(uint a=0;a<3;++a) {
		if(!(box.minimum.getData()[a]>=-1000000 && box.maximum.getData()[a]<=1000000 &&
			box.minimum.getData()[a]<=box.maximum.getData()[a]))return false;
	}
	return true;
}
static bool overlaps(const CollisionBox &a,const CollisionBox &b) {
	for(uint axis=0;axis<3;++axis) {
		if(a.minimum.getData()[axis]>b.maximum.getData()[axis] || b.minimum.getData()[axis]>a.maximum.getData()[axis])return false;
	}
	return true;
}
bool queryCollisionRootSphere(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
		const CollisionSphereQuery &query,uint slotA,uint slotB,const CollisionSurfaceRules &rules,
		uint16 mode,float tolerance,bool frontOnly,bool recovery,CollisionRootSphereResult &result) {
	if(!(filter.options&4))return true;
	CollisionPreparedSphere world;if(!prepareCollisionSphereQuery(query,nullptr,world))return false;
	return queryCollisionRootSphereFromBounds(registry,filter,query,world.bounds,slotA,slotB,rules,mode,tolerance,frontOnly,recovery,result);
}
bool queryCollisionRootSphereFromBounds(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
		const CollisionSphereQuery &query,const CollisionBox &initialBounds,uint slotA,uint slotB,const CollisionSurfaceRules &rules,
		uint16 mode,float tolerance,bool frontOnly,bool recovery,CollisionRootSphereResult &result) {
	if(!(filter.options&4))return true;
	if(slotA>2 || slotB>2 || query.frameKind!=0 || !validBox(initialBounds))return false;
	CollisionPreparedSphere world;if(!prepareCollisionSphereQuery(query,nullptr,world))return false;
	CollisionBox sharedBounds=initialBounds;
	auto next=result;
	// Static traversal snapshots one bucket's bounds before callbacks. The
	// dynamic stage prepares temporary local boxes and leaves sharedBounds.
	for(uint stage=0;stage<33;++stage) {
		const bool dynamic=stage==32;
		Common::Array<uint> proxies;
		if(!(dynamic ? selectCollisionDynamicProxies(registry,filter,sharedBounds,proxies):
			selectCollisionStaticBucket(registry,filter,stage,sharedBounds,proxies)))return false;
		for(uint id:proxies) {
			const auto &proxy=registry.proxies[id];
			if(!validBox(proxy.resource->objectBounds))return false;
			if(!dynamic && !overlaps(sharedBounds,proxy.resource->objectBounds))continue;
			if(!proxy.objectEnabled || proxy.objectExcluded || (filter.ignoreKind==1 && proxy.objectIdentity==filter.ignoredObject))continue;
			if(!proxy.objectIdentity)return false;
			CollisionQueryFrame frame;CollisionPreparedSphere prepared=world;
			if(dynamic) {
				if(!bindCollisionQueryFrame(proxy.frame,slotA,slotB,frame) || !prepareCollisionSphereQuery(query,&frame,prepared))return false;
				if(!overlaps(prepared.bounds,proxy.resource->objectBounds))continue;
			} else sharedBounds=prepared.bounds;
			const auto &treeBounds=proxy.resource->trees[0].bounds;
			if(!validBox(treeBounds))return false;
			if(!overlaps(prepared.bounds,treeBounds))continue;
			// Original a56330/a56b50 add the active base to the sphere
			// offset here. Broad-phase bounds retain their separate order.
			const auto center=prepared.position+prepared.offset;bool changed=false;
			const bool valid=recovery ? querySbcSphereRecovery(*proxy.resource,prepared.bounds,center,prepared.radius,prepared.movement,
				filter.triangleMask,rules,mode,tolerance,frontOnly,next.selected.object,&changed,&next.frame,&frame):
				querySbcSphere(*proxy.resource,prepared.bounds,center,prepared.radius,prepared.movement,
				filter.triangleMask,rules,mode,tolerance,frontOnly,next.selected.object,&changed,&next.frame,&frame);
			if(!valid)return false;
			if(changed) {
				next.selected.proxy=proxy.identity;next.selected.subobject=proxy.objectIdentity;
				next.frame=frame;next.position=prepared.position;next.movement=prepared.movement;
				next.variant=0;
			}
		}
	}
	result=next;return true;
}
} }
