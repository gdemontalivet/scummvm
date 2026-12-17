/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_ITEMS_H
#define REEVENGI_HD_ITEMS_H
#include "engines/reevengi/hd/gameplay.h"
namespace Reevengi {
namespace HD {
struct ItemRecipe {
	uint other = 0, result = 0, limit = 0, flags = 0;
};
struct ItemDefinition {
	uint name = 0, description = 0, flags = 0, examineType = 0;
	uint examineDirection = 0, examineResult = 0, examineMessage = 0;
	Common::Array<ItemRecipe> recipes;
	bool available() const { return name != 0; }
};
struct DoorKeyRule { uint item = 0, lockedMessage = 0, usedMessage = 0; };
struct FileMenuEntry {
	uint collectedBit = 0, group = 0, slot = 0;
};
enum DoorAction { kDoorOpen, kDoorLocked, kDoorUnlock, kDoorConfirmSmallKey };
struct DoorDecision { DoorAction action = kDoorLocked; uint item = 0, message = 0; };
enum EastDoorAction { kEastDoorOrdinary, kEastDoorWarning, kEastDoorBroken, kEastDoorRepair };
// Original r207 event108 (61a150), for the stairwell -> r10a exit only.
EastDoorAction eastDoorAction(uint stage, uint room, uint targetStage, uint targetRoom, const ProgressState &state);
bool recordEastDoorPassage(ProgressState &state);
bool acknowledgeEastDoorRepair(ProgressState &state);
struct ItemRules {
	Common::Array<ItemDefinition> items;
	Common::Array<DoorKeyRule> doorKeys;
	// Original C3C910 groups. Several collection flags share one menu slot.
	Common::Array<FileMenuEntry> fileMenu;
	Common::Array<uint> collectedFiles(const CampaignFlags &flags) const;
	const ItemDefinition *get(uint item) const;
	// Only recovered ordinary two-object transformations; ammo, chemistry and
	// examination scripts have separate handlers and are not guessed here.
	bool combine(Inventory &inventory, uint source, uint target) const;
	bool combineInRoom(ProgressState &state, uint stage, uint room, uint source, uint target, uint &resultItem, uint &messageId, bool &poisonGas) const;
	DoorDecision door(uint key, uint page, const ProgressState &state) const;
	bool unlockDoor(uint key, uint page, ProgressState &state, uint &discardItem) const;
	bool canExamine(uint item, float pitch, float yaw) const;
	bool examine(ProgressState &state, uint slot, uint expectedItem, float pitch, float yaw) const;
};
// Bounded PE32 reader for the installed September-2026 table layout. The caller
// fingerprints the executable before using it. Code is never executed/decoded.
bool decodeItemRules(const Common::Array<byte> &image, ItemRules &rules, Common::String &error);
// Recovered startup profile42e49b..42e52b for the fingerprinted executable.
// The static item129 record is zero; no original startup/code is executed.
bool initializeRuntimeItemRules(ItemRules &rules,Common::String &error);
} // namespace HD
} // namespace Reevengi
#endif
