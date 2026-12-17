/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ITEMBOX_H
#define REEVENGI_HD_ITEMBOX_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/render.h"
namespace Reevengi { namespace HD {
struct ItemBoxScene {
 bool loaded=false;
 SceneActorModel model;
 Common::Array<MotionClip> motions;
 bool opening=false,openingSound=false;
 float frame=0;
 Math::Vector3d position;
 float yaw=0;
 Common::Array<Math::Vector3d> pose,normals;
};
bool beginItemBoxOpening(ItemBoxScene &scene,Common::String &error);
bool advanceItemBoxOpening(ItemBoxScene &scene,uint32 elapsed,bool &sound,Common::String &error);
bool closeItemBox(ItemBoxScene &scene,Common::String &error);
bool itemBoxPlacement(uint stage,uint room,Math::Vector3d &position,float &yaw);
bool loadItemBox(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,
 const Common::Array<RoomEvent> &events,ItemBoxScene &scene,Common::String &error);
} }
#endif
