#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/room.h"

class HDEventMessageTestSuite : public CxxTest::TestSuite {
	Common::Array<byte> _data;
	uint _count=0,_version=0,_force=0,_type=0;
	void word(uint64 value,uint size=4) { for (uint i=0;i<size;++i) _data.push_back(byte(value>>(i*8))); }
	uint scalar(uint64 value,uint size=4) { word(1); const uint offset=_data.size(); word(value,size); return offset; }
	uint node(uint cls,uint id) { const uint offset=_data.size(); word(cls*2+1,2); word(id,2); word(0); return offset; }
	void end(uint offset) { WRITE_LE_UINT32(_data.data()+offset+4,_data.size()-offset-4); }
	struct Field { const char *name; uint type,size; };
	void schema(uint index,const Field *fields,uint count) {
		WRITE_LE_UINT32(_data.data()+24+index*4,_data.size()-24); word(0); word(count);
		const uint offset=_data.size();
		for (uint i=0;i<count;++i) { word(0); word(fields[i].type,2); word(fields[i].size,2); for (uint j=0;j<4;++j) word(0); }
		if (index==3) _type=offset+4;
		for (uint i=0;i<count;++i) {
			WRITE_LE_UINT32(_data.data()+offset+i*24,_data.size()-24);
			for (uint j=0;j<=strlen(fields[i].name);++j) _data.push_back(fields[i].name[j]);
		}
	}
	Common::Array<byte> fixture(bool empty=false) {
		_data.clear(); _data.resize(40); memset(_data.data(),0,_data.size()); memcpy(_data.data(),"XFS",3);
		WRITE_LE_UINT16(_data.data()+4,15); WRITE_LE_UINT32(_data.data()+8,empty ? 3 : 6); WRITE_LE_UINT32(_data.data()+16,empty ? 3 : 4);
		const Field root[]={{"mQuality",0x9106,4},{"mHeader",1,4},{"mDataList",1,4}};
		const Field header[]={{"mVersion",6,4},{"mDatas",5,2}};
		const Field list[]={{"mAutoDelete",3,1},{"mpArray",0xa002,4}};
		const Field cue[]={{"mOfsFrame",10,4},{"mMessageNo",10,4},{"mCutNo",6,4},{"mIsForce",3,1}};
		schema(0,root,3); schema(1,header,2); schema(2,list,2); if (!empty) schema(3,cue,4);
		WRITE_LE_UINT32(_data.data()+20,_data.size()-24);
		const uint r=node(0,0); scalar(2); word(1); const uint h=node(1,1); _version=scalar(0); _count=scalar(empty ? 0 : 3,2); end(h);
		word(1); const uint l=node(2,2); scalar(1,1); word(empty ? 0 : 3);
		if (!empty) for (uint i=0;i<3;++i) {
			const uint c=node(3,3+i); scalar(i==1 ? uint32(-1) : 70); scalar(i==1 ? uint32(-1) : 4); scalar(i==1 ? 2 : 7);
			_force=scalar(i==2 ? 1 : 0,1); end(c);
		}
		end(l); end(r); return _data;
	}
public:
	void testOriginalMessageClockConsumesOnlyOneDueCueAndRetainsExhaustedState() {
		using namespace Reevengi::HD;
		Common::Array<EventMessageCue> cues; EventMessageCue cue; cue.message=3; cues.push_back(cue); cue.message=4; cue.force=true; cues.push_back(cue);
		EventMessageClock clock; TS_ASSERT(beginEventMessages(cues,clock)); EventMessageAction action;
		TS_ASSERT(advanceEventMessages(cues,40,0,1,clock,action)); TS_ASSERT(action.consumed); TS_ASSERT(!action.requested); TS_ASSERT_EQUALS(action.message,3);
		TS_ASSERT_EQUALS(clock.focus,1U); TS_ASSERT_EQUALS(clock.cutChanges,0U); TS_ASSERT_EQUALS(clock.timer,0);
		TS_ASSERT(advanceEventMessages(cues,40,0,1,clock,action)); TS_ASSERT(action.consumed); TS_ASSERT(action.requested); TS_ASSERT_EQUALS(action.message,4);
		TS_ASSERT_EQUALS(clock.focus,2U); TS_ASSERT(clock.execute);
		TS_ASSERT(advanceEventMessages(cues,99,100,0,clock,action)); TS_ASSERT(!action.consumed); TS_ASSERT(!action.requested); TS_ASSERT_EQUALS(action.message,0);
		TS_ASSERT_EQUALS(clock.focus,2U); TS_ASSERT_EQUALS(clock.previousCut,40U); TS_ASSERT_EQUALS(clock.cutChanges,0U); TS_ASSERT_EQUALS(clock.timer,0); TS_ASSERT(clock.execute);
	}
	void testOriginalMessageClockCountsCutChangesAndResetsBeforeAddingStep() {
		using namespace Reevengi::HD;
		Common::Array<EventMessageCue> cues; EventMessageCue cue; cue.frame=2; cue.message=3; cues.push_back(cue);
		cue.frame=3; cue.message=4; cue.cut=1; cues.push_back(cue); cue.frame=0; cue.message=5; cue.cut=2; cues.push_back(cue);
		EventMessageClock clock; TS_ASSERT(beginEventMessages(cues,clock)); EventMessageAction action;
		TS_ASSERT(advanceEventMessages(cues,40,1,0,clock,action)); TS_ASSERT(!action.consumed); TS_ASSERT_EQUALS(clock.timer,1);
		TS_ASSERT(advanceEventMessages(cues,40,1,0,clock,action)); TS_ASSERT(action.requested); TS_ASSERT_EQUALS(action.message,3);
		TS_ASSERT(advanceEventMessages(cues,40,10,0,clock,action)); TS_ASSERT(!action.consumed); TS_ASSERT_EQUALS(clock.timer,12);
		TS_ASSERT(advanceEventMessages(cues,99,1,0,clock,action)); TS_ASSERT(!action.consumed); TS_ASSERT_EQUALS(clock.timer,1); TS_ASSERT_EQUALS(clock.cutChanges,1U);
		TS_ASSERT(advanceEventMessages(cues,99,2,0,clock,action)); TS_ASSERT(action.requested); TS_ASSERT_EQUALS(action.message,4); TS_ASSERT_EQUALS(clock.timer,3);
		TS_ASSERT(advanceEventMessages(cues,40,0,0,clock,action)); TS_ASSERT(action.requested); TS_ASSERT_EQUALS(action.message,5); TS_ASSERT_EQUALS(clock.cutChanges,2U); TS_ASSERT_EQUALS(clock.timer,0);
	}
	void testMessageModesConsumeEvenWhenForceCannotRequestAndInactiveDoesNotTick() {
		using namespace Reevengi::HD;
		Common::Array<EventMessageCue> cues; EventMessageCue cue; cue.frame=-1; cue.message=-7; cue.force=true; cues.push_back(cue);
		for (uint mode: {0U,1U,2U,0xffffffffU}) {
			EventMessageClock clock; EventMessageAction action;
			TS_ASSERT(advanceEventMessages(cues,3,1,mode,clock,action)); TS_ASSERT(!action.consumed); TS_ASSERT_EQUALS(clock.timer,0); TS_ASSERT_EQUALS(clock.previousCut,0xffffffffU);
			TS_ASSERT(beginEventMessages(cues,clock)); TS_ASSERT(advanceEventMessages(cues,3,0,mode,clock,action));
			TS_ASSERT(action.consumed); TS_ASSERT_EQUALS(action.requested,mode<=1); TS_ASSERT_EQUALS(action.message,-7); TS_ASSERT_EQUALS(clock.focus,1U);
		}
	}
	void testMessageClockInvalidInputAndEmptyBeginPreservePriorState() {
		using namespace Reevengi::HD;
		Common::Array<EventMessageCue> cues; EventMessageClock clock; clock.timer=7; clock.focus=8; clock.previousCut=9; clock.cutChanges=10; clock.execute=true;
		TS_ASSERT(!beginEventMessages(cues,clock)); TS_ASSERT_EQUALS(clock.timer,7); TS_ASSERT_EQUALS(clock.focus,8); TS_ASSERT(clock.execute);
		EventMessageAction action; action.consumed=true; action.requested=true; action.message=11;
		TS_ASSERT(!advanceEventMessages(cues,4,-1,0,clock,action)); TS_ASSERT_EQUALS(clock.timer,7); TS_ASSERT_EQUALS(clock.focus,8); TS_ASSERT_EQUALS(clock.previousCut,9); TS_ASSERT_EQUALS(clock.cutChanges,10);
		TS_ASSERT(action.consumed); TS_ASSERT(action.requested); TS_ASSERT_EQUALS(action.message,11);
	}
	void testEventCuesPreserveAuthoredOrderSignedFieldsDuplicatesAndForce() {
		using namespace Reevengi::HD; Common::Array<EventMessageCue> cues; Common::String error;
		TS_ASSERT(decodeEventMessageCues(fixture(),cues,error)); TS_ASSERT(error.empty()); TS_ASSERT_EQUALS(cues.size(),3U);
		TS_ASSERT_EQUALS(cues[0].frame,70); TS_ASSERT_EQUALS(cues[0].message,4); TS_ASSERT_EQUALS(cues[0].cut,7U); TS_ASSERT(!cues[0].force);
		TS_ASSERT_EQUALS(cues[1].frame,-1); TS_ASSERT_EQUALS(cues[1].message,-1); TS_ASSERT_EQUALS(cues[1].cut,2U); TS_ASSERT(!cues[1].force);
		TS_ASSERT_EQUALS(cues[2].frame,70); TS_ASSERT_EQUALS(cues[2].message,4); TS_ASSERT_EQUALS(cues[2].cut,7U); TS_ASSERT(cues[2].force);
		TS_ASSERT(decodeEventMessageCues(fixture(true),cues,error)); TS_ASSERT(cues.empty());
	}
	void testMalformedCuesPreservePreviouslyLoadedData() {
		using namespace Reevengi::HD; Common::Array<EventMessageCue> cues; EventMessageCue old; old.frame=88; cues.push_back(old); Common::String error;
		for (uint failure=0;failure<5;++failure) {
			Common::Array<byte> data=fixture();
			if (failure==0) WRITE_LE_UINT32(data.data()+_version,1);
			if (failure==1) WRITE_LE_UINT16(data.data()+_count,2);
			if (failure==2) data[_force]=2;
			if (failure==3) WRITE_LE_UINT16(data.data()+_type,6);
			if (failure==4) data.resize(data.size()-1);
			TS_ASSERT(!decodeEventMessageCues(data,cues,error)); TS_ASSERT(!error.empty()); TS_ASSERT_EQUALS(cues.size(),1U); TS_ASSERT_EQUALS(cues[0].frame,88);
		}
	}
};
