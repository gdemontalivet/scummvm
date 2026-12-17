/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_SHOTGUN_H
#define REEVENGI_HD_SHOTGUN_H
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/scene.h"
namespace Reevengi { namespace HD {
// Original r115/116 flags: first visit108, Shotgun on rack109,
// Broken Shotgun on rack110. Collection207/208 track the rack pickups.
uint shotgunRackItem(const ProgressState &progress);
bool takeRackGun(ProgressState &progress,uint item);
bool placeRackGun(ProgressState &progress,uint slot);
struct CeilingTrap {
 enum Phase { kSafe,kWarning,kLower,kCrush,kDead };
 Phase phase=kSafe;
 float height=1351.2979736328125f,remaining=100;
 bool unsafe() const { return phase!=kSafe; }
};
bool startCeilingTrap(const ProgressState &progress,CeilingTrap &trap);
// Source60dbc0: subtract1000, lower .3 per30Hz unit by169.8,
// then another30 over100 units before the original crush/death request.
bool advanceCeilingTrap(CeilingTrap &trap,float units);
struct ShotgunRoomScene {
 bool loaded=false,rack=false;
 SceneActorModel model;
 Common::Array<MotionClip> motions;
 Common::Array<Math::Vector3d> pose,normals;
 Math::Vector3d position,attachment;
 uint motion=0;
 float frame=0;
 bool animating=false;
 CeilingTrap trap;
};
bool loadShotgunRoom(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,
 const ProgressState &progress,ShotgunRoomScene &scene,Common::String &error);
bool poseShotgunRack(ShotgunRoomScene &scene,Common::String &error);
} }
#endif
