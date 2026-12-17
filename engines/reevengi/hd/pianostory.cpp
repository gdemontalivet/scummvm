/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/pianostory.h"
namespace Reevengi { namespace HD {
PianoEntry pianoEntry(const ProgressState &p) {
	// cRoom10f first initializer4a97c0; APP bit15 belongs to the
	// automatic completion event, not to an invented AEV15 area.
	PianoEntry result;
	if(!p.campaign.get(0,70)){result.scoreUse=true;return result;}
	if(p.campaign.get(0,74) && !p.campaign.get(0,71)){
		result.completion=true;result.rebeccaMotion=3;
	}else if(!p.campaign.get(0,2)){
		result.talk=true;result.rebeccaMotion=p.campaign.get(0,71) ? 3 : 2;
	}
	return result;
}
bool pianoPracticeVisit(ProgressState &p,uint stage,uint room) {
	// Entrance frame4a3dc0 and medical initializer4a0b60. No timer.
	if(stage!=1 || (room!=0 && room!=6))return false;
	bool changed=false;
	if(room==6 && p.campaign.get(0,75) && !p.campaign.get(0,2)){p.campaign.set(0,2);changed=true;}
	if(p.campaign.get(0,70) && !p.campaign.get(0,74)){p.campaign.set(0,74);changed=true;}
	return changed;
}
bool finishPianoLesson(ProgressState &p,uint slot) {
	if(!p.health || !pianoEntry(p).scoreUse || slot>=p.inventory.capacity || p.inventory.slots[slot].item!=71)return false;
	ProgressState next=p;
	// Item71 lacks source flags100/2000: generic use clears its slot.
	if(!next.inventory.remove(slot,next.inventory.slots[slot].quantity))return false;
	next.campaign.set(0,70);p=next;return true;
}
bool finishPianoCompletion(ProgressState &p) {
	if(!p.health || !pianoEntry(p).completion)return false;
	if(!p.campaign.get(1,75))p.campaign.set(3,134);
	p.campaign.set(0,71);p.campaign.set(1,75);return true;
}
uint pianoEmblem(const ProgressState &p) {
	if(!p.campaign.get(3,135))return 70;
	return p.campaign.get(3,134) ? 0 : 69;
}
bool takePianoEmblem(ProgressState &p,uint item) {
	if(!p.health || p.campaign.get(1,64) || !p.campaign.get(1,75) || (item!=69 && item!=70) || pianoEmblem(p)!=item)return false;
	ProgressState next=p;if(!next.inventory.add(item))return false;
	next.campaign.set(3,item==70 ? 135 : 134);if(item==70)next.campaign.set(0,73);p=next;return true;
}
bool placePianoEmblem(ProgressState &p,uint slot) {
	if(!p.health || p.campaign.get(1,64) || !p.campaign.get(1,75) || pianoEmblem(p) || slot>=p.inventory.capacity)return false;
	const uint item=p.inventory.slots[slot].item;if(item!=69 && item!=70)return false;
	ProgressState next=p;if(!next.inventory.remove(slot,next.inventory.slots[slot].quantity))return false;
	next.campaign.set(3,item==70 ? 135 : 134,false);p=next;return true;
}
bool advancePianoGate(PianoGate &gate,float units,bool &finished) {
	finished=false;
	if((gate.direction!=1 && gate.direction!=-1) || !(units>0 && units<=100) || !(gate.height>=0 && gate.height<=239.5f) || !(gate.wait>=0 && gate.wait<=40))return false;
	if(gate.wait>0){gate.wait=MAX(0.0f,gate.wait-units);return true;}
	const float height=gate.height+gate.direction*units*1.5f;
	if(gate.direction>0 ? height<239.5f : height>0){gate.height=height;return true;}
	gate.height=gate.direction>0 ? 239.5f : 0;gate.direction=0;finished=true;return true;
}
uint pianoScreen(uint cut,bool open) {
	return open ? (cut==1 ? 7 : cut==6 ? 8 : cut) : cut;
}
} }
