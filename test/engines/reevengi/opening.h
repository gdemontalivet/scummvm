#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/opening.h"
#include "engines/reevengi/hd/enemycombat.h"
#include "engines/reevengi/hd/cupboard.h"

class HDOpeningTestSuite : public CxxTest::TestSuite {
	Reevengi::HD::EnemyModel model() {
		using namespace Reevengi::HD; EnemyModel result; result.name="em10"; result.motions.resize(138); result.signals.resize(138);
		for (uint i=0;i<138;++i) {
			result.motions[i].frames=61; result.motions[i].loopFrame=0;
			MotionTrack track; track.boneId=255; track.usage=4; MotionKey key; track.keys.push_back(key);
			key.frame=60; key.value=Math::Vector4d(0,0,0,0); track.keys.push_back(key); result.motions[i].tracks.push_back(track);
		}
		return result;
	}
public:
	void testNoticedEntryUsesOriginalLungeThenReturnsToPursuit(){
		using namespace Reevengi::HD;auto source=model();EnemyModel::Signal signal;source.signals[48].push_back(signal);
		EnemyActor actor;actor.health=actor.maxHealth=1000;actor.controller=11;actor.requestedParameter=2;actor.walkMotion=5;CampaignRandom random;Math::Vector3d delta;
		const Math::Vector3d far(0,0,9000);
		TS_ASSERT(advanceOpeningZombie(actor,source,far,far,true,true,33,random,delta));TS_ASSERT_EQUALS(actor.motion,48U);TS_ASSERT(actor.actionInitialized);
		for(uint i=0;i<100 && actor.controller==11;++i)TS_ASSERT(advanceOpeningZombie(actor,source,far,far,true,true,33,random,delta));
		TS_ASSERT_EQUALS(actor.controller,1U);TS_ASSERT_EQUALS(actor.requestedParameter,0U);TS_ASSERT(!actor.actionInitialized);
		actor.controller=11;actor.requestedParameter=3;TS_ASSERT(!advanceOpeningZombie(actor,source,far,far,true,true,33,random,delta));
	}
	void testTemporaryEntryProtectionExpiresInBothBodyOwnersAndKeepsSentinels() {
		using namespace Reevengi::HD;const auto source=model();
		for(float clock:{0.f,.1f,2.f,3.f,18000.f,18001.f}){
			EnemyActor actor;actor.health=actor.maxHealth=1000;actor.walkMotion=5;actor.hitInvulnerability=clock;
			CampaignRandom random;Math::Vector3d delta;const Math::Vector3d far(0,0,-9000);
			TS_ASSERT(advanceOpeningZombie(actor,source,far,far,false,true,100,random,delta));
			TS_ASSERT_EQUALS(actor.hitInvulnerability,clock>0 && clock<18000 ? 0.f:clock);
			actor=EnemyActor();actor.health=actor.maxHealth=1000;actor.walkMotion=5;actor.hitInvulnerability=clock;CupboardState entry;
			TS_ASSERT(advanceCupboardActor(entry,actor,source,100,delta));TS_ASSERT_EQUALS(actor.hitInvulnerability,clock>0 && clock<18000 ? 0.f:clock);
		}
		EnemyActor paused;paused.health=paused.maxHealth=1000;paused.hitInvulnerability=2;CampaignRandom random;Math::Vector3d delta;
		TS_ASSERT(!advanceOpeningZombie(paused,source,Math::Vector3d(),Math::Vector3d(),false,true,0,random,delta));TS_ASSERT_EQUALS(paused.hitInvulnerability,2);
	}
	void testOrdinaryDetectionLatchesNoticeAndKeepsItOutsideTheDetectionBox() {
		using namespace Reevengi::HD;const EnemyModel source=model();EnemyActor actor;
		actor.health=actor.maxHealth=1000;actor.scale=1;actor.walkMotion=5;actor.persistentId=18;
		CampaignRandom random;Math::Vector3d delta;const Math::Vector3d near(0,0,300),far(0,0,-9000);
		TS_ASSERT(!crimsonIdleDetects(actor.position,actor.yaw,far,actor.activationFlags));
		TS_ASSERT(advanceOpeningZombie(actor,source,near,near,true,true,33,random,delta));
		TS_ASSERT_EQUALS(actor.controller,1U);TS_ASSERT(actor.activationFlags&0x80000000U);
		ProgressState progress;rememberZombieAwareness(actor,progress);TS_ASSERT(progress.zombieAlerted(18));
		EnemyActor returned;returned.health=returned.maxHealth=1000;returned.scale=1;returned.walkMotion=5;returned.persistentId=18;
		restoreZombieAwareness(returned,progress);TS_ASSERT_EQUALS(returned.controller,1U);
		TS_ASSERT(advanceOpeningZombie(returned,source,far,far,false,true,33,random,delta));
		TS_ASSERT(returned.pursuitInitialized);TS_ASSERT_EQUALS(returned.motion,5U);
	}
	void testOriginalInventoryConditionRowsAreSeparateFromHalfHealthGait() {
		using namespace Reevengi::HD;
		// Classifier 5416d0 reads original double thresholds .25/.5/.75.
		const uint cases[][4]={{1400,1400,0,0},{1050,1400,0,0},{1049,1400,0,1},
			{700,1400,0,1},{699,1400,0,2},{350,1400,0,2},{349,1400,0,5},
			{0,1400,0,5},{1400,1400,1,3},{1400,1400,4,3},{1400,1400,2,0}};
		for(const auto &c:cases)TS_ASSERT_EQUALS(inventoryHealthRow(c[0],c[1],c[2]),c[3]);
	}
	void testHealthConditionsIncludeLethalAndBothBoundaries() {
		using namespace Reevengi::HD;
		TS_ASSERT_EQUALS(healthCondition(1400,1400),kHealthFine);
		TS_ASSERT_EQUALS(healthCondition(701,1400),kHealthFine);
		TS_ASSERT_EQUALS(healthCondition(700,1400),kHealthFine);
		TS_ASSERT_EQUALS(healthCondition(351,1400),kHealthCaution);
		TS_ASSERT_EQUALS(healthCondition(699,1400),kHealthCaution);
		TS_ASSERT_EQUALS(healthCondition(349,1400),kHealthDanger);
		TS_ASSERT_EQUALS(healthCondition(350,1400),kHealthCaution);
		TS_ASSERT_EQUALS(healthCondition(1,1400),kHealthDanger);
		TS_ASSERT_EQUALS(healthCondition(0,1400),kHealthDead);
		TS_ASSERT_EQUALS(healthCondition(1400,0),kHealthDead);
	}
	void testRevealOwnsFirstSpawnAndReloadUsesItsOriginalIdentity() {
		using namespace Reevengi::HD; CampaignFlags flags; uint id=0;
		TS_ASSERT_EQUALS(enemyPattern(1,3,flags,0),-1);
		flags.set(1,3); TS_ASSERT_EQUALS(enemyPattern(1,3,flags,0),4);
		flags.set(1,6); TS_ASSERT_EQUALS(enemyPattern(1,3,flags,0),-1); flags.set(1,6,false);
		flags.set(1,0x10); TS_ASSERT_EQUALS(enemyPattern(1,3,flags,0),-1);
		TS_ASSERT(enemyPersistentId(1,3,2,id)); TS_ASSERT_EQUALS(id,18U);
		EnemySpawn spawn; spawn.setting=1; ZombiePresentation view;
		TS_ASSERT(zombiePresentation(32,spawn,view)); TS_ASSERT_EQUALS(view.model,"em10");
		TS_ASSERT_EQUALS(view.initialMotion,28U); TS_ASSERT_EQUALS(view.initialController,3U); TS_ASSERT_EQUALS(view.walk,5U);
		spawn.type=5; TS_ASSERT(zombiePresentation(32,spawn,view)); TS_ASSERT_EQUALS(view.model,"em15");
		TS_ASSERT_EQUALS(view.archive,"em15"); TS_ASSERT_EQUALS(view.groups.size(),8U);
		spawn.type=4; TS_ASSERT(!zombiePresentation(32,spawn,view));
		spawn.type=5; spawn.flags=0x2000; TS_ASSERT(!zombiePresentation(32,spawn,view));
	}
	void testEatingCannotChaseThroughAMenuAndRisesBeforeWalking() {
		using namespace Reevengi::HD; EnemyActor actor; actor.health=actor.maxHealth=500; actor.motion=28; actor.controller=3;
		actor.activationFlags=0x80000000U; actor.walkMotion=5; EnemyModel source=model(); CampaignRandom random,before=random; Math::Vector3d delta;
		TS_ASSERT(!advanceOpeningZombie(actor,source,Math::Vector3d(),Math::Vector3d(),true,true,0,random,delta));
		TS_ASSERT_EQUALS(actor.motion,28U); TS_ASSERT_SAME_DATA(random.words,before.words,sizeof(before.words));
		TS_ASSERT(advanceOpeningZombie(actor,source,Math::Vector3d(),Math::Vector3d(),true,true,100,random,delta));
		TS_ASSERT_EQUALS(actor.motion,29U); TS_ASSERT_EQUALS(actor.controller,3U);
		for (uint i=0;i<20;++i) TS_ASSERT(advanceOpeningZombie(actor,source,Math::Vector3d(),Math::Vector3d(),true,true,100,random,delta));
		TS_ASSERT_EQUALS(actor.controller,1U); TS_ASSERT_EQUALS(actor.motion,5U);
	}
	void testOrdinaryKnifeDeathNeverUsesCrimsonDeathAnimation() {
		using namespace Reevengi::HD; EnemyActor actor; actor.health=actor.maxHealth=100; EnemyModel source=model(); source.motions[127].frames=0;
		CampaignRandom random; TS_ASSERT(applyOpeningZombieKnife(actor,source,100,random));
		TS_ASSERT_EQUALS(actor.health,0U); TS_ASSERT(actor.motion==19 || actor.motion==82); TS_ASSERT_EQUALS(actor.combatPhase,1);
		Math::Vector3d delta;
		for (uint i=0;i<30 && actor.combatPhase!=3;++i) TS_ASSERT(advanceOpeningZombie(actor,source,Math::Vector3d(),Math::Vector3d(),true,true,100,random,delta));
		TS_ASSERT_EQUALS(actor.combatPhase,3); const float frame=actor.frame;
		TS_ASSERT(!advanceOpeningZombie(actor,source,Math::Vector3d(),Math::Vector3d(),true,true,100,random,delta)); TS_ASSERT_EQUALS(actor.frame,frame);
	}
	void testHandgunDamagesGetupAndRetainsProtectedRecoveryFloor() {
		using namespace Reevengi::HD;EnemyModel source=model();
		for(uint variant=0;variant<3;++variant){EnemyActor actor;actor.health=actor.maxHealth=150;actor.controller=8;actor.motion=10;actor.frame=variant==1 ? 59 : 20;
			if(variant==2){EnemyModel::Signal signal;signal.frame=20;signal.flags=4;source.signals[10].push_back(signal);}
			CampaignRandom rng;TS_ASSERT(applyOpeningZombieHandgun(actor,source,150,rng));
			if(variant){TS_ASSERT_EQUALS(actor.health,1U);TS_ASSERT_EQUALS(actor.controller,8U);TS_ASSERT_EQUALS(actor.motion,10U);TS_ASSERT_EQUALS(actor.combatPhase,0);}
			else{TS_ASSERT_EQUALS(actor.health,0U);TS_ASSERT_EQUALS(actor.combatPhase,1);}
		}
		EnemyActor actor;actor.health=actor.maxHealth=1000;actor.controller=8;actor.motion=10;actor.frame=59;CampaignRandom rng;TS_ASSERT(applyOpeningZombieHandgun(actor,source,150,rng));TS_ASSERT_EQUALS(actor.health,800U);
		for(float frame : {58.0f,58.001f}){
			EnemyModel clean=model();EnemyActor boundary;boundary.health=boundary.maxHealth=150;boundary.controller=8;boundary.motion=10;boundary.frame=frame;CampaignRandom actual,expected;
			TS_ASSERT(applyOpeningZombieHandgun(boundary,clean,150,actual));
			TS_ASSERT_EQUALS(boundary.health,frame==58 ? 0U : 1U);
			if(frame>58){expected.next();expected.next();TS_ASSERT_SAME_DATA(actual.words,expected.words,sizeof(actual.words));}
		}
	}
	void testOrdinarySteeringUsesSourceDeltaOrderAndSwayState() {
		using namespace Reevengi::HD;
		EnemyActor actor; actor.turnRate=0.02f; actor.ordinaryLoopInitialized=true; actor.seesTarget=false;
		actor.swayClock=30; actor.swayPeriod=120;
		CampaignRandom random,before=random;
		TS_ASSERT(advanceOrdinarySteering(actor,0.01f,90000,3,random));
		// Clamp 0.01 before delta and unseen scale; independent sine sway remains.
		TS_ASSERT_DELTA(actor.yaw,0.006f+sinf(33*6.2831854820251465f/120)*0.15f,0.000001f);
		TS_ASSERT_EQUALS(actor.pursuitClock,3); TS_ASSERT_EQUALS(actor.ordinaryRestrictionClock,3);
		TS_ASSERT_SAME_DATA(random.words,before.words,sizeof(before.words));
	}
	void testOrdinarySwayPeriodResamplesOnlyPastItsBoundary() {
		using namespace Reevengi::HD; EnemyActor actor;
		actor.turnRate=0.02f; actor.ordinaryLoopInitialized=true; actor.swayClock=29; actor.swayPeriod=30;
		CampaignRandom random,expected=random;
		TS_ASSERT(advanceOrdinarySteering(actor,0,10000,1,random)); TS_ASSERT_EQUALS(actor.swayClock,30);
		TS_ASSERT_SAME_DATA(random.words,expected.words,sizeof(expected.words));
		const uint period=30+(expected.nextByte()>>1);
		TS_ASSERT(advanceOrdinarySteering(actor,0,10000,1,random)); TS_ASSERT_EQUALS(actor.swayClock,0); TS_ASSERT_EQUALS(actor.swayPeriod,period);
		TS_ASSERT_SAME_DATA(random.words,expected.words,sizeof(expected.words));
	}
	void testOrdinaryGaitUsesNonlinearSourceThresholdsAndByteWeight() {
		using namespace Reevengi::HD; EnemyActor actor; actor.ordinaryFast=true;
		actor.ordinaryBlend=128; TS_ASSERT(advanceOrdinaryGait(actor,1)); TS_ASSERT_EQUALS(actor.ordinaryBlend,134); TS_ASSERT_EQUALS(actor.secondaryWeight,134U);
		actor.ordinaryBlend=176; TS_ASSERT(advanceOrdinaryGait(actor,1)); TS_ASSERT_EQUALS(actor.ordinaryBlend,179);
		actor.ordinaryBlend=224; TS_ASSERT(advanceOrdinaryGait(actor,1)); TS_ASSERT_EQUALS(actor.ordinaryBlend,226);
		actor.ordinaryBlend=254; TS_ASSERT(advanceOrdinaryGait(actor,1)); TS_ASSERT_EQUALS(actor.ordinaryBlend,255);
		actor.ordinaryFast=false; actor.ordinaryBlend=80; TS_ASSERT(advanceOrdinaryGait(actor,1)); TS_ASSERT_EQUALS(actor.ordinaryBlend,77);
		actor.ordinaryBlend=0.5f; TS_ASSERT(advanceOrdinaryGait(actor,0.25f)); TS_ASSERT_EQUALS(actor.ordinaryBlend,0.25f); TS_ASSERT_EQUALS(actor.secondaryWeight,0U);
	}
	void testOrdinaryAttackRefusesSideFallbackWithoutSamplingUnusedRandomness() {
		using namespace Reevengi::HD; EnemyActor actor; actor.controller=1; actor.behavior=1;
		CampaignRandom random,before=random;
		TS_ASSERT(!requestOrdinaryAttack(actor,Math::Vector3d(sinf(1.2f)*119,0,cosf(1.2f)*119),random));
		TS_ASSERT_EQUALS(actor.controller,1U); TS_ASSERT_SAME_DATA(random.words,before.words,sizeof(before.words));
		TS_ASSERT(requestOrdinaryAttack(actor,Math::Vector3d(80,0,0),random)); TS_ASSERT_EQUALS(actor.controller,11U); TS_ASSERT_EQUALS(actor.requestedParameter,12U);
		TS_ASSERT_SAME_DATA(random.words,before.words,sizeof(before.words));
	}
	void testOrdinaryForwardGrabAndLongSwipeKeepSourceRandomCallCounts() {
		using namespace Reevengi::HD; EnemyActor actor; actor.controller=1; actor.behavior=0; CampaignRandom random,expected=random;
		const uint side=expected.nextByte()&1;
		TS_ASSERT(requestOrdinaryAttack(actor,Math::Vector3d(0,0,80),random)); TS_ASSERT_EQUALS(actor.controller,15U); TS_ASSERT_EQUALS(actor.requestedParameter,side);
		TS_ASSERT_SAME_DATA(random.words,expected.words,sizeof(expected.words));
		const uint swipe=14+expected.nextByte()%3;
		TS_ASSERT(requestOrdinaryAttack(actor,Math::Vector3d(0,0,150),random)); TS_ASSERT_EQUALS(actor.controller,11U); TS_ASSERT_EQUALS(actor.requestedParameter,swipe);
		TS_ASSERT_SAME_DATA(random.words,expected.words,sizeof(expected.words));
	}
	void testOrdinaryInvalidClockDoesNotPublishStateOrRandomness() {
		using namespace Reevengi::HD; EnemyActor actor; actor.turnRate=0.02f; actor.ordinaryLoopInitialized=true; actor.swayPeriod=0;
		CampaignRandom random,before=random;
		TS_ASSERT(!advanceOrdinarySteering(actor,0,100,1,random)); TS_ASSERT_EQUALS(actor.swayPeriod,0); TS_ASSERT_EQUALS(actor.yaw,0);
		TS_ASSERT_SAME_DATA(random.words,before.words,sizeof(before.words));
		TS_ASSERT(!advanceOrdinaryGait(actor,-1)); TS_ASSERT_EQUALS(actor.ordinaryBlend,0);
	}

	void testOrdinarySwipeUsesOwnRecoveryChanceAndReturnsSourceGaitWeight() {
		using namespace Reevengi::HD; EnemyModel source=model(); source.signals[131].push_back(EnemyModel::Signal());
		uint seed=1; for (;;++seed) { CampaignRandom pick; pick.seed(seed); const uint word=pick.nextByte(); if (word>=64 && word<128) break; }
		EnemyActor ordinary; ordinary.controller=11; ordinary.requestedParameter=14; ordinary.secondaryWeight=255;
		EnemyActor crimson=ordinary; CampaignRandom a,b; a.seed(seed); b.seed(seed); Math::Vector3d delta;
		TS_ASSERT(advanceCrimsonAttack(ordinary,source,Math::Vector3d(0,0,100),33,a,delta));
		source.name="em50"; TS_ASSERT(advanceCrimsonAttack(crimson,source,Math::Vector3d(0,0,100),33,b,delta));
		TS_ASSERT(!ordinary.actionCanRecover); TS_ASSERT(crimson.actionCanRecover); TS_ASSERT_EQUALS(ordinary.secondaryWeight,0U);
		source.name="em10"; ordinary.actionCanRecover=true; ordinary.frame=40;
		TS_ASSERT(advanceCrimsonAttack(ordinary,source,Math::Vector3d(0,0,100),33,a,delta));
		TS_ASSERT_EQUALS(ordinary.controller,1U); TS_ASSERT_EQUALS(ordinary.ordinaryBlend,96);
	}

};
