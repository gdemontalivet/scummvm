/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/fuelrefill.h"
#include "common/crc.h"
#include "common/endian.h"

namespace Reevengi {
namespace HD {

static bool stringAt(const Common::Array<byte> &data, uint start, uint end, Common::String &out) {
	if (start >= end || end > data.size()) return false;
	const byte *p = data.data() + start;
	const byte *nul = (const byte *)memchr(p, 0, end - start);
	if (!nul) return false;
	out = Common::String((const char *)p, (const char *)nul);
	return true;
}

bool decodeMessages(const Common::Array<byte> &data, Common::Array<GameMessage> &messages, Common::String &error) {
	messages.clear(); error = "Unsupported or malformed English GMD message table";
	if (data.size() < 40 || data.size() > 1024 * 1024 || READ_BE_UINT32(data.data()) != MKTAG('G','M','D',0) ||
	    READ_LE_UINT32(data.data() + 4) != 0x10302 || READ_LE_UINT32(data.data() + 8) != 1) return false;
	const uint count = READ_LE_UINT32(data.data() + 20), strings = READ_LE_UINT32(data.data() + 24);
	const uint labelBytes = READ_LE_UINT32(data.data() + 28), textBytes = READ_LE_UINT32(data.data() + 32);
	const uint nameLength = READ_LE_UINT32(data.data() + 36);
	if (!count || count > 4096 || strings != count || nameLength > 128) return false;
	const uint table = 41 + nameLength;
	const uint64 labels = uint64(table) + count * 20 + 1024, text = labels + labelBytes;
	if (text + textBytes != data.size() || table > data.size() || data[table - 1] != 0) return false;
	Common::Array<Common::String> values;
	uint cursor = text;
	for (uint i = 0; i < strings; ++i) {
		Common::String value;
		if (!stringAt(data, cursor, data.size(), value) || value.size() > 16384) return false;
		values.push_back(value); cursor += value.size() + 1;
	}
	if (cursor != data.size()) return false;
	Common::Array<GameMessage> result;
	Common::Array<bool> used; used.resize(count); for (uint i = 0; i < count; ++i) used[i] = false;
	for (uint i = 0; i < count; ++i) {
		const byte *entry = data.data() + table + i * 20;
		const uint id = READ_LE_UINT32(entry), offset = READ_LE_UINT32(entry + 12);
		GameMessage message;
		if (id >= count || used[id] || offset >= labelBytes || !stringAt(data, labels + offset, text, message.label) || message.label.empty()) return false;
		for (uint j = 0; j < result.size(); ++j) if (result[j].label == message.label) return false;
		used[id] = true; message.id = id; message.text = values[id]; result.push_back(message);
	}
	messages = result; error.clear(); return true;
}

const GameMessage *findMessage(const Common::Array<GameMessage> &messages, const char *label) {
	for (uint i = 0; i < messages.size(); ++i) if (messages[i].label == label) return &messages[i];
	return nullptr;
}

const GameMessage *findMessageById(const Common::Array<GameMessage> &messages, uint id) {
	for (uint i = 0; i < messages.size(); ++i) if (messages[i].id == id) return &messages[i];
	return nullptr;
}

bool messagePages(const Common::String &text, Common::Array<Common::String> &pages, bool choice) {
	pages.clear(); Common::Array<Common::String> result; Common::String page;
	bool foundChoice = false;
	for (uint i = 0; i < text.size(); ++i) {
		if (text[i] == '<') {
			uint end = i + 1; while (end < text.size() && text[end] != '>') ++end;
			if (end == text.size()) return false;
			const Common::String tag(text.c_str() + i + 1, text.c_str() + end);
			if (tag == "PAGE") { page.trim(); if (!page.empty()) result.push_back(page); page.clear(); }
			else if (tag == "YN") {
				if (!choice || foundChoice) return false;
				for (uint tail = end+1; tail < text.size(); ++tail)
					if (text[tail] != ' ' && text[tail] != '\r' && text[tail] != '\n' && text[tail] != '\t') return false;
				foundChoice = true;
			} else if (tag.hasPrefix("COL ")) {
				if (tag.size() != 12) return false;
				for (uint c = 4; c < tag.size(); ++c)
					if (!((tag[c] >= '0' && tag[c] <= '9') || (tag[c] >= 'A' && tag[c] <= 'F') || (tag[c] >= 'a' && tag[c] <= 'f'))) return false;
			}
			else if (tag != "OC" && tag != "CNTR" && tag != "/CNTR" && !tag.hasPrefix("CUT ") && !tag.hasPrefix("F ")) return false;
			i = end;
		} else if (text[i] != '\r') page += text[i];
	}
	page.trim(); if (!page.empty()) result.push_back(page);
	if (result.empty() || (choice && !foundChoice)) return false;
	pages = result; return true;
}

Common::String examinationLabel(uint stage, uint room, uint number) {
	if (stage==2 && room==0x17 && number>=3 && number<=5) return Common::String::format("mes%02u",number);
	if (stage != 1) return Common::String();
	if (room == 5) {
		static const char *const labels[] = {"emblem","picture","clock","jar","table","","blood"};
		return number < ARRAYSIZE(labels) ? labels[number] : "";
	}
	if (room == 6 && number <= 5) return Common::String::format("m%u",number);
	if (room == 7 && number <= 6) return Common::String::format("mes%02u",number);
	return Common::String();
}

Common::String itemMessageLabel(uint item, uint part) {
	if (!item || item > Inventory::kMaxItem || part > 1) return Common::String();
	// Fallback labels; the original item definition IDs are authoritative.
	if (item == 2) return part ? "item0021" : "item0010";
	return Common::String::format("item%03u%u",item,part);
}

bool doorMessageText(const Common::String &text, Common::String &plain) {
	Common::String result;
	for (uint i = 0; i < text.size(); ++i) {
		if (i+4 <= text.size() && text.substr(i,4) == "<SE ") {
			uint end = i; while (end < text.size() && text[end] != '>') ++end;
			if (end == text.size()) return false;
			const Common::String command = text.substr(i,end-i+1);
			if (command != "<SE 1 0x25>" && command != "<SE 1 0x26>" && command != "<SE 1 0x29>") return false;
			i = end;
		} else result += text[i];
	}
	plain = result; return true;
}

bool trackedKey(uint item) {
	return (item >= 45 && item <= 50) || item == 54 || item == 55 || item == 62 || item == 63 || item == 110 || item == 30;
}

void ProgressState::startChris(uint difficulty) {
	*this = ProgressState();
	supplyDifficulty=difficulty;
	inventory.add(2); // Survival knife; lighter stays outside the six bag slots.
	// Common new-game initialization, 0x48c591 -> 0x4f2490. The
	// whistle gate is present before any encounter, not earned by a pickup.
	campaign.set(1,111);
	for (uint bit:{65U,80U,82U,83U}) campaign.set(4,bit);
}

void ProgressState::startJill(uint difficulty) {
	startChris(difficulty);character=1;health=maxHealth=960;personalItem=0;
	inventory=Inventory();inventory.capacity=8;
	inventory.addHandgun(15);inventory.add(1);equippedWeapon=3;
}

bool ProgressState::initializeStartingStorage() {
	if(startingStorageInitialized)return true;
	if(supplyDifficulty>3 || !itemBox.valid())return false;
	// Original4ee840: ordinary Chris/Jill box starts with item33 x1;
	// Easy/VeryEasy add17 x15 and68 x3, Normal adds68 x3, Hard neither.
	// Lazy initialization also repairs saves made before these gifts existed.
	ItemBox next=itemBox;
	const uint items[]={33,17,68},quantities[]={1,15,3};
	for(uint entry=0;entry<3;++entry){
		if((entry==1 && supplyDifficulty!=0 && supplyDifficulty!=3) || (entry==2 && supplyDifficulty==2))continue;
		uint slot=0;while(slot<ItemBox::kSlots && next.slots[slot].item)++slot;
		if(slot==ItemBox::kSlots)return false;
		next.slots[slot].item=items[entry];next.slots[slot].quantity=quantities[entry];
	}
	itemBox=next;startingStorageInitialized=true;return true;
}

bool ProgressState::equipWeapon(uint item) {
	if (!inventory.valid() || (item && (item > 15 || !inventory.count(item)))) return false;
	equippedWeapon = item; return true;
}
bool validSlotAmmunition(const InventorySlot &slot) {
	return !slot.ammunition || (slot.quantity==1 && firearmItem(slot.item) && slot.ammunition<=firearmCapacity(slot.item));
}
bool Inventory::addHandgun(uint rounds) {
	if (!valid() || rounds>15 || count(3)) return false;
	for (uint i=0;i<capacity;++i) if (!slots[i].item) {
		slots[i].item=3; slots[i].quantity=1; slots[i].ammunition=rounds; return true;
	}
	return false;
}
bool Inventory::reloadHandgun(uint gunSlot, int ammunitionSlot) {
	return valid() && gunSlot<capacity && slots[gunSlot].item==3 && reloadFirearm(gunSlot,ammunitionSlot);
}
bool Inventory::reloadFirearm(uint gunSlot, int ammunitionSlot) {
	if(!valid() || gunSlot>=capacity)return false;
	const uint item=slots[gunSlot].item, limit=firearmCapacity(item), ammo=firearmAmmunition(item);
	if (!firearmItem(item) || slots[gunSlot].quantity!=1 ||
	    slots[gunSlot].ammunition>=limit || ammunitionSlot<-1 || ammunitionSlot>=int(capacity)) return false;
	Inventory next=*this; uint loaded=0;
	for (uint i=0;i<capacity && next.slots[gunSlot].ammunition<limit;++i) {
		if ((ammunitionSlot>=0 && uint(ammunitionSlot)!=i) || next.slots[i].item!=ammo) continue;
		const uint count=MIN<uint>(limit-next.slots[gunSlot].ammunition,next.slots[i].quantity);
		if (!next.remove(i,count)) return false;
		next.slots[gunSlot].ammunition+=count; loaded+=count;
	}
	if (!loaded) return false;
	*this=next; return true;
}
uint ProgressState::handgunRounds() const { return firearmRounds(3); }
uint ProgressState::firearmRounds(uint item) const {
	if(!firearmItem(item))return 0;
	for(uint i=0;i<inventory.capacity && i<Inventory::kMaxSlots;++i)if(inventory.slots[i].item==item)return inventory.slots[i].ammunition;
	return 0;
}
bool ProgressState::fireHandgun() { return equippedWeapon==3 && fireFirearm(); }
bool ProgressState::fireFirearm() {
	if(!firearmItem(equippedWeapon) || !inventory.valid())return false;
	for(uint i=0;i<inventory.capacity;++i)if(inventory.slots[i].item==equippedWeapon && inventory.slots[i].ammunition){
		--inventory.slots[i].ammunition;return true;
	}
	return false;
}
bool ProgressState::reloadHandgun() { return equippedWeapon==3 && reloadFirearm(); }
bool ProgressState::reloadFirearm() {
	if(!firearmItem(equippedWeapon) || !inventory.valid())return false;
	for(uint i=0;i<inventory.capacity;++i)if(inventory.slots[i].item==equippedWeapon)return inventory.reloadFirearm(i);
	return false;
}

bool Inventory::valid() const {
	if (!capacity || capacity > kMaxSlots) return false;
	for (uint i = 0; i < kMaxSlots; ++i) {
		const InventorySlot &slot = slots[i];
		if (!validSlotAmmunition(slot) || slot.item > kMaxItem || slot.quantity > kMaxQuantity || slot.uses < -1 || slot.uses > kMaxQuantity ||
		    (slot.uses != -1 && (!trackedKey(slot.item) || slot.quantity != 1)) || bool(slot.item) != bool(slot.quantity) ||
		    (i >= capacity && slot.item)) return false;
	}
	return true;
}

uint Inventory::count(uint item) const {
	if (!item || item > kMaxItem || !valid()) return 0;
	uint total = 0;
	for (uint i = 0; i < capacity; ++i) if (slots[i].item == item) total += slots[i].quantity;
	return total;
}

bool Inventory::add(uint item, uint quantity, uint stackLimit) {
	if (!valid() || !item || item > kMaxItem || !quantity || quantity > kMaxSlots*kMaxQuantity || !stackLimit || stackLimit > kMaxQuantity) return false;
	Inventory candidate = *this;
	for (uint pass = 0; pass < 2; ++pass) for (uint i = 0; i < capacity && quantity; ++i) {
		InventorySlot &slot = candidate.slots[i];
		if ((!pass && slot.item != item) || (pass && slot.item) || slot.quantity >= stackLimit) continue;
		const uint take = MIN<uint>(quantity,stackLimit-slot.quantity);
		slot.item = item; slot.quantity += take; quantity -= take;
	}
	if (quantity) return false;
	*this = candidate; return true;
}

bool Inventory::remove(uint index, uint quantity) {
	if (!valid() || index >= capacity || !quantity || quantity > slots[index].quantity) return false;
	slots[index].quantity -= quantity;
	if (!slots[index].quantity) slots[index] = InventorySlot();
	return true;
}

void Inventory::compact(uint *mapping) {
	if(!valid())return;
	uint next=0;
	for(uint old=0;old<capacity;++old){
		if(!slots[old].item){if(mapping)mapping[old]=capacity;continue;}
		if(mapping)mapping[old]=next;
		if(next!=old)slots[next]=slots[old];
		++next;
	}
	for(uint i=next;i<capacity;++i)slots[i]=InventorySlot();
}
void ItemBox::compact() {
	if(!valid())return;
	uint next=0;for(uint old=0;old<kSlots;++old)if(slots[old].item)slots[next++]=slots[old];
	for(uint i=next;i<kSlots;++i)slots[i]=InventorySlot();
}

bool Inventory::addKey(uint item, uint uses) {
	if (!valid() || !trackedKey(item) || !uses || uses > kMaxQuantity) return false;
	for (uint i = 0; i < capacity; ++i) if (!slots[i].item) {
		slots[i].item = item; slots[i].quantity = 1; slots[i].uses = uses; return true;
	}
	return false;
}

bool ItemBox::valid() const {
	for (uint i = 0; i < kSlots; ++i) {
		const InventorySlot &s = slots[i];
		if (!validSlotAmmunition(s) || s.item > Inventory::kMaxItem || s.quantity > Inventory::kMaxQuantity || bool(s.item) != bool(s.quantity) ||
		    s.uses < -1 || s.uses > Inventory::kMaxQuantity || (s.uses != -1 && (!trackedKey(s.item) || s.quantity != 1))) return false;
	}
	return true;
}
uint ItemBox::count(uint item) const {
	uint result = 0;
	if (item) for (uint i = 0; i < kSlots; ++i) if (slots[i].item == item) result += slots[i].quantity;
	return result;
}
// Only the recovered Old Key/Ink Ribbon stack rules are merged. Other slots
// move intact, retaining quantities and permanent-key use metadata.
static bool transferSlot(InventorySlot &source, InventorySlot *target, uint count) {
	if (!source.item) return false;
	if (source.item == 44 || source.item == 68) for (uint i = 0; i < count; ++i) {
		if (target[i].item == source.item && target[i].quantity + source.quantity <= Inventory::kMaxQuantity) {
			target[i].quantity += source.quantity; source = InventorySlot(); return true;
		}
	}
	for (uint i = 0; i < count; ++i) if (!target[i].item) { target[i] = source; source = InventorySlot(); return true; }
	return false;
}
bool ProgressState::storeItem(uint index) {
	if (!inventory.valid() || !itemBox.valid() || index >= inventory.capacity) return false;
	const uint item = inventory.slots[index].item;
	if (!transferSlot(inventory.slots[index],itemBox.slots,ItemBox::kSlots)) return false;
	if (equippedWeapon == item && !inventory.count(item)) equippedWeapon = 0;
	return true;
}
bool ProgressState::retrieveItem(uint index) {
	return inventory.valid() && itemBox.valid() && index < ItemBox::kSlots &&
		transferSlot(itemBox.slots[index],inventory.slots,inventory.capacity);
}

bool ProgressState::takeEmblem() {
	if (!canTakeEmblem() || hasEmblem() || !inventory.add(69)) return false;
	campaign.set(3,0x84);
	flags = (flags | kEmblemTaken) & ~uint32(kEmblemPlaced); return true;
}

bool ProgressState::placeEmblem() {
	if (campaign.get(1,64) || !(flags & kEmblemTaken) || (flags & kEmblemPlaced) || inventory.count(69) != 1) return false;
	for (uint i = 0; i < inventory.capacity; ++i) if (inventory.slots[i].item == 69) {
		if (!inventory.remove(i)) return false;
		campaign.set(3,0x84,false);
		flags |= kEmblemPlaced; return true;
	}
	return false;
}

uint CampaignFlags::capacity(uint bank) {
	static const uint bits[] = {256,512,1024,512,256,256,256,256};
	return bank < ARRAYSIZE(bits) ? bits[bank] : 0;
}

bool CampaignFlags::get(uint bank, uint bit) const {
	if (bit >= capacity(bank)) return false;
	uint word = bit/32;
	for (uint b = 0; b < bank; ++b) word += capacity(b)/32;
	return (words[word] & (uint32(1) << (bit%32))) != 0;
}

bool CampaignFlags::set(uint bank, uint bit, bool value) {
	if (bit >= capacity(bank)) return false;
	uint word = bit/32;
	for (uint b = 0; b < bank; ++b) word += capacity(b)/32;
	const uint32 mask = uint32(1) << (bit%32);
	if (value) words[word] |= mask; else words[word] &= ~mask;
	return true;
}

bool ProgressState::collectPickup(uint item, uint quantity, uint collectedBit, uint stackLimit) {
	if (item == 69 || collectedBit == 0x84 || collectedBit >= CampaignFlags::capacity(3) || campaign.get(3,collectedBit)) return false;
	// The original item-96 tail (0x551962) attaches file 204 / bit 510.
	if (item==96 && (quantity!=1 || collectedBit!=124 || stackLimit!=1)) return false;
	if(item==73 && (quantity!=1 || collectedBit!=130 || !campaign.get(1,69)))return false;
	if(item==47 && (quantity!=1 || collectedBit!=131 || !campaign.get(1,77)))return false;
	// r407 4c1520 creates one use of the 001 Key, collected at bank3/366.
	if(item==49 && (quantity!=1 || collectedBit!=366 || stackLimit!=1))return false;
	if(item==110 && (quantity!=1 || collectedBit!=340 || stackLimit!=1 || !campaign.get(1,166)))return false;
	if(item==121){if(character!=1 || quantity!=1 || defensiveBatteries>=255)return false;++defensiveBatteries;campaign.set(3,collectedBit);return true;}
	if(item==112){if(quantity!=1 || defensiveDaggers>=255)return false;++defensiveDaggers;campaign.set(3,collectedBit);return true;}
	Inventory next = inventory;
	if(item==27){
		// 4ac7e0 ->481c80(27,0,68,0,0x11,0x13): quantity is fuel,
		// not object ownership. Keep the empty canteen in a real bag slot.
		if(quantity || collectedBit!=68 || inventory.count(27) || itemBox.count(27) || !next.add(27))return false;
	}else if(item==3){
		if(!next.addHandgun(quantity))return false;
	}else if(firearmItem(item)){
		if(quantity>firearmCapacity(item) || stackLimit!=1)return false;
		bool placed=false;
		for(uint i=0;i<next.capacity;++i)if(!next.slots[i].item){
			next.slots[i].item=item;next.slots[i].quantity=1;next.slots[i].ammunition=quantity;placed=true;break;
		}
		if(!placed || !next.valid())return false;
	}else if(trackedKey(item)){
		if(stackLimit!=1 || !next.addKey(item,quantity))return false;
	}else if(!next.add(item,quantity,stackLimit)) return false;
	inventory = next; campaign.set(3,collectedBit);corpseMilestone(corpses,item);
	if (item==96) campaign.set(3,510);
	if (item==4) campaign.set(3,491);
	if (item==21) campaign.set(3,493);
	return true;
}

bool ProgressState::useInkRibbon() {
	if (!inventory.valid() || saveCount > 99) return false;
	for (uint i = 0; i < inventory.capacity; ++i) {
		if (inventory.slots[i].item != 68) continue;
		if (!inventory.remove(i)) return false;
		saveCount = MIN(saveCount+1,99U); return true;
	}
	return false;
}

static bool validCollarDrop(const CollarDrop &drop) {
	if (!drop.present) return !drop.stage && !drop.room && drop.position==Math::Vector3d() && drop.yaw==0;
	return drop.stage==2 && drop.room==3 && fabsf(drop.position.x())<100000 && fabsf(drop.position.y())<100000 &&
		fabsf(drop.position.z())<100000 && fabsf(drop.yaw)<100000;
}
static bool validRescuePlayer(const ProgressState&s) {
 const auto&r=s.rescuePlayer;if(!(s.rescueClock>=0&&s.rescueClock<=7200))return false;
 if(!r.active){
  if(r.health||r.maxHealth||r.poisonFlags||r.personalItem||r.equippedWeapon||r.defensiveDaggers||r.defensiveBatteries||r.handgunCriticalCounter||r.shotgunHeadCounter||r.fuelCanteenCharges||r.inventory.capacity!=6)return false;
  for(const auto&slot:r.inventory.slots)if(slot.item||slot.quantity||slot.ammunition||slot.uses!=-1)return false;
  return true;
 }
 return !s.character&&s.campaign.get(1,41)&&s.campaign.get(0,98)&&!s.campaign.get(0,99)&&r.inventory.valid()&&r.health>0&&r.health<=1400&&r.maxHealth==1400&&(r.poisonFlags&4)&&!(r.poisonFlags&~5U)&&r.personalItem==77&&(!r.equippedWeapon||(r.equippedWeapon<=15&&r.inventory.count(r.equippedWeapon)))&&r.defensiveDaggers<=255&&!r.defensiveBatteries&&r.handgunCriticalCounter<=255&&r.shotgunHeadCounter<=31&&r.fuelCanteenCharges<=2;
}
static bool validProgress(const ProgressState &s) {
 if(!validCorpseManager(s.corpses)||!validRescuePlayer(s))return false;
 for(const auto &r:s.corpses.records)if(!s.campaign.get(2,r.id) || ((s.zombieBurned(r.id) || s.zombieHeadDestroyed(r.id)) && r.deadline))return false;
	uint fuelCapacity=0;if(!initialFuelSupply(s.supplyDifficulty,fuelCapacity))return false;
	for(byte taken:s.fuelTaken)if(taken>fuelCapacity)return false;
	if(s.fuelCanteenCharges>2 || (s.fuelCanteenCharges && s.inventory.count(27)+s.itemBox.count(27)+(s.rescuePlayer.active?s.rescuePlayer.inventory.count(27):0)!=1) || s.defensiveDaggers>255 || s.defensiveBatteries>255 || (!s.character && s.defensiveBatteries) || s.handgunCriticalCounter>255 || s.shotgunRackRounds>6 || s.shotgunHeadCounter>31)return false;
	for(uint id=0;id<1024;++id)if(s.zombieHeadDestroyed(id) && !s.campaign.get(2,id))return false;
	for(uint id=0;id<1024;++id)if(s.zombieBurned(id) && !s.campaign.get(2,id))return false;
	const bool taken = (s.flags & kEmblemTaken) != 0, placed = (s.flags & kEmblemPlaced) != 0;
	// Wood Emblem may be left in the original piano-room indentation.
	const uint pianoWood=s.campaign.get(1,75) && s.campaign.get(3,135) && !s.campaign.get(3,134) ? 1 : 0;
	const OpeningZombieMemory &z=s.openingZombie;
	const bool validZombie=z.present ? s.campaign.get(1,3) && z.maxHealth>0 && z.maxHealth<=10000 && z.health<=z.maxHealth &&
		fabsf(z.position.x())<100000 && fabsf(z.position.y())<100000 && fabsf(z.position.z())<100000 && fabsf(z.yaw)<100000 :
		!z.health && !z.maxHealth && z.position==Math::Vector3d() && z.yaw==0;
	return s.supplyDifficulty<=3 && validZombie && validCollarDrop(s.collarDrop) && s.richardClock>=0 && s.richardClock<=7200 && !(s.poisonFlags&~5U) && s.poisonClock>=0 && s.poisonClock<1e30f && s.validPlayerHealth() && s.saveCount <= 99 && s.personalItem == (s.character ? (s.personalItem == 43 ? 43U : 0U) : 77U) && (!s.equippedWeapon || (s.equippedWeapon <= 15 && s.inventory.count(s.equippedWeapon))) &&
		s.inventory.valid() && s.itemBox.valid() && (!placed || taken) && s.inventory.count(69)+s.itemBox.count(69)+(s.rescuePlayer.active?s.rescuePlayer.inventory.count(69):0)+pianoWood == uint(taken && !placed) &&
		s.campaign.get(3,0x84) == (taken && !placed) &&
		!(s.flags & ~uint32(kPictureExamined | kEmblemTaken | kEmblemPlaced)) && s.stage >= 1 && s.stage <= 9 && s.room <= 255 && s.camera < 256 &&
		s.position.x() >= -100000 && s.position.x() <= 100000 && s.position.y() >= -100000 && s.position.y() <= 100000 &&
		s.position.z() >= -100000 && s.position.z() <= 100000 && s.yaw >= -100000 && s.yaw <= 100000;
}

bool encodeProgress(const ProgressState &state, Common::Array<byte> &data, Common::String &error) {
	data.clear(); error = "Invalid native progress state";
	if (!validProgress(state)) return false;
	data.resize(kProgressSaveSize); memset(data.data(), 0, data.size()); byte *p = data.data();
	memcpy(p,"ORHD",4); WRITE_LE_UINT16(p + 4,kProgressSaveVersion); WRITE_LE_UINT16(p + 6,kProgressSaveSize);
	WRITE_LE_UINT32(p + 8,state.sequence); WRITE_LE_UINT32(p + 12,state.flags);
	WRITE_LE_UINT16(p + 16,state.stage); WRITE_LE_UINT16(p + 18,state.room); WRITE_LE_UINT16(p + 20,state.camera);
	WRITE_LE_FLOAT32(p + 24,state.position.x()); WRITE_LE_FLOAT32(p + 28,state.position.y()); WRITE_LE_FLOAT32(p + 32,state.position.z());
	WRITE_LE_FLOAT32(p + 36,state.yaw);
	p[40] = state.inventory.capacity;
	p[41] = state.supplyDifficulty;
	p[42] = state.startingStorageInitialized;
	p[43] = state.fuelCanteenCharges;
	for (uint i = 0; i < Inventory::kMaxSlots; ++i) {
		WRITE_LE_UINT16(p + 44 + i*4,state.inventory.slots[i].item);
		WRITE_LE_UINT16(p + 46 + i*4,state.inventory.slots[i].quantity);
	}
	WRITE_LE_UINT16(p + 76,state.personalItem); WRITE_LE_UINT16(p + 78,state.equippedWeapon);
	for (uint i = 0; i < CampaignFlags::kWords; ++i) WRITE_LE_UINT32(p + 80 + i*4,state.campaign.words[i]);
	WRITE_LE_UINT32(p + 496,state.saveCount);
	for (uint i = 0; i < Inventory::kMaxSlots; ++i) WRITE_LE_UINT16(p + 500 + i*2,uint16(state.inventory.slots[i].uses));
	for (uint i = 0; i < ItemBox::kSlots; ++i) {
		WRITE_LE_UINT16(p+516+i*6,state.itemBox.slots[i].item);
		WRITE_LE_UINT16(p+518+i*6,state.itemBox.slots[i].quantity);
		WRITE_LE_UINT16(p+520+i*6,uint16(state.itemBox.slots[i].uses));
	}
	WRITE_LE_UINT16(p+2052,state.health); WRITE_LE_UINT16(p+2054,state.maxHealth);
	for (uint i=0;i<Inventory::kMaxSlots;++i) WRITE_LE_UINT16(p+2056+i*2,state.inventory.slots[i].ammunition);
	for (uint i=0;i<ItemBox::kSlots;++i) WRITE_LE_UINT16(p+2072+i*2,state.itemBox.slots[i].ammunition);
	WRITE_LE_UINT32(p+2584,state.poisonFlags);
	WRITE_LE_UINT32(p+2588,state.collarDrop.present); WRITE_LE_UINT32(p+2592,state.collarDrop.stage); WRITE_LE_UINT32(p+2596,state.collarDrop.room);
	WRITE_LE_FLOAT32(p+2600,state.collarDrop.position.x()); WRITE_LE_FLOAT32(p+2604,state.collarDrop.position.y()); WRITE_LE_FLOAT32(p+2608,state.collarDrop.position.z());
	WRITE_LE_FLOAT32(p+2612,state.collarDrop.yaw);
	WRITE_LE_FLOAT32(p+2616,state.richardClock);
	WRITE_LE_UINT32(p+2620,state.openingZombie.present);WRITE_LE_UINT32(p+2624,state.openingZombie.health);WRITE_LE_UINT32(p+2628,state.openingZombie.maxHealth);
	WRITE_LE_FLOAT32(p+2632,state.openingZombie.position.x());WRITE_LE_FLOAT32(p+2636,state.openingZombie.position.y());WRITE_LE_FLOAT32(p+2640,state.openingZombie.position.z());WRITE_LE_FLOAT32(p+2644,state.openingZombie.yaw);
	WRITE_LE_UINT32(p+2648,state.handgunCriticalCounter);
	for(uint i=0;i<32;++i)WRITE_LE_UINT32(p+2652+i*4,state.destroyedZombieHeads[i]);
	WRITE_LE_UINT32(p+2780,state.shotgunRackRounds);
	WRITE_LE_UINT32(p+2784,state.shotgunHeadCounter);
	for(uint i=0;i<32;++i)WRITE_LE_UINT32(p+2788+i*4,state.alertedZombies[i]);
	WRITE_LE_UINT32(p+2916,state.defensiveDaggers);
	WRITE_LE_UINT32(p+2920,state.character);
	WRITE_LE_UINT32(p+2924,state.defensiveBatteries);
	for(uint i=0;i<5;++i)p[2928+i]=state.fuelTaken[i];
	for(uint i=0;i<32;++i)WRITE_LE_UINT32(p+2936+i*4,state.burnedZombies[i]);
 WRITE_LE_FLOAT32(p+3064,state.corpses.clock);WRITE_LE_UINT32(p+3068,state.corpses.rank);WRITE_LE_UINT32(p+3072,state.corpses.records.size());
 for(uint i=0;i<state.corpses.records.size();++i){const auto &r=state.corpses.records[i];byte *row=p+3080+i*36;
  WRITE_LE_UINT32(row,r.id);for(uint a=0;a<3;++a)WRITE_LE_FLOAT32(row+4+a*4,r.position.getData()[a]);
  WRITE_LE_FLOAT32(row+20,r.yaw);WRITE_LE_UINT32(row+24,r.subtype);WRITE_LE_UINT32(row+28,r.flags);WRITE_LE_FLOAT32(row+32,r.deadline);
 }
 WRITE_LE_UINT32(p+39944,state.rescuePlayer.active);WRITE_LE_FLOAT32(p+39948,state.rescueClock);
 if(state.rescuePlayer.active){const auto&r=state.rescuePlayer;
  const uint fields[]={r.health,r.poisonFlags,r.personalItem,r.equippedWeapon,r.defensiveDaggers,r.defensiveBatteries,r.handgunCriticalCounter,r.shotgunHeadCounter,r.fuelCanteenCharges,r.maxHealth};
  for(uint i=0;i<10;++i)WRITE_LE_UINT32(p+39952+i*4,fields[i]);WRITE_LE_UINT32(p+39992,r.inventory.capacity);
  for(uint i=0;i<Inventory::kMaxSlots;++i){const auto&slot=r.inventory.slots[i];byte*row=p+39996+i*8;WRITE_LE_UINT16(row,slot.item);WRITE_LE_UINT16(row+2,slot.quantity);WRITE_LE_UINT16(row+4,slot.ammunition);WRITE_LE_UINT16(row+6,uint16(slot.uses));}
 }
	const Common::CRC32 crc; WRITE_LE_UINT32(p + kProgressSaveSize-4,crc.crcFast(p,kProgressSaveSize-4)); error.clear(); return true;
}

bool decodeProgress(const Common::Array<byte> &data, ProgressState &state, Common::String &error) {
	error = "Invalid, damaged or unsupported native save";
	if (data.size() != 44 && data.size() != 80 && data.size() != 84 && data.size() != 500 && data.size() != 504 && data.size() != 520 && data.size() != 2056 && data.size()!=2060 && data.size()!=2588 && data.size()!=2592 && data.size()!=2620 && data.size()!=2624 && data.size()!=2652 && data.size()!=2784 && data.size()!=2792 && data.size()!=2920 && data.size()!=2924 && data.size()!=2928 && data.size()!=2932 && data.size()!=2940 && data.size()!=3068 && data.size()!=39948 && data.size()!=kProgressSaveSize) return false;
	const byte *p = data.data(); const Common::CRC32 crc;
	const uint version = READ_LE_UINT16(p + 4), checksum = data.size()-4;
	if (memcmp(p,"ORHD",4) || !((version == 1 && data.size() == 44) || (version == 2 && data.size() == 80) ||
	    (version == 3 && data.size() == 84) || (version == 4 && data.size() == 500) || (version == 5 && data.size() == 504) ||
	    (version == 6 && data.size() == 520) || (version == 7 && data.size() == 2056) || (version==8 && data.size()==2060) || (version==9 && data.size()==2588) || (version==10 && data.size()==2592) || (version==11 && data.size()==2620) || (version==12 && data.size()==2624) || ((version==13 || version==14) && data.size()==2652) || (version==15 && data.size()==2784) || (version==16 && data.size()==2792) || (version==17 && data.size()==2920) || (version==18 && data.size()==2924) || (version==19 && data.size()==2924) || (version==20 && data.size()==2928) || (version==21 && data.size()==2932) || (version==22 && data.size()==2940) || (version==23 && data.size()==3068) || (version==24 && data.size()==39948) || (version==kProgressSaveVersion && data.size()==kProgressSaveSize)) || READ_LE_UINT16(p + 6) != data.size() ||
	    READ_LE_UINT16(p + 22) || READ_LE_UINT32(p + checksum) != crc.crcFast(p,checksum)) return false;
	ProgressState candidate;
	candidate.sequence = READ_LE_UINT32(p + 8); candidate.flags = READ_LE_UINT32(p + 12);
	candidate.stage = READ_LE_UINT16(p + 16); candidate.room = READ_LE_UINT16(p + 18); candidate.camera = READ_LE_UINT16(p + 20);
	candidate.position.set(READ_LE_FLOAT32(p + 24),READ_LE_FLOAT32(p + 28),READ_LE_FLOAT32(p + 32)); candidate.yaw = READ_LE_FLOAT32(p + 36);
	if (version == 1) {
		if (candidate.flags & ~uint32(kPictureExamined | kEmblemTaken)) return false;
		if ((candidate.flags & kEmblemTaken) && !candidate.inventory.add(69)) return false;
	} else {
		if ((version<14 && p[41]) || (version<19 && (p[42] || p[43])) || p[42]>1 || p[43]>2) return false;
		if(version>=19){candidate.startingStorageInitialized=p[42]!=0;candidate.fuelCanteenCharges=p[43];}
		if(version>=14)candidate.supplyDifficulty=p[41];
		candidate.inventory.capacity = p[40];
		for (uint i = 0; i < Inventory::kMaxSlots; ++i) {
			candidate.inventory.slots[i].item = READ_LE_UINT16(p + 44 + i*4);
			candidate.inventory.slots[i].quantity = READ_LE_UINT16(p + 46 + i*4);
		}
		if (version >= 3) { candidate.personalItem = READ_LE_UINT16(p + 76); candidate.equippedWeapon = READ_LE_UINT16(p + 78); }
	}
	if (version >= 4) for (uint i = 0; i < CampaignFlags::kWords; ++i) candidate.campaign.words[i] = READ_LE_UINT32(p + 80 + i*4);
	else candidate.campaign.set(3,0x84,(candidate.flags & kEmblemTaken) && !(candidate.flags & kEmblemPlaced));
	if (version >= 5) candidate.saveCount = READ_LE_UINT32(p + 496);
	if (version >= 6) for (uint i = 0; i < Inventory::kMaxSlots; ++i) candidate.inventory.slots[i].uses = int16(READ_LE_UINT16(p + 500 + i*2));
	if (version >= 7) for (uint i = 0; i < ItemBox::kSlots; ++i) {
		candidate.itemBox.slots[i].item = READ_LE_UINT16(p+516+i*6);
		candidate.itemBox.slots[i].quantity = READ_LE_UINT16(p+518+i*6);
		candidate.itemBox.slots[i].uses = int16(READ_LE_UINT16(p+520+i*6));
	}
	if (version>=8) { candidate.health=READ_LE_UINT16(p+2052); candidate.maxHealth=READ_LE_UINT16(p+2054); }
	if (version>=9) {
		for (uint i=0;i<Inventory::kMaxSlots;++i) candidate.inventory.slots[i].ammunition=READ_LE_UINT16(p+2056+i*2);
		for (uint i=0;i<ItemBox::kSlots;++i) candidate.itemBox.slots[i].ammunition=READ_LE_UINT16(p+2072+i*2);
	}
	if (version>=10) candidate.poisonFlags=READ_LE_UINT32(p+2584);
	if (version>=11) {
		if (READ_LE_UINT32(p+2588)>1) return false;
		candidate.collarDrop.present=READ_LE_UINT32(p+2588)!=0; candidate.collarDrop.stage=READ_LE_UINT32(p+2592); candidate.collarDrop.room=READ_LE_UINT32(p+2596);
		candidate.collarDrop.position=Math::Vector3d(READ_LE_FLOAT32(p+2600),READ_LE_FLOAT32(p+2604),READ_LE_FLOAT32(p+2608)); candidate.collarDrop.yaw=READ_LE_FLOAT32(p+2612);
	}
	if (version>=12) candidate.richardClock=READ_LE_FLOAT32(p+2616);
	if(version>=13){
		if(READ_LE_UINT32(p+2620)>1)return false;
		candidate.openingZombie.present=READ_LE_UINT32(p+2620)!=0;candidate.openingZombie.health=READ_LE_UINT32(p+2624);candidate.openingZombie.maxHealth=READ_LE_UINT32(p+2628);
		candidate.openingZombie.position=Math::Vector3d(READ_LE_FLOAT32(p+2632),READ_LE_FLOAT32(p+2636),READ_LE_FLOAT32(p+2640));candidate.openingZombie.yaw=READ_LE_FLOAT32(p+2644);
	}
	if(version>=15){
		candidate.handgunCriticalCounter=READ_LE_UINT32(p+2648);
		for(uint i=0;i<32;++i)candidate.destroyedZombieHeads[i]=READ_LE_UINT32(p+2652+i*4);
	}
	if(version>=16){candidate.shotgunRackRounds=READ_LE_UINT32(p+2780);candidate.shotgunHeadCounter=READ_LE_UINT32(p+2784);}
	if(version>=17)for(uint i=0;i<32;++i)candidate.alertedZombies[i]=READ_LE_UINT32(p+2788+i*4);
	if(version>=18)candidate.defensiveDaggers=READ_LE_UINT32(p+2916);
	if(version>=20)candidate.character=READ_LE_UINT32(p+2920);
	if(version>=21)candidate.defensiveBatteries=READ_LE_UINT32(p+2924);
	if(version>=22){for(uint i=0;i<5;++i)candidate.fuelTaken[i]=p[2928+i];if(p[2933] || p[2934] || p[2935])return false;}
	if(version>=23)for(uint i=0;i<32;++i)candidate.burnedZombies[i]=READ_LE_UINT32(p+2936+i*4);
 if(version>=24){
  candidate.corpses.clock=READ_LE_FLOAT32(p+3064);candidate.corpses.rank=READ_LE_UINT32(p+3068);const uint count=READ_LE_UINT32(p+3072);
  if(count>1024 || READ_LE_UINT32(p+3076))return false;
  for(uint i=0;i<count;++i){const byte *row=p+3080+i*36;if(READ_LE_UINT32(row+16))return false;CorpseMemory r;r.id=READ_LE_UINT32(row);
   r.position=Math::Vector3d(READ_LE_FLOAT32(row+4),READ_LE_FLOAT32(row+8),READ_LE_FLOAT32(row+12));r.yaw=READ_LE_FLOAT32(row+20);r.subtype=READ_LE_UINT32(row+24);r.flags=READ_LE_UINT32(row+28);r.deadline=READ_LE_FLOAT32(row+32);candidate.corpses.records.push_back(r);
  }
  for(uint at=3080+count*36;at<39944;++at)if(p[at])return false;
 }
 if(version>=25){
  const uint active=READ_LE_UINT32(p+39944);if(active>1)return false;
  candidate.rescueClock=READ_LE_FLOAT32(p+39948);
  if(active){auto&r=candidate.rescuePlayer;r.active=true;
   uint*fields[]={&r.health,&r.poisonFlags,&r.personalItem,&r.equippedWeapon,&r.defensiveDaggers,&r.defensiveBatteries,&r.handgunCriticalCounter,&r.shotgunHeadCounter,&r.fuelCanteenCharges,&r.maxHealth};
   for(uint i=0;i<10;++i)*fields[i]=READ_LE_UINT32(p+39952+i*4);r.inventory.capacity=READ_LE_UINT32(p+39992);
   for(uint i=0;i<Inventory::kMaxSlots;++i){auto&slot=r.inventory.slots[i];const byte*row=p+39996+i*8;slot.item=READ_LE_UINT16(row);slot.quantity=READ_LE_UINT16(row+2);slot.ammunition=READ_LE_UINT16(row+4);slot.uses=int16(READ_LE_UINT16(row+6));}
  }else for(uint at=39952;at<40060;++at)if(p[at])return false;
 }
	if (!validProgress(candidate)) return false;
	state = candidate; error.clear(); return true;
}

} // namespace HD
} // namespace Reevengi
