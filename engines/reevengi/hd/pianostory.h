/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_PIANOSTORY_H
#define REEVENGI_HD_PIANOSTORY_H
#include "engines/reevengi/hd/gameplay.h"
namespace Reevengi { namespace HD {
struct PianoEntry {
	bool scoreUse=false,completion=false,talk=false;
	int rebeccaMotion=-1;
};
PianoEntry pianoEntry(const ProgressState &progress);
bool pianoPracticeVisit(ProgressState &progress,uint stage,uint room);
bool finishPianoLesson(ProgressState &progress,uint slot);
bool finishPianoCompletion(ProgressState &progress);
uint pianoEmblem(const ProgressState &progress);
bool takePianoEmblem(ProgressState &progress,uint item);
bool placePianoEmblem(ProgressState &progress,uint slot);
struct PianoGate {
	int direction=0;
	float height=239.5f,wait=0;
};
bool advancePianoGate(PianoGate &gate,float units,bool &finished);
uint pianoScreen(uint cut,bool passageOpen);
} }
#endif
