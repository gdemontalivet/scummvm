/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ENEMYCOOLDOWNS_H
#define REEVENGI_HD_ENEMYCOOLDOWNS_H
#include "common/scummsys.h"
namespace Reevengi { namespace HD {
// Actual47A280 three-bank manager. Shared by ALL enemies; not per actor.
// Bank1(second) is5E0DC0/4E98D0/47A4C0;bank2(third) is5E0DF0/4E9930/
//47A500. Source bank0 insertion is47A480. All have8 slots, no RNG.
struct EnemyCooldowns {
 uint32 ids[3][8];float timers[3][8];
 EnemyCooldowns();
};
// Original insertion: duplicate ID (includingFF) or full bank gives allowed
// false and leaves state. FirstFF slot receives ID and duration. An unknown
// bank/nonfinite reached new duration refuses without changing either out.
bool insertEnemyCooldown(EnemyCooldowns &state,uint bank,uint32 id,float duration,bool &allowed);
// Original47A830 once per actual global frame, in30Hz source units. Positive
// OLD timer subtracts step and keeps ID, even if result<=0. Only the next call
// clears an old nonpositive timer to0/FF. Caller owns world-pause scheduling;
// step0 is still an actual tick, not an implied pause. Invalid native input
// refuses atomically; there is no RNG draw or sound playback here.
bool advanceEnemyCooldowns(EnemyCooldowns &state,float step);
} }
#endif
