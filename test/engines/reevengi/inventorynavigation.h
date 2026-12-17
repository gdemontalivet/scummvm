/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/inventorynavigation.h"
#include "engines/reevengi/hd/gameplay.h"

class HDInventoryNavigationTestSuite : public CxxTest::TestSuite {
public:
	void testChrisAndJillGridDirectionsPreserveRowsAndColumns() {
		using namespace Reevengi::HD;
		for (uint capacity = 6; capacity <= 8; capacity += 2) {
			for (uint slot = 0; slot < capacity; ++slot) {
				TS_ASSERT_EQUALS(inventoryGridSelection(slot, capacity, Common::KEYCODE_UP), slot < 2 ? slot : slot - 2);
				TS_ASSERT_EQUALS(inventoryGridSelection(slot, capacity, Common::KEYCODE_DOWN), slot + 2 < capacity ? slot + 2 : slot);
				TS_ASSERT_EQUALS(inventoryGridSelection(slot, capacity, Common::KEYCODE_LEFT), slot % 2 ? slot - 1 : slot);
				TS_ASSERT_EQUALS(inventoryGridSelection(slot, capacity, Common::KEYCODE_RIGHT), slot % 2 ? slot : slot + 1);
			}
		}
	}

	void testEveryChrisAndJillSlotIncludingEmptyBottomIsReachable() {
		using namespace Reevengi::HD;
		for (uint capacity = 6; capacity <= 8; capacity += 2) {
			uint selection = 0;
			for (uint row = 0; row < capacity / 2; ++row) {
				TS_ASSERT_EQUALS(selection, row * 2);
				selection = inventoryGridSelection(selection, capacity, Common::KEYCODE_RIGHT);
				TS_ASSERT_EQUALS(selection, row * 2 + 1);
				selection = inventoryGridSelection(selection, capacity, Common::KEYCODE_LEFT);
				selection = inventoryGridSelection(selection, capacity, Common::KEYCODE_DOWN);
			}
			TS_ASSERT_EQUALS(selection, capacity - 2);
		}
	}

	void testGridStopsAtMissingCellAndSafelyBoundsInvalidSelections() {
		using namespace Reevengi::HD;
		TS_ASSERT_EQUALS(inventoryGridSelection(3, 5, Common::KEYCODE_DOWN), 3U);
		TS_ASSERT_EQUALS(inventoryGridSelection(4, 5, Common::KEYCODE_RIGHT), 4U);
		TS_ASSERT_EQUALS(inventoryGridSelection(99, 6, Common::KEYCODE_UP), 3U);
		TS_ASSERT_EQUALS(inventoryGridSelection(0, 0, Common::KEYCODE_DOWN), 0U);
		TS_ASSERT_EQUALS(inventoryGridSelection(99, 0, Common::KEYCODE_UP), 0U);
		TS_ASSERT_EQUALS(inventoryGridSelection(0, 1, Common::KEYCODE_RIGHT), 0U);
	}

	void testPaneRoundTripPreservesBothSelectionsAndOnlyLeavesBagAtLeftEdge() {
		using namespace Reevengi::HD;
		bool boxPane = true;
		uint bag = 4, box = 19;
		TS_ASSERT(navigateItemBox(Common::KEYCODE_RIGHT, 6, 256, boxPane, bag, box));
		TS_ASSERT(!boxPane); TS_ASSERT_EQUALS(bag, 4U); TS_ASSERT_EQUALS(box, 19U);
		TS_ASSERT(navigateItemBox(Common::KEYCODE_RIGHT, 6, 256, boxPane, bag, box));
		TS_ASSERT(!boxPane); TS_ASSERT_EQUALS(bag, 5U);
		navigateItemBox(Common::KEYCODE_RIGHT, 6, 256, boxPane, bag, box);
		TS_ASSERT(!boxPane); TS_ASSERT_EQUALS(bag, 5U);
		navigateItemBox(Common::KEYCODE_LEFT, 6, 256, boxPane, bag, box);
		TS_ASSERT(!boxPane); TS_ASSERT_EQUALS(bag, 4U);
		navigateItemBox(Common::KEYCODE_LEFT, 6, 256, boxPane, bag, box);
		TS_ASSERT(boxPane); TS_ASSERT_EQUALS(box, 19U);
		navigateItemBox(Common::KEYCODE_LEFT, 6, 256, boxPane, bag, box);
		TS_ASSERT(boxPane); TS_ASSERT_EQUALS(box, 19U);
		navigateItemBox(Common::KEYCODE_RIGHT, 6, 256, boxPane, bag, box);
		TS_ASSERT(!boxPane); TS_ASSERT_EQUALS(bag, 4U);
		bag = 5;
		navigateItemBox(Common::KEYCODE_TAB, 6, 256, boxPane, bag, box);
		TS_ASSERT(boxPane);
		navigateItemBox(Common::KEYCODE_TAB, 6, 256, boxPane, bag, box);
		TS_ASSERT(!boxPane); TS_ASSERT_EQUALS(bag, 5U); TS_ASSERT_EQUALS(box, 19U);
	}

	void testListScrollingAndPageStepsStopAtBounds() {
		using namespace Reevengi::HD;
		bool boxPane = true;
		uint bag = 7, box = 0;
		navigateItemBox(Common::KEYCODE_UP, 8, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(box, 0U);
		navigateItemBox(Common::KEYCODE_PAGEUP, 8, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(box, 0U);
		for (uint i = 1; i < 256; ++i) {
			navigateItemBox(Common::KEYCODE_DOWN, 8, 256, boxPane, bag, box);
			TS_ASSERT_EQUALS(box, i);
		}
		navigateItemBox(Common::KEYCODE_DOWN, 8, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(box, 255U);
		navigateItemBox(Common::KEYCODE_PAGEDOWN, 8, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(box, 255U);
		navigateItemBox(Common::KEYCODE_PAGEUP, 8, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(box, 247U);
		box = 3;
		navigateItemBox(Common::KEYCODE_PAGEUP, 8, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(box, 0U);
		navigateItemBox(Common::KEYCODE_PAGEDOWN, 8, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(box, 8U);
		box = 252;
		navigateItemBox(Common::KEYCODE_PAGEDOWN, 8, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(box, 255U); TS_ASSERT_EQUALS(bag, 7U);
	}

	void testBagVerticalRepeatStaysInColumnAndPageKeysStayInBag() {
		using namespace Reevengi::HD;
		bool boxPane = false;
		uint bag = 1, box = 42;
		for (uint i = 0; i < 12; ++i) navigateItemBox(Common::KEYCODE_DOWN, 8, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(bag, 7U); TS_ASSERT(!boxPane);
		navigateItemBox(Common::KEYCODE_PAGEUP, 8, 256, boxPane, bag, box);
		navigateItemBox(Common::KEYCODE_PAGEDOWN, 8, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(bag, 7U); TS_ASSERT_EQUALS(box, 42U); TS_ASSERT(!boxPane);
		for (uint i = 0; i < 12; ++i) navigateItemBox(Common::KEYCODE_UP, 8, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(bag, 1U); TS_ASSERT(!boxPane);
	}

	void testRemovalCompactionLeavesEmptySlotsSelectableWithoutMovingItems() {
		using namespace Reevengi::HD;
		Inventory inventory;
		TS_ASSERT(inventory.add(34)); TS_ASSERT(inventory.add(35)); TS_ASSERT(inventory.add(36));
		TS_ASSERT(inventory.remove(1)); inventory.compact();
		TS_ASSERT_EQUALS(inventory.slots[1].item, 36U);
		const Inventory before = inventory;
		bool boxPane = false;
		uint bag = 1, box = 255;
		navigateItemBox(Common::KEYCODE_DOWN, inventory.capacity, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(bag, 3U);
		navigateItemBox(Common::KEYCODE_DOWN, inventory.capacity, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(bag, 5U); TS_ASSERT_EQUALS(inventory.slots[bag].item, 0U);
		navigateItemBox(Common::KEYCODE_LEFT, inventory.capacity, 256, boxPane, bag, box);
		navigateItemBox(Common::KEYCODE_LEFT, inventory.capacity, 256, boxPane, bag, box);
		navigateItemBox(Common::KEYCODE_PAGEDOWN, inventory.capacity, 256, boxPane, bag, box);
		TS_ASSERT_EQUALS(box, 255U);
		for (uint i = 0; i < inventory.capacity; ++i) {
			TS_ASSERT_EQUALS(inventory.slots[i].item, before.slots[i].item);
			TS_ASSERT_EQUALS(inventory.slots[i].quantity, before.slots[i].quantity);
		}
	}

	void testConfirmCancelAndOtherNonNavigationKeysAreNotConsumed() {
		using namespace Reevengi::HD;
		bool boxPane = false;
		uint bag = 9, box = 300;
		const Common::KeyCode keys[] = {Common::KEYCODE_RETURN, Common::KEYCODE_KP_ENTER, Common::KEYCODE_ESCAPE, Common::KEYCODE_i};
		for (uint i = 0; i < ARRAYSIZE(keys); ++i) {
			TS_ASSERT(!navigateItemBox(keys[i], 6, 256, boxPane, bag, box));
			TS_ASSERT(!boxPane); TS_ASSERT_EQUALS(bag, 9U); TS_ASSERT_EQUALS(box, 300U);
		}
	}
};
