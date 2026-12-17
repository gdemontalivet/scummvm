/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_RICHARD_H
#define REEVENGI_HD_RICHARD_H
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/room.h"
namespace Reevengi { namespace HD {
enum RichardEvent { kRichardNone, kRichardEncounter, kRichardReminder, kRichardRescue, kRichardDeath };
bool richardWaiting(const ProgressState &progress);
uint medicalSerumPickupBit(const ProgressState &progress);
bool beginRebeccaRescuePlayer(ProgressState &progress);
bool restoreRebeccaRescuePlayer(ProgressState &progress,bool cure);
bool advanceYawnRescueClock(ProgressState &progress,float units,bool suspended);
RichardEvent richardEvent(const ProgressState &progress,bool automatic);
bool finishRichardEvent(ProgressState &progress,RichardEvent event);
bool advanceRichardClock(ProgressState &progress,uint stage,uint room,float step,bool suspended);
bool bindRichardBarrier(const ProgressState &progress,Common::Array<RoomDoor> &doors,Common::Array<RoomEvent> &events,Common::String &error);
enum MedicalEvent { kMedicalNone,kMedicalAftermath,kMedicalIntroduction,kMedicalFirstTreatment,kMedicalSecondTreatment,kMedicalLastTreatment,kMedicalSleeping };
bool medicalRichardPresent(const ProgressState &progress);
MedicalEvent medicalEvent(const ProgressState &progress,bool automatic);
bool finishMedicalTreatment(ProgressState &progress,MedicalEvent event,bool accepted);
struct StoryActor {
	uint npc=0;
	SceneActorModel model;
	Common::Array<MotionClip> motions;
	uint motion=0;
	float frame=0;
	SceneActorRoot root;
	SceneActorTransform transform;
	Common::Array<Math::Vector3d> pose,normals;
};
} }
#endif
