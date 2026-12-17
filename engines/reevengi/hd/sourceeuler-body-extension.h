/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_SOURCEEULER_BODY_EXTENSION_H
#define REEVENGI_HD_SOURCEEULER_BODY_EXTENSION_H
#include "sourceeuler.h"
namespace Reevengi { namespace HD {
struct SourceBodyTrig {float xy[4]={},z[4]={};};
// Same existing polynomial owner,not a duplicate implementation. xy is
// C00970(pitch,yaw); z is DISTINCT C00920(roll),including tiny-angle branch.
bool sourceEulerBodyTrig(const Math::Vector3d &,SourcePackedTrigBackend,
 SourceBodyTrig &,Common::String &error);
} }
#endif
