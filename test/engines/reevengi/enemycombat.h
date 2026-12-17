#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/enemycombat.h"
#include "engines/reevengi/hd/opening.h"
#include "common/crc.h"
#include "common/endian.h"
class HDEnemyCombatTestSuite : public CxxTest::TestSuite {
	Reevengi::HD::EnemyModel model() {
		using namespace Reevengi::HD; EnemyModel result; result.motions.resize(128); result.signals.resize(256);
		for (uint i=0;i<128;++i) {
			MotionClip &clip=result.motions[i]; clip.frames=31;
			MotionTrack track; track.boneId=255; track.usage=4; MotionKey key; track.keys.push_back(key);
			key.frame=30; key.value=Math::Vector4d(0,0,-30,0); track.keys.push_back(key); clip.tracks.push_back(track);
		}
		return result;
	}
public:
 void testMagnumPenetrationRequiresThePreviousBodyOnTheFiniteShotSegment(){
  using namespace Reevengi::HD;KnifeTarget first,second;KnifeCapsule body;body.bottom=Math::Vector3d(0,0,100);body.height=180;body.radius=20;first.capsules.push_back(body);body.bottom=Math::Vector3d(0,0,200);second.capsules.push_back(body);
  const Math::Vector3d root(0,90,0);TS_ASSERT(magnumPenetrates(first,second,root));second.capsules[0].bottom.x()=120;TS_ASSERT(!magnumPenetrates(first,second,root));
  second.capsules[0].bottom=Math::Vector3d(0,0,50);TS_ASSERT(!magnumPenetrates(first,second,root));first.capsules[0].radius=-1;TS_ASSERT(!magnumPenetrates(first,second,root));
 }
 void testMagnumDamageAndSecondaryPacketsPreserveSourceHeadAndRecoveryRules(){
  using namespace Reevengi::HD;auto source=model();source.name="em15";uint heads=0;
  for(uint seed=1;seed<=64;++seed){EnemyActor actor;actor.health=actor.maxHealth=1400;actor.motion=5;actor.controller=1;CampaignRandom rng;rng.seed(seed);
   TS_ASSERT(applyZombieMagnum(actor,source,150,rng,40000,true,true));TS_ASSERT_EQUALS(actor.health,0U);heads+=actor.headDestroyed;
   actor=EnemyActor();actor.health=actor.maxHealth=1400;actor.motion=5;actor.controller=1;rng.seed(seed);
   TS_ASSERT(applyZombieMagnum(actor,source,150,rng,40000,true,true,false));TS_ASSERT_EQUALS(actor.health,0U);TS_ASSERT(!actor.headDestroyed);
  }TS_ASSERT(heads>0 && heads<64);
  EnemyActor actor;actor.health=actor.maxHealth=4000;actor.motion=5;actor.controller=1;CampaignRandom rng;
  TS_ASSERT(applyZombieMagnum(actor,source,150,rng,40000,true,true));TS_ASSERT_EQUALS(actor.health,1500U);
  actor.health=100;actor.motion=9;actor.frame=0;actor.controller=8;actor.combatPhase=0;EnemyModel::Signal signal;signal.flags=4;source.signals[9].push_back(signal);
  TS_ASSERT(applyZombieMagnum(actor,source,30,rng,40000,false,true));TS_ASSERT_EQUALS(actor.health,1U);
  actor.controller=1;actor.motion=19;actor.combatPhase=2;actor.frame=10;
  TS_ASSERT(applyZombieMagnum(actor,source,30,rng,40000,false,true));TS_ASSERT_EQUALS(actor.health,0U);TS_ASSERT_EQUALS(actor.frame,10);TS_ASSERT_EQUALS(actor.combatPhase,3U);
 }
 void testCryptBossHealthUsesOriginalFamily34BonusAndVeryEasyScale() {
  using namespace Reevengi::HD;
  for(uint seed=1;seed<40;++seed)for(uint setting=0;setting<3;++setting){
   CampaignRandom baseRng;baseRng.seed(seed);EnemyActor base;TS_ASSERT(initializeCrimsonHealth(setting,baseRng,base,0));
   for(uint difficulty=0;difficulty<4;++difficulty){CampaignRandom rng;rng.seed(seed);EnemyActor actor;TS_ASSERT(initializeCryptBossHealth(setting,rng,actor,difficulty));
    const uint expected=difficulty==3 ? uint(float(base.health)*.75f)+1500 : base.health+(difficulty==0 ? 2000:1000);
    TS_ASSERT_EQUALS(actor.health,expected);TS_ASSERT_EQUALS(actor.maxHealth,expected);TS_ASSERT_EQUALS(memcmp(rng.words,baseRng.words,sizeof(rng.words)),0);
   }
  }
  uint id=0;TS_ASSERT(enemyPersistentId(1,11,2,id));TS_ASSERT_EQUALS(id,166U);
  EnemySpawn spawn;spawn.type=11;spawn.setting=10;spawn.flags=0x400;ZombiePresentation view;
  TS_ASSERT(zombiePresentation(34,spawn,view));TS_ASSERT_EQUALS(view.model,"em1b");TS_ASSERT_EQUALS(view.archive,"em1b");TS_ASSERT_EQUALS(view.walk,113U);TS_ASSERT_EQUALS(view.groups.size(),5U);TS_ASSERT_EQUALS(view.groups[4],40U);
  TS_ASSERT(!ordinaryZombieModel("em1b"));TS_ASSERT(crimsonZombieModel("em1b"));spawn.setting=3;TS_ASSERT(!zombiePresentation(34,spawn,view));
 }
 void testCrimsonFirearmsApplyFiniteDamageAndSourceRecoilRecovers() {
  using namespace Reevengi::HD;auto source=model();source.name="em1b";uint recoils=0;
  for(uint seed=1;seed<=64;++seed){EnemyActor actor;actor.health=actor.maxHealth=5000;actor.controller=1;actor.motion=113;CampaignRandom rng;rng.seed(seed);
   TS_ASSERT(applyCrimsonFirearm(actor,source,150,rng,false,false,40000,true));TS_ASSERT_EQUALS(actor.health,4800U);TS_ASSERT(!actor.headDestroyed);
   if(actor.recoiling){++recoils;TS_ASSERT_EQUALS(actor.motion,123U);for(uint tick=0;tick<20 && actor.recoiling;++tick){Math::Vector3d delta;TS_ASSERT(advanceCrimsonRecoil(actor,source,100,delta));}TS_ASSERT(!actor.recoiling);TS_ASSERT_EQUALS(actor.controller,1U);TS_ASSERT(!actor.pursuitInitialized);}
  }
  TS_ASSERT(recoils>0);
  for(float distance:{40000.f,40001.f,160000.f,160001.f}){EnemyActor actor;actor.health=actor.maxHealth=5000;actor.motion=113;actor.controller=1;CampaignRandom rng;
   TS_ASSERT(applyCrimsonFirearm(actor,source,150,rng,true,false,distance,true));TS_ASSERT_EQUALS(actor.health,5000U-(distance>160000 ? 500U:distance>40000 ? 666U:1000U));TS_ASSERT(!actor.headDestroyed);
  }
 }
 void testCrimsonDownedAndProtectedGetupConvertCriticalToOrdinaryDamage() {
  using namespace Reevengi::HD;auto source=model();source.name="em1b";EnemyActor actor;actor.health=actor.maxHealth=5000;actor.motion=19;actor.combatPhase=2;actor.downOrientation=1;CampaignRandom rng;
  TS_ASSERT(applyCrimsonFirearm(actor,source,20,rng,false,true,40000,true));TS_ASSERT_EQUALS(actor.health,4800U);TS_ASSERT(actor.waking);TS_ASSERT_EQUALS(actor.motion,118U);TS_ASSERT_EQUALS(actor.controller,8U);
  EnemyModel::Signal signal;signal.flags=4;source.signals[118].push_back(signal);actor.health=100;
  TS_ASSERT(applyCrimsonFirearm(actor,source,20,rng,true,true,40000,true));TS_ASSERT_EQUALS(actor.health,1U);TS_ASSERT(actor.waking);TS_ASSERT(!actor.headDestroyed);
  actor.waking=false;actor.motion=113;actor.controller=1;actor.health=actor.maxHealth=4000;
  TS_ASSERT(applyCrimsonFirearm(actor,source,150,rng,false,true,40000,true));TS_ASSERT_EQUALS(actor.health,0U);TS_ASSERT_EQUALS(actor.motion,127U);TS_ASSERT(!actor.headDestroyed);
 }
 void testWalkingBlendCannotSurviveHandgunFallOrRecovery() {
  using namespace Reevengi::HD;EnemyModel source=model();source.name="em15";
  EnemyActor actor;actor.health=200;actor.maxHealth=1400;actor.motion=5;actor.controller=1;
  actor.secondaryMotion=105;actor.secondaryWeight=255;actor.ordinaryBlend=255;CampaignRandom rng;
  TS_ASSERT(applyOpeningZombieHandgun(actor,source,150,rng));
  TS_ASSERT_EQUALS(actor.secondaryWeight,0U);TS_ASSERT_EQUALS(actor.ordinaryBlend,0);TS_ASSERT(!actor.recoiling);
  for(uint i=0;i<100 && actor.combatPhase!=3;++i){Math::Vector3d delta;
   TS_ASSERT(advanceOpeningZombie(actor,source,Math::Vector3d(),Math::Vector3d(),true,true,100,rng,delta));
   TS_ASSERT_EQUALS(actor.secondaryWeight,0U);
  }
  TS_ASSERT_EQUALS(actor.combatPhase,3U);TS_ASSERT_EQUALS(actor.frame,float(source.motions[actor.motion].frames-1));
 }
 void testNearGunHitsCanStaggerAndFinishWithoutFallingOrFreezing() {
  using namespace Reevengi::HD;EnemyModel source=model();source.name="em15";uint reactions=0;
  for(bool front:{false,true})for(uint seed=1;seed<100;++seed){
   EnemyActor actor;actor.health=actor.maxHealth=2600;actor.motion=5;actor.walkMotion=5;actor.controller=1;actor.secondaryWeight=255;actor.secondaryMotion=105;
   CampaignRandom rng;rng.seed(seed);
   TS_ASSERT(applyOpeningZombieHandgun(actor,source,150,rng,false,40000,false,front));TS_ASSERT_EQUALS(actor.health,2400U);
   if(!actor.recoiling)continue;++reactions;TS_ASSERT_EQUALS(actor.combatPhase,0U);TS_ASSERT_EQUALS(actor.secondaryWeight,0U);
   TS_ASSERT(front ? actor.motion==14 || actor.motion==83 || actor.motion==84 : actor.motion==15);
   Math::Vector3d delta;for(uint i=0;i<100 && actor.recoiling;++i)
    TS_ASSERT(advanceOpeningZombie(actor,source,Math::Vector3d(0,0,1000),Math::Vector3d(0,0,1000),true,true,100,rng,delta));
   TS_ASSERT(!actor.recoiling);TS_ASSERT_EQUALS(actor.controller,1U);TS_ASSERT_EQUALS(actor.motion,5U);
  }
  TS_ASSERT(reactions>0);
 }
 void testDownedHandgunHitGetsUpFromFloorOrRetainsLethalPose() {
  using namespace Reevengi::HD;EnemyModel source=model();source.name="em15";
  for(uint orientation=0;orientation<2;++orientation)for(uint hp:{200U,400U}){
   EnemyActor actor;actor.health=hp;actor.maxHealth=1400;actor.motion=orientation ? 19 : 82;actor.frame=30;
   actor.combatPhase=2;actor.downOrientation=orientation;CampaignRandom rng;
   TS_ASSERT(applyOpeningZombieHandgun(actor,source,20,rng,true));TS_ASSERT_EQUALS(actor.health,hp-200);
   TS_ASSERT(!actor.headDestroyed);
   if(hp==200){TS_ASSERT_EQUALS(actor.combatPhase,3U);TS_ASSERT_EQUALS(actor.frame,30);}
   else{TS_ASSERT_EQUALS(actor.combatPhase,0U);TS_ASSERT_EQUALS(actor.controller,8U);TS_ASSERT_EQUALS(actor.motion,orientation ? 10U : 9U);TS_ASSERT_EQUALS(actor.frame,0);}
  }
 }
 void testProneTargetAndVisibilityRayStayAboveTheFloor() {
  using namespace Reevengi::HD;EnemyModel source;source.name="em15";source.bones.resize(1);source.bones[0].animationId=1;
  EnemyActor actor;actor.health=actor.maxHealth=1000;actor.combatPhase=2;actor.position=Math::Vector3d(0,0,80);
  actor.bonePose.resize(1);actor.bonePose[0].setToIdentity();actor.bonePose[0](1,3)=20;
  KnifeTarget target;TS_ASSERT(crimsonKnifeTarget(source,actor,target));TS_ASSERT_EQUALS(target.capsules[0].radius,15);
  TS_ASSERT_EQUALS(target.capsules[0].height,30);TS_ASSERT_DELTA(target.capsules[0].bottom.y(),5,0.001f);
  SceneMesh floor;floor.vertices.push_back(Math::Vector3d(-1000,0,-1000));floor.vertices.push_back(Math::Vector3d(0,0,1000));floor.vertices.push_back(Math::Vector3d(1000,0,-1000));
  SceneTriangle tri;tri.vertex[0]=0;tri.vertex[1]=1;tri.vertex[2]=2;floor.triangles.push_back(tri);
  Common::Array<KnifeTarget> targets;targets.push_back(target);Common::Array<uint> hit;
  TS_ASSERT(selectHandgunTargets(2,Math::Vector3d(),0,Math::Vector3d(0,100,0),floor,targets,hit));TS_ASSERT_EQUALS(hit.size(),1U);
 }
 void testVeryEasyHalvesHealthAndHandgunDoesNotAcquireDistanceFalloff() {
  using namespace Reevengi::HD;EnemyModel source=model();source.name="em15";
  for(uint setting=0;setting<3;++setting){CampaignRandom a,b;EnemyActor normal,easy;
   TS_ASSERT(initializeCrimsonHealth(setting,a,normal,1));TS_ASSERT(initializeCrimsonHealth(setting,b,easy,3));
   TS_ASSERT_EQUALS(easy.health,normal.health/2);TS_ASSERT_EQUALS(memcmp(a.words,b.words,sizeof(a.words)),0);
  }
  for(float range:{10000.f,90000.f,160000.f,2000000.f}){CampaignRandom rng;EnemyActor actor;actor.health=actor.maxHealth=2600;actor.motion=5;
   TS_ASSERT(applyOpeningZombieHandgun(actor,source,150,rng,false,range));TS_ASSERT_EQUALS(actor.health,2400U);
  }
 }
 void testAutoaimRetainsLiveTargetAndRejectsWallsRangeAndWrongFloor() {
  using namespace Reevengi::HD;Common::Array<KnifeTarget> targets;SceneMesh walls;
  for(uint i=0;i<2;++i){KnifeTarget t;t.actor=i;t.position=Math::Vector3d(100+i*100,0,300);
   KnifeCapsule c;c.bottom=t.position;c.radius=20;c.height=180;t.capsules.push_back(c);targets.push_back(t);}
  int target=-1;float yaw=0;const Math::Vector3d feet,root(0,100,0);
  TS_ASSERT(selectFirearmAim(1,false,feet,0,root,walls,targets,-1,target,yaw));TS_ASSERT_EQUALS(target,0);TS_ASSERT(yaw>0);
  TS_ASSERT(selectFirearmAim(1,false,feet,0,root,walls,targets,1,target,yaw));TS_ASSERT_EQUALS(target,1);
  targets.remove_at(1);targets[0].position=Math::Vector3d(100,0,-300);targets[0].capsules[0].bottom=targets[0].position;
  TS_ASSERT(selectFirearmAim(1,false,feet,0,root,walls,targets,0,target,yaw));TS_ASSERT_EQUALS(target,-1);
  for(float y:{0.f,400.f}){targets[0].position=Math::Vector3d(0,y,y ? 300 : 1700);targets[0].capsules[0].bottom=targets[0].position;
   TS_ASSERT(selectFirearmAim(1,false,feet,0,root,walls,targets,-1,target,yaw));TS_ASSERT_EQUALS(target,-1);}
  targets[0].position=Math::Vector3d(0,0,300);targets[0].capsules[0].bottom=targets[0].position;
  walls.vertices.push_back(Math::Vector3d(-500,-500,100));walls.vertices.push_back(Math::Vector3d(500,-500,100));walls.vertices.push_back(Math::Vector3d(0,500,100));
  SceneTriangle tri;tri.vertex[0]=0;tri.vertex[1]=1;tri.vertex[2]=2;walls.triangles.push_back(tri);
  TS_ASSERT(selectFirearmAim(1,false,feet,0,root,walls,targets,-1,target,yaw));TS_ASSERT_EQUALS(target,-1);
 }
 void testShotgunUsesClassFourDamageAndRangeBoundaries() {
  using namespace Reevengi::HD;EnemyModel source=model();source.name="em15";
  for(float height:{140.f,180.f,180.001f})for(float distance:{40000.f,40001.f,160000.f,160001.f}){
   EnemyActor actor;actor.health=actor.maxHealth=3000;actor.controller=1;actor.motion=5;CampaignRandom random;uint cursor=1;
   TS_ASSERT(applyOpeningZombieShotgun(actor,source,height,random,distance,false,true,cursor,0));
   uint damage=height>180 ? 1300 : 1000;if(distance>160000)damage/=2;else if(distance>40000)damage=damage*2/3;
   TS_ASSERT_EQUALS(actor.health,3000U-damage);TS_ASSERT(!actor.headDestroyed);TS_ASSERT_EQUALS(cursor,height>140 ? 2U : 1U);
  }
 }
 void testShotgunHeadTableCanDestroyHeadBeforeOrdinaryHpIsExhausted() {
  using namespace Reevengi::HD;EnemyModel source=model();source.name="em15";
  for(uint difficulty=0;difficulty<4;++difficulty)for(uint initial:{0U,1U})for(float height:{140.f,140.001f})for(float distance:{10000.f,40000.f,90000.f,90001.f})for(bool head:{false,true}){
   EnemyActor actor;actor.health=actor.maxHealth=3000;actor.controller=1;actor.motion=5;CampaignRandom random;uint cursor=initial;
   TS_ASSERT(applyOpeningZombieShotgun(actor,source,height,random,distance,head,true,cursor,difficulty));
   // Retail tables at source slots1 and33 are1;2/34 and65/66 are0.
   const bool destroyed=height>140 && initial==0 && distance<=40000 && head;
   TS_ASSERT_EQUALS(actor.headDestroyed,destroyed);TS_ASSERT_EQUALS(actor.health==0,destroyed);
  }
 }
 void testShotgunProtectedRecoveryUsesBaseDamageAndKeepsOneHp() {
  using namespace Reevengi::HD;EnemyModel source=model();source.name="em15";EnemyModel::Signal signal;signal.frame=0;signal.flags=4;source.signals[9].push_back(signal);
  EnemyActor actor;actor.health=actor.maxHealth=1000;actor.controller=8;actor.motion=9;CampaignRandom random;uint cursor=0;
  TS_ASSERT(applyOpeningZombieShotgun(actor,source,200,random,250000,true,true,cursor,0));TS_ASSERT_EQUALS(actor.health,1U);TS_ASSERT(!actor.headDestroyed);TS_ASSERT_EQUALS(actor.combatPhase,0U);TS_ASSERT_EQUALS(cursor,0U);
 }
 void testShotgunCandidateVolumeIsBroaderAndShorterThanHandgun() {
  using namespace Reevengi::HD;KnifeCapsule body;body.bottom=Math::Vector3d(350,0,900);body.radius=20;body.height=180;
  TS_ASSERT(shotgunVolumeContact(1,Math::Vector3d(),0,body));TS_ASSERT(!handgunVolumeContact(1,Math::Vector3d(),0,body));
  body.bottom=Math::Vector3d(0,0,1200);TS_ASSERT(!shotgunVolumeContact(1,Math::Vector3d(),0,body));TS_ASSERT(handgunVolumeContact(1,Math::Vector3d(),0,body));
 }

	void testCriticalCountdownUsesOriginalIntervalsAndOnlyConsumesRandomOnReset() {
		using namespace Reevengi::HD;
		const uint samples[]={0,1,8192,16384,32767,32768,49152,65535};
		const uint intervals[]={12,12,15,16,17,17,18,22};
		for(uint difficulty=0;difficulty<4;++difficulty)for(uint i=0;i<8;++i){
			CampaignRandom random;memset(random.words,0,sizeof(random.words));random.words[3]=samples[i];
			const uint expected=difficulty==3 ? uint(float(intervals[i])*0.6666666865348816f) : intervals[i];
			uint counter=0;bool critical=true;TS_ASSERT(advanceHandgunCritical(counter,difficulty,random,critical));
			TS_ASSERT(!critical);TS_ASSERT_EQUALS(counter,expected);
			const CampaignRandom before=random;
			for(uint hit=1;hit<expected;++hit){TS_ASSERT(advanceHandgunCritical(counter,difficulty,random,critical));TS_ASSERT(!critical);}
			TS_ASSERT_EQUALS(counter,1U);TS_ASSERT_EQUALS(memcmp(before.words,random.words,sizeof(random.words)),0);
			TS_ASSERT(advanceHandgunCritical(counter,difficulty,random,critical));TS_ASSERT(critical);TS_ASSERT(counter>=8 && counter<=22);
		}
		uint invalid=256;CampaignRandom random;const CampaignRandom before=random;bool critical=false;
		TS_ASSERT(!advanceHandgunCritical(invalid,0,random,critical));TS_ASSERT_EQUALS(invalid,256U);
		TS_ASSERT_EQUALS(memcmp(before.words,random.words,sizeof(random.words)),0);
	}
	void testCriticalInstantDeathUsesOriginalHeightDistanceAndHeadContactGates() {
		using namespace Reevengi::HD;EnemyModel source=model();source.name="em15";
		for(float height:{120.f,120.001f,150.f})for(float distance:{160000.f,160001.f})for(bool contact:{false,true}){
			EnemyActor actor;actor.health=actor.maxHealth=2600;actor.controller=1;actor.motion=5;CampaignRandom random;
			TS_ASSERT(applyOpeningZombieHandgun(actor,source,height,random,true,distance,contact));TS_ASSERT_EQUALS(actor.health,0U);
			TS_ASSERT_EQUALS(actor.headDestroyed,contact && (height>120 || distance>160000));TS_ASSERT_EQUALS(actor.combatPhase,1U);
			for(uint tick=0;tick<100 && actor.combatPhase!=3;++tick){Math::Vector3d delta;TS_ASSERT(advanceOpeningZombie(actor,source,Math::Vector3d(),Math::Vector3d(),true,true,100,random,delta));}
			TS_ASSERT_EQUALS(actor.combatPhase,3U);TS_ASSERT(!actor.headFallPending);
		}
		EnemyActor actor;actor.health=actor.maxHealth=1000;actor.controller=8;actor.motion=9;CampaignRandom random;
		TS_ASSERT(applyOpeningZombieHandgun(actor,source,150,random,true,250000,true));
		TS_ASSERT_EQUALS(actor.health,800U);TS_ASSERT(!actor.headDestroyed); // Original get-up converts class16 to2.
	}
	void testDelayedHeadDeathFinishesWhenInterruptedMotionCannotLoop() {
		using namespace Reevengi::HD; auto source=model(); source.name="em15";
		// A critical can interrupt a single-play stagger or grab. Its death
		// timer must continue even when the interrupted clip has no loop.
		for (uint motion : {14U,15U,83U,84U}) for (bool shotgun : {false,true}) {
			source.motions[motion].loopFrame=-1;
			bool delayed=false;
			for (uint seed=1;seed<40 && !delayed;++seed) {
				EnemyActor actor; actor.health=actor.maxHealth=2600; actor.controller=1;
				actor.motion=motion; actor.frame=29; actor.recoiling=true;
				CampaignRandom random; random.seed(seed); uint cursor=0;
				TS_ASSERT(shotgun ? applyOpeningZombieShotgun(actor,source,200,random,2500,true,true,cursor,0) :
					applyOpeningZombieHandgun(actor,source,200,random,true,2500,true));
				if (!actor.headFallPending) continue;
				delayed=true;
				for (uint tick=0;tick<100 && actor.combatPhase!=3;++tick) {
					Math::Vector3d delta;
					TS_ASSERT(advanceOpeningZombie(actor,source,Math::Vector3d(),Math::Vector3d(),true,true,100,random,delta));
				}
				TS_ASSERT_EQUALS(actor.combatPhase,3U); TS_ASSERT(!actor.headFallPending);
			}
			TS_ASSERT(delayed);
		}
	}
	void testCriticalHeadAndCounterSurviveSaveAndRejectHeadOnLivingActor() {
		using namespace Reevengi::HD;ProgressState progress;progress.startChris();progress.handgunCriticalCounter=17;
		TS_ASSERT(!progress.markZombieHeadDestroyed(18));progress.campaign.set(2,18);TS_ASSERT(progress.markZombieHeadDestroyed(18));
		Common::Array<byte> bytes;Common::String error;ProgressState loaded;
		TS_ASSERT(encodeProgress(progress,bytes,error));TS_ASSERT(decodeProgress(bytes,loaded,error));
		TS_ASSERT(loaded.zombieHeadDestroyed(18));TS_ASSERT_EQUALS(loaded.handgunCriticalCounter,17U);TS_ASSERT(loaded.campaign.get(2,18));
		loaded.campaign.set(2,18,false);TS_ASSERT(!encodeProgress(loaded,bytes,error));
		// Previous saves acquire an uninitialized counter and intact heads.
		TS_ASSERT(encodeProgress(progress,bytes,error));bytes.resize(2652);WRITE_LE_UINT16(bytes.data()+4,14);WRITE_LE_UINT16(bytes.data()+6,2652);
		const Common::CRC32 crc;WRITE_LE_UINT32(bytes.data()+2648,crc.crcFast(bytes.data(),2648));
		TS_ASSERT(decodeProgress(bytes,loaded,error));TS_ASSERT(!loaded.zombieHeadDestroyed(18));TS_ASSERT_EQUALS(loaded.handgunCriticalCounter,0U);
	}

	void testOpeningHandgunAppliesSourceTwoHundredDamageAndOrdinaryDeath() {
		using namespace Reevengi::HD; EnemyModel source=model(); source.name="em15";
		EnemyActor actor; actor.health=actor.maxHealth=1400; actor.controller=1; actor.motion=5;
		CampaignRandom random; TS_ASSERT(applyOpeningZombieHandgun(actor,source,150,random)); TS_ASSERT_EQUALS(actor.health,1200U);
		actor.health=200; actor.combatPhase=0; actor.hitInvulnerability=0;
		TS_ASSERT(applyOpeningZombieHandgun(actor,source,150,random)); TS_ASSERT_EQUALS(actor.health,0U); TS_ASSERT_EQUALS(actor.combatPhase,1U);
		TS_ASSERT(actor.motion==19 || actor.motion==82); TS_ASSERT_DIFFERS(actor.motion,127U);
		const CampaignRandom before=random; TS_ASSERT(!applyOpeningZombieHandgun(actor,source,150,random));
		for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],before.words[w]);
	}
	void testRoomLocalNumbersResolveToOriginalPersistentIds() {
		using namespace Reevengi::HD; uint id=999;
		TS_ASSERT(enemyPersistentId(2,0x14,0,id)); TS_ASSERT_EQUALS(id,136U);
		TS_ASSERT(enemyPersistentId(2,0x14,1,id)); TS_ASSERT_EQUALS(id,137U);
		// Both pre/post-wake EMS records carry mNumber 2, independently
		// of their raw source indices 8/9 or configuration pattern.
		TS_ASSERT(enemyPersistentId(2,0x14,2,id)); TS_ASSERT_EQUALS(id,175U);
		TS_ASSERT(!enemyPersistentId(2,0x14,-1,id)); TS_ASSERT_EQUALS(id,175U);
		TS_ASSERT(!enemyPersistentId(2,0x14,3,id)); TS_ASSERT_EQUALS(id,175U);
		TS_ASSERT(!enemyPersistentId(1,0x14,2,id)); TS_ASSERT_EQUALS(id,175U);
		TS_ASSERT(enemyPersistentId(2,0x13,0,id)); TS_ASSERT_EQUALS(id,26U);
		TS_ASSERT(enemyPersistentId(2,0x13,1,id)); TS_ASSERT_EQUALS(id,27U);
		TS_ASSERT(enemyPersistentId(2,0x13,2,id)); TS_ASSERT_EQUALS(id,28U);
		TS_ASSERT(!enemyPersistentId(2,0x13,3,id)); TS_ASSERT_EQUALS(id,28U);
	}
	void testDarkRoomOrdinaryIdentityAndWeaponProfileStaySeparateFromCrimson() {
		using namespace Reevengi::HD; uint id=999;
		TS_ASSERT(enemyPersistentId(2,15,0,id)); TS_ASSERT_EQUALS(id,134U);
		TS_ASSERT(enemyPersistentId(2,15,1,id)); TS_ASSERT_EQUALS(id,135U);
		TS_ASSERT(!enemyPersistentId(2,15,2,id)); TS_ASSERT_EQUALS(id,135U);
		TS_ASSERT(ordinaryZombieProfile(2,15,135,"em12")); TS_ASSERT(ordinaryZombieProfile(2,15,134,"em10"));
		TS_ASSERT(!ordinaryZombieProfile(2,15,134,"em12")); TS_ASSERT(!ordinaryZombieProfile(2,15,135,"em50"));
		TS_ASSERT(!ordinaryZombieProfile(1,3,135,"em12")); TS_ASSERT(!ordinaryZombieProfile(2,14,135,"em12"));
		EnemyModel source=model(); source.name="em12"; EnemyActor actor; CampaignRandom random;
		actor.health=actor.maxHealth=400; actor.controller=1; actor.motion=6;
		TS_ASSERT(applyOpeningZombieHandgun(actor,source,150,random)); TS_ASSERT_EQUALS(actor.health,200U);
		actor.hitInvulnerability=0; actor.combatPhase=0;
		TS_ASSERT(applyOpeningZombieKnife(actor,source,90,random)); TS_ASSERT_EQUALS(actor.health,60U);
		actor.hitInvulnerability=0; actor.combatPhase=0;
		TS_ASSERT(applyOpeningZombieHandgun(actor,source,150,random)); TS_ASSERT_EQUALS(actor.health,0U);
		TS_ASSERT_EQUALS(actor.combatPhase,1U); TS_ASSERT(actor.motion==19 || actor.motion==82);
	}
	void testCrimsonDeathMarksOnlyItsOriginalBankAndRequiresAnIdentifiedDeath() {
		using namespace Reevengi::HD; EnemyActor actor; actor.persistentId=175; actor.health=actor.maxHealth=1156;
		CampaignFlags flags; flags.set(1,0x2f); flags.set(2,136);
		TS_ASSERT(!markCrimsonDeath(actor,flags)); TS_ASSERT(!flags.get(2,175));
		actor.health=0; TS_ASSERT(!markCrimsonDeath(actor,flags)); TS_ASSERT(!flags.get(2,175));
		actor.combatPhase=1; TS_ASSERT(markCrimsonDeath(actor,flags)); TS_ASSERT(flags.get(2,175));
		TS_ASSERT(flags.get(1,0x2f)); TS_ASSERT(flags.get(2,136)); TS_ASSERT(!flags.get(2,8)); TS_ASSERT(!flags.get(2,9));
		actor.combatPhase=3; TS_ASSERT(markCrimsonDeath(actor,flags));
		CampaignFlags invalid; actor.persistentId=1024; TS_ASSERT(!markCrimsonDeath(actor,invalid));
		for (uint w=0;w<CampaignFlags::kWords;++w) TS_ASSERT_EQUALS(invalid.words[w],0U);
	}
	void testExistingSaveVersionsKeepThePermanentDeathBankWithoutANewSchema() {
		using namespace Reevengi::HD; ProgressState progress; progress.startChris();
		EnemyActor dead; dead.persistentId=175; dead.maxHealth=1156; dead.combatPhase=1;
		TS_ASSERT(markCrimsonDeath(dead,progress.campaign));
		Common::Array<byte> data; Common::String error; TS_ASSERT(encodeProgress(progress,data,error));
		TS_ASSERT_EQUALS(READ_LE_UINT16(data.data()+4),uint(kProgressSaveVersion)); TS_ASSERT_EQUALS(data.size(),uint(kProgressSaveSize));
		TS_ASSERT_EQUALS(READ_LE_UINT32(data.data()+196),uint32(1)<<15);
		const Common::Array<byte> current=data; const uint sizes[]={500,504,520,2056,2060}; const Common::CRC32 crc;
		for (uint version=4;version<=8;++version) {
			data=current; data.resize(sizes[version-4]); WRITE_LE_UINT16(data.data()+4,version); WRITE_LE_UINT16(data.data()+6,data.size());
			WRITE_LE_UINT32(data.data()+data.size()-4,crc.crcFast(data.data(),data.size()-4));
			ProgressState restored; TS_ASSERT(decodeProgress(data,restored,error)); TS_ASSERT(restored.campaign.get(2,175));
			TS_ASSERT(!restored.campaign.get(2,8)); TS_ASSERT(!restored.campaign.get(2,9));
		}
	}
	void testAuthoredHighMiddleLowVolumesAndThreeSphereSampling() {
		using namespace Reevengi::HD; KnifeCapsule point;
		const Math::Vector3d centers[]={Math::Vector3d(0,190,40),Math::Vector3d(0,100,60),Math::Vector3d(0,20,60)};
		for (uint h=0;h<3;++h) { point.bottom=centers[h]; TS_ASSERT(knifeVolumeContact(h,Math::Vector3d(),0,point)); }
		point.bottom=Math::Vector3d(0,100,0); TS_ASSERT(knifeVolumeContact(1,Math::Vector3d(),0,point));
		point.bottom.z()=-0.01f; TS_ASSERT(!knifeVolumeContact(1,Math::Vector3d(),0,point));
		point.bottom=Math::Vector3d(0,0,60); point.height=1000;
		TS_ASSERT(!knifeVolumeContact(1,Math::Vector3d(),0,point)); // A continuous capsule would cross it.
		point.height=200; TS_ASSERT(knifeVolumeContact(1,Math::Vector3d(),0,point));
		point.bottom=Math::Vector3d(60,100,0); point.height=0;
		TS_ASSERT(knifeVolumeContact(1,Math::Vector3d(),float(M_PI/2),point));
		point.bottom=Math::Vector3d(0,100,-60); TS_ASSERT(!knifeVolumeContact(1,Math::Vector3d(),0,point));
	}
	void testAllTwentyEightYawnCandidateShapesParticipateInEachWeaponQuery() {
		using namespace Reevengi::HD;SceneMesh walls;Common::Array<KnifeTarget> targets;KnifeTarget target;
		target.actor=30;target.position=Math::Vector3d(0,0,80);target.capsules.resize(28);
		for(auto &shape:target.capsules)shape.bottom=Math::Vector3d(0,100,-500);
		target.capsules[27].bottom=Math::Vector3d(0,100,80);targets.push_back(target);Common::Array<uint> selected;
		TS_ASSERT(selectKnifeTargets(1,Math::Vector3d(),0,Math::Vector3d(0,100,0),walls,targets,selected));TS_ASSERT_EQUALS(selected.size(),1U);TS_ASSERT_EQUALS(selected[0],30U);
		TS_ASSERT(selectHandgunTargets(1,Math::Vector3d(),0,Math::Vector3d(0,100,0),walls,targets,selected));TS_ASSERT_EQUALS(selected.size(),1U);
		TS_ASSERT(selectShotgunTargets(1,Math::Vector3d(),0,Math::Vector3d(0,100,0),walls,targets,selected));TS_ASSERT_EQUALS(selected.size(),1U);
		targets[0].capsules.resize(257);selected.clear();selected.push_back(777);
		TS_ASSERT(!selectHandgunTargets(1,Math::Vector3d(),0,Math::Vector3d(),walls,targets,selected));TS_ASSERT_EQUALS(selected[0],777U);
	}
	void testTargetSortingUsesPackedDistanceKeepsThreeAndRejectsWalls() {
		using namespace Reevengi::HD; Common::Array<KnifeTarget> targets; SceneMesh walls;
		for (uint i=0;i<4;++i) {
			KnifeTarget target; target.actor=10+i; target.position=Math::Vector3d(0,0,100-i*10);
			KnifeCapsule capsule; capsule.bottom=Math::Vector3d(0,100,80); target.capsules.push_back(capsule); targets.push_back(target);
		}
		Common::Array<uint> selected;
		TS_ASSERT(selectKnifeTargets(1,Math::Vector3d(),0,Math::Vector3d(0,100,0),walls,targets,selected));
		TS_ASSERT_EQUALS(selected.size(),3U); TS_ASSERT_EQUALS(selected[0],13U); TS_ASSERT_EQUALS(selected[2],11U);
		walls.vertices.push_back(Math::Vector3d(-500,-500,40)); walls.vertices.push_back(Math::Vector3d(500,-500,40)); walls.vertices.push_back(Math::Vector3d(0,500,40));
		SceneTriangle face; face.vertex[0]=0; face.vertex[1]=1; face.vertex[2]=2; walls.triangles.push_back(face);
		TS_ASSERT(selectKnifeTargets(1,Math::Vector3d(),0,Math::Vector3d(0,100,0),walls,targets,selected)); TS_ASSERT(selected.empty());
		selected.push_back(123); targets[0].capsules[0].radius=-1;
		TS_ASSERT(!selectKnifeTargets(1,Math::Vector3d(),0,Math::Vector3d(),walls,targets,selected)); TS_ASSERT_EQUALS(selected[0],123U);
	}
	void testSourceHealthDistributionRangeSettingsAndOneRandomWord() {
		using namespace Reevengi::HD;
		for (uint setting=0;setting<3;++setting) for (uint seed=1;seed<100;++seed) {
			CampaignRandom random, expected; random.seed(seed); expected=random; expected.next(); EnemyActor actor;
			TS_ASSERT(initializeCrimsonHealth(setting,random,actor)); TS_ASSERT_EQUALS(actor.health,actor.maxHealth);
			TS_ASSERT(actor.health>=(setting==2 ? 1450U : 300U)); TS_ASSERT(actor.health<=(setting==1 ? 1450U : 2600U));
			for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],expected.words[w]);
		}
		EnemyActor actor; actor.health=123; CampaignRandom random, before=random;
		TS_ASSERT(!initializeCrimsonHealth(3,random,actor)); TS_ASSERT_EQUALS(actor.health,123U);
		for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],before.words[w]);
		EnemyActor reference; CampaignRandom referenceRandom;
		TS_ASSERT(initializeCrimsonHealth(0,referenceRandom,reference)); TS_ASSERT_EQUALS(reference.health,1156U);
	}
	void testKnifeHeightDamageKnownRandomCallsAndLethalClip() {
		using namespace Reevengi::HD; const EnemyModel source=model();
		EnemyActor actor; actor.health=actor.maxHealth=1400; actor.controller=1; actor.motion=112;
		CampaignRandom random, expected; expected.next(); expected.next(); expected.next();
		TS_ASSERT(applyCrimsonKnife(actor,source,180,random)); TS_ASSERT_EQUALS(actor.health,1260U); TS_ASSERT_EQUALS(actor.combatPhase,0);
		for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],expected.words[w]);
		TS_ASSERT(applyCrimsonKnife(actor,source,180.01f,random)); TS_ASSERT_EQUALS(actor.health,920U);
		actor.health=140; expected=random; expected.next(); expected.next();
		TS_ASSERT(applyCrimsonKnife(actor,source,100,random)); TS_ASSERT_EQUALS(actor.health,0U); TS_ASSERT_EQUALS(actor.motion,127U); TS_ASSERT_EQUALS(actor.combatPhase,1); TS_ASSERT_EQUALS(actor.hitInvulnerability,18000);
		for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],expected.words[w]);
		TS_ASSERT(!applyCrimsonKnife(actor,source,100,random));
		Math::Vector3d delta; TS_ASSERT(!advanceCrimsonFall(actor,source,0,random,delta)); TS_ASSERT_EQUALS(actor.frame,0);
		for (uint i=0;i<30 && actor.combatPhase!=3;++i) TS_ASSERT(advanceCrimsonFall(actor,source,100,random,delta));
		TS_ASSERT_EQUALS(actor.combatPhase,3); TS_ASSERT_EQUALS(actor.motion,23U); TS_ASSERT(!advanceCrimsonFall(actor,source,100,random,delta));
	}
	void testMarkerKnockdownWaitAndBothOriginalGetUpOrientations() {
		using namespace Reevengi::HD; EnemyModel source=model(); EnemyModel::Signal signal; signal.flags=8; source.signals[112].push_back(signal);
		uint orientations=0;
		for (uint seed=1;seed<200 && orientations!=3;++seed) {
			EnemyActor actor; actor.health=actor.maxHealth=1400; actor.controller=1; actor.motion=112; CampaignRandom random; random.seed(seed);
			TS_ASSERT(applyCrimsonKnife(actor,source,100,random)); if (!actor.combatPhase) continue;
			TS_ASSERT(actor.motion==19 || actor.motion==82); orientations|=1U<<actor.downOrientation;
			Math::Vector3d delta;
			for (uint i=0;i<30 && actor.combatPhase==1;++i) TS_ASSERT(advanceCrimsonFall(actor,source,100,random,delta));
			TS_ASSERT_EQUALS(actor.combatPhase,2); TS_ASSERT(actor.downTimer>=90 && actor.downTimer<=209);
			for (uint i=0;i<80 && actor.combatPhase==2;++i) TS_ASSERT(advanceCrimsonFall(actor,source,100,random,delta));
			TS_ASSERT_EQUALS(actor.combatPhase,0); TS_ASSERT(actor.waking); TS_ASSERT_EQUALS(actor.motion,actor.downOrientation ? 118U : 117U); TS_ASSERT_EQUALS(actor.health,1260U);
		}
		TS_ASSERT_EQUALS(orientations,3U);
	}
	void testIntactTargetUsesBoneOneHeightAndOriginalShapeDimensions() {
		using namespace Reevengi::HD; EnemyModel source; source.bones.resize(1); source.bones[0].animationId=1;
		EnemyActor actor; actor.health=actor.maxHealth=1000; actor.bonePose.resize(1); actor.bonePose[0].setToIdentity(); actor.bonePose[0](1,3)=100;
		KnifeTarget target; TS_ASSERT(crimsonKnifeTarget(source,actor,target));
		TS_ASSERT_DELTA(target.capsules[0].bottom.y(),0,0.0001f); TS_ASSERT_EQUALS(target.capsules[0].radius,20); TS_ASSERT_EQUALS(target.capsules[0].height,180);
		actor.frozen=true; TS_ASSERT(!crimsonKnifeTarget(source,actor,target)); actor.frozen=false; actor.hitInvulnerability=1;
		TS_ASSERT(!crimsonKnifeTarget(source,actor,target)); actor.hitInvulnerability=0.9f; TS_ASSERT(crimsonKnifeTarget(source,actor,target));
	}
	void testMissingDeathAssetRefusesTheHitWithoutPublishingHealthOrRandomness() {
		using namespace Reevengi::HD; EnemyModel source=model(); source.motions[127].frames=0;
		EnemyActor actor; actor.health=140; actor.maxHealth=1400; actor.controller=1; actor.motion=112;
		CampaignRandom random, expected=random;
		TS_ASSERT(!applyCrimsonKnife(actor,source,100,random)); TS_ASSERT_EQUALS(actor.health,140U); TS_ASSERT_EQUALS(actor.combatPhase,0);
		for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],expected.words[w]);
		actor.combatPhase=1; actor.motion=127; Math::Vector3d delta(1,2,3);
		TS_ASSERT(!advanceCrimsonFall(actor,source,100,random,delta)); TS_ASSERT_EQUALS(actor.frame,0); TS_ASSERT_EQUALS(delta.z(),3);
	}
};
