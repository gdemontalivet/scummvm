/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_COMBAT_H
#define REEVENGI_HD_COMBAT_H
#include "engines/reevengi/hd/enemy.h"
namespace Reevengi {
namespace HD {
struct PlayerDamageState {
	int reaction=-1;
	float frame=0, invulnerability=0;
};
// Original hand endpoint/capsule test and height/direction reaction selection.
// Wall, status and invulnerability gates belong to the scene caller.
int zombieHandContact(const Math::Vector3d &current, const Math::Vector3d &previous,
	const Math::Vector3d &feet, float yaw);
bool applyZombieHandHit(ProgressState &progress, PlayerDamageState &state, uint direction, CampaignRandom &random);
// Source 0x5e6170's intact, level-floor capture query. Dynamic actor
// blockers and authored scene masks are additional scene-level inputs.
struct ZombieCaptureShape {
	Math::Vector3d start[2], end[2], center;
};
bool zombieCaptureShape(const Math::Vector3d &feet,float yaw,ZombieCaptureShape &out);
bool zombieCaptureEligible(uint playerStatus,float invulnerability,uint enemyFlags,
	float enemySlope,bool enemyOnSlope,float playerSlope,bool playerOnSlope);
bool zombieCaptureContact(const ZombieCaptureShape &shape,const Math::Vector3d &playerFeet,float radius,float height);
bool zombieCaptureClear(const ZombieCaptureShape &shape,const SceneMesh &walls);
// Original Chris capture-link offsets and actor-angle convention. Front
// animation faces the capturer through its authored pose, not an added pi.
bool zombieCaptureAnchor(const Math::Vector3d &origin,float yaw,bool front,
	Math::Vector3d &playerPosition,float &playerYaw);
bool validDamageReaction(uint reaction);
bool sideDamageReaction(uint reaction);
uint damageMotion(uint reaction);
// Original uPlayer virtual+b4 (5051e0), random request0: one full word.
uint playerPainCue(CampaignRandom &random);
// Original 0x54e170 recovery profile. Blue cures ordinary poison;
// Serum cures special poison. Other healing preserves poison flags.
// Red/serum refusal still consumes the source routine's one random word.
// Accepted-hit callers choose these source application paths. Ordinary
// exposure samples only while bit1 is absent; special poison is one-shot
// behind original campaign bank1 bit48. Neither resets the drain clock.
bool tryOrdinaryPoison(ProgressState &progress,CampaignRandom &random);
bool applySpecialPoison(ProgressState &progress);
// Source 0x69e112: at most one HP loss per update after19 units,
// never below1. A damage-block flag suppresses loss, not accumulation.
bool advancePoison(ProgressState &progress,float units,bool damageBlocked,CampaignRandom &random,bool &damaged);
bool useRecoveryItem(ProgressState &progress,uint slot,CampaignRandom &random);
bool advanceDamageReaction(PlayerDamageState &state, const Common::Array<MotionClip> &motions,
	uint32 elapsed, bool input, Math::Vector3d &displacement);
} // namespace HD
} // namespace Reevengi
#endif
