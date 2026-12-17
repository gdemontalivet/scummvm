/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_SPECIMENBEERELEASE_H
#define REEVENGI_HD_SPECIMENBEERELEASE_H
#include "common/array.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
// Original r20a controller61b8f0. Model/room/camera/audio owners execute the
// ordered requests; completion answers are supplied by their actual motions.
struct SpecimenBeeReleaseState { uint phase=0;float painDelay=0;bool complete=false; };
struct SpecimenBeeReleaseInput {
 float frameStep=0;
 bool playerPresent=true,beePresent=true,specimenPresent=true,spawnSucceeded=true;
 bool beeMotionFinished=false,playerMotionFinished=false;
 uint sex=0; // Source player_sex_read: zero male, nonzero female.
};
enum SpecimenBeeReleaseOperation {
 kSpecimenReleaseFlag,kSpecimenReleaseControlSet,kSpecimenReleaseGameSet,
 kSpecimenReleaseSpawn,kSpecimenReleaseBind,kSpecimenReleaseResetPlayer,
 kSpecimenReleaseDisableBee,kSpecimenReleasePlaceBee,kSpecimenReleaseBeeScale,
 kSpecimenReleaseCamera,kSpecimenReleaseFrameSync,kSpecimenReleaseScreen,
 // Historical decompiler name:6a4c40 resets pose/query/controller, NEVER HP.
 kSpecimenReleaseResetPlayerHealth,kSpecimenReleaseRemoveSpecimen,
 kSpecimenReleaseBeeMotion,kSpecimenReleasePlacePlayer,kSpecimenReleasePlayerQueryClear,
 kSpecimenReleasePlayerMotion,kSpecimenReleaseEnableBee,kSpecimenReleaseBeeAction,
 kSpecimenReleaseRoomSound,kSpecimenReleasePlayerDamage,kSpecimenReleasePlayerQuerySet,
 kSpecimenReleaseEnableArea,kSpecimenReleaseControlClear,kSpecimenReleaseGameClear,
 kSpecimenReleaseFinish
};
struct SpecimenBeeReleaseRequest {
 SpecimenBeeReleaseOperation operation=kSpecimenReleaseFlag;
 uint a=0,b=0,c=0,d=0;
};
// False conserves both state and requests. A completed owner is an idempotent
// no-op, because the source callback has already returned to its caller.
bool advanceSpecimenBeeRelease(SpecimenBeeReleaseState &state,const SpecimenBeeReleaseInput &input,
 Common::Array<SpecimenBeeReleaseRequest> &requests);
Math::Vector3d specimenBeeReleasePosition(bool paired);
Math::Vector3d specimenBeeReleaseScale(bool paired);
float specimenBeeReleaseYaw(bool paired);
} }
#endif
