/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/opening.h"
#include "engines/reevengi/hd/enemycombat.h"
#include "engines/reevengi/hd/weapon.h"
namespace Reevengi {
namespace HD {
HealthCondition healthCondition(uint health, uint maximum,uint poisonFlags) {
	if (!health || !maximum) return kHealthDead;
	if (poisonFlags&5) return kHealthPoison;
	if (uint64(health)*4<maximum) return kHealthDanger;
	if (uint64(health)*2<maximum) return kHealthCaution;
	return kHealthFine;
}
uint inventoryHealthRow(uint health,uint maximum,uint poisonFlags) {
	if(poisonFlags&5)return 3;
	if(uint64(health)*4<maximum)return 5;
	if(uint64(health)*2<maximum)return 2;
	return uint64(health)*4<uint64(maximum)*3 ? 1 : 0;
}
const char *healthConditionName(HealthCondition condition) {
	static const char *const names[]={"Dead","Danger","Caution","Fine","Poison"};
	return condition>=kHealthDead && condition<=kHealthPoison ? names[condition] : "Unknown";
}
static bool validPoint(const Math::Vector3d &p) {
	return fabsf(p.x())<100000 && fabsf(p.y())<100000 && fabsf(p.z())<100000;
}
// Source 0x499110 keeps +pi and rounds each arithmetic operation to float.
static float ordinaryHeading(float value) {
	volatile float turns=value*0.15915493667125702f;
	volatile float multiple=float(int(turns))*6.2831854820251465f;
	float result=value-multiple;
	if (value<0) result+=6.2831854820251465f;
	if (result>3.1415927410125732f) result-=6.2831854820251465f;
	return result;
}
bool advanceOrdinarySteering(EnemyActor &actor,float difference,float distanceSquared,float units,CampaignRandom &random) {
	if (!(fabsf(difference)<=3.141593f && distanceSquared>=0 && distanceSquared<1e10f && units>0 && units<=3 &&
	      fabsf(actor.yaw)<100000 && actor.turnRate>0 && actor.turnRate<1 && actor.pursuitClock>=0 && actor.pursuitClock<1e7f &&
	      actor.swayClock>=0 && actor.swayClock<1e7f && actor.swayPeriod>=0 && actor.swayPeriod<1e7f && (!actor.ordinaryLoopInitialized || actor.swayPeriod>0) &&
	      actor.ordinaryRestrictionClock>=0 && actor.ordinaryRestrictionClock<1e7f)) return false;
	EnemyActor next=actor; CampaignRandom rng=random;
	if (!next.ordinaryLoopInitialized) {
		next.swayClock=30+(rng.nextByte()>>1); next.ordinaryRestrictionClock=0;
		next.swayPeriod=30+(rng.nextByte()>>1);
		rng.nextByte(); // +0x168c: source also samples the reserved 150..239 timer.
		next.pursuitClock=0; next.ordinaryLoopInitialized=true;
	} else {
		next.swayClock+=units;
		if (next.swayClock>next.swayPeriod) { next.swayClock=0; next.swayPeriod=30+(rng.nextByte()>>1); }
	}
	next.ordinaryRestrictionClock+=units;
	float limit=0;
	if (next.ordinaryRestrictionClock>=90) {
		if (distanceSquared>202500 || (distanceSquared<=40000 && !(next.behavior&0x24))) limit=0.7853981852531433f;
		else if (distanceSquared>90000) limit=0.3490658700466156f;
	}
	const uint phase=uint(next.pursuitClock)%450/30;
	const float multiplier=phase==4 ? 2 : phase==9 ? 2.5999999046325684f : phase==12 ? 2.299999952316284f : phase==14 ? 2.799999952316284f : 1;
	const float rate=next.turnRate*multiplier;
	// The original clamps before multiplying by delta, then reduces an
	// unseen target's turn by 0.2. Clamping a delta-scaled cap is different.
	float turn=CLIP(difference,-rate,rate);
	if (!next.seesTarget) turn*=0.20000000298023224f;
	volatile float directed=turn*units; float yaw=next.yaw+directed;
	volatile float phaseAngle=next.swayClock*6.2831854820251465f;
	float sway=sinf(phaseAngle/next.swayPeriod)*0.05000000074505806f;
	if (next.seesTarget) {
		if (difference>=limit) {
			if (difference>limit) sway*=0.30000001192092896f-(difference-limit)*0.09549296647310257f;
		} else if (difference>-limit) sway=CLIP(sway+difference,-limit,limit)-difference;
		if (difference<-limit) sway*=0.30000001192092896f-(limit-difference)*0.09549296647310257f;
	}
	volatile float wandering=sway*units; yaw+=wandering;
	next.yaw=ordinaryHeading(yaw); next.pursuitClock+=units;
	actor=next; random=rng; return true;
}
bool advanceOrdinaryGait(EnemyActor &actor,float units) {
	if (!(actor.ordinaryBlend>=0 && actor.ordinaryBlend<=255 && units>0 && units<=3)) return false;
	float blend=actor.ordinaryBlend,step=0;
	if (actor.ordinaryFast) {
		if (blend>224) step=units;
		else step=(blend<=176 && blend>128 ? 3.0f : blend>176 ? 2.0f : 6.0f)*units;
		blend=254-step<=blend ? 255 : blend+step;
	} else {
		if (!blend) { actor.secondaryWeight=0; return true; }
		step=(blend<32 ? 1.0f : blend>=80 && blend<128 ? 3.0f : blend<80 ? 2.0f : 6.0f)*units;
		blend=blend<step ? 0 : blend-step;
	}
	actor.ordinaryBlend=blend; actor.secondaryWeight=uint(blend); return true;
}
bool requestOrdinaryAttack(EnemyActor &actor,const Math::Vector3d &target,CampaignRandom &random) {
	if (!validPoint(actor.position) || !validPoint(target) || !(fabsf(actor.yaw)<100000)) return false;
	const Math::Vector3d relative=target-actor.position;
	if (fabsf(relative.y())>5) return false; // Slope/climb profiles are separate.
	const float distance=relative.length(),angle=ordinaryHeading(ordinaryHeading(atan2f(relative.x(),relative.z()))-actor.yaw);
	const auto request=[&](uint state,uint parameter) { actor.controller=state; actor.requestedParameter=parameter; actor.actionInitialized=false; actor.actionSignals=0; };
	const auto swipe=[&]() { request(11,14+random.nextByte()%3); return true; };
	if (distance>120 && distance<200 && actor.behavior%3==0 && angle<0.7853981852531433f && angle>-0.7853981852531433f) return swipe();
	if (angle<1.0471975803375244f && angle>-1.0471975803375244f) {
		const uint side=random.nextByte()&1;
		if (!(distance<50 && (actor.behavior&3))) {
			if (distance<90) { request(15,side); return true; }
			if (distance<140) { request(15,side+2); return true; }
		}
	} else {
		if (distance>100 && distance<200 && (actor.behavior&3)) {
			if (angle>2.356194496154785f) { request(15,4); return true; }
			if (angle<-2.356194496154785f) { request(15,5); return true; }
		}
		if (angle>2.094395160675049f && distance<130) { request(11,10); return true; }
		if (angle<-2.094395160675049f && distance<130) { request(11,11); return true; }
		if (angle>1.0471975803375244f && distance<100) { request(11,12); return true; }
		if (angle<-1.0471975803375244f && distance<100) { request(11,13); return true; }
		return false;
	}
	if (distance<((actor.behavior&1) ? 120 : 80)) return swipe();
	return false;
}
bool advanceOpeningZombie(EnemyActor &actor, const EnemyModel &model,
		const Math::Vector3d &target, const Math::Vector3d &steering, bool visible, bool playerAlive,
		uint32 elapsed, CampaignRandom &random, Math::Vector3d &displacement) {
	if (!elapsed || actor.frozen || actor.motion>=model.motions.size() ||
	    !model.motions[actor.motion].frames || !(actor.frame>=0 && actor.frame<=model.motions[actor.motion].frames-1) ||
	    !validPoint(target) || !validPoint(steering) || !validPoint(actor.position) ||
	    !(fabsf(actor.yaw)<100000 && actor.scale>0 && actor.scale<10) ||
	    !actor.maxHealth || actor.health>actor.maxHealth) return false;
	EnemyActor next=actor; CampaignRandom rng=random; Math::Vector3d local,delta; float angle=0;
	if(next.combatPhase==3){
		//5EFCD0 still enters its corpse controller once. Its source query1
		//remains set; nested4712E0 may encounter it even though68CCC0 skips HP0.
		const bool changed=next.physicalBody.enter(OrdinaryZombieBody::kDead);
		if(changed){actor=next;displacement=Math::Vector3d();}return changed;
	}
	if(next.combatPhase==2)next.physicalBody.enter(OrdinaryZombieBody::kDown);
	else if(next.combatPhase==1&&!next.headFallPending)next.physicalBody.enter(OrdinaryZombieBody::kFalling);
	else if(next.controller==8)next.physicalBody.enter(OrdinaryZombieBody::kRecovering);
	const float ticks=MIN<uint32>(elapsed,100)*0.03f;
	// Shared actor681b60: temporary entry/hit protection expires independently
	// of motion state. 18000 and above are source sentinel values.
	if(next.hitInvulnerability>0 && next.hitInvulnerability<18000)
		next.hitInvulnerability=MAX(0.f,next.hitInvulnerability-ticks);
	const auto motion=[&](uint id) -> bool {
		if (id>=model.motions.size() || !model.motions[id].frames) return false;
		next.motion=id; next.frame=0; next.secondaryWeight=0; next.mirrored=false; return true;
	};
	if(next.headFallPending){
		const MotionClip &clip=model.motions[next.motion];
		float frame;
		// 5ec290's delayed head death keeps ticking the interrupted motion.
		// A stagger/grab is single-play: hold its endpoint while the death
		// timer expires instead of rejecting the whole actor update.
		if (clip.loopFrame>=0 && clip.loopFrame<int(clip.frames-1)) {
			if(!loopedPlanarRoot(clip,next.frame,ticks,local,angle,frame))return false;
		} else {
			frame=MIN(next.frame+ticks,float(clip.frames-1));
			if(!planarRootDelta(clip,next.frame,frame,false,local,angle))return false;
		}
		next.frame=frame;
		next.downTimer=MAX(0.0f,next.downTimer-ticks);
		if(!next.downTimer){
			next.headFallPending=false;next.downOrientation=0;
			if(!motion(18))return false;
		}
	} else if (next.combatPhase==2) {
		next.downTimer=MAX(0.0f,next.downTimer-ticks);
		if (!next.downTimer) {
			// Ordinary source get-up slots from 0x5eff00, not 117/118.
			if (!motion(next.downOrientation ? 10 : 9)) return false;
			next.combatPhase=0; next.controller=8;
		}
	} else if (next.combatPhase==1 || next.recoiling || next.controller==8 || (next.controller==3 && next.motion==29)) {
		const MotionClip &clip=model.motions[next.motion];
		const float end=MIN<float>(clip.frames-1,next.frame+ticks*(next.combatPhase==1 ? 1.1f : 1.0f));
		if (!planarRootDelta(clip,next.frame,end,false,local,angle)) return false;
		next.frame=end;
		if (end>=clip.frames-1) {
			if (next.combatPhase==1) {
				next.hitInvulnerability=0;
				if (!next.health) next.combatPhase=3; // Hold the actual fall's last pose.
				else { next.combatPhase=2; next.downTimer=90+rng.nextByte()%120; }
			} else {
				next.recoiling=false;next.actionInitialized=false;next.actionSignals=0;
				next.controller=1; next.pursuitInitialized=false;
				if (!motion(next.walkMotion)) return false;
				if(actor.controller==8)next.physicalBody.enter(OrdinaryZombieBody::kStanding);
			}
		}
	} else if (!next.health) return false;
	else if (next.controller==15) {
		// State 15 and its MSL hand-contact windows are shared by uEm10/uEm15.
		if (!advanceCrimsonGrab(next,model,elapsed,rng,delta)) return false;
	} else if (next.controller==3) {
		// 0x5f2de0: eating clip 28, noticed flag, rise 29; proximity <100.
		if ((next.activationFlags&0x80000000U) || (target-next.position).getSquareMagnitude()<10000) {
			if (!motion(29)) return false;
			next.activationFlags|=0x80000000U;
		} else next.frame=playbackFrame(model.motions[next.motion],next.frame+ticks);
	} else if (next.controller==0) {
		next.frame=playbackFrame(model.motions[next.motion],next.frame+ticks);
		if (playerAlive && crimsonIdleDetects(next.position,next.yaw,target,next.activationFlags)) {
			next.activationFlags|=0x80000000U;
			next.controller=1; next.pursuitInitialized=false;
		}
	} else if (next.controller==11) {
		if (!advanceCrimsonAttack(next,model,target,elapsed,rng,delta)) return false;
	} else if (next.controller==1) {
		if (!playerAlive) return false;
		if (!next.pursuitInitialized) {
			if (!motion(next.walkMotion)) return false;
			// Common setup initializes turn/behavior separately; fallback
			// keeps diagnostic actors constructed without the room initializer valid.
			if (!next.turnRate) { next.turnRate=6.2831854820251465f/(270+rng.nextByte()); next.behavior=rng.nextByte(); }
			if (!next.noticeDistanceSquared) { const uint range=(150+rng.nextByte())*2; next.noticeDistanceSquared=range*range; }
			next.secondaryMotion=next.walkMotion+100; next.secondaryFrame=0;
			next.pursuitInitialized=true; next.ordinaryLoopInitialized=false; next.actionInitialized=false;
		}
		const Math::Vector3d toward=steering-next.position,relative=target-next.position;
		const float difference=ordinaryHeading(ordinaryHeading(atan2f(toward.x(),toward.z()))-next.yaw);
		if (!advanceOrdinarySteering(next,difference,relative.getSquareMagnitude(),ticks,rng)) return false;
		float frame;
		if (!loopedRootTranslation(model.motions[next.motion],next.frame,ticks,local,frame)) return false;
		next.frame=frame;
		Math::Vector3d secondary;
		if (next.secondaryMotion>=model.motions.size() || !loopedRootTranslation(model.motions[next.secondaryMotion],next.secondaryFrame,ticks,secondary,frame)) return false;
		next.secondaryFrame=frame;
		if (!advanceOrdinaryGait(next,ticks)) return false;
		// Both authored walk tracks feed the existing skeletal blend.
		local+=(secondary-local)*(next.secondaryWeight/255.0f);
		next.seesTarget=visible;
		if (visible) requestOrdinaryAttack(next,target,rng);
		next.ordinaryFast=relative.getSquareMagnitude()<next.noticeDistanceSquared;
		rng.nextByte(); // 0x5f4bd0 shared vocal-interval sample, even without playback.

	} else return false;
	const float s=sinf(next.yaw),c=cosf(next.yaw);
	delta+=Math::Vector3d(local.x()*c+local.z()*s,local.y(),local.z()*c-local.x()*s)*next.scale;
	next.yaw=ordinaryHeading(next.yaw+angle);
	actor=next; random=rng; displacement=delta; return true;
}
} // namespace HD
} // namespace Reevengi
