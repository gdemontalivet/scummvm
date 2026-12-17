#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/combat.h"
#include "common/endian.h"
#include "common/crc.h"
class HDCombatTestSuite : public CxxTest::TestSuite {
public:
	void testHandContactUsesBothEndpointsStrictCapsuleAndSourceHeightBands() {
		using namespace Reevengi::HD; const Math::Vector3d feet;
		TS_ASSERT_EQUALS(zombieHandContact(Math::Vector3d(0,100,0),Math::Vector3d(0,100,-10),feet,0),3);
		TS_ASSERT_EQUALS(zombieHandContact(Math::Vector3d(0,130,0),Math::Vector3d(0,130,-10),feet,0),1);
		TS_ASSERT_EQUALS(zombieHandContact(Math::Vector3d(0,79,0),Math::Vector3d(0,79,-10),feet,0),5);
		TS_ASSERT_EQUALS(zombieHandContact(Math::Vector3d(0,80,0),Math::Vector3d(0,80,10),feet,0),2);
		TS_ASSERT_EQUALS(zombieHandContact(Math::Vector3d(50,100,0),Math::Vector3d(50,100,0),feet,0),-1);
		TS_ASSERT(zombieHandContact(Math::Vector3d(49.99f,100,0),Math::Vector3d(100,100,0),feet,0)>=0);
		TS_ASSERT(zombieHandContact(Math::Vector3d(100,100,0),Math::Vector3d(0,100,0),feet,0)>=0);
		TS_ASSERT_EQUALS(zombieHandContact(Math::Vector3d(0,220,0),Math::Vector3d(0,220,0),feet,0),-1);
		TS_ASSERT(zombieHandContact(Math::Vector3d(0,219,0),Math::Vector3d(0,219,0),feet,0)>=0);
	}
	void testGrabDamageConsumesTheTwoSourceRandomWordsAndBlocksRepeatedHits() {
		using namespace Reevengi::HD;
		for (uint direction=0;direction<6;++direction) {
			ProgressState progress; PlayerDamageState damage; CampaignRandom random, expected; expected.next(); expected.next();
			TS_ASSERT(applyZombieHandHit(progress,damage,direction,random));
			TS_ASSERT_EQUALS(progress.health,1200U); TS_ASSERT_EQUALS(damage.reaction,int(direction)); TS_ASSERT_EQUALS(damage.invulnerability,10);
			for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],expected.words[w]);
			TS_ASSERT(!applyZombieHandHit(progress,damage,direction,random)); TS_ASSERT_EQUALS(progress.health,1200U);
			damage.reaction=-1; TS_ASSERT(!applyZombieHandHit(progress,damage,direction,random));
			for (uint w=0;w<4;++w) TS_ASSERT_EQUALS(random.words[w],expected.words[w]);
		}
		ProgressState dying; dying.health=200; PlayerDamageState damage; CampaignRandom random;
		TS_ASSERT(applyZombieHandHit(dying,damage,0,random)); TS_ASSERT_EQUALS(dying.health,0U); TS_ASSERT_EQUALS(damage.reaction,6); TS_ASSERT_EQUALS(damageMotion(6),36U);
	}
	void testReactionRootMovementPauseEarlyRecoveryAndDeathHold() {
		using namespace Reevengi::HD; Common::Array<MotionClip> clips; clips.resize(37);
		for (uint m=18;m<=36;++m) {
			clips[m].frames=51; MotionTrack track; track.boneId=255; track.usage=4; MotionKey key; track.keys.push_back(key);
			key.frame=50; key.value=Math::Vector4d(0,0,-100,0); track.keys.push_back(key); clips[m].tracks.push_back(track);
		}
		PlayerDamageState damage; damage.reaction=0; damage.invulnerability=10; Math::Vector3d delta(1,2,3);
		TS_ASSERT(!advanceDamageReaction(damage,clips,0,true,delta)); TS_ASSERT_EQUALS(damage.frame,0); TS_ASSERT_EQUALS(delta.z(),3);
		TS_ASSERT(advanceDamageReaction(damage,clips,100,false,delta)); TS_ASSERT_EQUALS(damage.frame,3); TS_ASSERT_DELTA(delta.z(),-6,0.0001f); TS_ASSERT_EQUALS(damage.invulnerability,7);
		damage.frame=30; TS_ASSERT(advanceDamageReaction(damage,clips,33,true,delta)); TS_ASSERT_EQUALS(damage.reaction,0);
		TS_ASSERT(advanceDamageReaction(damage,clips,33,true,delta)); TS_ASSERT_EQUALS(damage.reaction,-1);
		damage.reaction=6; damage.frame=49; damage.invulnerability=18000;
		TS_ASSERT(advanceDamageReaction(damage,clips,100,true,delta)); TS_ASSERT_EQUALS(damage.reaction,6); TS_ASSERT_EQUALS(damage.frame,50);
	}
	void testHealthRoundTripMigrationAndInvalidValuesAreTransactional() {
		using namespace Reevengi::HD; ProgressState progress; progress.health=600; Common::Array<byte> data; Common::String error;
		TS_ASSERT(encodeProgress(progress,data,error)); TS_ASSERT_EQUALS(data.size(),uint(kProgressSaveSize)); TS_ASSERT_EQUALS(READ_LE_UINT16(data.data()+4),uint(kProgressSaveVersion));
		ProgressState loaded; TS_ASSERT(decodeProgress(data,loaded,error)); TS_ASSERT_EQUALS(loaded.health,600U); TS_ASSERT_EQUALS(loaded.maxHealth,1400U);
		const Common::Array<byte> valid=data; const Common::CRC32 crc;
		WRITE_LE_UINT16(data.data()+2052,1401); WRITE_LE_UINT32(data.data()+data.size()-4,crc.crcFast(data.data(),data.size()-4));
		TS_ASSERT(!decodeProgress(data,loaded,error)); TS_ASSERT_EQUALS(loaded.health,600U);
		data=valid; WRITE_LE_UINT16(data.data()+2054,0); WRITE_LE_UINT32(data.data()+data.size()-4,crc.crcFast(data.data(),data.size()-4));
		TS_ASSERT(!decodeProgress(data,loaded,error)); TS_ASSERT_EQUALS(loaded.health,600U);
		data=valid; data.resize(2056); WRITE_LE_UINT16(data.data()+4,7); WRITE_LE_UINT16(data.data()+6,2056); WRITE_LE_UINT32(data.data()+2052,crc.crcFast(data.data(),2052));
		TS_ASSERT(decodeProgress(data,loaded,error)); TS_ASSERT_EQUALS(loaded.health,1400U);
		progress.health=0; TS_ASSERT(encodeProgress(progress,data,error)); TS_ASSERT(decodeProgress(data,loaded,error)); TS_ASSERT_EQUALS(loaded.health,0U);
	}
};
