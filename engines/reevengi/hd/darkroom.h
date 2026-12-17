/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_DARKROOM_H
#define REEVENGI_HD_DARKROOM_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/darkroomstate.h"
#include "engines/reevengi/hd/push.h"
#include "engines/reevengi/hd/cupboard.h"
namespace Reevengi { namespace HD {
struct DarkRoomScene {
	bool loaded=false;
	DarkRoomLighting lighting;
	ShelfPushState pushing;
	bool shelfLocked=false;
	bool alcovePending=false;
	bool cupboardPending=false,cupboardEmerging=false,cupboardCollision=true;
	uint cupboardPhase=0; // Event104: 0 idle, 1 release, 2 object motion.
	float cupboardFrame=0;
	CupboardState cupboardControl;
	SceneMesh cupboardBarrier;
	SceneMesh baseCollision;
	SceneActorModel shelf,cupboard;
	Common::Array<MotionClip> cupboardMotions;
	Common::Array<Math::Vector3d> shelfPose,cupboardPose,cupboardNormals;
	Math::Vector3d shelfPosition=Math::Vector3d(-282.060028076171875f,0,19.838001251220703125f);
	Math::Vector3d cupboardPosition=Math::Vector3d(166.5f,0,-201.5f);
};
bool loadDarkRoomScene(Common::SeekableReadStream &file,const ArcIndex &archive,const ProgressState &progress,DarkRoomScene &scene,Common::String &error);
bool buildDarkRoomCollision(const DarkRoomScene &scene,SceneMesh &collision);
} }
#endif
