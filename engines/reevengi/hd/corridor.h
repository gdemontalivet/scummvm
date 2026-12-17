/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CORRIDOR_H
#define REEVENGI_HD_CORRIDOR_H
#include "engines/reevengi/hd/artroom.h"
#include "engines/reevengi/hd/room.h"
namespace Reevengi { namespace HD {
struct CorridorScene {
 bool loaded=false;
 int selected=-1;
 Math::Vector3d positions[2]={Math::Vector3d(-81,0,391),Math::Vector3d(293,0,-342.3999938964844f)};
 ShelfPushState pushing;
 SceneActorModel cabinet;
 // Separate the authored glass from the opaque furniture. Wood remains
 // cacheable; glass must blend over the current actors and backdrop.
 SceneMesh opaque,glass;
 Common::Array<SceneMaterial> opaqueMaterials;
 Common::Array<Math::Vector3d> pose,normals;
 SceneMesh baseCollision;
};
enum CorridorCabinetPass { kCabinetAll, kCabinetOpaque, kCabinetGlass };
ShelfBody corridorCabinetBody(uint index);
uint corridorCabinetContact(uint index,const Math::Vector3d &position,const Math::Vector3d &feet,float yaw);
bool corridorPickupExposed(const CorridorScene &scene,const RoomPickup &pickup);
bool buildCorridorCollision(const CorridorScene &scene,SceneMesh &mesh,int moving=-1,const Math::Vector3d *position=nullptr);
bool corridorCabinetStepClear(const CorridorScene &scene,uint index,const Math::Vector3d &delta);
bool loadCorridor(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,CorridorScene &scene,Common::String &error);
} }
#endif
