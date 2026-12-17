/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ROOFEDPASSAGEASSETS_H
#define REEVENGI_HD_ROOFEDPASSAGEASSETS_H
#include "common/path.h"
#include "engines/reevengi/hd/scene.h"
namespace Reevengi { namespace HD {
class RoomProjection;
// The socket's permanent display is distinct from the logical removal pickup.
// Its visibility and transforms belong to the original r11a event controller.
struct RoofedPassageDisplayAssets {
 bool loaded=false;
 SceneActorModel model;
};
bool loadRoofedPassageDisplay(const Common::Path &game,RoofedPassageDisplayAssets &assets,Common::String &error);
bool poseRoofedPassageDisplay(const RoofedPassageDisplayAssets &assets,const Math::Vector3d &position,
 const Math::Vector3d &euler,Common::Array<Math::Vector3d> &pose,Common::Array<Math::Vector3d> &normals,Common::String &error);
// Native art registration for the normal baked socket views. It affects only
// presentation: source actor pose, inspection, pickup and save state are kept.
bool roofedPassageDisplayOffset(uint cut,const RoomProjection &,uint width,uint height,
 const Math::Vector3d &sourceOrigin,Math::Vector3d &offset);
} }
#endif
