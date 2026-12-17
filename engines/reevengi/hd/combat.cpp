/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/combat.h"
namespace Reevengi {
namespace HD {
static bool validPoint(const Math::Vector3d &p) {
	return fabsf(p.x())<100000 && fabsf(p.y())<100000 && fabsf(p.z())<100000;
}
static bool handSphere(const Math::Vector3d &point, const Math::Vector3d &feet) {
	// 0x46dab0, with the player's original 170-high/40-radius capsule
	// (0x69fa31/0x69fa39) and the grab definition's sphere radius 10.
	const float y=CLIP(point.y(),feet.y(),feet.y()+170);
	const Math::Vector3d delta=point-Math::Vector3d(feet.x(),y,feet.z());
	return delta.x()*delta.x()+delta.y()*delta.y()+delta.z()*delta.z()<2500;
}
int zombieHandContact(const Math::Vector3d &current, const Math::Vector3d &previous,
		const Math::Vector3d &feet, float yaw) {
	if (!validPoint(current) || !validPoint(previous) || !validPoint(feet) || !(fabsf(yaw)<100000) ||
	    (!handSphere(current,feet) && !handSphere(previous,feet))) return -1;
	const Math::Vector3d direction=current-previous;
	const uint rear=sinf(yaw)*direction.x()+cosf(yaw)*direction.z()>=0 ? 1 : 0;
	const float height=current.y()-feet.y();
	// 0x474e7b..0x474ed4: low/middle/high bands at 80 and 130.
	return (height<80 ? 4 : height<130 ? 2 : 0)+rear;
}
bool zombieCaptureShape(const Math::Vector3d &feet,float yaw,ZombieCaptureShape &out) {
	if (!validPoint(feet) || !(fabsf(yaw)<100000)) return false;
	const float sine=sinf(yaw),cosine=cosf(yaw);
	ZombieCaptureShape shape;
	for (uint side=0;side<2;++side) {
		const float x=side ? -25 : 25;
		shape.start[side]=feet+Math::Vector3d(cosine*x,80,-sine*x);
		shape.end[side]=shape.start[side]+Math::Vector3d(sine*50,0,cosine*50);
	}
	shape.center=feet+Math::Vector3d(sine*30,100,cosine*30);
	out=shape; return true;
}
bool zombieCaptureEligible(uint playerStatus,float invulnerability,uint enemyFlags,
		float enemySlope,bool enemyOnSlope,float playerSlope,bool playerOnSlope) {
	if (!(invulnerability>=0 && invulnerability<2147483648.0f && fabsf(enemySlope)<100 && fabsf(playerSlope)<100)) return false;
	// Source truncates the timer before testing; a residual below1 permits
	// capture. Both slope comparisons are against the source double constant.
	return !(playerStatus&1) && int(invulnerability)==0 && !(enemyFlags&0x180) &&
		!enemyOnSlope && !playerOnSlope && fabsf(enemySlope)<=0.17453293005625406 && fabsf(playerSlope)<=0.17453293005625406;
}
bool zombieCaptureContact(const ZombieCaptureShape &shape,const Math::Vector3d &feet,float radius,float height) {
	if (!validPoint(shape.center) || !validPoint(feet) || !(radius>=0 && radius<10000 && height>=0 && height<10000)) return false;
	const Math::Vector3d closest(feet.x(),CLIP(shape.center.y(),feet.y(),feet.y()+height),feet.z());
	const Math::Vector3d delta=shape.center-closest; const float total=radius+5;
	return delta.getSquareMagnitude()<total*total;
}
bool zombieCaptureClear(const ZombieCaptureShape &shape,const SceneMesh &walls) {
	for (uint side=0;side<2;++side)
		if (!validPoint(shape.start[side]) || !validPoint(shape.end[side]) || !roomSegmentClear(walls,shape.start[side],shape.end[side])) return false;
	return true;
}
bool zombieCaptureAnchor(const Math::Vector3d &origin,float yaw,bool front,Math::Vector3d &position,float &playerYaw) {
	if (!validPoint(origin) || !(fabsf(yaw)<100000)) return false;
	const float x=front ? 0 : 1.1200000047683716f,z=front ? 65 : 68.83100128173828f;
	const float sine=sinf(yaw),cosine=cosf(yaw);
	const Math::Vector3d anchor=origin+Math::Vector3d(x*cosine+z*sine,0,z*cosine-x*sine);
	volatile float first=yaw+3.1415927410125732f;
	volatile float angle=first+(front ? 3.1415927410125732f : 0);
	volatile float scaled=angle*0.15915493667125702f;
	volatile float turns=float(int(scaled))*6.2831854820251465f;
	float heading=angle-turns;
	if (angle<0) heading+=6.2831854820251465f;
	if (heading>3.1415927410125732f) heading-=6.2831854820251465f;
	position=anchor; playerYaw=heading; return true;
}
uint playerPainCue(CampaignRandom &random) { return 1+random.next()%3; }
bool sideDamageReaction(uint reaction) { return reaction==0x18 || reaction==0x19; }
bool validDamageReaction(uint reaction) { return reaction<=6 || sideDamageReaction(reaction); }
uint damageMotion(uint reaction) { return reaction==0x18 ? 17 : reaction==0x19 ? 16 : reaction<6 ? 18+reaction : 36; }
bool applyZombieHandHit(ProgressState &progress, PlayerDamageState &state, uint direction, CampaignRandom &random) {
	if (direction>5 || !progress.health || progress.health>progress.maxHealth || !progress.validPlayerHealth() ||
	    state.reaction!=-1 || !(state.invulnerability==0)) return false;
	// 0x436ca0 supplies damage 200. The fixed native configuration is 0;
	// configuration 3's reduction and other attacks need their own profiles.
	// 0x47529f and 0x5721f0 each consume a word, even with zero variance.
	random.next(); random.next();
	progress.health=progress.health>200 ? progress.health-200 : 0;
	state.reaction=progress.health ? direction : 6; state.frame=0;
	state.invulnerability=progress.health ? 10 : 18000;
	return true;
}
static bool validPoison(const ProgressState &progress) {
	return progress.validPlayerHealth() && !(progress.poisonFlags&~5U) && progress.poisonClock>=0 && progress.poisonClock<1e30f;
}
bool tryOrdinaryPoison(ProgressState &progress,CampaignRandom &random) {
	if (!validPoison(progress) || (progress.poisonFlags&1)) return false;
	// Accepted generic-hit descriptor bit8, at 0x505080.
	if (!(random.next()&1)) return false;
	progress.poisonFlags|=1; return true;
}
bool applySpecialPoison(ProgressState &progress) {
	if (!validPoison(progress) || progress.campaign.get(1,48) || (progress.poisonFlags&4)) return false;
	// 0x5045d0's first special-venom story gate.
	progress.poisonFlags|=4; progress.campaign.set(1,48); return true;
}
bool advancePoison(ProgressState &progress,float units,bool damageBlocked,CampaignRandom &random,bool &damaged) {
	if (!validPoison(progress) || !(units>=0 && units<=10000)) return false;
	ProgressState next=progress; bool hit=false;
	if (next.poisonFlags&5) {
		volatile float time=next.poisonClock+units; next.poisonClock=time;
		if (next.health>1 && next.poisonClock>=19 && !damageBlocked) {
			--next.health; random.next(); // Source zero-variance damage still samples.
			volatile float remainder=next.poisonClock-19; next.poisonClock=remainder; hit=true;
		}
	} else next.poisonClock=0;
	progress=next; damaged=hit; return true;
}
static uint recoveryBand(uint health,uint maximum) {
	// Source uses strict < thresholds, independently of HUD text grouping.
	if (uint64(health)*4<maximum) return 3;
	if (uint64(health)*2<maximum) return 2;
	if (uint64(health)*4<uint64(maximum)*3) return 1;
	return 0;
}
bool useRecoveryItem(ProgressState &progress,uint slot,CampaignRandom &random) {
	if (!progress.health || !validPoison(progress) || !progress.inventory.valid() || slot>=progress.inventory.capacity) return false;
	const InventorySlot &item=progress.inventory.slots[slot];
	if (item.quantity!=1 || item.uses!=-1 || item.ammunition || !((item.item>=33 && item.item<=42) || item.item==78)) return false;
	// 0x54e170 samples before dispatch, including Red Herb/Serum refusal.
	const bool boosted=(random.next()&1)!=0;
	if (item.item==35 || (item.item==78 && !(progress.poisonFlags&4))) return false;
	ProgressState next=progress; const uint band=recoveryBand(next.health,next.maxHealth);
	const bool blueOnly=item.item==36, serum=item.item==78;
	if (serum) next.poisonFlags&=~4U;
	if (item.item==36 || item.item==40 || item.item==41 || item.item==42) next.poisonFlags&=~1U;
	if (item.item==33 || item.item==38 || item.item==39 || item.item==40) next.health=next.maxHealth;
	else if (!blueOnly && !serum) {
		const bool doubleGreen=item.item==37 || item.item==42;
		const float amount=doubleGreen ? (band==3 && boosted ? 0.8f : 0.6f) : (band==3 && boosted ? 0.4f : 0.25f);
		// Preserve the original separate single-precision multiply/add and
		// truncation; do not fuse them or replace them with integer ratios.
		volatile float increase=float(next.maxHealth)*amount;
		volatile float total=float(next.health)+increase;
		next.health=uint(total);
	}
	if (!blueOnly && !serum && recoveryBand(next.health,next.maxHealth)==band) {
		const uint result=recoveryBand(next.health,next.maxHealth);
		next.health=(result==3 ? uint(float(next.maxHealth)*0.5f) : result==2 ? uint(float(next.maxHealth)*0.75f) : next.maxHealth)+1;
	}
	next.health=MIN(next.health,next.maxHealth);
	if (!next.inventory.remove(slot)) return false;
	progress=next; return true;
}
bool advanceDamageReaction(PlayerDamageState &state, const Common::Array<MotionClip> &motions,
		uint32 elapsed, bool input, Math::Vector3d &displacement) {
	if (state.reaction<0 || !validDamageReaction(uint(state.reaction)) || !elapsed || !(state.invulnerability>=0 && state.invulnerability<=18000)) return false;
	const uint motion=damageMotion(state.reaction);
	if (motion>=motions.size() || motions[motion].frames<2 || !(state.frame>=0 && state.frame<=motions[motion].frames-1)) return false;
	PlayerDamageState next=state; const MotionClip &clip=motions[motion];
	const float ticks=MIN<uint32>(elapsed,100)*0.03f, end=MIN(state.frame+ticks,float(clip.frames-1));
	Math::Vector3d local;
	if (!rootTranslationDelta(clip,state.frame,end,local)) return false;
	next.frame=end; next.invulnerability=MAX(0.0f,next.invulnerability-ticks);
	// Original 0x4fc1d0: clips 18..23 can recover after frame 30/35
	// when a mapped movement input is held, or at motion completion.
	if (state.reaction<6 && (end>=clip.frames-1 || (input && state.frame>(state.reaction==0 ? 30 : 35)))) {
		next.reaction=-1;
	}
 //502260/5022B0 use single-play clips17/16; input never shortens them.
 //5046F0 releases BOTH latch and timer immediately at motion completion.
 if(sideDamageReaction(uint(state.reaction)) && end>=clip.frames-1){next.reaction=-1;next.invulnerability=0;}
	state=next; displacement=local; return true;
}
} // namespace HD
} // namespace Reevengi
