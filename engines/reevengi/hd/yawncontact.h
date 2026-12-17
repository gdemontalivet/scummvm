/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_YAWNCONTACT_H
#define REEVENGI_HD_YAWNCONTACT_H
#include "engines/reevengi/hd/yawncontrol.h"
#include "engines/reevengi/hd/playercontact.h"
namespace Reevengi { namespace HD {
struct YawnContactPlayer {
 bool present=false;
 Math::Vector3d position;
 float heading=0,actionFrame=0;
 int32 health=0;
 uint action=0;
};
struct YawnContactEffect {
 uint kind=0;
 Math::Vector3d angles,position;
 uint parameter=0,flags=0,owned=1;
};
class YawnContactHost {
public:
 virtual ~YawnContactHost() {}
 // CURRENT player at each original5e2590 call; absence is distinct from an
 // unavailable owner. heading is physical78d2b0 yaw, not a filtered target.
 virtual bool contactPlayer(YawnContactPlayer &player)=0;
 // Source488 animation-ID map ->484 bone+40 world translation. Missing map
 // entries (ff) are successful absence and do not query the player.
 virtual bool contactBone(byte id,Math::Vector3d &point,bool &present)=0;
 // Source5e2550's cached component15c4 point+10 for this ID. Its source
 // fallback is the zero vector. This is not the current bone translation.
 virtual bool previousContactPoint(byte id,Math::Vector3d &point)=0;
 // Actor virtual50(id), translation+30. This is a different source accessor
 // from contactBone, including the source's synchronous repeated reads.
 virtual bool contactActorPoint(uint id,Math::Vector3d &point)=0;
 // Actual4751d0 owner, including475380 queued reaction packet and RNG. status
 // is0/1/2 (miss/accepted/lethal), never a fabricated successful hand hit.
 virtual bool queryPlayer(const PlayerContactProfile &profile,const Math::Vector3d &first,
  const Math::Vector3d &second,uint parameter,uint32 flags,CampaignRandom &random,uint &status)=0;
 // Actual475380 queue owner. Success means publication; dispatch to505080
 // and special player scene/capture ownership follow in their source order.
 // Recording alone does not prove the later scene runs. All outer reactions use flags1,
 // duration10, secondary0, zero offset and damage0.
 virtual bool contactPlayerReaction(uint reaction,uint32 flags,float duration,float secondary,
  const Math::Vector3d &offset,uint damage)=0;
 // Actual5e0ec0 visual request, with explicit source trailing0/0/1. The
 // shared RNG draws which place these effects are consumed by this layer.
 virtual bool contactEffect(const YawnContactEffect &effect)=0;
 virtual bool contactCombatVoice(uint cue)=0; //5723c0, cue18
 virtual bool contactHeadSound(uint cue,int bone)=0; //5e1530, cue24, bone-1
};
// Source436620 ->474680 profiles at cf6f80: radii75/75/150, damage200/300/150,
// flags8/8/12. Source field8/other bytes/tail are zero and parameter is10.
// Out-of-range modes select profile0, but retain their ordinary follow-up.
PlayerContactProfile yawnAttackContactProfile(uint mode);
// Complete5d2be0: current bones{2,headBone,18}, cached endpoints, first hit,
// follow-up reaction/special transition, four blood effects, voices in order.
// Return is execution success; accepted is the source0/1 result, published
// only after all required owners execute. Earlier callbacks cannot be undone.
bool attackYawnContact(YawnControlState &state,uint mode,CampaignRandom &random,
 YawnContactHost &host,bool &accepted);
// Complete5d2df0 visual helper. Absence emits nothing. Four effects consume
// nine shared RNG words, with current virtual50(bone) read before each group.
bool emitYawnContactEffects(YawnControlState &state,uint bone,CampaignRandom &random,YawnContactHost &host);
// Complete5d6640/5d65a0: special player reactions set flag100 and captureClock45.
// The gate uses the current player's action13d8 and truncated13e0, route>=4,
// and the original authored X/Z plane. triggered is separate from failure.
bool enterYawnContactSpecial(YawnControlState &state,YawnContactHost &host);
bool checkYawnContactSpecial(YawnControlState &state,YawnContactHost &host,bool &triggered);
} }
#endif
