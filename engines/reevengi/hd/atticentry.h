/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ATTICENTRY_H
#define REEVENGI_HD_ATTICENTRY_H

#include "common/scummsys.h"
#include "math/vector3d.h"

namespace Reevengi { namespace HD {

enum AtticEntryWait { kAtticEntryNoWait, kAtticEntryCameraWait, kAtticEntryTimerWait };
enum AtticEntryGlobalWord { kAtticEntryGlobal2c = 0x2c, kAtticEntryGlobal30 = 0x30 };
enum AtticEntryQueryOperation { kAtticEntryQueryAnd, kAtticEntryQueryOr };
enum AtticEntryPoseMethod { kAtticEntryPlayerPose6a4c10, kAtticEntryActorPose6818c0 };
enum AtticEntryMusicOperation {
	kAtticEntryMusic4e3e80Zero, kAtticEntryMusic4e3ea0Zero,
	kAtticEntryMusic4e3960TwoSixteenOne
};
typedef void *AtticEntryActor;

struct AtticEntry101State {
	uint32 phase;                         // Original event +158.
	float remaining;                      // Original event +f8, in source units.
	AtticEntryWait wait;                   // Original event +fc callback kind.
	bool initialized, removed, refused;
	AtticEntry101State() : phase(0), remaining(0), wait(kAtticEntryNoWait),
		initialized(false), removed(false), refused(false) {}
};

// Mandatory synchronous ownership boundary for Chris r210 event101 (6223a0).
// No callback has a successful default. Actor handles are actual host owners;
// a successful lookup/spawn may return null only where the source allows it.
// AND/OR query operations must retain source notifications, not just local bits.
class AtticEntry101Host {
public:
	virtual ~AtticEntry101Host() {}
	virtual bool globalPauseWords(uint32 &word30, uint32 &word34) = 0;
	virtual bool currentCamera(uint32 &camera) = 0;
	// 6af0a0(-1): compare mapped current camera (global+5168) to manager+90.
	// This is independent of elapsed time and of the camera index alone.
	virtual bool cameraSettled(bool &settled) = 0;
	virtual bool cameraWaitNotification(bool waiting) = 0; // 4e4390(7,1/0).
	virtual bool selectCamera(uint32 camera, uint32 arg1, uint32 arg2) = 0;
	virtual bool globalBit(AtticEntryGlobalWord word, uint32 bit, bool set) = 0;
	virtual bool campaignBit(uint32 bank, uint32 bit) = 0;
	virtual bool music(AtticEntryMusicOperation operation) = 0;
	virtual bool player(AtticEntryActor &actor) = 0;        // 4ec600.
	virtual bool boundEnemy(uint32 slot, AtticEntryActor &actor) = 0;
	virtual bool spawnEnemy(uint32 pattern, uint32 local, AtticEntryActor &actor) = 0;
	virtual bool bindEnemy(uint32 slot, AtticEntryActor actor) = 0;
	virtual bool suspendPlayer(AtticEntryActor actor) = 0;  // 6a4fe0.
	virtual bool resumePlayer(AtticEntryActor actor, uint32 mode) = 0; // 6a5090.
	virtual bool playerUsesActorPose(bool &usesActorPose) = 0; // 6a55d0.
	virtual bool pose(AtticEntryActor actor, AtticEntryPoseMethod method,
		const Math::Vector3d &position, float yaw) = 0;
	virtual bool query(AtticEntryActor actor, AtticEntryQueryOperation operation,
		uint32 mask) = 0;
	virtual bool motion(AtticEntryActor actor, uint32 motion, uint32 arg1,
		uint32 arg2, uint32 arg3) = 0;                      // 571e20.
	// A4/A8 include inherited controller/query state, all 33 components and
	// head-slot changes; they are not visibility-only operations.
	virtual bool suspendBoss(AtticEntryActor actor) = 0;
	virtual bool resumeBoss(AtticEntryActor actor) = 0;
	virtual bool bindActorScene(uint32 kind, uint32 slot, AtticEntryActor actor) = 0;
	virtual bool controller(AtticEntryActor actor, uint32 primary, uint32 substate,
		uint32 phase, uint32 parameter) = 0;
	virtual bool commonFlagsOr(AtticEntryActor actor, uint32 mask) = 0;
	virtual bool roomSound(uint32 bank, uint32 sound) = 0;
	virtual bool queueTask(uint32 family, uint32 event, uint32 arg1, uint32 arg2) = 0;
	// Event removal must not invalidate this state/host before advance returns.
	virtual bool removeEvent() = 0;
};

// Source dispatch installs event101 only for Chris's first r210 encounter.
// Initialization does not set campaign1/9; phase0 sets it upon camera2.
bool initializeAtticEntry101(uint32 room, uint32 character, AtticEntry101State &state);

// Mirrors event_base_update 6af340 + waits6af0a0/6af170 + event6223a0.
// A ready wait continues into the next phase in the SAME update. A newly
// installed wait is first evaluated on the next update. No milliseconds or
// fixed camera timeout. +30/+34 bit5 freezes both timer and phase.
// False is a terminal refusal: earlier synchronous external effects are NOT
// rolled back and must not be replayed by retrying this state. No live boss
// activation or owner substitution is performed by this standalone slice.
bool advanceAtticEntry101(AtticEntry101State &state, float sourceDelta,
	AtticEntry101Host *host);

} }
#endif
