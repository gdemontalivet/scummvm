#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/customroom.h"
#include "engines/reevengi/hd/room.h"

class HDCustomRoomTestSuite : public CxxTest::TestSuite {
	Common::Array<byte> fixture() {
		Common::Array<byte> d; d.resize(120+4*12+2*12+800*600*8); memset(d.data(),0,d.size());
		memcpy(d.data(),"ORCR",4); WRITE_LE_UINT32(d.data()+4,1);
		WRITE_LE_UINT32(d.data()+8,800); WRITE_LE_UINT32(d.data()+12,600);
		WRITE_LE_UINT32(d.data()+16,4); WRITE_LE_UINT32(d.data()+20,2);
		// Camera at (0,165,500) looking horizontally at (0,165,0).
		WRITE_LE_FLOAT32(d.data()+28,165); WRITE_LE_FLOAT32(d.data()+32,500);
		WRITE_LE_FLOAT32(d.data()+44,165); WRITE_LE_FLOAT32(d.data()+60,50);
		WRITE_LE_FLOAT32(d.data()+112,0.5f); WRITE_LE_FLOAT32(d.data()+116,200);
		const float v[12] = {-200,0,-200, -200,0,200, 200,0,200, 200,0,-200};
		for (uint i = 0; i < 12; ++i) WRITE_LE_FLOAT32(d.data()+120+i*4,v[i]);
		const uint t[6] = {0,1,2,0,2,3};
		for (uint i = 0; i < 6; ++i) WRITE_LE_UINT32(d.data()+168+i*4,t[i]);
		for (uint i = 0; i < 800*600; ++i) WRITE_LE_FLOAT32(d.data()+192+800*600*4+i*4,0.99f);
		return d;
	}
public:
	void testStudyForegroundSwitchCoversDeskAndDoorLanes() {
		using namespace Reevengi::HD;
		CustomRoom room; room.alternateRgba.push_back(0);
		room.cameraSwitchZ = 205; room.cameraHysteresis = 60;
		room.portal.minX = -165; room.portal.maxX = -125;
		room.portal.minZ = 305; room.portal.maxZ = 325;
		room.portal.file = "entrance-hall.orcr";
		const float lanes[] = {-150, -100, 0, 96};
		for (uint i = 0; i < ARRAYSIZE(lanes); ++i) {
			const float x = lanes[i];
			TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(x,0,204),0),1U);
			TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(x,0,265),1),1U);
			TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(x,0,266),1),0U);
			TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(x,0,250),0),0U);
			TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(x,0,205),0),0U);
			TS_ASSERT(!canUseCustomPortal(room,Math::Vector3d(x,0,277),0));
		}
	}
	void testVersionSixKeepsIndependentDoorsAndRejectsMalformedConnections() {
		using namespace Reevengi::HD;
		const Common::Array<byte> old = fixture(); Common::Array<byte> d;
		d.resize(old.size()+408+800*600*8); memset(d.data(),0,d.size());
		memcpy(d.data(),old.data(),120); WRITE_LE_UINT32(d.data()+4,6);
		memcpy(d.data()+120,"Hall",5); WRITE_LE_UINT32(d.data()+184,1); memcpy(d.data()+188,"study.orcr",11);
		const float primary[9] = {-100,100,-50,50,float(M_PI),0,0,100,0};
		for (uint i = 0; i < 9; ++i) WRITE_LE_FLOAT32(d.data()+252+i*4,primary[i]);
		memcpy(d.data()+288,old.data()+24,40); WRITE_LE_FLOAT32(d.data()+328,110); WRITE_LE_FLOAT32(d.data()+332,20);
		WRITE_LE_UINT32(d.data()+336,0); WRITE_LE_UINT32(d.data()+340,1); WRITE_LE_UINT32(d.data()+360,1);
		memcpy(d.data()+364,"kitchen.orcr",13);
		const float blue[9] = {120,180,-100,100,float(M_PI/2),20,0,100,0};
		for (uint i = 0; i < 9; ++i) WRITE_LE_FLOAT32(d.data()+428+i*4,blue[i]);
		memcpy(d.data()+464,"Enter: kitchen passage",23);
		memcpy(d.data()+528,old.data()+120,old.size()-120);
		memcpy(d.data()+old.size()+408,old.data()+192,800*600*8);
		CustomRoom room; Common::String error; TS_ASSERT(decodeCustomRoom(d,room,error));
		TS_ASSERT_EQUALS(room.extraPortals.size(),1U);
		const CustomPortal *p = usableCustomPortal(room,Math::Vector3d(150,0,0),float(M_PI/2));
		TS_ASSERT(p); if (p) { TS_ASSERT_EQUALS(p->file,"kitchen.orcr"); TS_ASSERT_EQUALS(p->prompt,"Enter: kitchen passage"); }
		TS_ASSERT(!canUseCustomPortal(room,Math::Vector3d(150,0,0),float(-M_PI/2)));
		TS_ASSERT(!canUseCustomPortal(room,Math::Vector3d(119,0,0),float(M_PI/2)));
		TS_ASSERT(!canUseCustomPortal(room,Math::Vector3d(150,50,0),float(M_PI/2)));
		p = usableCustomPortal(room,Math::Vector3d(0,0,0),float(M_PI));
		TS_ASSERT(p); if (p) TS_ASSERT_EQUALS(p->file,"study.orcr");
		TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(150,0,0),0),1U); // Blue door stays in its own shot.
		TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(0,0,0),1),0U);
		for (uint mode = 0; mode < 8; ++mode) {
			Common::Array<byte> bad = d;
			if (mode == 0) WRITE_LE_UINT32(bad.data()+360,8);
			if (mode == 1) memcpy(bad.data()+364,"../bad.orcr",12);
			if (mode == 2) WRITE_LE_UINT32(bad.data()+428,0x7fc00000);
			if (mode == 3) WRITE_LE_FLOAT32(bad.data()+432,100);
			if (mode == 4) memset(bad.data()+464,'x',64);
			if (mode == 5) bad[465] = 1;
			if (mode == 6) bad.resize(363);
			if (mode == 7) bad.push_back(0);
			TS_ASSERT(!decodeCustomRoom(bad,room,error)); TS_ASSERT(room.depth.empty()); TS_ASSERT(room.extraPortals.empty());
		}
	}
	void testTwoCameraPackageAndHysteresisRejectMalformedData() {
		using namespace Reevengi::HD;
		const Common::Array<byte> old = fixture(); Common::Array<byte> d;
		d.resize(old.size()+216+800*600*8); memset(d.data(),0,d.size());
		memcpy(d.data(),old.data(),120); WRITE_LE_UINT32(d.data()+4,3);
		memcpy(d.data()+120,"Study",6); WRITE_LE_UINT32(d.data()+184,2); memcpy(d.data()+188,"hall.orcr",10);
		const float portal[9] = {-100,100,-50,50,0,0,0,100,0};
		for (uint i = 0; i < 9; ++i) WRITE_LE_FLOAT32(d.data()+252+i*4,portal[i]);
		memcpy(d.data()+288,old.data()+24,40); WRITE_LE_FLOAT32(d.data()+328,0); WRITE_LE_FLOAT32(d.data()+332,20);
		memcpy(d.data()+336,old.data()+120,old.size()-120);
		memcpy(d.data()+old.size()+216,old.data()+192,800*600*8);
		CustomRoom room; Common::String error; TS_ASSERT(decodeCustomRoom(d,room,error));
		TS_ASSERT_EQUALS(room.alternateRgba.size(),800U*600U*4U); TS_ASSERT_EQUALS(room.alternateDepth.size(),800U*600U);
		TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(0,0,0),0),0U);
		TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(0,0,-1),0),1U);
		TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(0,0,19),1),1U);
		TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(0,0,21),1),0U);
		TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(101,0,21),1),0U);
		for (uint mode = 0; mode < 5; ++mode) {
			Common::Array<byte> bad = d;
			if (mode == 0) bad.resize(bad.size()-1);
			if (mode == 1) WRITE_LE_UINT32(bad.data()+288,0x7fc00000);
			if (mode == 2) WRITE_LE_FLOAT32(bad.data()+332,0);
			if (mode == 3) WRITE_LE_UINT32(bad.data()+bad.size()-4,0x7fc00000);
			if (mode == 4) WRITE_LE_FLOAT32(bad.data()+324,180);
			TS_ASSERT(!decodeCustomRoom(bad,room,error)); TS_ASSERT(room.alternateRgba.empty()); TS_ASSERT(room.depth.empty());
		}
		Common::Array<byte> lobby; lobby.resize(d.size()+8);
		memcpy(lobby.data(),d.data(),336); memcpy(lobby.data()+344,d.data()+336,d.size()-336);
		WRITE_LE_UINT32(lobby.data()+4,4); WRITE_LE_FLOAT32(lobby.data()+328,110);
		WRITE_LE_UINT32(lobby.data()+336,0); WRITE_LE_UINT32(lobby.data()+340,1);
		TS_ASSERT(decodeCustomRoom(lobby,room,error));
		TS_ASSERT_EQUALS(room.cameraSwitchAxis,0U); TS_ASSERT(room.cameraSwitchAbove);
		TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(110,0,0),0),0U);
		TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(111,0,0),0),1U);
		TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(100,0,160),1),1U);
		TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(89,0,0),1),0U);
		TS_ASSERT_EQUALS(selectCustomCamera(room,Math::Vector3d(99,0,40),1),0U);
		for (uint mode = 0; mode < 3; ++mode) {
			Common::Array<byte> bad = lobby;
			if (mode == 0) WRITE_LE_UINT32(bad.data()+336,1);
			if (mode == 1) WRITE_LE_UINT32(bad.data()+340,2);
			if (mode == 2) bad.resize(bad.size()-1);
			TS_ASSERT(!decodeCustomRoom(bad,room,error)); TS_ASSERT(room.alternateRgba.empty());
		}
		Common::Array<byte> shifted; shifted.resize(lobby.size()+16);
		memcpy(shifted.data(),lobby.data(),344);
		memset(shifted.data()+344,0,16);
		memcpy(shifted.data()+360,lobby.data()+344,lobby.size()-344);
		WRITE_LE_UINT32(shifted.data()+4,5);
		WRITE_LE_FLOAT32(shifted.data()+344,25);
		WRITE_LE_FLOAT32(shifted.data()+356,-196.175f);
		TS_ASSERT(decodeCustomRoom(shifted,room,error));
		TS_ASSERT_EQUALS(room.camera.offsetX,25); TS_ASSERT_EQUALS(room.camera.offsetY,0);
		TS_ASSERT_EQUALS(room.alternateCamera.offsetX,0); TS_ASSERT_DELTA(room.alternateCamera.offsetY,-196.175f,0.001f);
		TS_ASSERT_EQUALS(room.cameraSwitchAxis,0U); TS_ASSERT(room.cameraSwitchAbove);
		for (uint mode = 0; mode < 4; ++mode) {
			Common::Array<byte> bad = shifted;
			if (mode == 0) WRITE_LE_UINT32(bad.data()+352,0x7fc00000);
			if (mode == 1) WRITE_LE_FLOAT32(bad.data()+344,801);
			if (mode == 2) WRITE_LE_FLOAT32(bad.data()+356,-601);
			if (mode == 3) bad.resize(bad.size()-1);
			TS_ASSERT(!decodeCustomRoom(bad,room,error)); TS_ASSERT(room.alternateRgba.empty()); TS_ASSERT(room.depth.empty());
		}
	}
	void testVersionTwoPortalDirectionAndBounds() {
		using namespace Reevengi::HD;
		const Common::Array<byte> old = fixture(); Common::Array<byte> d;
		d.resize(old.size()+168); memset(d.data(),0,d.size());
		memcpy(d.data(),old.data(),120); WRITE_LE_UINT32(d.data()+4,2);
		memcpy(d.data()+120,"Study",6); WRITE_LE_UINT32(d.data()+184,2); memcpy(d.data()+188,"hall.orcr",10);
		const float portal[9] = {-100,100,-50,50,float(M_PI),0,0,100,0};
		for (uint i = 0; i < 9; ++i) WRITE_LE_FLOAT32(d.data()+252+i*4,portal[i]);
		memcpy(d.data()+288,old.data()+120,old.size()-120);
		CustomRoom room; Common::String error;
		TS_ASSERT(decodeCustomRoom(d,room,error)); TS_ASSERT_EQUALS(room.name,"Study"); TS_ASSERT_EQUALS(room.id,2U);
		TS_ASSERT_EQUALS(room.portal.file,"hall.orcr");
		TS_ASSERT(canUseCustomPortal(room,Math::Vector3d(0,0,0),float(M_PI)));
		TS_ASSERT(!canUseCustomPortal(room,Math::Vector3d(0,0,0),0));
		TS_ASSERT(!canUseCustomPortal(room,Math::Vector3d(101,0,0),float(M_PI)));
		TS_ASSERT(!canUseCustomPortal(room,Math::Vector3d(0,60,0),float(M_PI)));
		TS_ASSERT(!canUseCustomPortal(room,Math::Vector3d(0,0,51),float(M_PI)));
		for (uint mode = 0; mode < 7; ++mode) {
			Common::Array<byte> bad = d;
			if (mode == 0) memcpy(bad.data()+188,"../x.orcr",10);
			if (mode == 1) memset(bad.data()+120,'X',64);
			if (mode == 2) WRITE_LE_UINT32(bad.data()+184,0);
			if (mode == 3) WRITE_LE_FLOAT32(bad.data()+252,100);
			if (mode == 4) WRITE_LE_UINT32(bad.data()+272,0x7fc00000);
			if (mode == 5) memcpy(bad.data()+188,"/tmp.orcr",10);
			if (mode == 6) bad.resize(287);
			TS_ASSERT(!decodeCustomRoom(bad,room,error)); TS_ASSERT(room.portal.file.empty()); TS_ASSERT(room.depth.empty());
		}
	}
	void testBoundedPackageAndNavigation() {
		using namespace Reevengi::HD;
		CustomRoom room; Common::String error;
		TS_ASSERT(decodeCustomRoom(fixture(),room,error));
		TS_ASSERT_EQUALS(room.rgba.size(),800U*600U*4U); TS_ASSERT_EQUALS(room.depth.size(),800U*600U);
		TS_ASSERT_EQUALS(room.collision.triangles.size(),2U); TS_ASSERT_DELTA(room.camera.fovY,50,0.001f);
		Math::Vector3d p = room.spawn; TS_ASSERT(moveInRoom(room.collision,p,Math::Vector3d(0,0,150)));
		TS_ASSERT_DELTA(p.z(),150,0.001f);
	}
	void testRejectsMalformedPackagesBeforePublishing() {
		using namespace Reevengi::HD;
		for (uint mode = 0; mode < 12; ++mode) {
			Common::Array<byte> d = fixture();
			if (mode == 0) d.resize(d.size()-1);
			if (mode == 1) d.push_back(0);
			if (mode == 2) WRITE_LE_UINT32(d.data()+16,0xffffffff);
			if (mode == 3) WRITE_LE_UINT32(d.data()+168,4);
			if (mode == 4) WRITE_LE_UINT32(d.data()+24,0x7fc00000);
			if (mode == 5) WRITE_LE_FLOAT32(d.data()+60,0);
			if (mode == 6) WRITE_LE_FLOAT32(d.data()+192+800*600*4,1.1f);
			if (mode == 7) WRITE_LE_FLOAT32(d.data()+64,900);
			if (mode == 8) WRITE_LE_FLOAT32(d.data()+116,0);
			if (mode == 9) WRITE_LE_UINT32(d.data()+8,801);
			if (mode == 10) WRITE_LE_FLOAT32(d.data()+80,-1);
			if (mode == 11) WRITE_LE_UINT32(d.data()+192+800*600*4,0x7fc00000);
			CustomRoom room; room.depth.push_back(1); Common::String error;
			TS_ASSERT(!decodeCustomRoom(d,room,error)); TS_ASSERT(room.depth.empty()); TS_ASSERT(!error.empty());
		}
	}
};
