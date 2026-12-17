/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_ENEMYCOMBAT_H
#define REEVENGI_HD_ENEMYCOMBAT_H
#include "engines/reevengi/hd/enemy.h"
namespace Reevengi {
namespace HD {
struct KnifeCapsule {
	Math::Vector3d bottom;
	float radius=0, height=0;
};
struct KnifeTarget {
	uint actor=0;
	Math::Vector3d position;
	Common::Array<KnifeCapsule> capsules;
};
// Scene-owned obstruction query after the original candidate volume accepts a
// capsule. The caller supplies the actual visibility origin (player X/Z with
// the selected mapped bone's world Y), not a full root-bone translation.
// The line ends at the capsule midpoint. A refusal differs from blocked/clear. Actor is
// the caller's target identity, never inferred from a shape-array position.
class WeaponTargetVisibility {
public:
	virtual ~WeaponTargetVisibility() {}
	virtual bool targetClear(uint actor,const Math::Vector3d &root,
		const Math::Vector3d &midpoint,bool &clear) const=0;
};
// cRoom214's initializer supplies {136,137,175} to 0x4ea330;
// local EMS numbers and raw array indices are separate namespaces.
bool enemyPersistentId(uint stage, uint room, int number, uint &id);
bool markCrimsonDeath(const EnemyActor &actor, CampaignFlags &flags);
// Six authored planes, tested at the bottom, middle and top of each
// source collision shape. These are candidate volumes, not blade triangles.
bool knifeVolumeContact(uint height, const Math::Vector3d &feet, float yaw, const KnifeCapsule &capsule);
bool selectKnifeTargets(uint height, const Math::Vector3d &feet, float yaw, const Math::Vector3d &root,
	const SceneMesh &walls, const Common::Array<KnifeTarget> &targets, Common::Array<uint> &selected);
bool selectKnifeTargets(uint height,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
	const WeaponTargetVisibility &visibility,const Common::Array<KnifeTarget> &targets,Common::Array<uint> &selected);
bool handgunVolumeContact(uint height,const Math::Vector3d &feet,float yaw,const KnifeCapsule &capsule);
// 6aa330 ->46da40: next target's segment to the player must cross the previous body.
bool magnumPenetrates(const KnifeTarget &previous,const KnifeTarget &next,const Math::Vector3d &root);
bool selectHandgunTargets(uint height,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
	const SceneMesh &walls,const Common::Array<KnifeTarget> &targets,Common::Array<uint> &selected);
bool selectHandgunTargets(uint height,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
	const WeaponTargetVisibility &visibility,const Common::Array<KnifeTarget> &targets,Common::Array<uint> &selected);
// Native aim assistance: keep a live target in the forward hemisphere, using
// the original weapon volume, range, aim height and wall test for eligibility.
// The retail target manager's full ranking/turn controller is not yet ported.
bool selectFirearmAim(uint height,bool shotgun,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
	const SceneMesh &walls,const Common::Array<KnifeTarget> &targets,int previous,int &target,float &heading);
bool selectFirearmAim(uint height,bool shotgun,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
	const WeaponTargetVisibility &visibility,const Common::Array<KnifeTarget> &targets,int previous,int &target,float &heading);
// Original player +0x1604: decremented only for an accepted target packet.
// A zero result emits weapon class16 and immediately samples the next interval.
bool advanceHandgunCritical(uint &counter,uint difficulty,CampaignRandom &random,bool &critical,uint32 player1580=0);
bool applyOpeningZombieHandgun(EnemyActor &actor,const EnemyModel &model,float height,CampaignRandom &random,
	bool critical=false,float distanceSquared=0,bool headContact=true,bool front=true);
// Original class3:2500 damage, primary-only70% head test; down/recovery retain their source guards.
bool applyZombieMagnum(EnemyActor &actor,const EnemyModel &model,float height,CampaignRandom &random,
 float distanceSquared,bool headContact,bool front,bool primary=true);
bool applyOpeningZombieShotgun(EnemyActor &actor,const EnemyModel &model,float height,CampaignRandom &random,
	float distanceSquared,bool headContact,bool front,uint &headCounter,uint difficulty);
bool shotgunVolumeContact(uint height,const Math::Vector3d &feet,float yaw,const KnifeCapsule &capsule);
bool selectShotgunTargets(uint height,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
 const SceneMesh &walls,const Common::Array<KnifeTarget> &targets,Common::Array<uint> &selected);
bool selectShotgunTargets(uint height,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
 const WeaponTargetVisibility &visibility,const Common::Array<KnifeTarget> &targets,Common::Array<uint> &selected);
bool initializeCryptBossHealth(uint hpSetting,CampaignRandom &random,EnemyActor &actor,uint difficulty);
bool applyCrimsonFirearm(EnemyActor &actor,const EnemyModel &model,float height,CampaignRandom &random,
 bool shotgun,bool critical,float distanceSquared,bool front);
bool initializeCrimsonHealth(uint hpSetting, CampaignRandom &random, EnemyActor &actor, uint difficulty=0);
bool crimsonKnifeTarget(const EnemyModel &model, const EnemyActor &actor, KnifeTarget &target);
bool applyCrimsonKnife(EnemyActor &actor, const EnemyModel &model, float height, CampaignRandom &random);
bool applyOpeningZombieKnife(EnemyActor &actor, const EnemyModel &model, float height, CampaignRandom &random);
bool advanceCrimsonRecoil(EnemyActor &actor,const EnemyModel &model,uint32 elapsed,Math::Vector3d &displacement);
bool advanceCrimsonFall(EnemyActor &actor, const EnemyModel &model, uint32 elapsed,
	CampaignRandom &random, Math::Vector3d &displacement);
} // namespace HD
} // namespace Reevengi
#endif
