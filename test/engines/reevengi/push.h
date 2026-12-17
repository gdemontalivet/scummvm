#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/push.h"
class HDPushTestSuite : public CxxTest::TestSuite {
public:
	void testOriginalPushPhasesAlsoDriveBothBookcaseXFaces() {
		using namespace Reevengi::HD;float travel[2]={};
		for(uint side=0;side<2;++side){const uint direction=side ? 3 : 1;ShelfPushState state;Math::Vector3d delta;
			for(uint i=0;i<49;++i)TS_ASSERT(advanceShelfPush(state,1,true,direction,false,delta));
			TS_ASSERT_EQUALS(state.phase,3U);TS_ASSERT_EQUALS(state.motion,4U);TS_ASSERT_EQUALS(state.direction,direction);
			for(uint i=0;i<40;++i){TS_ASSERT(advanceShelfPush(state,1,true,direction,false,delta));travel[side]+=delta.x();TS_ASSERT_EQUALS(delta.y(),0);TS_ASSERT_EQUALS(delta.z(),0);}
			const float frame=state.frame;delta=Math::Vector3d(1,2,3);TS_ASSERT(!advanceShelfPush(state,1,true,5,false,delta));TS_ASSERT_EQUALS(state.frame,frame);TS_ASSERT_EQUALS(delta,Math::Vector3d(1,2,3));
		}
		TS_ASSERT(travel[0]<-40);TS_ASSERT_EQUALS(travel[0],-travel[1]);
	}
	void testContactStartsAfterDwellAndEarlyReleaseReversesWithoutMovingShelf() {
		using namespace Reevengi::HD;const ShelfBody body;const Math::Vector3d shelf(-282.060028f,0,19.838001f);
		const Math::Vector3d feet=shelf+Math::Vector3d(body.center.x(),0,body.center.z()+body.halfZ+30);
		TS_ASSERT_EQUALS(darkShelfContact(shelf,feet,float(M_PI)),2U);TS_ASSERT_EQUALS(darkShelfContact(shelf,feet,0),0U);
		TS_ASSERT_EQUALS(darkShelfContact(shelf,feet+Math::Vector3d(100,0,0),float(M_PI)),0U);
		ShelfPushState state;Math::Vector3d delta;
		for(uint i=0;i<14;++i){TS_ASSERT(advanceShelfPush(state,1,true,2,false,delta));TS_ASSERT(!state.active());TS_ASSERT_EQUALS(delta.length(),0);}
		TS_ASSERT(advanceShelfPush(state,1,true,2,false,delta));TS_ASSERT(state.active());TS_ASSERT_EQUALS(state.motion,3U);
		for(uint i=0;i<6;++i)TS_ASSERT(advanceShelfPush(state,1,true,2,false,delta));
		TS_ASSERT(advanceShelfPush(state,1,false,2,false,delta));TS_ASSERT(state.reverse);TS_ASSERT_EQUALS(state.motion,3U);
		for(uint i=0;i<6;++i){TS_ASSERT(advanceShelfPush(state,1,false,2,false,delta));TS_ASSERT_EQUALS(delta.length(),0);}
		TS_ASSERT(!state.active());
	}
	void testPushLoopUsesAuthoredCurveReleaseMotionAndBothAllowedDirections() {
		using namespace Reevengi::HD;float travel[2]={};
		for(uint side=0;side<2;++side){ShelfPushState state;Math::Vector3d delta;const uint direction=side ? 4 : 2;
			for(uint i=0;i<15+33+1;++i)TS_ASSERT(advanceShelfPush(state,1,true,direction,false,delta));
			TS_ASSERT_EQUALS(state.motion,4U);TS_ASSERT_EQUALS(state.phase,3U);
			for(uint i=0;i<40;++i){TS_ASSERT(advanceShelfPush(state,1,true,direction,false,delta));travel[side]+=delta.z();TS_ASSERT_EQUALS(delta.x(),0);}
			TS_ASSERT(advanceShelfPush(state,1,false,direction,false,delta));TS_ASSERT_EQUALS(state.phase,4U);
			TS_ASSERT(advanceShelfPush(state,1,false,direction,false,delta));TS_ASSERT_EQUALS(state.motion,5U);TS_ASSERT_EQUALS(state.phase,5U);
			for(uint i=0;i<41;++i){TS_ASSERT(advanceShelfPush(state,1,false,0,false,delta));TS_ASSERT_EQUALS(delta.length(),0);}
			TS_ASSERT(!state.active());
		}
		TS_ASSERT(travel[0]<-40);TS_ASSERT_EQUALS(travel[0],-travel[1]);
	}
	void testOriginalPushCurveRetainsAxesDeadTailAndCountBoundary() {
		using namespace Reevengi::HD;PushMotionSample s;s.units=1;s.playerPhase=3;s.frame=13;
		for(uint direction=1;direction<=4;++direction){s.direction=direction;Math::Vector3d delta;TS_ASSERT(shelfMotionDelta(s,delta));
			TS_ASSERT_EQUALS(delta.y(),0);TS_ASSERT_DELTA(delta.length(),4.698696136474609375f,0.000001f);
			if(direction==1 || direction==3){TS_ASSERT_EQUALS(delta.z(),0);TS_ASSERT_EQUALS(delta.x()>0,direction==3);}
			else{TS_ASSERT_EQUALS(delta.x(),0);TS_ASSERT_EQUALS(delta.z()>0,direction==4);}
		}
		s.direction=2;s.frame=22;Math::Vector3d delta;TS_ASSERT(shelfMotionDelta(s,delta));TS_ASSERT_EQUALS(delta.length(),0);
		s.frame=41;TS_ASSERT(shelfMotionDelta(s,delta));TS_ASSERT_EQUALS(delta.z(),-0.0986957550048828125f);
		s.frames=50;s.frame=41;TS_ASSERT(shelfMotionDelta(s,delta));TS_ASSERT_EQUALS(delta.z(),-0.0986957550048828125f);
		s.frame=42;TS_ASSERT(shelfMotionDelta(s,delta));TS_ASSERT_EQUALS(delta.length(),0);
	}
	void testHoldThresholdAbsenceAndCancelledContactDoNotStartEarly() {
		using namespace Reevengi::HD;float clock=0;bool ready=true;
		for(uint i=0;i<29;++i){TS_ASSERT(advanceShelfDwell(clock,0.5f,true,true,ready));TS_ASSERT(!ready);}
		TS_ASSERT(advanceShelfDwell(clock,0.5f,true,true,ready));TS_ASSERT(ready);TS_ASSERT_EQUALS(clock,15);
		TS_ASSERT(advanceShelfDwell(clock,3,false,false,ready));TS_ASSERT_EQUALS(clock,15);TS_ASSERT(!ready);
		TS_ASSERT(advanceShelfDwell(clock,3,true,false,ready));TS_ASSERT_EQUALS(clock,0);TS_ASSERT(!ready);
		clock=7;ready=true;TS_ASSERT(!advanceShelfDwell(clock,HUGE_VALF,true,true,ready));TS_ASSERT_EQUALS(clock,7);TS_ASSERT(ready);
	}
	void testOnlyActivePushPhasesMoveAndMalformedSamplesPreserveTheResult() {
		using namespace Reevengi::HD;PushMotionSample s;s.units=3;s.direction=2;s.frame=12;Math::Vector3d delta;
		for(uint phase=0;phase<6;++phase){s.playerPhase=phase;TS_ASSERT(shelfMotionDelta(s,delta));TS_ASSERT_EQUALS(delta.length()>0,phase>=2 && phase<=4);}
		s.playerPhase=3;s.externallyMoved=true;TS_ASSERT(shelfMotionDelta(s,delta));TS_ASSERT_EQUALS(delta.length(),0);
		s.externallyMoved=false;s.playerPresent=false;TS_ASSERT(shelfMotionDelta(s,delta));TS_ASSERT_EQUALS(delta.length(),0);
		s.playerPresent=true;s.direction=0;delta=Math::Vector3d(1,2,3);TS_ASSERT(!shelfMotionDelta(s,delta));TS_ASSERT_EQUALS(delta,Math::Vector3d(1,2,3));
	}
};
