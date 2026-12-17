/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_YAWN_H
#define REEVENGI_HD_YAWN_H
#include "engines/reevengi/hd/enemy.h"
namespace Reevengi { namespace HD {
// Source uEm30 fields used by 5d7a90. The segmented-body solver and action
// dispatcher own the pose and these state requests; this is not zombie AI.
struct YawnDamageState {
	int32 health=3000;
	uint setting=0,headBone=18;
	uint primary=1,substate=0,phase=0,parameter=0;
	uint32 flags=0x20;
	float damageScale=1,damageTotal=0,stamina=90,retreatClock=0;
	float voiceClock=0,shake=0,recoil=0,recoilSpeed=0;
	byte hitBone=0,attackCount=2;
	bool bodyPulse[33]={};
};
struct YawnHit {
	uint32 flags=0;
	uint weapon=2,bone=0;
	bool attackerAlive=true,attackerFemale=false,superDamage=false;
	float actorY=0,attackerY=0;
};
struct YawnSoundRequest { uint cue=0; int bone=-1; };
struct YawnDamageResult {
	bool consumed=false;
	int32 damage=0;
	uint defeats=0;
	Common::Array<YawnSoundRequest> sounds;
	bool blood=false;
};
// Synchronous owners inside source5d7a90/5d7050. They see the live damage
// state and RNG at the original call site. Blood owns5d3e80 and its random
// draw; defeat/counter own5e1880(0)/4919a0(2,actor156c), respectively.
class YawnDamageEvents {
public:
	virtual ~YawnDamageEvents() {}
	virtual bool blood(YawnDamageState &state,const YawnHit &hit,CampaignRandom &random)=0;
	virtual bool defeated(YawnDamageState &state,CampaignRandom &random)=0;
	virtual bool counter(YawnDamageState &state,CampaignRandom &random)=0;
	virtual bool voice(YawnDamageState &state,const YawnSoundRequest &request,CampaignRandom &random)=0;
};
// Exact damage-table selection, part/height reductions, scripted HP floors,
// reaction requests and voice RNG. Blood/particle execution is a separate
// boundary; its one direct random draw is retained, not its visual effects.
// Without events this is transactional and records requests, retaining the
// blood helper's direct draw. With events, state/RNG are live and callbacks
// execute in source order; refusal can leave already-issued work visible.
bool applyYawnHit(YawnDamageState &state,const YawnHit &hit,CampaignRandom &random,YawnDamageResult &result,YawnDamageEvents *events=nullptr);
// Source r210 pattern15, family26, local0 -> global30; type0/setting0.
// Prepares original assets without admitting an unfinished actor to zombie AI.
bool loadYawnModel(Common::SeekableReadStream &file,const ArcIndex &archive,
	const EnemySpawns &spawns,EnemyModel &model,Common::String &error);
// Exact supported room/pattern resource binding. The original r210 overload
// remains strict pattern15; r216 supports its actual0/1 setting1/0 pair.
bool loadYawnModel(Common::SeekableReadStream &file,const ArcIndex &archive,
 const EnemySpawns &spawns,uint packedRoom,uint pattern,EnemyModel &model,Common::String &error);
struct YawnSegmentState {
	Math::Vector3d position;
	bool pulse=false;
};
// Original5d4b60 segment propagation before wall-query correction. The
// snapshot is the prior frame's point; parent/grandparent are current points.
// A separate collision pass may correct the result before the next segment.
bool advanceYawnSegment(YawnSegmentState &segment,const Math::Vector3d &parent,
	const Math::Vector3d &grandparent,float length,float angle,float units,CampaignRandom &random);
struct YawnBodyState {
	bool initialized=false;
	Math::Vector3d previous[33];
};
struct YawnJointControl {
	bool enabled=false,positionOverride=false,yawEnabled=false,rotationOverride=false;
	Math::Vector3d position,rotation;
	float yaw=0;
};
// Source505850 applies position, then local yaw, then an optional complete
// Y-X-Z Euler replacement. Translation survives both rotation operations.
bool applyYawnJoint(Math::Matrix4 &local,const YawnJointControl &control);
struct YawnFrontState {
	float heading=0,turn=0,angles[49]={};
	Math::Vector3d velocity,previousPosition;
	uint32 motionFlags=0;
};
struct YawnFrontPlan {
	YawnJointControl controls[49];
	float actorYaw=0;
};
// Source5d56a0's per-update turn filter. This deliberately has no delta-time
// factor: source applies0.97/0.03 once per owning animation update.
bool prepareYawnFront(YawnFrontState &front,const YawnDamageState &damage,
	const Math::Vector3d &head,const Math::Vector3d &player,const Math::Vector3d &path,YawnFrontPlan &plan);
// Boundary to original4d4910 with source5d6370's scene-filter profile
// (mode10, mask0x6100). A successful calculation can still report no hit.
// Implementations must not publish world/actor mutations during the query.
// This interface does not supply the original scene-manager enumeration.
class YawnBodyCollision {
public:
	virtual ~YawnBodyCollision() {}
	virtual bool sweep(const Math::Vector3d &from,const Math::Vector3d &to,float radius,
		Math::Vector3d &resolved,bool &hit) const=0;
};
// The actor's source+11c0 query profile is separate from segment6100 queries.
// No room/backend defaults are inferred here.
class YawnMotionCollision {
public:
	virtual ~YawnMotionCollision() {}
	virtual bool sweep(const Math::Vector3d &from,const Math::Vector3d &to,float radius,
		Math::Vector3d &resolved,bool &hit) const=0;
};
struct YawnMovementInput {
	Math::Vector3d player,path,velocity;
	// Source global skeletal-only gate, not ordinary gameplay/focus pause.
	bool playerPresent=true,suspendMovement=false;
};
bool moveYawnFront(const Common::Array<PlayerBone> &bones,const Common::Array<Math::Matrix4> &sampled,
	EnemyActor &actor,const YawnDamageState &damage,YawnFrontState &front,const YawnMovementInput &input,
	float units,Common::Array<Math::Matrix4> &world,Common::String &error,const YawnMotionCollision *collision=nullptr);
// Numeric publication after original5d6370's scene query: preserve segment Y
// and apply its1.5-rest-length clamp to X/Z using the full3D parent distance.
bool resolveYawnWallPoint(Math::Vector3d &position,const Math::Vector3d &parent,
	float length,const Math::Vector3d &resolved);
// Original5d4830 changes the PARENT endpoint when a wall bends its direction
// more than15 degrees from current->grandparent. Source component existence
// (parent ID16..48), rather than its pulse flag, gates that correction.
bool correctYawnWallBend(const Math::Vector3d &current,Math::Vector3d &parent,
	const Math::Vector3d &grandparent,bool parentComponent,bool &changed);
// Original5d2200: segment propagation, optional wall contact/parent bend and
// repeat query, then height settling, parent orientation and tail-tip rebuild.
// Null collision explicitly selects no contacts. This is not the campaign AI.
bool solveYawnBody(YawnBodyState &state,const Common::Array<PlayerBone> &bones,
	Common::Array<Math::Matrix4> &world,YawnDamageState &damage,float actorY,
	uint32 &commonFlags,float units,CampaignRandom &random,const YawnBodyCollision *collision=nullptr);
bool poseYawnBody(const EnemyModel &model,EnemyActor &actor,YawnBodyState &body,
	YawnDamageState &damage,uint32 &commonFlags,float units,CampaignRandom &random,Common::String &error,
	const YawnBodyCollision *collision=nullptr);
// Sample original motion, steer/rebuild the front hierarchy, compensate head
// X/Z, apply source velocity/query response, then solve and skin the tail.
// Input targets/velocities must come from the separate original AI controller.
bool poseYawnMovement(const EnemyModel &model,EnemyActor &actor,YawnBodyState &body,
	YawnDamageState &damage,YawnFrontState &front,uint32 &commonFlags,float units,
	const YawnMovementInput &input,CampaignRandom &random,Common::String &error,
	const YawnBodyCollision *bodyCollision=nullptr,const YawnMotionCollision *motionCollision=nullptr);
} }
#endif
