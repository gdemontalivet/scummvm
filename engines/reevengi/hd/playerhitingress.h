/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_PLAYERHITINGRESS_H
#define REEVENGI_HD_PLAYERHITINGRESS_H
#include "engines/reevengi/hd/playercontact.h"
namespace Reevengi { namespace HD {
// Actor fields touched by475c00's kind4 player branch and505080. No actor
// flag or motion default is inferred; the runtime owner supplies them.
struct PlayerHitIngressState {
 int32 health=0; // Source signed health can be temporarily negative.
 uint32 latch=0,attackerLow=0,attackerHigh=0;
 float invulnerability=0,heading=0;
 Math::Vector3d hitPosition;
 uint32 statusFlags=0,modelFlags=0;
 uint primary=0,action=0,phase=0,parameter=0;
};
//475380's represented packet plus475900's source owner identity. The source
// queues this packet; owners call this receiver when that queue is dispatched.
struct PlayerHitIngressPacket {
 PlayerContactReaction hit;
 uint32 attackerLow=0,attackerHigh=0;
};
// Complete475c00 kind4 player handling +505080's represented health/status/
// controller fields. Flags1 clear the existing latch/timer before entry and
// are stripped, flags2 clear the newly written latch. One damage RNG word is
// consumed only for positive damage; ordinary poison owns its separate draw.
// No pain/motion/capture scene is fabricated here: the selected primary/action
// is published for its real controller owner. Rejected packets are valid and
// set accepted=false. Invalid input is atomic and conserves accepted/state/RNG.
bool receivePlayerHit(ProgressState &progress,PlayerHitIngressState &state,
 const PlayerHitIngressPacket &packet,CampaignRandom &random,bool &accepted);
} }
#endif
