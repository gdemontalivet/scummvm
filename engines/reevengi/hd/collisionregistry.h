/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONREGISTRY_H
#define REEVENGI_HD_COLLISIONREGISTRY_H
#include "engines/reevengi/hd/collisionframe.h"
namespace Reevengi { namespace HD {
struct CollisionRegistryNode {
	CollisionBox bounds;
	// Original binary registry tree: a missing right child denotes a leaf,
	// whose left slot is a proxy payload. Native indices use ~0 for null.
	uint left=~0U,right=~0U;
	uint parent=~0U;
	bool active=true;
};
struct CollisionRegistryTree {
	Common::Array<CollisionRegistryNode> nodes;
	uint root=~0U;
	uint leafCount=0;
	Common::Array<uint> freeNodes;
};
// Original a62b30/a62820 insertion, a62cd0 removal and a63820 updates.
// Start with an empty tree; returned leaf handles survive bounds updates.
// Update modes:0 refit,1 reattach only on escape,2 reattach from root.
// The node limit is a refusal guard, not a retail scene default. Failed work
// preserves tree, free pool, counters and the caller's handle. Edits are
// journaled along the affected paths rather than copying the entire tree.
bool insertCollisionRegistryLeaf(CollisionRegistryTree &tree,const CollisionBox &bounds,
	uint proxy,uint &leaf,uint nodeLimit=1000000);
bool removeCollisionRegistryLeaf(CollisionRegistryTree &tree,uint leaf);
bool updateCollisionRegistryLeaf(CollisionRegistryTree &tree,uint leaf,const CollisionBox &bounds,
	uint mode,uint nodeLimit=1000000);
// Source remove/insert across two registry families, committed together.
// Neither tree nor the returned destination handle changes on refusal.
bool transferCollisionRegistryLeaf(CollisionRegistryTree &source,uint sourceLeaf,
	CollisionRegistryTree &destination,const CollisionBox &bounds,uint proxy,uint &destinationLeaf,
	uint nodeLimit=1000000);
struct CollisionStaticProxy {
	uint32 identity=0,owner=0,groupMask=0,bucketMask=0;
	bool enabled=false;
	const SbcCollision *resource=nullptr; // Immutable, caller-owned resource.
	uint32 objectIdentity=0;
	bool objectEnabled=false,objectExcluded=false;
	// Managed registration state. Query-only fixtures may leave these unset.
	CollisionFrame frame;
	int family=-1; // -1 untransformed,0 stationary transformed,1 moving.
	uint bucket=0,leaf=~0U;
};
struct CollisionFrameCommand {
	uint handle=~0U;
	CollisionTransform matrix;
	byte stationaryHint=0;
};
struct CollisionStaticRegistry {
	Common::Array<CollisionStaticProxy> proxies;
	CollisionRegistryTree buckets[32];
	CollisionRegistryTree stationary[32],moving[32];
	// Original79ad40 has41 source lanes, drained in lane order. Native
	// submissions are serialized; lane identity does not imply thread safety.
	Common::Array<CollisionFrameCommand> frameCommands[41];
	uint frameCursor[41]={};
};
// Explicit caller-owned resource/identity metadata. Registers a fresh proxy
// in the untransformed tree; this is not resource caching/refcount ownership.
bool addCollisionProxy(CollisionStaticRegistry &registry,const CollisionStaticProxy &proxy,uint bucket,
	uint &handle,uint nodeLimit=1000000);
// Original79ba90/a5c000/a5c250 root-frame registration. Existing custom
// per-object frames are refused until their secondary registries are bound.
// Disabled proxies refuse a new matrix but may clear an existing transform.
// False preserves frame, leaf metadata and every affected tree.
bool updateCollisionProxyFrame(CollisionStaticRegistry &registry,uint handle,
	const CollisionTransform *matrix,byte stationaryHint,uint nodeLimit=1000000);
// Original queued matrix-copy path and root-frame phase of the source flush.
// A proxy disabled after enqueue retains its old frame, but still undergoes
// the original family update. Failed flushes retain the unprocessed suffix;
// already committed commands are never replayed. Other source queue phases,
// per-object frames and notifications are separate executors.
bool queueCollisionProxyFrame(CollisionStaticRegistry &registry,uint handle,
	const CollisionTransform &matrix,byte stationaryHint,uint lane,uint commandLimit=1000000);
bool flushCollisionProxyFrames(CollisionStaticRegistry &registry,uint nodeLimit=1000000);
struct CollisionRegistryFilter {
	uint32 options=0,groupMask=0,bucketMask=0,triangleMask=0,owner=0;
	uint32 ignoreKind=0,ignoredProxy=0,ignoredObject=0;
};
// Original a5e940 binary AABB traversal. Root/child bounds are inclusive;
// left then right pushes produce right-first leaf callbacks, without an
// early exit on hits. Invalid traversed input preserves the supplied list.
bool queryCollisionRegistryTree(const CollisionRegistryTree &tree,const CollisionBox &bounds,
	uint proxyCount,Common::Array<uint> &proxies);
// Original a428a0 + a46a10 static stage. options mask0x2 gates this stage;
// a44e50's encompassing mask0x4 gate belongs to its caller. Bucket order is
// 0..31. Raw proxy mask ANDs differ from triangle attribute predicates.
// Bounds are the caller's effective shape (including an explicit override).
bool selectCollisionStaticProxies(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
	const CollisionBox &bounds,Common::Array<uint> &proxies);
// One source bucket with the full profile mask retained for leaf filtering.
// Used when object callbacks can change the bounds before the next bucket.
bool selectCollisionStaticBucket(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
	uint bucket,const CollisionBox &bounds,Common::Array<uint> &proxies);
// Original a426a0/a42ca0 root-frame stage: each bucket visits stationary
// before moving. The raw stationary byte gates options1 (zero) or2 (nonzero),
// independently of which tree contains the proxy. False preserves the list.
bool selectCollisionDynamicProxies(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
	const CollisionBox &bounds,Common::Array<uint> &proxies);
struct CollisionRegistrySphereResult {
	SbcSphereResult object;
	uint32 proxy=0,subobject=0;
};
// Static stage only, with explicit registration metadata and a supplied
// sphere/profile. Object enable/exclusion/ignored-object and original object
// bounds are honored. Notification side effects, transformed/dynamic proxies,
// other query stages and original proxy registration/lifetime remain separate.
// False preserves result, including selected proxy/resource-local identity.
bool queryCollisionStaticSphere(const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
	const CollisionBox &bounds,const Math::Vector3d &position,float radius,const Math::Vector3d &movement,
	const CollisionSurfaceRules &rules,uint16 mode,float tolerance,bool frontOnly,bool recovery,
	CollisionRegistrySphereResult &result);
} }
#endif
