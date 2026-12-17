/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/enemy.h"
namespace Reevengi {
namespace HD {
static bool idlePointValid(const Math::Vector3d &p) {
	return fabsf(p.x())<100000 && fabsf(p.y())<100000 && fabsf(p.z())<100000;
}
bool crimsonIdleDetects(const Math::Vector3d &feet, float yaw, const Math::Vector3d &target, uint32 flags) {
	if (!idlePointValid(feet) || !idlePointValid(target) || !(fabsf(yaw)<100000)) return false;
	const Math::Vector3d relative=target-feet;
	// 0x5f34db: an already-noticed actor or strict three-dimensional
	// distance below c447f8[EMS flags & 15] requests pursuit immediately.
	static const float distance[]={50,100,200,300,400,500,600,700,800,900,1000,1100,1200,1300,1400,1500};
	if ((flags&0x80000000U) || relative.length()<distance[flags&15]) return true;
	// Static constructor 0x436d00 -> cf7320: x +/-50, y 0..200,
	// z 0..500. 0x46d3b0 transforms its eight corners and 0x46d5a0
	// tests the player's feet against all six planes with radius 80.
	// This is a plane-expanded box, including its corners, not a cone
	// or a Euclidean sphere-to-box distance test. Boundaries are inclusive.
	const float s=sinf(yaw), c=cosf(yaw);
	const float x=relative.x()*c-relative.z()*s, z=relative.x()*s+relative.z()*c;
	return fabsf(x)<=130 && relative.y()>=-80 && relative.y()<=280 && z>=-80 && z<=580;
}
bool advanceCrimsonIdle(EnemyActor &actor, const Common::Array<MotionClip> &motions,
		const Math::Vector3d &target, bool weaponActionEntry, bool visible, uint32 elapsed, CampaignRandom &random) {
	if (actor.controller!=0 || actor.frozen || actor.waking || actor.combatPhase || !actor.health || !elapsed ||
	    !idlePointValid(actor.position) || !idlePointValid(target) || !(fabsf(actor.yaw)<100000) ||
	    motions.size()<=111 || motions[111].frames<30 || motions[111].loopFrame<0 ||
	    motions[111].loopFrame>=int(motions[111].frames-1) ||
	    (actor.idleInitialized && (actor.motion!=111 || !(actor.frame>=0 && actor.frame<=motions[111].frames-1)))) return false;
	EnemyActor next=actor; CampaignRandom rng=random;
	if (!next.idleInitialized) {
		// 0x5f3091: Crimson flags skip the ordinary zombie fidget timer.
		next.motion=111; next.frame=next.behavior%30; next.mirrored=false; next.pursuitClock=0;
		const uint notice=(200+rng.nextByte())*15/10;
		next.noticeDistanceSquared=notice*notice;
		rng.nextByte(); // The source still samples before writing its fixed idle turn rate.
		next.turnRate=0.017951957881450653f;
		next.visibilityGrace=150+rng.nextByte(); next.idleInitialized=true;
	}
	const float distanceSquared=(target-next.position).getSquareMagnitude();
	// 0x69e3da: primary 1/substate 6/action 2/parameter 0 is player
	// detection state 5. Knife initialization then changes parameter to 1
	// (detection state 6), so only its entry signals notice. Close notice bypasses
	// visibility; more distant notice requires the model-to-model ray.
	if (weaponActionEntry) {
		bool noticed=false;
		if (distanceSquared<40000) noticed=!(rng.nextByte()&1);
		else if (distanceSquared<250000) noticed=!(rng.nextByte()&3);
		else if (visible && distanceSquared<640000) noticed=!(rng.nextByte()&7);
		else if (visible && distanceSquared<1440000) noticed=!(rng.nextByte()&15);
		if (noticed) next.activationFlags|=0x80000000U;
	}
	if (crimsonIdleDetects(next.position,next.yaw,target,next.activationFlags)) {
		next.activationFlags|=0x80000000U; next.controller=1; next.requestedParameter=0;
		next.pursuitInitialized=false; next.actionInitialized=false;
	}
	// The original tail samples a 300..570-unit interval on every call
	// before consulting the shared idle-vocalization timer (0x4eb040).
	// Keep this RNG call; shared vocal playback is a separate pending binding.
	rng.nextByte();
	const float units=MIN<uint32>(elapsed,100)*0.03f;
	next.attackCooldown=MAX(0.0f,next.attackCooldown-units);
	next.frame=playbackFrame(motions[111],next.frame+units);
	actor=next; random=rng; return true;
}
} // namespace HD
} // namespace Reevengi
