/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ROOMCOLLISION_H
#define REEVENGI_HD_ROOMCOLLISION_H
#include "engines/reevengi/hd/arc.h"
#include "engines/reevengi/hd/collisionregistry.h"
#include "engines/reevengi/hd/collisionlinescene.h"
#include "common/ptr.h"
namespace Reevengi { namespace HD {
// Original494600 registers main then extra in bucket0 and finally assigns
// groups1 and2. Object enable bits come from494170's all-ones room mask.
// Resources must outlive this registry. Native nonzero identities stand for
// source proxy/object addresses; they are not the source's zero-based handles.
bool registerRoomCollisionResources(const SbcCollision *main,const SbcCollision *extra,
	uint32 objectMask,CollisionStaticRegistry &registry);
// One shared scene owns the immutable SBCs referenced by its registry. Room
// transitions stage a new instance and publish it only after successful entry.
// Mutable actor/puzzle proxies and their notifications are separate registries.
struct RoomCollisionScene {
	struct Auxiliary {
		Common::String resource;
		SbcCollision collision;
		uint slot=0,proxy=~0U;
	};
	SbcCollision resources[2];
	// Room48DEB0 owners are independent of the main/extra494600 pair. Stable
	// allocations keep every registry resource pointer valid as slots are added.
	Common::Array<Common::SharedPtr<Auxiliary>> auxiliary;
	bool present[2]={false,false};
	CollisionStaticRegistry registry;
	// Live query views share the exact owned registry/resources above. They
	// survive room-local enable/frame updates; they are never render-mesh copies.
	// The installed RE corpus has no ScrollGeometry/DSC/heightfield owners
	// (separate source+asset audits). Keep canonical stages enabled and let any
	// subsequently instantiated owner populate its actual registry here.
	CollisionExtendedScene lineRegistries;
	CollisionLineScene lineScene;
	uint32 objectMask=0xffffffffU;
	RoomCollisionScene() { lineRegistries.roots=&registry;lineRegistries.c8Enabled=lineRegistries.c9Enabled=true;lineScene.registries=&lineRegistries; }
private:
	RoomCollisionScene(const RoomCollisionScene &);
	RoomCollisionScene &operator=(const RoomCollisionScene &);
};
// Missing extra is normal; a malformed or duplicate named resource refuses
// the transition. Missing main is left to the caller's room requirements.
bool loadRoomCollision(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,
	Common::SharedPtr<RoomCollisionScene> &scene,Common::String &error);
// Bind a named original SBC to its room slot and source group mask. Decoding
// and registration complete before publication. A duplicate slot/resource or
// missing named resource refuses; it never becomes an unobstructed query.
bool bindRoomAuxiliaryCollision(Common::SeekableReadStream &,const ArcIndex &,
	const Common::String &resource,uint slot,uint32 group,RoomCollisionScene &,Common::String &error);
bool unbindRoomAuxiliaryCollision(uint slot,RoomCollisionScene &,Common::String &error);
void rebuildRoomPlayerCollision(const RoomCollisionScene &scene,bool filterPlayerCategory,SceneMesh &out);
} }
#endif
