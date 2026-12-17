/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/enemy.h"
namespace Reevengi {
namespace HD {
bool crimsonZombieModel(const Common::String &name) { return name=="em50" || name=="em51" || name=="em52" || name=="em55" || name=="em1b"; }
bool ordinaryZombieModel(const Common::String &name) {
	return name=="em10" || name=="em11" || name=="em12" || name=="em15";
}

bool ordinaryZombieProfile(uint stage, uint room, uint persistentId, const Common::String &name) {
 if(stage==4 && room==6)return persistentId==575&&name=="em15";
 if(stage==4 && room==2)return persistentId==530&&name=="em11";
 if(stage==4 && room==1)return persistentId==529&&name=="em11";
 if(stage==3 && room==0x13)return persistentId==429 && name=="em15";
 if(stage==2 && room==0x1c)return ((persistentId==138 || persistentId==139) && name=="em10") || (persistentId==147 && name=="em11");
	if(stage==1 && room==14)return (persistentId==519 && name=="em11") || (persistentId==520 && name=="em12");
	if(stage==1 && room==9)return (persistentId==132 && name=="em10") ||
		(persistentId==128 && name=="em11") || (persistentId==129 && name=="em10") ||
		(persistentId==130 && name=="em12") || (persistentId==131 && name=="em11");
	if(stage==1 && room==10)return (persistentId==521 && name=="em11") ||
		((persistentId==0 || persistentId==129 || persistentId==132) && name=="em10");
	if(stage==2 && room==4)return ((persistentId==20 || persistentId==523) && name=="em11") ||
		(persistentId==24 && name=="em10") || (persistentId==25 && name=="em15");
	if(stage==2 && room==8)return persistentId==524 && name=="em15";
	return (stage==1 && room==7 && persistentId==140 && name=="em10") ||
		(stage==2 && room==7 && ((persistentId==522 && name=="em10") || (persistentId==523 && name=="em11") || (persistentId==524 && name=="em15"))) ||
		(stage==2 && room==0x13 && ((persistentId==26 && name=="em11") || (persistentId==27 && name=="em10"))) ||
		(stage==2 && room==14 && persistentId==134 && name=="em10") ||
		(stage==2 && room==2 && persistentId==258 && name=="em11") ||
		(stage==1 && room==3 && persistentId==18 && (name=="em10" || name=="em15")) ||
		(stage==2 && room==15 && ((persistentId==134 && name=="em10") || (persistentId==135 && name=="em12")));
}

void rememberZombieAwareness(const EnemyActor &actor, ProgressState &progress) {
	if(actor.dog.active || actor.frozen || actor.waking)return;
	if((actor.activationFlags&0x80000000U) || actor.controller==1 || actor.controller==11 ||
	   actor.controller==13 || actor.controller==14 || actor.controller==15 || actor.recoiling)
		progress.markZombieAlerted(actor.persistentId);
}
void restoreZombieAwareness(EnemyActor &actor, const ProgressState &progress) {
	if(actor.dog.active || !actor.health || actor.frozen || actor.waking || actor.combatPhase ||
	   !progress.zombieAlerted(actor.persistentId))return;
	actor.activationFlags|=0x80000000U;
	// Standing actors enter pursuit on the first simulation update, without
	// another idle detection interval. Authored eating/get-up entries still run.
	if(actor.controller==0){actor.controller=1;actor.pursuitInitialized=false;actor.actionInitialized=false;}
}

void CampaignRandom::seed(uint32 value) {
	// Source 0x6beb30, including its 100-round seed mixer.
	uint32 a=value^0x00ac9365U, b=0x1f123bb5U, c=0x159a55e5U, d=0x05491333U;
	for (uint i=0;i<100;++i) {
		words[0]=c; words[1]=b; words[2]=d; c=b; b=d;
		a^=0x65ac9365U>>(a&3);
		a^=((a^(a>>1))>>3)^(((a<<1)^a)<<3);
		const uint32 t=(a<<15)^a; d=((((d>>17)^t)>>4)^d^t); words[3]=d;
	}
}

uint32 CampaignRandom::next() {
	const uint32 t=words[0]^(words[0]<<15), value=(((words[3]>>17)^t)>>4)^words[3]^t;
	words[0]=words[1]; words[1]=words[2]; words[2]=words[3]; words[3]=value; return value;
}

static float wrappedHeading(float value) {
	value=fmodf(value+float(M_PI),float(2*M_PI)); if (value<0) value+=float(2*M_PI); return value-float(M_PI);
}

float crimsonTurnMultiplier(float clock) {
	if (!(clock>=0 && clock<10000000)) return 0;
	const uint phase=uint(clock)%300/30;
	return phase==3 ? 7 : phase==4 ? 8 : phase==7 ? 6 : 5;
}

static void crimsonAttackRequest(EnemyActor &actor, const Math::Vector3d &target, CampaignRandom &random) {
	const Math::Vector3d relative=target-actor.position;
	const float distance=relative.length(), angle=wrappedHeading(atan2f(relative.x(),relative.z())-actor.yaw);
	// Intact, standing Crimson branch of 0x5eb250. Requests preserve the
	// original substate/parameter; attack/grapple execution is still separate.
	if (fabsf(relative.y())>5) return;
	auto request=[&](uint state,uint parameter) { actor.controller=state; actor.requestedParameter=parameter; };
	if (distance>120 && distance<200 && actor.behavior%3==0 && fabsf(angle)<float(M_PI/4)) {
		request(11,14+random.nextByte()%3); return;
	}
	if (fabsf(angle)<float(M_PI/3)) {
		const uint side=random.nextByte()&1;
		if (!(distance<50 && (actor.behavior&3))) {
			if (distance<90) { request(15,side); return; }
			if (distance<140) { request(15,side+2); return; }
		}
	} else {
		if (distance>100 && distance<200 && (actor.behavior&3)) {
			if (angle>float(3*M_PI/4)) { request(15,4); return; }
			if (angle<float(-3*M_PI/4)) { request(15,5); return; }
		}
		if (angle>float(2*M_PI/3) && distance<130) { request(11,10); return; }
		if (angle<float(-2*M_PI/3) && distance<130) { request(11,11); return; }
		if (angle>float(M_PI/3) && distance<100) { request(11,12); return; }
		if (angle<float(-M_PI/3) && distance<100) { request(11,13); return; }
	}
	if (distance<((actor.behavior&1) ? 120 : 80)) request(11,14+random.nextByte()%3);
}

bool advanceCrimsonPursuit(EnemyActor &actor, const Common::Array<MotionClip> &motions,
		const Math::Vector3d &target, bool visible, uint32 elapsed, CampaignRandom &random, Math::Vector3d &displacement,
		const Math::Vector3d *steeringTarget) {
	const Math::Vector3d steering=steeringTarget ? *steeringTarget : target;
	if (actor.controller!=1 || actor.waking || actor.frozen || !elapsed || actor.walkMotion>=motions.size() ||
	    !(fabsf(target.x())<100000 && fabsf(target.y())<100000 && fabsf(target.z())<100000) ||
	    !(fabsf(steering.x())<100000 && fabsf(steering.y())<100000 && fabsf(steering.z())<100000) ||
	    !(fabsf(actor.position.x())<100000 && fabsf(actor.position.y())<100000 && fabsf(actor.position.z())<100000) ||
	    !(fabsf(actor.yaw)<100000 && actor.scale>0 && actor.scale<10)) return false;
	Math::Vector3d checkedRoot; float checkedFrame;
	if (!loopedRootTranslation(motions[actor.walkMotion],0,0,checkedRoot,checkedFrame) ||
	    (actor.pursuitInitialized && (actor.motion!=actor.walkMotion || !(actor.frame>=0 && actor.frame<=motions[actor.walkMotion].frames-1)))) return false;
	EnemyActor next=actor; CampaignRandom rng=random;
	if (!next.pursuitInitialized) {
		next.motion=next.walkMotion; next.frame=0; next.pursuitClock=0; next.mirrored=false;
		next.turnRate=float(2*M_PI)/(270+rng.nextByte()); next.behavior=rng.nextByte();
		const uint notice=(150+rng.nextByte())*2; next.noticeDistanceSquared=notice*notice;
		next.swayClock=30+(rng.nextByte()>>1); next.swayPeriod=30+(rng.nextByte()>>1);
		rng.nextByte(); // Entry 1's ordinary-sway period; Crimson sway is zero.
		next.pursuitInitialized=true;
	}
	if (!(next.pursuitClock>=0 && next.pursuitClock<10000000 && next.turnRate>0 && next.turnRate<1)) return false;
	Math::Vector3d movement; float remaining=MIN<uint32>(elapsed,100)*0.03f;
	while (remaining>0.00001f && next.controller==1) {
		const float ticks=MIN(remaining,1.0f); remaining-=ticks;
		const Math::Vector3d relative=target-next.position;
		const Math::Vector3d toward=steering-next.position;
		const float angle=wrappedHeading(atan2f(toward.x(),toward.z())-next.yaw);
		next.attackCooldown=MAX(0.0f,next.attackCooldown-ticks);
		if (fabsf(angle)>float(M_PI*0.8) && toward.length()>300 && next.attackCooldown==0) {
			next.controller=13; next.requestedParameter=0;
		}
		next.swayClock+=ticks;
		if (next.swayClock>next.swayPeriod) { next.swayClock=0; next.swayPeriod=30+(rng.nextByte()>>1); }
		const float rate=next.turnRate*crimsonTurnMultiplier(next.pursuitClock)*(next.seesTarget ? 1.0f : 0.2f);
		next.yaw=wrappedHeading(next.yaw+CLIP(angle,-rate*ticks,rate*ticks));
		Math::Vector3d local; float frame;
		if (!loopedRootTranslation(motions[next.walkMotion],next.frame,ticks,local,frame)) return false;
		const float s=sinf(next.yaw), c=cosf(next.yaw);
		const Math::Vector3d step=Math::Vector3d(local.x()*c+local.z()*s,local.y(),local.z()*c-local.x()*s)*next.scale;
		next.frame=frame;
		if (uint(next.pursuitClock)%300>=270 && relative.length()<400) {
			next.controller=11; next.requestedParameter=14+rng.nextByte()%3;
		}
		next.pursuitClock+=ticks;
		// The original visibility flag is updated after this substate's turn.
		next.seesTarget=visible;
		if (next.controller==1 && visible) crimsonAttackRequest(next,target,rng);
		next.position+=step; movement+=step;
	}
	// The engine applies this candidate displacement through room collision
	// before publishing it. Keep simulation helpers independent of geometry.
	next.position=actor.position; actor=next; random=rng; displacement=movement; return true;
}

bool mirrorWakeEligible(uint stage, uint room, const CampaignFlags &flags) {
	return stage==2 && room==0x14 && flags.get(3,0xd7) && !flags.get(1,0x2f);
}

static bool advanceCrimsonAttempt(EnemyActor &actor, const EnemyModel &model, const Math::Vector3d *target, uint32 elapsed,
		CampaignRandom &random, Math::Vector3d &displacement) {
	const bool attack=target!=nullptr;
	// Source5f2780 action2 is the noticed doorway lunge, clip48. It
	// follows primary8/1 and must finish before normal pursuit takes over.
	const bool entry=attack && ordinaryZombieModel(model.name) && actor.requestedParameter==2;
	if (actor.controller!=(attack ? 11U : 15U) || (attack ? !entry && (actor.requestedParameter<10 || actor.requestedParameter>16) : actor.requestedParameter>5) ||
	    actor.waking || actor.frozen || !elapsed ||
	    !(fabsf(actor.yaw)<100000 && actor.scale>0 && actor.scale<10)) return false;
	if (attack && !(fabsf(target->x())<100000 && fabsf(target->y())<100000 && fabsf(target->z())<100000 &&
	    fabsf(actor.position.x())<100000 && fabsf(actor.position.y())<100000 && fabsf(actor.position.z())<100000)) return false;
	EnemyActor next=actor; CampaignRandom rng=random;
	const uint grabs[]={121,121,120,120,122,122}, attacks[]={136,136,135,135,131,134,137};
	const bool grabMirrors[]={true,false,false,true,true,false}, attackMirrors[]={false,true,false,true,false,false,false};
	const uint grabCancel[]={44,44,39,39,50,50}, attackCancel[]={40,40,35,35,33,27,38};
	const uint parameter=entry ? 0:next.requestedParameter-(attack ? 10 : 0), motion=entry ? 48:attack ? attacks[parameter] : grabs[parameter];
	const bool mirror=entry ? false:attack ? attackMirrors[parameter] : grabMirrors[parameter];
	const uint cancel=entry ? 255:attack ? attackCancel[parameter] : grabCancel[parameter];
	if (motion>=model.motions.size() || motion>=model.signals.size() || !model.motions[motion].frames || model.signals[motion].empty()) return false;
	const MotionClip &clip=model.motions[motion];
	if (!next.actionInitialized) {
		next.motion=motion; next.frame=0; next.secondaryWeight=0; next.mirrored=mirror; next.actionInitialized=true; next.actionRoot=Math::Vector3d();
		// State 11's 0x400000 branch chooses recovery once on entry.
		next.actionCanRecover=attack && rng.nextByte()<(ordinaryZombieModel(model.name) ? 0x40 : 0x80);
		if (attack && ordinaryZombieModel(model.name) && (*target-next.position).getSquareMagnitude()>40000) next.actionCanRecover=false;
	} else if (next.motion!=motion || next.mirrored!=mirror) return false;
	if (!(next.frame>=0 && next.frame<=clip.frames-1)) return false;
	Math::Vector3d movement; next.actionSignals=0;
	// 0x5f2530 / 0x5f2780: grabs roll recovery per update; swipes use
	// their entry decision. Contact/player reactions are still separate.
	const bool finished=next.frame>=clip.frames-1;
	const bool recover=actor.actionInitialized && (attack ? next.actionCanRecover : rng.nextByte()<0x40) && next.frame>cancel;
	if (finished || recover) {
		next.controller=1; next.requestedParameter=0; next.actionInitialized=false;
		next.pursuitInitialized=false;
		if (ordinaryZombieModel(model.name)) next.ordinaryBlend=attack && recover ? 96 : 0;
	} else {
		const float end=MIN(next.frame+MIN<uint32>(elapsed,100)*0.03f,float(clip.frames-1));
		const Common::Array<EnemyModel::Signal> &signals=model.signals[motion];
		if (attack && actor.actionInitialized) {
			bool trackTarget=false;
			for (uint i=0;i<signals.size();++i) if (signals[i].frame==uint(next.frame)) trackTarget=(signals[i].flags&2)!=0;
			// 0x5f280d..0x5f28e6: only the authored bit-2 window may
			// steer; its cap is the prior root displacement times 0.15.
			if (trackTarget) {
				const Math::Vector3d relative=*target-next.position;
				const float angle=wrappedHeading(atan2f(relative.x(),relative.z())-next.yaw), rate=next.actionRoot.length()*(ordinaryZombieModel(model.name) ? 0.03f : 0.15f);
				if (!(rate>=0 && rate<100000)) return false;
				next.yaw=wrappedHeading(next.yaw+CLIP(angle,-rate,rate));
			}
		}
		Math::Vector3d local; float turn;
		if (!planarRootDelta(clip,next.frame,end,next.mirrored,local,turn)) return false;
		const float s=sinf(next.yaw), c=cosf(next.yaw);
		movement=Math::Vector3d(local.x()*c+local.z()*s,local.y(),local.z()*c-local.x()*s)*next.scale;
		next.actionRoot=movement;
		next.yaw=wrappedHeading(next.yaw+turn);
		// Preserve every crossed contact marker even at the capped 3-frame
		// update size. These are source animation signals, not collision hits.
		for (uint i=0;i<signals.size();++i)
			if (signals[i].frame>=uint(next.frame) && signals[i].frame<=uint(end)) next.actionSignals|=signals[i].flags;
		next.frame=end;
	}
	next.attackCooldown=MAX(0.0f,next.attackCooldown-MIN<uint32>(elapsed,100)*0.03f);
	actor=next; random=rng; displacement=movement; return true;
}

bool advanceCrimsonGrab(EnemyActor &actor, const EnemyModel &model, uint32 elapsed,
		CampaignRandom &random, Math::Vector3d &displacement) {
	return advanceCrimsonAttempt(actor,model,nullptr,elapsed,random,displacement);
}

bool advanceCrimsonAttack(EnemyActor &actor, const EnemyModel &model, const Math::Vector3d &target,
		uint32 elapsed, CampaignRandom &random, Math::Vector3d &displacement) {
	return advanceCrimsonAttempt(actor,model,&target,elapsed,random,displacement);
}

bool advanceCrimsonTurn(EnemyActor &actor, const EnemyModel &model, const Math::Vector3d &target,
		uint32 elapsed, CampaignRandom &random, Math::Vector3d &displacement) {
	if ((actor.controller!=13 && actor.controller!=14) || actor.requestedParameter!=0 || actor.waking || actor.frozen || !elapsed ||
	    !(fabsf(actor.yaw)<100000 && actor.scale>0 && actor.scale<10 && actor.attackCooldown>=0 && actor.attackCooldown<100000) ||
	    !(fabsf(target.x())<100000 && fabsf(target.y())<100000 && fabsf(target.z())<100000 &&
	      fabsf(actor.position.x())<100000 && fabsf(actor.position.y())<100000 && fabsf(actor.position.z())<100000)) return false;
	EnemyActor next=actor; CampaignRandom rng=random;
	const bool turning=actor.controller==13;
	if (!next.actionInitialized) {
		next.motion=turning ? ((rng.nextByte()&1) ? 129 : 139) : 115;
		next.frame=0; next.mirrored=false; next.actionInitialized=true; next.actionSignals=0; next.actionRoot=Math::Vector3d();
		if (turning) next.attackCooldown=150;
	} else if (next.mirrored || (turning ? next.motion!=129 && next.motion!=139 : next.motion!=115)) return false;
	if (next.motion>=model.motions.size()) return false;
	const MotionClip &clip=model.motions[next.motion];
	if (clip.frames<2 || !(next.frame>=0 && next.frame<=clip.frames-1)) return false;
	const float ticks=MIN<uint32>(elapsed,100)*0.03f;
	Math::Vector3d movement;
	if (turning && next.frame>=clip.frames-1) {
		// 0x5f1cff: Crimson finishes into state 14 three times out of four.
		next.controller=(rng.nextByte()&3) ? 14 : 1;
		next.actionInitialized=false; next.pursuitInitialized=false;
	} else {
		if (!turning && actor.actionInitialized) {
			// State 14/phase 2: source 0x5f3a83..0x5f3b9f. The
			// native player is not held by another enemy (primary state 5),
			// so this follow-up returns to pursuit after its entry update.
			const Math::Vector3d relative=target-next.position;
			const float angle=wrappedHeading(atan2f(relative.x(),relative.z())-next.yaw), rate=0.104719758f*ticks;
			next.yaw=wrappedHeading(next.yaw+CLIP(angle,-rate,rate));
			if (relative.length()<400) rng.nextByte(); // Nearby follow-up choice, then overwritten by the free-player exit.
			next.controller=1; next.actionInitialized=false; next.pursuitInitialized=false;
		}
		Math::Vector3d local; float frame, turn=0;
		if (turning) {
			frame=MIN(next.frame+ticks,float(clip.frames-1));
			if (!planarRootDelta(clip,next.frame,frame,false,local,turn)) return false;
		} else if (!loopedRootTranslation(clip,next.frame,ticks,local,frame)) return false;
		const float s=sinf(next.yaw), c=cosf(next.yaw);
		movement=Math::Vector3d(local.x()*c+local.z()*s,local.y(),local.z()*c-local.x()*s)*next.scale;
		next.actionRoot=movement; next.frame=frame; next.yaw=wrappedHeading(next.yaw+turn);
	}
	if (turning) rng.nextByte(); // Source 0x5f1e12 consumes this for the sound timer even without a sound this update.
	next.attackCooldown=MAX(0.0f,next.attackCooldown-ticks);
	actor=next; random=rng; displacement=movement; return true;
}

bool startZombieWake(EnemyActor &actor, const Common::Array<MotionClip> &motions) {
	// The source setting-15 actor has controller scratch value 1. The
	// Crimson get-up branch therefore selects +0x16b4, clip 0x76 (118).
	if (!actor.frozen || actor.motion!=10 || motions.size()<=118 || !motions[118].frames || !motions[111].frames) return false;
	actor.motion=118; actor.frame=0; actor.frozen=false; actor.waking=true; actor.controller=8; return true;
}

bool zombieGetUpMovement(const EnemyActor &actor, const MotionClip &clip, const Math::Vector3d &target,
		uint32 elapsed, float &yaw, Math::Vector3d &displacement) {
	if (!actor.waking || actor.frozen || (actor.motion!=117 && actor.motion!=118) || !elapsed || !clip.frames ||
	    !(fabsf(actor.yaw)<100000 && actor.scale>0 && actor.scale<10) ||
	    !(fabsf(actor.position.x())<100000 && fabsf(actor.position.y())<100000 && fabsf(actor.position.z())<100000) ||
	    !(fabsf(target.x())<100000 && fabsf(target.y())<100000 && fabsf(target.z())<100000)) return false;
	const float ticks=MIN<uint32>(elapsed,100)*0.03f;
	Math::Vector3d local;
	if (!rootTranslationDelta(clip,actor.frame,MIN(actor.frame+ticks,float(clip.frames-1)),local)) return false;
	// Substate 8's Crimson branch: 0x5f4096..0x5f4117. The original
	// 0x680ff0 clamps the wrapped heading difference to 0.02094395/tick.
	float turn=0;
	const Math::Vector3d toward=target-actor.position;
	if (toward.x()*toward.x()+toward.z()*toward.z()>0.00001f) {
		turn=atan2f(toward.x(),toward.z())-actor.yaw;
		turn=fmodf(turn+float(M_PI),float(2*M_PI)); if (turn<0) turn+=float(2*M_PI); turn-=float(M_PI);
		turn=CLIP(turn,-0.02094395086f*ticks,0.02094395086f*ticks);
	}
	float nextYaw=fmodf(actor.yaw+turn+float(M_PI),float(2*M_PI)); if (nextYaw<0) nextYaw+=float(2*M_PI); nextYaw-=float(M_PI);
	const float s=sinf(nextYaw), c=cosf(nextYaw);
	displacement=Math::Vector3d(local.x()*c+local.z()*s,local.y(),local.z()*c-local.x()*s)*actor.scale;
	yaw=nextYaw; return true;
}

bool poseEnemy(const EnemyModel &model, EnemyActor &actor, Common::String &error, uint32 elapsed) {
	if (!(actor.scale>0 && actor.scale<10) || actor.motion>=model.motions.size()) { error="Invalid enemy pose state"; return false; }
	if (actor.secondaryWeight && actor.secondaryMotion>=model.motions.size()) { error="Invalid secondary enemy motion"; return false; }
	if (actor.tertiaryWeight && actor.tertiaryMotion>=model.motions.size()) { error="Invalid tertiary enemy motion"; return false; }
	Common::Array<Math::Vector3d> pose;
	Common::Array<Math::Matrix4> world;
	const MotionClip *secondary=actor.secondaryWeight ? &model.motions[actor.secondaryMotion] : nullptr;
	const MotionClip *tertiary=actor.tertiaryWeight ? &model.motions[actor.tertiaryMotion] : nullptr;
	if (!posePlayer(model.mesh,model.bones,&model.motions[actor.motion],actor.frame,pose,error,actor.mirrored,&world,
	                secondary,actor.secondaryFrame,actor.secondaryWeight,
	                tertiary,actor.tertiaryFrame,actor.tertiaryWeight)) return false;
	if(!poseEnemyChain(model,actor,world,pose,elapsed,error))return false;
	for (uint i=0;i<pose.size();++i) pose[i]*=actor.scale;
	bool found[2]={}; Math::Vector3d hands[2];
	for (uint b=0;b<model.bones.size();++b) {
		const uint id=model.bones[b].animationId; if (id!=9 && id!=14) continue;
		Math::Vector3d point; world[b].transform(&point,true); point*=actor.scale;
		const float s=sinf(actor.yaw), c=cosf(actor.yaw); const uint side=id==9 ? 0 : 1;
		hands[side]=actor.position+Math::Vector3d(point.x()*c+point.z()*s,point.y(),point.z()*c-point.x()*s); found[side]=true;
	}
	actor.handsValid=found[0] && found[1]; actor.hands[0]=hands[0]; actor.hands[1]=hands[1];
	Common::Array<Math::Vector3d> normals;
	if(!poseNormals(model.mesh,model.bones,world,normals))normals=model.mesh.normals;
	actor.normalPose=normals;actor.pose=pose; actor.bonePose=world; return true;
}

bool advanceEnemyPresentation(EnemyActor &actor, const Common::Array<MotionClip> &motions, uint32 elapsed) {
	if (actor.frozen || !elapsed || actor.motion>=motions.size() || !motions[actor.motion].frames ||
	    !(actor.frame>=0 && actor.frame<=10000)) return false;
	if (actor.waking && ((actor.motion!=117 && actor.motion!=118) || motions.size()<=111 || !motions[111].frames)) return false;
	const float next=actor.frame+MIN<uint32>(elapsed,100)*0.03f;
	if (actor.waking && next>=motions[actor.motion].frames-1) {
		actor.motion=111; actor.frame=0; actor.waking=false; actor.controller=1;
		if (actor.physicalBody.bound) actor.physicalBody.enter(OrdinaryZombieBody::kStanding);
		return true;
	}
	const float frame=actor.waking ? next : playbackFrame(motions[actor.motion],next);
	if (frame==actor.frame) return false;
	actor.frame=frame; return true;
}

void stairwellEnemyPatterns(const CampaignFlags &flags,uint configuration,Common::Array<uint> &patterns) {
 patterns.clear();if(configuration>3 || flags.get(3,69))return;
 // Source4b0800/47ec90: pattern0 is unconditional, the other two
 // are individual pattern spawns selected by original difficulty configuration.
 patterns.push_back(0);
 if(!flags.get(1,8))patterns.push_back(configuration==2 ? 10 : 1);
 if(configuration!=0 && configuration!=3 && ((!flags.get(1,146) && !flags.get(1,153)) || flags.get(1,145)))patterns.push_back(configuration==2 ? 11 : 2);
}
int enemyPattern(uint stage, uint room, const CampaignFlags &flags, uint configuration) {
	if(configuration>3)return -1;
 if(stage==4 && room==1)return flags.get(1,178) ? 0 : -1;
 // r30062b560 fallback/revisits. The first r11b approach can defer this
 // pattern to AEV2/event103 and original scene e300_01 in the room owner.
 if(stage==3 && room==0)return 0;
 // r3134bd0a0: Lisa's completed encounter (1/45), not crank collection,
 // releases the original forest zombie. Never manufacture completion here.
 if(stage==3 && room==0x13)return flags.get(1,45) ? 0:-1;
	const bool easy=configuration==0 || configuration==3;
	// 4ad140 restores the encountered Cerberus on returns before the Helmet
	// milestone. Its first entrance remains owned by event107, not this selector.
	if(stage==1 && room==0x1a)return flags.get(1,175) && !flags.get(3,69) ? 1:-1;
	// cRoom10e/4a91d0: closed individual pattern2/index0;
	// opened reload chooses (17,1,20) by original difficulty.
	if(stage==1 && room==14)return flags.get(1,141) ? (easy ? 17:configuration==2 ? 20:1):2;
	// Original cRoom109 post-drain/revisit selections. First drain's
	// dormant tub body is created explicitly by event119, not on room entry.
	if(stage==1 && room==9){
		if(flags.get(3,69))return -1; // Later Hunters require their own controller.
		if(flags.get(1,35))return flags.get(1,36) ? (easy ? 18:2) : (easy ? 20:4);
		return flags.get(1,36) && !flags.get(1,173) ? (easy ? 21:8) : -1;
	}
	// 4a6e20, ordinary Chris standard-game corridor, before Helmet revisit.
	if(stage==1 && room==10){
		if(flags.get(3,69))return -1;
		return flags.get(1,142) ? (easy ? 18:2) : (easy ? 16:0);
	}
	// 4aeb80/4af020: the Richard outcome changes idle/pursuit placement;
	// independent window events7/8 add their own persistent identities.
	if(stage==2 && room==4){
		const bool outcome=flags.get(0,98) || flags.get(0,99);
		if(flags.get(1,8))return flags.get(1,7) ? (easy ? 10:6) : (easy ? 12 : outcome ? 5:2);
		if(flags.get(1,7))return easy ? 11 : (!flags.get(3,69) && flags.get(4,16) ? 7:4);
		if(easy)return -1;
		if(!flags.get(3,69) && flags.get(4,16))return outcome ? 8:1;
		return outcome ? 3:0;
	}
	// 4b0b50: east stair-side supply room is empty on Easy/Very Easy.
	if(stage==2 && room==8)return !easy && flags.get(1,150) ? 0:-1;
	if(stage==1 && room==7 && flags.get(1,46))return easy ? 16:0;
	// cRoom2074b0800 creates individual patterns; the scene composer adds1.
 if(stage==2 && room==7 && configuration<=3 && !flags.get(3,69))return 0;
	// cRoom213 shared4b4d90 unconditionally selects EMS pattern0.
	if(stage==2 && room==0x13)return 0;
	// r103's first visit is owned by event 0x70, not an EMS pattern.
	// After the reveal, the ordinary configuration-0 reload selects 4.
	if (stage==1 && room==3 && configuration==0 && flags.get(1,3) && !flags.get(1,6) && !flags.get(1,0x10)) return 4;
	// cRoom20e shared4b3230: original cupboard actor before its room switch.
	if(stage==2 && room==14 && !flags.get(1,39) && !flags.get(1,9))return 0;
	// cRoom202 shared4adec0: Chris pattern0/2; statue collection switches profiles.
	if(stage==2 && room==2 && configuration==0 && !flags.get(3,69))return flags.get(1,63) ? 2 : 0;
	// cRoom20f: event102 owns the first alcove spawn (pattern16),
	// gated by cuts2/5. Reload profiles use the shelf and cupboard flags.
	if (stage==2 && room==15 && configuration==0) {
		if (flags.get(1,39)) return flags.get(1,33) ? 20 : 19;
		return flags.get(1,33) ? 17 : -1;
	}
	if (configuration>3 || stage!=2 || room!=0x14) return -1;
	// cRoom214: bank-1 bit 0x2f selects the post-event spawn. The
	// original three pattern arguments are (18,2,2) or (19,3,3).
	const bool later=flags.get(1,0x2f);
	return (configuration==0 || configuration==3 ? 18 : 2)+int(later);
}

bool zombiePresentation(uint family, const EnemySpawn &spawn, ZombiePresentation &out) {
 // uEm1b5ba7c0/5ba970: crypt elder, independent model and parts.
 if(family==34){
  if(spawn.type!=11 || spawn.setting!=10 || spawn.flags!=0x400)return false;
  ZombiePresentation parsed;parsed.archive=parsed.model="em1b";
  for(uint group:{1U,10U,25U,35U,40U})parsed.groups.push_back(group);
  parsed.idle=parsed.initialMotion=111;parsed.walk=113;parsed.initialController=1;out=parsed;return true;
 }
	const bool crimson=spawn.setting==10 || spawn.setting==13 || spawn.setting==15;
	const bool snappedNoose=family==32 && spawn.type==1 && spawn.number==0 && fabsf(spawn.position.y()+0.249405f)<0.05f;
	if ((family!=20 && family!=32) || (spawn.type!=0 && !(family==32 && (spawn.type==5 || (spawn.type==1 && (crimson || spawn.setting==0 || spawn.setting==3 || spawn.setting==4)))) && !(family==20 && (spawn.type==1 || spawn.type==2))) || spawn.setting>15) return false;
	if (family==32 && !crimson && ((spawn.setting>1 && spawn.setting!=3 && spawn.setting!=4) || (spawn.flags&0x2000))) return false;
	if (family==20 && !crimson && (spawn.type==1 || spawn.type==2) && spawn.setting!=0 && spawn.setting!=3) return false;
	ZombiePresentation parsed; parsed.archive="em10"; parsed.model=crimson ? "em50" : "em10";
	// uEm10's original +0x110 visibility mask, not an all-parts mesh.
	parsed.groups.push_back(1); parsed.groups.push_back(10); parsed.groups.push_back(crimson ? 25 : 23);
	parsed.groups.push_back(crimson ? 35 : 33); parsed.groups.push_back(41);
	if(crimson && spawn.type){
		// 5b9000/5b90f0 and 5ba110/5ba1e0 preserve the corpse's
		// body variant when setting 10, 13 or 15 selects its Crimson mesh.
		parsed.groups.clear();parsed.groups.push_back(1);
		if(spawn.type==1){parsed.archive="em11";parsed.model="em51";parsed.groups.push_back(21);}
		else if(spawn.type==2){parsed.archive="em12";parsed.model="em52";parsed.groups.push_back(10);}
		else {parsed.archive="em15";parsed.model="em55";parsed.groups.push_back(10);parsed.groups.push_back(21);}
		parsed.groups.push_back(25);
		if(spawn.type==5){parsed.groups.push_back(30);parsed.groups.push_back(31);}
		parsed.groups.push_back(35);
		if(spawn.type==2 || spawn.type==5)parsed.groups.push_back(40);
		parsed.groups.push_back(41);
		if(snappedNoose)parsed.groups.push_back(4);
	}
	uint gait=(spawn.flags>>10)&3;
	if (spawn.flags&0x4000) gait+=4;
	const uint normalWalk[]={5,4,6,7,2,3}, crimsonWalk[]={112,113,114,112,112,112};
	parsed.idle=crimson ? 111 : 0;
	parsed.walk=gait<6 ? (crimson ? crimsonWalk[gait] : normalWalk[gait]) : (crimson ? 112 : 5);
	if (family==20 && (spawn.setting==0 || spawn.setting==3 || (spawn.type==0 && spawn.setting==4))) {
		// 0x5e72d0: ordinary idle or pursuit, both with initial clip0.
		// Unsupported dormant actors must not silently become standing ones.
		if ((spawn.flags&0x2000) && spawn.setting!=0) return false;
  if(spawn.type==1){
   // 5b9000 /5b90f0: em11, original intact mask a00402 /202.
   parsed.archive="em11";parsed.model="em11";parsed.groups.insert_at(2,21);
  }
		if (spawn.type==2) {
			parsed.archive="em12"; parsed.model="em12";
			parsed.groups.insert_at(4,40);
		}
		parsed.frozen=(spawn.flags&0x2000)!=0;
		parsed.initialMotion=parsed.frozen ? 10:0;
		parsed.initialController=parsed.frozen ? 7 : spawn.setting==4 ? 8 : spawn.setting==3 ? 1 : 0;
		out=parsed; return true;
	}
	// Only the initialized mirror-corridor states are enabled here. Other
	// settings require their original controller entry routines first.
	if (family==32 && (spawn.setting==0 || spawn.setting==1 || spawn.setting==3 || spawn.setting==4)) {
		// uEm15 initializer5ba110: type1 selects em11 (c3e888),
  // type5 selects em15; type0 selects em10. Keep non-Crimson states only.
  if(spawn.type==1){parsed.archive="em11";parsed.model="em11";parsed.groups.insert_at(2,21);if(snappedNoose)parsed.groups.push_back(4);}
		// uEm15 variant 0 resolves to em10, not the variant-5 em15 model.
		if (spawn.type==5) {
			parsed.archive="em15"; parsed.model="em15"; parsed.groups.clear();
			const uint groups[]={1,10,21,23,31,33,40,41};
			for (uint group:groups) parsed.groups.push_back(group);
		}
		parsed.initialMotion=spawn.setting==1 ? 28 : 0;
		parsed.initialController=spawn.setting==1 ? 3 : spawn.setting==4 ? 8 : spawn.setting==3 ? 1 : 0;
		out=parsed; return true;
	}
	if (!crimson) return false;
	parsed.initialMotion=(spawn.flags&0x2000) ? 10 : parsed.idle;
	parsed.frozen=(spawn.flags&0x2000)!=0;
	// 0x5e764b/0x5e76fa: setting 10 without dormancy enters idle
	// substate 0, whereas setting 15's corresponding branch enters 2.
	parsed.initialController=parsed.frozen ? 7 : spawn.setting==10 ? 0 : 2;
	out=parsed; return true;
}

bool loadEnemyModel(Common::SeekableReadStream &file, const ArcIndex &archive, const Common::String &name, EnemyModel &model, Common::String &error, const Common::Array<uint> *groups) {
	error="Enemy model or common motion is absent";
	if (name.size()<4 || name.size()>5 || !name.hasPrefix("em")) return false;
	for (uint i=2;i<name.size();++i) if (!((name[i]>='0' && name[i]<='9') || (name[i]>='a' && name[i]<='f'))) return false;
	const Common::String resource="model\\em\\"+name+"\\"+name;
	EnemyModel parsed; parsed.name=name;
	Common::Array<uint> damageGroups;
	if(groups && ordinaryZombieModel(name)){
		damageGroups=*groups;
		bool found=false;for(uint group:damageGroups)found|=group==2;
		if(!found)damageGroups.push_back(2); // 5b90f0 head part2: intact1 -> stump2.
		groups=&damageGroups;
	}
	Common::Array<ChainCollision> chainCollisions; bool chainFound=false,collisionFound=false;
	for (uint i=0;i<archive.entries().size();++i) {
		const ArcEntry &entry=archive.entries()[i];
		if (entry.type==0x58a15856 && entry.path==resource) {
			Common::Array<byte> data;
			if (!parsed.mesh.vertices.empty() || !archive.readEntry(file,i,data,error) || !decodePlayerMesh(data,parsed.mesh,error,groups) || !decodeSkeleton(data,parsed.bones,error)) return false;
		} else if (entry.type==0x76820d81 && entry.path.hasPrefix("motion\\em\\")) {
			Common::Array<byte> data;
			if (!parsed.motions.empty() || !archive.readEntry(file,i,data,error) || !decodeMotions(data,parsed.motions,error)) return false;
			if ((name=="em30" || name=="em03") && !decodeMotionChannelResources(data,parsed.motionChannels,error)) return false;
		} else if (entry.type==0x54dc440a && (entry.path=="motseq\\em\\em10\\em10_000" || ((name=="em00" || name=="em002") && entry.path=="motseq\\em\\em00\\em00_000") || (name=="em30" && entry.path=="motseq\\em\\em30\\em30_000") || (name=="em03" && entry.path=="motseq\\em\\em03\\em03_000"))) {
			Common::Array<byte> data;
			if (!parsed.signals.empty() || !archive.readEntry(file,i,data,error) || !decodeEnemySignals(data,parsed.signals,error)) return false;
		} else if (name=="em002" && entry.type==0x535d969f && entry.path==resource+"_chain") {
			Common::Array<byte> data;
			if (chainFound || !archive.readEntry(file,i,data,error) || !decodeChain(data,parsed.chain,error)) return false;
			chainFound=true;
		} else if (name=="em002" && entry.type==0x0026e7ff && entry.path==resource+"_col") {
			Common::Array<byte> data;
			if (collisionFound || !archive.readEntry(file,i,data,error) || !decodeChainCollisions(data,chainCollisions,error)) return false;
			collisionFound=true;
		}
	}
	if (parsed.mesh.vertices.empty() || parsed.bones.empty() || parsed.motions.empty()) { error="Enemy model, skeleton or common motion is absent"; return false; }
	if ((name=="em00" || name=="em002") && parsed.signals.empty()) { error="Cerberus motion sound sequence is absent"; return false; }
	parsed.chain.collisions=chainCollisions;
	if (name=="em002" && (parsed.chain.groups.empty() || parsed.chain.collisions.empty() ||
	    !bindChainSkeleton(parsed.chain,parsed.bones,parsed.chainBinding,error))) { error="Collar dog chain/collision binding is absent or invalid"; return false; }
	for (uint m=0;m<parsed.signals.size();++m) for (uint s=0;s<parsed.signals[m].size();++s)
		// The shared em00 MSL retains nine commands for five null LMT slots
		// (50/63/64/66/67). Retain that source data; only real clips can tick.
		if (m>=parsed.motions.size() || (parsed.signals[m][s].frame>=parsed.motions[m].frames &&
		    !((name=="em00" || name=="em002") && !parsed.motions[m].frames))) { error="Enemy motion signal exceeds its clip"; return false; }
	if (!loadModelMaterials(file,archive,resource,parsed.mesh.materialNames,parsed.materials,parsed.textures,error)) return false;
	model=parsed; error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi

namespace Reevengi { namespace HD {
bool zombieFootstepCues(const EnemyModel &model,const EnemyActor &before,const EnemyActor &after,uint32 elapsed,Common::Array<uint> &cues){
 Common::Array<uint> next;
 if(!elapsed || !before.health || !after.health || before.frozen || after.frozen ||
    (!ordinaryZombieModel(model.name) && !crimsonZombieModel(model.name)) || after.motion>=model.signals.size() || after.motion>=model.motions.size() ||
    !model.motions[after.motion].frames || !(after.frame>=0 && after.frame<=model.motions[after.motion].frames-1)) {cues=next;return true;}
 const bool same=before.motion==after.motion,wrapped=same && after.frame<before.frame;
 if(same && after.frame==before.frame){cues=next;return true;}
 if(wrapped && model.motions[after.motion].loopFrame<0){cues=next;return true;}
 for(const auto &marker:model.signals[after.motion]){
  if(marker.sound!=1 && marker.sound!=2)continue;
  const bool crossed=!same ? marker.frame<=after.frame : wrapped ? marker.frame>before.frame || marker.frame<=after.frame : marker.frame>before.frame && marker.frame<=after.frame;
  if(crossed)next.push_back(marker.sound-1+(crimsonZombieModel(model.name) ? 0x80 : 0));
 }
 cues=next;return true;
}
} }
