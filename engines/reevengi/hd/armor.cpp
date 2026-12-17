/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/armor.h"
namespace Reevengi {
namespace HD {
bool armorObjectProfile(uint index,ArmorObjectProfile &profile) {
	// cRoom217 initializer 4b6520, factory IDs 8c/97/8d/8d/8e/97.
	static const uint models[]={144,155,145,145,146,155},slots[]={3,4,1,2,6,7};
	static const float xyz[][3]={{-14.6179991f,400,-560.401001f},{299.899994f,400,448.021484375f},
		{497.669006f,400,-147.830002f},{102.331001f,400,-138.919998f},
		{300,445,-150},{-791.299988f,0,-572.25f}};
	if (index>=6) return false;
	ArmorObjectProfile next; next.model=models[index]; next.slot=slots[index];
	next.position=Math::Vector3d(xyz[index][0],xyz[index][1],xyz[index][2]);
	next.yaw=index==2 ? -float(M_PI) : 0; profile=next; return true;
}
bool armorPathEnd(const Math::Vector3d &position,const Math::Vector3d &previous,uint corner,uint axis,bool &crossed) {
	static const float corners[][2]={{251.6800079f,-649.9569702f},{254.6800079f,-752.9569702f},
		{354.6800232f,-652.9569702f},{33.19500351f,-657.0720215f}};
	if (corner>=4 || axis>1) return false;
	const float current=axis ? position.z() : position.x(), prior=axis ? previous.z() : previous.x();
	if (!(current>=-100000 && current<=100000 && prior>=-100000 && prior<=100000)) return false;
	const float low=corners[corner][axis]-2,high=corners[corner][axis]+2;
	bool result=low<current && current<high;
	if (current<=prior) result|=current<=low && low<prior;
	else result|=high<=current && prior<high;
	crossed=result; return true;
}
static bool validBarriers(const ArmorBarriers &state,float units) {
	return units>=0 && units<=100 && state.left>=0 && state.left<=1000 &&
		state.right>=0 && state.right<=1000 && state.gate>=-500 && state.gate<=1000 &&
		state.pedestal>=300 && state.pedestal<=500;
}
bool advanceArmorBarriers(ArmorBarriers &state,bool opening,float units,uint &signals) {
	if (!validBarriers(state,units)) return false;
	ArmorBarriers next=state; uint result=0;
	if (opening) {
		if (next.left<497.6000061f) next.left+=units;
		else { next.left=497.6000061f; result|=1U<<7; }
		if (102.3499985f<next.right) next.right-=units;
		else { next.right=102.3499985f; result|=1U<<8; }
		if (445.3000183f<next.gate) { next.gate=445.3000183f; result|=1U<<11; }
		else next.gate+=units*4;
	} else {
		if (377<next.left) next.left-=units;
		else { next.left=377; result|=1U<<7; }
		if (next.right<228.8000031f) next.right+=units;
		else { next.right=228.8000031f; result|=1U<<8; }
		if (next.gate<=15) { next.gate=15; result|=1U<<11; }
		else next.gate-=units*4;
	}
	state=next; signals=result; return true;
}
bool advanceArmorPedestal(ArmorBarriers &state,bool raising,float units,bool &finished) {
	if (!validBarriers(state,units)) return false;
	ArmorBarriers next=state; bool done=false;
	if (raising) {
		if (445<=next.pedestal) { next.pedestal=445; done=true; }
		else next.pedestal+=units*0.5f;
	} else {
		if (400<next.pedestal) next.pedestal-=units*0.5f;
		else { next.pedestal=400; done=true; }
	}
	state=next; finished=done; return true;
}
static float armorAngle(float angle) {
	volatile float scaled=angle*0.15915493667125702f;
	volatile float turns=float(int(scaled))*6.2831854820251465f;
	float result=angle-turns;
	if (angle<0) result+=6.2831854820251465f;
	if (result>3.1415927410125732f) result-=6.2831854820251465f;
	return result;
}
bool turnArmorPath(ArmorPath &path,uint corner,float degrees,float units) {
	static const float corners[][2]={{251.6800079f,-649.9569702f},{254.6800079f,-752.9569702f},
		{354.6800232f,-652.9569702f},{33.19500351f,-657.0720215f}};
	if (corner>=4 || !(degrees>=-2 && degrees<=2 && units>=0 && units<=100 && fabsf(path.yaw)<10000) ||
	    !(fabsf(path.position.x())<100000 && fabsf(path.position.y())<100000 && fabsf(path.position.z())<100000)) return false;
	const float x=path.position.x()-corners[corner][0],z=path.position.z()-corners[corner][1];
	volatile float rate=degrees*0.01745329238474369f;
	const float angle=armorAngle(rate*units),s=sinf(angle),c=cosf(angle);
	// Original C00920 returns packed sine/cosine. Explicit products retain
	// source rounding rather than contracting into fused multiply-adds.
	volatile float cx=c*x,sz=s*z,cz=c*z,sx=s*x;
	ArmorPath next=path;
	next.position=Math::Vector3d(cx+sz+corners[corner][0],path.position.y(),cz-sx+corners[corner][1]);
	next.yaw=armorAngle(rate*units+path.yaw); path=next; return true;
}
bool advanceArmorPath(ArmorPath &path,bool returning,bool atPedestal,float units,bool &finished) {
	if (!(units>=0 && units<=100) || (path.turns!=0 && path.turns!=2 && path.turns!=6 && path.turns!=14 && path.turns!=30) ||
	    !(fabsf(path.yaw)<10000 && fabsf(path.position.x())<100000 && fabsf(path.position.y())<100000 && fabsf(path.position.z())<100000 &&
	      fabsf(path.previous.x())<100000 && fabsf(path.previous.y())<100000 && fabsf(path.previous.z())<100000)) return false;
	ArmorPath next=path; bool done=false,hit=false;
	const Math::Vector3d before=path.position;
	static const float xyz[][3]={{-11.0180006f,400,-657.8009644f},{32.3240013f,400,-701.2850342f},
		{252.3240051f,400,-701.2850342f},{303.0039978f,400,-651.0299683f}};
	const auto snap=[&](uint index) { next.position=Math::Vector3d(xyz[index][0],xyz[index][1],xyz[index][2]); next.yaw=index==0 ? 0 : index==3 ? -float(M_PI) : -float(M_PI/2); };
	if (!returning) {
		if (!(next.turns&2)) {
			if (!armorPathEnd(next.position,next.previous,3,1,hit)) return false;
			if (hit) { next.turns|=2; snap(0); } else next.position.z()-=units*4;
		} else if (!(next.turns&4)) {
			if (!armorPathEnd(next.position,next.previous,3,0,hit)) return false;
			if (hit) { next.turns|=4; snap(1); } else if (!turnArmorPath(next,3,-2,units)) return false;
		} else if (!(next.turns&8)) {
			if (!armorPathEnd(next.position,next.previous,0,0,hit)) return false;
			if (hit) { next.turns|=8; snap(2); } else next.position.x()=units+units+next.position.x();
		} else if (!(next.turns&16)) {
			if (!armorPathEnd(next.position,next.previous,0,1,hit)) return false;
			if (hit) { next.turns|=16; snap(3); } else if (!turnArmorPath(next,0,-2,units)) return false;
		} else if (atPedestal) done=true;
		else next.position.z()=units+units+next.position.z();
	} else if (next.turns&16) {
		if (!armorPathEnd(next.position,next.previous,0,1,hit)) return false;
		if (hit) { next.turns&=~16U; snap(3); } else next.position.z()-=units*4;
	} else if (next.turns&8) {
		if (!armorPathEnd(next.position,next.previous,0,0,hit)) return false;
		if (hit) { next.turns&=~8U; snap(2); } else if (!turnArmorPath(next,0,2,units)) return false;
	} else if (next.turns&4) {
		if (!armorPathEnd(next.position,next.previous,3,0,hit)) return false;
		if (hit) { next.turns&=~4U; snap(1); } else next.position.x()-=units*4;
	} else if (next.turns&2) {
		if (!armorPathEnd(next.position,next.previous,3,1,hit)) return false;
		if (hit) { next.turns&=~2U; snap(0); } else if (!turnArmorPath(next,3,2,units)) return false;
	} else if (next.position.z()>=-560.401001f) {
		next.position=Math::Vector3d(-14.6179991f,400,-560.401001f); next.yaw=0; done=true;
	} else next.position.z()+=units*4;
	next.previous=before; path=next; finished=done; return true;
}
bool takeArmorKey(ProgressState &progress,ArmorTrap &trap) {
	if (trap.phase!=ArmorTrap::kIdle || !progress.health || !progress.inventory.valid() ||
	    progress.campaign.get(3,341) || progress.campaign.get(1,163) || progress.inventory.count(46)) return false;
	ProgressState candidate=progress;
	if (!candidate.inventory.addKey(46,7) || !candidate.campaign.set(3,341)) return false;
	ArmorTrap next=trap; next.phase=ArmorTrap::kLower; next.motion=1; next.frame=0; next.signals=0; next.contactPush=0; next.cutoff=false;
	next.firstLook=!progress.campaign.get(1,185);
	progress=candidate; trap=next; return true;
}
bool returnArmorKey(ProgressState &progress,ArmorTrap &trap,uint slot) {
	if (trap.phase!=ArmorTrap::kHunt || trap.cutoff || !progress.health || !progress.inventory.valid() ||
	    !progress.campaign.get(3,341) || progress.campaign.get(1,163) || slot>=progress.inventory.capacity) return false;
	const InventorySlot &item=progress.inventory.slots[slot];
	if ((item.item!=29 && item.item!=46) || item.quantity!=1) return false;
	ProgressState candidate=progress; ArmorTrap next=trap;
	if (!candidate.inventory.remove(slot)) return false;
	if (item.item==29) { candidate.campaign.set(1,163); candidate.campaign.set(3,357,false); }
	else candidate.campaign.set(3,341,false);
	next.phase=ArmorTrap::kWithdraw; next.motion=2; next.frame=0; next.signals=0; next.contactPush=0;
	progress=candidate; trap=next; return true;
}
} // namespace HD
} // namespace Reevengi
