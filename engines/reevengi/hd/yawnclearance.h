/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_YAWNCLEARANCE_H
#define REEVENGI_HD_YAWNCLEARANCE_H
#include "engines/reevengi/hd/yawnsphere.h"
#include "engines/reevengi/hd/yawnscenequery.h"
namespace Reevengi { namespace HD {
// Original5d5370. Caller supplies actual current world head-bone point,
// heading16e0 and turn16d4. Queries stationary100/200/300-distance spheres
// (radius100, +100Y), then400-distance line (+50Y), in source order.
// False return is refusal; clear is published only on success. Already-issued
// model/scene callbacks are external effects and cannot be rolled back.
bool queryYawnReactionClearance(float heading,float turn,const Math::Vector3d &head,
 const YawnSceneSphere &sphere,const YawnSceneLineQueries &lines,bool &clear);
} }
#endif
