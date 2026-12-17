/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/dog.h"
#include "engines/reevengi/hd/enemy.h"
#include "common/util.h"
#include "engines/reevengi/hd/enemycombat.h"
#include "engines/reevengi/hd/combat.h"
#include <cmath>
namespace Reevengi {
namespace HD {
bool dogPresentation(uint family,const EnemySpawn &spawn,DogPresentation &out) {
	if (family!=9) return false;
	if (spawn.type<=1 && spawn.setting==1) {
		DogPresentation parsed; parsed.archive=parsed.model=spawn.type ? "em002":"em00";
		parsed.groups.push_back(0); parsed.groups.push_back(1);
		parsed.initialController=2; parsed.maximumTurnRate=0.10471975803375244f;
		parsed.healthLow=400; parsed.healthHigh=1210; parsed.healthExponent=1.8f;
		out=parsed; return true;
	}
	if (spawn.setting!=6 && spawn.setting!=7) return false;
	// 0x57cd16 forces settings 5..8 to type 2. The settings 6/7
	// jump-table entry at 0x57d1cc selects the same 0x57d164 path.
	DogPresentation parsed; parsed.archive=parsed.model="em002";
	parsed.groups.push_back(0); parsed.groups.push_back(1); parsed.groups.push_back(3);
	parsed.initialMotion=3; parsed.initialController=5;
	parsed.playbackSpeed=1.0499999523162842f; parsed.maximumTurnRate=0.1151917353272438f;
	parsed.healthLow=900; parsed.healthHigh=1300; parsed.healthExponent=2;
	out=parsed; return true;
}
static float product(float a,float b) {
	// The source uses separate SSE operations. Preserve their intermediate
	// single-precision rounding, including branch-sensitive stopping distances.
	volatile float result=a*b; return result;
}
static float sourceHeading(float value) {
	// 0x499110: truncation, source float reciprocal/two-pi and a positive
	// pi endpoint. A symmetric fmod replacement changes boundary decisions.
	const float twoPi=6.2831854820251465f, pi=3.1415927410125732f;
	const int turns=int(product(value,0.15915493667125702f));
	float wrapped=value-product(float(turns),twoPi);
	if (value<0) wrapped+=twoPi;
	if (wrapped>pi) wrapped-=twoPi;
	return wrapped;
}
bool turnDog(DogTurnState &state,float difference,float acceleration,float maximumRate,float units) {
	if (!(fabsf(state.yaw)<1000000 && fabsf(state.rate)<1000 && fabsf(difference)<1000000 &&
	      acceleration>0 && acceleration<1000 && maximumRate>0 && maximumRate<3.1415928f && units>0 && units<=3)) return false;
	DogTurnState next=state; const float previousRate=state.rate;
	// The original one-degree snap occurs before wrapping the request.
	if (fabsf(difference)<0.01745329238474369f) { next.yaw+=difference; difference=0; }
	difference=sourceHeading(difference);
	bool integrate=false;
	if (difference>0) {
		if (next.rate<0) next.rate+=product(units,acceleration);
		else {
			const float time=next.rate/acceleration;
			const float stopping=product(next.rate,time)-product(product(time,time),product(acceleration,0.5f));
			if (stopping>difference) next.rate-=product(units,acceleration);
			else if (stopping<difference) next.rate+=product(units,acceleration);
			next.rate=MIN(next.rate,maximumRate);
		}
		integrate=next.rate<=difference;
	} else if (difference<0) {
		if (next.rate>0) next.rate-=product(units,acceleration);
		else {
			const float time=-(next.rate/acceleration);
			const float stopping=product(product(product(acceleration,0.5f),time)+next.rate,time);
			if (stopping<difference) next.rate+=product(units,acceleration);
			else if (stopping>difference) next.rate-=product(units,acceleration);
			next.rate=MAX(next.rate,-maximumRate);
		}
		integrate=next.rate>=difference;
	}
	if (integrate) next.yaw+=product(product(next.rate+previousRate,units),0.5f);
	else { next.yaw+=difference; next.rate=0; }
	next.rate=sourceHeading(next.rate); next.yaw=sourceHeading(next.yaw);
	state=next; return true;
}
bool dogWalkBlend(float rate,float maximumRate,uint &turnClip,uint &weight) {
	if (!(fabsf(rate)<1000 && maximumRate>0 && maximumRate<3.1415928f)) return false;
	turnClip=rate>=0 ? 6 : 5;
	weight=uint(product(CLIP(fabsf(rate)/maximumRate,0.0f,1.0f),255)); return true;
}

static bool validPoint(const Math::Vector3d &point) {
	return fabsf(point.x())<100000 && fabsf(point.y())<100000 && fabsf(point.z())<100000;
}
bool initializeDog(const EnemySpawn &spawn,const EnemyModel &model,EnemyActor &actor,CampaignRandom &random,uint difficulty) {
	DogPresentation profile;
	if (difficulty>3 || !dogPresentation(9,spawn,profile) || profile.model!=model.name || spawn.hpSetting>2 ||
	    profile.initialMotion>=model.motions.size() || !model.motions[profile.initialMotion].frames) return false;
	EnemyActor next=actor; CampaignRandom rng=random; DogState dog;
	dog.active=true; dog.type=spawn.setting==6 || spawn.setting==7 ? 2 : spawn.type; dog.setting=spawn.setting;
	dog.playback=dog.type==2 ? profile.playbackSpeed : (dog.type==1 ? 0.8500000238418579f:0.8999999761581421f)+rng.nextByte()*0.00019531250291038305f;
	dog.limit=profile.maximumTurnRate;
	// Normal body calls common health before the shared initialization byte;
	// the special collar body requests its health after that byte.
	const auto health=[&]() {
		uint low=profile.healthLow,high=profile.healthHigh;
		if (spawn.hpSetting==1) high=(low+high)/2;
		else if (spawn.hpSetting==2) low=(low+high)/2;
		const float u=(rng.next()&0xffff)*0.0000152587890625f, exponent=1/profile.healthExponent;
		const double scale=1/pow(0.5,double(exponent));
		const float weight=float(u<0.5f ? pow(double(u),double(exponent))*0.5*scale : 1-pow(double(1-u),double(exponent))*0.5*scale);
		const uint sample=byte(uint(CLIP(weight,0.0f,1.0f)*256));
		uint health=low+sample*(high-low)/255;
		// 5e13c0/5e12b0: family9 uses the default half-health
		// multiplier on Very Easy, after the authored range/quantization.
		if (difficulty==3) health/=2;
		// 57cd10 type1 applies its integer120% adjustment AFTER common
		// health/difficulty selection. It shares em002, without its collar.
		if (dog.type==1) health=health*120/100;
		next.health=next.maxHealth=health;
	};
	if (dog.type!=2) health();
	dog.sequence=rng.nextByte()&7;
	if (dog.type==2) health();
	next.dog=dog; next.controller=profile.initialController; next.motion=profile.initialMotion;
	next.frame=0; next.secondaryWeight=0; next.scale=1; next.position=spawn.position; next.yaw=sourceHeading(spawn.angles.y());
	actor=next; random=rng; return true;
}
static bool dogMotion(EnemyActor &actor,const EnemyModel &model,uint motion,bool mirror=false) {
	if (motion>=model.motions.size() || model.motions[motion].frames<2) return false;
	actor.motion=motion; actor.frame=0; actor.secondaryWeight=0; actor.mirrored=mirror; actor.dog.soundStart=true; return true;
}
static void dogRequest(EnemyActor &actor,uint controller,uint substate=0) {
	actor.controller=controller; actor.dog.substate=substate; actor.dog.entered=false; actor.dog.step=0; actor.dog.contactDone=false;
}
static bool dogRoot(const MotionClip &clip,float from,float advance,bool mirror,float &frame,Math::Vector3d &delta,float &turn) {
	const float end=clip.frames-1;
	if (from+advance<=end) { frame=from+advance; return planarRootDelta(clip,from,frame,mirror,delta,turn); }
	if (clip.loopFrame<0 || clip.loopFrame>=int(end) || advance>end-clip.loopFrame) return false;
	Math::Vector3d tail; float angle;
	frame=clip.loopFrame+from+advance-end;
	if (!planarRootDelta(clip,from,end,mirror,delta,turn) || !planarRootDelta(clip,clip.loopFrame,frame,mirror,tail,angle)) return false;
	const float sine=sinf(turn),cosine=cosf(turn);
	delta+=Math::Vector3d(tail.x()*cosine+tail.z()*sine,tail.y(),tail.z()*cosine-tail.x()*sine); turn+=angle; return true;
}
bool advanceDog(EnemyActor &actor,const EnemyModel &model,const Math::Vector3d &target,const Math::Vector3d &steering,
		float targetYaw,bool visible,uint32 elapsed,CampaignRandom &random,Math::Vector3d &delta,bool attackAllowed) {
	if (!actor.dog.active || actor.frozen || !elapsed || !validPoint(actor.position) || !validPoint(target) || !validPoint(steering) ||
	    actor.motion>=model.motions.size() || !model.motions[actor.motion].frames || !(actor.frame>=0 && actor.frame<=model.motions[actor.motion].frames-1) ||
	    !(fabsf(actor.yaw)<100000 && actor.dog.playback>0 && actor.dog.playback<2 && actor.dog.limit>0 && actor.dog.limit<1)) return false;
	if (actor.combatPhase==3) return false;
	EnemyActor next=actor; CampaignRandom rng=random; DogState &dog=next.dog;
	dog.soundCues.clear();
	const float units=MIN<uint32>(elapsed,100)*0.03f; Math::Vector3d movement;
	next.hitInvulnerability=MAX(0.0f,next.hitInvulnerability-units); dog.retry=MAX(0.0f,dog.retry-units);
	const auto animate=[&](float speed,bool loop)->bool {
		Math::Vector3d local; float turn; const MotionClip &clip=model.motions[next.motion]; float frame;
		if (loop) { if (!dogRoot(clip,next.frame,units*speed,next.mirrored,frame,local,turn)) return false; }
		else { frame=MIN(next.frame+units*speed,float(clip.frames-1)); if (!planarRootDelta(clip,next.frame,frame,next.mirrored,local,turn)) return false; }
		// em00_000 seq_se is a one-based SRQR cue. Sample at the same
		// accepted clock step as root motion, before a controller can replace
		// the clip. A wrap publishes its tail before its new loop segment.
		if (next.motion<model.signals.size()) {
			const bool wrapped=frame<next.frame;
			const auto emit=[&](bool tail) {
				for (const auto &marker:model.signals[next.motion]) {
					const bool crossed=tail ? marker.frame>next.frame :
						wrapped ? marker.frame>=uint(clip.loopFrame) && marker.frame<=frame :
						(dog.soundStart || marker.frame>next.frame) && marker.frame<=frame;
					if (crossed && marker.sound && marker.sound<=64) dog.soundCues.push_back(marker.sound-1);
				}
			};
			if (wrapped) emit(true);
			emit(false);
		}
		dog.soundStart=false;
		const float sine=sinf(next.yaw),cosine=cosf(next.yaw);
		movement+=Math::Vector3d(local.x()*cosine+local.z()*sine,local.y(),local.z()*cosine-local.x()*sine);
		next.frame=frame; next.yaw=sourceHeading(next.yaw+turn); return true;
	};
	const auto turn=[&](float angle,float acceleration,float limit)->bool {
		DogTurnState state; state.yaw=next.yaw; state.rate=dog.rate;
		if (!turnDog(state,angle,acceleration,limit,units)) return false;
		next.yaw=state.yaw; dog.rate=state.rate; return true;
	};
	const auto walk=[&]()->bool {
		if (next.motion!=3 && !dogMotion(next,model,3)) return false;
		uint clip,weight; if (!dogWalkBlend(dog.rate,dog.limit,clip,weight) || clip>=model.motions.size() || !model.motions[clip].frames) return false;
		// The secondary gait retains its own phase. Pose and root use the same byte weight.
		Math::Vector3d turnRoot; float angle,frame;
		if (!dogRoot(model.motions[clip],next.secondaryFrame,units*dog.playback,false,frame,turnRoot,angle)) return false;
		if (!animate(dog.playback,true)) return false;
		const float sine=sinf(next.yaw),cosine=cosf(next.yaw),w=weight/255.0f;
		const Math::Vector3d secondary(turnRoot.x()*cosine+turnRoot.z()*sine,turnRoot.y(),turnRoot.z()*cosine-turnRoot.x()*sine);
		movement=movement*(1-w)+secondary*w; next.secondaryMotion=clip; next.secondaryFrame=frame; next.secondaryWeight=weight; return true;
	};
	if (next.combatPhase) {
		if (!animate(next.combatPhase==1 ? 0.8f : 1,false)) return false;
		if (next.frame>=model.motions[next.motion].frames-1) {
			if (next.combatPhase==1) {
				if (!dogMotion(next,model,dog.direction<2 ? 19+dog.direction : 21,dog.direction==3)) return false;
				next.combatPhase=2;
			} else if (!next.health) next.combatPhase=3;
			else if (dog.step==0) {
				if (!dogMotion(next,model,22,dog.direction==3)) return false; dog.step=1;
			} else { next.combatPhase=0; next.hitInvulnerability=0; dogRequest(next,5); }
		}
	} else if (next.controller==2) {
		// Source setting1 starts in idle0 and hands off when the target is noticed.
		if (!animate(dog.playback,true)) return false;
		if (dog.released && visible) dogRequest(next,5);
	} else if (next.controller==5) {
		const Math::Vector3d toward=target-next.position,route=steering-next.position;
		const float distance=toward.getSquareMagnitude(),angle=sourceHeading(atan2f(toward.x(),toward.z())-next.yaw);
		// The supported attack profile must commit while it has a clear
		// close approach, rather than taking another orbit/bark transition.
		// Damage still requires the real bite animation and contact window.
		if(attackAllowed && !dog.pairedCaptureBound && dog.released && visible && distance<22500 && fabsf(toward.y())<50 && fabsf(angle)<0.7853982f){dog.rate=0;dogRequest(next,7);}
		else if (dog.substate==0) { dog.rate=0; dogRequest(next,5,1); }
		else if (dog.substate==1) {
			if (!dog.entered) { dog.timer=60+rng.nextByte()%30; dog.entered=true; }
			if (fabsf(sourceHeading(atan2f(route.x(),route.z())-next.yaw))>2.3561945f && route.getSquareMagnitude()>22500) dogRequest(next,5,3);
			if (!turn(sourceHeading(atan2f(route.x(),route.z())-next.yaw),dog.limit*0.25f,dog.limit) || !walk()) return false;
			dog.timer=MAX(0.0f,dog.timer-units);
			if (!visible || !dog.released) {
				if (distance<22500) dogRequest(next,5,4);
				else if (distance<160000) dogRequest(next,5,fabsf(angle)>=float(M_PI/2) ? 3 : 2);
			} else {
				static const int ordinary[]={6,3,7,6,-1,11,6,7,6,3,7,-1,6,7,6,-1};
				static const int collar[]={6,6,3,7,-1,6,-1,7,6,6,7,-1,7,6,8,-1};
				const int *choices=dog.type==2 ? collar : ordinary; int action=choices[dog.sequence&15];
				if (action==dog.lastAction && action==dog.previousAction) action=choices[++dog.sequence&15];
				if (fabsf(toward.y())>=50 && action==6) action=7;
				// The current scene owns the original state7 non-latching bite,
				// but has no paired state6/player capture owner. Do not spend the
				// attack on a leap whose only implemented result is a miss.
				if(!dog.pairedCaptureBound && action==6)action=7;
                if(!attackAllowed && (action==6 || action==7))action=-1;
				const float playerAngle=sourceHeading(atan2f(-toward.x(),-toward.z())-targetYaw);
				if (!dog.retry && distance>40000 && distance<250000 && fabsf(angle)<0.7853982f && fabsf(playerAngle)<0.7853982f) {
					if (rng.nextByte()%3==0) action=dog.type==2 ? 8 : -1;
					else dog.retry=30+rng.nextByte()%13;
				}
				const bool window=next.frame>=2 && next.frame<=8;
				if ((action==6 || action==7) && dog.timer>2 && distance<90000) dog.timer-=2;
				// Ghidra's NAN(t)==(t==0) is true for finite NONZERO t.
				// A zero source timer bypasses the normal frame/angle gate.
				if (action==3 && (!dog.timer || (window && fabsf(angle)<1.0471976f))) dogRequest(next,5,6);
				else if ((action==6 || action==7) &&
				         (dog.pairedCaptureBound || (distance<40000 && fabsf(angle)<0.7853982f)) &&
				         (!dog.timer || (window && fabsf(angle)<(action==6 ? float(M_PI/2) : 0.7853982f) && (action!=6 || distance<40000)))) dogRequest(next,action);
				else if (action==8) dogRequest(next,8);
				else if (action==11) dogRequest(next,5,distance<=40000 ? 2 : 7);
				else if (action==-1 && (!dog.timer || fabsf(angle)<0.5f)) dogRequest(next,5,2);
				if (next.controller!=5 || dog.substate!=1) { dog.previousAction=dog.lastAction; dog.lastAction=action; ++dog.sequence; }
			}
		} else if (dog.substate==2 || dog.substate==3) {
			if (!dog.entered) { dog.direction=(rng.nextByte()&1) ? 2 : 3; dog.targetYaw=sourceHeading(next.yaw+(dog.substate==2 ? (dog.direction==2 ? -0.7853982f : 0.7853982f) : float(M_PI))); dog.entered=true; }
			if (!turn(dog.direction==2 ? -float(M_PI/2) : float(M_PI/2),dog.limit*(dog.substate==2 ? 0.5f : 0.25f),dog.limit*(dog.substate==2 ? 1.5f : 1)) || !walk()) return false;
			if (fabsf(sourceHeading(next.yaw-dog.targetYaw))<dog.limit) { dog.retry=150+rng.nextByte()%13; dogRequest(next,5,dog.substate==3 && distance<=22500 ? 4 : 1); }
		} else if (dog.substate==4) {
			if (!dog.entered) { dog.timer=90; dog.entered=true; }
			if (!turn(sourceHeading(atan2f(route.x(),route.z())-next.yaw),dog.limit*0.25f,dog.limit) || !walk()) return false;
			dog.timer-=units; if (distance>250000 || dog.timer<=0) dogRequest(next,5,1);
		} else if (dog.substate>=5 && dog.substate<=7) {
			if (!dog.entered) { if (!dogMotion(next,model,12)) return false; dog.entered=true; }
			next.yaw=sourceHeading(next.yaw+CLIP(angle,-units*0.017453292f,units*0.017453292f));
			if (!animate(dog.playback,false)) return false;
			if (next.frame>=model.motions[next.motion].frames-1) dogRequest(next,dog.substate==5 ? 4 : dog.substate==6 ? 3 : 11);
		} else return false;
	} else if (next.controller==4) {
		const Math::Vector3d relative=target-next.position,route=steering-next.position;
		if (!dog.entered) {
			dog.rate=0; dog.timer=90+rng.nextByte()%20; rng.nextByte(); // Shared vocal choice.
			if (!dogMotion(next,model,51)) return false; dog.entered=true; dog.step=1;
		}
		if (dog.step==1 && relative.getSquareMagnitude()<40000) { dog.step=2; dog.timer=10+rng.nextByte()%15; }
		dog.timer=MAX(0.0f,dog.timer-units);
		if (!turn(sourceHeading(atan2f(route.x(),route.z())-next.yaw),0.0065449847f,0.0261799388f) || !animate(1,true)) return false;
		if (!dog.timer) {
			if ((rng.nextByte()&1) || visible) dogRequest(next,3,2);
			else dogRequest(next,(rng.nextByte()&1) ? 3 : 11);
		}
	} else if (next.controller==3) {
		if (!dog.entered) {
			if (!dogMotion(next,model,dog.substate==2 ? 11 : 15)) return false;
			dog.step=dog.substate==2 ? 1 : 0; dog.timer=15+rng.nextByte()%30; dog.entered=true;
		}
		if (dog.step==0) {
			if (!animate(dog.playback,true)) return false;
			dog.timer-=units;
			if (dog.timer<=0) { dog.step=1; if (!dogMotion(next,model,11)) return false; }
		} else { if (!animate(dog.playback,false)) return false; if (next.frame>=model.motions[next.motion].frames-1) dogRequest(next,5); }
	} else {
		// Installed miss paths. Paired dog/player contacts are a separate
		// controller, never substituted by a generic zombie hand hit.
		const uint clip=next.controller==3 ? 8 : next.controller==4 ? 51 : next.controller==6 ? 27 : next.controller==7 ? (dog.substate==4 ? 41:8) : next.controller==8 ? 59 : next.controller==11 ? 13 : 0xffff;
		if (clip==0xffff) return false;
		if (!dog.entered) {
			// Source57a110 phase4 rebounds in41 after its non-latching hit.
			// Replaying the remaining bite8 removes that recovery and can
			// trap the player in consecutive hurt animations.
			if (!dogMotion(next,model,clip)) return false;
			dog.entered=true;
		}
		if ((next.controller==6 || (next.controller==7 && dog.substate==0)) && next.frame<=7) {
			const Math::Vector3d toward=target-next.position;
			const float angle=sourceHeading(atan2f(toward.x(),toward.z())-next.yaw);
			next.yaw=sourceHeading(next.yaw+CLIP(angle,-units*0.174532935f,units*0.174532935f));
		}
		if (!animate(dog.playback,false)) return false;
		if (next.frame>=model.motions[next.motion].frames-1) dogRequest(next,5);
	}
	actor=next; random=rng; delta=movement; return true;
}
Math::Vector3d dogPlayerClearance(const EnemyActor &actor,const Math::Vector3d &player,const Math::Vector3d &delta){
 if(!actor.dog.active||actor.combatPhase||fabsf(actor.position.y()-player.y())>=70||
    (actor.dog.pairedCaptureBound&&actor.controller==6))return delta;
 const Math::Vector3d relative(actor.position.x()-player.x(),0,actor.position.z()-player.z());
 const Math::Vector3d travel(delta.x(),0,delta.z());const float length=travel.getSquareMagnitude(),inward=Math::Vector3d::dotProduct(relative,travel),radius=50;
 if(length<=.000001f||inward>=0)return delta;
 const float distance=relative.getSquareMagnitude(),outside=distance-radius*radius;
 if(outside<=0){if(distance<=.000001f)return Math::Vector3d(0,delta.y(),0);const auto slide=travel-relative*(inward/distance);return Math::Vector3d(slide.x(),delta.y(),slide.z());}
 const float discriminant=inward*inward-length*outside;if(discriminant<=0)return delta;
 const float fraction=(-inward-sqrtf(discriminant))/length;
 if(fraction<0||fraction>1)return delta;
 return Math::Vector3d(delta.x()*fraction,delta.y(),delta.z()*fraction);
}
bool dogWeaponTarget(const EnemyModel &model,const EnemyActor &actor,KnifeTarget &target) {
	if (!actor.dog.active || !actor.health || actor.combatPhase==3 || actor.frozen || actor.hitInvulnerability>=1 ||
	    actor.bonePose.size()!=model.bones.size() || !validPoint(actor.position)) return false;
	KnifeTarget result; result.position=actor.position;
	// Follow the animated torso and head, including the height of a leap.
	// These bounded spheres approximate the source body box; the chain and
	// distant feet must never enlarge the dog's weapon target.
	for (uint bone=0;bone<model.bones.size();++bone) {
		if (model.bones[bone].animationId!=0 && model.bones[bone].animationId!=5) continue;
		Math::Vector3d point=actor.bonePose[bone].getPosition()*actor.scale;
		const float sine=sinf(actor.yaw),cosine=cosf(actor.yaw);
		KnifeCapsule capsule; capsule.bottom=actor.position+Math::Vector3d(point.x()*cosine+point.z()*sine,point.y(),point.z()*cosine-point.x()*sine);
		capsule.radius=30*actor.scale;
		result.capsules.push_back(capsule);
	}
	if (result.capsules.size()!=2) return false;
	target=result; return true;
}
bool applyDogWeapon(EnemyActor &actor,const EnemyModel &model,const Math::Vector3d &attacker,bool handgun,CampaignRandom &random,bool shotgun,bool headContact,uint character,bool magnum) {
	if (character>1 || !actor.dog.active || !actor.health || actor.health>actor.maxHealth || actor.combatPhase==3 || actor.frozen ||
	    actor.hitInvulnerability>=1 || !validPoint(attacker)) return false;
	EnemyActor next=actor; CampaignRandom rng=random;
	// Source57c360/c400f0: knife180 / handgun200 / Shotgun550. Jill's
	// knife is3/5 power; her Shotgun has wider close-head and full-power
	// ranges. The strict comparisons retain the original endpoint behavior.
	uint damage=magnum ? 1300:shotgun ? 550:handgun ? 200:180;
	const float distance=(attacker-next.position).getSquareMagnitude();
	const bool strong=magnum || (shotgun && headContact && distance<(character ? 122500 : 40000));
	if(!handgun && !shotgun && character)damage=damage*3/5;
	if(shotgun){if(strong)damage+=200;if(distance>(character ? 562500 : 250000))damage/=2;}
	// Zero-variance health application still samples. Effect/voice
	// scheduling remains separate from this packet boundary.
	rng.next();
	next.health=next.health>damage ? next.health-damage : 0;
	const Math::Vector3d relative=attacker-next.position;
	const float angle=sourceHeading(atan2f(relative.x(),relative.z())-next.yaw);
	if (next.health && actor.combatPhase) {
		// 57c360 applies HP before suppressing a second reaction while
		// primary state2 is active. Damage must not disappear with the recoil.
		next.hitInvulnerability=10;
		actor=next; random=rng; return true;
	}
	next.dog.direction=fabsf(angle)<0.7853982f ? 0 : fabsf(angle)>2.3561945f ? 1 : angle>0 ? 2 : 3;
	next.dog.step=0; next.dog.entered=false;
	if (!next.health || strong) {
		const float orientation=next.dog.direction==1 ? float(M_PI) : next.dog.direction==2 ? -float(M_PI/2) : next.dog.direction==3 ? float(M_PI/2) : 0;
		next.yaw=sourceHeading(next.yaw+angle+orientation); next.combatPhase=1;
		if (!dogMotion(next,model,next.dog.direction<2 ? 16+next.dog.direction : 18,next.dog.direction==3)) return false;
		next.hitInvulnerability=next.health ? 10 : 18000;
	} else if (next.dog.type==2 && relative.getSquareMagnitude()>=90000) {
		// Source type2 suppresses the far, low-strength reaction; it still
		// receives damage and ten invulnerability units.
		next.hitInvulnerability=10;
	} else {
		if (!dogMotion(next,model,54)) return false;
		next.combatPhase=2; next.dog.step=1; next.hitInvulnerability=10;
	}
	actor=next; random=rng; return true;
}

bool dogAttackAllowed(const DogGraze &queue,const PlayerDamageState &damage){
 return !queue.pending && !queue.recovering && queue.responseMs==0 && damage.reaction<0 && damage.invulnerability==0;
}
void advanceDogResponse(DogGraze &queue,const PlayerDamageState &damage,uint32 elapsed){
 if(!elapsed || queue.pending || damage.reaction>=0)return;
 queue.recovering=false;
 const uint32 tick=MIN<uint32>(elapsed,100);
 queue.responseMs=queue.responseMs>tick ? queue.responseMs-tick:0;
}
bool queueDogGraze(DogGraze &queue,const ProgressState &progress,const PlayerDamageState &damage,uint reaction,CampaignRandom &random) {
	if (!dogAttackAllowed(queue,damage) || (reaction!=1 && reaction!=4) || !progress.health || !progress.validPlayerHealth() ||
	    damage.reaction!=-1 || damage.invulnerability!=0) return false;
	// Source non-latching choice samples before its angle gate, then474aa0
	// samples the zero-variance request. Neither applies HP at this boundary.
	random.next(); random.next(); queue.pending=true; queue.reaction=reaction; return true;
}
bool applyDogGraze(DogGraze &queue,ProgressState &progress,PlayerDamageState &damage,CampaignRandom &random) {
	if (!queue.pending || (queue.reaction!=1 && queue.reaction!=4) || !progress.validPlayerHealth()) return false;
	random.next(); // Queued class3 ->5721f0; class4 reaction packet has no HP.
	progress.health=progress.health>80 ? progress.health-80 : 0;
	damage.reaction=progress.health ? queue.reaction : 6; damage.frame=0; damage.invulnerability=progress.health ? 10 : 18000;
	queue=DogGraze();
 // One second of controllable time accommodates drawing the owned knife
 // and its frame8 contact. Never spend this interval inside the hurt clip.
 if(progress.health){queue.recovering=true;queue.responseMs=1000;}
 return true;
}
bool dogGrazeContact(const EnemyModel &model,const EnemyActor &actor,const Math::Vector3d &player,float playerYaw,uint &reaction) {
	if (!actor.dog.active || actor.controller!=7 || actor.dog.substate!=0 || actor.dog.contactDone || actor.motion!=8 ||
	    !(actor.frame>8 && actor.frame<18) || actor.bonePose.size()!=model.bones.size() || !validPoint(player) || !(fabsf(playerYaw)<100000)) return false;
	const float relative=sourceHeading(actor.yaw-playerYaw);
	// 57a110 also takes this damage path when its optional profile5 latch
	// is refused. Until that paired controller is connected, retain the
	// authored fallback instead of discarding opposite-facing contact.
	int root=-1,head=-1;
	for (uint bone=0;bone<model.bones.size();++bone) {
		if (model.bones[bone].animationId==0) root=bone;
		if (model.bones[bone].animationId==5) head=bone;
	}
	if (root<0 || head<0) return false;
	const auto world=[&](uint bone) {
		Math::Vector3d point; actor.bonePose[bone].transform(&point,true);
		const float sine=sinf(actor.yaw),cosine=cosf(actor.yaw);
		return actor.position+Math::Vector3d(point.x()*cosine+point.z()*sine,point.y(),point.z()*cosine-point.x()*sine)*actor.scale;
	};
	const Math::Vector3d a=world(root),b=world(head),edge=b-a;
	if (!validPoint(a) || !validPoint(b)) return false;
	// Both original capsules have radius50; the player axis spans0..180.
	// Minimize the piecewise quadratic segment/vertical-segment distance.
	float minimum=1e30f;
	const auto candidate=[&](float parameter) {
		const Math::Vector3d point=a+edge*CLIP(parameter,0.0f,1.0f);
		const Math::Vector3d closest(player.x(),CLIP(point.y(),player.y(),player.y()+180),player.z());
		minimum=MIN(minimum,(point-closest).getSquareMagnitude());
	};
	candidate(0); candidate(1);
	const float planar=edge.x()*edge.x()+edge.z()*edge.z(),length=edge.getSquareMagnitude();
	if (planar>0) candidate(((player.x()-a.x())*edge.x()+(player.z()-a.z())*edge.z())/planar);
	if (length>0) {
		candidate(Math::Vector3d::dotProduct(player-a,edge)/length);
		candidate(Math::Vector3d::dotProduct(player+Math::Vector3d(0,180,0)-a,edge)/length);
	}
	if (edge.y()!=0) { candidate((player.y()-a.y())/edge.y()); candidate((player.y()+180-a.y())/edge.y()); }
	const Math::Vector3d toward=player-actor.position;
	const float angle=sourceHeading(atan2f(toward.x(),toward.z())-actor.yaw);
	if (minimum>=10000 || fabsf(angle)>=1.0471976f) return false;
	reaction=fabsf(relative)<float(M_PI/2) ? 1 : 4; return true;
}
} // namespace HD
} // namespace Reevengi
