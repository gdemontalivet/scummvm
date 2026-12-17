#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/saveio.h"
#include "common/memstream.h"
#include "common/crc.h"
#include "common/endian.h"

class HDSaveIOTestSuite : public CxxTest::TestSuite {
	class FaultStream : public Common::WriteStream {
		Common::Array<byte> &_bytes;
		uint _fault;
		bool _failed = false;
	public:
		FaultStream(Common::Array<byte> &bytes, uint fault) : _bytes(bytes), _fault(fault) { _bytes.clear(); }
		bool err() const override { return _failed; }
		int64 pos() const override { return _bytes.size(); }
		void clearErr() override { _failed = false; }
		uint32 write(const void *data, uint32 size) override {
			const byte *p = static_cast<const byte *>(data);
			const uint count = _fault == 2 ? size/2 : size;
			for (uint i = 0; i < count; ++i) _bytes.push_back(p[i]);
			_failed = _fault == 2; return count;
		}
		bool flush() override {
			if (_fault == 3) _failed = true;
			if (_fault == 4 && !_bytes.empty()) _bytes[0] ^= 1;
			if (_fault == 5 && _bytes.size() == Reevengi::HD::kProgressSaveSize) {
				WRITE_LE_FLOAT32(_bytes.data()+24,12345);
				const Common::CRC32 crc; WRITE_LE_UINT32(_bytes.data()+_bytes.size()-4,crc.crcFast(_bytes.data(),_bytes.size()-4));
			}
			return !_failed;
		}
	};
	class Manager : public Common::SaveFileManager {
		int index(const Common::String &name) const { return name == "probe-a.sav" ? 0 : name == "probe-b.sav" ? 1 : -1; }
	public:
		Common::Array<byte> bytes[2];
		uint fault = 0;
		Common::OutSaveFile *openForSaving(const Common::String &name, bool compress = true) override {
			const int i = index(name); if (i < 0 || fault == 1) return nullptr;
			return new Common::OutSaveFile(new FaultStream(bytes[i],fault));
		}
		Common::InSaveFile *openForLoading(const Common::String &name) override {
			const int i = index(name); return i < 0 || bytes[i].empty() ? nullptr : new Common::MemoryReadStream(bytes[i].data(),bytes[i].size());
		}
		Common::InSaveFile *openRawFile(const Common::String &name) override { return openForLoading(name); }
		bool removeSavefile(const Common::String &name) override { const int i = index(name); if (i < 0) return false; bytes[i].clear(); return true; }
		Common::StringArray listSavefiles(const Common::String &pattern) override { return Common::StringArray(); }
		void updateSavefilesList(Common::StringArray &locked) override {}
		bool exists(const Common::String &name) override { const int i = index(name); return i >= 0 && !bytes[i].empty(); }
	};
public:
	void testIntermediateNativeSaveVersionsLoadWithLegacySupplyLayout() {
		using namespace Reevengi::HD;
		const uint versions[][2]={{10,2592},{11,2620},{12,2624},{13,2652}};
		for(const auto &version:versions){Manager manager;ProgressState state;state.startChris();state.sequence=7;state.inventory.add(17,15,255);state.campaign.set(3,71);Common::String error;
			TS_ASSERT(encodeProgress(state,manager.bytes[0],error));auto &bytes=manager.bytes[0];bytes.resize(version[1]);WRITE_LE_UINT16(bytes.data()+4,version[0]);WRITE_LE_UINT16(bytes.data()+6,bytes.size());const Common::CRC32 crc;WRITE_LE_UINT32(bytes.data()+bytes.size()-4,crc.crcFast(bytes.data(),bytes.size()-4));
			ProgressState loaded;loaded.supplyDifficulty=2;TS_ASSERT(loadProgressPair(manager,"probe",loaded));TS_ASSERT_EQUALS(loaded.sequence,7U);TS_ASSERT_EQUALS(loaded.supplyDifficulty,0U);TS_ASSERT_EQUALS(loaded.inventory.count(17),15U);TS_ASSERT(loaded.campaign.get(3,71));
			loaded.supplyDifficulty=2;ProgressState saved;TS_ASSERT(writeProgressPair(manager,"probe",loaded,saved,error));TS_ASSERT(loadProgressPair(manager,"probe",loaded));TS_ASSERT_EQUALS(loaded.supplyDifficulty,2U);TS_ASSERT_EQUALS(loaded.sequence,8U);
		}
	}
	void testFailedPostKillSavePreservesTheEarlierAliveGeneration() {
		using namespace Reevengi::HD;
		for (uint fault=1;fault<=5;++fault) {
			Manager manager; ProgressState alive; alive.startChris(); ProgressState saved, loaded; Common::String error;
			TS_ASSERT(writeProgressPair(manager,"probe",alive,saved,error));
			ProgressState dead=saved; dead.campaign.set(2,175); manager.fault=fault;
			TS_ASSERT(!writeProgressPair(manager,"probe",dead,saved,error));
			TS_ASSERT(loadProgressPair(manager,"probe",loaded)); TS_ASSERT(!loaded.campaign.get(2,175)); TS_ASSERT_EQUALS(loaded.sequence,1U);
			manager.fault=0; TS_ASSERT(writeProgressPair(manager,"probe",dead,saved,error));
			TS_ASSERT(loadProgressPair(manager,"probe",loaded)); TS_ASSERT(loaded.campaign.get(2,175)); TS_ASSERT_EQUALS(loaded.sequence,2U);
		}
	}
	void testVerifiedSavePublishesFullStateAndAlternatesGenerations() {
		using namespace Reevengi::HD;
		Manager manager; ProgressState live; live.startChris(); live.inventory.add(68,3,999);
		ProgressState prepared = live, saved; Common::String error;
		TS_ASSERT(prepared.useInkRibbon()); TS_ASSERT(writeProgressPair(manager,"probe",prepared,saved,error));
		TS_ASSERT_EQUALS(live.inventory.count(68),3U); TS_ASSERT_EQUALS(live.saveCount,0U);
		TS_ASSERT_EQUALS(saved.inventory.count(68),2U); TS_ASSERT_EQUALS(saved.saveCount,1U); TS_ASSERT_EQUALS(saved.sequence,1U);
		live = saved; TS_ASSERT(live.useInkRibbon()); TS_ASSERT(writeProgressPair(manager,"probe",live,saved,error));
		TS_ASSERT_EQUALS(saved.sequence,2U); TS_ASSERT_EQUALS(saved.saveCount,2U); TS_ASSERT_EQUALS(saved.inventory.count(68),1U);
		TS_ASSERT(!manager.bytes[0].empty()); TS_ASSERT(!manager.bytes[1].empty());
		ProgressState restored; TS_ASSERT(loadProgressPair(manager,"probe",restored)); TS_ASSERT_EQUALS(restored.sequence,2U);
		manager.bytes[1][0] ^= 1; TS_ASSERT(loadProgressPair(manager,"probe",restored));
		TS_ASSERT_EQUALS(restored.sequence,1U); TS_ASSERT_EQUALS(restored.inventory.count(68),2U);
	}
	void testOpenWriteFlushCorruptionAndWrongReadbackCannotCommitRibbonUse() {
		using namespace Reevengi::HD;
		for (uint fault = 1; fault <= 5; ++fault) {
			Manager manager; ProgressState live; live.startChris(); live.inventory.add(68,3,999);
			ProgressState saved; Common::String error; TS_ASSERT(writeProgressPair(manager,"probe",live,saved,error));
			const Common::Array<byte> previous = manager.bytes[0];
			ProgressState prepared = live; TS_ASSERT(prepared.useInkRibbon()); manager.fault = fault;
			saved.sequence = 99;
			TS_ASSERT(!writeProgressPair(manager,"probe",prepared,saved,error)); TS_ASSERT(!error.empty());
			TS_ASSERT_EQUALS(saved.sequence,99U); TS_ASSERT_EQUALS(live.inventory.count(68),3U); TS_ASSERT_EQUALS(live.saveCount,0U);
			TS_ASSERT_EQUALS(manager.bytes[0].size(),previous.size());
			TS_ASSERT_SAME_DATA(manager.bytes[0].data(),previous.data(),previous.size());
			ProgressState restored; TS_ASSERT(loadProgressPair(manager,"probe",restored));
			TS_ASSERT_EQUALS(restored.sequence,1U); TS_ASSERT_EQUALS(restored.inventory.count(68),3U); TS_ASSERT_EQUALS(restored.saveCount,0U);
		}
	}
};
