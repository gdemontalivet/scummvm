/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CRESTTOMBS_H
#define REEVENGI_HD_CRESTTOMBS_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/room.h"
#include "common/path.h"
#include "engines/reevengi/hd/gameplay.h"
namespace Reevengi { namespace HD {
struct CrestProfile { uint item,collected,placed,area,bone; };
const CrestProfile *crestProfile(uint item);
uint fittedTombCrests(const ProgressState &progress);
bool fitTombCrest(ProgressState &progress,uint slot,bool returnToCrestTomb=false);
bool takeTombItem(ProgressState &progress,uint item);
// The 120-degree turn must finish at the same pose used on room re-entry.
// The source completion/re-entry value (121 degrees) otherwise jumps back 35
// degrees from the movement endpoint and leaves both panels tilted in the frame.
constexpr float kCrestTombClosedPitch=.6283185482f;
constexpr float kCrestTombOpenPitch=2.722713709f;
bool stepCrestTombPitch(float &pitch,bool opening);
struct CrestTombsScene {
 bool loaded=false; SceneActorModel panels[2],props[5];
 Common::Array<Math::Vector3d> pose[2],normals[2]; Common::Array<Math::Matrix4> joints[2];
 float pitch[2]={kCrestTombClosedPitch,kCrestTombClosedPitch},clock=0;
 uint action=0,phase=0,returnCut=3,dialog=0,item=0,slot=0,targetArea=0,frame=0;
};
bool configureCrestTombs(Common::Array<RoomEvent> &events,const ProgressState &progress,Common::String &error);
bool loadCrestTombs(Common::SeekableReadStream &file,const ArcIndex &archive,const Common::Path &game,uint stage,uint room,const ProgressState &progress,CrestTombsScene &scene,Common::String &error);
Math::Vector3d crestPanelOrigin(uint panel);
} }
#endif
