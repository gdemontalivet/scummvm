/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sourceeuler_cabin.h"
#include <cstring>
namespace Reevengi { namespace HD {
bool CabinPackedEulerHost::setEuler78D510(CabinChildLocalTransform&local,const Math::Vector3d&euler){Math::Vector4d q;if(!sourceEuler78D510(local.eulerOrder,euler,backend,q,error))return false;memcpy(local.quaternion,q.getData(),16);++successfulCalls;return true;}
} }
