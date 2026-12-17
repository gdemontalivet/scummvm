/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_ENEMY_H
#define REEVENGI_HD_ENEMY_H
#include "engines/reevengi/hd/animation.h"
#include "engines/reevengi/hd/chain.h"
#include "engines/reevengi/hd/dog.h"
#include "engines/reevengi/hd/material.h"
#include "engines/reevengi/hd/arc.h"
#include "math/vector2d.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/motionresources.h"
#include "engines/reevengi/hd/ordinarybody.h"
#include "engines/reevengi/hd/cabinnativelife.h"
namespace Reevengi {
namespace HD {
// Authored EMS records. Resource-list IDs, actor types and persistent numbers
// are distinct namespaces; selecting a campaign pattern is a separate step.
struct EnemyPattern {
	uint first=0, count=0, resourceCount=0;
	byte resources[4]={};
};
struct EnemySpawn {
	Math::Vector3d position, angles;
	uint index=0, type=0, setting=0, hpSetting=0, firstArea=0, areaCount=0;
	int number=0;
	uint32 flags=0;
};
struct EnemyArea {
	bool enabled=false;
	uint type=0, height=0;
	int floor=0;
	uint32 flags=0;
	Common::Array<Math::Vector2d> points;
};
struct EnemySpawns {
	Common::Array<EnemyPattern> patterns;
	Common::Array<EnemySpawn> spawns;
	Common::Array<EnemyArea> areas;
};
bool decodeEnemySpawns(const Common::Array<byte> &data, EnemySpawns &spawns, Common::String &error);
struct ZombiePresentation {
	Common::String archive, model;
	Common::Array<uint> groups;
	uint idle=0, walk=0, initialMotion=0, initialController=0;
	float scale=1.05f;
	bool frozen=false;
};
// Recovered uEm10/type-0/type-2 presentation and authored Crimson Head states.
bool zombiePresentation(uint family, const EnemySpawn &spawn, ZombiePresentation &out);
bool ordinaryZombieModel(const Common::String &name);
bool crimsonZombieModel(const Common::String &name);
// Restrict live ordinary AI, captures and weapon contact to connected rooms.
bool ordinaryZombieProfile(uint stage, uint room, uint persistentId, const Common::String &name);
void stairwellEnemyPatterns(const CampaignFlags &flags,uint configuration,Common::Array<uint> &patterns);
int enemyPattern(uint stage, uint room, const CampaignFlags &flags, uint configuration);
bool mirrorWakeEligible(uint stage, uint room, const CampaignFlags &flags);
// The original shared four-word generator. Native startup uses the source's
// constructor seed; complete campaign call ordering/save behavior is pending.
struct CampaignRandom {
	uint32 words[4]={};
	CampaignRandom() { seed(0x1105); }
	void seed(uint32 value);
	uint32 next();
	byte nextByte() { return byte(next()); }
};
struct EnemyModel {
	Common::String name;
	SceneMesh mesh;
	Common::Array<PlayerBone> bones;
	Common::Array<MotionClip> motions;
	// Em03/Em30 model-clock descriptors are loaded with their motion bank,
	// rather than re-reading the ARC for every binding or diagnostic update.
	Common::Array<MotionChannelResource> motionChannels;
	ChainDefinition chain;
	ChainBinding chainBinding;
	Common::Array<SceneMaterial> materials;
	Common::Array<SceneTexture> textures;
	struct Signal { uint frame=0; byte flags=0, sound=0; };
	Common::Array<Common::Array<Signal> > signals;
};
// uEm10's external MSL commands, including authored contact/turn windows.
bool decodeEnemySignals(const Common::Array<byte> &data, Common::Array<Common::Array<EnemyModel::Signal> > &signals, Common::String &error);
bool loadEnemyModel(Common::SeekableReadStream &file, const ArcIndex &archive, const Common::String &name, EnemyModel &model, Common::String &error, const Common::Array<uint> *groups = nullptr);
struct EnemyActor {
	OrdinaryZombieBody physicalBody;
	// Transient source identity; a copied AI candidate retains the same actor.
	// The Engine owns the stable registration and retires it on room teardown.
	CabinNativeHandle nativeBodyIdentity;
	DogState dog;
	Common::Array<ChainPoint> chainPoints;
	Common::Array<ChainFrame> chainFrames;
	float chainClock=0;
	uint source=0, model=0, motion=0;
	// Source actor +0x156c, resolved from the room's local EMS mNumber.
	// 1024 is an invalid/unbound sentinel, including custom encounters.
	uint persistentId=1024;
	uint32 activationFlags=0;
	uint health=0, maxHealth=0;
	bool headDestroyed=false;
	bool headFallPending=false;
	bool recoiling=false;
	float hitInvulnerability=0, downTimer=0;
	byte combatPhase=0, downOrientation=0;
	uint controller=0, walkMotion=112, requestedParameter=0;
	Math::Vector3d position;
	RouteState route;
	float yaw=0, frame=0, scale=1;
	uint secondaryMotion=0xffff, secondaryWeight=0;
	float secondaryFrame=0;
	uint tertiaryMotion=0xffff,tertiaryWeight=0;
	float tertiaryFrame=0;
	float pursuitClock=0, turnRate=0, noticeDistanceSquared=0, swayClock=0, swayPeriod=0, attackCooldown=0;
	byte behavior=0;
	bool pursuitInitialized=false, seesTarget=false;
	// Ordinary 0x5f5170 / 0x5f4bd0 fields; separate from Crimson clocks.
	float ordinaryRestrictionClock=0, ordinaryBlend=0;
	bool ordinaryLoopInitialized=false, ordinaryFast=false;
	bool idleInitialized=false;
	float visibilityGrace=0;
	bool actionInitialized=false, mirrored=false;
	bool actionCanRecover=false;
	Math::Vector3d actionRoot;
	byte actionSignals=0;
	Math::Vector3d hands[2];
	bool handsValid=false;
	bool frozen=false;
	bool waking=false;
 bool revivedProne=false,corpseWakeInitialized=false,corpseWakeLatched=false;
	Common::Array<Math::Vector3d> pose,normalPose;
	Common::Array<Math::Matrix4> bonePose;
};
// Source noticed bit survives room destruction; dormant/dead states keep ownership.
void rememberZombieAwareness(const EnemyActor &actor, ProgressState &progress);
void restoreZombieAwareness(EnemyActor &actor, const ProgressState &progress);
bool startZombieWake(EnemyActor &actor, const Common::Array<MotionClip> &motions);
// Original seq_se1/2 requests cue0/1; Crimson uses the source +0x80 bank.
// Cross real animation intervals, retaining silence for paused/frozen/dead actors.
bool zombieFootstepCues(const EnemyModel &model,const EnemyActor &before,const EnemyActor &after,uint32 elapsed,Common::Array<uint> &cues);
bool advanceEnemyPresentation(EnemyActor &actor, const Common::Array<MotionClip> &motions, uint32 elapsed);
bool zombieGetUpMovement(const EnemyActor &actor, const MotionClip &clip, const Math::Vector3d &target,
	uint32 elapsed, float &yaw, Math::Vector3d &displacement);
bool poseEnemy(const EnemyModel &model, EnemyActor &actor, Common::String &error, uint32 elapsed=0);
bool poseEnemyChain(const EnemyModel &model,EnemyActor &actor,Common::Array<Math::Matrix4> &bones,
	Common::Array<Math::Vector3d> &pose,uint32 elapsed,Common::String &error);
float crimsonTurnMultiplier(float clock);
// Source substate 0 for an intact standing Crimson Head. Visibility is
// used by the distant weapon-action notice branch, not the detection box.
bool crimsonIdleDetects(const Math::Vector3d &feet, float yaw, const Math::Vector3d &target, uint32 flags);
bool advanceCrimsonIdle(EnemyActor &actor, const Common::Array<MotionClip> &motions,
	const Math::Vector3d &target, bool weaponActionEntry, bool visible, uint32 elapsed, CampaignRandom &random);
// Advances the recovered flat-floor, intact Crimson pursuit branch. Source
// state requests hand off to separate handlers; damage remains unfinished.
bool advanceCrimsonPursuit(EnemyActor &actor, const Common::Array<MotionClip> &motions,
	const Math::Vector3d &target, bool visible, uint32 elapsed, CampaignRandom &random, Math::Vector3d &displacement,
	const Math::Vector3d *steeringTarget = nullptr);
// Source state 15's attempted grabs and miss/recovery path. Contact flags are
// retained for the separate, still unfinished hit/player-reaction controller.
bool advanceCrimsonGrab(EnemyActor &actor, const EnemyModel &model, uint32 elapsed,
	CampaignRandom &random, Math::Vector3d &displacement);
bool advanceCrimsonAttack(EnemyActor &actor, const EnemyModel &model, const Math::Vector3d &target,
	uint32 elapsed, CampaignRandom &random, Math::Vector3d &displacement);
// Source turn state 13 and state 14/parameter 0 with an uncaptured player.
// Reactions to another enemy holding the player remain separate.
bool advanceCrimsonTurn(EnemyActor &actor, const EnemyModel &model, const Math::Vector3d &target,
	uint32 elapsed, CampaignRandom &random, Math::Vector3d &displacement);
struct EnemyScene {
	Common::Array<EnemyModel> models;
	Common::Array<EnemyActor> actors;
};
} // namespace HD
} // namespace Reevengi
#endif
