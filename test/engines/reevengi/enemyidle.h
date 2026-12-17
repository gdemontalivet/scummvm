#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/enemy.h"
class HDEnemyIdleTestSuite : public CxxTest::TestSuite {
	Common::Array<Reevengi::HD::MotionClip> clips() {
		Common::Array<Reevengi::HD::MotionClip> result; result.resize(112);
		result[111].frames=61; result[111].loopFrame=0; return result;
	}
	Reevengi::HD::EnemyActor alive() {
		Reevengi::HD::EnemyActor actor; actor.health=actor.maxHealth=1000; return actor;
	}
public:
	void testAwarenessUsesGlobalIdentityWithoutWakingDormantOrDeadActors() {
		using namespace Reevengi::HD; ProgressState progress;
		EnemyActor idle=alive();idle.persistentId=18;idle.activationFlags=5;
		rememberZombieAwareness(idle,progress);TS_ASSERT(!progress.zombieAlerted(18));
		idle.controller=1;rememberZombieAwareness(idle,progress);TS_ASSERT(progress.zombieAlerted(18));TS_ASSERT(!progress.zombieAlerted(19));
		EnemyActor returned=alive();returned.persistentId=18;returned.activationFlags=5;
		restoreZombieAwareness(returned,progress);TS_ASSERT_EQUALS(returned.controller,1U);TS_ASSERT_EQUALS(returned.activationFlags,0x80000005U);
		TS_ASSERT(crimsonIdleDetects(returned.position,0,Math::Vector3d(0,0,-9000),returned.activationFlags));
		for(uint mode=0;mode<6;++mode){
			EnemyActor other=alive();other.persistentId=18;
			if(mode==0)other.health=0;if(mode==1)other.frozen=true;if(mode==2)other.waking=true;
			if(mode==3)other.combatPhase=2;if(mode==4)other.persistentId=19;if(mode==5)other.dog.active=true;
			restoreZombieAwareness(other,progress);TS_ASSERT_EQUALS(other.controller,0U);TS_ASSERT_EQUALS(other.activationFlags,0U);
		}
		EnemyActor eating=alive();eating.persistentId=18;eating.controller=3;
		restoreZombieAwareness(eating,progress);TS_ASSERT_EQUALS(eating.controller,3U);TS_ASSERT(eating.activationFlags&0x80000000U);
		ProgressState empty;idle.persistentId=1024;rememberZombieAwareness(idle,empty);
		for(uint word:empty.alertedZombies)TS_ASSERT_EQUALS(word,0U);
	}
	void testDetectionUsesSixInclusiveExpandedPlanesAndNotAConeOrRoundedCorners() {
		using namespace Reevengi::HD; const Math::Vector3d feet(10,20,30);
		TS_ASSERT(crimsonIdleDetects(feet,0,feet+Math::Vector3d(130,280,580),0));
		TS_ASSERT(crimsonIdleDetects(feet,0,feet+Math::Vector3d(-130,-80,-80),0));
		TS_ASSERT(!crimsonIdleDetects(feet,0,feet+Math::Vector3d(130.1f,100,300),0));
		TS_ASSERT(!crimsonIdleDetects(feet,0,feet+Math::Vector3d(0,280.1f,300),0));
		TS_ASSERT(!crimsonIdleDetects(feet,0,feet+Math::Vector3d(0,-80.1f,300),0));
		TS_ASSERT(!crimsonIdleDetects(feet,0,feet+Math::Vector3d(0,100,580.1f),0));
		TS_ASSERT(!crimsonIdleDetects(feet,0,feet+Math::Vector3d(0,100,-80.1f),0));
		TS_ASSERT(crimsonIdleDetects(feet,float(M_PI/2),feet+Math::Vector3d(500,100,120),0));
		TS_ASSERT(!crimsonIdleDetects(feet,float(M_PI/2),feet+Math::Vector3d(120,100,500),0));
	}
	void testProximityUsesTheOriginalFlagNibbleStrictThreeDimensionalRangeAndLatchedNotice() {
		using namespace Reevengi::HD;
		for (uint i=1;i<16;++i) {
			const float distance=i==1 ? 100 : (i-1)*100+100;
			TS_ASSERT(crimsonIdleDetects(Math::Vector3d(),0,Math::Vector3d(0,0,-distance+0.1f),i));
			TS_ASSERT(!crimsonIdleDetects(Math::Vector3d(),0,Math::Vector3d(0,0,-distance),i));
			TS_ASSERT(!crimsonIdleDetects(Math::Vector3d(),0,Math::Vector3d(0,distance,-distance+1),i));
		}
		TS_ASSERT(crimsonIdleDetects(Math::Vector3d(),0,Math::Vector3d(0,0,-9000),0x80000000U));
	}
	void testIdleEntryRetainsBehaviorFrameOffsetAndConsumesOriginalInitializationWords() {
		using namespace Reevengi::HD; EnemyActor actor=alive(); actor.behavior=57; actor.attackCooldown=10;
		CampaignRandom random, expected=random;
		const uint notice=(200+expected.nextByte())*15/10; expected.nextByte(); const uint grace=150+expected.nextByte(); expected.nextByte();
		TS_ASSERT(advanceCrimsonIdle(actor,clips(),Math::Vector3d(0,0,-2000),false,false,100,random));
		TS_ASSERT(actor.idleInitialized); TS_ASSERT_EQUALS(actor.controller,0U); TS_ASSERT_EQUALS(actor.motion,111U);
		TS_ASSERT_EQUALS(actor.frame,30); TS_ASSERT_EQUALS(actor.noticeDistanceSquared,float(notice*notice));
		TS_ASSERT_EQUALS(actor.visibilityGrace,float(grace)); TS_ASSERT_EQUALS(actor.turnRate,0.017951957881450653f);
		TS_ASSERT_EQUALS(actor.attackCooldown,7); TS_ASSERT_EQUALS(actor.position.length(),0); TS_ASSERT_EQUALS(actor.yaw,0);
		for (uint i=0;i<4;++i) TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
		for (uint tick=0;tick<80;++tick) { expected.nextByte(); TS_ASSERT(advanceCrimsonIdle(actor,clips(),Math::Vector3d(0,0,-2000),false,false,100,random)); }
		TS_ASSERT_EQUALS(actor.controller,0U); TS_ASSERT_EQUALS(actor.frame,30);
		for (uint i=0;i<4;++i) TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
	}
	void testSourceNoticeDistancesMasksVisibilityAndRandomCallOrder() {
		using namespace Reevengi::HD;
		const float ranges[]={199,200,499,500,799,800,1199,1200};
		for (float range:ranges) for (uint visible=0;visible<2;++visible) {
			uint outcomes=0;
			for (uint seed=0;seed<64;++seed) {
				EnemyActor actor=alive(); actor.idleInitialized=true; actor.motion=111;
				CampaignRandom random; random.seed(seed); CampaignRandom expected=random;
				const bool sample=range<500 || (visible && range<1200);
				const uint mask=range<200 ? 1 : range<500 ? 3 : range<800 ? 7 : 15;
				const bool noticed=sample && !(expected.nextByte()&mask); expected.nextByte();
				TS_ASSERT(advanceCrimsonIdle(actor,clips(),Math::Vector3d(0,0,-range),true,visible!=0,33,random));
				TS_ASSERT_EQUALS(actor.controller,noticed ? 1U : 0U); TS_ASSERT_EQUALS(bool(actor.activationFlags&0x80000000U),noticed);
				for (uint i=0;i<4;++i) TS_ASSERT_EQUALS(random.words[i],expected.words[i]);
				outcomes|=noticed ? 1 : 2;
			}
			TS_ASSERT_EQUALS(outcomes,(range<500 || (visible && range<1200)) ? 3U : 2U);
		}
	}
	void testBoxActivationRequiresNeitherWeaponActionNorVisibilityAndDefersWalkingEntry() {
		using namespace Reevengi::HD; EnemyActor actor=alive(); CampaignRandom random;
		TS_ASSERT(advanceCrimsonIdle(actor,clips(),Math::Vector3d(0,0,450),false,false,33,random));
		TS_ASSERT_EQUALS(actor.controller,1U); TS_ASSERT(actor.activationFlags&0x80000000U);
		TS_ASSERT_EQUALS(actor.motion,111U); TS_ASSERT(!actor.pursuitInitialized); TS_ASSERT_EQUALS(actor.position.length(),0);
	}
	void testInvalidAssetsStatesAndPausedCallsLeaveActorAndRngUnchanged() {
		using namespace Reevengi::HD; auto motions=clips(); EnemyActor actor=alive(); CampaignRandom random, before=random;
		TS_ASSERT(!advanceCrimsonIdle(actor,motions,Math::Vector3d(),false,true,0,random));
		motions[111].frames=20;
		TS_ASSERT(!advanceCrimsonIdle(actor,motions,Math::Vector3d(),false,true,100,random));
		TS_ASSERT(!actor.idleInitialized); TS_ASSERT_EQUALS(actor.motion,0U); TS_ASSERT_EQUALS(actor.frame,0);
		motions=clips(); actor.frozen=true;
		TS_ASSERT(!advanceCrimsonIdle(actor,motions,Math::Vector3d(),false,true,100,random)); actor.frozen=false; actor.health=0;
		TS_ASSERT(!advanceCrimsonIdle(actor,motions,Math::Vector3d(),false,true,100,random)); actor.health=1000; actor.controller=7;
		TS_ASSERT(!advanceCrimsonIdle(actor,motions,Math::Vector3d(),false,true,100,random));
		for (uint i=0;i<4;++i) TS_ASSERT_EQUALS(random.words[i],before.words[i]);
	}
};
