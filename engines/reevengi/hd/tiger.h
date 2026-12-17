/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_TIGER_H
#define REEVENGI_HD_TIGER_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/gameplay.h"
namespace Reevengi { namespace HD {
uint tigerOpenSide(const ProgressState &state);
bool placeTigerGem(ProgressState &state,uint slot);
float tigerTurnOffset(float frame,float direction);
bool configureTigerEvents(Common::Array<RoomEvent> &events,const ProgressState &state,Common::String &error);
struct TigerScene {
 bool loaded=false,inspect=false,soundStarted=false;uint pendingGem=0,action=0,returnCut=0;float frame=0,yaw=0,startYaw=0,targetYaw=0;
 SceneActorModel statue;Common::Array<Math::Vector3d> pose,normals;
};
bool loadTiger(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,const ProgressState &state,TigerScene &scene,Common::String &error);
Math::Vector3d tigerAttachment(const Math::Vector3d &local,float yaw);
} }
#endif
