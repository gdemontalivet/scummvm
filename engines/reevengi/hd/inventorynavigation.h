/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_INVENTORYNAVIGATION_H
#define REEVENGI_HD_INVENTORYNAVIGATION_H

#include "common/keyboard.h"

namespace Reevengi { namespace HD {

// Row-major, two-column inventory. All capacity slots, including empty ones,
// are selectable. Edges stop movement; horizontal movement never changes row.
// A missing cell in an odd final row also stops movement.
uint inventoryGridSelection(uint selection, uint capacity, Common::KeyCode key);

// The item-box list is left of the bag grid. Right leaves the list; left leaves
// the bag only from its left column. Tab switches panes, preserving selections.
// List navigation and eight-slot page steps stop at the first/last slot.
// Returns true for navigation keys even at an edge. It accepts no item data and
// never performs transfers. Other keys return false without changing state.
bool navigateItemBox(Common::KeyCode key, uint bagCapacity, uint boxCapacity,
	bool &boxPane, uint &bagSelection, uint &boxSelection);

} }
#endif
