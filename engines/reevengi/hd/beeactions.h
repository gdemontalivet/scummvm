/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_BEEACTIONS_H
#define REEVENGI_HD_BEEACTIONS_H
#include "engines/reevengi/hd/bee.h"
namespace Reevengi { namespace HD {
// Actual uEm03 primary1/action1..8. Shared idle/action0 and primary2/3 damage
// owners are separate. All motion completion, player contact, room queries,
// random streams and model semantics must be answered by their real owners.
// A failed owner conserves native state; already executed owner effects cannot
// be rolled back. Player damage requests retain the original queued protocol.
bool advanceBeeAction(BeeState &state,BeeOwner &owner);
} }
#endif
