/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_HANDGUN_H
#define REEVENGI_HD_HANDGUN_H
#include "engines/reevengi/hd/weapon.h"
namespace Reevengi {
namespace HD {
struct HandgunInput {
	bool ready=false,attack=false,reload=false;
	uint height=1;
	int walk=0;
};
struct HandgunState {
	enum Phase { kLowered,kDraw,kReady,kFire,kReload,kLower };
	Phase phase=kLowered;
	uint motion=0,height=1,heightDelay=0,clock=0;
	float frame=0,cooldown=0;
	bool emptyLatch=false,reloadSoundPlayed=false;
	uint reloadCueMask=0;
	int aimTarget=-1;
	bool manualAim=false;
};
struct HandgunStep {
	Math::Vector3d translation,shotTranslation;
	float yaw=0,shotYaw=0;
	bool shot=false,reload=false,empty=false,reloadSound=false;
	uint shotMotion=0,shellSounds=0;
};
// uPlBase weapon classes 2 and 4 use the current 0x200 bank: draw 0x220,
// high/middle/low aim 0x221..223, fire 0x230..232, reload 0x234.
// Hit/ammunition publication belongs to the scene, after successful posing.
bool advanceHandgun(HandgunState &state,const Common::Array<MotionClip> &motions,uint32 elapsed,
	const HandgunInput &input,uint loaded,uint reserve,HandgunStep &step,uint capacity=15,bool magnum=false);
} // namespace HD
} // namespace Reevengi
#endif
