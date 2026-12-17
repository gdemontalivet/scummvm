/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CROWTARGET_H
#define REEVENGI_HD_CROWTARGET_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
struct CrowHeightState { bool galleryLow=false; };
// Source57f840 adds player joint4-minus-feet to the route point, then the
// per-bird offset. The route manager and joint lookup belong to the caller.
bool composeCrowTarget(const Math::Vector3d &routePoint,const Math::Vector3d &playerFeet,const Math::Vector3d &playerJoint,const Math::Vector3d &offset,Math::Vector3d &target);
// Source581060/46f5b0's authored XZ quads and priority. Only this region
// invokes471420; its collision query remains a caller-owned boundary.
bool crowHeightNeedsFloor(uint room,const Math::Vector3d &position);
bool resolveCrowHeight(CrowHeightState &state,uint room,const Math::Vector3d &position,bool galleryOpened,float offsetY,float proposedHeight,float floorHeight,float &height);
bool resolveCrowFlightTarget(CrowHeightState &state,uint room,const Math::Vector3d &position,bool galleryOpened,const Math::Vector3d &routePoint,const Math::Vector3d &playerFeet,const Math::Vector3d &playerJoint,const Math::Vector3d &offset,float floorHeight,Math::Vector3d &target);
} }
#endif
