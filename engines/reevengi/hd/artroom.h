/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ARTROOM_H
#define REEVENGI_HD_ARTROOM_H
#include "engines/reevengi/hd/diningstatue.h"
namespace Reevengi { namespace HD {
struct ArtRoomScene {
 bool loaded=false,onLadder=false,climbing=false,descending=false;
 uint climbPhase=0,encounter=0;float clock=0,climbFrame=0;
 Math::Vector3d position=Math::Vector3d(340,0,-89),climbStart,climbTarget,groundReturn;
 float returnYaw=0;
 ShelfPushState pushing;
 SceneActorModel ladder,map;
 Common::Array<Math::Vector3d> pose,normals,mapPose,mapNormals;
 SceneMesh baseCollision;
};
ShelfBody artLadderBody();
uint artLadderContact(const Math::Vector3d &ladder,const Math::Vector3d &feet,float yaw);
bool buildArtRoomCollision(const ArtRoomScene &scene,SceneMesh &mesh,const Math::Vector3d *position=nullptr);
bool loadArtRoom(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,ArtRoomScene &scene,Common::String &error);
} }
#endif
