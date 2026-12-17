#include <cxxtest/TestSuite.h>
#include "common/crc.h"
#include "common/endian.h"
#include "engines/reevengi/hd/corpsememory.h"
#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/gameplay.h"

class HDCorpseMemoryTestSuite : public CxxTest::TestSuite {
	void checksum(Common::Array<byte> &data) {
		const Common::CRC32 crc;
		WRITE_LE_UINT32(data.data()+data.size()-4,crc.crcFast(data.data(),data.size()-4));
	}
	float floatBits(uint32 bits) { float value; memcpy(&value,&bits,4); return value; }
	void sameRandom(const Reevengi::HD::CampaignRandom &a,const Reevengi::HD::CampaignRandom &b) {
		for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(a.words[i],b.words[i]);
	}
	Reevengi::HD::ProgressState savedCorpses() {
		using namespace Reevengi::HD;
		ProgressState state;state.startJill(kSupplyNormal);state.room=14;state.sequence=71;
		state.corpses.clock=12345.5f;state.corpses.rank=5;
		for(uint id:{0U,18U,1023U}) {
			CorpseMemory record;record.id=id;record.position=Math::Vector3d(-float(id),400,float(id)*2);
			record.yaw=-1.25f;record.subtype=id==18 ? 2:5;record.flags=0x80002001;
			record.deadline=id==18 ? 50000.f:0;
			state.corpses.records.push_back(record);state.campaign.set(2,id);
		}
		state.markZombieHeadDestroyed(0);state.markZombieBurned(1023);return state;
	}
public:
	void testAllOriginalDelayTableCellsUseLowTwoBitsAndThirtyHzMinutes() {
		using namespace Reevengi::HD;
		const uint minutes[6][4]={{5,10,15,5},{10,5,20,30},{10,20,30,60},{35,15,70,80},{45,20,80,100},{100,60,150,90}};
		for(uint rank=0;rank<6;++rank)for(uint column=0;column<4;++column) {
			TS_ASSERT_EQUALS(corpseDelay(rank,column),float(minutes[rank][column]*1800));
			TS_ASSERT_EQUALS(corpseDelay(rank,0xfffffffcU|column),float(minutes[rank][column]*1800));
		}
		TS_ASSERT_EQUALS(corpseDelay(6,2),27000.f);
	}
	void testRestorationRequiresEnabledGateAndDeadlineEqualityIsExpired() {
		using namespace Reevengi::HD;CorpseMemory record;record.deadline=600;
		TS_ASSERT_EQUALS(corpseRestoreKind(record,599.5f,true),0U);
		TS_ASSERT_EQUALS(corpseRestoreKind(record,600,true),1U);
		TS_ASSERT_EQUALS(corpseRestoreKind(record,601,true),1U);
		TS_ASSERT_EQUALS(corpseRestoreKind(record,600,false),0U);
		TS_ASSERT_EQUALS(corpseRestoreKind(record,1000000,false),0U);
		record.deadline=0;
		for(bool enabled:{false,true})for(float clock:{0.f,600.f,1000000.f})TS_ASSERT_EQUALS(corpseRestoreKind(record,clock,enabled),2U);
	}
	void testArmOnceConsumesDelayBeforeOptionalPlacementDrawAndSortsIdentities() {
		using namespace Reevengi::HD;uint placementOutcomes=0;
		for(uint seed=0;seed<32;++seed)for(bool guarded:{false,true}) {
			CorpseManager manager;manager.clock=123;manager.rank=4;CampaignRandom random;random.seed(seed);
			CampaignRandom expected=random;const float deadline=123+corpseDelay(4,expected.next());
			const bool relocated=!guarded && expected.nextByte()%3<2;
			TS_ASSERT(armCorpse(manager,90,Math::Vector3d(1,2,3),.75f,2,0x11,guarded,random));
			sameRandom(random,expected);TS_ASSERT_EQUALS(manager.records.size(),1U);
			const CorpseMemory *record=findCorpse(manager,90);TS_ASSERT(record);if(!record)continue;
			TS_ASSERT_EQUALS(record->deadline,deadline);TS_ASSERT_EQUALS(record->flags,0x8011U|(relocated ? 0x2000U:0));
			TS_ASSERT_EQUALS(record->subtype,2U);TS_ASSERT_EQUALS(record->position.y(),2);TS_ASSERT_EQUALS(record->yaw,.75f);
			if(!guarded)placementOutcomes|=relocated ? 1:2;
			const CampaignRandom before=random;
			TS_ASSERT(!armCorpse(manager,90,Math::Vector3d(8,9,10),1,5,0,true,random));sameRandom(random,before);
			TS_ASSERT_EQUALS(manager.records[0].deadline,deadline);TS_ASSERT_EQUALS(manager.records[0].position.x(),1);
			TS_ASSERT(armCorpse(manager,4,Math::Vector3d(),0,0,0,true,random));
			TS_ASSERT(armCorpse(manager,1023,Math::Vector3d(),0,0,0,true,random));
			TS_ASSERT_EQUALS(manager.records[0].id,4U);TS_ASSERT_EQUALS(manager.records[1].id,90U);TS_ASSERT_EQUALS(manager.records[2].id,1023U);
			TS_ASSERT(validCorpseManager(manager));TS_ASSERT(!findCorpse(manager,89));
		}
		TS_ASSERT_EQUALS(placementOutcomes,3U);
	}
	void testInvalidArmNeverPublishesRandomnessOrPartialRecord() {
		using namespace Reevengi::HD;
		for(uint mode=0;mode<7;++mode) {
			CorpseManager manager;CampaignRandom random,before=random;
			uint id=18,subtype=0;float yaw=0;Math::Vector3d position;
			if(mode==0)id=1024;if(mode==1)subtype=16;if(mode==2)yaw=floatBits(0x7fc00000);
			if(mode==3)position.x()=100001;if(mode==4)position.y()=floatBits(0x7f800000);
			if(mode==5)manager.rank=6;if(mode==6)manager.clock=-1;
			TS_ASSERT(!armCorpse(manager,id,position,yaw,subtype,0,false,random));
			sameRandom(random,before);TS_ASSERT(manager.records.empty());
		}
	}
	void testRefreshPreservesPlacementBitAndDeadlineAndFinishIsPermanent() {
		using namespace Reevengi::HD;CorpseManager manager;CampaignRandom random;
		TS_ASSERT(armCorpse(manager,18,Math::Vector3d(),0,2,0x2000,true,random));
		const float deadline=manager.records[0].deadline;manager.clock=deadline+100;
		refreshCorpse(manager,18,Math::Vector3d(10,20,30),-.5f,0x80000001);
		const CorpseMemory &record=manager.records[0];TS_ASSERT_EQUALS(record.deadline,deadline);
		TS_ASSERT_EQUALS(record.flags,0x80002001U);TS_ASSERT_EQUALS(record.subtype,2U);TS_ASSERT_EQUALS(record.position.z(),30);TS_ASSERT_EQUALS(record.yaw,-.5f);
		refreshCorpse(manager,19,Math::Vector3d(90,90,90),3,0);TS_ASSERT_EQUALS(manager.records.size(),1U);TS_ASSERT_EQUALS(record.position.x(),10);
		finishCorpse(manager,19);TS_ASSERT_EQUALS(record.deadline,deadline);
		finishCorpse(manager,18);finishCorpse(manager,18);TS_ASSERT_EQUALS(record.deadline,0.f);
		TS_ASSERT_EQUALS(corpseRestoreKind(record,manager.clock,true),2U);TS_ASSERT_EQUALS(record.position.y(),20);
		const CampaignRandom before=random;TS_ASSERT(!armCorpse(manager,18,Math::Vector3d(),0,0,0,false,random));sameRandom(random,before);
	}
	void testMilestonesHaveDistinctThresholdsInclusiveUpperBranchAndRankClamps() {
		using namespace Reevengi::HD;
		const uint items[]={29,45,129,47};const float thresholds[]={216000,108000,378000,486000};
		for(uint i=0;i<4;++i)for(uint rank=0;rank<6;++rank)for(uint side=0;side<3;++side) {
			CorpseManager manager;manager.rank=rank;manager.clock=thresholds[i]+float(int(side)-1);
			corpseMilestone(manager,items[i]);
			TS_ASSERT_EQUALS(manager.rank,side ? (rank==5 ? 5:rank+1):(rank ? rank-1:0));TS_ASSERT_EQUALS(manager.clock,thresholds[i]+float(int(side)-1));
		}
		CorpseManager manager;manager.rank=3;manager.clock=1;corpseMilestone(manager,28);TS_ASSERT_EQUALS(manager.rank,3U);
	}
	void testManagerRejectsUnsortedDuplicateAndNonfiniteRecords() {
		using namespace Reevengi::HD;CorpseManager valid;CorpseMemory first;first.id=0;valid.records.push_back(first);first.id=1023;valid.records.push_back(first);
		TS_ASSERT(validCorpseManager(valid));
		for(uint mode=0;mode<10;++mode) {
			auto bad=valid;
			if(mode==0)bad.records[1].id=0;if(mode==1)bad.records[0].id=1023;if(mode==2)bad.records[1].id=1024;
			if(mode==3)bad.records[0].deadline=-1;if(mode==4)bad.records[0].deadline=floatBits(0x7fc00000);
			if(mode==5)bad.records[0].yaw=100001;if(mode==6)bad.records[0].position.z()=-100001;
			if(mode==7)bad.records[0].subtype=16;if(mode==8)bad.clock=floatBits(0x7f800000);if(mode==9)bad.records.resize(1025);
			TS_ASSERT(!validCorpseManager(bad));
		}
	}
	void testCurrentVersionRoundTripPreservesAllCorpseFieldsAndIndependentPermanentBits() {
		using namespace Reevengi::HD;const ProgressState state=savedCorpses();Common::Array<byte> data;Common::String error;
		TS_ASSERT(encodeProgress(state,data,error));TS_ASSERT_EQUALS(READ_LE_UINT16(data.data()+4),uint(kProgressSaveVersion));TS_ASSERT_EQUALS(data.size(),uint(kProgressSaveSize));
		ProgressState loaded;TS_ASSERT(decodeProgress(data,loaded,error));TS_ASSERT_EQUALS(loaded.character,1U);TS_ASSERT_EQUALS(loaded.sequence,71U);
		TS_ASSERT_EQUALS(loaded.corpses.clock,12345.5f);TS_ASSERT_EQUALS(loaded.corpses.rank,5U);TS_ASSERT_EQUALS(loaded.corpses.records.size(),3U);
		for(uint i=0;i<loaded.corpses.records.size() && i<3;++i) {
			const auto &a=state.corpses.records[i],&b=loaded.corpses.records[i];
			TS_ASSERT_EQUALS(a.id,b.id);TS_ASSERT_EQUALS(a.position.x(),b.position.x());TS_ASSERT_EQUALS(a.position.y(),b.position.y());TS_ASSERT_EQUALS(a.position.z(),b.position.z());
			TS_ASSERT_EQUALS(a.yaw,b.yaw);TS_ASSERT_EQUALS(a.subtype,b.subtype);TS_ASSERT_EQUALS(a.flags,b.flags);TS_ASSERT_EQUALS(a.deadline,b.deadline);
		}
		TS_ASSERT(loaded.zombieHeadDestroyed(0));TS_ASSERT(!loaded.zombieBurned(0));TS_ASSERT(loaded.zombieBurned(1023));TS_ASSERT(!loaded.zombieHeadDestroyed(1023));
		Common::Array<byte> rewritten;TS_ASSERT(encodeProgress(loaded,rewritten,error));TS_ASSERT_EQUALS(data.size(),rewritten.size());
		for(uint i=0;i<data.size() && i<rewritten.size();++i)TS_ASSERT_EQUALS(data[i],rewritten[i]);
	}
	void testVersion24MalformedManagerPaddingAndCrcNeverMutateLiveProgress() {
		using namespace Reevengi::HD;Common::Array<byte> valid;Common::String error;TS_ASSERT(encodeProgress(savedCorpses(),valid,error));
		for(uint mode=0;mode<20;++mode) {
			auto bad=valid;const uint row=3080;
			if(mode==0)WRITE_LE_UINT32(bad.data()+3064,0x7fc00000);if(mode==1)WRITE_LE_FLOAT32(bad.data()+3064,-1.f);
			if(mode==2)WRITE_LE_FLOAT32(bad.data()+3064,1.e11f);if(mode==3)WRITE_LE_UINT32(bad.data()+3068,6);
			if(mode==4)WRITE_LE_UINT32(bad.data()+3072,1025);if(mode==5)WRITE_LE_UINT32(bad.data()+3076,1);
			if(mode==6)WRITE_LE_UINT32(bad.data()+row+16,1);if(mode==7)WRITE_LE_UINT32(bad.data()+row,1024);
			if(mode==8)WRITE_LE_UINT32(bad.data()+row+24,16);if(mode==9)WRITE_LE_UINT32(bad.data()+row+4,0x7f800000);
			if(mode==10)WRITE_LE_FLOAT32(bad.data()+row+8,100001);if(mode==11)WRITE_LE_UINT32(bad.data()+row+20,0x7fc00000);
			if(mode==12)WRITE_LE_FLOAT32(bad.data()+row+20,-100001);if(mode==13)WRITE_LE_UINT32(bad.data()+row+36+32,0x7fc00000);
			if(mode==14)WRITE_LE_FLOAT32(bad.data()+row+36+32,-1);if(mode==15)WRITE_LE_FLOAT32(bad.data()+row+36+32,1.e11f);
			if(mode==16)WRITE_LE_UINT32(bad.data()+row+36,0);if(mode==17)bad[row+3*36]=1;
			if(mode==18)WRITE_LE_FLOAT32(bad.data()+row+32,1); // Destroyed head cannot retain an armed deadline.
			if(mode!=19)checksum(bad);else bad[row+36+28]^=1;
			ProgressState live=savedCorpses();live.room=99;live.corpses.clock=777;
			TS_ASSERT(!decodeProgress(bad,live,error));TS_ASSERT_EQUALS(live.room,99U);TS_ASSERT_EQUALS(live.corpses.clock,777.f);TS_ASSERT_EQUALS(live.corpses.records.size(),3U);
		}
	}
	void testMaximumManagerOccupiesTheFinalSaveRowWithoutTruncation() {
		using namespace Reevengi::HD;ProgressState state;state.startChris();state.corpses.clock=1.e10f;state.corpses.rank=0;
		for(uint id=0;id<1024;++id) {
			CorpseMemory record;record.id=id;record.position=Math::Vector3d(-100000,100000,float(id));
			record.yaw=-100000;record.subtype=15;record.flags=0xffffffff;state.corpses.records.push_back(record);state.campaign.set(2,id);
		}
		TS_ASSERT(validCorpseManager(state.corpses));Common::Array<byte> data;Common::String error;
		TS_ASSERT(encodeProgress(state,data,error));TS_ASSERT_EQUALS(READ_LE_UINT32(data.data()+3072),1024U);
		TS_ASSERT_EQUALS(READ_LE_UINT32(data.data()+3080+1023*36),1023U);
		ProgressState loaded;TS_ASSERT(decodeProgress(data,loaded,error));TS_ASSERT_EQUALS(loaded.corpses.records.size(),1024U);
		if(loaded.corpses.records.size()!=1024)return;
		TS_ASSERT_EQUALS(loaded.corpses.clock,1.e10f);TS_ASSERT_EQUALS(loaded.corpses.records[1023].position.z(),1023);
		TS_ASSERT_EQUALS(loaded.corpses.records[1023].subtype,15U);TS_ASSERT_EQUALS(loaded.corpses.records[1023].flags,0xffffffffU);
	}
	void testVersion23MigrationKeepsBurnedBitsButStartsNoInventedCorpseDeadlines() {
		using namespace Reevengi::HD;Common::Array<byte> data;Common::String error;TS_ASSERT(encodeProgress(savedCorpses(),data,error));
		data.resize(3068);WRITE_LE_UINT16(data.data()+4,23);WRITE_LE_UINT16(data.data()+6,3068);checksum(data);
		ProgressState loaded=savedCorpses();TS_ASSERT(decodeProgress(data,loaded,error));
		TS_ASSERT(loaded.zombieBurned(1023));TS_ASSERT(loaded.zombieHeadDestroyed(0));TS_ASSERT(loaded.campaign.get(2,18));
		TS_ASSERT_EQUALS(loaded.corpses.clock,0.f);TS_ASSERT_EQUALS(loaded.corpses.rank,3U);TS_ASSERT(loaded.corpses.records.empty());
		TS_ASSERT(encodeProgress(loaded,data,error));TS_ASSERT_EQUALS(data.size(),uint(kProgressSaveSize));
		loaded.startChris();TS_ASSERT(loaded.corpses.records.empty());TS_ASSERT_EQUALS(loaded.corpses.clock,0.f);TS_ASSERT_EQUALS(loaded.corpses.rank,3U);
	}
	void testSaveRejectsCorpseWithoutDefeatAndArmedPermanentCorpse() {
		using namespace Reevengi::HD;Common::Array<byte> data;Common::String error;auto state=savedCorpses();
		state.campaign.set(2,18,false);TS_ASSERT(!encodeProgress(state,data,error));
		state=savedCorpses();state.corpses.records[2].deadline=50000;TS_ASSERT(!encodeProgress(state,data,error));
		state=savedCorpses();state.corpses.records[0].deadline=50000;TS_ASSERT(!encodeProgress(state,data,error));
	}
};
