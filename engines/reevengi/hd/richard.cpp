/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/richard.h"
namespace Reevengi { namespace HD {
bool beginRebeccaRescuePlayer(ProgressState &p) {
 if(p.character||p.rescuePlayer.active||!p.health||!p.validPlayerHealth()||!(p.poisonFlags&4)||!p.campaign.get(1,41)||p.campaign.get(1,42)||!p.campaign.get(0,98)||p.campaign.get(0,99))return false;
 ProgressState next=p;auto&saved=next.rescuePlayer;
 saved.inventory=p.inventory;saved.health=p.health;saved.maxHealth=p.maxHealth;saved.poisonFlags=p.poisonFlags;saved.personalItem=p.personalItem;saved.equippedWeapon=p.equippedWeapon;
 saved.defensiveDaggers=p.defensiveDaggers;saved.defensiveBatteries=p.defensiveBatteries;saved.handgunCriticalCounter=p.handgunCriticalCounter;saved.shotgunHeadCounter=p.shotgunHeadCounter;saved.fuelCanteenCharges=p.fuelCanteenCharges;
 next.inventory=Inventory();if(!next.inventory.addHandgun(15)||!next.inventory.add(33))return false;
 next.equippedWeapon=3;next.personalItem=77;next.health=next.maxHealth=850;next.poisonFlags=0;next.poisonClock=0;
 next.defensiveDaggers=next.defensiveBatteries=next.handgunCriticalCounter=next.shotgunHeadCounter=0;
 saved.active=true;next.rescueClock=7200;p=next;return true;
}
bool restoreRebeccaRescuePlayer(ProgressState&p,bool cure) {
 const auto&saved=p.rescuePlayer;
 if(!saved.active||p.character||!saved.inventory.valid()||saved.maxHealth!=1400||!saved.health||saved.health>1400||(saved.poisonFlags&~5U))return false;
 ProgressState next=p;
 next.inventory=saved.inventory;next.health=saved.health;next.maxHealth=saved.maxHealth;next.poisonFlags=cure?saved.poisonFlags&~4U:saved.poisonFlags;
 next.personalItem=saved.personalItem;next.equippedWeapon=saved.equippedWeapon;next.poisonClock=0;
 next.defensiveDaggers=saved.defensiveDaggers;next.defensiveBatteries=saved.defensiveBatteries;next.handgunCriticalCounter=saved.handgunCriticalCounter;next.shotgunHeadCounter=saved.shotgunHeadCounter;next.fuelCanteenCharges=saved.fuelCanteenCharges;
 next.rescuePlayer=RebeccaRescuePlayer();p=next;return true;
}
bool advanceYawnRescueClock(ProgressState&p,float units,bool suspended) {
 if(suspended||!(units>0&&units<1e30f)||!(p.rescueClock>0&&p.rescueClock<=7200))return false;
 p.rescueClock=MAX(0.f,p.rescueClock-units);return true;
}
uint medicalSerumPickupBit(const ProgressState &p) {
 // Original4A0B60: Richard's waiting branch uses bank3/128. The
 // separately initialized poisoned-player/Rebecca branch owns bank3/129.
 const bool waiting=p.campaign.get(0,97)&&!p.campaign.get(0,98)&&!p.campaign.get(0,99);
 return !waiting&&p.campaign.get(1,41)&&!p.campaign.get(1,42)?129:128;
}
bool medicalRichardPresent(const ProgressState &p) {
	// cRoom100 initializer4a0b60: the alternate Rebecca-only story branch
	// precedes4a0740. Do not activate this conversation in that branch.
	return p.campaign.get(0,98) && !p.campaign.get(3,96) && (!p.campaign.get(1,41) || p.campaign.get(1,42)) &&
	    (p.campaign.get(0,35) || (!p.campaign.get(1,42) && (p.campaign.get(0,2) || !p.campaign.get(0,70))));
}
MedicalEvent medicalEvent(const ProgressState &p,bool automatic) {
	if (!p.health || !medicalRichardPresent(p)) return kMedicalNone;
	if (!p.campaign.get(0,64)) return automatic ? kMedicalAftermath : kMedicalNone;
	if (!p.campaign.get(0,65) && !p.campaign.get(0,77)) return automatic ? kMedicalIntroduction : kMedicalNone;
	if (automatic) return kMedicalNone;
	if (p.campaign.get(0,77)) return kMedicalSleeping;
	if (!p.campaign.get(0,67)) return kMedicalFirstTreatment;
	if (!p.campaign.get(0,68)) return kMedicalSecondTreatment;
	if (!p.campaign.get(0,69)) return kMedicalLastTreatment;
	return kMedicalSleeping;
}
bool finishMedicalTreatment(ProgressState &p,MedicalEvent event,bool accepted) {
	if (event<kMedicalIntroduction || event>kMedicalLastTreatment ||
	    medicalEvent(p,event==kMedicalIntroduction)!=event) return false;
	ProgressState next=p;
	if (event==kMedicalIntroduction) next.campaign.set(0,65);
	next.campaign.set(0,77);
	if (accepted) {
		const uint bit=event==kMedicalSecondTreatment ? 68 : event==kMedicalLastTreatment ? 69 : 67;
		next.campaign.set(0,bit); next.health=next.maxHealth; next.poisonFlags=0;
		// The source clears status bits; this is the same player actor, so its
		// poison counter is retained (as with the original herb/Serum cures).
	}
	p=next; return true;
}
bool bindRichardBarrier(const ProgressState &p,Common::Array<RoomDoor> &doors,Common::Array<RoomEvent> &events,Common::String &error) {
	if (doors.size()!=3 || events.size()<=5 || doors[1].stage!=2 || doors[1].room!=14 || doors[1].polygon.size()!=4 ||
	    events[3].type!=10 || events[3].number) { error="Original Richard onward-door binding is absent"; return false; }
	if (!p.campaign.get(0,98) && !p.campaign.get(0,99)) {
		// cRoom20d calls4f2020(1,3,1): copy ADR1's hit region to AEV3,
		// disable ADR1 and mark the replacement as interaction-area18.
		const RoomDoor &door=doors[1]; RoomEvent &event=events[3];
		event.enabled=door.enabled;event.floor=door.floor;event.height=door.height;event.polygon=door.polygon;event.areaType=18;
		doors[1].enabled=false;
	}
	error.clear();return true;
}
bool richardWaiting(const ProgressState &p) {
	return p.campaign.get(0,97) && !p.campaign.get(0,98) && !p.campaign.get(0,99);
}
RichardEvent richardEvent(const ProgressState &p,bool automatic) {
	if (!p.health || p.campaign.get(0,98) || p.campaign.get(0,99)) return kRichardNone;
	if (!p.campaign.get(1,116)) return automatic ? kRichardEncounter : kRichardNone;
	if (!richardWaiting(p)) return kRichardNone;
	if (p.richardClock>0) {
		if (p.inventory.count(78)) return automatic ? kRichardRescue : kRichardNone;
		return !automatic && !p.campaign.get(0,100) ? kRichardReminder : kRichardNone;
	}
	return automatic ? kRichardNone : kRichardDeath;
}
bool finishRichardEvent(ProgressState &p,RichardEvent event) {
	if (event==kRichardNone || richardEvent(p,event==kRichardEncounter || event==kRichardRescue)!=event) return false;
	ProgressState next=p;
	if (event==kRichardEncounter) { next.campaign.set(0,97); next.campaign.set(1,116); next.richardClock=7200; }
	if (event==kRichardReminder) next.campaign.set(0,100);
	if (event==kRichardRescue) {
		bool removed=false;
		for (uint i=0;i<next.inventory.capacity;++i) if (next.inventory.slots[i].item==78) { removed=next.inventory.remove(i); break; }
		if (!removed) return false;
		next.campaign.set(0,98); next.campaign.set(3,219);
	}
	if (event==kRichardDeath) next.campaign.set(0,99);
	p=next; return true;
}
bool advanceRichardClock(ProgressState &p,uint stage,uint room,float step,bool suspended) {
	if (suspended || !(step>0 && step<1e30f) || !(p.richardClock>0 && p.richardClock<=7200) ||
	    (stage==2 && (room==4 || room==13))) return false;
	// Global manager 4f2ce0 updates this saved timer even after a quest outcome.
	// It is not an actor timer and must not be reset during a room change.
	p.richardClock=MAX(0.0f,p.richardClock-step); return true;
}
} }
