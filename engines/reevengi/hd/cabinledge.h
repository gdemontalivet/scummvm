/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINLEDGE_H
#define REEVENGI_HD_CABINLEDGE_H
#include "engines/reevengi/hd/animation.h"
namespace Reevengi { namespace HD {
struct CabinLedge {
 uint phase=0,motion=0;
 Math::Vector3d anchor,landing;
 float yaw=0;
};
// Bounded native admission/alignment for the actual r314 SBC100-unit seam.
// Source normal actions10/11 use common motions6/7. Their live root/pose clock
// stays in ProbeEngine; this descriptor owns neither a player nor a clock.
bool findCabinLedge(const SceneMesh &,const Common::Array<MotionClip> &,
 const Math::Vector3d &,float yaw,CabinLedge &);
Math::Vector3d cabinLedgeRoot(const Math::Vector3d &,float yaw);
} }
#endif
