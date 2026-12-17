/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINTRANSITION_H
#define REEVENGI_HD_CABINTRANSITION_H
#include "engines/reevengi/hd/motionrefresh.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
//Actual7FDC00, invoked by virtual48 AFTER8000E0 and BEFORE hierarchy/world
//publication. Caches/owners must come from7FE5D0 and slot.blend from the real
//channel clock. jointFlags90 are actual per-joint flags, distinct from mode92.
bool applyCabinMotionTransitions(MotionRefreshState &,const MotionControllerModel &,
 const Common::Array<byte> &jointFlags90,Common::String &error);
} }
#endif
