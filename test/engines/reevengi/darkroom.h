#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/darkroomstate.h"
class HDDarkRoomTestSuite : public CxxTest::TestSuite {
public:
	void testOriginalShelfBoxBlocksItsClosedOpeningAndMovesWithTheObject() {
		using namespace Reevengi::HD;SceneMesh floor;floor.minimum=Math::Vector3d(-1000,0,-1000);floor.maximum=Math::Vector3d(1000,500,1000);
		for(const Math::Vector3d &v:{Math::Vector3d(-1000,0,-1000),Math::Vector3d(1000,0,-1000),Math::Vector3d(1000,0,1000),Math::Vector3d(-1000,0,1000)})floor.vertices.push_back(v);
		for(uint half=0;half<2;++half){SceneTriangle t;t.vertex[0]=0;t.vertex[1]=half ? 2 : 1;t.vertex[2]=half ? 3 : 2;t.surfaceNormal=Math::Vector3d(0,1,0);floor.triangles.push_back(t);}
		SceneMesh closed=floor;const Math::Vector3d shelf(-282.060028f,0,19.838001f);TS_ASSERT(appendDarkShelfBody(closed,shelf));
		Math::Vector3d feet(-254,0,140);moveInRoom(closed,feet,Math::Vector3d(0,0,-120));TS_ASSERT(feet.z()>115);
		SceneMesh moved=floor;TS_ASSERT(appendDarkShelfBody(moved,Math::Vector3d(shelf.x(),0,-63)));
		Math::Vector3d lane(-200,0,60);moveInRoom(moved,lane,Math::Vector3d(-130,0,0));TS_ASSERT(lane.x()<-320);
		lane=Math::Vector3d(-200,0,60);moveInRoom(closed,lane,Math::Vector3d(-130,0,0));TS_ASSERT(lane.x()>-220);
	}
	void testLightPublishesOneSwitchAtBlackThenReturnsWithoutReplaying() {
		using namespace Reevengi::HD;DarkRoomLighting state;bool change=true;
		TS_ASSERT(beginDarkRoomLighting(state));TS_ASSERT(!beginDarkRoomLighting(state));
		TS_ASSERT(advanceDarkRoomLighting(state,0,change));TS_ASSERT(!change);TS_ASSERT_EQUALS(state.brightness(),1);
		TS_ASSERT(advanceDarkRoomLighting(state,14,change));TS_ASSERT(!state.lit);TS_ASSERT(!change);
		TS_ASSERT(advanceDarkRoomLighting(state,1,change));TS_ASSERT(change);TS_ASSERT(state.lit);TS_ASSERT(state.busy());TS_ASSERT_EQUALS(state.brightness(),0);
		TS_ASSERT(advanceDarkRoomLighting(state,5,change));TS_ASSERT(!change);TS_ASSERT_DELTA(state.brightness(),0.5f,0.000001f);
		TS_ASSERT(advanceDarkRoomLighting(state,5,change));TS_ASSERT(!state.busy());TS_ASSERT_EQUALS(state.brightness(),1);TS_ASSERT(!beginDarkRoomLighting(state));
	}
	void testResourcePairsAndEventRewriteConserveUnrelatedEventsAndRejectWrongProfiles() {
		using namespace Reevengi::HD;Common::Array<RoomEvent> events;events.resize(11);
		for(RoomEvent &e:events)e.enabled=true;
		events[0].type=11;events[0].number=77;events[0].areaType=16;
		events[1].type=4;events[1].number=65;events[4].type=4;events[4].number=84;
		events[5].type=events[7].type=events[9].type=10;events[5].number=events[7].number=1;events[9].number=2;events[9].areaType=17;
		events[6].work[1]=123;Common::String error;
		TS_ASSERT(configureDarkRoomEvents(events,false,error));TS_ASSERT(events[0].enabled);TS_ASSERT(!events[1].enabled);TS_ASSERT(!events[10].enabled);
		TS_ASSERT(configureDarkRoomEvents(events,true,error));TS_ASSERT(!events[0].enabled);TS_ASSERT(!events[9].enabled);TS_ASSERT(events[1].enabled);TS_ASSERT(events[4].enabled);TS_ASSERT_EQUALS(events[7].number,0);
		TS_ASSERT_EQUALS(events[6].work[1],123U);TS_ASSERT(events[6].enabled);
		for(uint i=0;i<6;++i){TS_ASSERT_EQUALS(darkRoomScreen(i,false),(i+3)%6);TS_ASSERT_EQUALS(darkRoomScreen(i,true),i);}
		TS_ASSERT_EQUALS(darkRoomScreen(7,false),7U);
		events[0].number=78;events[1].enabled=false;TS_ASSERT(!configureDarkRoomEvents(events,true,error));TS_ASSERT(!events[1].enabled);
	}
};
