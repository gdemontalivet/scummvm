/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINLEGRESOURCE_H
#define REEVENGI_HD_CABINLEGRESOURCE_H
#include "engines/reevengi/hd/cabinlegapply.h"
#include "common/array.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
struct CabinLegJointDefinition {
 uint32 selector=0;float minimum=0,maximum=0,offset=0,scale=1;bool reverse=false;
};
struct CabinLegDefinition {
 bool bound=false;uint32 quality=0,priority=0,id=0;
 CabinLegJointDefinition joints[3];
 CabinLegRegisteredProfile profile;
 CabinLegGroundState ground;
 bool jointLimits=true,collision=true;
};
// Actual inline XFS15 IK definitions, including0x2001 joint objects, matrix19
// and vector35. Admits the original C/J/Lisa three-joint scale-aware profile;
// unknown/unsupported target/control/coordinate modes refuse transactionally.
bool decodeCabinLegDefinition(const Common::Array<byte> &,CabinLegDefinition &,Common::String &);
} }
#endif
