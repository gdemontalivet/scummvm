/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/items.h"
#include "common/endian.h"
namespace Reevengi {
namespace HD {
EastDoorAction eastDoorAction(uint stage, uint room, uint targetStage, uint targetRoom, const ProgressState &state) {
	if (stage != 2 || room != 7 || targetStage != 1 || targetRoom != 10) return kEastDoorOrdinary;
	if (state.campaign.get(3,69)) return state.campaign.get(1,357) ? kEastDoorOrdinary : kEastDoorRepair;
	return state.campaign.get(1,355) && state.campaign.get(1,356) ? kEastDoorBroken : kEastDoorWarning;
}
bool recordEastDoorPassage(ProgressState &state) {
	if (eastDoorAction(2,7,1,10,state) != kEastDoorWarning) return false;
	// The original increments the flag index, not an independent counter.
	state.campaign.set(1,state.campaign.get(1,355) ? 356 : 355);
	state.campaign.set(4,14);
	return true;
}
bool acknowledgeEastDoorRepair(ProgressState &state) {
	if (eastDoorAction(2,7,1,10,state) != kEastDoorRepair) return false;
	state.campaign.set(1,357);
	state.campaign.set(4,14);
	state.campaign.set(4,240,false); // RoomMes_r207 door02's F command.
	return true;
}
const ItemDefinition *ItemRules::get(uint item) const {
	return item && item < items.size() && items[item].available() ? &items[item] : nullptr;
}
bool initializeRuntimeItemRules(ItemRules &rules,Common::String &error) {
	error="Unsupported runtime item definitions";
	const ItemDefinition *cover=rules.get(32),*score=rules.get(71);
	if (rules.items.size()!=133 || !cover || !score || cover->name!=142 || cover->description!=236 || cover->flags!=0x8000 ||
	    score->name!=233 || score->description!=236 || score->flags!=0x8000 || cover->recipes.size()!=1 ||
	    cover->recipes[0].other!=129 || cover->recipes[0].result!=71 || cover->recipes[0].limit || cover->recipes[0].flags) return false;
	for (uint id = 87; id <= 131; ++id) {
		const ItemDefinition &old = rules.items[id];
		const bool validNames = id == 87
			? ((old.name == 0 && old.description == 0) || (old.name == 268 && old.description == 269))
			: (old.name == 0 && old.description == 0);
		if (!validNames || old.flags || old.examineType || old.examineDirection ||
		    old.examineResult || old.examineMessage || !old.recipes.empty())
			return false;
	}
	struct RuntimeSlot {
		uint id, name, desc, flags, exType, exDir, exRes, exMsg;
	};
	static const RuntimeSlot table[] = {
		{  87, 268, 269, 0x0020,  0, 0,  0,   0 },
		{  88, 270, 271, 0xc000,  0, 0,  0,   0 },
		{  89, 277, 278, 0x0000,  0, 0,  0,   0 },
		{  90, 279, 282, 0x8000,  2, 5,  0, 283 },
		{  91, 284, 285, 0x8000,  2, 5, 51, 288 },
		{  92, 286, 287, 0x8000,  2, 5, 52, 288 },
		{  93, 289, 290, 0xc000,  0, 0,  0,   0 },
		{  94, 289, 290, 0xc000,  0, 0,  0,   0 },
		{  95, 289, 290, 0xc000,  0, 0,  0,   0 },
		{  96, 291, 292, 0x0100,  0, 0,  0,   0 },
		{  97, 294, 295, 0x0000,  0, 0,  0,   0 },
		{  98, 296, 297, 0x8000,  0, 0,  0,   0 },
		{  99, 298, 299, 0x8000, 10, 0,  0,   0 },
		{ 100, 301, 302, 0xc000,  0, 0,  0,   0 },
		{ 101, 303,  28, 0x8000,  2, 2, 33, 305 },
		{ 102, 306, 307, 0x0000,  9, 0,  0,   0 },
		{ 103, 321, 322, 0x8000,  6, 0,  0,   0 },
		{ 104, 328,  28, 0x8000,  2, 2, 34, 330 },
		{ 105, 331,  28, 0x8000,  2, 2, 36, 333 },
		{ 106, 334, 335, 0x8000,  0, 0,  0,   0 },
		{ 107, 336, 337, 0x0000,  0, 0,  0,   0 },
		{ 108, 338,  28, 0x8000,  2, 5,  0, 339 },
		{ 109, 341,  28, 0x8000,  2, 0,  0, 342 },
		{ 110, 343, 344, 0x0001,  1, 0,  0,   0 },
		{ 111, 345, 346, 0x0000,  0, 0,  0,   0 },
		{ 112, 347, 348, 0x0008,  0, 0,  0,   0 },
		{ 113, 349, 350, 0x0008,  0, 0,  0,   0 },
		{ 114, 351, 352, 0x0008,  0, 0,  0,   0 },
		{ 115, 353, 354, 0x0000,  1, 0,  0,   0 },
		{ 116, 355, 358, 0x0000,  1, 6,  0,   0 },
		{ 117, 359, 360, 0x0000,  0, 0,  0,   0 },
		{ 118, 361, 362, 0x0000,  0, 0,  0,   0 },
		{ 119, 363, 366, 0x0000,  1, 0,  0,   0 },
		{ 120, 367, 370, 0x0000,  1, 0,  0,   0 },
		{ 121, 371, 372, 0x0008,  0, 0,  0,   0 },
		{ 122, 373, 374, 0x0000,  0, 0,  0,   0 },
		{ 123, 375, 376, 0x0000,  0, 0,  0,   0 },
		{ 124, 377, 378, 0x0000,  7, 6,  0,   0 },
		{ 125, 379, 382, 0x0000,  1, 0,  0,   0 },
		{ 126, 383, 385, 0x0000,  1, 0,  0,   0 },
		{ 127, 386, 388, 0x0000,  1, 0,  0,   0 },
		{ 128, 389, 391, 0x0000,  1, 0,  0,   0 },
		{ 129, 392, 395, 0x8000,  2, 5,  0, 395 },
		{ 130, 396, 397, 0x8000,  2, 5,  0, 397 },
		{ 131, 398,  28, 0x8000,  2, 2, 41, 400 }
	};
	for (const auto &row : table) {
		ItemDefinition def;
		def.name = row.name; def.description = row.desc; def.flags = row.flags;
		def.examineType = row.exType; def.examineDirection = row.exDir;
		def.examineResult = row.exRes; def.examineMessage = row.exMsg;
		rules.items[row.id] = def;
	}
	static const uint umb87[][4] = {
		{ 81, 80, 0, 4 }, { 82, 88, 0, 0 }, { 83, 80, 0, 8 }, { 84, 80, 0, 4 },
		{ 85, 80, 0, 4 }, { 86, 80, 0, 4 }, { 87, 87, 0, 0 }
	};
	for (const auto &r : umb87) {
		ItemRecipe rec; rec.other = r[0]; rec.result = r[1]; rec.limit = r[2]; rec.flags = r[3];
		rules.items[87].recipes.push_back(rec);
	}
	const auto pushPair = [&](uint item, uint other, uint result) {
		ItemRecipe rec; rec.other = other; rec.result = result;
		rules.items[item].recipes.push_back(rec);
	};
	pushPair(102, 72, 102);
	pushPair(116, 117, 118);
	pushPair(117, 116, 118);
	pushPair(122, 123, 124);
	pushPair(123, 122, 124);
	pushPair(129, 32, 71);
	error.clear();
	return true;
}

DoorDecision ItemRules::door(uint key, uint page, const ProgressState &state) const {
	DoorDecision decision;
	const uint code = key & 0x7f;
	if (!code || (page < CampaignFlags::capacity(4) && state.campaign.get(4,page))) { decision.action = kDoorOpen; return decision; }
	if ((key & 0x80) && state.activePlayerSex() == 2) return decision;
	if (code >= doorKeys.size() || page >= CampaignFlags::capacity(4) || !state.inventory.valid()) return decision;
	decision.message = doorKeys[code].lockedMessage;
	const bool code19Released = state.character == 0 ? state.campaign.get(1,0xda) : state.campaign.get(0,0xc0);
	if (code == 21 || (code == 19 && code19Released)) {
		decision.action = kDoorUnlock; decision.message = doorKeys[code].usedMessage; return decision;
	}
	uint useCode = code;
	if (code == 1) {
		if (state.personalItem == 43 || state.inventory.count(43)) {
			decision.action = kDoorUnlock;
			decision.item = 0;
			decision.message = doorKeys[1].usedMessage;
			return decision;
		}
		if (!state.inventory.count(44)) { decision.message = doorKeys[1].lockedMessage; return decision; }
		useCode = 2;
	}
	const uint item = doorKeys[useCode].item;
	if (!item || item > Inventory::kMaxItem || !state.inventory.count(item)) return decision;
	decision.item = item;
	decision.action = code == 1 ? kDoorConfirmSmallKey : kDoorUnlock;
	if (!state.campaign.get(6,item)) {
		if (useCode >= 3 && useCode <= 6) useCode = 15;
		else if (useCode == 7 || useCode == 8 || useCode == 20) useCode = 16;
		else if (useCode == 9 || useCode == 10) useCode = 17;
	}
	decision.message = doorKeys[useCode].usedMessage;
	return decision;
}

bool ItemRules::unlockDoor(uint key, uint page, ProgressState &state, uint &discardItem) const {
	discardItem = 0; const DoorDecision decision = door(key,page,state);
	if (decision.action != kDoorUnlock && decision.action != kDoorConfirmSmallKey) return false;
	ProgressState next = state;
	if (decision.item) {
		bool found = false;
		for (uint i = 0; i < next.inventory.capacity; ++i) if (next.inventory.slots[i].item == decision.item) {
			InventorySlot &slot = next.inventory.slots[i];
			if (decision.item == 44) { if (!next.inventory.remove(i)) return false; }
			else if (slot.uses > 0 && --slot.uses == 0) discardItem = decision.item;
			found = true; break;
		}
		if (!found) return false;
	}
	if (!next.campaign.set(4,page)) return false;
	state = next; return true;
}

bool ItemRules::combine(Inventory &inventory, uint source, uint target) const {
	if (!inventory.valid() || source >= inventory.capacity || target >= inventory.capacity || source == target) return false;
	const InventorySlot a = inventory.slots[source], b = inventory.slots[target];
	const ItemDefinition *first = get(a.item), *second = get(b.item);
	if (!first || !second || a.quantity != 1 || b.quantity != 1 ||
	    (first->flags & 0x26) || (second->flags & 0x26) || first->examineType == 9 || second->examineType == 9) return false;
	for (uint i = 0; i < first->recipes.size(); ++i) {
		const ItemRecipe &recipe = first->recipes[i];
		if (recipe.other != b.item || recipe.limit || recipe.flags || !get(recipe.result)) continue;
		// Recovered ordinary branch at 0x54decc: clear the source and replace
		// the target. Native non-stackable quantities use one (retail uses zero).
		Inventory next = inventory;
		next.slots[source] = InventorySlot();
		next.slots[target].item = recipe.result; next.slots[target].quantity = 1;
		if (!next.valid()) return false;
		inventory = next;
		return true;
	}
	return false;
}

bool ItemRules::combineInRoom(ProgressState &state, uint stage, uint room, uint source, uint target, uint &resultItem, uint &messageId, bool &poisonGas) const {
	resultItem = 0; messageId = 0; poisonGas = false;
	if (!state.inventory.valid() || source >= state.inventory.capacity || target >= state.inventory.capacity || source == target) return false;
	const InventorySlot a = state.inventory.slots[source], b = state.inventory.slots[target];
	const ItemDefinition *first = get(a.item), *second = get(b.item);
	if (!first || !second) return false;
	// Grenade Launcher (7/8/9) <-> Grenade Rounds (16/19/20) ammo swap (0x54DA40).
	const auto glForAmmo = [](uint ammo) -> uint { return ammo == 16 ? 7 : ammo == 19 ? 8 : ammo == 20 ? 9 : 0; };
	const auto ammoForGl = [](uint gun) -> uint { return gun == 7 ? 16 : gun == 8 ? 19 : gun == 9 ? 20 : 0; };
	const bool aIsGl = a.item >= 7 && a.item <= 9, bIsGl = b.item >= 7 && b.item <= 9;
	if ((aIsGl && glForAmmo(b.item)) || (bIsGl && glForAmmo(a.item))) {
		const uint gunSlot = aIsGl ? source : target, ammoSlot = aIsGl ? target : source;
		const InventorySlot gun = state.inventory.slots[gunSlot], ammo = state.inventory.slots[ammoSlot];
		const uint nextGun = glForAmmo(ammo.item);
		if (gun.item != nextGun) {
			ProgressState next = state;
			const uint loaded = MIN<uint>(255, ammo.quantity);
			const uint remaining = ammo.quantity - loaded;
			if (remaining > 0 && gun.ammunition > 0) return false;
			next.inventory.slots[gunSlot] = InventorySlot();
			next.inventory.slots[gunSlot].item = nextGun;
			next.inventory.slots[gunSlot].quantity = 1;
			next.inventory.slots[gunSlot].ammunition = loaded;
			next.inventory.slots[ammoSlot] = InventorySlot();
			if (gun.ammunition > 0) {
				next.inventory.slots[ammoSlot].item = ammoForGl(gun.item);
				next.inventory.slots[ammoSlot].quantity = gun.ammunition;
			} else if (remaining > 0) {
				next.inventory.slots[ammoSlot].item = ammo.item;
				next.inventory.slots[ammoSlot].quantity = remaining;
			}
			if (next.equippedWeapon == gun.item) next.equippedWeapon = nextGun;
			if (!next.inventory.valid()) return false;
			state = next; resultItem = nextGun; return true;
		}
	}
	// Stack merging for Old Keys (44), Ink Ribbons (68), and same-type ammunition (flags & 4).
	if (a.item == b.item && (a.item == 44 || a.item == 68 || (first->flags & 4))) {
		const uint limit = (a.item == 44 || a.item == 68) ? uint(Inventory::kMaxQuantity) : 255U;
		if (b.quantity >= limit) return false;
		ProgressState next = state;
		const uint total = a.quantity + b.quantity;
		const uint targetQty = MIN<uint>(limit, total), remQty = total - targetQty;
		next.inventory.slots[target].quantity = targetQty;
		if (remQty) next.inventory.slots[source].quantity = remQty;
		else next.inventory.slots[source] = InventorySlot();
		if (!next.inventory.valid()) return false;
		state = next; resultItem = b.item; return true;
	}
	// UMB chemical mixing (0x54DA40, flags & 0x20, items 81..87).
	if ((first->flags & 0x20) && a.quantity == 1 && b.quantity == 1) {
		for (const auto &recipe : first->recipes) {
			if (recipe.other != b.item || !get(recipe.result)) continue;
			if (stage != 4 || room != 9) { messageId = 275; return false; }
			if (recipe.flags & 2) { messageId = 272; return false; }
			if (!get(80)) return false;
			ProgressState next = state;
			next.inventory.slots[target] = InventorySlot();
			next.inventory.slots[target].item = 80;
			next.inventory.slots[target].quantity = 1;
			next.inventory.slots[source] = InventorySlot();
			next.inventory.slots[source].item = recipe.result;
			next.inventory.slots[source].quantity = 1;
			if (!next.inventory.valid()) return false;
			if (recipe.flags & 8) { messageId = 274; poisonGas = true; }
			else if (recipe.flags & 4) { messageId = 273; }
			else { next.campaign.set(3, 39); }
			state = next; resultItem = recipe.result; return true;
		}
		return false;
	}
	// Red Jewelry Box (102) + Red Gemstone (72) -> Broach (26) (0x551590 crest puzzle).
	if (((a.item == 102 && b.item == 72) || (a.item == 72 && b.item == 102)) && a.quantity == 1 && b.quantity == 1 && get(26)) {
		ProgressState next = state;
		next.inventory.slots[source] = InventorySlot();
		next.inventory.slots[target] = InventorySlot();
		next.inventory.slots[target].item = 26;
		next.inventory.slots[target].quantity = 1;
		if (!next.inventory.valid()) return false;
		corpseMilestone(next.corpses, 26);
		state = next; resultItem = 26; return true;
	}
	ProgressState next = state;
	if (!combine(next.inventory, source, target)) return false;
	state = next; resultItem = state.inventory.slots[target].item; return true;
}

bool ItemRules::canExamine(uint item, float pitch, float yaw) const {
	const ItemDefinition *definition=get(item);
	if (!definition || !(fabsf(pitch)<=1000 && fabsf(yaw)<=1000)) return false;
	// Recovered front/back thresholds at 0x551dce/0x551e27. The native
	// two-axis viewer has zero roll; the side test's other basis component is
	// then zero, satisfying the original strict -0.3..0.3 interval.
	if (definition->examineDirection==6) return true;
	const float front=cosf(pitch)*cosf(yaw), tilt=sinf(pitch);
 // Original550ec0 checks the back (direction1) for the three crest buttons.
 if(definition->examineType==5 && (item==56 || item==58 || item==59))return front<-.7f && tilt>-.7f && tilt<.7f;
	if (definition->examineDirection==0) return front>0.7f && tilt>-0.7f && tilt<0.7f;
	if (definition->examineDirection==1) return front<-0.7f && tilt>-0.7f && tilt<0.7f;
 // Source551e84/551f17, including the yaw factor in the top-face basis.
 if(definition->examineDirection==2)return tilt*cosf(yaw)>.800000011920929f;
 if(definition->examineDirection==3)return -tilt*cosf(yaw)>.800000011920929f;
 if(definition->examineDirection==4)return sinf(yaw)>.800000011920929f;
 if(definition->examineDirection==5)return -sinf(yaw)>.800000011920929f;
	return false;
}

bool ItemRules::examine(ProgressState &state, uint slot, uint expectedItem, float pitch, float yaw) const {
	if (!state.inventory.valid() || slot>=state.inventory.capacity || !expectedItem || state.inventory.slots[slot].item!=expectedItem ||
	    !canExamine(expectedItem,pitch,yaw)) return false;
	const ItemDefinition &definition=*get(expectedItem);
	if(definition.examineType==5 && (expectedItem==56 || expectedItem==58 || expectedItem==59)) {
  if(state.inventory.slots[slot].quantity!=1 || state.campaign.get(6,expectedItem))return false;
  return state.campaign.set(6,expectedItem);
 }
	if (definition.examineType==1) { state.campaign.set(6,expectedItem); return true; }
	if (expectedItem==99 && definition.examineType==10 && definition.examineDirection==0 &&
	    !definition.examineResult && !definition.examineMessage) {
		// 0x551240 / 0x55855e opens the Slide Filter box into item 64 and records file 223 (bit 496).
		if (!get(64) || state.inventory.slots[slot].quantity!=1 || state.inventory.slots[slot].uses!=-1) return false;
		ProgressState next=state; next.inventory.slots[slot]=InventorySlot();
		next.inventory.slots[slot].item=64; next.inventory.slots[slot].quantity=1;
		if (!next.inventory.valid() || !next.campaign.set(3,496)) return false;
		corpseMilestone(next.corpses,64); state=next; return true;
	}
	if (expectedItem==22 && definition.examineType==8 && definition.examineDirection==1 &&
	    !definition.examineResult && !definition.examineMessage) {
		// 0x557e90 replaces the selected slot with key 45/count 4.
		// 0x55829d records the Book of Curses file in bank 3 bit 507.
		if (!get(45) || state.inventory.slots[slot].quantity!=1 || state.inventory.slots[slot].uses!=-1 ||
		    state.campaign.get(3,507) || state.inventory.count(45) || state.itemBox.count(45)) return false;
		ProgressState next=state; next.inventory.slots[slot]=InventorySlot();
		next.inventory.slots[slot].item=45; next.inventory.slots[slot].quantity=1; next.inventory.slots[slot].uses=4;
		if (!next.inventory.valid() || !next.campaign.set(3,507)) return false;
		corpseMilestone(next.corpses,45);state=next; return true;
	}
	// Source GUI handler 0x550cd0 is the Collar's directional button
	// confirmation; 0x551fc0 publishes its table-defined result (Coin).
	const bool collar=expectedItem==24 && definition.examineType==4 && definition.examineDirection==0 &&
		definition.examineResult==23 && definition.examineMessage==124;
	if ((!collar && definition.examineType!=2) || !definition.examineResult || !get(definition.examineResult) ||
	    !definition.examineMessage || state.inventory.slots[slot].quantity!=1 || state.inventory.slots[slot].uses!=-1) return false;
	Inventory next=state.inventory;
	next.slots[slot]=InventorySlot(); next.slots[slot].item=definition.examineResult; next.slots[slot].quantity=1;
	if (trackedKey(definition.examineResult)) next.slots[slot].uses=1;
	if (!next.valid()) return false;
	state.inventory=next;corpseMilestone(state.corpses,definition.examineResult);
	return true;
}

Common::Array<uint> ItemRules::collectedFiles(const CampaignFlags &flags) const {
	Common::Array<uint> result;
	for (uint group = 0; group < 4; ++group) for (uint slot = 0; slot < 5; ++slot) {
		bool collected = false;
		for (const auto &entry : fileMenu)
			if (entry.group == group && entry.slot == slot && flags.get(3,entry.collectedBit)) collected = true;
		if (!collected) continue;
		uint id = group*5+slot; // 556BFA / 556FAA.
		// Actual file GUI54A4FF variants, in source priority order.
		if (id == 13) id = flags.get(3,497) ? 23 : flags.get(3,496) ? 24 : 29;
		else if (id == 8 && flags.get(3,490)) id = 28;
		result.push_back(id);
	}
	return result;
}

bool decodeItemRules(const Common::Array<byte> &image, ItemRules &rules, Common::String &error) {
	rules = ItemRules(); error = "Invalid or unsupported PE32 item definitions";
	if (image.size() < 64 || image.size() > 32*1024*1024 || READ_LE_UINT16(image.data()) != 0x5a4d) return false;
	const uint32 pe = READ_LE_UINT32(image.data()+60);
	if (uint64(pe)+24 > image.size() || READ_LE_UINT32(image.data()+pe) != 0x4550 || READ_LE_UINT16(image.data()+pe+4) != 0x14c) return false;
	const uint count = READ_LE_UINT16(image.data()+pe+6), optional = READ_LE_UINT16(image.data()+pe+20);
	const uint64 table = uint64(pe)+24+optional;
	if (!count || count > 16 || optional < 60 || table+count*40 > image.size() ||
	    READ_LE_UINT16(image.data()+pe+24) != 0x10b || READ_LE_UINT32(image.data()+pe+52) != 0x400000) return false;
	struct Section { uint32 rva, bytes, raw; };
	Common::Array<Section> sections;
	for (uint i = 0; i < count; ++i) {
		const byte *s = image.data()+table+i*40;
		Section part; part.rva = READ_LE_UINT32(s+12); part.bytes = READ_LE_UINT32(s+16); part.raw = READ_LE_UINT32(s+20);
		if (!part.bytes) continue;
		if (part.raw < table+count*40 || uint64(part.raw)+part.bytes > image.size() || uint64(part.rva)+part.bytes > 0x100000000ULL) return false;
		for (uint j = 0; j < sections.size(); ++j)
			if (uint64(part.rva) < uint64(sections[j].rva)+sections[j].bytes && uint64(sections[j].rva) < uint64(part.rva)+part.bytes) return false;
		sections.push_back(part);
	}
	const auto address = [&](uint32 va, uint size) -> const byte * {
		if (va < 0x400000) return nullptr;
		const uint32 rva = va-0x400000;
		for (uint i = 0; i < sections.size(); ++i) {
			const Section &s = sections[i];
			if (rva >= s.rva && uint64(rva)+size <= uint64(s.rva)+s.bytes) return image.data()+s.raw+(rva-s.rva);
		}
		return nullptr;
	};
	ItemRules parsed; parsed.items.resize(Inventory::kMaxItem+1);
	for (uint item = 0; item <= Inventory::kMaxItem; ++item) {
		const byte *record = address(0xcc11d0+item*144,144);
		if (!record) return false;
		ItemDefinition &definition = parsed.items[item];
		definition.name = READ_LE_UINT32(record); definition.description = READ_LE_UINT32(record+4);
		definition.flags = READ_LE_UINT32(record+80); definition.examineType = READ_LE_UINT32(record+92);
		definition.examineDirection = READ_LE_UINT32(record+96); definition.examineResult = READ_LE_UINT32(record+100);
		definition.examineMessage = READ_LE_UINT32(record+104);
		if ((definition.examineType == 1 || definition.examineType == 2 || definition.examineType == 4) &&
		    (definition.examineDirection > 6 || definition.examineResult > Inventory::kMaxItem || definition.examineMessage >= 4096)) return false;
		const uint recipes = READ_LE_UINT32(record+84), pointer = READ_LE_UINT32(record+88);
		if (definition.name >= 4096 || definition.description >= 4096 || recipes > 32 || bool(recipes) != bool(pointer)) return false;
		if (!recipes) continue;
		const byte *entries = address(pointer,recipes*16);
		if (!entries || !definition.available()) return false;
		for (uint i = 0; i < recipes; ++i) {
			const byte *r = entries+i*16;
			ItemRecipe recipe; recipe.other = READ_LE_UINT32(r); recipe.result = READ_LE_UINT32(r+4);
			recipe.limit = READ_LE_UINT32(r+8); recipe.flags = READ_LE_UINT32(r+12);
			if (!recipe.other || recipe.other > Inventory::kMaxItem || !recipe.result || recipe.result > Inventory::kMaxItem || recipe.limit > Inventory::kMaxQuantity || recipe.flags > 0xffff) return false;
			for (uint j = 0; j < definition.recipes.size(); ++j) if (definition.recipes[j].other == recipe.other) return false;
			definition.recipes.push_back(recipe);
		}
	}
	const byte *keyItems = address(0xc2ff20,23*4), *locked = address(0xc23330,23*4), *used = address(0xc23390,23*4);
	if (!keyItems || !locked || !used) return false;
	for (uint i = 0; i < 23; ++i) {
		DoorKeyRule rule; rule.item = READ_LE_UINT32(keyItems+i*4);
		rule.lockedMessage = READ_LE_UINT32(locked+i*4); rule.usedMessage = READ_LE_UINT32(used+i*4);
		if ((rule.item > Inventory::kMaxItem && rule.item != 0xffffffffU) || rule.lockedMessage >= 4096 || rule.usedMessage >= 4096) return false;
		parsed.doorKeys.push_back(rule);
	}
	const byte *fileGroups = address(0xc3c910,4*8);
	if (!fileGroups) return false;
	for (uint group = 0; group < 4; ++group) {
		const uint count = READ_LE_UINT32(fileGroups+group*8+4);
		if (!count || count > 16) return false;
		const byte *rows = address(READ_LE_UINT32(fileGroups+group*8),count*16);
		if (!rows) return false;
		bool slots[5] = {};
		for (uint i = 0; i < count; ++i) {
			FileMenuEntry entry; entry.group = group;
			entry.collectedBit = READ_LE_UINT32(rows+i*16); entry.slot = READ_LE_UINT32(rows+i*16+4);
			if (entry.collectedBit >= CampaignFlags::capacity(3) || entry.slot >= 5 ||
			    READ_LE_UINT32(rows+i*16+8) != 11+group*5+entry.slot ||
			    READ_LE_UINT32(rows+i*16+12) != 35+group*5+entry.slot) return false;
			for (const auto &prior : parsed.fileMenu) if (prior.collectedBit == entry.collectedBit) return false;
			slots[entry.slot] = true; parsed.fileMenu.push_back(entry);
		}
		for (bool present : slots) if (!present) return false;
	}
	rules = parsed; error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi
