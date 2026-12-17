/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_DOG_H
#define REEVENGI_HD_DOG_H
#include "common/scummsys.h"
#include "common/array.h"
#include "common/str.h"
#include "math/vector3d.h"
namespace Reevengi {
namespace HD {
struct EnemySpawn;
struct EnemyActor;
struct EnemyModel;
struct CampaignRandom;
struct KnifeTarget;
struct PlayerDamageState;
struct ProgressState;
struct DogGraze {
 bool pending=false;uint reaction=0;
 // Native non-latching bites must leave a response window AFTER the hurt
 // animation. Shared across dogs so a pack cannot alternate hurt-locks.
 bool recovering=false;uint32 responseMs=0;
};
bool dogAttackAllowed(const DogGraze &,const PlayerDamageState &);
void advanceDogResponse(DogGraze &,const PlayerDamageState &,uint32 elapsed);
// Original state7 non-latching branch: queued80 HP then class4 reaction1/4.
bool queueDogGraze(DogGraze &queue,const ProgressState &progress,const PlayerDamageState &damage,uint reaction,CampaignRandom &random);
bool applyDogGraze(DogGraze &queue,ProgressState &progress,PlayerDamageState &damage,CampaignRandom &random);
bool dogGrazeContact(const EnemyModel &model,const EnemyActor &actor,const Math::Vector3d &player,float playerYaw,uint &reaction);
struct DogState {
	bool active=false,entered=false,released=false,contactDone=false;
	// Only admit paired leap captures when a real player/animal owner exists.
	// Ordinary gameplay uses the supported non-latching bite contact instead.
	bool pairedCaptureBound=false;
	uint type=0,setting=0,substate=0,step=0;
	int lastAction=-2,previousAction=-3;
	byte sequence=0,direction=0;
	float playback=1,limit=0,rate=0,timer=0,retry=0,targetYaw=0;
	// Authored primary-motion sounds awaiting scene audio publication. These
	// are transient presentation requests, never campaign state or RNG samples.
	Common::Array<uint> soundCues;
	bool soundStart=true;
};
// Dog state and clips are separate from the zombie controller namespace.
bool initializeDog(const EnemySpawn &spawn,const EnemyModel &model,EnemyActor &actor,CampaignRandom &random,uint difficulty=0);
bool advanceDog(EnemyActor &actor,const EnemyModel &model,const Math::Vector3d &target,
	const Math::Vector3d &steering,float targetYaw,bool visible,uint32 elapsed,CampaignRandom &random,Math::Vector3d &delta,bool attackAllowed=true);
bool dogWeaponTarget(const EnemyModel &model,const EnemyActor &actor,KnifeTarget &target);
// Character0 is Chris,1 is Jill;57c360 uses separate knife/range rules.
bool applyDogWeapon(EnemyActor &actor,const EnemyModel &model,const Math::Vector3d &attacker,bool handgun,CampaignRandom &random,bool shotgun=false,bool headContact=false,uint character=0,bool magnum=false);
struct DogPresentation {
	Common::String archive,model;
	Common::Array<uint> groups;
	uint initialMotion=0,initialController=0,healthLow=0,healthHigh=0;
	float playbackSpeed=1,maximumTurnRate=0,healthExponent=1;
};
// Recovered special uEm00 settings 6/7; source initialization forces type 2.
// Health fields describe the source request, not a resolved health/RNG roll.
bool dogPresentation(uint family,const EnemySpawn &spawn,DogPresentation &out);
struct DogTurnState { float yaw=0, rate=0; };
// uEm00 0x57d7c0. Units follow the native 30-Hz convention (up to 100 ms).
// Returns false without changing state for invalid input or a paused step.
bool turnDog(DogTurnState &state, float difference, float acceleration, float maximumRate, float units);
// uEm00 0x57deee: walking clip 3 plus turn clip 5/6, byte weight 0..255.
bool dogWalkBlend(float rate, float maximumRate, uint &turnClip, uint &weight);
// Current scene footprints: dog's authored30-unit body plus player20.
// Clip inward travel, retaining tangential/outward movement and actual Y.
Math::Vector3d dogPlayerClearance(const EnemyActor &,const Math::Vector3d &player,const Math::Vector3d &delta);
} // namespace HD
} // namespace Reevengi
#endif
