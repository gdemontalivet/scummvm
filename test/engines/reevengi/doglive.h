#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/dog.h"
#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/enemycombat.h"
#include "common/crc.h"
#include "engines/reevengi/hd/combat.h"
#include "common/endian.h"
class HDDogLiveTestSuite : public CxxTest::TestSuite {
	Reevengi::HD::EnemyModel model() {
		using namespace Reevengi::HD; EnemyModel result; result.name="em002"; result.motions.resize(61);
		for (auto &clip:result.motions) {
			clip.frames=20; clip.loopFrame=0; MotionTrack root; root.boneId=255; root.usage=4;
			MotionKey first,last; first.frame=0; last.frame=19; first.value=Math::Vector4d(0,0,0,0); last.value=Math::Vector4d(0,0,19,0);
			root.keys.push_back(first); root.keys.push_back(last); clip.tracks.push_back(root);
		}
		return result;
	}
public:
 void testDogSoundsCrossFramesOnceAndRefusePausedClock(){
  using namespace Reevengi::HD;auto source=model();source.signals.resize(source.motions.size());
  for(uint frame:{0U,1U,3U}){EnemyModel::Signal marker;marker.frame=frame;marker.sound=frame+5;source.signals[0].push_back(marker);}
  EnemyActor dog;dog.dog.active=true;dog.dog.limit=.1f;dog.controller=2;dog.health=900;CampaignRandom random;Math::Vector3d delta;
  TS_ASSERT(advanceDog(dog,source,Math::Vector3d(0,0,1000),Math::Vector3d(0,0,1000),0,false,100,random,delta));
  TS_ASSERT_EQUALS(dog.dog.soundCues.size(),3U);TS_ASSERT_EQUALS(dog.dog.soundCues[0],4U);TS_ASSERT_EQUALS(dog.dog.soundCues[2],7U);
  TS_ASSERT(!advanceDog(dog,source,Math::Vector3d(),Math::Vector3d(),0,false,0,random,delta));TS_ASSERT_EQUALS(dog.frame,3.f);TS_ASSERT_EQUALS(dog.dog.soundCues.size(),3U);
  TS_ASSERT(advanceDog(dog,source,Math::Vector3d(0,0,1000),Math::Vector3d(0,0,1000),0,false,33,random,delta));TS_ASSERT(dog.dog.soundCues.empty());
 }
 void testDogSoundWrapKeepsTailBeforeLoopStart(){
  using namespace Reevengi::HD;auto source=model();source.signals.resize(source.motions.size());
  for(uint frame:{0U,2U,19U}){EnemyModel::Signal marker;marker.frame=frame;marker.sound=frame+1;source.signals[0].push_back(marker);}
  EnemyActor dog;dog.dog.active=true;dog.dog.limit=.1f;dog.dog.soundStart=false;dog.controller=2;dog.health=900;dog.frame=18;CampaignRandom random;Math::Vector3d delta;
  TS_ASSERT(advanceDog(dog,source,Math::Vector3d(0,0,1000),Math::Vector3d(0,0,1000),0,false,100,random,delta));
  TS_ASSERT_EQUALS(dog.frame,2.f);TS_ASSERT_EQUALS(dog.dog.soundCues.size(),3U);
  TS_ASSERT_EQUALS(dog.dog.soundCues[0],19U);TS_ASSERT_EQUALS(dog.dog.soundCues[1],0U);TS_ASSERT_EQUALS(dog.dog.soundCues[2],2U);
 }
 void testDogHitClipEndPublishesBeforeDeathMotionReplacement(){
  using namespace Reevengi::HD;auto source=model();source.signals.resize(source.motions.size());
  EnemyModel::Signal tail;tail.frame=19;tail.sound=9;source.signals[16].push_back(tail);
  EnemyModel::Signal start;start.frame=0;start.sound=12;source.signals[19].push_back(start);
  EnemyActor dog;dog.dog.active=true;dog.dog.limit=.1f;dog.dog.soundStart=false;dog.motion=16;dog.frame=18;dog.combatPhase=1;CampaignRandom random;Math::Vector3d delta;
  TS_ASSERT(advanceDog(dog,source,Math::Vector3d(),Math::Vector3d(),0,false,100,random,delta));
  TS_ASSERT_EQUALS(dog.motion,19U);TS_ASSERT_EQUALS(dog.dog.soundCues.size(),1U);TS_ASSERT_EQUALS(dog.dog.soundCues[0],8U);
  TS_ASSERT(advanceDog(dog,source,Math::Vector3d(),Math::Vector3d(),0,false,33,random,delta));
  TS_ASSERT_EQUALS(dog.dog.soundCues.size(),1U);TS_ASSERT_EQUALS(dog.dog.soundCues[0],11U);
  TS_ASSERT(advanceDog(dog,source,Math::Vector3d(),Math::Vector3d(),0,false,33,random,delta));TS_ASSERT(dog.dog.soundCues.empty());
 }
 void testNonLatchingBiteEntersAuthoredReboundBeforeAnotherAttack(){
  using namespace Reevengi::HD;auto source=model();EnemyActor dog;dog.dog.active=dog.dog.released=true;dog.dog.contactDone=true;dog.dog.substate=4;dog.dog.playback=1;dog.dog.limit=.1f;
  dog.health=dog.maxHealth=900;dog.controller=7;dog.motion=8;dog.frame=10;CampaignRandom random;Math::Vector3d delta;
  TS_ASSERT(advanceDog(dog,source,Math::Vector3d(0,0,70),Math::Vector3d(0,0,70),0,true,33,random,delta));
  TS_ASSERT_EQUALS(dog.motion,41U);TS_ASSERT(dog.dog.contactDone);TS_ASSERT_EQUALS(dog.controller,7U);
  for(uint n=0;n<25&&dog.controller==7;++n)TS_ASSERT(advanceDog(dog,source,Math::Vector3d(0,0,70),Math::Vector3d(0,0,70),0,true,33,random,delta));
  TS_ASSERT_EQUALS(dog.controller,5U);TS_ASSERT(!dog.dog.contactDone);
 }
 void testDogFootprintStopsCrossingPlayerButAllowsRetreatAndOtherFloors(){
  using namespace Reevengi::HD;EnemyActor dog;dog.dog.active=true;dog.position=Math::Vector3d(0,0,-100);
  auto step=dogPlayerClearance(dog,Math::Vector3d(),Math::Vector3d(0,0,200));TS_ASSERT_EQUALS(step,Math::Vector3d(0,0,50));
  TS_ASSERT_EQUALS(dogPlayerClearance(dog,Math::Vector3d(),Math::Vector3d(0,0,-20)),Math::Vector3d(0,0,-20));
  TS_ASSERT_EQUALS(dogPlayerClearance(dog,Math::Vector3d(0,100,0),Math::Vector3d(0,0,200)),Math::Vector3d(0,0,200));
  dog.position=Math::Vector3d(0,0,-40);step=dogPlayerClearance(dog,Math::Vector3d(),Math::Vector3d(3,0,20));TS_ASSERT_EQUALS(step,Math::Vector3d(3,0,0));
 }
 void testShotgunDogNearHeadBonusAndFarDamage() {
  using namespace Reevengi::HD;auto source=model();EnemyActor actor;actor.dog.active=true;actor.dog.playback=1.05f;actor.dog.limit=.115191735f;actor.health=actor.maxHealth=900;CampaignRandom random;
  TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,50),true,random,true,true));TS_ASSERT_EQUALS(actor.health,150U);
  actor.combatPhase=0;actor.hitInvulnerability=0;actor.health=900;
  TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,501),true,random,true,true));TS_ASSERT_EQUALS(actor.health,625U);
 }

 void testShotgunUsesSourceDogDamageAndDirectionalDeath() {
  using namespace Reevengi::HD;auto source=model();EnemyActor actor;actor.dog.active=true;actor.dog.playback=1.05f;actor.dog.limit=.115191735f;actor.health=actor.maxHealth=550;CampaignRandom random;
  TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,50),true,random,true));TS_ASSERT_EQUALS(actor.health,0U);TS_ASSERT_EQUALS(actor.motion,16U);TS_ASSERT_EQUALS(actor.combatPhase,1U);
  Math::Vector3d delta;for(uint i=0;i<100 && actor.combatPhase!=3;++i)TS_ASSERT(advanceDog(actor,source,Math::Vector3d(),Math::Vector3d(),0,true,100,random,delta));
  TS_ASSERT_EQUALS(actor.combatPhase,3U);TS_ASSERT_EQUALS(actor.motion,19U);
 }

	void testBalconyIdentitiesAreTheRoomMapRatherThanWhistleCallbackFlags() {
		using namespace Reevengi::HD; uint id=0; const uint expected[]={395,396,397,384,398};
		for (uint i=0;i<5;++i) { TS_ASSERT(enemyPersistentId(2,3,i,id)); TS_ASSERT_EQUALS(id,expected[i]); }
		TS_ASSERT(!enemyPersistentId(2,3,5,id)); TS_ASSERT_EQUALS(id,398U);
	}
	void testSpecialHealthUsesOriginalHalfRangesAndSeparateDogController() {
		using namespace Reevengi::HD; auto source=model(); EnemySpawn spawn; spawn.setting=6; EnemyActor actor; CampaignRandom random;
		for (uint setting=0;setting<3;++setting) {
			spawn.hpSetting=setting; TS_ASSERT(initializeDog(spawn,source,actor,random)); TS_ASSERT(actor.dog.active);
			TS_ASSERT_EQUALS(actor.motion,3U); TS_ASSERT_EQUALS(actor.controller,5U); TS_ASSERT_EQUALS(actor.scale,1);
			TS_ASSERT(actor.health>=uint(setting==2 ? 1100 : 900)); TS_ASSERT(actor.health<=uint(setting==1 ? 1100 : 1300)); TS_ASSERT_EQUALS(actor.health,actor.maxHealth);
		}
		const auto before=random; spawn.hpSetting=3; TS_ASSERT(!initializeDog(spawn,source,actor,random)); TS_ASSERT_SAME_DATA(before.words,random.words,sizeof(before.words));
	}
	void testVeryEasyDogHealthHalvesAfterSamplingWithoutExtraRandomness() {
		using namespace Reevengi::HD;
		for (uint setting : {1U,6U,7U}) for (uint hp=0;hp<3;++hp) for (uint seed=1;seed<32;++seed) {
			auto source=model(); source.name=setting==1 ? "em00" : "em002";
			EnemySpawn spawn; spawn.setting=setting; spawn.hpSetting=hp;
			CampaignRandom baseRandom; baseRandom.seed(seed); EnemyActor base;
			TS_ASSERT(initializeDog(spawn,source,base,baseRandom,0));
			for (uint difficulty=0;difficulty<4;++difficulty) {
				CampaignRandom random; random.seed(seed); EnemyActor actor;
				TS_ASSERT(initializeDog(spawn,source,actor,random,difficulty));
				TS_ASSERT_EQUALS(actor.health,difficulty==3 ? base.health/2 : base.health);
				TS_ASSERT_EQUALS(actor.health,actor.maxHealth);
				TS_ASSERT_SAME_DATA(random.words,baseRandom.words,sizeof(random.words));
				if (difficulty==3) {
					TS_ASSERT_LESS_THAN_EQUALS(actor.health,650U);
					TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,50),true,random,true,true));
					TS_ASSERT_EQUALS(actor.health,0U);
				}
			}
		}
	}
	void testCloseShotgunKnocksDogDownAndFollowupDuringReactionStillDamages() {
		using namespace Reevengi::HD; auto source=model(); EnemyActor actor;
		actor.dog.active=true; actor.dog.playback=1.05f; actor.dog.limit=.115191735f;
		actor.health=actor.maxHealth=1300; CampaignRandom random;
		TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,50),true,random,true,true));
		TS_ASSERT_EQUALS(actor.health,550U); TS_ASSERT_EQUALS(actor.motion,16U); TS_ASSERT_EQUALS(actor.combatPhase,1U);
		TS_ASSERT(!applyDogWeapon(actor,source,Math::Vector3d(0,0,50),true,random,true));
		for (uint tick=0;tick<4;++tick) { Math::Vector3d delta; TS_ASSERT(advanceDog(actor,source,Math::Vector3d(),Math::Vector3d(),0,true,100,random,delta)); }
		TS_ASSERT_EQUALS(actor.hitInvulnerability,0);
		TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,50),true,random,true));
		TS_ASSERT_EQUALS(actor.health,0U);
		for (uint tick=0;tick<100 && actor.combatPhase!=3;++tick) { Math::Vector3d delta; TS_ASSERT(advanceDog(actor,source,Math::Vector3d(),Math::Vector3d(),0,true,100,random,delta)); }
		TS_ASSERT_EQUALS(actor.combatPhase,3U); TS_ASSERT_EQUALS(actor.motion,19U);
	}
	void testNonlethalFollowupDamagesWithoutRestartingExistingDogRecoil() {
		using namespace Reevengi::HD; auto source=model(); EnemyActor actor;
		actor.dog.active=true; actor.dog.playback=1.05f; actor.dog.limit=.115191735f;
		actor.health=actor.maxHealth=1300; CampaignRandom random;
		TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,50),true,random));
		for (uint tick=0;tick<4;++tick) { Math::Vector3d delta; TS_ASSERT(advanceDog(actor,source,Math::Vector3d(),Math::Vector3d(),0,true,100,random,delta)); }
		TS_ASSERT_EQUALS(actor.hitInvulnerability,0); const uint motion=actor.motion,step=actor.dog.step; const float frame=actor.frame;
		TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,50),true,random));
		TS_ASSERT_EQUALS(actor.health,900U); TS_ASSERT_EQUALS(actor.motion,motion); TS_ASSERT_EQUALS(actor.frame,frame); TS_ASSERT_EQUALS(actor.dog.step,step);
	}
	void testSourceWeaponPowerHitAndLethalFallDoNotUseZombieMotions() {
		using namespace Reevengi::HD; auto source=model(); EnemyActor actor; actor.dog.active=true; actor.dog.playback=1.05f; actor.dog.limit=0.115191735f;
		actor.health=actor.maxHealth=900; CampaignRandom random;
		TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,50),false,random)); TS_ASSERT_EQUALS(actor.health,720U); TS_ASSERT_EQUALS(actor.motion,54U); TS_ASSERT(actor.combatPhase);
		TS_ASSERT(!applyDogWeapon(actor,source,Math::Vector3d(0,0,50),true,random));
		Math::Vector3d delta;
		for (uint i=0;i<50 && actor.combatPhase;++i) TS_ASSERT(advanceDog(actor,source,Math::Vector3d(0,0,100),Math::Vector3d(0,0,100),0,true,100,random,delta));
		TS_ASSERT_EQUALS(actor.combatPhase,0); actor.health=200;
		TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,50),true,random)); TS_ASSERT_EQUALS(actor.health,0U); TS_ASSERT_EQUALS(actor.motion,16U);
		for (uint i=0;i<100 && actor.combatPhase!=3;++i) TS_ASSERT(advanceDog(actor,source,Math::Vector3d(0,0,100),Math::Vector3d(0,0,100),0,true,100,random,delta));
		TS_ASSERT_EQUALS(actor.combatPhase,3); TS_ASSERT_EQUALS(actor.motion,19U); TS_ASSERT(!advanceDog(actor,source,Math::Vector3d(),Math::Vector3d(),0,true,100,random,delta));
	}
	void testSourceZeroAttackTimerForcesChoiceWhilePositiveTimerKeepsItsFrameGate() {
		using namespace Reevengi::HD; auto source=model(); CampaignRandom random; Math::Vector3d delta;
		for (uint positive=0;positive<2;++positive) {
			EnemyActor actor; actor.health=actor.maxHealth=900; actor.motion=3; actor.frame=10; actor.controller=5;
			actor.dog.active=true; actor.dog.pairedCaptureBound=true; actor.dog.type=2; actor.dog.playback=1.05f; actor.dog.limit=0.115191735f; actor.dog.substate=1; actor.dog.entered=true; actor.dog.released=true; actor.dog.timer=positive ? 20 : 0;
			TS_ASSERT(advanceDog(actor,source,Math::Vector3d(0,0,500),Math::Vector3d(0,0,500),0,true,100,random,delta));
			TS_ASSERT_EQUALS(actor.controller,positive ? 5U : 6U);
		}
	}
	void testFarCollarHitRetainsMotionAndExpiresItsSourceInvulnerability() {
		using namespace Reevengi::HD; auto source=model(); EnemySpawn spawn; spawn.setting=6; EnemyActor actor; CampaignRandom random;
		TS_ASSERT(initializeDog(spawn,source,actor,random)); actor.dog.released=true; const uint hp=actor.health;
		TS_ASSERT(applyDogWeapon(actor,source,Math::Vector3d(0,0,400),true,random)); TS_ASSERT_EQUALS(actor.health,hp-200); TS_ASSERT_EQUALS(actor.combatPhase,0); TS_ASSERT_EQUALS(actor.motion,3U); TS_ASSERT_EQUALS(actor.hitInvulnerability,10);
		Math::Vector3d delta;
		for (uint i=0;i<4;++i) TS_ASSERT(advanceDog(actor,source,Math::Vector3d(0,0,500),Math::Vector3d(0,0,500),0,false,100,random,delta));
		TS_ASSERT_EQUALS(actor.hitInvulnerability,0);
	}
	void testPausedDogPreservesRandomnessAndRootOutput() {
		using namespace Reevengi::HD; auto source=model(); EnemySpawn spawn; spawn.setting=6; EnemyActor actor; CampaignRandom random;
		TS_ASSERT(initializeDog(spawn,source,actor,random)); const auto before=random; Math::Vector3d delta(7,8,9);
		TS_ASSERT(!advanceDog(actor,source,Math::Vector3d(),Math::Vector3d(),0,true,0,random,delta)); TS_ASSERT_EQUALS(actor.frame,0); TS_ASSERT_EQUALS(delta,Math::Vector3d(7,8,9)); TS_ASSERT_SAME_DATA(before.words,random.words,sizeof(before.words));
	}
 void testPackResponseWindowStartsAfterHurtAndRejectsContactsWithoutConsumingRandomness(){
  using namespace Reevengi::HD;ProgressState p;p.startChris();PlayerDamageState damage;DogGraze queue;CampaignRandom random;
  TS_ASSERT(queueDogGraze(queue,p,damage,1,random));TS_ASSERT(applyDogGraze(queue,p,damage,random));
  TS_ASSERT(queue.recovering);TS_ASSERT_EQUALS(queue.responseMs,1000U);
  const auto rng=random;for(uint i=0;i<100;++i)advanceDogResponse(queue,damage,100);
  TS_ASSERT_EQUALS(queue.responseMs,1000U);TS_ASSERT(!queueDogGraze(queue,p,damage,4,random));
  damage.reaction=-1;damage.invulnerability=0;advanceDogResponse(queue,damage,0);TS_ASSERT_EQUALS(queue.responseMs,1000U);
  for(uint i=0;i<9;++i){advanceDogResponse(queue,damage,100);TS_ASSERT(!dogAttackAllowed(queue,damage));TS_ASSERT(!queueDogGraze(queue,p,damage,4,random));}
  TS_ASSERT_EQUALS(queue.responseMs,100U);TS_ASSERT_SAME_DATA(rng.words,random.words,sizeof(rng.words));TS_ASSERT_EQUALS(p.health,1320U);
  advanceDogResponse(queue,damage,100);TS_ASSERT(dogAttackAllowed(queue,damage));TS_ASSERT(queueDogGraze(queue,p,damage,4,random));
 }
 void testBlockedDogAttackKeepsAnimatingAndMovingButCannotCommitAnotherBite(){
  using namespace Reevengi::HD;auto source=model();EnemySpawn spawn;spawn.setting=1;spawn.type=1;EnemyActor actor;CampaignRandom random;
  TS_ASSERT(initializeDog(spawn,source,actor,random));actor.controller=5;actor.dog.released=true;
  Math::Vector3d delta;const Math::Vector3d target(0,0,100);
  for(uint i=0;i<20;++i){TS_ASSERT(advanceDog(actor,source,target,target,0,true,33,random,delta,false));TS_ASSERT(actor.controller!=6 && actor.controller!=7);}
  actor.controller=5;actor.dog.substate=1;TS_ASSERT(advanceDog(actor,source,target,target,0,true,33,random,delta,true));TS_ASSERT_EQUALS(actor.controller,7U);
 }
	void testGrazeQueuesHealthSeparatelyAndPreservesThreeOriginalRandomWords() {
		using namespace Reevengi::HD; ProgressState progress; progress.startChris(); PlayerDamageState damage; DogGraze queue; CampaignRandom random,expected=random;
		TS_ASSERT(queueDogGraze(queue,progress,damage,1,random)); TS_ASSERT(queue.pending); TS_ASSERT_EQUALS(progress.health,1400U); TS_ASSERT_EQUALS(damage.reaction,-1);
		expected.next(); expected.next(); TS_ASSERT_SAME_DATA(random.words,expected.words,sizeof(expected.words));
		TS_ASSERT(!queueDogGraze(queue,progress,damage,4,random)); TS_ASSERT(applyDogGraze(queue,progress,damage,random)); expected.next();
		TS_ASSERT_EQUALS(progress.health,1320U); TS_ASSERT_EQUALS(damage.reaction,1); TS_ASSERT_EQUALS(damage.invulnerability,10); TS_ASSERT(!queue.pending); TS_ASSERT_SAME_DATA(random.words,expected.words,sizeof(expected.words));
	}
	void testGrazeLethalAndInvulnerableRequestsRetainTheCorrectState() {
		using namespace Reevengi::HD; ProgressState progress; progress.health=80; PlayerDamageState damage; DogGraze queue; CampaignRandom random,before=random;
		damage.invulnerability=0.5f; TS_ASSERT(!queueDogGraze(queue,progress,damage,1,random)); TS_ASSERT_SAME_DATA(random.words,before.words,sizeof(before.words));
		damage.invulnerability=0; TS_ASSERT(!queueDogGraze(queue,progress,damage,2,random)); TS_ASSERT(queueDogGraze(queue,progress,damage,4,random));
		TS_ASSERT(applyDogGraze(queue,progress,damage,random)); TS_ASSERT_EQUALS(progress.health,0U); TS_ASSERT_EQUALS(damage.reaction,6); TS_ASSERT_EQUALS(damage.invulnerability,18000);
	}
	void testGrazeUsesActualJointCapsulesAndRetainsTheRefusedLatchDamageFallback() {
		using namespace Reevengi::HD; auto source=model(); source.bones.resize(2); source.bones[0].animationId=0; source.bones[1].animationId=5;
		EnemyActor actor; actor.dog.active=true; actor.controller=7; actor.motion=8; actor.frame=9; actor.bonePose.resize(2);
		actor.bonePose[0].setToIdentity(); actor.bonePose[1].setToIdentity(); actor.bonePose[0].setPosition(Math::Vector3d(0,35,0)); actor.bonePose[1].setPosition(Math::Vector3d(0,45,50));
		uint reaction=999; TS_ASSERT(dogGrazeContact(source,actor,Math::Vector3d(0,0,80),0,reaction)); TS_ASSERT_EQUALS(reaction,1U);
		TS_ASSERT(dogGrazeContact(source,actor,Math::Vector3d(0,0,80),float(M_PI),reaction)); TS_ASSERT_EQUALS(reaction,4U);
		actor.frame=8; TS_ASSERT(!dogGrazeContact(source,actor,Math::Vector3d(0,0,80),0,reaction)); actor.frame=18; TS_ASSERT(!dogGrazeContact(source,actor,Math::Vector3d(0,0,80),0,reaction));
		actor.frame=9; TS_ASSERT(!dogGrazeContact(source,actor,Math::Vector3d(0,0,151),0,reaction)); actor.dog.contactDone=true; TS_ASSERT(!dogGrazeContact(source,actor,Math::Vector3d(0,0,80),0,reaction));
	}
	void testDogGunTargetsFollowAnimatedTorsoAndHeadWithoutIncludingTheChain() {
		using namespace Reevengi::HD;auto source=model();source.bones.resize(3);
		source.bones[0].animationId=0;source.bones[1].animationId=5;source.bones[2].animationId=150;
		EnemyActor actor;actor.dog.active=true;actor.health=actor.maxHealth=900;actor.position=Math::Vector3d(100,5,200);actor.yaw=float(M_PI/2);
		actor.bonePose.resize(3);for(auto &bone:actor.bonePose)bone.setToIdentity();
		actor.bonePose[0].setPosition(Math::Vector3d(0,60,0));actor.bonePose[1].setPosition(Math::Vector3d(0,80,40));actor.bonePose[2].setPosition(Math::Vector3d(0,1000,0));
		KnifeTarget target;TS_ASSERT(dogWeaponTarget(source,actor,target));TS_ASSERT_EQUALS(target.capsules.size(),2U);
		TS_ASSERT_EQUALS(target.capsules[0].bottom,Math::Vector3d(100,65,200));TS_ASSERT_DELTA(target.capsules[1].bottom.x(),140,.001);
		TS_ASSERT_EQUALS(target.capsules[1].bottom.y(),85);TS_ASSERT_EQUALS(target.capsules[0].height,0);
		actor.bonePose[0].setPosition(Math::Vector3d(0,160,0));TS_ASSERT(dogWeaponTarget(source,actor,target));TS_ASSERT_EQUALS(target.capsules[0].bottom.y(),165);
		actor.hitInvulnerability=1;TS_ASSERT(!dogWeaponTarget(source,actor,target));actor.hitInvulnerability=0;actor.health=0;TS_ASSERT(!dogWeaponTarget(source,actor,target));
	}
	void testDynamicCollarDropSaveAndLegacyPoisonMigration() {
		using namespace Reevengi::HD; ProgressState state; state.startChris(); state.health=650; state.poisonFlags=1;
		state.collarDrop.present=true; state.collarDrop.stage=2; state.collarDrop.room=3; state.collarDrop.position=Math::Vector3d(-918,405,310); state.collarDrop.yaw=1.25f;
		state.campaign.set(1,112); state.campaign.set(1,114); state.campaign.set(2,395);
		Common::Array<byte> data; Common::String error; TS_ASSERT(encodeProgress(state,data,error)); TS_ASSERT_EQUALS(data.size(),uint(kProgressSaveSize)); TS_ASSERT_EQUALS(READ_LE_UINT16(data.data()+4),uint(kProgressSaveVersion));
		ProgressState restored; TS_ASSERT(decodeProgress(data,restored,error)); TS_ASSERT(restored.collarDrop.present); TS_ASSERT_EQUALS(restored.collarDrop.position,state.collarDrop.position); TS_ASSERT_EQUALS(restored.collarDrop.yaw,1.25f);
		data.resize(2592); WRITE_LE_UINT16(data.data()+4,10); WRITE_LE_UINT16(data.data()+6,2592); const Common::CRC32 crc; WRITE_LE_UINT32(data.data()+2588,crc.crcFast(data.data(),2588));
		TS_ASSERT(decodeProgress(data,restored,error)); TS_ASSERT(!restored.collarDrop.present); TS_ASSERT_EQUALS(restored.poisonFlags,1U); TS_ASSERT_EQUALS(restored.health,650U); TS_ASSERT(restored.campaign.get(2,395));
	}
	void testMalformedDropPayloadDoesNotPublishPartialIncomingProgress() {
		using namespace Reevengi::HD; ProgressState state; state.startChris(); state.collarDrop.present=true; state.collarDrop.stage=2; state.collarDrop.room=3; state.collarDrop.position=Math::Vector3d(1,2,3);
		Common::Array<byte> data; Common::String error; TS_ASSERT(encodeProgress(state,data,error)); const auto valid=data; const Common::CRC32 crc;
		for (uint fault=0;fault<5;++fault) {
			data=valid;
			if (fault==0) WRITE_LE_UINT32(data.data()+2588,2);
			if (fault==1) WRITE_LE_UINT32(data.data()+2592,9);
			if (fault==2) WRITE_LE_UINT32(data.data()+2600,0x7fc00000);
			if (fault==3) WRITE_LE_FLOAT32(data.data()+2612,100001);
			if (fault==4) WRITE_LE_UINT32(data.data()+2588,0);
			WRITE_LE_UINT32(data.data()+kProgressSaveSize-4,crc.crcFast(data.data(),kProgressSaveSize-4)); ProgressState retained; retained.health=777;
			TS_ASSERT(!decodeProgress(data,retained,error)); TS_ASSERT_EQUALS(retained.health,777U); TS_ASSERT(!retained.collarDrop.present);
		}
	}
};
