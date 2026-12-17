#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/camera.h"
#include "engines/reevengi/hd/render.h"

class HDCameraTestSuite : public CxxTest::TestSuite {
public:
 void testScriptedSourceScrollUsesTheSameCropUnitsAndPreservesFullFrameMode(){
  using namespace Reevengi::HD;WidescreenPan pan(600, 450);
  TS_ASSERT(pan.sourceOffset(90,true));TS_ASSERT_EQUALS(pan.top(),75U);
  TS_ASSERT(pan.sourceOffset(72,true));TS_ASSERT_EQUALS(pan.top(),60U);
  TS_ASSERT(!pan.sourceOffset(72,true));TS_ASSERT(pan.sourceOffset(72,false));TS_ASSERT_EQUALS(pan.top(),0U);
  TS_ASSERT(!pan.sourceOffset(10001,true));TS_ASSERT_EQUALS(pan.top(),0U);
  WidescreenPan hdPan;
  TS_ASSERT(hdPan.sourceOffset(90,true));TS_ASSERT_EQUALS(hdPan.top(),180U);
  TS_ASSERT(hdPan.sourceOffset(72,true));TS_ASSERT_EQUALS(hdPan.top(),144U);
  TS_ASSERT(!hdPan.sourceOffset(72,true));TS_ASSERT(hdPan.sourceOffset(72,false));TS_ASSERT_EQUALS(hdPan.top(),0U);
  TS_ASSERT(!hdPan.sourceOffset(10001,true));TS_ASSERT_EQUALS(hdPan.top(),0U);
 }

 void testPresentationAlignmentKeepsDepthAtBothTargetSizesAndRejectsInvalidInput(){
  using namespace Reevengi::HD;RoomCamera camera={};camera.position[0]=10;camera.position[1]=20;camera.target[2]=100;camera.fovY=50;camera.roll=23;
  for(uint size:{100U,200U}){RoomProjection projection(camera,size,size);const Math::Vector3d origin(5,8,90);Math::Vector3d offset;ProjectedPoint before,after;
   TS_ASSERT(projection.project(origin,before));TS_ASSERT(projection.alignScreenPoint(origin,size*.3f,size*.7f,offset));TS_ASSERT(projection.project(origin+offset,after));
   TS_ASSERT_DELTA(after.x,size*.3f,.0001f);TS_ASSERT_DELTA(after.y,size*.7f,.0001f);TS_ASSERT_DELTA(after.z,before.z,.0001f);
   offset=Math::Vector3d(4,5,6);TS_ASSERT(!projection.alignScreenPoint(Math::Vector3d(10,20,0),20,20,offset));TS_ASSERT_EQUALS(offset,Math::Vector3d(4,5,6));
  }
 }
private:
	Common::Array<byte> fixture() {
		// A reflected XFS array containing one invented camera.
		Common::Array<byte> data;
		data.resize(192);
		memset(data.data(), 0, data.size());
		memcpy(data.data(), "XFS", 3);
		WRITE_LE_UINT16(data.data() + 4, 15);
		WRITE_LE_UINT16(data.data() + 6, 1);
		WRITE_LE_UINT32(data.data() + 8, 2);
		WRITE_LE_UINT32(data.data() + 16, 2);
		WRITE_LE_UINT32(data.data() + 24, 8);
		WRITE_LE_UINT32(data.data() + 28, 64);
		WRITE_LE_UINT32(data.data() + 36, 2);
		WRITE_LE_UINT32(data.data() + 92, 4);
		const char *const names[] = { "mAutoDelete", "mpArray", "mCameraPos", "mTargetPos", "mRoll", "mFovy" };
		const uint16 types[] = { 3, 0xa002, 20, 20, 12, 12 };
		const uint16 sizes[] = { 1, 4, 16, 16, 4, 4 };
		for (uint i = 0; i < 6; ++i) {
			const uint field = i < 2 ? 40 + i * 24 : 96 + (i - 2) * 24;
			const uint offset = data.size();
			data.resize(offset + strlen(names[i]) + 1);
			memcpy(data.data() + offset, names[i], strlen(names[i]) + 1);
			WRITE_LE_UINT32(data.data() + field, offset - 24);
			WRITE_LE_UINT16(data.data() + field + 4, types[i]);
			WRITE_LE_UINT16(data.data() + field + 6, sizes[i]);
		}
		const uint root = data.size();
		data.resize(root + 81);
		memset(data.data() + root, 0, 81);
		WRITE_LE_UINT32(data.data() + 20, root - 24);
		WRITE_LE_UINT16(data.data() + root, 1);
		WRITE_LE_UINT32(data.data() + root + 4, 77);
		WRITE_LE_UINT32(data.data() + root + 8, 1);
		data[root + 12] = 1;
		WRITE_LE_UINT32(data.data() + root + 13, 1);
		WRITE_LE_UINT16(data.data() + root + 17, 3);
		WRITE_LE_UINT16(data.data() + root + 19, 1);
		WRITE_LE_UINT32(data.data() + root + 21, 60);
		uint pos = root + 25;
		const uint widths[] = { 4, 4, 1, 1 };
		const float values[] = { 1, 2, 3, 0, 4, 5, 6, 0, 0, 55 };
		uint value = 0;
		for (uint field = 0; field < 4; ++field) {
			WRITE_LE_UINT32(data.data() + pos, 1);
			pos += 4;
			for (uint i = 0; i < widths[field]; ++i, pos += 4)
				WRITE_LE_FLOAT32(data.data() + pos, values[value++]);
		}
		return data;
	}

public:
	void testOriginalCutScreenLayoutAndDisabledScroll() {
		using namespace Reevengi::HD;
		Common::Array<byte> d; d.resize(44); memset(d.data(),0,44);
		WRITE_LE_UINT32(d.data(),1); WRITE_LE_UINT32(d.data()+24,3);
		WRITE_LE_UINT32(d.data()+28,1); WRITE_LE_FLOAT32(d.data()+32,110);
		WRITE_LE_FLOAT32(d.data()+36,0.05f); WRITE_LE_FLOAT32(d.data()+40,0.2f);
		CutScreenParams p; Common::String error;
		TS_ASSERT(decodeCutScreenParams(d,p,error)); TS_ASSERT(error.empty());
		TS_ASSERT_EQUALS(p.layers,3U); TS_ASSERT(p.playerScroll);
		TS_ASSERT_EQUALS(p.offsetY,110); TS_ASSERT_DELTA(p.scrollRange,0.05f,0.00001f); TS_ASSERT_DELTA(p.rangeOffset,0.2f,0.00001f);
		WRITE_LE_UINT32(d.data()+28,0);
		TS_ASSERT(decodeCutScreenParams(d,p,error)); TS_ASSERT(!p.playerScroll); TS_ASSERT_EQUALS(p.layers,3U);
	}
	void testRealtimeCutRetainsMirrorMetadataAndRejectsOtherScreenEffects() {
		using namespace Reevengi::HD; Common::Array<byte> d; d.resize(44); memset(d.data(),0,44);
		WRITE_LE_UINT32(d.data(),1); WRITE_LE_FLOAT32(d.data()+32,90); WRITE_LE_FLOAT32(d.data()+36,0.3f);
		CutScreenParams p; Common::String error; TS_ASSERT(decodeCutScreenParams(d,p,error)); TS_ASSERT_EQUALS(p.layers,0U);
		for (uint field=4;field<=20;field+=4) {
			WRITE_LE_UINT32(d.data()+field,1);
			if(field==16){TS_ASSERT(decodeCutScreenParams(d,p,error));TS_ASSERT(p.mirrorModel);TS_ASSERT_EQUALS(p.layers,0U);}
			else TS_ASSERT(!decodeCutScreenParams(d,p,error));
			WRITE_LE_UINT32(d.data()+field,0);
		}
	}
 void testInstalledAnimatedBackgroundImageCountsRetainOriginalFields() {
  using namespace Reevengi::HD;
  for(uint layers:{14U,15U,30U}){
   Common::Array<byte> data;data.resize(44);memset(data.data(),0,data.size());
   WRITE_LE_UINT32(data.data(),1);WRITE_LE_UINT32(data.data()+8,1);WRITE_LE_UINT32(data.data()+12,1);WRITE_LE_UINT32(data.data()+16,1);
   WRITE_LE_UINT32(data.data()+24,layers);WRITE_LE_UINT32(data.data()+28,1);WRITE_LE_FLOAT32(data.data()+32,90);WRITE_LE_FLOAT32(data.data()+36,.01f);
   CutScreenParams p;Common::String error;TS_ASSERT(decodeCutScreenParams(data,p,error));TS_ASSERT_EQUALS(p.layers,layers);TS_ASSERT(p.mirrorModel&&p.playerScroll);TS_ASSERT_EQUALS(p.offsetY,90.f);
  }
 }
	void testInvalidCutScreenRecordsFailWithoutPublishingFields() {
		using namespace Reevengi::HD;
		for (uint mode = 0; mode < 11; ++mode) {
			Common::Array<byte> d; d.resize(44); memset(d.data(),0,44);
			WRITE_LE_UINT32(d.data(),1); WRITE_LE_UINT32(d.data()+24,2); WRITE_LE_FLOAT32(d.data()+36,0.3f);
			switch (mode) {
			case 0: d.resize(43); break;
			case 1: d.push_back(0); break;
			case 2: WRITE_LE_UINT32(d.data(),2); break;
			case 3: WRITE_LE_UINT32(d.data()+8,2); break;
			case 4: WRITE_LE_UINT32(d.data()+24,0); WRITE_LE_UINT32(d.data()+8,1); break;
			case 5: WRITE_LE_UINT32(d.data()+24,33); break;
			case 6: WRITE_LE_UINT32(d.data()+28,2); break;
			case 7: WRITE_LE_UINT32(d.data()+32,0x7fc00000); break;
			case 8: WRITE_LE_FLOAT32(d.data()+36,1); break;
			case 9: WRITE_LE_FLOAT32(d.data()+36,-0.1f); break;
			case 10: WRITE_LE_UINT32(d.data()+40,0x7f800000); break;
			}
			CutScreenParams p; p.layers = 7; Common::String error;
			TS_ASSERT(!decodeCutScreenParams(d,p,error)); TS_ASSERT(!error.empty()); TS_ASSERT_EQUALS(p.layers,1U);
		}
	}
	void testFollowDeadZoneAndRampInOriginalScreenCoordinates() {
		using namespace Reevengi::HD;
		WidescreenPan pan(600, 450);
		const uint centered[] = {210,225,300,375,390};
		for (uint y : centered) { pan.reset(); pan.update(y,0,true); TS_ASSERT_EQUALS(pan.top(),75U); }
		pan.reset(); pan.update(168,0,true); TS_ASSERT_DELTA(pan.offset(),37.5f,0.001f);
		pan.reset(); pan.update(432,0,true); TS_ASSERT_DELTA(pan.offset(),112.5f,0.001f);
		pan.reset(); pan.update(126,0,true); TS_ASSERT_EQUALS(pan.top(),0U);
		pan.reset(); pan.update(474,0,true); TS_ASSERT_EQUALS(pan.top(),150U);

		WidescreenPan hdPan;
		const uint hdCentered[] = {504,540,720,900,936};
		for (uint y : hdCentered) { hdPan.reset(); hdPan.update(y,0,true); TS_ASSERT_EQUALS(hdPan.top(),180U); }
		hdPan.reset(); hdPan.update(403.2f,0,true); TS_ASSERT_DELTA(hdPan.offset(),90.0f,0.01f);
		hdPan.reset(); hdPan.update(1036.8f,0,true); TS_ASSERT_DELTA(hdPan.offset(),270.0f,0.01f);
		hdPan.reset(); hdPan.update(302.4f,0,true); TS_ASSERT_EQUALS(hdPan.top(),0U);
		hdPan.reset(); hdPan.update(1137.6f,0,true); TS_ASSERT_EQUALS(hdPan.top(),360U);
	}
	void testPerViewRangeBiasAndFixedOffset() {
		using namespace Reevengi::HD;
		WidescreenPan pan(600, 450); CutScreenParams p;
		p.scrollRange = 0.2f; p.rangeOffset = 0.36f;
		pan.update(300,0,true,p); TS_ASSERT_DELTA(pan.offset(),37.5f,0.001f);
		p.playerScroll = false; p.offsetY = 60;
		pan.update(0,1000,true,p); TS_ASSERT_EQUALS(pan.top(),50U);
		pan.update(600,1000,true,p); TS_ASSERT_EQUALS(pan.top(),50U);
		pan.update(600,1000,false,p); TS_ASSERT_EQUALS(pan.top(),0U);
		p.offsetY = 180; pan.update(0,0,true,p); TS_ASSERT_EQUALS(pan.top(),150U);

		WidescreenPan hdPan;
		p.offsetY = 90; hdPan.update(0,0,true,p); TS_ASSERT_EQUALS(hdPan.top(),180U);
		p.offsetY = 180; hdPan.update(0,0,true,p); TS_ASSERT_EQUALS(hdPan.top(),360U);
	}
	void testWidescreenPanBoundsAndOriginalMode() {
		Reevengi::HD::WidescreenPan pan(600, 450);
		pan.update(10000,0,true); TS_ASSERT_EQUALS(pan.top(),150U);
		pan.reset(); pan.update(-10000,0,true); TS_ASSERT_EQUALS(pan.top(),0U);
		pan.reset(); pan.update(300,0,true); TS_ASSERT_EQUALS(pan.top(),75U);
		pan.update(10000,1000,false); TS_ASSERT_EQUALS(pan.top(),0U);

		Reevengi::HD::WidescreenPan hdPan;
		hdPan.update(10000,0,true); TS_ASSERT_EQUALS(hdPan.top(),360U);
		hdPan.reset(); hdPan.update(-10000,0,true); TS_ASSERT_EQUALS(hdPan.top(),0U);
		hdPan.reset(); hdPan.update(720,0,true); TS_ASSERT_EQUALS(hdPan.top(),180U);
		hdPan.update(10000,1000,false); TS_ASSERT_EQUALS(hdPan.top(),0U);
	}
	void testSmoothPanMovesBothWaysWithoutOvershoot() {
		Reevengi::HD::WidescreenPan pan(600, 450); pan.update(0,0,true);
		pan.update(600,100,true); TS_ASSERT_LESS_THAN(0U,pan.top()); TS_ASSERT_LESS_THAN(pan.top(),150U);
		const float first = pan.offset(); pan.update(600,100,true); TS_ASSERT_LESS_THAN(first,pan.offset());
		// The intermediate stage retains momentum briefly after reversal.
		const float second = pan.offset(); pan.update(0,500,true); TS_ASSERT_LESS_THAN(pan.offset(),second); TS_ASSERT_LESS_THAN(0.0f,pan.offset());
		const float frozen = pan.offset(); TS_ASSERT(!pan.update(600,0,true)); TS_ASSERT_EQUALS(pan.offset(),frozen);
	}
	void testPanSmoothingUsesElapsedTimeAndResetsAtCuts() {
		Reevengi::HD::WidescreenPan a(600, 450),b(600, 450); a.update(0,0,true); b.update(0,0,true);
		a.update(600,200,true); for (uint i = 0; i < 20; ++i) b.update(600,10,true);
		TS_ASSERT_DELTA(a.offset(),b.offset(),0.0001f);
		a.reset(); a.update(300,0,true); TS_ASSERT_EQUALS(a.top(),75U);
		for (uint i = 0; i < 120; ++i) TS_ASSERT(!a.update(300,16,true));
	}
	void testBothOriginalInterpolationStagesUseTheNewIntermediateValue() {
		Reevengi::HD::WidescreenPan pan(600, 450); pan.update(0,0,true);
		float intermediate = 0, visible = 0;
		// 50 ms is exactly three updates at the native reference cadence.
		for (uint sample = 0; sample < 10; ++sample) {
			for (uint frame = 0; frame < 3; ++frame) {
				intermediate += 0.1f * (150 - intermediate);
				visible += 0.1f * (intermediate - visible);
			}
			pan.update(600,50,true);
			TS_ASSERT_DELTA(pan.offset(),visible,0.0001f);
		}
	}
	void testReversalFixedFramingAndLongPauseKeepBothStagesBounded() {
		using namespace Reevengi::HD;
		WidescreenPan a(600, 450),b(600, 450); a.update(0,0,true); b.update(0,0,true);
		a.update(600,100,true); b.update(600,100,true);
		// A frozen update must not advance the hidden interpolation stage.
		for (uint i = 0; i < 100; ++i) a.update(0,0,true);
		a.update(0,200,true); b.update(0,200,true);
		TS_ASSERT_DELTA(a.offset(),b.offset(),0.0001f);
		for (uint i = 0; i < 1000; ++i) {
			a.update(i % 2 ? 0 : 600,1,true);
			TS_ASSERT_LESS_THAN_EQUALS(0.0f,a.offset()); TS_ASSERT_LESS_THAN_EQUALS(a.offset(),150.0f);
		}
		CutScreenParams fixed; fixed.playerScroll = false; fixed.offsetY = 180;
		a.update(0,1,true,fixed); TS_ASSERT_EQUALS(a.top(),150U);
		a.update(600,1,true); TS_ASSERT_EQUALS(a.top(),150U);
		a.update(0,0xffffffffU,true); TS_ASSERT_EQUALS(a.top(),0U);
	}
	void testInvalidAnchorCannotCorruptPan() {
		Reevengi::HD::WidescreenPan pan(600, 450); pan.update(300,0,true);
		uint32 bits = 0x7fc00000; float nan; memcpy(&nan,&bits,4);
		TS_ASSERT(!pan.update(nan,100,true)); TS_ASSERT_EQUALS(pan.top(),75U);
		TS_ASSERT(!pan.update(1e20f,100,true)); TS_ASSERT_EQUALS(pan.top(),75U);
	}

	void testReflectedCameraArray() {
		const Common::Array<byte> data = fixture();
		Common::Array<Reevengi::HD::RoomCamera> cameras;
		Common::String error;
		TS_ASSERT(Reevengi::HD::decodeCameras(data, cameras, error));
		TS_ASSERT_EQUALS(cameras.size(), 1U);
		TS_ASSERT_EQUALS(cameras[0].position[0], 1.0f);
		TS_ASSERT_EQUALS(cameras[0].position[2], 3.0f);
		TS_ASSERT_EQUALS(cameras[0].target[1], 5.0f);
		TS_ASSERT_EQUALS(cameras[0].fovY, 55.0f);
		TS_ASSERT(error.empty());
	}

	void testInvalidSchemaCountsAndFloats() {
		for (uint mode = 0; mode < 8; ++mode) {
			Common::Array<byte> data = fixture();
			const uint root = 24 + READ_LE_UINT32(data.data() + 20);
			switch (mode) {
			case 0: data.resize(20); break;
			case 1: WRITE_LE_UINT32(data.data() + 24, 0xfffffff0U); break;
			case 2: WRITE_LE_UINT32(data.data() + root + 13, 0xffffffffU); break;
			case 3: WRITE_LE_UINT32(data.data() + 96, 0xfffffff0U); break;
			case 4: WRITE_LE_UINT16(data.data() + 102, 12); break;
			case 5: WRITE_LE_UINT32(data.data() + root + 29, 0x7fc00000); break;
			case 6: WRITE_LE_FLOAT32(data.data() + data.size() - 4, 180); break;
			case 7: data.pop_back(); break;
			}
			Common::Array<Reevengi::HD::RoomCamera> cameras;
			cameras.push_back(Reevengi::HD::RoomCamera());
			Common::String error;
			TS_ASSERT(!Reevengi::HD::decodeCameras(data, cameras, error));
			TS_ASSERT(cameras.empty());
			TS_ASSERT(!error.empty());
		}
	}
};
