/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_CAPTURE_H
#define REEVENGI_HD_CAPTURE_H
#include "engines/reevengi/hd/combat.h"
namespace Reevengi {
namespace HD {
struct FrontCaptureState {
	int actor=-1;
	uint phase=0, enemyMotion=56, playerMotion=330, mash=0, pendingDamage=0;
	float enemyFrame=0, playerFrame=0;
	bool entered=false, linked=true, playerHeld=true, enemyActive=true, input=false;
	Math::Vector3d origin;
	float yaw=0;
	bool active() const { return actor>=0 && (playerHeld || enemyActive || pendingDamage); }
};
struct FrontCaptureStep {
	bool enemyEnded=false, enemyFell=false, playerReleased=false;
	float downTime=0;
	Common::Array<uint> playerSounds,zombieSounds;
};
// Chris/configuration0, ordinary intact front capture. Requests are queued;
// applying a class3 packet is separate and consumes its own RNG word.
bool requestCaptureDamage(FrontCaptureState &state,const ProgressState &progress,bool percentage,CampaignRandom &random);
bool applyCaptureDamage(FrontCaptureState &state,ProgressState &progress,CampaignRandom &random);
bool advanceFrontCapture(FrontCaptureState &state,const Common::Array<MotionClip> &player,
	const Common::Array<MotionClip> &enemy,const ProgressState &progress,uint32 elapsed,CampaignRandom &random,FrontCaptureStep &step);
} // namespace HD
} // namespace Reevengi
#endif
