/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/enemycombat.h"
#include "engines/reevengi/hd/collision.h"
namespace Reevengi {
namespace HD {
static uint criticalInterval(uint difficulty,CampaignRandom &random,uint32 player1580) {
	// 4fb9e0 ->571c30: Chris [12,22], exponent2.6. Preserve the
	// source float conversion of pow(0.5,exponent) before normalization.
	const float sample=(random.next()&0xffff)*0.0000152587890625f;
	const float exponent=1.0f/2.5999999046325684f;
	const double normal=1.0/double(float(pow(0.5,double(exponent))));
	const float weight=float(sample<0.5f ? pow(double(sample),double(exponent))*0.5*normal :
		1.0-pow(double(1.0f-sample),double(exponent))*0.5*normal);
	volatile float scaled=(player1580 ? 41.0f:11.0f)*CLIP(weight,0.0f,1.0f);
	const uint interval=uint(scaled+(player1580 ? 10.0f:12.0f))&255;
	return difficulty==3 ? uint(float(interval)*0.6666666865348816f) : interval;
}
bool advanceHandgunCritical(uint &counter,uint difficulty,CampaignRandom &random,bool &critical,uint32 player1580) {
	if(counter>255 || difficulty>3)return false;
	CampaignRandom rng=random;uint next=counter ? counter-1 : criticalInterval(difficulty,rng,player1580);
	const bool hit=next==0;
	if(hit)next=criticalInterval(difficulty,rng,player1580);
	counter=next;random=rng;critical=hit;return true;
}
bool enemyPersistentId(uint stage, uint room, int number, uint &id) {
 if(stage==4&&room==6&&number==0){id=575;return true;} //Original CBDD50.
 if(stage==4&&room==2&&number==0){id=530;return true;} //Original CBDB40.
 if(stage==4&&room==1&&number==0){id=529;return true;}
 if(stage==3 && room==0 && number>=0 && number<3){id=531+number;return true;} // Source CD4484.
 if(stage==3 && room==0x13 && number==0){id=429;return true;} // Source CBD000.
 if(stage==2 && room==0x1c && number>=0 && number<4){static const uint ids[]={138,139,146,147};id=ids[number];return true;}
 if(stage==1 && room==0x1a && number==0){id=583;return true;} // 4ad140, original CBA994 identity table.
 if(stage==1 && room==14 && number>=0 && number<2){id=519+number;return true;}
 if(stage==1 && room==9 && number>=0 && number<7){id=number==6 ? 144:128+number;return true;}
 if(stage==1 && room==10 && number>=0 && number<2){id=number ? 521:132;return true;}
 if(stage==2 && room==4 && number>=0 && number<6){static const uint ids[]={20,523,22,23,24,25};id=ids[number];return true;}
 if(stage==2 && room==8 && number==0){id=524;return true;}
 if(stage==1 && room==11 && number>=0 && number<3){id=164+number;return true;}
	if(stage==1 && room==7 && number==0){id=140;return true;}
	if (stage==1 && room==3 && number>=0 && number<5) {
		static const uint map[]={16,17,18,19,32}; id=map[number]; return true;
	}
	if(stage==2 && room==7 && number>=0 && number<5){static const uint map[]={522,523,524,526,527};id=map[number];return true;}
	if(stage==2 && room==0x13 && number>=0 && number<3){id=26+number;return true;}
	if(stage==2 && room==14 && number==0){id=134;return true;}
	if(stage==2 && room==2 && number>=0 && number<4){id=258+number;return true;}
	if (stage==2 && room==3 && number>=0 && number<5) {
		static const uint map[]={395,396,397,384,398}; id=map[number]; return true;
	}
	if (stage==2 && room==15 && number>=0 && number<2) { id=134+number; return true; }
	if (stage!=2 || room!=0x14 || number<0 || number>=3) return false;
	static const uint map[]={136,137,175}; id=map[number]; return true;
}
bool markCrimsonDeath(const EnemyActor &actor, CampaignFlags &flags) {
	// 0x5e6960: the Crimson branch sets its manager timer to zero
	// (0x4ea0a0), then marks original bank 2 by persistent enemy ID.
	if (actor.persistentId>=CampaignFlags::capacity(2) || actor.health || !actor.maxHealth ||
	    (actor.combatPhase!=1 && actor.combatPhase!=3)) return false;
	return flags.set(2,actor.persistentId);
}
static bool pointValid(const Math::Vector3d &p) {
	return fabsf(p.x())<100000 && fabsf(p.y())<100000 && fabsf(p.z())<100000;
}
static Math::Vector3d rotate(const Math::Vector3d &p, float yaw) {
	const float s=sinf(yaw), c=cosf(yaw);
	return Math::Vector3d(p.x()*c+p.z()*s,p.y(),p.z()*c-p.x()*s);
}
static bool weaponVolumeContact(uint height, const Math::Vector3d &feet, float yaw, const KnifeCapsule &capsule, uint weapon) {
	if (height>2 || !pointValid(feet) || !pointValid(capsule.bottom) || !(fabsf(yaw)<100000 &&
	    capsule.radius>=0 && capsule.radius<10000 && capsule.height>=0 && capsule.height<10000)) return false;
	// uWep01 constructor 0x6b6ff0. Corner numbering is retained because
	// 0x46d5a0 uses these exact outward-facing plane triples.
	static const float corners[3][8][3]={
		{{-50,120,20},{50,120,20},{-80,160,100},{80,160,100},{-50,230,-20},{50,230,-20},{-80,250,70},{80,250,70}},
		{{-50,55,0},{50,55,0},{-70,60,120},{70,60,120},{-50,140,0},{50,140,0},{-70,145,120},{70,145,120}},
		{{-50,-10,0},{50,-10,0},{-80,-50,150},{80,-50,150},{-50,100,0},{50,100,0},{-80,40,150},{80,40,150}}
	};
	static const float gunCorners[3][8][3]={
		{{-50,100,0},{50,100,0},{-300,1000,1500},{300,1000,1500},{-50,300,0},{50,300,0},{-300,1800,1500},{300,1800,1500}},
		{{-50,80,0},{50,80,0},{-300,30,1500},{300,30,1500},{-50,170,0},{50,170,0},{-300,220,1500},{300,220,1500}},
		{{-50,-10,0},{50,-10,0},{-300,-1000,1500},{300,-1000,1500},{-50,150,0},{50,150,0},{-300,-600,1500},{300,-600,1500}}
	};
	// uWep02 0x6b75d0 reuses the same six-plane candidate test.
	static const float shotgunCorners[3][8][3]={
		{{-50,80,0},{50,80,0},{-400,500,1000},{400,500,1000},{-50,300,0},{50,300,0},{-400,1200,1000},{400,1200,1000}},
		{{-50,90,0},{50,90,0},{-400,-30,1000},{400,-30,1000},{-50,140,0},{50,140,0},{-400,300,1000},{400,300,1000}},
		{{-50,-10,0},{50,-10,0},{-400,-800,1000},{400,-800,1000},{-50,180,0},{50,180,0},{-400,-300,1000},{400,-300,1000}}
	};
	const auto &volume=weapon==2 ? shotgunCorners : weapon ? gunCorners : corners;
	static const uint faces[6][3]={{0,2,1},{4,5,6},{2,6,3},{0,1,4},{1,3,5},{2,0,6}};
	Math::Vector3d vertices[8];
	for (uint v=0;v<8;++v) vertices[v]=feet+rotate(Math::Vector3d(volume[height][v][0],volume[height][v][1],volume[height][v][2]),yaw);
	// 0x46d2c0 samples three spheres; it does not sweep a segment.
	for (uint sample=0;sample<3;++sample) {
		const Math::Vector3d center=capsule.bottom+Math::Vector3d(0,capsule.height*sample*0.5f,0);
		bool inside=true;
		for (uint f=0;f<6;++f) {
			const Math::Vector3d &a=vertices[faces[f][0]], &b=vertices[faces[f][1]], &c=vertices[faces[f][2]];
			Math::Vector3d normal=Math::Vector3d::crossProduct(c-a,b-a);
			const float length=normal.length(); if (!(length>0.000001f)) return false; normal/=length;
			if (Math::Vector3d::dotProduct(normal,center-a)>capsule.radius) { inside=false; break; }
		}
		if (inside) return true;
	}
	return false;
}
bool knifeVolumeContact(uint height,const Math::Vector3d &feet,float yaw,const KnifeCapsule &capsule) {
	return weaponVolumeContact(height,feet,yaw,capsule,false);
}
bool handgunVolumeContact(uint height,const Math::Vector3d &feet,float yaw,const KnifeCapsule &capsule) {
	return weaponVolumeContact(height,feet,yaw,capsule,true);
}
bool magnumPenetrates(const KnifeTarget &previous,const KnifeTarget &next,const Math::Vector3d &root){
 if(!pointValid(root) || previous.capsules.empty() || next.capsules.empty())return false;
 for(const auto *target:{&previous,&next})for(const auto &shape:target->capsules)if(!pointValid(shape.bottom) || !(shape.height>=0 && shape.height<10000 && shape.radius>=0 && shape.radius<10000))return false;
 for(const auto &to:next.capsules)for(const auto &body:previous.capsules){
  SegmentDistance distance;
  if(!segmentDistance(root,to.bottom+Math::Vector3d(0,to.height*.5f,0),body.bottom,body.bottom+Math::Vector3d(0,body.height,0),distance))return false;
  if(distance.squared<=body.radius*body.radius)return true;
 }
 return false;
}
static bool selectWeaponTargets(uint height, const Math::Vector3d &feet, float yaw, const Math::Vector3d &root,
		const WeaponTargetVisibility &visibility, const Common::Array<KnifeTarget> &targets, Common::Array<uint> &selected, uint weapon) {
	if (height>2 || !pointValid(feet) || !pointValid(root) || !(fabsf(yaw)<100000) || targets.size()>50) return false;
	struct Candidate { uint actor; uint32 key; }; Common::Array<Candidate> candidates;
	for (uint t=0;t<targets.size();++t) {
		const KnifeTarget &target=targets[t];
		// The original linked profile can exceed sixteen shapes: Yawn owns28.
		// Keep a bounded byte-ID profile without truncating its tail.
		if (!pointValid(target.position) || target.capsules.empty() || target.capsules.size()>256) return false;
		bool contact=false;
		for (uint c=0;c<target.capsules.size();++c) {
			const KnifeCapsule &capsule=target.capsules[c];
			if (!pointValid(capsule.bottom) || !(capsule.radius>=0 && capsule.radius<10000 && capsule.height>=0 && capsule.height<10000)) return false;
			if (weaponVolumeContact(height,feet,yaw,capsule,weapon)) {
				bool clear=false;
				if(!visibility.targetClear(target.actor,root,capsule.bottom+Math::Vector3d(0,capsule.height*0.5f,0),clear))return false;
				if(clear){contact=true;break;}
			}
		}
		if (!contact) continue;
		const Math::Vector3d relative=feet-target.position; const float distance=relative.getSquareMagnitude();
		if (!(distance>=0 && distance<2147483648.0f)) return false;
		// Source 0x6ac4c6 packs the accepted candidate ordinal into the
		// low byte of truncated squared distance, then sorts unsigned.
		Candidate candidate; candidate.actor=target.actor; candidate.key=(uint32(distance)&0xffffff00U)|candidates.size();
		uint at=0; while (at<candidates.size() && candidates[at].key<candidate.key) ++at;
		candidates.insert_at(at,candidate);
	}
	Common::Array<uint> result; for (uint i=0;i<MIN<uint>(3,candidates.size());++i) result.push_back(candidates[i].actor);
	selected=result; return true;
}
class MeshWeaponVisibility:public WeaponTargetVisibility {
	const SceneMesh &_walls;
public:
	explicit MeshWeaponVisibility(const SceneMesh &walls):_walls(walls){}
	bool targetClear(uint,const Math::Vector3d &root,const Math::Vector3d &midpoint,bool &clear) const override {
		clear=roomSegmentClear(_walls,root,midpoint);return true;
	}
};
bool selectKnifeTargets(uint height,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
		const SceneMesh &walls,const Common::Array<KnifeTarget> &targets,Common::Array<uint> &selected) {
	const MeshWeaponVisibility visibility(walls);return selectKnifeTargets(height,feet,yaw,root,visibility,targets,selected);
}
bool selectKnifeTargets(uint height,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
		const WeaponTargetVisibility &visibility,const Common::Array<KnifeTarget> &targets,Common::Array<uint> &selected) {
	return selectWeaponTargets(height,feet,yaw,root,visibility,targets,selected,false);
}
bool selectHandgunTargets(uint height,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
		const SceneMesh &walls,const Common::Array<KnifeTarget> &targets,Common::Array<uint> &selected) {
	const MeshWeaponVisibility visibility(walls);return selectHandgunTargets(height,feet,yaw,root,visibility,targets,selected);
}
bool selectHandgunTargets(uint height,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
		const WeaponTargetVisibility &visibility,const Common::Array<KnifeTarget> &targets,Common::Array<uint> &selected) {
	return selectWeaponTargets(height,feet,yaw,root,visibility,targets,selected,true);
}
bool selectFirearmAim(uint height,bool shotgun,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
		const SceneMesh &walls,const Common::Array<KnifeTarget> &targets,int previous,int &target,float &heading) {
	const MeshWeaponVisibility visibility(walls);return selectFirearmAim(height,shotgun,feet,yaw,root,visibility,targets,previous,target,heading);
}
bool selectFirearmAim(uint height,bool shotgun,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
		const WeaponTargetVisibility &visibility,const Common::Array<KnifeTarget> &targets,int previous,int &target,float &heading) {
	if(height>2 || !pointValid(feet) || !pointValid(root) || !(fabsf(yaw)<100000) || targets.size()>50)return false;
	int chosen=-1;float best=1e10f,angle=yaw;
	for(const auto &candidate:targets){
		if(!pointValid(candidate.position) || candidate.actor>0x7fffffffU)return false;
		const Math::Vector3d relative=candidate.position-feet;
		const float distance=relative.getSquareMagnitude();
		if(relative.x()*sinf(yaw)+relative.z()*cosf(yaw)<=0 || distance<0.001f)continue;
		const float aim=atan2f(relative.x(),relative.z());
		Common::Array<KnifeTarget> one;one.push_back(candidate);Common::Array<uint> accepted;
		if(!selectWeaponTargets(height,feet,aim,root,visibility,one,accepted,shotgun ? 2 : 1))return false;
		if(accepted.empty())continue;
		if(int(candidate.actor)==previous){chosen=previous;angle=aim;break;}
		if(distance<best){best=distance;chosen=int(candidate.actor);angle=aim;}
	}
	target=chosen;heading=angle;return true;
}
bool initializeCrimsonHealth(uint hpSetting, CampaignRandom &random, EnemyActor &actor, uint difficulty) {
	if (hpSetting>2 || difficulty>3) return false;
	// Family 0x14 uses c44508[0x14] -> c44618 = {300,2600}.
	uint low=hpSetting==2 ? 1450 : 300, high=hpSetting==1 ? 1450 : 2600;
	CampaignRandom rng=random;
	// 0x571c30: source low-16-bit uniform, symmetric power distribution
	// with a single-precision reciprocal exponent, then byte quantization.
	const float uniform=(rng.next()&0xffff)*0.0000152587890625f;
	const float exponent=1.0f/1.8f;
	const double normal=1.0/pow(0.5,double(exponent));
	const float weight=float(uniform<0.5f ? pow(double(uniform),double(exponent))*0.5*normal :
		1.0-pow(double(1.0f-uniform),double(exponent))*0.5*normal);
	const uint sample=byte(uint(CLIP(weight,0.0f,1.0f)*256));
	uint health=low+sample*(high-low)/255;
	// 5e13c0: ordinary zombie family 0x14 uses the default Very Easy
	// multiplier (0.5), after quantization and the authored HP setting.
	if(difficulty==3)health/=2;
	actor.health=actor.maxHealth=health; random=rng; return true;
}
bool initializeCryptBossHealth(uint hpSetting,CampaignRandom &random,EnemyActor &actor,uint difficulty) {
 if(difficulty>3)return false;
 auto next=actor;auto rng=random;if(!initializeCrimsonHealth(hpSetting,rng,next,0))return false;
 //5e13c0/5e2430 use0.75 for family34 on Very Easy.5ba7c0
 // adds1000, then a second1000 on Easy/VeryEasy, independently of RNG.
 const uint health=difficulty==3 ? uint(float(next.health)*.75f):next.health;
 const uint bonus=difficulty==3 ? 750:1000;
 next.health=next.maxHealth=health+bonus*((difficulty==0 || difficulty==3) ? 2:1);
 actor=next;random=rng;return true;
}
bool crimsonKnifeTarget(const EnemyModel &model, const EnemyActor &actor, KnifeTarget &target) {
	const bool fallen=(ordinaryZombieModel(model.name) || crimsonZombieModel(model.name)) && actor.combatPhase==2;
	if (!actor.health || actor.frozen || (actor.waking && !crimsonZombieModel(model.name)) || (actor.combatPhase && !fallen) || actor.hitInvulnerability>=1 ||
	    actor.bonePose.size()!=model.bones.size() || !pointValid(actor.position) ||
	    !(actor.hitInvulnerability>=0 && actor.scale>0 && actor.scale<10 && fabsf(actor.yaw)<100000)) return false;
	int bone=-1; for (uint b=0;b<model.bones.size();++b) if (model.bones[b].animationId==1) bone=b;
	if (bone<0) return false;
	Math::Vector3d anchor; actor.bonePose[bone].transform(&anchor,true);
	KnifeTarget result; result.position=actor.position;
	// 0x5efaa0 initializes the intact uEm10 broad shape attached to ID 1.
	// 0x6aa990 rotates its offset with the actor, then adds bone position.
	KnifeCapsule capsule;
	// Fallen entry 5f47c0 reduces radius/height to15/30. Center the native
	// prone proxy on the animated pelvis; the standing -100 offset put
	// its visibility ray below the floor and made valid low shots miss.
	capsule.bottom=actor.position+rotate((anchor+Math::Vector3d(0,fallen ? -15 : -100,0))*actor.scale,actor.yaw);
	capsule.radius=fallen ? 15 : 20; capsule.height=fallen ? 30 : 180;
	result.capsules.push_back(capsule); target=result; return true;
}
static bool applyZombieKnife(EnemyActor &actor, const EnemyModel &model, float height, CampaignRandom &random, bool crimson, bool handgun=false,
		float distanceSquared=0, bool front=true) {
	if (!actor.health || actor.health>actor.maxHealth || actor.frozen || actor.waking || actor.combatPhase || actor.hitInvulnerability>=1 ||
	    !(fabsf(height)<10000 && actor.hitInvulnerability>=0) || actor.motion>=model.signals.size() ||
	    actor.motion>=model.motions.size() || !model.motions[actor.motion].frames ||
	    !(actor.frame>=0 && actor.frame<=model.motions[actor.motion].frames-1)) return false;
	byte flags=0;
	for (uint s=0;s<model.signals[actor.motion].size();++s)
		if (model.signals[actor.motion][s].frame==uint(actor.frame)) flags|=model.signals[actor.motion][s].flags;
	// Original cd0938/state8 ->5eeda0 delegates ordinary firearm damage
	// to5edb40 except during MSL bit4 or the final two motion units.
	const bool recovering=handgun && !crimson && actor.controller==8;
	if (!(actor.controller<=2 || (!crimson && actor.controller==3) || recovering || (actor.controller>=11 && actor.controller<=15))) return false;
	EnemyActor next=actor; CampaignRandom rng=random;
	const uint damage=handgun ? 200 : 140+(height>180 ? 200 : 0); rng.next(); // 0x572250, zero variance still consumes a word.
	next.health=next.health>damage ? next.health-damage : 0;
	if(recovering && ((flags&4) || float(model.motions[actor.motion].frames-1)-actor.frame<2)){
		// Protected recovery still takes damage, but5eeda0 keeps at least
		// one HP and leaves the get-up motion running. It is not immunity.
		next.health=MAX(1U,next.health);rng.next(); // Existing5e7020 blood-direction boundary.
		actor=next;random=rng;return true;
	}
	// 5edb40 class2: health-conditioned fall, then the MSL marker.
	bool knocked=false;
	if (handgun && next.health && next.health<900) knocked=rng.nextByte()%(next.health<500 ? 3 : 7)==1;
	if (!knocked) knocked=(flags&8) && !(rng.nextByte()&3);
	bool stagger=false;
	if (handgun && next.health && !knocked) {
		// At >=300 units the ordinary reaction is blood/yaw only. The
		// close-range branch can enter reaction2 (5ebf30), not a fall.
		stagger=distanceSquared<90000 && !(rng.next()&0x54);
		if (!stagger) {
			rng.next(); // Blood direction.
			rng.next(); // Blood effect.
			next.yaw+=(rng.next()&1) ? 0.15707963705062866f : -0.15707963705062866f;
		}
	} else if (next.health && !knocked) rng.next();
	rng.next(); // Common blood-effect selection 0x5edcf1.
	if (!next.health || knocked) {
		next.combatPhase=1; next.mirrored=false; next.frame=0; next.actionSignals=0; next.actionInitialized=false;
		next.secondaryWeight=0; next.ordinaryBlend=0; next.recoiling=false;
		next.hitInvulnerability=18000;
		if (!next.health && crimson) { next.motion=127; next.downOrientation=1; }
		else { next.downOrientation=(rng.nextByte()&1) ? 1 : 0; next.motion=next.downOrientation ? 19 : 82; }
		if (next.motion>=model.motions.size() || !model.motions[next.motion].frames) return false;
	} else if (stagger) {
		// Intact ordinary 5ebf30, default +16d0 branch. Every action
		// replaces BOTH walking tracks; retaining the gait blend can make
		// a falling actor look standing and then teleport into a get-up.
		const uint back[]={14,83,84};
		next.motion=crimson ? (front ? 123:124) : front ? back[rng.nextByte()%3] : 15;
		if(next.motion>=model.motions.size() || !model.motions[next.motion].frames)return false;
		next.frame=0;next.secondaryWeight=0;next.ordinaryBlend=0;next.mirrored=false;
		next.recoiling=true;next.actionSignals=0;next.actionInitialized=false;
		rng.next(); // Reaction entry's presentation choice.
	}
	actor=next; random=rng; return true;
}
bool applyCrimsonKnife(EnemyActor &actor, const EnemyModel &model, float height, CampaignRandom &random) {
	return applyZombieKnife(actor,model,height,random,true);
}
bool applyCrimsonFirearm(EnemyActor &actor,const EnemyModel &model,float height,CampaignRandom &random,
 bool shotgun,bool critical,float distanceSquared,bool front) {
 if(crimsonZombieModel(model.name) && actor.combatPhase==2 && actor.health && !actor.frozen && !actor.waking){
  auto next=actor;auto rng=random;rng.next();const uint damage=shotgun ? 1000:200;
  next.health=next.health>damage ? next.health-damage:0;next.recoiling=false;next.secondaryWeight=0;
  if(next.health){next.motion=next.downOrientation ? 118:117;next.frame=0;next.combatPhase=0;next.controller=8;next.waking=true;}
  else next.combatPhase=3;
  if(next.motion>=model.motions.size() || !model.motions[next.motion].frames)return false;actor=next;random=rng;return true;
 }
 if(crimsonZombieModel(model.name) && actor.waking && actor.health && !actor.frozen && actor.controller==8 && actor.motion<model.motions.size() && actor.motion<model.signals.size()){
  byte flags=0;for(const auto &signal:model.signals[actor.motion])if(signal.frame==uint(actor.frame))flags|=signal.flags;
  const bool protectedRecovery=(flags&4) || float(model.motions[actor.motion].frames-1)-actor.frame<2;
  if(protectedRecovery){auto next=actor;auto rng=random;rng.next();next.health=MAX(1U,next.health>(shotgun ? 1000U:200U) ? next.health-(shotgun ? 1000U:200U):0U);rng.next();actor=next;random=rng;return true;}
  auto next=actor;next.waking=false;next.controller=1;
  if(!applyCrimsonFirearm(next,model,height,random,shotgun,false,distanceSquared,front))return false;
  if(!next.combatPhase && !next.recoiling && next.motion==actor.motion){next.waking=true;next.controller=8;}
  actor=next;return true;
 }
 if(!crimsonZombieModel(model.name) || !(distanceSquared>=0 && distanceSquared<1e10f) ||
    !actor.health || actor.frozen || actor.waking || actor.combatPhase || actor.hitInvulnerability>=1 ||
    actor.motion>=model.signals.size() || actor.motion>=model.motions.size() || !model.motions[actor.motion].frames ||
    !(actor.frame>=0 && actor.frame<=model.motions[actor.motion].frames-1) ||
    !(actor.controller<=2 || (actor.controller>=11 && actor.controller<=15)) || !(fabsf(height)<10000))return false;
 if(!shotgun && !critical)return applyZombieKnife(actor,model,height,random,true,true,distanceSquared,front);
 EnemyActor next=actor;CampaignRandom rng=random;uint damage=200;
 if(critical){damage=9999;rng.next();} // original class16 dispatch, no head loss for elder flag800000.
 if(shotgun){damage=height>180 ? 1300:1000;if(distanceSquared>160000)damage/=2;else if(distanceSquared>40000)damage=damage*2/3;}
 rng.next();next.health=next.health>damage ? next.health-damage:0;
 bool fall=!next.health;
 //5edb40 elder flag800000: surviving class4 packet takes the blood/yaw
 // path half the time. Other accepted packets enter the shared fall/recoil.
 if(shotgun && !fall)fall=model.name!="em1b" || (rng.nextByte()&1)!=0;
 next.secondaryWeight=0;next.ordinaryBlend=0;next.recoiling=false;
 if(fall){next.motion=next.health ? (front ? 19:82):127;next.frame=0;next.combatPhase=1;next.downOrientation=front ? 1:0;next.mirrored=false;next.actionInitialized=false;next.actionSignals=0;next.hitInvulnerability=18000;}
 else{rng.next();rng.next();next.yaw+=(rng.next()&1) ? .157079637f:-.157079637f;}
 if(next.motion>=model.motions.size() || !model.motions[next.motion].frames)return false;
 actor=next;random=rng;return true;
}
bool applyOpeningZombieKnife(EnemyActor &actor, const EnemyModel &model, float height, CampaignRandom &random) {
	return ordinaryZombieModel(model.name) && applyZombieKnife(actor,model,height,random,false);
}
bool applyZombieMagnum(EnemyActor &actor,const EnemyModel &model,float height,CampaignRandom &random,
 float distanceSquared,bool headContact,bool front,bool primary){
 if(!(ordinaryZombieModel(model.name) || crimsonZombieModel(model.name)) || !actor.health || actor.health>actor.maxHealth || actor.frozen ||
    !(fabsf(height)<10000 && distanceSquared>=0 && distanceSquared<1e10f && actor.frame>=0 && actor.hitInvulnerability>=0) || actor.motion>=model.motions.size() || !model.motions[actor.motion].frames || actor.frame>model.motions[actor.motion].frames-1)return false;
 auto next=actor;auto rng=random;
 if(actor.combatPhase==2){
  rng.next();next.health=next.health>2500 ? next.health-2500:0;next.recoiling=false;next.secondaryWeight=0;next.ordinaryBlend=0;
  if(!next.health)next.combatPhase=3;
  else{next.motion=crimsonZombieModel(model.name) ? (next.downOrientation ? 118:117):(next.downOrientation ? 10:9);next.frame=0;next.combatPhase=0;next.controller=8;next.waking=crimsonZombieModel(model.name);}
 }else{
  bool protectedRecovery=false;
  if(actor.controller==8){byte flags=0;if(actor.motion<model.signals.size())for(const auto &s:model.signals[actor.motion])if(s.frame==uint(actor.frame))flags|=s.flags;
   protectedRecovery=(flags&4) || float(model.motions[actor.motion].frames-1)-actor.frame<2;
  }else if(actor.waking || actor.combatPhase || actor.hitInvulnerability>=1 || !(actor.controller<=3 || (actor.controller>=11 && actor.controller<=15)))return false;
  rng.next();next.health=next.health>2500 ? next.health-2500:0;
  if(protectedRecovery){next.health=MAX(1U,next.health);rng.next();actor=next;random=rng;return true;}
  const bool headChance=rng.nextByte()%10>2;
  next.headDestroyed=primary && !next.health && model.name!="em1b" && headContact && (distanceSquared>160000 || height>120) && headChance;
  next.combatPhase=1;next.frame=0;next.secondaryWeight=0;next.ordinaryBlend=0;next.recoiling=false;next.waking=false;
  next.actionInitialized=false;next.actionSignals=0;next.hitInvulnerability=18000;next.mirrored=false;
  if(next.headDestroyed){const uint delay=rng.nextByte()&1;rng.next();next.downTimer=20+rng.nextByte()%20;
   if(delay){next.motion=actor.motion;next.frame=actor.frame;next.headFallPending=true;}
   else if(!front){next.motion=18;next.downOrientation=0;}
   else{next.motion=rng.nextByte()%3==0 ? 82:19;next.downOrientation=1;}
  }else{rng.next();rng.next();next.downOrientation=front && height>=80 ? 1:0;next.motion=crimsonZombieModel(model.name) && !next.health ? 127:next.downOrientation ? 19:82;}
 }
 if(next.motion>=model.motions.size() || !model.motions[next.motion].frames)return false;
 actor=next;random=rng;return true;
}
bool applyOpeningZombieHandgun(EnemyActor &actor,const EnemyModel &model,float height,CampaignRandom &random,
		bool critical,float distanceSquared,bool headContact,bool front) {
	if(!ordinaryZombieModel(model.name) || !(distanceSquared>=0 && distanceSquared<1e10f))return false;
	if(actor.combatPhase==2 && actor.health && !actor.frozen && !actor.waking){
		// 5ef170 converts critical class16 to2 on a downed body. A
		// surviving hit requests get-up; lethal hits retain the lying pose.
		EnemyActor next=actor;CampaignRandom rng=random;rng.next();
		next.health=next.health>200 ? next.health-200 : 0;
		next.secondaryWeight=0;next.ordinaryBlend=0;next.recoiling=false;
		if(next.health){next.motion=next.downOrientation ? 10 : 9;next.frame=0;next.combatPhase=0;next.controller=8;}
		else next.combatPhase=3;
		if(next.motion>=model.motions.size() || !model.motions[next.motion].frames)return false;
		actor=next;random=rng;return true;
	}
	// 5eeda0 converts class16 to class2 throughout recovery, including its
	// unprotected frames. The critical packet is spent, without decapitation.
	if(!critical || actor.controller==8)return applyZombieKnife(actor,model,height,random,false,true,distanceSquared,front);
	if(!actor.health || actor.health>actor.maxHealth || actor.frozen || actor.waking || actor.combatPhase || actor.hitInvulnerability>=1 ||
	   !(fabsf(height)<10000 && actor.hitInvulnerability>=0) || actor.motion>=model.motions.size() ||
	   !model.motions[actor.motion].frames || !(actor.frame>=0 && actor.frame<=model.motions[actor.motion].frames-1) ||
	   !(actor.controller<=3 || (actor.controller>=11 && actor.controller<=15)))return false;
	EnemyActor next=actor;CampaignRandom rng=random;
	rng.next();rng.next(); // Class16: 9999 damage, then its normal table damage.
	next.health=0;next.headDestroyed=headContact && (distanceSquared>160000 || height>120);
	next.combatPhase=1;next.mirrored=false;next.frame=0;next.secondaryWeight=0;next.ordinaryBlend=0;next.recoiling=false;
	next.actionInitialized=false;next.actionSignals=0;next.hitInvulnerability=18000;
	if(next.headDestroyed){
		const uint delay=rng.nextByte()&1;rng.next(); // Reaction selector, common blood selection.
		next.downTimer=20+rng.nextByte()%20;
		if(delay){next.motion=actor.motion;next.frame=actor.frame;next.headFallPending=true;}
		else if(!front){next.motion=18;next.downOrientation=0;}
		else {next.motion=rng.nextByte()%3==0 ? 82 : 19;next.downOrientation=1;}
	}else{
		rng.next();rng.next();next.downOrientation=(rng.nextByte()&1) ? 1 : 0;next.motion=next.downOrientation ? 19 : 82;
	}
	if(next.motion>=model.motions.size() || !model.motions[next.motion].frames)return false;
	actor=next;random=rng;return true;
}
bool shotgunVolumeContact(uint height,const Math::Vector3d &feet,float yaw,const KnifeCapsule &capsule){return weaponVolumeContact(height,feet,yaw,capsule,2);}
bool selectShotgunTargets(uint height,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
 const SceneMesh &walls,const Common::Array<KnifeTarget> &targets,Common::Array<uint> &selected){const MeshWeaponVisibility visibility(walls);return selectShotgunTargets(height,feet,yaw,root,visibility,targets,selected);}
bool selectShotgunTargets(uint height,const Math::Vector3d &feet,float yaw,const Math::Vector3d &root,
 const WeaponTargetVisibility &visibility,const Common::Array<KnifeTarget> &targets,Common::Array<uint> &selected){return selectWeaponTargets(height,feet,yaw,root,visibility,targets,selected,2);}
bool applyOpeningZombieShotgun(EnemyActor &actor,const EnemyModel &model,float height,CampaignRandom &random,
		float distanceSquared,bool headContact,bool front,uint &headCounter,uint difficulty) {
	if(headCounter<=31 && difficulty<=3 && ordinaryZombieModel(model.name) && actor.combatPhase==2 && actor.health && !actor.frozen && !actor.waking &&
	   distanceSquared>=0 && distanceSquared<1e10f && fabsf(height)<10000){
		EnemyActor next=actor;CampaignRandom rng=random;rng.next();
		next.health=next.health>1000 ? next.health-1000 : 0;
		next.secondaryWeight=0;next.ordinaryBlend=0;next.recoiling=false;
		if(next.health){next.motion=next.downOrientation ? 10 : 9;next.frame=0;next.combatPhase=0;next.controller=8;}
		else next.combatPhase=3;
		if(next.motion>=model.motions.size() || !model.motions[next.motion].frames)return false;
		actor=next;random=rng;return true;
	}
	if(headCounter>31 || difficulty>3 || !ordinaryZombieModel(model.name) || !(distanceSquared>=0 && distanceSquared<1e10f) ||
	   !actor.health || actor.health>actor.maxHealth || actor.frozen || actor.waking || actor.combatPhase || actor.hitInvulnerability>=1 ||
	   !(fabsf(height)<10000 && actor.hitInvulnerability>=0) || actor.motion>=model.motions.size() || actor.motion>=model.signals.size() ||
	   !model.motions[actor.motion].frames || !(actor.frame>=0 && actor.frame<=model.motions[actor.motion].frames-1) ||
	   !(actor.controller<=3 || actor.controller==8 || (actor.controller>=11 && actor.controller<=15)))return false;
	EnemyActor next=actor;CampaignRandom rng=random;
	// Retail class4 (item6), c44838:1000; +300 above180, 2/3 beyond200,
	// half beyond400. Protected recovery instead uses the unmodified table.
	uint damage=1000;
	byte flags=0;for(const auto &signal:model.signals[actor.motion])if(signal.frame==uint(actor.frame))flags|=signal.flags;
	const bool protectedRecovery=actor.controller==8 && ((flags&4) || float(model.motions[actor.motion].frames-1)-actor.frame<2);
	if(!protectedRecovery){if(height>180)damage+=300;if(distanceSquared>160000)damage/=2;else if(distanceSquared>40000)damage=damage*2/3;}
	rng.next();next.health=next.health>damage ? next.health-damage : 0;
	if(protectedRecovery){next.health=MAX(1U,next.health);rng.next();actor=next;random=rng;return true;}
	static const byte heads[2][96]={
		{0,1,0,0,1,0,1,1,0,0,1,0,1,0,0,1,0,0,1,0,1,0,0,1,0,1,0,1,0,1,0,0,0,1,0,0,1,0,0,0,1,0,0,0,1,0,0,0,0,0,1,0,0,0,1,0,0,1,0,0,0,1,0,0,0,0,0,1,0,0,0,0,1,0,0,0,1,0,0,0,0,0,1,0,1,0,0,0,0,0,0,1,0,0,0,0},
		{0,1,0,1,1,0,1,1,0,1,1,0,1,0,1,1,0,1,1,0,1,0,1,1,0,1,0,1,0,1,0,1,0,1,0,1,1,0,0,1,1,0,0,1,1,0,0,0,0,0,1,0,0,0,1,0,0,1,0,0,1,1,0,0,0,0,0,1,0,0,1,0,1,0,1,0,1,0,0,0,0,0,1,0,1,0,0,1,0,0,0,1,0,0,0,0},
	};
	// 4eb130 cycles a shared manager cursor, then5ebda0 looks up a source
	// table. This native cursor is separate until the global event scheduler
	// is translated. This is not the Magnum's70% random-byte rule.
	uint cursor=headCounter;bool destroyChance=false;
	if(height>140){cursor=(cursor+1)&31;if(distanceSquared<=90000)destroyChance=heads[difficulty==3 ? 1 : 0][cursor+(distanceSquared>40000 ? 64 : distanceSquared>10000 ? 32 : 0)]!=0;}
	next.headDestroyed=destroyChance && headContact;
	if(next.headDestroyed)next.health=0;
	next.combatPhase=1;next.mirrored=false;next.frame=0;next.secondaryWeight=0;next.ordinaryBlend=0;next.recoiling=false;
	next.actionInitialized=false;next.actionSignals=0;next.hitInvulnerability=18000;
	// Retain the native ordinary fall presentation. Retail per-part flags,
	// special zombie variants and all recoil controllers remain separate work.
	if(next.headDestroyed){
		const uint delay=rng.nextByte()&1;rng.next();next.downTimer=20+rng.nextByte()%20;
		if(delay){next.motion=actor.motion;next.frame=actor.frame;next.headFallPending=true;}
		else if(!front){next.motion=18;next.downOrientation=0;}
		else {next.motion=rng.nextByte()%3==0 ? 82 : 19;next.downOrientation=1;}
	}else{
		rng.next(); // Blood-direction helper; complete recoil ordering remains pending.
		rng.next();next.downOrientation=front && height>=80 ? 1 : 0;next.motion=next.downOrientation ? 19 : 82;
	}
	if(next.motion>=model.motions.size() || !model.motions[next.motion].frames)return false;
	actor=next;random=rng;headCounter=cursor;return true;
}
bool advanceCrimsonRecoil(EnemyActor &actor,const EnemyModel &model,uint32 elapsed,Math::Vector3d &displacement) {
 if(!crimsonZombieModel(model.name) || !actor.recoiling || !actor.health || actor.frozen || actor.waking || actor.combatPhase || !elapsed || actor.motion>=model.motions.size())return false;
 const auto &clip=model.motions[actor.motion];if(!clip.frames || !(actor.frame>=0 && actor.frame<=clip.frames-1))return false;
 auto next=actor;const float end=MIN<float>(clip.frames-1,next.frame+MIN<uint32>(elapsed,100)*.03f);Math::Vector3d local;float turn;
 if(!planarRootDelta(clip,next.frame,end,false,local,turn))return false;
 displacement=rotate(local*next.scale,next.yaw);next.yaw+=turn;next.frame=end;
 if(end>=clip.frames-1){next.recoiling=false;next.actionInitialized=false;next.actionSignals=0;next.controller=1;next.pursuitInitialized=false;}
 actor=next;return true;
}
bool advanceCrimsonFall(EnemyActor &actor, const EnemyModel &model, uint32 elapsed,
		CampaignRandom &random, Math::Vector3d &displacement) {
	if (!elapsed || actor.combatPhase<1 || actor.combatPhase>3 || actor.frozen || actor.waking || actor.motion>=model.motions.size()) return false;
	if (actor.combatPhase==3) return false;
	if (!actor.maxHealth || actor.health>actor.maxHealth || actor.downOrientation>1 || !pointValid(actor.position) ||
	    !(actor.scale>0 && actor.scale<10 && fabsf(actor.yaw)<100000 && actor.downTimer>=0 && actor.downTimer<10000) ||
	    !model.motions[actor.motion].frames || !(actor.frame>=0 && actor.frame<=model.motions[actor.motion].frames-1)) return false;
	EnemyActor next=actor; CampaignRandom rng=random; Math::Vector3d movement;
	const float units=MIN<uint32>(elapsed,100)*0.03f;
	if (next.combatPhase==2) {
		next.downTimer=MAX(0.0f,next.downTimer-units);
		if (!next.downTimer) {
			next.combatPhase=0; next.motion=next.downOrientation ? 118 : 117; next.frame=0; next.waking=true; next.controller=8;
			if (next.motion>=model.motions.size() || !model.motions[next.motion].frames) return false;
		}
	} else {
		const MotionClip &clip=model.motions[next.motion]; const float frame=MIN<float>(clip.frames-1,next.frame+units*1.1f);
		Math::Vector3d local; float angle;
		if (!planarRootDelta(clip,next.frame,frame,false,local,angle)) return false;
		movement=rotate(local*next.scale,next.yaw); next.yaw+=angle;
		// 0x5eccf3 turns the body during the first 30 animation frames.
		if (frame<30) next.yaw+=units*0.05235987901687622f;
		next.frame=frame;
		if (frame>=clip.frames-1) {
			next.hitInvulnerability=0;
			if (!next.health) { next.combatPhase=3; next.motion=23; next.frame=0; rng.next(); } // Death entry's source effect timer.
			else {
				// State 7 stops playback at the fall's final pose; it does
				// not substitute a different lying animation on entry.
				next.combatPhase=2;
				next.downTimer=90+rng.nextByte()%120;
				rng.next(); // Fallen-state entry's one-in-four presentation choice.
			}
			if (next.motion>=model.motions.size() || !model.motions[next.motion].frames) return false;
		}
	}
	actor=next; random=rng; displacement=movement; return true;
}
} // namespace HD
} // namespace Reevengi
