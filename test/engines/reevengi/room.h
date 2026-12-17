#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "engines/reevengi/hd/sound.h"
#include "engines/reevengi/hd/enemy.h"

class HDRoomTestSuite : public CxxTest::TestSuite {
private:
	Common::Array<byte> _data;
	uint _routeCount=0, _routeFirst=0, _routeEnd=0, _routePosition=0, _routeMagic=0;
	Common::Array<uint> _routeNext;
	void word(uint64 v, uint size = 4) { for (uint i = 0; i < size; ++i) _data.push_back((v >> (i * 8)) & 255); }
	void number(float v) { byte bytes[4]; WRITE_LE_FLOAT32(bytes, v); for (uint i = 0; i < 4; ++i) _data.push_back(bytes[i]); }
	uint node(uint type, uint id) { const uint at = _data.size(); word(type * 2 + 1, 2); word(id, 2); word(0); return at; }
	void end(uint at) { WRITE_LE_UINT32(_data.data() + at + 4, _data.size() - at - 4); }
	void scalar(uint64 v, uint size = 4) { word(1); word(v, size); }
	void points() { word(4); const float p[] = {-100,-100,-100,100,100,100,100,-100}; for (uint i = 0; i < 8; ++i) number(p[i]); }
	struct Field { const char *name; uint type, size; };
	void schema(uint index, const Field *fields, uint count) {
		WRITE_LE_UINT32(_data.data() + 24 + index * 4, _data.size() - 24);
		word(0); word(count);
		const uint start = _data.size();
		for (uint i = 0; i < count; ++i) { word(0); word(fields[i].type, 2); word(fields[i].size, 2); for (uint j = 0; j < 4; ++j) word(0); }
		for (uint i = 0; i < count; ++i) {
			WRITE_LE_UINT32(_data.data() + start + i * 24, _data.size() - 24);
			for (uint j = 0; j <= strlen(fields[i].name); ++j) _data.push_back(fields[i].name[j]);
		}
	}
	Common::Array<byte> fixture(bool camera) {
		_data.clear(); _data.resize(camera ? 40 : 36); memset(_data.data(), 0, _data.size());
		memcpy(_data.data(), "XFS", 3); WRITE_LE_UINT16(_data.data() + 4, 15);
		WRITE_LE_UINT32(_data.data() + 8, camera ? 4 : 3); WRITE_LE_UINT32(_data.data() + 16, camera ? 4 : 3);
		const Field array[] = {{"mAutoDelete",3,1},{"mpArray",0xa002,4}};
		if (camera) {
			const Field root[] = {{"mQuality",0x9106,4},{"mpHeader",1,4},{"mpData",1,4}};
			const Field header[] = {{"mMagic",6,4},{"mVersion",6,4},{"mCuts",6,4}};
			const Field region[] = {{"mBe_flag",5,2},{"mCut_no",5,2},{"mNFloor",7,8},{"mNBFloor",7,8},{"mPointTbl",0x2040,8}};
			schema(0,root,3); schema(1,header,3); schema(2,array,2); schema(3,region,5);
		} else {
			const Field door[] = {{"mAreaHitData",1,4},{"mPos",20,16},{"mStage",4,1},{"mRoom",4,1},{"mCut",8,1},{"mKey",4,1},{"mPage",6,4},{"mAngY",12,4}};
			const Field area[] = {{"mBe_flag",4,1},{"mType",4,1},{"mFloor",8,1},{"mHeight",4,1},{"mPointTbl",0x2040,8}};
			schema(0,array,2); schema(1,door,8); schema(2,area,5);
		}
		WRITE_LE_UINT32(_data.data() + 20, _data.size() - 24);
		const uint root = node(0,0);
		if (camera) {
			scalar(2); word(1); const uint header = node(1,1); scalar(MKTAG('2','H','C','C')); scalar(0); scalar(1); end(header);
			word(1); const uint arrayNode = node(2,2); scalar(1,1); word(1); const uint region = node(3,3);
			scalar(1,2); scalar(2,2); scalar(16,8); scalar(0,8); points(); end(region); end(arrayNode);
		} else {
			scalar(1,1); word(1); const uint door = node(1,1); word(1); const uint area = node(2,2);
			scalar(1,1); scalar(17,1); scalar(4,1); scalar(3,1); points(); end(area);
			word(1); number(500); number(203); number(600); number(0);
			scalar(1,1); scalar(5,1); scalar(0,1); scalar(0,1); scalar(0); word(1); number(1.5f); end(door);
		}
		end(root); return _data;
	}
	Common::Array<byte> routeFixture() {
		_data.clear(); _routeNext.clear(); _data.resize(48); memset(_data.data(),0,48);
		memcpy(_data.data(),"XFS",3); WRITE_LE_UINT16(_data.data()+4,15); WRITE_LE_UINT32(_data.data()+8,21); WRITE_LE_UINT32(_data.data()+16,6);
		const Field root[]={{"mQuality",0x9106,4},{"mHeader",1,4},{"mPointDataList",1,4},{"mLineDataList",1,4},{"mNextDataList",1,4}};
		const Field header[]={{"mMagic",6,4},{"mVersion",6,4},{"mMapped",5,2},{"mPointNum",5,2},{"mLineNum",5,2},{"mNextNum",5,2}};
		const Field array[]={{"mAutoDelete",3,1},{"mpArray",0xa002,4}};
		const Field point[]={{"mFlag",5,2},{"mFloor",9,2},{"mPos",20,16},{"mRadius2",12,4},{"mOffLine",5,2},{"mLineNum",5,2}};
		const Field line[]={{"mFlag",5,2},{"mStart",8,1},{"mEnd",8,1},{"mDist",12,4}};
		const Field next[]={{"mNextNo",8,1}};
		schema(0,root,5); schema(1,header,6); schema(2,array,2); schema(3,point,6); schema(4,line,4); schema(5,next,1);
		WRITE_LE_UINT32(_data.data()+20,_data.size()-24);
		const uint r=node(0,0); scalar(2); word(1); const uint h=node(1,1);
		_routeMagic=_data.size()+4; scalar(0x00525450); scalar(0); scalar(0,2); _routeCount=_data.size()+4; scalar(3,2); scalar(4,2); scalar(9,2); end(h);
		word(1); const uint pa=node(2,2); scalar(1,1); word(3);
		for (uint i=0;i<3;++i) {
			const uint p=node(3,3+i); scalar(1,2); scalar(i ? 0 : 0xfffe,2); word(1);
			if (!i) _routePosition=_data.size(); number(i*10); number(0); number(0); number(0);
			word(1); number(10000); if (!i) _routeFirst=_data.size()+4; scalar(i==2 ? 3 : i,2); scalar(i==1 ? 2 : 1,2); end(p);
		} end(pa);
		word(1); const uint la=node(2,6); scalar(1,1); word(4);
		const uint start[]={0,1,1,2}, finish[]={1,0,2,1};
		for (uint i=0;i<4;++i) {
			const uint l=node(4,7+i); scalar(1,2); scalar(start[i],1); if (!i) _routeEnd=_data.size()+4;
			scalar(finish[i],1); word(1); number(10); end(l);
		} end(la);
		word(1); const uint na=node(2,11); scalar(1,1); word(9); const uint hops[]={0,1,1,0,1,2,1,1,2};
		for (uint i=0;i<9;++i) { const uint n=node(5,12+i); _routeNext.push_back(_data.size()+4); scalar(hops[i],1); end(n); }
		end(na); end(r); return _data;
	}
	void quad(Reevengi::HD::SceneMesh &mesh, const Math::Vector3d &a, const Math::Vector3d &b,
		const Math::Vector3d &c, const Math::Vector3d &d, bool floor) {
		const uint base = mesh.vertices.size(); mesh.vertices.push_back(a); mesh.vertices.push_back(b); mesh.vertices.push_back(c); mesh.vertices.push_back(d);
		for (uint i = 0; i < 2; ++i) {
			Reevengi::HD::SceneTriangle triangle;
			triangle.vertex[0] = base; triangle.vertex[1] = base + (i ? 2 : 1); triangle.vertex[2] = base + (i ? 3 : 2);
			if (floor) triangle.surfaceNormal.set(0,1,0);
			mesh.triangles.push_back(triangle);
		}
	}

public:
 void testBedroomSuppliesRetainOriginalDifficultyRegionsAndDistinctRibbon(){
  using namespace Reevengi::HD;Common::Array<RoomEvent> e;e.resize(9);for(uint i:{0U,3U,5U,6U}){e[i].type=4;e[i].areaType=i==3 ? 1:17;e[i].polygon.resize(4);for(uint v=0;v<4;++v)e[i].polygon[v]=Math::Vector2d(10,20);}
  Common::String error;for(uint d=0;d<4;++d){Common::Array<RoomPickup> p;TS_ASSERT(bindRoomPickups(2,9,e,p,error,d));TS_ASSERT_EQUALS(p.size(),d==2 ? 2U:3U);TS_ASSERT(appendInkRibbonPickups(2,9,e,d,p,error));TS_ASSERT_EQUALS(p.size(),d==2 ? 3U:4U);
   bool box=false,herb=false,key=false;for(const auto &item:p){if(item.item==101){box=true;TS_ASSERT(!item.hasModel);TS_ASSERT_EQUALS(item.event,6U);TS_ASSERT_EQUALS(item.collectedBit,186U);TS_ASSERT_EQUALS(item.position.y(),57.f);}if(item.item==34){herb=true;TS_ASSERT_EQUALS(item.event,3U);TS_ASSERT_EQUALS(item.sourceFlags,1U);}if(item.item==44){key=true;TS_ASSERT_EQUALS(item.collectedBit,189U);TS_ASSERT_EQUALS(item.position.y(),116.f);}}TS_ASSERT_EQUALS(box,d!=2);TS_ASSERT(herb && key);
  }
 }
 void testAtticMaskOwnershipDoesNotDependOnBossOrIntroFlags(){
  using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(6);for(uint i:{0U,4U}){events[i].type=4;events[i].areaType=17;events[i].polygon.resize(4);events[i].enabled=true;}
  Common::Array<RoomPickup> pickups;Common::String error;ProgressState progress;progress.startChris();
  TS_ASSERT(bindRoomPickups(2,0x10,events,pickups,error,kSupplyNormal));TS_ASSERT_EQUALS(pickups.size(),2U);const auto mask=pickups[0];
  TS_ASSERT_EQUALS(mask.item,127U);TS_ASSERT_EQUALS(mask.collectedBit,17U);TS_ASSERT_EQUALS(mask.sourceFlags,0x1cU);TS_ASSERT(pickupAvailable(mask,progress));
  progress.campaign.set(1,9);progress.campaign.set(2,30);TS_ASSERT(pickupAvailable(mask,progress));progress.campaign.set(3,17);TS_ASSERT(!pickupAvailable(mask,progress));
 }
 void testAtticShellsUseOriginalChrisDifficultyMaskAndIndependentCollection(){
  using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(6);for(uint i:{0U,4U}){events[i].type=4;events[i].areaType=17;events[i].polygon.resize(4);}
  Common::Array<RoomPickup> pickups;Common::String error;
  for(uint d=0;d<4;++d){TS_ASSERT(bindRoomPickups(2,0x10,events,pickups,error,d));TS_ASSERT_EQUALS(pickups.size(),d==kSupplyHard ? 1U:2U);
   if(d==kSupplyHard)continue;ProgressState p;p.startChris();p.supplyDifficulty=d;TS_ASSERT_EQUALS(pickups[1].item,18U);TS_ASSERT_EQUALS(pickups[1].quantity,6U);TS_ASSERT_EQUALS(pickups[1].sourceFlags,0x44U);TS_ASSERT(pickupAvailable(pickups[1],p));p.campaign.set(3,20);TS_ASSERT(!pickupAvailable(pickups[1],p));TS_ASSERT(pickupAvailable(pickups[0],p));
  }
  events[4].type=10;TS_ASSERT(!bindRoomPickups(2,0x10,events,pickups,error));TS_ASSERT(pickups.empty());
 }

 void testOutsideSuppliesChooseHardReplacementAndKeepCollectedIdentity() {
  using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(9);
  RoomEvent area;area.enabled=true;area.type=4;area.areaType=17;area.floor=-2;
  for(const auto &p:{Math::Vector2d(0,0),Math::Vector2d(20,0),Math::Vector2d(20,40),Math::Vector2d(0,40)})area.polygon.push_back(p);
  events[1]=area;Common::Array<RoomPickup> pickups;Common::String error;
  TS_ASSERT(bindOutsidePickups(3,11,events,pickups,error,kSupplyEasy));TS_ASSERT_EQUALS(pickups.size(),1U);
  TS_ASSERT_EQUALS(pickups[0].item,18U);TS_ASSERT_EQUALS(pickups[0].quantity,6U);TS_ASSERT_EQUALS(pickups[0].collectedBit,168U);
  TS_ASSERT_DELTA(pickups[0].position.x(),-12,.00001f);TS_ASSERT_DELTA(pickups[0].position.y(),22,.00001f);TS_ASSERT_DELTA(pickups[0].position.z(),-6,.00001f);
  TS_ASSERT(bindOutsidePickups(3,11,events,pickups,error,kSupplyHard));TS_ASSERT_EQUALS(pickups.size(),1U);
  TS_ASSERT_EQUALS(pickups[0].item,17U);TS_ASSERT_EQUALS(pickups[0].quantity,15U);TS_ASSERT_EQUALS(pickups[0].collectedBit,168U);
  TS_ASSERT_DELTA(pickups[0].position.x(),-3,.00001f);TS_ASSERT_DELTA(pickups[0].position.y(),22,.00001f);
  const auto previous=pickups;events[1].areaType=1;
  TS_ASSERT(!bindOutsidePickups(3,11,events,pickups,error,kSupplyNormal));TS_ASSERT_EQUALS(pickups.size(),previous.size());TS_ASSERT_EQUALS(pickups[0].item,previous[0].item);
  TS_ASSERT(!error.empty());
 }
 void testOutsideProfileDoesNotInferRewardsFromArbitraryItemEvents() {
  using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(1);events[0].enabled=true;events[0].type=4;events[0].number=60;
  Common::Array<RoomPickup> pickups;Common::String error;
  TS_ASSERT(bindOutsidePickups(3,0,events,pickups,error,kSupplyEasy));TS_ASSERT(pickups.empty());
  TS_ASSERT(!bindOutsidePickups(3,0,events,pickups,error,4));
 }
 void testNewMansionSuppliesRetainSourceRegionOffsetAndDifficultyMask() {
  using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(16);
  RoomEvent area;area.enabled=true;area.type=4;area.areaType=17;area.floor=0;
  area.polygon.push_back(Math::Vector2d(0,0));area.polygon.push_back(Math::Vector2d(20,0));area.polygon.push_back(Math::Vector2d(20,40));area.polygon.push_back(Math::Vector2d(0,40));events[2]=area;events[7]=area;
  Common::Array<RoomPickup> pickups;Common::String error;TS_ASSERT(bindRoomPickups(1,14,events,pickups,error,kSupplyHard));TS_ASSERT_EQUALS(pickups.size(),2U);
  TS_ASSERT_EQUALS(pickups[1].item,44U);TS_ASSERT_EQUALS(pickups[1].collectedBit,342U);TS_ASSERT_EQUALS(pickups[1].gateBank,1U);TS_ASSERT_EQUALS(pickups[1].gateBit,141U);
  TS_ASSERT_EQUALS(pickups[0].item,17U);TS_ASSERT_EQUALS(pickups[0].quantity,15U);TS_ASSERT_EQUALS(pickups[0].collectedBit,330U);TS_ASSERT_DELTA(pickups[0].position.x(),6.7f,.0001f);TS_ASSERT_DELTA(pickups[0].position.y(),53.4f,.0001f);TS_ASSERT_DELTA(pickups[0].position.z(),40.8f,.0001f);
  events[13]=area;events[13].areaType=1;
  TS_ASSERT(bindRoomPickups(2,7,events,pickups,error,kSupplyEasy));TS_ASSERT_EQUALS(pickups.size(),1U);TS_ASSERT_EQUALS(pickups[0].item,34U);TS_ASSERT_EQUALS(pickups[0].collectedBit,369U);
  TS_ASSERT(bindRoomPickups(2,7,events,pickups,error,kSupplyNormal));TS_ASSERT(pickups.empty());
  TS_ASSERT(bindRoomPickups(2,7,events,pickups,error,kSupplyHard));TS_ASSERT(pickups.empty());
 }
	Common::Array<byte> soundMapFixture(uint broken=0) {
		_data.clear();_data.resize(36);memset(_data.data(),0,36);memcpy(_data.data(),"XFS",3);
		WRITE_LE_UINT16(_data.data()+4,15);WRITE_LE_UINT32(_data.data()+8,5);WRITE_LE_UINT32(_data.data()+16,3);
		const Field list[]={{"mAutoDelete",3,1},{"mpArray",0xa002,4}};
		const Field map[]={{"mSeType",6,4},{"mReqNo",6,4},{"mMapParam",1,4}};
		const Field setting[]={{"mCutNo",10,4},{"Volume",0x800c,4},{"mPan",6,4}};
		schema(0,list,2);schema(1,map,3);schema(2,setting,3);WRITE_LE_UINT32(_data.data()+20,_data.size()-24);
		const uint root=node(0,0);scalar(1,1);word(1);
		const uint m=node(1,1);scalar(1);scalar(0x1c);word(1);
		const uint values=node(0,2);scalar(1,1);word(2);
		const uint fallback=node(2,3);scalar(uint32(-1));word(1);number(-96);scalar(64);end(fallback);
		const uint value=node(2,4);scalar(broken==1 ? uint32(-1) : broken==4 ? uint32(-2) : 10);
		word(1);if(broken==2)word(0x7fc00000);else number(broken==5 ? 1 : -2.076075315475464f);
		scalar(broken==3 ? 128 : 52);end(value);end(values);end(m);end(root);return _data;
	}
	void testOriginalRoomSoundMapUsesExplicitCameraBeforeDefault() {
		using namespace Reevengi::HD;Common::Array<RoomSoundMap> maps;Common::String error;
		TS_ASSERT(decodeRoomSoundMaps(soundMapFixture(),maps,error));TS_ASSERT(error.empty());TS_ASSERT_EQUALS(maps.size(),1U);
		TS_ASSERT_EQUALS(maps[0].cue,0x1cU);RoomSoundSetting setting;
		TS_ASSERT(roomSoundSetting(maps[0],10,setting));TS_ASSERT_EQUALS(setting.pan,52U);TS_ASSERT_DELTA(setting.gainDb,-2.076075315475464f,.000001f);
		TS_ASSERT(roomSoundSetting(maps[0],0,setting));TS_ASSERT_EQUALS(setting.gainDb,-96);TS_ASSERT_EQUALS(setting.pan,64U);
		maps[0].settings.clear();setting.pan=99;TS_ASSERT(!roomSoundSetting(maps[0],0,setting));TS_ASSERT_EQUALS(setting.pan,99U);
	}
	void testMalformedRoomSoundMapsPreservePriorBindings() {
		using namespace Reevengi::HD;Common::Array<RoomSoundMap> maps;maps.resize(1);maps[0].cue=77;Common::String error;
		for(uint broken=1;broken<=6;++broken){auto bytes=soundMapFixture(broken);if(broken==6)bytes.resize(bytes.size()-1);
			TS_ASSERT(!decodeRoomSoundMaps(bytes,maps,error));TS_ASSERT(!error.empty());TS_ASSERT_EQUALS(maps.size(),1U);TS_ASSERT_EQUALS(maps[0].cue,77U);}
	}
	void testCryptHowlSelectorRetainsSilentCaseAndSecondWordChoice() {
		using namespace Reevengi::HD;
		for(uint low=0;low<16;++low){TS_ASSERT_EQUALS(cryptHowlCue(0x80000000|low,1),0x6a);TS_ASSERT_EQUALS(cryptHowlCue(0x10|low,0),0x6b);
			TS_ASSERT_EQUALS(cryptHowlCue(0x20|low,1),-1);TS_ASSERT_EQUALS(cryptHowlCue(0x30|low,0x80000000),0x6a);TS_ASSERT_EQUALS(cryptHowlCue(0x30|low,0x80000001),0x6b);}
	}
	void testRtpSignedFloorsDirectedEdgesAndStoredNextHopTopology() {
		using namespace Reevengi::HD; RouteGraph graph; Common::String error;
		TS_ASSERT(decodeRouteGraph(routeFixture(),graph,error)); TS_ASSERT(error.empty());
		TS_ASSERT_EQUALS(graph.points.size(),3U); TS_ASSERT_EQUALS(graph.lines.size(),4U); TS_ASSERT_EQUALS(graph.next.size(),9U);
		TS_ASSERT_EQUALS(graph.points[0].floor,-2); TS_ASSERT_EQUALS(graph.points[1].firstLine,1U); TS_ASSERT_EQUALS(graph.points[1].lineCount,2U);
		TS_ASSERT_EQUALS(graph.lines[2].start,1U); TS_ASSERT_EQUALS(graph.lines[2].end,2U); TS_ASSERT_EQUALS(graph.next[2],1);
		TS_ASSERT_EQUALS(graph.points[2].position.x(),20); TS_ASSERT_EQUALS(graph.points[0].radiusSquared,10000);
	}
	void testMalformedRtpCountsRangesCyclesAndFloatsDoNotPublishPartialGraphs() {
		using namespace Reevengi::HD;
		for (uint mode=0;mode<8;++mode) {
			Common::Array<byte> bytes=routeFixture();
			if (mode==0) WRITE_LE_UINT16(bytes.data()+_routeCount,33);
			if (mode==1) WRITE_LE_UINT16(bytes.data()+_routeFirst,65535);
			if (mode==2) bytes[_routeEnd]=255;
			if (mode==3) bytes[_routeNext[2]]=0;
			if (mode==4) bytes[_routeNext[2]]=2;
			if (mode==5) WRITE_LE_UINT32(bytes.data()+_routePosition,0x7fc00000);
			if (mode==6) WRITE_LE_UINT32(bytes.data()+_routeMagic,0);
			if (mode==7) bytes.remove_at(bytes.size()-1);
			RouteGraph graph; graph.points.resize(1); graph.points[0].floor=99; Common::String error;
			TS_ASSERT(!decodeRouteGraph(bytes,graph,error)); TS_ASSERT(!error.empty()); TS_ASSERT_EQUALS(graph.points.size(),1U); TS_ASSERT_EQUALS(graph.points[0].floor,99);
		}
	}
	void testStoredRouteGuidesTheActorAroundAWallThenReturnsToDirectTargeting() {
		using namespace Reevengi::HD; SceneMesh mesh;
		quad(mesh,Math::Vector3d(-500,0,-500),Math::Vector3d(-500,0,500),Math::Vector3d(500,0,500),Math::Vector3d(500,0,-500),true);
		quad(mesh,Math::Vector3d(0,0,-500),Math::Vector3d(0,200,-500),Math::Vector3d(0,200,100),Math::Vector3d(0,0,100),false);
		RouteGraph graph; graph.points.resize(2); graph.points[0].position=Math::Vector3d(-100,0,150); graph.points[1].position=Math::Vector3d(100,0,150);
		for (int8 value:{int8(0),int8(1),int8(0),int8(1)}) graph.next.push_back(value);
		RouteState state; Math::Vector3d waypoint; const Math::Vector3d target(100,0,0);
		TS_ASSERT(routeWaypoint(graph,mesh,Math::Vector3d(-100,0,0),target,state,waypoint)); TS_ASSERT(state.active);
		TS_ASSERT_EQUALS(state.current,0); TS_ASSERT_EQUALS(state.destination,1); TS_ASSERT_EQUALS(waypoint.z(),150);
		TS_ASSERT(routeWaypoint(graph,mesh,Math::Vector3d(-100,0,140),target,state,waypoint)); TS_ASSERT_EQUALS(state.current,1); TS_ASSERT_EQUALS(waypoint.x(),100);
		TS_ASSERT(routeWaypoint(graph,mesh,Math::Vector3d(100,0,140),target,state,waypoint)); TS_ASSERT(!state.active); TS_ASSERT_EQUALS(waypoint.z(),0);
		graph.next.clear(); state.current=9; waypoint.x()=99;
		TS_ASSERT(!routeWaypoint(graph,mesh,Math::Vector3d(),target,state,waypoint)); TS_ASSERT_EQUALS(state.current,9); TS_ASSERT_EQUALS(waypoint.x(),99);
	}
	void testVisibilitySegmentHitsBothSidesOfTheWallButNotTheFloorBelowIt() {
		using namespace Reevengi::HD; SceneMesh mesh;
		quad(mesh,Math::Vector3d(-100,0,-100),Math::Vector3d(-100,0,100),Math::Vector3d(100,0,100),Math::Vector3d(100,0,-100),true);
		TS_ASSERT(roomSegmentClear(mesh,Math::Vector3d(-50,100,0),Math::Vector3d(50,100,0)));
		quad(mesh,Math::Vector3d(0,0,-100),Math::Vector3d(0,200,-100),Math::Vector3d(0,200,100),Math::Vector3d(0,0,100),false);
		TS_ASSERT(!roomSegmentClear(mesh,Math::Vector3d(-50,100,0),Math::Vector3d(50,100,0)));
		TS_ASSERT(!roomSegmentClear(mesh,Math::Vector3d(50,100,0),Math::Vector3d(-50,100,0)));
		TS_ASSERT(roomSegmentClear(mesh,Math::Vector3d(-50,100,0),Math::Vector3d(-20,100,0)));
	}
	void testElevatedRouteMarkersUseFloorReachabilityAndKeepTheirAuthoredHeight() {
		using namespace Reevengi::HD;SceneMesh mesh;
		quad(mesh,Math::Vector3d(-500,400,-500),Math::Vector3d(-500,400,500),Math::Vector3d(500,400,500),Math::Vector3d(500,400,-500),true);
		quad(mesh,Math::Vector3d(0,400,-500),Math::Vector3d(0,600,-500),Math::Vector3d(0,600,100),Math::Vector3d(0,400,100),false);
		RouteGraph graph;graph.points.resize(2);
		// Point zero is farther from the source but is its reachable side.
		// Falling back to the nearest point would choose across the wall.
		graph.points[0].position=Math::Vector3d(-100,450,300);
		graph.points[1].position=Math::Vector3d(100,450,0);
		for(int8 value:{int8(0),int8(1),int8(0),int8(1)})graph.next.push_back(value);
		RouteState state;Math::Vector3d waypoint;
		TS_ASSERT(routeWaypoint(graph,mesh,Math::Vector3d(-50,400,0),Math::Vector3d(100,400,0),state,waypoint));
		TS_ASSERT(state.active);TS_ASSERT_EQUALS(state.current,0);TS_ASSERT_EQUALS(state.destination,1);
		TS_ASSERT_EQUALS(waypoint.y(),450);TS_ASSERT_EQUALS(waypoint.z(),300);
		TS_ASSERT(routeWaypoint(graph,mesh,Math::Vector3d(-50,400,1),Math::Vector3d(100,400,0),state,waypoint));
		TS_ASSERT_EQUALS(state.current,0);TS_ASSERT_EQUALS(graph.points[0].position.y(),450);
	}
	void testRouteMarkersRoundedBelowTheFloorStillAdvanceThroughTheirRealNextHop() {
		using namespace Reevengi::HD;SceneMesh mesh;const float floor=400.2403869629f;
		quad(mesh,Math::Vector3d(-500,floor,-500),Math::Vector3d(-500,floor,500),Math::Vector3d(500,floor,500),Math::Vector3d(500,floor,-500),true);
		quad(mesh,Math::Vector3d(0,400,-500),Math::Vector3d(0,600,-500),Math::Vector3d(0,600,100),Math::Vector3d(0,400,100),false);
		RouteGraph graph;graph.points.resize(2);
		graph.points[0].position=Math::Vector3d(-200,400,200);graph.points[1].position=Math::Vector3d(100,400,150);
		for(int8 value:{int8(0),int8(1),int8(0),int8(1)})graph.next.push_back(value);
		RouteState state;Math::Vector3d waypoint;const Math::Vector3d target(100,floor,0);
		TS_ASSERT(routeWaypoint(graph,mesh,Math::Vector3d(-50,floor,0),target,state,waypoint));
		TS_ASSERT(state.active);TS_ASSERT_EQUALS(state.current,0);TS_ASSERT_EQUALS(state.destination,1);
		TS_ASSERT_EQUALS(waypoint.y(),400);TS_ASSERT_EQUALS(waypoint.z(),200);
		TS_ASSERT(routeWaypoint(graph,mesh,Math::Vector3d(-200,floor,200),target,state,waypoint));
		TS_ASSERT_EQUALS(state.current,1);TS_ASSERT_EQUALS(waypoint.x(),100);
		TS_ASSERT_EQUALS(graph.points[0].position.y(),400);TS_ASSERT_EQUALS(graph.points[1].position.y(),400);
	}
	void testAutomaticEventUsesFeetWithoutTheInteractionReachOrHeading() {
		using namespace Reevengi::HD; RoomEvent event; event.enabled=true;
		event.polygon.push_back(Math::Vector2d(-10,-10)); event.polygon.push_back(Math::Vector2d(-10,10));
		event.polygon.push_back(Math::Vector2d(10,10)); event.polygon.push_back(Math::Vector2d(10,-10));
		TS_ASSERT(insideAutomaticEvent(event,Math::Vector3d(0,1000,0)));
		TS_ASSERT(!insideAutomaticEvent(event,Math::Vector3d(11,0,0)));
		event.floor=4; event.height=1;
		TS_ASSERT(insideAutomaticEvent(event,Math::Vector3d(0,203,0)));
		TS_ASSERT(!insideAutomaticEvent(event,Math::Vector3d(0,250,0)));
		TS_ASSERT(!insideAutomaticEvent(event,Math::Vector3d(0,0,0)));
		event.enabled=false; TS_ASSERT(!insideAutomaticEvent(event,Math::Vector3d(0,203,0)));
		event.enabled=true; event.areaType=17; TS_ASSERT(!insideAutomaticEvent(event,Math::Vector3d(0,203,0)));
		TS_ASSERT(canReachEvent(event,Math::Vector3d(11,203,0),-float(M_PI/2)));
	}
	void testPickupBindingUsesTheAreaCenterAndItsFloor() {
		using namespace Reevengi::HD;
		Common::Array<RoomEvent> events; events.resize(16);
		RoomEvent &e = events[4]; e.enabled = true; e.type = 4; e.areaType = 17; e.floor = 2;
		e.polygon.push_back(Math::Vector2d(0,0)); e.polygon.push_back(Math::Vector2d(40,0));
		e.polygon.push_back(Math::Vector2d(40,80)); e.polygon.push_back(Math::Vector2d(0,80));
		events[8]=e;events[10]=e;events[10].areaType=1;
		events[15] = e; events[15].type = 9; events[15].number = 2;
		Common::Array<RoomPickup> pickups; Common::String error;
		TS_ASSERT(bindRoomPickups(1,5,events,pickups,error)); TS_ASSERT_EQUALS(pickups.size(),4U);
		if (pickups.size() != 4) return;
		TS_ASSERT_EQUALS(pickups[0].item,68U); TS_ASSERT_EQUALS(pickups[0].quantity,3U);
		TS_ASSERT_EQUALS(pickups[0].event,4U); TS_ASSERT_EQUALS(pickups[0].collectedBit,177U);
		TS_ASSERT_DELTA(pickups[0].position.x(),-13.4f,0.0001f); TS_ASSERT_EQUALS(pickups[0].position.y(),180.0f);
		TS_ASSERT_EQUALS(pickups[0].position.z(),40.0f);
		TS_ASSERT_EQUALS(pickups[1].item,69U); TS_ASSERT_EQUALS(pickups[1].collectedBit,132U);
		TS_ASSERT_EQUALS(pickups[1].position.x(),-940.0f); TS_ASSERT_EQUALS(pickups[1].position.y(),180.0f);
		TS_ASSERT_EQUALS(pickups[2].item,47U);TS_ASSERT_EQUALS(pickups[2].collectedBit,131U);TS_ASSERT_EQUALS(pickups[2].sourceFlags,0x18U);TS_ASSERT_EQUALS(pickups[3].sourceFlags,0x0dU);
		TS_ASSERT_EQUALS(pickups[2].position,Math::Vector3d(30.5f,273,81));
		ProgressState progress;TS_ASSERT(!pickupAvailable(pickups[2],progress));progress.campaign.set(1,77);TS_ASSERT(pickupAvailable(pickups[2],progress));
		progress.campaign.set(3,131);TS_ASSERT(!pickupAvailable(pickups[2],progress));
		e.type = 9; TS_ASSERT(!bindRoomPickups(1,5,events,pickups,error)); TS_ASSERT(pickups.empty());
		TS_ASSERT(bindRoomPickups(1,4,events,pickups,error)); TS_ASSERT(pickups.empty());
		events.clear(); TS_ASSERT(!bindRoomPickups(1,5,events,pickups,error));
	}
	void testStorageRoomOldKeyHasAnExplicitInitializerDespiteItsDifferentFileEventNumber() {
		using namespace Reevengi::HD;
		Common::Array<RoomEvent> events; events.resize(16); RoomEvent &e=events[3];
		e.enabled=true; e.type=4; e.number=71; e.areaType=17; e.floor=1;
		e.polygon.push_back(Math::Vector2d(0,0)); e.polygon.push_back(Math::Vector2d(0,80));
		e.polygon.push_back(Math::Vector2d(40,80)); e.polygon.push_back(Math::Vector2d(40,0));
		Common::Array<RoomPickup> pickups; Common::String error;
		events[9]=e; events[9].number=70;events[0]=e;events[0].number=0;events[0].areaType=1;
		TS_ASSERT(bindRoomPickups(1,0x18,events,pickups,error)); TS_ASSERT_EQUALS(pickups.size(),3U);
		TS_ASSERT_EQUALS(pickups[1].item,17U); TS_ASSERT_EQUALS(pickups[1].quantity,15U); TS_ASSERT_EQUALS(pickups[1].collectedBit,71U);
		TS_ASSERT_DELTA(pickups[1].position.x(),10,0.001f); TS_ASSERT_DELTA(pickups[1].position.y(),160.6f,0.001f);
		if (pickups.empty()) return;
		TS_ASSERT_EQUALS(pickups[0].item,44U); TS_ASSERT_EQUALS(pickups[0].quantity,1U);
		TS_ASSERT_EQUALS(pickups[0].collectedBit,70U); TS_ASSERT_EQUALS(pickups[0].event,3U);
		TS_ASSERT_DELTA(pickups[0].position.x(),44.9f,0.001f); TS_ASSERT_DELTA(pickups[0].position.y(),146.1f,0.001f);
		TS_ASSERT_DELTA(pickups[0].position.z(),55,0.001f); TS_ASSERT_EQUALS(pickups[0].yaw,0);
		e.number=0; TS_ASSERT(!bindRoomPickups(1,0x18,events,pickups,error)); TS_ASSERT(pickups.empty());
	}
	void testLibraryWhistleUsesItsRelativeOffsetAndRejectsChangedEventBindings() {
		using namespace Reevengi::HD;
		Common::Array<RoomEvent> events; events.resize(2);
		RoomEvent &e=events[1]; e.enabled=true; e.type=4; e.areaType=17; e.floor=2;
		e.polygon.push_back(Math::Vector2d(100,200)); e.polygon.push_back(Math::Vector2d(100,240));
		e.polygon.push_back(Math::Vector2d(140,240)); e.polygon.push_back(Math::Vector2d(140,200));
		Common::Array<RoomPickup> pickups; Common::String error;
		TS_ASSERT(bindRoomPickups(2,6,events,pickups,error)); TS_ASSERT_EQUALS(pickups.size(),1U);
		if (pickups.empty()) return;
		TS_ASSERT_EQUALS(pickups[0].item,96U); TS_ASSERT_EQUALS(pickups[0].quantity,1U);
		TS_ASSERT_EQUALS(pickups[0].event,1U); TS_ASSERT_EQUALS(pickups[0].collectedBit,124U);
		TS_ASSERT_DELTA(pickups[0].position.x(),125.6f,0.001f);
		TS_ASSERT_DELTA(pickups[0].position.y(),196,0.001f);
		TS_ASSERT_DELTA(pickups[0].position.z(),195.4f,0.001f);
		const RoomEvent valid=e;
		for (uint mode=0;mode<5;++mode) {
			e=valid;
			if (mode==0) e.enabled=false;
			if (mode==1) e.type=10;
			if (mode==2) e.number=1;
			if (mode==3) e.areaType=0;
			if (mode==4) e.polygon.remove_at(0);
			TS_ASSERT(!bindRoomPickups(2,6,events,pickups,error)); TS_ASSERT(pickups.empty());
		}
	}
	void testOriginalGoldenArrowInitializerUsesItsOwnEventAndFlag() {
		using namespace Reevengi::HD;
		Common::Array<RoomEvent> events; events.resize(5);
		RoomEvent &event = events[1]; event.enabled = true; event.areaType = 17; event.type = 4;
		event.polygon.push_back(Math::Vector2d(0,0)); event.polygon.push_back(Math::Vector2d(0,20));
		event.polygon.push_back(Math::Vector2d(40,20)); event.polygon.push_back(Math::Vector2d(40,0));
		Common::Array<RoomPickup> pickups; Common::String error;
		events[0]=event; events[2]=event; events[4]=event; events[2].areaType=events[4].areaType=1;
		TS_ASSERT(bindRoomPickups(2,0x14,events,pickups,error)); TS_ASSERT_EQUALS(pickups.size(),4U);
		TS_ASSERT_EQUALS(pickups[1].item,17U); TS_ASSERT_EQUALS(pickups[1].quantity,15U); TS_ASSERT_EQUALS(pickups[1].collectedBit,99U);
		TS_ASSERT_EQUALS(pickups[2].item,34U); TS_ASSERT_EQUALS(pickups[2].collectedBit,84U); TS_ASSERT_EQUALS(pickups[3].collectedBit,115U);
		TS_ASSERT_DELTA(pickups[2].position.z(),19.4f,0.001f);
		TS_ASSERT(canReachEvent(events[2],Math::Vector3d(20,0,10),float(M_PI))); // inside floor region
		TS_ASSERT(!canReachEvent(events[2],Math::Vector3d(20,0,-5),0)); // no reach extension
		if (!pickups.empty()) {
			TS_ASSERT_EQUALS(pickups[0].item,21U); TS_ASSERT_EQUALS(pickups[0].quantity,1U);
			TS_ASSERT_EQUALS(pickups[0].event,1U); TS_ASSERT_EQUALS(pickups[0].collectedBit,105U);TS_ASSERT_EQUALS(pickups[0].sourceFlags,0x108U);
			TS_ASSERT_DELTA(pickups[0].position.x(),-41.5f,0.0001f);
			TS_ASSERT_DELTA(pickups[0].position.y(),116.8f,0.0001f); TS_ASSERT_DELTA(pickups[0].position.z(),51.3f,0.0001f);
			TS_ASSERT_DELTA(pickups[0].pitch,0.1745329350233078f,0.000001f);TS_ASSERT_DELTA(pickups[0].roll,2.356194496154785f,0.000001f);
		}
		event.number = 9; TS_ASSERT(!bindRoomPickups(2,0x14,events,pickups,error)); TS_ASSERT(pickups.empty());
	}
	void testPickupRollPrecedesPitchBeforeWorldYaw() {
		using namespace Reevengi::HD;RoomPickup pickup;pickup.roll=pickup.pitch=float(M_PI/2);
		const auto p=rotatePickupLocal(pickup,Math::Vector3d(1,0,0));
		TS_ASSERT_DELTA(p.x(),0,0.00001f);TS_ASSERT_DELTA(p.y(),0,0.00001f);TS_ASSERT_DELTA(p.z(),1,0.00001f);
	}
	void testGraveyardBookUsesAbsolutePlacementAndTheScriptedExaminationRegion() {
		using namespace Reevengi::HD; Common::Array<RoomEvent> events; events.resize(30);
		RoomEvent &e=events[3]; e.enabled=true; e.type=0; e.number=1; e.areaType=17;
		e.polygon.push_back(Math::Vector2d(100,200)); e.polygon.push_back(Math::Vector2d(120,200));
		e.polygon.push_back(Math::Vector2d(120,220)); e.polygon.push_back(Math::Vector2d(100,220));
		events[5]=e; events[5].enabled=false; events[5].type=10; events[5].number=2;
		Common::Array<RoomPickup> pickups; Common::String error;
		events.resize(30);events[17].number=7;events[19].number=8;events[22].type=10;events[22].number=16;events[29].type=4;events[23]=e;events[23].type=4;events[23].areaType=1;
  TS_ASSERT(bindRoomPickups(1,0x0b,events,pickups,error)); TS_ASSERT_EQUALS(pickups.size(),4U);
  TS_ASSERT_EQUALS(pickups[1].item,53U);TS_ASSERT_EQUALS(pickups[1].event,19U);TS_ASSERT_EQUALS(pickups[1].gateBank,2U);TS_ASSERT_EQUALS(pickups[1].gateBit,166U);
  ProgressState p;p.startChris();for(uint diff=0;diff<4;++diff){p.supplyDifficulty=diff;TS_ASSERT(!pickupAvailable(pickups[1],p));p.campaign.set(2,166);TS_ASSERT(!pickupAvailable(pickups[1],p));for(uint bit=50;bit<=53;++bit)p.campaign.set(1,bit);TS_ASSERT(pickupAvailable(pickups[1],p));for(uint bit=50;bit<=53;++bit)p.campaign.set(1,bit,false);p.campaign.set(2,166,false);}
  TS_ASSERT(!pickupAvailable(pickups[2],p));for(uint bit=50;bit<=53;++bit)p.campaign.set(1,bit);TS_ASSERT(pickupAvailable(pickups[2],p));
		if (pickups.empty()) return;
		TS_ASSERT_EQUALS(pickups[0].item,22U); TS_ASSERT_EQUALS(pickups[0].event,3U); TS_ASSERT_EQUALS(pickups[0].collectedBit,106U);
		TS_ASSERT_DELTA(pickups[0].position.x(),344.1f,0.001f); TS_ASSERT_DELTA(pickups[0].position.y(),109.1f,0.001f);
		TS_ASSERT_DELTA(pickups[0].position.z(),-4158.6f,0.001f); TS_ASSERT_DELTA(pickups[0].yaw,-float(M_PI/2),0.0001f);
		TS_ASSERT_DELTA(pickups[0].pitch,-float(M_PI/2),0.0001f);
		e.number=2; TS_ASSERT(!bindRoomPickups(1,0x0b,events,pickups,error)); TS_ASSERT(pickups.empty());
	}
	void testFootstepXfsAndLastMatchingSurfaceOverride() {
		using namespace Reevengi::HD;
		_data.clear(); _data.resize(44); memset(_data.data(),0,44);
		memcpy(_data.data(),"XFS",3); WRITE_LE_UINT16(_data.data()+4,15);
		WRITE_LE_UINT32(_data.data()+8,5); WRITE_LE_UINT32(_data.data()+16,5);
		const Field rootFields[]={{"mFootHeader",1,4},{"mFootSeData",1,4}};
		const Field headerFields[]={{"mVersion",6,4},{"mTblSize",10,4}};
		const Field arrayFields[]={{"mpArray",0xa002,4}};
		const Field regionFields[]={{"mAreaData",1,4},{"mSeNo",6,4},{"mFloor2",7,8}};
		const Field areaFields[]={{"mBe_flag",4,1},{"mType",4,1},{"mPointTbl",0x2040,8}};
		schema(0,rootFields,2); schema(1,headerFields,2); schema(2,arrayFields,1); schema(3,regionFields,3); schema(4,areaFields,3);
		WRITE_LE_UINT32(_data.data()+20,_data.size()-24);
		const uint root=node(0,0); word(1); const uint header=node(1,1); scalar(1); scalar(1); end(header);
		word(1); const uint array=node(2,2); word(1); const uint region=node(3,3); word(1); const uint area=node(4,4);
		scalar(1,1); scalar(0,1); const uint polygonOffset=_data.size()+4; points(); end(area); scalar(6); scalar(16,8); end(region); end(array); end(root);
		Common::Array<FootRegion> regions; Common::String error;
		TS_ASSERT(decodeFootRegions(_data,regions,error)); TS_ASSERT_EQUALS(regions.size(),1U); if (regions.empty()) return;
		TS_ASSERT_EQUALS(footSurface(regions,Math::Vector3d(0,203,0)),6);
		TS_ASSERT_EQUALS(footSurface(regions,Math::Vector3d(0,303,0)),-1);
		TS_ASSERT_EQUALS(footSurface(regions,Math::Vector3d(101,203,0)),-1);
		FootRegion override=regions[0]; override.cue=80; regions.push_back(override);
		TS_ASSERT_EQUALS(footSurface(regions,Math::Vector3d(0,203,0)),80);
		regions[1].enabled=false; TS_ASSERT_EQUALS(footSurface(regions,Math::Vector3d(0,203,0)),6);
		regions[0].floors=0; TS_ASSERT_EQUALS(footSurface(regions,Math::Vector3d(0,203,0)),-1);
		// Original r210 retains an off-room region around Z124987.5.
		// A distant valid polygon must not silence the entire room bank.
		for(uint i=0;i<4;++i){byte *z=_data.data()+polygonOffset+i*8+4;WRITE_LE_FLOAT32(z,READ_LE_FLOAT32(z)+124987.5f);}
		TS_ASSERT(decodeFootRegions(_data,regions,error));TS_ASSERT_EQUALS(footSurface(regions,Math::Vector3d(0,203,0)),-1);
		TS_ASSERT_EQUALS(footSurface(regions,Math::Vector3d(0,203,124987.5f)),6);
		const Common::Array<byte> distant=_data;
		for(float bad:{INFINITY,NAN,1000001.0f}){WRITE_LE_FLOAT32(_data.data()+polygonOffset,bad);TS_ASSERT(!decodeFootRegions(_data,regions,error));TS_ASSERT(regions.empty());_data=distant;}
		_data.resize(_data.size()-1); TS_ASSERT(!decodeFootRegions(_data,regions,error)); TS_ASSERT(regions.empty());
	}
	void testEmptyVersionZeroFootstepPlaceholderAndMalformedHeaders() {
		using namespace Reevengi::HD;
		for (uint mode = 0; mode < 6; ++mode) {
			_data.clear(); _data.resize(36); memset(_data.data(),0,36);
			memcpy(_data.data(),"XFS",3); WRITE_LE_UINT16(_data.data()+4,15);
			WRITE_LE_UINT32(_data.data()+8,3); WRITE_LE_UINT32(_data.data()+16,3);
			const Field rootFields[] = {{"mFootHeader",1,4},{"mFootSeData",1,4}};
			const Field headerFields[] = {{"mHeaderSize",6,4},{"mDataSize",6,4},{"mVersion",6,4},{"mTblSize",10,4},{"mDummy",6,4}};
			const Field arrayFields[] = {{"mpArray",0xa002,4}};
			schema(0,rootFields,2); schema(1,headerFields,5); schema(2,arrayFields,1);
			WRITE_LE_UINT32(_data.data()+20,_data.size()-24);
			const uint root = node(0,0); word(1); const uint header = node(1,1);
			for (uint field = 0; field < 5; ++field) scalar(mode == field+1 ? 2 : 0);
			end(header); word(1); const uint array = node(2,2); word(0); end(array); end(root);
			Common::Array<FootRegion> regions; regions.resize(1); Common::String error;
			TS_ASSERT_EQUALS(decodeFootRegions(_data,regions,error),mode == 0);
			TS_ASSERT(regions.empty()); TS_ASSERT_EQUALS(error.empty(),mode == 0);
		}
	}
	void testDoorSoundXfsWithVariableLengthModelName() {
		_data.clear(); _data.resize(32); memset(_data.data(),0,32);
		memcpy(_data.data(),"XFS",3); WRITE_LE_UINT16(_data.data()+4,15);
		WRITE_LE_UINT32(_data.data()+8,2); WRITE_LE_UINT32(_data.data()+16,2);
		const Field array[]={{"mpArray",0xa002,4}};
		const Field fields[]={{"mModelName",0x810e,4},{"mSrcStage",6,4},{"mSrcRoom",6,4},{"mDestStage",6,4},{"mDestRoom",6,4},{"mSeID",6,4}};
		schema(0,array,1); schema(1,fields,6); WRITE_LE_UINT32(_data.data()+20,_data.size()-24);
		const uint root=node(0,0); word(1); const uint door=node(1,1); word(1);
		const char *model="synthetic_door"; for (uint i=0; i<=strlen(model); ++i) _data.push_back(model[i]);
		scalar(1); scalar(6); scalar(1); scalar(5); scalar(114); end(door); end(root);
		Common::Array<Reevengi::HD::DoorSound> doors; Common::String error;
		TS_ASSERT(Reevengi::HD::decodeDoorSounds(_data,doors,error)); TS_ASSERT_EQUALS(doors.size(),1U); if (doors.empty()) return;
		TS_ASSERT_EQUALS(doors[0].room,6U); TS_ASSERT_EQUALS(doors[0].destinationRoom,5U); TS_ASSERT_EQUALS(doors[0].cue,114U);
		WRITE_LE_UINT32(_data.data()+_data.size()-4,65536);
		TS_ASSERT(!Reevengi::HD::decodeDoorSounds(_data,doors,error)); TS_ASSERT(doors.empty());
	}
	void testCompleteDoorTransitionFieldsAndUnsafeModels() {
		using namespace Reevengi::HD;
		_data.clear(); _data.resize(32); memset(_data.data(),0,32);
		memcpy(_data.data(),"XFS",3); WRITE_LE_UINT16(_data.data()+4,15); WRITE_LE_UINT32(_data.data()+8,2); WRITE_LE_UINT32(_data.data()+16,2);
		const Field array[]={{"mpArray",0xa002,4}};
		const Field fields[]={{"mModelName",0x810e,4},{"mSrcStage",6,4},{"mSrcRoom",6,4},{"mDestStage",6,4},{"mDestRoom",6,4},{"mSeID",6,4},
			{"mMotionNo",6,4},{"mDoorType",10,4},{"mCameraType",10,4},{"mCameraCutNo",6,4},{"mSeTime",6,4},{"mFlag",10,4},{"mAngle",12,4}};
		schema(0,array,1); schema(1,fields,13); WRITE_LE_UINT32(_data.data()+20,_data.size()-24);
		const uint root=node(0,0); word(1); const uint door=node(1,1); word(1); const uint modelOffset=_data.size();
		for (const char *p="do117";;++p) { _data.push_back(*p); if (!*p) break; }
		const uint values[]={1,6,1,5,114,6,2,0,2,177,0}; for (uint value:values) scalar(value); scalar(0); end(door); end(root);
		Common::Array<RetailDoorTransition> doors; Common::String error;
		TS_ASSERT(decodeDoorTransitions(_data,doors,error)); TS_ASSERT_EQUALS(doors.size(),1U);
		if (!doors.empty()) { TS_ASSERT_EQUALS(doors[0].model,"do117"); TS_ASSERT_EQUALS(doors[0].motion,6U); TS_ASSERT_EQUALS(doors[0].camera,2U); TS_ASSERT_EQUALS(doors[0].soundFrame,177U); }
		_data[modelOffset]='.'; TS_ASSERT(!decodeDoorTransitions(_data,doors,error)); TS_ASSERT(doors.empty());
	}
	void testMslSlotZeroAndFootImpulseBitMask() {
		using namespace Reevengi::HD;
		_data.clear(); _data.resize(40); memset(_data.data(),0,40);
		memcpy(_data.data(),"XFS",3); WRITE_LE_UINT16(_data.data()+4,15);
		WRITE_LE_UINT32(_data.data()+8,5); WRITE_LE_UINT32(_data.data()+16,4);
		const Field arrayFields[]={{"mpArray",0xa002,4}};
		const Field frameFields[]={{"mFrame",10,4},{"mCmdArray",1,4}};
		const Field commandFields[]={{"mType",0x8006,4},{"mpObj",2,4}};
		const Field flagFields[]={{"seq_free",4,1},{"seq_se",4,1}};
		schema(0,arrayFields,1); schema(1,frameFields,2); schema(2,commandFields,2); schema(3,flagFields,2);
		WRITE_LE_UINT32(_data.data()+20,_data.size()-24);
		const uint root=node(0,0); word(1); const uint frame=node(1,1); scalar(8); word(1);
		const uint commands=node(0,2); word(1); const uint command=node(2,3); scalar(0x317143b5); word(1);
		const uint flags=node(3,4); scalar(5,1); scalar(0,1); end(flags); end(command); end(commands); end(frame); end(root);
		const Common::Array<byte> xfs=_data;
		_data.clear(); word(MKTAG(0,'L','S','M')); word(5);
		for (uint slot=0; slot<256; ++slot) {
			word(slot==40?1:0);
			if (slot==40) for (uint i=0; i<xfs.size(); ++i) _data.push_back(xfs[i]);
		}
		Common::Array<Common::Array<StepMarker> > markers; Common::String error;
		TS_ASSERT(decodeStepMarkers(_data,markers,error)); TS_ASSERT_EQUALS(markers.size(),256U); if (markers.size()!=256) return;
		TS_ASSERT(markers[0].empty()); TS_ASSERT(markers[39].empty()); TS_ASSERT_EQUALS(markers[40].size(),1U);
		if (!markers[40].empty()) { TS_ASSERT_EQUALS(markers[40][0].frame,8U); TS_ASSERT_EQUALS(markers[40][0].feet,1); }
		TS_ASSERT(markers[41].empty());
		_data.push_back(0); TS_ASSERT(!decodeStepMarkers(_data,markers,error)); TS_ASSERT(markers.empty());
		_data.pop_back(); WRITE_LE_UINT32(_data.data()+8,2); TS_ASSERT(!decodeStepMarkers(_data,markers,error));
	}
	void testEnemyMslKeepsContactSignalsSoundAndAtomicFailure() {
		using namespace Reevengi::HD;
		_data.clear(); _data.resize(40); memset(_data.data(),0,40);
		memcpy(_data.data(),"XFS",3); WRITE_LE_UINT16(_data.data()+4,15);
		WRITE_LE_UINT32(_data.data()+8,5); WRITE_LE_UINT32(_data.data()+16,4);
		const Field array[]={{"mpArray",0xa002,4}}, frames[]={{"mFrame",10,4},{"mCmdArray",1,4}};
		const Field commands[]={{"mType",0x8006,4},{"mpObj",2,4}}, flags[]={{"mSinglePlay",3,1},{"seq_free",4,1},{"seq_se",4,1}};
		schema(0,array,1); schema(1,frames,2); schema(2,commands,2); schema(3,flags,3);
		WRITE_LE_UINT32(_data.data()+20,_data.size()-24);
		const uint root=node(0,0); word(1); const uint frame=node(1,1); scalar(16); word(1);
		const uint list=node(0,2); word(1); const uint command=node(2,3); scalar(0x317143b5); word(1);
		const uint signal=node(3,4); scalar(0,1); scalar(3,1); scalar(49,1); end(signal); end(command); end(list); end(frame); end(root);
		const Common::Array<byte> xfs=_data;
		_data.clear(); word(MKTAG(0,'L','S','M')); word(5);
		for (uint slot=0;slot<256;++slot) { word(slot==122); if (slot==122) for (byte value:xfs) _data.push_back(value); }
		Common::Array<Common::Array<EnemyModel::Signal> > signals; Common::String error;
		TS_ASSERT(decodeEnemySignals(_data,signals,error)); TS_ASSERT_EQUALS(signals.size(),256U);
		if (signals.size()!=256 || signals[122].size()!=1) return;
		TS_ASSERT(signals[0].empty()); TS_ASSERT_EQUALS(signals[122][0].frame,16U);
		TS_ASSERT_EQUALS(signals[122][0].flags,3); TS_ASSERT_EQUALS(signals[122][0].sound,49);
		_data.push_back(0); TS_ASSERT(!decodeEnemySignals(_data,signals,error)); TS_ASSERT_EQUALS(signals[122][0].flags,3);
		_data.pop_back(); WRITE_LE_UINT32(_data.data()+8+122*4,2); TS_ASSERT(!decodeEnemySignals(_data,signals,error));
	}

	void testAuthoredEventFieldsAndReachDoNotCrossFloors() {
		using namespace Reevengi::HD;
		_data.clear(); _data.resize(36); memset(_data.data(),0,36);
		memcpy(_data.data(),"XFS",3); WRITE_LE_UINT16(_data.data()+4,15);
		WRITE_LE_UINT32(_data.data()+8,3); WRITE_LE_UINT32(_data.data()+16,3);
		const Field array[] = {{"mAutoDelete",3,1},{"mpArray",0xa002,4}};
		const Field event[] = {{"mAreaHitData",1,4},{"mType",4,1},{"mVal",4,1},{"mNo",5,2},{"mWork0",6,4},{"mWork1",6,4},{"mWork2",6,4}};
		const Field area[] = {{"mBe_flag",4,1},{"mType",4,1},{"mFloor",8,1},{"mHeight",4,1},{"mPointTbl",0x2040,8}};
		schema(0,array,2); schema(1,event,7); schema(2,area,5);
		WRITE_LE_UINT32(_data.data()+20,_data.size()-24);
		const uint root=node(0,0); scalar(1,1); word(1); const uint entry=node(1,1); word(1); const uint hit=node(2,2);
		scalar(1,1); scalar(17,1); scalar(0,1); scalar(0,1); points(); end(hit);
		scalar(9,1); scalar(0,1); scalar(2,2); scalar(1); scalar(2); scalar(3); end(entry); end(root);
		Common::Array<RoomEvent> events; Common::String error;
		TS_ASSERT(decodeRoomEvents(_data,events,error)); TS_ASSERT_EQUALS(events.size(),1U); if (events.empty()) return;
		TS_ASSERT_EQUALS(events[0].type,9U); TS_ASSERT_EQUALS(events[0].number,2U); TS_ASSERT_EQUALS(events[0].work[2],3U);
		// Height zero is unrestricted; a one-band fixture tests restrictions.
		TS_ASSERT(canReachEvent(events[0],Math::Vector3d(0,100,0),0));
		events[0].height = 1;
		TS_ASSERT(canReachEvent(events[0],Math::Vector3d(0,0,0),0));
		TS_ASSERT(canReachEvent(events[0],Math::Vector3d(120,0,0),float(-M_PI/2)));
		TS_ASSERT(!canReachEvent(events[0],Math::Vector3d(120,0,0),float(M_PI/2)));
		TS_ASSERT(!canReachEvent(events[0],Math::Vector3d(150,0,0),float(-M_PI/2)));
		TS_ASSERT(!canReachEvent(events[0],Math::Vector3d(0,100,0),0));
		events[0].areaType=16; TS_ASSERT(canReachEvent(events[0],Math::Vector3d(120,0,0),float(-M_PI/2)));
		TS_ASSERT(!canReachEvent(events[0],Math::Vector3d(120,0,0),float(M_PI/2)));
		events[0].areaType=0; TS_ASSERT(!canReachEvent(events[0],Math::Vector3d(0,0,0),0));
		events[0].areaType=17;
		events[0].enabled=false; TS_ASSERT(!canReachEvent(events[0],Math::Vector3d(0,0,0),0));
		_data.resize(_data.size()-1); TS_ASSERT(!decodeRoomEvents(_data,events,error)); TS_ASSERT(events.empty());
	}

	void testCameraRegionsFloorsAndPolygonEdges() {
		using namespace Reevengi::HD;
		Common::Array<CameraRegion> regions; Common::String error;
		TS_ASSERT(decodeCameraRegions(fixture(true), 3, regions, error));
		TS_ASSERT_EQUALS(regions.size(), 1U); if (regions.empty()) return;
		TS_ASSERT_EQUALS(selectCamera(regions, Math::Vector3d(0,203,0), 1), 2);
		TS_ASSERT_EQUALS(selectCamera(regions, Math::Vector3d(0,303,0), 1), 1);
		TS_ASSERT_EQUALS(selectCamera(regions, Math::Vector3d(200,203,0), 1), 1);
		TS_ASSERT(insidePolygon(regions[0].polygon, 100, 0));
		regions[0].floors = 0; // Empty masks are used for the dining ground floor.
		TS_ASSERT_EQUALS(selectCamera(regions,Math::Vector3d(0,0,0),1),2);
		TS_ASSERT_EQUALS(selectCamera(regions,Math::Vector3d(0,203,0),1),2);
		regions[0].enabled = false;
		TS_ASSERT_EQUALS(selectCamera(regions, Math::Vector3d(0,203,0), 1), 1);
	}

 void testCameraFloorBiasRestoresBothMansionUpperLandings() {
  using namespace Reevengi::HD;Common::Array<CameraRegion> regions;Common::String error;
  TS_ASSERT(decodeCameraRegions(fixture(true),14,regions,error));regions[0].cut=9;regions[0].floors=uint64(1)<<8;
  TS_ASSERT_EQUALS(selectCamera(regions,Math::Vector3d(0,399.6799f,0),8),9);
  TS_ASSERT_EQUALS(selectCamera(regions,Math::Vector3d(0,393.75f,0),8),9);
  TS_ASSERT_EQUALS(selectCamera(regions,Math::Vector3d(0,393.74f,0),8),8);
  TS_ASSERT_EQUALS(selectCamera(regions,Math::Vector3d(0,443.74f,0),8),9);
  TS_ASSERT_EQUALS(selectCamera(regions,Math::Vector3d(0,443.75f,0),8),8);
  regions[0].cut=8;regions[0].floors=uint64(1)<<7;
  TS_ASSERT_EQUALS(selectCamera(regions,Math::Vector3d(0,349.97382f,0),5),8);
  TS_ASSERT_EQUALS(selectCamera(regions,Math::Vector3d(0,343.74f,0),5),5);
  TS_ASSERT_EQUALS(selectCamera(regions,Math::Vector3d(0,0,0),5),5);
  regions[0].floors=0;regions[0].belowFloors=0;
  TS_ASSERT_EQUALS(selectCamera(regions,Math::Vector3d(0,399.6799f,0),5),8);
 }
	void testDoorDestinationAndFloorRange() {
		using namespace Reevengi::HD;
		Common::Array<RoomDoor> doors; Common::String error;
		TS_ASSERT(decodeDoors(fixture(false), doors, error));
		TS_ASSERT_EQUALS(doors.size(), 1U); if (doors.empty()) return;
		TS_ASSERT_EQUALS(doors[0].room, 5U); TS_ASSERT_EQUALS(doors[0].stage, 1U);
		TS_ASSERT_DELTA(doors[0].destination.y(), 203, 0.001f); TS_ASSERT_DELTA(doors[0].yaw, 1.5f, 0.001f);
		TS_ASSERT_EQUALS(nearbyDoor(doors, Math::Vector3d(0,203,0)), 0);
		TS_ASSERT_EQUALS(nearbyDoor(doors, Math::Vector3d(0,400,0)), -1);
		TS_ASSERT_EQUALS(nearbyDoor(doors, Math::Vector3d(101,203,0)), -1);
	}
	void testOriginalAreaHeightZeroAndExclusiveUpperBand() {
		using namespace Reevengi::HD;
		Common::Array<RoomDoor> doors; Common::String error;
		TS_ASSERT(decodeDoors(fixture(false),doors,error)); if (doors.empty()) return;
		RoomDoor &d = doors[0]; d.floor = -1; d.height = 0;
		for (float y : {-200.0f,0.0f,203.0f,700.0f}) TS_ASSERT_EQUALS(nearbyDoor(doors,Math::Vector3d(0,y,0)),0);
		d.floor = 4; d.height = 2;
		TS_ASSERT_EQUALS(nearbyDoor(doors,Math::Vector3d(0,193.0f,0)),-1);
		TS_ASSERT_EQUALS(nearbyDoor(doors,Math::Vector3d(0,194.0f,0)),0);
		TS_ASSERT_EQUALS(nearbyDoor(doors,Math::Vector3d(0,293.0f,0)),0);
		TS_ASSERT_EQUALS(nearbyDoor(doors,Math::Vector3d(0,294.0f,0)),-1);
		d.floor = -1; d.height = 1;
		TS_ASSERT_EQUALS(nearbyDoor(doors,Math::Vector3d(0,-100,0)),0);
		TS_ASSERT_EQUALS(nearbyDoor(doors,Math::Vector3d(0,-50,0)),-1);
	}
	void testOriginalDoorProbeRequiresFacingAndDoesNotMoveActor() {
		using namespace Reevengi::HD;
		Common::Array<RoomDoor> doors; Common::String error;
		TS_ASSERT(decodeDoors(fixture(false),doors,error)); if (doors.empty()) return;
		const Math::Vector3d actor(0,203,-150);
		TS_ASSERT_EQUALS(nearbyDoor(doors,actor),-1);
		TS_ASSERT_EQUALS(facingDoor(doors,actor,0),0);
		TS_ASSERT_EQUALS(facingDoor(doors,actor,float(M_PI)),-1);
		TS_ASSERT_EQUALS(facingDoor(doors,Math::Vector3d(0,203,-156),0),-1);
		TS_ASSERT_EQUALS(facingDoor(doors,Math::Vector3d(0,400,-150),0),-1);
		TS_ASSERT_EQUALS(actor.z(),-150.0f);
	}

	void testScriptDrivenCameraTableCanHaveNoSwitchRegions() {
		using namespace Reevengi::HD;auto data=fixture(true);
		const uint start=READ_LE_UINT32(data.data()+20)+24;
		WRITE_LE_UINT32(data.data()+start+48,0);
		Common::Array<CameraRegion> regions;Common::String error;
		TS_ASSERT(decodeCameraRegions(data,3,regions,error));TS_ASSERT(regions.empty());
		TS_ASSERT_EQUALS(selectCamera(regions,Math::Vector3d(),2),2);
	}
	void testMalformedRoomObjectsFailWithoutPartialResults() {
		for (uint mode = 0; mode < 7; ++mode) {
			Common::Array<byte> data = fixture(true);
			const uint start = READ_LE_UINT32(data.data() + 20) + 24;
			if (mode == 0) data.resize(27);
			if (mode == 1) WRITE_LE_UINT32(data.data() + 20, 0xfffffff0U);
			if (mode == 2) WRITE_LE_UINT32(data.data() + start + 4, 0xffffffffU);
			if (mode == 3) data[start] = 0; // Unsupported reference tag.
			if (mode == 4) WRITE_LE_UINT32(data.data() + data.size() - 4, 0x7fc00000);
			if (mode == 5) WRITE_LE_UINT32(data.data() + 8, 100);
			if (mode == 6) WRITE_LE_UINT32(data.data() + start + 48, 2); // mCuts exceeds the array.
			Common::Array<Reevengi::HD::CameraRegion> regions; Common::String error;
			TS_ASSERT(!Reevengi::HD::decodeCameraRegions(data,3,regions,error)); TS_ASSERT(regions.empty());
		}
		Common::Array<Reevengi::HD::CameraRegion> regions; Common::String error;
		TS_ASSERT(!Reevengi::HD::decodeCameraRegions(fixture(true),2,regions,error));
	}

 void testAuthoredWallNormalAllowsOriginalDoorArrivalIntoRoomButBlocksExit(){
  using namespace Reevengi::HD;SceneMesh mesh;
  for(const auto&p:{Math::Vector3d(-100,0,-100),Math::Vector3d(100,0,-100),Math::Vector3d(100,0,100),Math::Vector3d(-100,0,100),Math::Vector3d(-100,0,0),Math::Vector3d(100,0,0),Math::Vector3d(-100,200,0),Math::Vector3d(100,200,0)})mesh.vertices.push_back(p);
  const uint ids[][3]={{0,2,1},{0,3,2},{4,6,5},{5,6,7}};
  for(uint i=0;i<4;++i){SceneTriangle t;for(uint k=0;k<3;++k)t.vertex[k]=ids[i][k];t.surfaceNormal=i<2?Math::Vector3d(0,1,0):Math::Vector3d(0,0,-1);mesh.triangles.push_back(t);}
  Math::Vector3d feet(0,0,5);
  for(uint i=0;i<15;++i)TS_ASSERT(moveInRoom(mesh,feet,Math::Vector3d(0,0,-3)));
  TS_ASSERT_DELTA(feet.z(),-40.f,.001f);
  moveInRoom(mesh,feet,Math::Vector3d(0,0,100));TS_ASSERT(feet.z()<=-19.999f);
 }

	void testNavigationStaysOnFloorAndSlidesAlongWalls() {
		using namespace Reevengi::HD;
		SceneMesh mesh;
		quad(mesh,Math::Vector3d(-200,0,-200),Math::Vector3d(200,0,-200),Math::Vector3d(200,0,200),Math::Vector3d(-200,0,200),true);
		quad(mesh,Math::Vector3d(100,0,-200),Math::Vector3d(100,0,200),Math::Vector3d(100,200,200),Math::Vector3d(100,200,-200),false);
		Math::Vector3d position(0,0,0);
		TS_ASSERT(moveInRoom(mesh,position,Math::Vector3d(150,0,50),20));
		TS_ASSERT_LESS_THAN_EQUALS(position.x(),80.01f); TS_ASSERT_DELTA(position.z(),50,0.1f);
		TS_ASSERT_DELTA(position.y(),0,0.001f);
		const Math::Vector3d previous = position;
		moveInRoom(mesh,position,Math::Vector3d(0,0,500),20);
		TS_ASSERT_LESS_THAN_EQUALS(position.z(),200.01f);
		TS_ASSERT_LESS_THAN(previous.z(),position.z());
	}

	void testNavigationRampAndSeparateLevels() {
		using namespace Reevengi::HD;
		SceneMesh mesh;
		// The flat floor continues underneath the ramp, as in r106's SBC.
		quad(mesh,Math::Vector3d(-100,0,-100),Math::Vector3d(100,0,-100),Math::Vector3d(100,0,200),Math::Vector3d(-100,0,200),true);
		quad(mesh,Math::Vector3d(-100,0,0),Math::Vector3d(100,0,0),Math::Vector3d(100,100,200),Math::Vector3d(-100,100,200),true);
		quad(mesh,Math::Vector3d(-100,500,0),Math::Vector3d(100,500,0),Math::Vector3d(100,500,200),Math::Vector3d(-100,500,200),true);
		Math::Vector3d position(0,0,-50);
		TS_ASSERT(moveInRoom(mesh,position,Math::Vector3d(0,0,200)));
		TS_ASSERT_DELTA(position.z(),150,0.01f); TS_ASSERT_DELTA(position.y(),75,0.01f);
		float y;
		TS_ASSERT(floorHeight(mesh,0,150,500,35,40,y)); TS_ASSERT_DELTA(y,500,0.01f);
		TS_ASSERT(!floorHeight(mesh,0,150,300,35,40,y));
	}
	void testNavigationConsumesPartialStepToFloorEdge() {
		using namespace Reevengi::HD;
		SceneMesh mesh;
		quad(mesh,Math::Vector3d(-100,0,-100),Math::Vector3d(100,0,-100),Math::Vector3d(100,0,100),Math::Vector3d(-100,0,100),true);
		for(float direction:{-1.f,1.f}){
			Math::Vector3d feet;
			TS_ASSERT(moveInRoom(mesh,feet,Math::Vector3d(direction*137,0,0)));
			TS_ASSERT_DELTA(feet.x(),direction*100,.005f);
			TS_ASSERT_DELTA(feet.y(),0,.001f);
			moveInRoom(mesh,feet,Math::Vector3d(direction*20,0,0));
			TS_ASSERT_DELTA(feet.x(),direction*100,.005f);
		}
	}
	void testCabinPickupUsesBoundForwardSegmentAndHeight() {
		using namespace Reevengi::HD;
		RoomEvent area;area.enabled=true;area.areaType=0x51;area.floor=2;
		area.polygon.push_back(Math::Vector2d(-10,40));area.polygon.push_back(Math::Vector2d(-10,45));
		area.polygon.push_back(Math::Vector2d(10,45));area.polygon.push_back(Math::Vector2d(10,40));
		// The55-unit endpoint is beyond this narrow region; its segment crosses.
		TS_ASSERT(canReachWorldPickup(3,20,area,Math::Vector3d(0,100,0),0));
		TS_ASSERT(!canReachWorldPickup(3,20,area,Math::Vector3d(0,100,-16),0));
		TS_ASSERT(!canReachWorldPickup(3,20,area,Math::Vector3d(0,100,0),float(M_PI)));
		area.height=1;TS_ASSERT(!canReachWorldPickup(3,20,area,Math::Vector3d(0,0,0),0));
		area.height=0;TS_ASSERT(canReachWorldPickup(3,20,area,Math::Vector3d(0,0,0),0));
		area.enabled=false;TS_ASSERT(!canReachWorldPickup(3,20,area,Math::Vector3d(0,100,0),0));
	}
};
