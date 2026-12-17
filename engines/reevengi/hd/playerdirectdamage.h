/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_PLAYERDIRECTDAMAGE_H
#define REEVENGI_HD_PLAYERDIRECTDAMAGE_H
#include "engines/reevengi/hd/enemy.h"
namespace Reevengi { namespace HD {
// Actual FC0/FC4 identity and signed13bc health from a resolved source owner.
// bound=false is unavailable; present=false is confirmed absence. A route or
// render actor ID alone does not prove the source4ec610 lifetime lookup.
struct PlayerDirectDamageState {
 bool bound=false,present=false;
 uint32 identityLow=0,identityHigh=0;
 int32 health=0;
};
struct PlayerDirectDamageOwner {
 bool bound=false;
 uint32 attackerLow=0,attackerHigh=0; // Actual queue component+18/+1c.
};
// Separate FAMILY3 packet: amount is source descriptor+50, flags+8.
// Bit2 forces health0; bit1 clamps nonpositive health1. These are NOT the
// FAMILY4 PlayerContactReaction flags, where bit2 clears a reaction latch.
struct PlayerDirectDamagePacket {
 int32 amount=0;
 uint32 flags=0,targetLow=0,targetHigh=0,attackerLow=0,attackerHigh=0;
};
class PlayerDirectDamageEvents {
public:
 virtual ~PlayerDirectDamageEvents() {}
 // Mandatory actual475900 immediate0 publication owner. Does not apply HP
 // synchronously. False means unavailable/refused, not successful recording.
 virtual bool queueDirectDamage(const PlayerDirectDamagePacket &packet,CampaignRandom &random)=0;
};
// Original474aa0 request. Present target always consumes a shared RNG word,
// including variance0 and amount0. Variance must fit positive signed2*value.
// HP remains unchanged. Lethal prediction is computed before publication and
// published afterward. Callback refusal retains the consumed draw/external
// effects but preserves lethal. Invalid input preserves RNG and output.
bool requestPlayerDirectDamage(const PlayerDirectDamageState &target,int32 amount,uint32 variance,
 uint32 flags,const PlayerDirectDamageOwner &owner,CampaignRandom &random,
 PlayerDirectDamageEvents &events,bool &lethal);
// Actual475c00 FAMILY3 ->5721f0 receiver AFTER target lifetime resolution.
// No latch, invulnerability, alive, or positive-damage gate. Present target
// always draws RNG, even amount0. Wrong resolved identity is refusal. Valid
// absence is ignored without RNG. Signed source HP is retained, not clamped.
bool receivePlayerDirectDamage(PlayerDirectDamageState &target,const PlayerDirectDamagePacket &packet,
 CampaignRandom &random,bool &accepted);
// Optional canonical native player bridge. Source signed HP stays in target;
// ProgressState receives max(0,HP). Refuses atomically if the source result
// cannot fit the native player's current maximum, e.g. out-of-range healing.
bool receivePlayerDirectDamage(ProgressState &progress,PlayerDirectDamageState &target,
 const PlayerDirectDamagePacket &packet,CampaignRandom &random,bool &accepted);
} }
#endif
