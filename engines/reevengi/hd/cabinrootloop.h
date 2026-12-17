/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINROOTLOOP_H
#define REEVENGI_HD_CABINROOTLOOP_H
#include "engines/reevengi/hd/motionrootsample.h"
namespace Reevengi { namespace HD {
//Complete embedded8000E0 root pose wrap for a positive-length interval.
//Count/direction come from the real channel clock. Preserves the source's
//separate transformed-delta accumulation and inverse-quaternion composition;
//never normalizes or replaces a small authored nonidentity quaternion.
bool wrapCabinMotionRoots(MotionRootState &,const Math::Vector3d &loopPosition,
 const Math::Vector4d &loopRotation,bool reverse,uint count,Common::String &error);
} }
#endif
