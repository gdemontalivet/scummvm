/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_FIREPLACE_H
#define REEVENGI_HD_FIREPLACE_H
#include "engines/reevengi/hd/darkroomstate.h"
#include "engines/reevengi/hd/gameplay.h"
namespace Reevengi { namespace HD {
// r20b source4b1770/61c890 swaps cut0/3,1/4,2/5 when bank1/143.
uint fireplaceScreen(uint cut,bool lit);
bool configureFireplaceEvents(Common::Array<RoomEvent> &events,bool lit,Common::String &error,bool mounted=false,bool collected=false);
bool placeFireplaceMount(ProgressState &progress,uint slot);
bool fireplaceMapAvailable(const ProgressState &progress);
} }
#endif
