/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_PIANO_H
#define REEVENGI_HD_PIANO_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/push.h"
#include "engines/reevengi/hd/pianostory.h"
namespace Reevengi { namespace HD {
struct PianoScene {
	bool loaded=false,passageOpen=false,completionPending=false,declined=false,talkedGold=false;
	SceneActorModel bookcase,gate;
	Common::Array<Math::Vector3d> bookcasePose,gatePose;
	Math::Vector3d bookcasePosition=Math::Vector3d(313,0,-147);
	Math::Vector3d gatePosition=Math::Vector3d(-288.3000183105469f,239.5f,-195);
	SceneMesh baseCollision,passageBarrier,playerBarrier,gateBarrier;
	PianoGate gateMotion;
	bool gateClosed=false;
	uint gateReturnCut=0;
	ShelfPushState pushing;
};
ShelfBody pianoBookcaseBody();
bool loadPianoScene(Common::SeekableReadStream &file,const ArcIndex &archive,const ProgressState &progress,PianoScene &scene,Common::String &error);
bool buildPianoCollision(const PianoScene &scene,SceneMesh &collision,const Math::Vector3d *bookcasePosition=nullptr);
} }
#endif
