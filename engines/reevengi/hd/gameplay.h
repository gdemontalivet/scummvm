/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_GAMEPLAY_H
#define REEVENGI_HD_GAMEPLAY_H
#include "common/array.h"
#include "common/str.h"
#include "math/vector3d.h"
#include "engines/reevengi/hd/difficulty.h"

#include "engines/reevengi/hd/corpsememory.h"

namespace Reevengi {
namespace HD {

struct GameMessage { Common::String label, text; uint id = 0; };
bool decodeMessages(const Common::Array<byte> &data, Common::Array<GameMessage> &messages, Common::String &error);
const GameMessage *findMessage(const Common::Array<GameMessage> &messages, const char *label);
const GameMessage *findMessageById(const Common::Array<GameMessage> &messages, uint id);
// Presentation commands only. Unknown/script commands fail rather than execute.
bool messagePages(const Common::String &text, Common::Array<Common::String> &pages, bool choice = false);
// Explicit decorative examination bindings; campaign-gated triggers stay separate.
Common::String examinationLabel(uint stage, uint room, uint number);
Common::String itemMessageLabel(uint item, uint part = 0);
// Door messages' observed sound tags are removed for presentation; this
// helper does not execute SE or script commands.
bool doorMessageText(const Common::String &text, Common::String &plain);

// Installed item IDs and original weapon-class mapping4f5940/c30520.
inline bool firearmItem(uint item){return item>=3 && item<=15;}
inline uint firearmCapacity(uint item){
	return (item==3 || item==5) ? 15 : item==4 ? 1 : (item==6 || item==11 || item==15) ? 6 :
		(item>=7 && item<=9) ? 255 : item==12 ? 240 : item==13 ? 10 : (item==10 || item==14) ? 4 : 0;
}
inline uint firearmAmmunition(uint item){
	return item==3 ? 17 : (item==6 || item==13) ? 18 : item==7 ? 16 : item==8 ? 19 : item==9 ? 20 : item==11 ? 25 : 0;
}
inline uint firearmClass(uint item){
	static const byte classes[]={0,1,1,2,12,13,4,9,11,10,6,3,5,8,7,14};
	return item<16 ? classes[item] : 0;
}
struct InventorySlot {
	uint16 item = 0, quantity = 0;
	uint16 ammunition = 0; // Loaded rounds belong to this weapon object, including in storage.
	// Native quantity counts owned objects; retail permanent-key quantity
	// instead counts remaining lock uses. -1 preserves untracked legacy keys.
	int16 uses = -1;
};
bool trackedKey(uint item);
bool validSlotAmmunition(const InventorySlot &slot);
enum { kProgressSaveVersion = 25, kProgressSaveSize = 40064 };
struct Inventory {
	enum { kMaxSlots = 8, kMaxItem = 132, kMaxQuantity = 999 };
	uint capacity = 6;
	InventorySlot slots[kMaxSlots];
	bool valid() const;
	uint count(uint item) const;
	// Stack limits are supplied by the item rule; no partial pickup on failure.
	bool add(uint item, uint quantity = 1, uint stackLimit = 1);
	bool addKey(uint item, uint uses);
	bool addHandgun(uint rounds);
	bool reloadHandgun(uint gunSlot, int ammunitionSlot = -1);
	bool reloadFirearm(uint gunSlot, int ammunitionSlot = -1);
	bool remove(uint slot, uint quantity = 1);
	// Stable UI packing; returns old-to-new indices for occupied slots.
	void compact(uint *mapping = nullptr);
};

enum ProgressFlag { kPictureExamined = 1, kEmblemTaken = 2, kEmblemPlaced = 4 };
// The eight original flag banks (0x4916a0/0x4917e0), packed without
// pointers or the original runtime object's vtable. Bank 3 tracks pickups.
struct CampaignFlags {
	enum { kWords = 104 };
	uint32 words[kWords] = {};
	static uint capacity(uint bank);
	bool get(uint bank, uint bit) const;
	bool set(uint bank, uint bit, bool value = true);
};
struct ItemBox {
	enum { kSlots = 256 };
	InventorySlot slots[kSlots];
	void compact();
	bool valid() const;
	uint count(uint item) const;
};
struct CollarDrop {
	bool present=false;
	uint stage=0,room=0;
	Math::Vector3d position;
	float yaw=0;
};
// Native persistence for the original global enemy18. Reloading the room must
// not move a living encounter back to its EMS spawn or restore damaged HP.
struct OpeningZombieMemory {
	bool present=false;
	uint health=0,maxHealth=0;
	Math::Vector3d position;
	float yaw=0;
};
// Source4E5720's protected main-player state while SEX2 controls the room.
// Main campaign character and shared world/storage remain authoritative.
struct RebeccaRescuePlayer {
 bool active=false;
 Inventory inventory;
 uint health=0,maxHealth=0,poisonFlags=0,personalItem=0,equippedWeapon=0;
 uint defensiveDaggers=0,defensiveBatteries=0,handgunCriticalCounter=0,shotgunHeadCounter=0;
 uint fuelCanteenCharges=0;
};
struct ProgressState {
 RebeccaRescuePlayer rescuePlayer;
 float rescueClock=0; // Independent original room-manager494 deadline.
 uint activePlayerSex()const{return rescuePlayer.active?2:character;}
 uint activePlayerModel()const{return rescuePlayer.active?3:character;}
	CorpseManager corpses;
	uint character=0; // Original player selector: Chris0 / Jill1. Legacy saves are Chris.
	bool startingStorageInitialized=false;
	uint fuelCanteenCharges=0; // Original empty item27 is still one carried object.
	byte fuelTaken[5]={}; // Fuel removed from each original kerosene container.
	bool initializeStartingStorage();
	uint defensiveBatteries=0; // Jill stun-gun charges, separate from the normal bag.
	uint defensiveDaggers=0; // Separate defensive inventory; never takes a bag slot.
	uint handgunCriticalCounter=0;
	uint shotgunHeadCounter=0; // Native cursor for source cycling32-entry head tables.
	uint shotgunRackRounds=6; // Conserved when the working Shotgun is returned to its rack.
	// Native copy of the source noticed flag, keyed by global enemy identity.
	uint32 alertedZombies[32]={};
	bool zombieAlerted(uint id) const { return id<1024 && (alertedZombies[id/32]&(1U<<(id%32))); }
	bool markZombieAlerted(uint id) {
		if(id>=1024)return false;
		alertedZombies[id/32]|=1U<<(id%32);return true;
	}
	uint32 destroyedZombieHeads[32]={}; // Native persistent IDs, separate from retail banks.
	uint32 burnedZombies[32]={}; // Permanent incineration; distinct from defeat/head loss.
	bool zombieBurned(uint id) const { return id<1024 && (burnedZombies[id/32]&(1U<<(id%32))); }
	bool markZombieBurned(uint id) {
		if(id>=1024 || !campaign.get(2,id))return false;
		burnedZombies[id/32]|=1U<<(id%32);finishCorpse(corpses,id);return true;
	}
	bool zombieHeadDestroyed(uint id) const { return id<1024 && (destroyedZombieHeads[id/32]&(1U<<(id%32))); }
	bool markZombieHeadDestroyed(uint id) {
		if(id>=1024 || !campaign.get(2,id))return false;
		destroyedZombieHeads[id/32]|=1U<<(id%32);finishCorpse(corpses,id);return true;
	}
	OpeningZombieMemory openingZombie;
	CollarDrop collarDrop;
	uint32 sequence = 0, flags = 0;
	uint stage = 1, room = 6, camera = 7;
	Math::Vector3d position = Math::Vector3d(19,203,800);
	float yaw = float(M_PI);
	Inventory inventory;
	ItemBox itemBox;
	CampaignFlags campaign;
	uint personalItem = 77, equippedWeapon = 0;
	uint supplyDifficulty = kSupplyEasy;
	uint saveCount = 0;
	uint health=1400, maxHealth=1400;
	uint poisonFlags=0; // Original ordinary1 / special4; temporary status2 stays separate.
	float poisonClock=0; // Transient actor +0x1c84; resets when the player is recreated.
	float richardClock=0; // Global room manager +0x498; retained across rooms and saves.
	void startChris(uint difficulty = kSupplyEasy);
	void startJill(uint difficulty = kSupplyEasy);
	bool validPlayerHealth() const { return character<=1 && maxHealth==(rescuePlayer.active ? 850U : character ? 960U : 1400U) && health<=maxHealth; }
	bool equipWeapon(uint item);
	uint handgunRounds() const;
	bool fireHandgun();
	bool reloadHandgun();
	uint firearmRounds(uint item) const;
	bool fireFirearm();
	bool reloadFirearm();
	bool hasEmblem() const { return inventory.count(69) != 0; }
	bool canTakeEmblem() const { return !campaign.get(1,64) && (!(flags & kEmblemTaken) || (flags & kEmblemPlaced)); }
	bool takeEmblem();
	bool placeEmblem();
	// Called only by recovered ordinary pickup bindings; the Emblem has its
	// own take/place callback and must conserve its separate legacy state.
	bool collectPickup(uint item, uint quantity, uint collectedBit, uint stackLimit = 1);
	bool useInkRibbon();
	bool storeItem(uint bagSlot);
	bool retrieveItem(uint boxSlot);
};
bool encodeProgress(const ProgressState &state, Common::Array<byte> &data, Common::String &error);
bool decodeProgress(const Common::Array<byte> &data, ProgressState &state, Common::String &error);

} // namespace HD
} // namespace Reevengi
#endif
