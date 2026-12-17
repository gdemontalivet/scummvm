/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_SPECIMEN_H
#define REEVENGI_HD_SPECIMEN_H
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
namespace Reevengi { namespace HD {
// Original r20a: board0 is context128 / close camera2 (lures), board1 is
// context129 / close camera3 (specimens). The held flags are reversible.
uint specimenDisplayItem(const ProgressState &state,uint board);
bool specimenTake(ProgressState &state,uint board,uint expectedItem);
bool specimenTakeHook(ProgressState &state);
bool specimenPlace(ProgressState &state,uint board,uint slot);
bool specimenReady(const ProgressState &state);
bool specimenSolve(ProgressState &state);
// Beginning of the original release cinematic. Damage, poses and enemy
// ownership belong to that cinematic/encounter, not this flag transaction.
bool specimenReleaseBee(ProgressState &state);
bool specimenCollectCrest(ProgressState &state);
bool configureSpecimenEvents(Common::Array<RoomEvent> &events,const ProgressState &state,Common::String &error);
} }
#endif
