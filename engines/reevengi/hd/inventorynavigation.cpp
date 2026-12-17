/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/inventorynavigation.h"

namespace Reevengi { namespace HD {

static uint boundedSelection(uint selection, uint capacity) {
	return !capacity ? 0 : selection < capacity ? selection : capacity - 1;
}

uint inventoryGridSelection(uint selection, uint capacity, Common::KeyCode key) {
	selection = boundedSelection(selection, capacity);
	if (!capacity)
		return selection;
	switch (key) {
	case Common::KEYCODE_UP:
		if (selection >= 2) selection -= 2;
		break;
	case Common::KEYCODE_DOWN:
		if (capacity - selection > 2) selection += 2;
		break;
	case Common::KEYCODE_LEFT:
		if (selection % 2) --selection;
		break;
	case Common::KEYCODE_RIGHT:
		if (!(selection % 2) && selection + 1 < capacity) ++selection;
		break;
	default:
		break;
	}
	return selection;
}

bool navigateItemBox(Common::KeyCode key, uint bagCapacity, uint boxCapacity,
	bool &boxPane, uint &bagSelection, uint &boxSelection) {
	switch (key) {
	case Common::KEYCODE_UP:
	case Common::KEYCODE_DOWN:
	case Common::KEYCODE_LEFT:
	case Common::KEYCODE_RIGHT:
	case Common::KEYCODE_PAGEUP:
	case Common::KEYCODE_PAGEDOWN:
	case Common::KEYCODE_TAB:
		break;
	default:
		return false;
	}
	bagSelection = boundedSelection(bagSelection, bagCapacity);
	boxSelection = boundedSelection(boxSelection, boxCapacity);
	if (key == Common::KEYCODE_TAB) {
		boxPane = !boxPane;
	} else if (boxPane) {
		if (key == Common::KEYCODE_RIGHT) {
			boxPane = false;
		} else if (key == Common::KEYCODE_UP || key == Common::KEYCODE_PAGEUP) {
			const uint step = key == Common::KEYCODE_UP ? 1 : 8;
			boxSelection -= boxSelection < step ? boxSelection : step;
		} else if (boxCapacity && (key == Common::KEYCODE_DOWN || key == Common::KEYCODE_PAGEDOWN)) {
			const uint step = key == Common::KEYCODE_DOWN ? 1 : 8;
			const uint remaining = boxCapacity - 1 - boxSelection;
			boxSelection += remaining < step ? remaining : step;
		}
	} else if (key == Common::KEYCODE_LEFT && !(bagSelection % 2)) {
		boxPane = true;
	} else {
		bagSelection = inventoryGridSelection(bagSelection, bagCapacity, key);
	}
	return true;
}

} }
