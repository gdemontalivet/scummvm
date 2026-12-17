/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_FUELREFILL_H
#define REEVENGI_HD_FUELREFILL_H
#include "common/scummsys.h"
namespace Reevengi { namespace HD {
// Original667f70 maps these five rooms to game+50a0 counters0..4.
// Refuse unknown locations rather than using the original fallback tank0
// outside the source event's authored room placements.
int fuelSupplyIndex(uint stage,uint room);
// Original4ee840 starts each used tank at5 onEasy0/VeryEasy3, otherwise4.
// Counter5 exists in the original save but has no667f70 room mapping.
bool initialFuelSupply(uint difficulty,uint &charges);
// Original common message indices96..107, with separate no-canteen,
// partial/empty-canteen and full-canteen groups. Does not invent English text.
bool fuelSupplyMessage(bool carried,uint canteenCharges,uint supplyCharges,uint &message);
// Original667f70 confirmation branch. The carried canteen is one object;
// its fuel quantity is0..2. Confirmation cancellation/full/empty/unowned
// leaves both owners unchanged. Valid no-transfer returns true withamount0.
// On transfer the caller displays common message108 and persists the tank.
bool refillFuelCanteen(bool carried,bool accepted,uint &canteenCharges,
 uint &supplyCharges,uint &amount);
} }
#endif
