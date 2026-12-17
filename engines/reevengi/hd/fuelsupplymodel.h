/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_FUELSUPPLYMODEL_H
#define REEVENGI_HD_FUELSUPPLYMODEL_H
#include "common/path.h"
#include "engines/reevengi/hd/scene.h"
namespace Reevengi { namespace HD {
// Shared world item136 resolves to original i134p. It is a stationary room
// prop, separate from collectible item27 and from the room's ido012 chest.
struct FuelSupplyScene {
 bool loaded=false;
 SceneActorModel model;
 Math::Vector3d position;
 float yaw=0;
 Common::Array<Math::Vector3d> pose,normals;
};
bool fuelSupplyPlacement(uint stage,uint room,Math::Vector3d &position,float &yaw);
// Read-only original model/item/i134p.arc. Unsupported rooms publish an empty
// scene; failed supported-room loads preserve the caller's previous scene.
bool loadFuelSupply(const Common::Path &game,uint stage,uint room,FuelSupplyScene &scene,Common::String &error);
} }
#endif
