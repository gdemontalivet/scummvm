/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_ARMOR_H
#define REEVENGI_HD_ARMOR_H
#include "engines/reevengi/hd/graveyard.h"
#include "engines/reevengi/hd/animation.h"
namespace Reevengi {
namespace HD {
struct ArmorObjectProfile {
	uint model=0, slot=0;
	Math::Vector3d position;
	float yaw=0;
};
bool armorObjectProfile(uint index, ArmorObjectProfile &profile);
// Source 626800's finite coordinate-crossing test. Previous is the object's
// previous actor position, not the previous target or the player's position.
bool armorPathEnd(const Math::Vector3d &position,const Math::Vector3d &previous,uint corner,uint axis,bool &crossed);
struct ArmorBarriers {
	float left=497.66900634765625f, right=102.33100128173828f;
	float gate=448.021484375f, pedestal=445;
};
// A single original event update, including its deliberate overshoot and
// next-update clamp. Signals correspond to context bits 7,8,11. Scene/event
// scheduling and the remaining knight controller are separate callers.
bool advanceArmorBarriers(ArmorBarriers &state,bool opening,float units,uint &signals);
bool advanceArmorPedestal(ArmorBarriers &state,bool raising,float units,bool &finished);
struct ArmorPath {
	Math::Vector3d position=Math::Vector3d(-14.6179991f,400,-560.401001f),previous=position;
	float yaw=0;
	uint turns=0; // Source context bits1..4; retained when reversing mid-path.
};
bool turnArmorPath(ArmorPath &path,uint corner,float degrees,float units);
bool advanceArmorPath(ArmorPath &path,bool returning,bool atPedestal,float units,bool &finished);
struct ArmorTrap {
	enum Phase { kIdle,kLower,kClose,kLook,kHunt,kWithdraw,kRaise,kOpen,kReturn,kCrush,kDead };
	Phase phase=kIdle;
	ArmorBarriers barriers;
	ArmorPath path;
	float frame=0,wait=0,contactPush=0;
	uint motion=0,signals=0;
	bool cutoff=false,firstLook=true;
	bool busy() const { return phase!=kIdle && phase!=kHunt && phase!=kReturn && phase!=kDead; }
	bool unsafe() const { return phase!=kIdle; }
};
// Source item/flag transactions. Scene callers validate the authored region
// and prepare presentation before publishing these candidates.
bool takeArmorKey(ProgressState &progress,ArmorTrap &trap);
bool returnArmorKey(ProgressState &progress,ArmorTrap &trap,uint slot);
struct ArmorObject : GraveyardObject {
	Common::Array<PlayerBone> bones;
	Common::Array<MotionClip> motions;
	Common::Array<Math::Vector3d> pose,normals;
};
struct ArmorRoomScene {
	bool loaded=false;
	Common::Array<ArmorObject> objects;
	Common::Array<ArmorObjectProfile> profiles;
	GraveyardObject key;
	uint keyItem=0;
	Math::Vector3d keyPosition;
	Math::Vector3d keyOffset;
	SceneMesh baseCollision,pedestalBarrier,exitBarrier;
	ArmorTrap trap;
};
} // namespace HD
} // namespace Reevengi
#endif
