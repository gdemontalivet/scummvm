/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_OPENING_H
#define REEVENGI_HD_OPENING_H
#include "engines/reevengi/hd/enemy.h"
namespace Reevengi {
namespace HD {
// Intact, level-floor ordinary pursuit arithmetic. Input visibility is the
// previous source ray result; the scene publishes its next ray after steering.
bool advanceOrdinarySteering(EnemyActor &actor, float difference, float distanceSquared,
	float units, CampaignRandom &random);
bool advanceOrdinaryGait(EnemyActor &actor, float units);
bool requestOrdinaryAttack(EnemyActor &actor, const Math::Vector3d &target, CampaignRandom &random);
// Playable ordinary-zombie subset: original eating/rise/walk/grab/fall
// assets and contact markers. Full retail grapple and corpse timers
// remain outside this profile; no Crimson movement or death substitution.
bool advanceOpeningZombie(EnemyActor &actor, const EnemyModel &model,
	const Math::Vector3d &target, const Math::Vector3d &steering, bool visible, bool playerAlive,
	uint32 elapsed, CampaignRandom &random, Math::Vector3d &displacement);
// Native condition display thresholds; poison overrides living HP bands.
enum HealthCondition { kHealthDead, kHealthDanger, kHealthCaution, kHealthFine, kHealthPoison };
HealthCondition healthCondition(uint health, uint maximum,uint poisonFlags=0);
const char *healthConditionName(HealthCondition condition);
// Original inventory labels: Fine / yellow Caution / orange Caution / Poison / Danger.
uint inventoryHealthRow(uint health,uint maximum,uint poisonFlags=0);
} // namespace HD
} // namespace Reevengi
#endif
