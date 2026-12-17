/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINLEGHEIGHT_H
#define REEVENGI_HD_CABINLEGHEIGHT_H
#include "engines/reevengi/hd/cabinlegmath.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
class CabinLegHeightPlayer {
public:
 virtual ~CabinLegHeightPlayer(){}
 // Actual model virtual50(-1), then actual actor-local position44. These
 // read the current native player, not skin matrices or an inferred floor.
 virtual bool root50(CabinLegMatrix &,Common::String &)=0;
 virtual bool position44(float &,Common::String &)=0;
};
// Original6802E0: project rootB0 by localZ=-7, ray from local actorY+30
// to actorY (W0),791A10/791DF0 filter1/8000/1/1, query options0. A real hit
// returns hit.point.Y minus CURRENT actor44. Known NULL player/no-hit returns0;
// unknown player, missing root/geometry or nonfinite inputs refuse, preserving
// output. No pose, model clock, actor height or collision world is modified.
bool cabinLegHeight6802E0(bool playerBindingKnown,CabinLegHeightPlayer *,
 CabinLegGroundOwner *,float &height,Common::String &);
} }
#endif
