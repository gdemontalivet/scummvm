/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/atticentry.h"
#include <cmath>

namespace Reevengi { namespace HD {

static bool refuseEntry(AtticEntry101State &state) {
	state.refused = true;
	return false;
}

bool initializeAtticEntry101(uint32 room, uint32 character, AtticEntry101State &state) {
	if (room != 0x210 || character != 0)
		return false;
	state = AtticEntry101State();
	state.initialized = true;
	return true;
}

static bool poseEntryPlayer(AtticEntry101Host &host, const Math::Vector3d &position) {
	AtticEntryActor player = nullptr;
	if (!host.player(player))
		return false;
	if (!player)
		return true;
	bool actorPose = false;
	return host.playerUsesActorPose(actorPose) && host.pose(player,
		actorPose ? kAtticEntryActorPose6818c0 : kAtticEntryPlayerPose6a4c10, position, 0);
}

bool advanceAtticEntry101(AtticEntry101State &state, float sourceDelta, AtticEntry101Host *host) {
	if (!state.initialized || state.refused || !host || state.phase > 5 ||
		state.wait > kAtticEntryTimerWait || !std::isfinite(sourceDelta) || sourceDelta < 0)
		return refuseEntry(state);
	if (state.removed)
		return true;
	uint32 word30 = 0, word34 = 0;
	if (!host->globalPauseWords(word30, word34))
		return refuseEntry(state);
	if ((word30 | word34) & (1U << 5))
		return true;
	if (state.wait == kAtticEntryCameraWait) {
		bool settled = false;
		if (!host->cameraSettled(settled))
			return refuseEntry(state);
		if (!settled)
			return true;
		state.wait = kAtticEntryNoWait;
		if (!host->cameraWaitNotification(false))
			return refuseEntry(state);
	} else if (state.wait == kAtticEntryTimerWait) {
		// 6af170 subtracts once and retains the negative overshoot in +f8.
		state.remaining -= sourceDelta;
		if (!(state.remaining <= 0))
			return true;
		state.wait = kAtticEntryNoWait;
	}

	// 6223a0 obtains these at every callback entry, before its phase switch.
	AtticEntryActor player = nullptr, boss = nullptr;
	if (!host->player(player) || !host->boundEnemy(0, boss))
		return refuseEntry(state);
	switch (state.phase) {
	case 0: {
		uint32 camera = 0;
		if (!host->currentCamera(camera))
			return refuseEntry(state);
		if (camera != 2)
			return true;
		if (!host->globalBit(kAtticEntryGlobal2c, 17, true) ||
			!host->globalBit(kAtticEntryGlobal30, 8, true) ||
			!host->globalBit(kAtticEntryGlobal2c, 18, true) ||
			!host->campaignBit(1, 9) ||
			!host->music(kAtticEntryMusic4e3e80Zero) ||
			!host->music(kAtticEntryMusic4e3ea0Zero) ||
			!host->music(kAtticEntryMusic4e3960TwoSixteenOne) ||
			!host->globalBit(kAtticEntryGlobal30, 3, true) ||
			!host->selectCamera(5, 0, 0) ||
			!host->globalBit(kAtticEntryGlobal30, 3, true) ||
			!host->cameraWaitNotification(true))
			return refuseEntry(state);
		state.wait = kAtticEntryCameraWait;
		state.phase = 1;
		return true;
	}
	case 1:
		if (player && (!host->suspendPlayer(player) ||
			!host->query(player, kAtticEntryQueryAnd, 0xfffffff7U) ||
			!host->query(player, kAtticEntryQueryAnd, 0xfffffffbU) ||
			!host->motion(player, 69, 0, 0, 0)))
			return refuseEntry(state);
		if (!poseEntryPlayer(*host, Math::Vector3d(0, 0, 0)) ||
			!host->spawnEnemy(15, 0, boss))
			return refuseEntry(state);
		if (boss && (!host->bindEnemy(0, boss) || !host->suspendBoss(boss) ||
			!host->query(boss, kAtticEntryQueryAnd, 0xfffffff7U) ||
			!host->bindActorScene(1, 0, boss) || !host->motion(boss, 24, 0, 0, 0)))
			return refuseEntry(state);
		// The source re-reads slot0; a failed spawn need not erase an old owner.
		if (!host->boundEnemy(0, boss))
			return refuseEntry(state);
		if (boss && !host->pose(boss, kAtticEntryActorPose6818c0, Math::Vector3d(0, 0, 0), 0))
			return refuseEntry(state);
		if (!host->roomSound(1, 23))
			return refuseEntry(state);
		state.remaining = 207;
		state.wait = kAtticEntryTimerWait;
		state.phase = 2;
		return true;
	case 2:
		// 4b41a0 is false for this Chris-only entry, independent of story flags.
		if (boss && (!host->resumeBoss(boss) ||
			!host->query(boss, kAtticEntryQueryOr, 8) ||
			!host->query(boss, kAtticEntryQueryOr, 4) ||
			!host->controller(boss, 1, 0, 10, 1) || !host->commonFlagsOr(boss, 8)))
			return refuseEntry(state);
		state.remaining = 2;
		state.wait = kAtticEntryTimerWait;
		state.phase = 3;
		return true;
	case 3:
		if (!host->globalBit(kAtticEntryGlobal30, 3, false) ||
			!host->cameraWaitNotification(true))
			return refuseEntry(state);
		state.wait = kAtticEntryCameraWait;
		state.phase = 4;
		return true;
	case 4:
		if (player && (!host->resumePlayer(player, 0) ||
			!host->query(player, kAtticEntryQueryOr, 8)))
			return refuseEntry(state);
		if (!poseEntryPlayer(*host, Math::Vector3d(12.100000381469727f, 0, -33)) ||
			!host->globalBit(kAtticEntryGlobal30, 8, false) ||
			!host->globalBit(kAtticEntryGlobal30, 3, false))
			return refuseEntry(state);
		// Source's final query dereferences its first player lookup without a
		// null guard. Refuse an invalid owner rather than inventing a player.
		if (!player || !host->query(player, kAtticEntryQueryOr, 8))
			return refuseEntry(state);
		state.remaining = 10;
		state.wait = kAtticEntryTimerWait;
		state.phase = 5;
		return true;
	case 5:
		if (!host->globalBit(kAtticEntryGlobal2c, 17, false) ||
			!host->globalBit(kAtticEntryGlobal30, 8, false) ||
			!host->globalBit(kAtticEntryGlobal2c, 18, false) ||
			!host->queueTask(15, 52, 0, 0) || !host->queueTask(3, 104, 0, 0) ||
			!host->removeEvent())
			return refuseEntry(state);
		state.removed = true;
		return true;
	}
	return refuseEntry(state);
}

} }
