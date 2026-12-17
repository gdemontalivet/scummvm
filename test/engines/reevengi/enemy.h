#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "common/memstream.h"
#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/enemycombat.h"

class HDEnemyTestSuite : public CxxTest::TestSuite {
	Common::Array<byte> _data;
	uint _first=0, _count=0, _index=0, _areaCount=0, _position=0, _point=0, _magic=0, _version=0, _patterns=0, _ids=0;
	void word(uint64 value, uint size=4) { for (uint i=0;i<size;++i) _data.push_back(byte(value>>(i*8))); }
	void number(float value) { byte bytes[4]; WRITE_LE_FLOAT32(bytes,value); for (uint i=0;i<4;++i) _data.push_back(bytes[i]); }
	uint scalar(uint64 value, uint size=4) { word(1); const uint at=_data.size(); word(value,size); return at; }
	uint node(uint type, uint id) { const uint at=_data.size(); word(type*2+1,2); word(id,2); word(0); return at; }
	void end(uint at) { WRITE_LE_UINT32(_data.data()+at+4,_data.size()-at-4); }
	struct Field { const char *name; uint type,size; };
	void schema(uint index, const Field *fields, uint count) {
		WRITE_LE_UINT32(_data.data()+24+index*4,_data.size()-24); word(0); word(count);
		const uint at=_data.size();
		for (uint i=0;i<count;++i) { word(0); word(fields[i].type,2); word(fields[i].size,2); for (uint j=0;j<4;++j) word(0); }
		for (uint i=0;i<count;++i) {
			WRITE_LE_UINT32(_data.data()+at+i*24,_data.size()-24);
			for (uint j=0;j<=strlen(fields[i].name);++j) _data.push_back(fields[i].name[j]);
		}
	}
	Common::Array<byte> fixture() {
		_data.clear(); _data.resize(48); memset(_data.data(),0,_data.size()); memcpy(_data.data(),"XFS",3);
		WRITE_LE_UINT16(_data.data()+4,15); WRITE_LE_UINT32(_data.data()+8,8); WRITE_LE_UINT32(_data.data()+16,6);
		const Field root[]={{"mQuality",0x9106,4},{"mHeader",1,4},{"mPatternList",1,4},{"mDataList",1,4},{"mAreaList",1,4}};
		const Field header[]={{"mMagic",6,4},{"mVersion",6,4},{"mPatterns",5,2},{"mDatas",5,2},{"mAreas",5,2}};
		const Field array[]={{"mAutoDelete",3,1},{"mpArray",0xa002,4}};
		const Field pattern[]={{"mIdNum",5,2},{"mTopDataNo",5,2},{"mEmNum",5,2},{"mIdTbl.mData",0xa004,1}};
		const Field spawn[]={{"mPos",20,16},{"mAng",20,16},{"mIdx",4,1},{"mType",4,1},{"mNumber",8,1},{"mSet",4,1},{"mFlag",6,4},{"mAreas",5,2},{"mTopAreaNo",5,2},{"mHp_set",4,1}};
		const Field area[]={{"mBe_flag",4,1},{"mType",4,1},{"mFloor",8,1},{"mHeight",4,1},{"mXz.mData",0x2040,8},{"mFlag",6,4}};
		schema(0,root,5); schema(1,header,5); schema(2,array,2); schema(3,pattern,4); schema(4,spawn,10); schema(5,area,6);
		WRITE_LE_UINT32(_data.data()+20,_data.size()-24);
		const uint r=node(0,0); scalar(2); word(1);
		const uint h=node(1,1); _magic=scalar(MKTAG('E','M','S',0)); _version=scalar(0); _patterns=scalar(1,2); scalar(1,2); scalar(1,2); end(h);
		word(1); const uint p=node(2,2); scalar(1,1); word(1);
		const uint pp=node(3,3); scalar(4,2); _first=scalar(0,2); _count=scalar(1,2); word(4); _ids=_data.size(); word(20,1); word(255,1); word(255,1); word(255,1); end(pp); end(p);
		word(1); const uint d=node(2,4); scalar(1,1); word(1);
		const uint dd=node(4,5); word(1); _position=_data.size(); number(-40); number(200); number(30); number(0);
		word(1); number(0); number(-2.5f); number(0); number(0);
		_index=scalar(0,1); scalar(5,1); scalar(255,1); scalar(3,1); scalar(0x80000000);
		_areaCount=scalar(1,2); scalar(0,2); scalar(2,1); end(dd); end(d);
		word(1); const uint a=node(2,6); scalar(1,1); word(1);
		const uint aa=node(5,7); scalar(1,1); scalar(0,1); scalar(254,1); scalar(3,1);
		word(4); _point=_data.size(); for (float v : {-10.0f,-10.0f,-10.0f,10.0f,10.0f,10.0f,10.0f,-10.0f}) number(v);
		scalar(0x12345678); end(aa); end(a); end(r); return _data;
	}
public:
 void testOutdoorStoryGatesUseCabinCompletionAndOriginalDistinctIdentities(){
  using namespace Reevengi::HD;CampaignFlags flags;
  for(uint difficulty=0;difficulty<4;++difficulty){
   TS_ASSERT_EQUALS(enemyPattern(3,0,flags,difficulty),0);
   TS_ASSERT_EQUALS(enemyPattern(3,0x13,flags,difficulty),-1);
  }
  flags.set(3,96);TS_ASSERT_EQUALS(enemyPattern(3,0x13,flags,0),-1);
  flags.set(1,45);for(uint d=0;d<4;++d)TS_ASSERT_EQUALS(enemyPattern(3,0x13,flags,d),0);
  uint id=0;for(int n=0;n<3;++n){TS_ASSERT(enemyPersistentId(3,0,n,id));TS_ASSERT_EQUALS(id,uint(531+n));}
  TS_ASSERT(!enemyPersistentId(3,0,3,id));TS_ASSERT(enemyPersistentId(3,0x13,0,id));TS_ASSERT_EQUALS(id,429U);
  TS_ASSERT(ordinaryZombieProfile(3,0x13,429,"em15"));TS_ASSERT(!ordinaryZombieProfile(3,0x13,429,"em10"));
 }
 void testStairwellUsesSourceZombieIdentitiesAndDoesNotSpawnPostHelmetHunters() {
  using namespace Reevengi::HD;CampaignFlags flags;TS_ASSERT_EQUALS(enemyPattern(2,7,flags,0),0);
  flags.set(3,69);TS_ASSERT_EQUALS(enemyPattern(2,7,flags,0),-1);flags.set(3,69,false);
  Common::Array<uint> patterns;stairwellEnemyPatterns(flags,0,patterns);TS_ASSERT_EQUALS(patterns.size(),2U);TS_ASSERT_EQUALS(patterns[1],1U);
  stairwellEnemyPatterns(flags,1,patterns);TS_ASSERT_EQUALS(patterns.size(),3U);TS_ASSERT_EQUALS(patterns[2],2U);
  stairwellEnemyPatterns(flags,2,patterns);TS_ASSERT_EQUALS(patterns.size(),3U);TS_ASSERT_EQUALS(patterns[1],10U);TS_ASSERT_EQUALS(patterns[2],11U);
  flags.set(1,8);flags.set(1,146);stairwellEnemyPatterns(flags,2,patterns);TS_ASSERT_EQUALS(patterns.size(),1U);flags.set(1,145);stairwellEnemyPatterns(flags,2,patterns);TS_ASSERT_EQUALS(patterns.size(),2U);flags.set(3,69);stairwellEnemyPatterns(flags,2,patterns);TS_ASSERT(patterns.empty());
  uint id=0;TS_ASSERT(enemyPersistentId(2,7,0,id));TS_ASSERT_EQUALS(id,522U);TS_ASSERT(enemyPersistentId(2,7,1,id));TS_ASSERT_EQUALS(id,523U);
  TS_ASSERT(ordinaryZombieProfile(2,7,522,"em10"));TS_ASSERT(ordinaryZombieProfile(2,7,523,"em11"));TS_ASSERT(ordinaryZombieProfile(2,7,524,"em15"));
  EnemySpawn spawn;spawn.type=1;spawn.setting=0;ZombiePresentation presentation;
  TS_ASSERT(zombiePresentation(32,spawn,presentation));TS_ASSERT_EQUALS(presentation.model,"em11");TS_ASSERT_EQUALS(presentation.initialController,0U);
 }
 void testR213SelectsSourcePatternWithoutCreatingUnusedIdentity28(){
  using namespace Reevengi::HD;CampaignFlags flags;
  for(uint config=0;config<4;++config)TS_ASSERT_EQUALS(enemyPattern(2,0x13,flags,config),0);
  TS_ASSERT(ordinaryZombieProfile(2,0x13,26,"em11"));TS_ASSERT(ordinaryZombieProfile(2,0x13,27,"em10"));
  TS_ASSERT(!ordinaryZombieProfile(2,0x13,28,"em11"));TS_ASSERT(!ordinaryZombieProfile(2,0x13,26,"em10"));
 }
 void testDiningBalconyVariantAndSourcePatterns(){
  using namespace Reevengi::HD;CampaignFlags flags;
  TS_ASSERT_EQUALS(enemyPattern(2,2,flags,0),0);flags.set(1,63);TS_ASSERT_EQUALS(enemyPattern(2,2,flags,0),2);
  flags.set(1,69);TS_ASSERT_EQUALS(enemyPattern(2,2,flags,0),2);flags.set(3,69);TS_ASSERT_EQUALS(enemyPattern(2,2,flags,0),-1);
  EnemySpawn spawn;spawn.type=1;spawn.setting=3;spawn.flags=2096;ZombiePresentation result;
  TS_ASSERT(zombiePresentation(20,spawn,result));TS_ASSERT_EQUALS(result.model,"em11");TS_ASSERT_EQUALS(result.archive,"em11");TS_ASSERT_EQUALS(result.initialController,1U);TS_ASSERT_EQUALS(result.walk,6U);
  const uint expected[]={1,10,21,23,33,41};TS_ASSERT_EQUALS(result.groups.size(),6U);for(uint i=0;i<result.groups.size() && i<6;++i)TS_ASSERT_EQUALS(result.groups[i],expected[i]);
  TS_ASSERT(ordinaryZombieProfile(2,2,258,"em11"));TS_ASSERT(!ordinaryZombieProfile(2,2,259,"em11"));
  spawn.flags|=0x2000;TS_ASSERT(!zombiePresentation(20,spawn,result));
 }
 void testCupboardAdjacentRoomRetainsSourceEnemyIdentity(){
  using namespace Reevengi::HD;CampaignFlags flags;
  TS_ASSERT_EQUALS(enemyPattern(2,14,flags,0),0);flags.set(1,9);TS_ASSERT_EQUALS(enemyPattern(2,14,flags,0),-1);
  flags=CampaignFlags();flags.set(1,39);TS_ASSERT_EQUALS(enemyPattern(2,14,flags,0),-1);
  TS_ASSERT(ordinaryZombieProfile(2,14,134,"em10"));TS_ASSERT(!ordinaryZombieProfile(2,14,135,"em10"));
 }

	void testMansionHallwaySelectorsRespectDifficultyAndRichardOutcome() {
		using namespace Reevengi::HD;
		for(uint difficulty=0;difficulty<4;++difficulty){
			const bool easy=difficulty==0 || difficulty==3;CampaignFlags flags;
			TS_ASSERT_EQUALS(enemyPattern(1,10,flags,difficulty),easy ? 16:0);
			TS_ASSERT_EQUALS(enemyPattern(2,4,flags,difficulty),easy ? -1:0);
			flags.set(0,98);TS_ASSERT_EQUALS(enemyPattern(2,4,flags,difficulty),easy ? -1:3);
			flags.set(1,7);TS_ASSERT_EQUALS(enemyPattern(2,4,flags,difficulty),easy ? 11:4);
			flags.set(4,16);TS_ASSERT_EQUALS(enemyPattern(2,4,flags,difficulty),easy ? 11:7);
			flags.set(1,8);TS_ASSERT_EQUALS(enemyPattern(2,4,flags,difficulty),easy ? 10:6);
			flags.set(1,7,false);TS_ASSERT_EQUALS(enemyPattern(2,4,flags,difficulty),easy ? 12:5);
			flags.set(1,142);TS_ASSERT_EQUALS(enemyPattern(1,10,flags,difficulty),easy ? 18:2);
			flags.set(3,69);TS_ASSERT_EQUALS(enemyPattern(1,10,flags,difficulty),-1);
		}
	}
	void testBathRevisitAndStairSideRoomDoNotPopulateBeforeTheirTriggers() {
		using namespace Reevengi::HD;
		for(uint difficulty=0;difficulty<4;++difficulty){
			const bool easy=difficulty==0 || difficulty==3;CampaignFlags flags;
			TS_ASSERT_EQUALS(enemyPattern(1,9,flags,difficulty),-1);
			flags.set(1,37);TS_ASSERT_EQUALS(enemyPattern(1,9,flags,difficulty),-1);
			flags.set(1,36);TS_ASSERT_EQUALS(enemyPattern(1,9,flags,difficulty),easy ? 21:8);
			flags.set(1,173);TS_ASSERT_EQUALS(enemyPattern(1,9,flags,difficulty),-1);
			flags.set(1,35);TS_ASSERT_EQUALS(enemyPattern(1,9,flags,difficulty),easy ? 18:2);
			flags.set(1,36,false);TS_ASSERT_EQUALS(enemyPattern(1,9,flags,difficulty),easy ? 20:4);
			TS_ASSERT_EQUALS(enemyPattern(2,8,flags,difficulty),-1);
			flags.set(1,150);TS_ASSERT_EQUALS(enemyPattern(2,8,flags,difficulty),easy ? -1:0);
		}
	}
	void testFamily32PursuitAndMansionEnemyIdentitiesAreBoundToTheirModels() {
		using namespace Reevengi::HD;EnemySpawn spawn;spawn.setting=3;ZombiePresentation result;
		for(uint type:{0U,1U,5U}){spawn.type=type;TS_ASSERT(zombiePresentation(32,spawn,result));
			TS_ASSERT_EQUALS(result.model,type==0 ? "em10":type==1 ? "em11":"em15");TS_ASSERT_EQUALS(result.initialMotion,0U);TS_ASSERT_EQUALS(result.initialController,1U);
		}
		uint id=999;TS_ASSERT(enemyPersistentId(1,9,4,id));TS_ASSERT_EQUALS(id,132U);
		TS_ASSERT(enemyPersistentId(1,10,1,id));TS_ASSERT_EQUALS(id,521U);
		TS_ASSERT(ordinaryZombieProfile(1,10,id,"em11"));TS_ASSERT(!ordinaryZombieProfile(1,10,id,"em10"));
		TS_ASSERT(enemyPersistentId(2,4,5,id));TS_ASSERT_EQUALS(id,25U);TS_ASSERT(ordinaryZombieProfile(2,4,id,"em15"));
		TS_ASSERT(enemyPersistentId(2,8,0,id));TS_ASSERT_EQUALS(id,524U);TS_ASSERT(ordinaryZombieProfile(2,8,id,"em15"));
	}
	void testRoofedPassageDogFirstEntranceAndHelmetReturnAreSeparateOwners() {
		using namespace Reevengi::HD;
		for(uint difficulty=0;difficulty<4;++difficulty){CampaignFlags flags;
			TS_ASSERT_EQUALS(enemyPattern(1,0x1a,flags,difficulty),-1);
			flags.set(1,175);TS_ASSERT_EQUALS(enemyPattern(1,0x1a,flags,difficulty),1);
			flags.set(3,69);TS_ASSERT_EQUALS(enemyPattern(1,0x1a,flags,difficulty),-1);
			flags.set(1,175,false);TS_ASSERT_EQUALS(enemyPattern(1,0x1a,flags,difficulty),-1);
		}
		uint id=0;TS_ASSERT(enemyPersistentId(1,0x1a,0,id));TS_ASSERT_EQUALS(id,583U);
		TS_ASSERT(!enemyPersistentId(1,0x1a,1,id));
		TS_ASSERT(!enemyPersistentId(1,0x1a,-1,id));
	}
	void testTurnUsesRootClipsCooldownAndBothSourceCompletionBranches() {
		using namespace Reevengi::HD; EnemyModel model; model.motions.resize(140);
		for (uint m: {115U,129U,139U}) {
			MotionClip &clip=model.motions[m]; clip.frames=11; clip.loopFrame=m==115 ? 0 : -1;
			MotionTrack translation; translation.boneId=255; translation.usage=4; MotionKey key; translation.keys.push_back(key);
			key.frame=10; key.value=Math::Vector4d(1,0,20,0); translation.keys.push_back(key); clip.tracks.push_back(translation);
			if (m!=115) {
				MotionTrack rotation; rotation.boneId=255; rotation.usage=3; key.frame=0; key.value=Math::Vector4d(0,0,0,1); rotation.keys.push_back(key);
				key.frame=10; key.value=Math::Vector4d(0,sinf(-1.4f),0,cosf(-1.4f)); rotation.keys.push_back(key); clip.tracks.push_back(rotation);
			}
		}
		uint clips=0, exits=0;
		for (uint seed=0;seed<32;++seed) {
			CampaignRandom random; random.seed(seed); EnemyActor actor; actor.controller=13; Math::Vector3d delta;
			CampaignRandom entered=random; const uint selected=(entered.nextByte()&1) ? 129 : 139; entered.nextByte();
			TS_ASSERT(advanceCrimsonTurn(actor,model,Math::Vector3d(0,0,2000),100,random,delta));
			TS_ASSERT_EQUALS(actor.motion,selected); for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],entered.words[w]);
			clips|=actor.motion==129 ? 1 : actor.motion==139 ? 2 : 0;
			TS_ASSERT_DELTA(actor.attackCooldown,147,0.0001f); TS_ASSERT_DELTA(actor.yaw,-0.84f,0.0001f);
			const CampaignRandom paused=random; const float frame=actor.frame;
			TS_ASSERT(!advanceCrimsonTurn(actor,model,Math::Vector3d(),0,random,delta)); TS_ASSERT_EQUALS(actor.frame,frame);
			for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],paused.words[w]);
			for (uint i=0;i<8 && actor.controller==13;++i) TS_ASSERT(advanceCrimsonTurn(actor,model,Math::Vector3d(0,0,2000),100,random,delta));
			TS_ASSERT_DELTA(actor.yaw,-2.8f,0.0001f); TS_ASSERT(!actor.actionInitialized); TS_ASSERT(!actor.pursuitInitialized);
			exits|=actor.controller==1 ? 1 : actor.controller==14 ? 2 : 0;
			if (actor.controller==14) {
				TS_ASSERT(advanceCrimsonTurn(actor,model,Math::Vector3d(0,0,2000),100,random,delta));
				TS_ASSERT_EQUALS(actor.motion,115U); TS_ASSERT_EQUALS(actor.controller,14U);
				const float priorYaw=actor.yaw;
				TS_ASSERT(advanceCrimsonTurn(actor,model,Math::Vector3d(0,0,2000),100,random,delta));
				TS_ASSERT_EQUALS(actor.controller,1U); TS_ASSERT(!actor.actionInitialized); TS_ASSERT(actor.yaw>priorYaw);
				TS_ASSERT_DELTA(actor.yaw-priorYaw,0.314159274f,0.0001f); TS_ASSERT(actor.attackCooldown>100);
			}
		}
		TS_ASSERT_EQUALS(clips,3U); TS_ASSERT_EQUALS(exits,3U);
	}
	void testInvalidTurnDoesNotPublishEntryRandomnessOrAcceptBusyPlayerVariants() {
		using namespace Reevengi::HD; EnemyActor actor; actor.controller=13; EnemyModel model;
		CampaignRandom random, before=random; Math::Vector3d delta(1,2,3);
		TS_ASSERT(!advanceCrimsonTurn(actor,model,Math::Vector3d(),100,random,delta));
		TS_ASSERT(!actor.actionInitialized); TS_ASSERT_EQUALS(actor.motion,0U); TS_ASSERT_EQUALS(delta.z(),3);
		for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],before.words[w]);
		actor.controller=14; actor.requestedParameter=1;
		TS_ASSERT(!advanceCrimsonTurn(actor,model,Math::Vector3d(),100,random,delta)); TS_ASSERT_EQUALS(actor.requestedParameter,1U);
	}
	void testCrimsonAttackVariantsUseSourceClipsRecoveryAndTurnSignals() {
		using namespace Reevengi::HD; EnemyModel model; model.motions.resize(138); model.signals.resize(138);
		for (uint m=131;m<=137;++m) {
			MotionClip &clip=model.motions[m]; clip.frames=71;
			MotionTrack track; track.boneId=255; track.usage=4; MotionKey key; track.keys.push_back(key);
			key.frame=70; key.value=Math::Vector4d(14,0,140,0); track.keys.push_back(key); clip.tracks.push_back(track);
			EnemyModel::Signal signal; signal.frame=6; signal.flags=3; model.signals[m].push_back(signal);
		}
		const uint motions[]={136,136,135,135,131,134,137}; const bool mirrors[]={false,true,false,true,false,false,false};
		for (uint parameter=10;parameter<=16;++parameter) {
			EnemyActor actor; actor.controller=11; actor.requestedParameter=parameter; actor.attackCooldown=100;
			CampaignRandom random, expected; expected.next(); Math::Vector3d delta;
			TS_ASSERT(advanceCrimsonAttack(actor,model,Math::Vector3d(1000,0,1000),100,random,delta));
			TS_ASSERT_EQUALS(actor.motion,motions[parameter-10]); TS_ASSERT_EQUALS(actor.mirrored,mirrors[parameter-10]);
			TS_ASSERT_DELTA(actor.attackCooldown,97,0.0001f);
			TS_ASSERT(actor.actionCanRecover); for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],expected.words[w]);
			TS_ASSERT_EQUALS(actor.yaw,0);
			bool contact=false, turned=false;
			for (uint i=0;i<40 && actor.controller==11;++i) {
				TS_ASSERT(advanceCrimsonAttack(actor,model,Math::Vector3d(1000,0,1000),100,random,delta));
				contact|=(actor.actionSignals&1)!=0; turned|=actor.yaw>0;
			}
			TS_ASSERT(contact); TS_ASSERT(turned); TS_ASSERT_EQUALS(actor.controller,1U); TS_ASSERT(actor.frame<70);
			for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],expected.words[w]);
		}
	}
	void testCrimsonGrabVariantsRetainOriginalMotionMirrorAndReturnToPursuit() {
		using namespace Reevengi::HD; EnemyModel model; model.motions.resize(123); model.signals.resize(123);
		for (uint m=120;m<=122;++m) {
			MotionClip &clip=model.motions[m]; clip.frames=61;
			MotionTrack track; track.boneId=255; track.usage=4; MotionKey key; track.keys.push_back(key);
			key.frame=60; key.value=Math::Vector4d(12,0,120,0); track.keys.push_back(key); clip.tracks.push_back(track);
			EnemyModel::Signal signal; signal.frame=13; signal.flags=1; model.signals[m].push_back(signal);
		}
		const uint motions[]={121,121,120,120,122,122}; const bool mirrors[]={true,false,false,true,true,false};
		for (uint parameter=0;parameter<6;++parameter) {
			EnemyActor actor; actor.controller=15; actor.requestedParameter=parameter; actor.scale=1.05f; actor.attackCooldown=100;
			CampaignRandom random; Math::Vector3d delta;
			TS_ASSERT(advanceCrimsonGrab(actor,model,100,random,delta));
			TS_ASSERT_EQUALS(actor.motion,motions[parameter]); TS_ASSERT_EQUALS(actor.mirrored,mirrors[parameter]); TS_ASSERT_EQUALS(actor.frame,3);
			TS_ASSERT_DELTA(actor.attackCooldown,97,0.0001f);
			TS_ASSERT_DELTA(delta.x(),mirrors[parameter] ? -0.63f : 0.63f,0.0001f); TS_ASSERT_DELTA(delta.z(),6.3f,0.0001f);
			const CampaignRandom paused=random; const float frame=actor.frame;
			TS_ASSERT(!advanceCrimsonGrab(actor,model,0,random,delta)); TS_ASSERT_EQUALS(actor.frame,frame);
			for (uint i=0;i<4;++i) TS_ASSERT_EQUALS(random.words[i],paused.words[i]);
			bool contact=false;
			for (uint i=0;i<40 && actor.controller==15;++i) { TS_ASSERT(advanceCrimsonGrab(actor,model,100,random,delta)); contact|=actor.actionSignals&1; }
			TS_ASSERT(contact); TS_ASSERT_EQUALS(actor.controller,1U); TS_ASSERT(!actor.pursuitInitialized); TS_ASSERT(!actor.actionInitialized);
			TS_ASSERT(actor.frame>39); TS_ASSERT_EQUALS(actor.requestedParameter,0U);
		}
	}
	void testInvalidGrabCannotPartiallyInitializeOrConsumeRandomness() {
		using namespace Reevengi::HD; EnemyModel model; model.motions.resize(123); model.signals.resize(123);
		EnemyActor actor; actor.controller=15; actor.requestedParameter=4; CampaignRandom random, before=random; Math::Vector3d delta(1,2,3);
		TS_ASSERT(!advanceCrimsonGrab(actor,model,100,random,delta));
		TS_ASSERT(!actor.actionInitialized); TS_ASSERT_EQUALS(actor.motion,0U); TS_ASSERT_EQUALS(actor.controller,15U); TS_ASSERT_EQUALS(delta.z(),3);
		for (uint i=0;i<4;++i) TS_ASSERT_EQUALS(random.words[i],before.words[i]);
	}
	void testSourceSharedRandomSeedAndSuccessiveWords() {
		using namespace Reevengi::HD; CampaignRandom random;
		const uint32 initialized[]={0xcab55256U,0x08501947U,0x5c500e44U,0xd9a8fda2U};
		const uint32 expected[]={0xbc0f4c1cU,0xb8b3e92fU,0xe676c24aU,0x4b78a701U};
		for (uint i=0;i<4;++i) TS_ASSERT_EQUALS(random.words[i],initialized[i]);
		for (uint32 value:expected) TS_ASSERT_EQUALS(random.next(),value);
		random.seed(0); TS_ASSERT_EQUALS(random.next(),0x3910ee3aU);
		random.seed(1); TS_ASSERT_EQUALS(random.next(),0xe8c95c71U);
	}
	void testCrimsonTurnCycleUsesTheRecoveredThirtyUnitBands() {
		using namespace Reevengi::HD;
		TS_ASSERT_EQUALS(crimsonTurnMultiplier(0),5); TS_ASSERT_EQUALS(crimsonTurnMultiplier(89.99f),5);
		TS_ASSERT_EQUALS(crimsonTurnMultiplier(90),7); TS_ASSERT_EQUALS(crimsonTurnMultiplier(120),8);
		TS_ASSERT_EQUALS(crimsonTurnMultiplier(150),5); TS_ASSERT_EQUALS(crimsonTurnMultiplier(210),6);
		TS_ASSERT_EQUALS(crimsonTurnMultiplier(240),5); TS_ASSERT_EQUALS(crimsonTurnMultiplier(390),7);
	}
	void testPursuitUsesTheAuthoredStrideThroughManyLoopsAndStopsAtTheSourceAttackHandoff() {
		using namespace Reevengi::HD; Common::Array<MotionClip> clips; clips.resize(119);
		MotionClip &clip=clips[112]; clip.frames=11; clip.loopFrame=0;
		MotionTrack track; track.boneId=255; track.usage=4; MotionKey a,b;
		b.frame=10; b.value=Math::Vector4d(0,0,100,0); track.keys.push_back(a); track.keys.push_back(b); clip.tracks.push_back(track);
		EnemyActor actor; actor.controller=1; CampaignRandom random; Math::Vector3d delta;
		for (uint i=0;i<20;++i) {
			TS_ASSERT(advanceCrimsonPursuit(actor,clips,Math::Vector3d(0,0,2000),true,100,random,delta));
			TS_ASSERT_DELTA(delta.z(),30,0.001f); actor.position+=delta;
		}
		TS_ASSERT_DELTA(actor.position.z(),600,0.001f); TS_ASSERT_EQUALS(actor.motion,112U); TS_ASSERT_EQUALS(actor.controller,1U);
		actor.behavior=1;
		TS_ASSERT(advanceCrimsonPursuit(actor,clips,actor.position+Math::Vector3d(0,0,100),true,33,random,delta));
		TS_ASSERT_EQUALS(actor.controller,15U); TS_ASSERT(actor.requestedParameter==2 || actor.requestedParameter==3);
		delta=Math::Vector3d(1,2,3); const CampaignRandom stopped=random;
		TS_ASSERT(!advanceCrimsonPursuit(actor,clips,Math::Vector3d(),true,100,random,delta)); TS_ASSERT_EQUALS(delta.z(),3);
		for (uint i=0;i<4;++i) TS_ASSERT_EQUALS(random.words[i],stopped.words[i]);
	}
	void testInvalidPursuitAssetsAndPauseDoNotConsumeRandomnessOrPublishState() {
		using namespace Reevengi::HD; Common::Array<MotionClip> clips; clips.resize(119); EnemyActor actor; actor.controller=1;
		CampaignRandom random, before=random; Math::Vector3d delta(1,2,3);
		TS_ASSERT(!advanceCrimsonPursuit(actor,clips,Math::Vector3d(0,0,-1000),true,100,random,delta));
		TS_ASSERT(!advanceCrimsonPursuit(actor,clips,Math::Vector3d(),true,0,random,delta));
		TS_ASSERT(!actor.pursuitInitialized); TS_ASSERT_EQUALS(actor.controller,1U); TS_ASSERT_EQUALS(actor.motion,0U);
		TS_ASSERT_EQUALS(delta.z(),3); for (uint i=0;i<4;++i) TS_ASSERT_EQUALS(random.words[i],before.words[i]);
	}
	void testPursuitVisibilityScalesTurningAndFarRearTargetsRequestTurnAround() {
		using namespace Reevengi::HD; Common::Array<MotionClip> clips; clips.resize(113);
		MotionClip &clip=clips[112]; clip.frames=11; clip.loopFrame=0;
		MotionTrack track; track.boneId=255; track.usage=4; MotionKey key; track.keys.push_back(key); clip.tracks.push_back(track);
		EnemyActor seen; seen.controller=1; seen.motion=112; seen.pursuitInitialized=true; seen.turnRate=0.02f;
		seen.pursuitClock=90; seen.swayPeriod=100; seen.seesTarget=true;
		EnemyActor unseen=seen; unseen.seesTarget=false; CampaignRandom a,b; Math::Vector3d delta;
		TS_ASSERT(advanceCrimsonPursuit(seen,clips,Math::Vector3d(1000,0,1000),true,33,a,delta));
		TS_ASSERT(advanceCrimsonPursuit(unseen,clips,Math::Vector3d(1000,0,1000),false,33,b,delta));
		TS_ASSERT_DELTA(seen.yaw,0.02f*7*0.99f,0.00001f); TS_ASSERT_DELTA(unseen.yaw,seen.yaw*0.2f,0.00001f);
		seen.yaw=0; seen.controller=1;
		TS_ASSERT(advanceCrimsonPursuit(seen,clips,Math::Vector3d(0,0,-1000),true,33,a,delta));
		TS_ASSERT_EQUALS(seen.controller,13U); TS_ASSERT_EQUALS(seen.requestedParameter,0U);
	}
	void testNavigationWaypointOnlySteersAndDoesNotBecomeTheAttackTarget() {
		using namespace Reevengi::HD; Common::Array<MotionClip> clips; clips.resize(113);
		MotionClip &clip=clips[112]; clip.frames=11; clip.loopFrame=0;
		MotionTrack track; track.boneId=255; track.usage=4; MotionKey key; track.keys.push_back(key); clip.tracks.push_back(track);
		EnemyActor actor; actor.controller=1; actor.motion=112; actor.pursuitInitialized=true; actor.turnRate=0.02f;
		actor.swayPeriod=100; actor.seesTarget=true; actor.behavior=1;
		const EnemyActor initial=actor; CampaignRandom random; Math::Vector3d delta, waypoint(20,0,0);
		TS_ASSERT(advanceCrimsonPursuit(actor,clips,Math::Vector3d(0,0,-2000),true,33,random,delta,&waypoint));
		TS_ASSERT_EQUALS(actor.controller,1U); TS_ASSERT(actor.yaw>0);
		actor=initial; waypoint=Math::Vector3d(2000,0,0);
		TS_ASSERT(advanceCrimsonPursuit(actor,clips,Math::Vector3d(0,0,100),true,33,random,delta,&waypoint));
		TS_ASSERT_EQUALS(actor.controller,15U); TS_ASSERT(actor.requestedParameter==2 || actor.requestedParameter==3);
	}
	void testGetUpTurnsWithTheSourceRateAndTransformsAuthoredRootDisplacement() {
		using namespace Reevengi::HD; MotionClip clip; clip.frames=11;
		MotionTrack track; track.boneId=255; track.usage=4;
		MotionKey a,b; b.frame=10; b.value=Math::Vector4d(0,0,100,0);
		track.keys.push_back(a); track.keys.push_back(b); clip.tracks.push_back(track);
		EnemyActor actor; actor.motion=118; actor.waking=true; actor.scale=1.05f;
		float yaw=99; Math::Vector3d delta;
		TS_ASSERT(zombieGetUpMovement(actor,clip,Math::Vector3d(100,0,0),100,yaw,delta));
		TS_ASSERT_DELTA(yaw,0.0628318526f,0.00001f);
		TS_ASSERT_DELTA(delta.x(),sinf(yaw)*31.5f,0.001f); TS_ASSERT_DELTA(delta.z(),cosf(yaw)*31.5f,0.001f);
		float stalledYaw=99; Math::Vector3d stalled;
		TS_ASSERT(zombieGetUpMovement(actor,clip,Math::Vector3d(100,0,0),10000,stalledYaw,stalled));
		TS_ASSERT_EQUALS(yaw,stalledYaw); TS_ASSERT_DELTA((delta-stalled).length(),0,0.001f);
		actor.frame=9; actor.yaw=float(M_PI/2);
		TS_ASSERT(zombieGetUpMovement(actor,clip,Math::Vector3d(100,0,0),100,yaw,delta));
		TS_ASSERT_DELTA(delta.x(),10.5f,0.001f); TS_ASSERT_DELTA(delta.z(),0,0.001f);
	}
	void testGetUpFacesTheShortestHeadingAndRefusesPausedOrWrongStates() {
		using namespace Reevengi::HD; MotionClip clip; clip.frames=2;
		MotionTrack track; track.boneId=255; track.usage=4; MotionKey key; track.keys.push_back(key); clip.tracks.push_back(track);
		EnemyActor actor; actor.motion=118; actor.waking=true; actor.yaw=3.13f;
		const float desired=-3.13f; float yaw; Math::Vector3d delta;
		TS_ASSERT(zombieGetUpMovement(actor,clip,Math::Vector3d(sinf(desired)*100,0,cosf(desired)*100),100,yaw,delta));
		TS_ASSERT_DELTA(yaw,desired,0.00001f);
		yaw=99; delta=Math::Vector3d(1,2,3);
		TS_ASSERT(!zombieGetUpMovement(actor,clip,Math::Vector3d(),0,yaw,delta));
		actor.frozen=true; TS_ASSERT(!zombieGetUpMovement(actor,clip,Math::Vector3d(),100,yaw,delta));
		actor.frozen=false; actor.motion=111; TS_ASSERT(!zombieGetUpMovement(actor,clip,Math::Vector3d(),100,yaw,delta));
		actor.motion=118; byte nonfinite[4]; WRITE_LE_UINT32(nonfinite,0x7fc00000); actor.position.x()=READ_LE_FLOAT32(nonfinite);
		TS_ASSERT(!zombieGetUpMovement(actor,clip,Math::Vector3d(),100,yaw,delta));
		TS_ASSERT_EQUALS(yaw,99); TS_ASSERT_EQUALS(delta.z(),3);
	}
	void testMirrorWakeRequiresCollectedCollarFlagAndCannotRepeat() {
		using namespace Reevengi::HD; CampaignFlags flags;
		TS_ASSERT(!mirrorWakeEligible(2,0x14,flags));
		flags.set(3,0xd7); TS_ASSERT(mirrorWakeEligible(2,0x14,flags));
		TS_ASSERT(!mirrorWakeEligible(1,0x14,flags)); TS_ASSERT(!mirrorWakeEligible(2,0x13,flags));
		flags.set(1,0x2f); TS_ASSERT(!mirrorWakeEligible(2,0x14,flags));
		TS_ASSERT(flags.get(3,0xd7)); TS_ASSERT(flags.get(1,0x2f));
	}
	void testDormantCrimsonUsesTheOriginalNonRepeatingGetUpBranch() {
		using namespace Reevengi::HD; Common::Array<MotionClip> motions; motions.resize(119);
		motions[10].frames=20; motions[111].frames=40; motions[111].loopFrame=0;
		motions[118].frames=10; motions[118].loopFrame=0;
		EnemyActor actor; actor.motion=10; actor.frozen=true;
		TS_ASSERT(!advanceEnemyPresentation(actor,motions,100)); TS_ASSERT_EQUALS(actor.frame,0);
		TS_ASSERT(startZombieWake(actor,motions)); TS_ASSERT_EQUALS(actor.motion,118U);
		TS_ASSERT(actor.waking); TS_ASSERT(!actor.frozen); TS_ASSERT(!startZombieWake(actor,motions));
		TS_ASSERT(!advanceEnemyPresentation(actor,motions,0)); TS_ASSERT_EQUALS(actor.frame,0);
		TS_ASSERT(advanceEnemyPresentation(actor,motions,1000)); TS_ASSERT_DELTA(actor.frame,3,0.001f);
		TS_ASSERT(advanceEnemyPresentation(actor,motions,100)); TS_ASSERT_DELTA(actor.frame,6,0.001f);
		TS_ASSERT(advanceEnemyPresentation(actor,motions,100)); TS_ASSERT_EQUALS(actor.motion,111U);
		TS_ASSERT_EQUALS(actor.frame,0); TS_ASSERT(!actor.waking);
		for (uint i=0;i<20;++i) TS_ASSERT(advanceEnemyPresentation(actor,motions,100));
		TS_ASSERT_EQUALS(actor.motion,111U); TS_ASSERT(actor.frame>0 && actor.frame<39);
	}
	void testAbsentGetUpOrIdleDoesNotPartiallyWakeAnActor() {
		using namespace Reevengi::HD;
		for (uint mode=0;mode<4;++mode) {
			Common::Array<MotionClip> motions; motions.resize(mode==0 ? 118 : 119);
			motions[111].frames=mode==1 ? 0 : 40;
			if (motions.size()>118) motions[118].frames=mode==2 ? 0 : 30;
			EnemyActor actor; actor.motion=mode==3 ? 0 : 10; actor.frame=7; actor.frozen=true;
			TS_ASSERT(!startZombieWake(actor,motions)); TS_ASSERT_EQUALS(actor.motion,mode==3 ? 0U : 10U);
			TS_ASSERT_EQUALS(actor.frame,7); TS_ASSERT(actor.frozen); TS_ASSERT(!actor.waking);
		}
	}
	void testMirrorCorridorUsesOriginalCampaignFlagAndThreeArgumentPatternSelection() {
		using namespace Reevengi::HD; CampaignFlags flags;
		for (uint config=0;config<4;++config) {
			TS_ASSERT_EQUALS(enemyPattern(2,0x14,flags,config),(config==0 || config==3) ? 18 : 2);
			flags.set(1,0x2f); TS_ASSERT_EQUALS(enemyPattern(2,0x14,flags,config),(config==0 || config==3) ? 19 : 3);
			flags.set(1,0x2f,false);
		}
		TS_ASSERT_EQUALS(enemyPattern(2,0x14,flags,4),-1); TS_ASSERT_EQUALS(enemyPattern(1,3,flags,0),-1);
		TS_ASSERT_EQUALS(enemyPattern(1,6,flags,0),-1);
	}
	void testFirstZombieReloadSurvivesHallReturnAndHandgunCollection() {
		using namespace Reevengi::HD; CampaignFlags flags;
		TS_ASSERT_EQUALS(enemyPattern(1,3,flags,0),-1); // Reveal owns the first spawn.
		flags.set(1,3); TS_ASSERT_EQUALS(enemyPattern(1,3,flags,0),4);
		flags.set(0,3); // Hall return scene completed.
		flags.set(3,18); // Floor handgun collected; distinct from enemy death.
		TS_ASSERT_EQUALS(enemyPattern(1,3,flags,0),4);
		TS_ASSERT(!flags.get(2,18));
		flags.set(2,18); TS_ASSERT_EQUALS(enemyPattern(1,3,flags,0),4); // Same identity, corpse policy.
		flags.set(1,6); TS_ASSERT_EQUALS(enemyPattern(1,3,flags,0),-1); // Later story profile is separate.
	}
	void testDarkRoomReloadPatternsUseShelfAndCupboardFlagsIndependently() {
		using namespace Reevengi::HD; CampaignFlags flags;
		TS_ASSERT_EQUALS(enemyPattern(2,15,flags,0),-1); // event102 owns first spawn.
		flags.set(1,32); TS_ASSERT_EQUALS(enemyPattern(2,15,flags,0),-1); // Lighting alone is not event103.
		flags.set(1,33); TS_ASSERT_EQUALS(enemyPattern(2,15,flags,0),17);
		flags.set(1,39); TS_ASSERT_EQUALS(enemyPattern(2,15,flags,0),20);
		flags.set(1,33,false); TS_ASSERT_EQUALS(enemyPattern(2,15,flags,0),19);
		flags.set(2,134); flags.set(2,135); TS_ASSERT_EQUALS(enemyPattern(2,15,flags,0),19);
		TS_ASSERT_EQUALS(enemyPattern(2,15,flags,1),-1);
	}
	void testAlcoveZombieUsesItsOwnArchiveBodyAndOrdinaryGaitWithoutDormancy() {
		using namespace Reevengi::HD; EnemySpawn spawn; spawn.type=2; spawn.setting=0; spawn.flags=2058;
		ZombiePresentation view; TS_ASSERT(zombiePresentation(20,spawn,view));
		TS_ASSERT_EQUALS(view.archive,"em12"); TS_ASSERT_EQUALS(view.model,"em12");
		TS_ASSERT_EQUALS(view.initialMotion,0U); TS_ASSERT_EQUALS(view.initialController,0U); TS_ASSERT(!view.frozen);
		TS_ASSERT_EQUALS(view.walk,6U); TS_ASSERT_EQUALS(view.idle,0U); TS_ASSERT_DELTA(view.scale,1.05f,0.00001f);
		const uint groups[]={1,10,23,33,40,41}; TS_ASSERT_EQUALS(view.groups.size(),6U);
		for(uint i=0;i<6;++i) TS_ASSERT_EQUALS(view.groups[i],groups[i]);
		spawn.setting=3; TS_ASSERT(zombiePresentation(20,spawn,view)); TS_ASSERT_EQUALS(view.initialController,1U);
		spawn.type=0; spawn.setting=0; spawn.flags=0; TS_ASSERT(zombiePresentation(20,spawn,view));
		TS_ASSERT_EQUALS(view.model,"em10"); TS_ASSERT_EQUALS(view.groups.size(),5U); TS_ASSERT_EQUALS(view.walk,5U);
		spawn.setting=4; TS_ASSERT(zombiePresentation(20,spawn,view)); TS_ASSERT_EQUALS(view.initialController,8U); TS_ASSERT_EQUALS(view.initialMotion,0U);
		view.model="preserved";spawn.type=2;TS_ASSERT(!zombiePresentation(20,spawn,view)); TS_ASSERT_EQUALS(view.model,"preserved");spawn.type=0;
		spawn.setting=0; spawn.flags=0x2000; TS_ASSERT(zombiePresentation(20,spawn,view)); TS_ASSERT(view.frozen); TS_ASSERT_EQUALS(view.initialMotion,10U); TS_ASSERT_EQUALS(view.initialController,7U);
	}
	void testCrimsonPresentationUsesVariantMeshAuthoredPartsAndDormantFrame() {
		using namespace Reevengi::HD; EnemySpawn spawn; spawn.type=0; spawn.setting=15; spawn.flags=0x2000;
		ZombiePresentation view; TS_ASSERT(zombiePresentation(20,spawn,view));
		TS_ASSERT_EQUALS(view.archive,"em10"); TS_ASSERT_EQUALS(view.model,"em50");
		TS_ASSERT_EQUALS(view.initialMotion,10U); TS_ASSERT(view.frozen); TS_ASSERT_EQUALS(view.idle,111U);
		TS_ASSERT_EQUALS(view.initialController,7U);
		TS_ASSERT_DELTA(view.scale,1.05f,0.00001f);
		TS_ASSERT_EQUALS(view.groups.size(),5U);
		const uint expected[]={1,10,25,35,41}; for (uint i=0;i<5;++i) TS_ASSERT_EQUALS(view.groups[i],expected[i]);
		spawn.setting=10; spawn.flags=0; TS_ASSERT(zombiePresentation(20,spawn,view));
		TS_ASSERT_EQUALS(view.initialMotion,111U); TS_ASSERT(!view.frozen); TS_ASSERT_EQUALS(view.walk,112U);
		TS_ASSERT_EQUALS(view.initialController,0U);
		spawn.flags=0x800; TS_ASSERT(zombiePresentation(20,spawn,view)); TS_ASSERT_EQUALS(view.walk,114U);
	}
	void testRevivedCrimsonRetainsOriginalBodyArchiveAndVisibilityMask() {
		using namespace Reevengi::HD;
		const uint types[]={0,1,2,5};
		const char *archives[]={"em10","em11","em12","em15"}, *models[]={"em50","em51","em52","em55"};
		const uint counts[]={5,5,6,9};
		const uint groups[][9]={{1,10,25,35,41},{1,21,25,35,41},{1,10,25,35,40,41},{1,10,21,25,30,31,35,40,41}};
		for(uint family:{20U,32U})for(uint variant=0;variant<4;++variant){
			if((family==20 && types[variant]==5) || (family==32 && types[variant]==2))continue;
			for(uint setting:{10U,13U,15U})for(uint dormant=0;dormant<2;++dormant){
				EnemySpawn spawn;spawn.type=types[variant];spawn.setting=setting;spawn.flags=0x800 | (dormant ? 0x2000:0);
				ZombiePresentation view;TS_ASSERT(zombiePresentation(family,spawn,view));
				TS_ASSERT_EQUALS(view.archive,archives[variant]);TS_ASSERT_EQUALS(view.model,models[variant]);TS_ASSERT(crimsonZombieModel(view.model));
				TS_ASSERT_EQUALS(view.groups.size(),counts[variant]);for(uint i=0;i<view.groups.size() && i<counts[variant];++i)TS_ASSERT_EQUALS(view.groups[i],groups[variant][i]);
				TS_ASSERT_EQUALS(view.idle,111U);TS_ASSERT_EQUALS(view.walk,114U);TS_ASSERT_EQUALS(view.frozen,bool(dormant));
				TS_ASSERT_EQUALS(view.initialMotion,dormant ? 10U:111U);TS_ASSERT_EQUALS(view.initialController,dormant ? 7U:setting==10 ? 0U:2U);
			}
		}
		TS_ASSERT(crimsonZombieModel("em1b"));TS_ASSERT(!crimsonZombieModel("em53"));TS_ASSERT(!crimsonZombieModel("em11"));
		EnemySpawn spawn;spawn.setting=10;spawn.type=5;ZombiePresentation preserved;preserved.model="preserved";
		TS_ASSERT(!zombiePresentation(20,spawn,preserved));TS_ASSERT_EQUALS(preserved.model,"preserved");
		spawn.type=2;TS_ASSERT(!zombiePresentation(32,spawn,preserved));TS_ASSERT_EQUALS(preserved.model,"preserved");
	}
	void testHallwayEntryRetainsVariantAndScriptControllerInsteadOfIdlePursuit(){
		using namespace Reevengi::HD;EnemySpawn spawn;spawn.type=1;spawn.setting=4;ZombiePresentation view;
		TS_ASSERT(zombiePresentation(32,spawn,view));TS_ASSERT_EQUALS(view.model,"em11");TS_ASSERT_EQUALS(view.initialController,8U);TS_ASSERT_EQUALS(view.initialMotion,0U);
		spawn.flags=0x2000;TS_ASSERT(!zombiePresentation(32,spawn,view));
	}
	void testUnimplementedEnemyControllersDoNotSilentlyBecomeStandingZombies() {
		using namespace Reevengi::HD; EnemySpawn spawn; spawn.type=0; spawn.setting=12;
		ZombiePresentation view; view.model="preserved";
		TS_ASSERT(!zombiePresentation(32,spawn,view)); TS_ASSERT_EQUALS(view.model,"preserved");
		spawn.type=5; TS_ASSERT(!zombiePresentation(20,spawn,view)); TS_ASSERT_EQUALS(view.model,"preserved");
		spawn.type=0; spawn.setting=5; TS_ASSERT(!zombiePresentation(20,spawn,view)); TS_ASSERT_EQUALS(view.model,"preserved");
	}
	void testPatternsKeepResourceIdsSeparateFromActorTypesAndSignedNumbers() {
		using namespace Reevengi::HD; EnemySpawns set; Common::String error;
		TS_ASSERT(decodeEnemySpawns(fixture(),set,error)); TS_ASSERT(error.empty());
		TS_ASSERT_EQUALS(set.patterns.size(),1U); TS_ASSERT_EQUALS(set.spawns.size(),1U); TS_ASSERT_EQUALS(set.areas.size(),1U);
		TS_ASSERT_EQUALS(set.patterns[0].resources[0],20); TS_ASSERT_EQUALS(set.patterns[0].resources[1],255);
		TS_ASSERT_EQUALS(set.patterns[0].resourceCount,4U); TS_ASSERT_EQUALS(set.patterns[0].count,1U);
		TS_ASSERT_EQUALS(set.spawns[0].type,5U); TS_ASSERT_EQUALS(set.spawns[0].number,-1); TS_ASSERT_EQUALS(set.spawns[0].setting,3U);
		TS_ASSERT_EQUALS(set.spawns[0].flags,0x80000000U); TS_ASSERT_EQUALS(set.spawns[0].hpSetting,2U);
		TS_ASSERT_DELTA(set.spawns[0].position.x(),-40,0.001); TS_ASSERT_DELTA(set.spawns[0].angles.y(),-2.5f,0.001);
		TS_ASSERT_EQUALS(set.areas[0].floor,-2); TS_ASSERT_EQUALS(set.areas[0].height,3U); TS_ASSERT_EQUALS(set.areas[0].flags,0x12345678U);
	}
	void testMalformedEnemyRangesAndFloatsDoNotPublishPartialState() {
		using namespace Reevengi::HD;
		for (uint mode=0;mode<11;++mode) {
			Common::Array<byte> bytes=fixture();
			if (mode==0) WRITE_LE_UINT16(bytes.data()+_first,1);
			if (mode==1) WRITE_LE_UINT16(bytes.data()+_count,65535);
			if (mode==2) bytes[_index]=4;
			if (mode==3) WRITE_LE_UINT16(bytes.data()+_areaCount,2);
			if (mode==4) WRITE_LE_UINT32(bytes.data()+_position,0x7fc00000);
			if (mode==5) WRITE_LE_UINT32(bytes.data()+_point,0x7f800000);
			if (mode==6) WRITE_LE_UINT32(bytes.data()+_magic,0);
			if (mode==7) WRITE_LE_UINT32(bytes.data()+_version,1);
			if (mode==8) WRITE_LE_UINT16(bytes.data()+_patterns,2);
			if (mode==9) bytes.remove_at(bytes.size()-1);
			if (mode==10) WRITE_LE_UINT32(bytes.data()+_ids-4,5);
			EnemySpawns set; set.patterns.resize(1); set.patterns[0].resources[0]=99; Common::String error;
			TS_ASSERT(!decodeEnemySpawns(bytes,set,error)); TS_ASSERT(!error.empty());
			TS_ASSERT_EQUALS(set.patterns.size(),1U); TS_ASSERT_EQUALS(set.patterns[0].resources[0],99); TS_ASSERT(set.spawns.empty());
		}
	}
	void testEnemyAssetLoaderRejectsPathsAndAbsentDataWithoutMutation() {
		using namespace Reevengi::HD;
		Common::Array<byte> bytes; Common::MemoryReadStream stream(nullptr,0); ArcIndex archive; Common::String error;
		EnemyModel model; model.name="unchanged";
		TS_ASSERT(!loadEnemyModel(stream,archive,"../../em00",model,error)); TS_ASSERT_EQUALS(model.name,"unchanged");
		TS_ASSERT(!loadEnemyModel(stream,archive,"em00",model,error)); TS_ASSERT_EQUALS(model.name,"unchanged");
	}

 void testZombieFootstepsUseSourceMarkersIncludingWrapWithoutRepeating(){
  using namespace Reevengi::HD;EnemyModel m;m.name="em10";m.motions.resize(1);m.motions[0].frames=100;m.motions[0].loopFrame=0;m.signals.resize(1);
  for(uint frame:{13U,42U}){EnemyModel::Signal s;s.frame=frame;s.sound=frame==13 ? 1 : 2;m.signals[0].push_back(s);}
  EnemyActor a,b;a.health=b.health=100;a.frame=12;b.frame=15;Common::Array<uint> cues;
  TS_ASSERT(zombieFootstepCues(m,a,b,100,cues));TS_ASSERT_EQUALS(cues.size(),1U);TS_ASSERT_EQUALS(cues[0],0U);
  a=b;TS_ASSERT(zombieFootstepCues(m,a,b,100,cues));TS_ASSERT(cues.empty());a.frame=40;b.frame=43;zombieFootstepCues(m,a,b,100,cues);TS_ASSERT_EQUALS(cues[0],1U);
  a.frame=98;b.frame=14;zombieFootstepCues(m,a,b,100,cues);TS_ASSERT_EQUALS(cues.size(),1U);TS_ASSERT_EQUALS(cues[0],0U);
  m.name="em50";zombieFootstepCues(m,a,b,100,cues);TS_ASSERT_EQUALS(cues[0],0x80U);
  b.health=0;zombieFootstepCues(m,a,b,100,cues);TS_ASSERT(cues.empty());b.health=100;b.frozen=true;zombieFootstepCues(m,a,b,100,cues);TS_ASSERT(cues.empty());b.frozen=false;zombieFootstepCues(m,a,b,0,cues);TS_ASSERT(cues.empty());
 }
};
