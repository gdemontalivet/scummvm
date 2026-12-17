/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_PLAYERCONTACT_H
#define REEVENGI_HD_PLAYERCONTACT_H
#include "engines/reevengi/hd/enemy.h"
#include "math/vector4d.h"
namespace Reevengi { namespace HD {
// Only source attack-profile fields+4,+c,+e are read by474b40/4751d0.
// Their values belong to the attacking enemy's authored profile.
struct PlayerContactProfile {
	float radius=0;
	uint16 damage=0,flags=0;
};
struct PlayerContactState {
	bool present=false;
	int32 health=0;
	uint32 latch=0,primary=0; // Source player controller+1460, not enemy/model family.
	float invulnerability=0,radius=0,height=0;
	Math::Vector3d feet,root;
	// Source actor+50 quaternion, in X,Y,Z,W order. No normalization occurs.
	Math::Vector4d rotation=Math::Vector4d(0,0,0,1);
};
// The owner executes4d4e60 with the source791a10 filter:
// masks7fffffff/3fffffff, mode10, options(0,0,1,1,0,1), then
//791df0(1,100,1,1). False is an unavailable query, not a clear ray.
class PlayerContactCollision {
public:
	virtual ~PlayerContactCollision() {}
	virtual bool obstructed(const Math::Vector3d &from,const Math::Vector3d &to,bool &blocked) const=0;
};
// Source46dab0, including strict tangency and its equality-at-bottom branch.
bool playerContactEndpoint(const Math::Vector3d &feet,float radius,float height,
	const Math::Vector3d &endpoint,float attackRadius);
// Source474b40: eligibility, root obstruction, first endpoint then second
// endpoint on a miss, then six reaction classes. A valid absence yields0.
// False conserves classification. No scene or actor defaults are inferred.
bool queryPlayerContact(const PlayerContactState &player,const PlayerContactProfile &profile,
	const Math::Vector3d &first,const Math::Vector3d &second,uint32 flags,
	const PlayerContactCollision &collision,uint &classification);
struct PlayerContactReaction {
	uint reaction=0;
	uint32 flags=0,damage=0;
	float parameter=0,secondary=0;
	Math::Vector3d vector;
};
// Mandatory475380->475900 packet owner. Source475380 queues kind4 with
// immediate=0. Success means publication to that queue, not that health,
// status or motion has already changed. Its later receiver is505080.
class PlayerContactEvents {
public:
	virtual ~PlayerContactEvents() {}
	virtual bool reaction(const PlayerContactReaction &request,CampaignRandom &random)=0;
};
struct PlayerContactResult {
	uint status=0,classification=0;
	PlayerContactReaction request;
};
// Source4751d0. veryEasy is original game selector3, not an HP setting.
// Consumes the source's one RNG word before the mandatory reaction owner.
// Callback refusal leaves that draw and prior external work visible, while
// result is conserved. No player mutations are invented at this boundary.
bool applyPlayerContact(const PlayerContactState &player,const PlayerContactProfile &profile,
	const Math::Vector3d &first,const Math::Vector3d &second,uint32 parameter,uint32 flags,
	bool veryEasy,CampaignRandom &random,const PlayerContactCollision &collision,
	PlayerContactEvents &events,PlayerContactResult &result);
} }
#endif
