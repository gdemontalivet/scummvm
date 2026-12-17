#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/doortransition.h"
#include "engines/reevengi/hd/sound.h"

class HDDoorTransitionTestSuite : public CxxTest::TestSuite {
public:
	void testRetailClockKeepsFullElapsedTimeAndPausesWithoutCatchUp() {
		using namespace Reevengi::HD;DoorPlaybackClock clock;TS_ASSERT(clock.start(181));
		TS_ASSERT(clock.advance(250,false));TS_ASSERT_EQUALS(clock.elapsedMs(),250U);TS_ASSERT_DELTA(clock.frame(),7.5f,.00001f);
		TS_ASSERT(!clock.advance(2000,true));TS_ASSERT_EQUALS(clock.elapsedMs(),250U);
		clock.advance(0xffffffff,false);TS_ASSERT(clock.finished());TS_ASSERT_EQUALS(clock.elapsedMs(),6000U);TS_ASSERT_EQUALS(clock.frame(),180);
		TS_ASSERT(!clock.start(0));TS_ASSERT(clock.start(1));TS_ASSERT(clock.finished());
	}
	void testRetailClockDoesNotDependOnRendererCadence() {
		using namespace Reevengi::HD;DoorPlaybackClock a,b;a.start(181);b.start(181);
		for(uint i=0;i<500;++i)a.advance(7,false);for(uint i=0;i<14;++i)b.advance(250,false);
		TS_ASSERT_EQUALS(a.elapsedMs(),b.elapsedMs());TS_ASSERT_EQUALS(a.frame(),b.frame());TS_ASSERT_EQUALS(a.frame(),105);
	}
	void testOriginalDoorOpensWithNextCueAtHalfSeTimeAndClosesAtEnd() {
		using namespace Reevengi::HD;RetailDoorTransition door;door.kind=2;door.cue=114;door.soundFrame=177;DoorAudioState state;Common::Array<uint> cues;
		TS_ASSERT(doorAudioCues(door,0,180,false,state,cues));TS_ASSERT(cues.empty());
		TS_ASSERT(doorAudioCues(door,87.99f,180,false,state,cues));TS_ASSERT(cues.empty());
		TS_ASSERT(doorAudioCues(door,88,180,false,state,cues));TS_ASSERT_EQUALS(cues.size(),1U);TS_ASSERT_EQUALS(cues[0],115U);
		TS_ASSERT(doorAudioCues(door,89,180,false,state,cues));TS_ASSERT(cues.empty());
		TS_ASSERT(doorAudioCues(door,180,180,true,state,cues));TS_ASSERT_EQUALS(cues.size(),1U);TS_ASSERT_EQUALS(cues[0],114U);
		TS_ASSERT(doorAudioCues(door,180,180,true,state,cues));TS_ASSERT(cues.empty());
	}
	void testStalledDoorCrossesMarkerOnceAndZeroTimeUsesSourceFallback() {
		using namespace Reevengi::HD;RetailDoorTransition door;door.cue=82;door.soundFrame=156;DoorAudioState state;Common::Array<uint> cues;
		doorAudioCues(door,70,180,false,state,cues);TS_ASSERT(cues.empty());doorAudioCues(door,95,180,false,state,cues);TS_ASSERT_EQUALS(cues[0],83U);
		doorAudioCues(door,95,180,false,state,cues);TS_ASSERT(cues.empty());door.soundFrame=0;state=DoorAudioState();
		doorAudioCues(door,107.99f,180,false,state,cues);TS_ASSERT(cues.empty());doorAudioCues(door,108,180,false,state,cues);TS_ASSERT_EQUALS(cues[0],83U);
	}
	void testStairCueCadenceAndSpecialPassageKeepTheirOriginalBranches() {
		using namespace Reevengi::HD;RetailDoorTransition door;door.kind=3;door.cue=156;door.soundFrame=169;DoorAudioState state;Common::Array<uint> cues;
		doorAudioCues(door,89,180,false,state,cues);TS_ASSERT(cues.empty());doorAudioCues(door,91,180,false,state,cues);TS_ASSERT_EQUALS(cues[0],157U);
		doorAudioCues(door,91.5f,180,false,state,cues);TS_ASSERT(cues.empty());doorAudioCues(door,122,180,false,state,cues);TS_ASSERT_EQUALS(cues[0],156U);
		door.flags=3;doorAudioCues(door,180,180,true,state,cues);TS_ASSERT_EQUALS(cues.back(),0x4fU);
		door=RetailDoorTransition();door.kind=2;door.stage=3;door.room=5;door.destinationStage=5;door.destinationRoom=0;state=DoorAudioState();
		doorAudioCues(door,81,180,false,state,cues);TS_ASSERT(cues.empty());doorAudioCues(door,140,180,false,state,cues);TS_ASSERT_EQUALS(cues.size(),2U);TS_ASSERT_EQUALS(cues[0],0xfaU);TS_ASSERT_EQUALS(cues[1],0xe3U);
		doorAudioCues(door,180,180,true,state,cues);TS_ASSERT_EQUALS(cues[0],0xe2U);
	}
	void testSilentDoorSentinelAndInvalidFramesDoNotReleaseAudio() {
		using namespace Reevengi::HD;RetailDoorTransition door;door.soundFrame=0xffff;DoorAudioState state;Common::Array<uint> cues;
		TS_ASSERT(doorAudioCues(door,180,180,true,state,cues));TS_ASSERT(cues.empty());
		state=DoorAudioState();TS_ASSERT(!doorAudioCues(door,-1,180,false,state,cues));TS_ASSERT(!state.finished);TS_ASSERT_EQUALS(state.phase,0U);
	}
	void testTimelinePausesAndCommitsOnlyBehindBlack() {
		using namespace Reevengi::HD;
		DoorTransition clock; TS_ASSERT(!clock.active()); TS_ASSERT(clock.start()); TS_ASSERT(!clock.start());
		TS_ASSERT(clock.advance(680,false)); TS_ASSERT_EQUALS(clock.elapsedMs(),680U);
		TS_ASSERT(!clock.advance(2000,true)); TS_ASSERT_EQUALS(clock.elapsedMs(),680U); TS_ASSERT(!clock.needsCommit());
		TS_ASSERT(clock.advance(DoorTransition::kCommitTime-681,false)); TS_ASSERT(!clock.needsCommit());
		TS_ASSERT(clock.advance(1,false)); TS_ASSERT(clock.needsCommit()); TS_ASSERT_EQUALS(DoorTransition::frame(clock.elapsedMs()).brightness,0);
		clock.commit(); TS_ASSERT(!clock.needsCommit()); TS_ASSERT(clock.active());
		clock.advance(DoorTransition::kDuration-DoorTransition::kCommitTime,false); TS_ASSERT(!clock.active()); TS_ASSERT_EQUALS(DoorTransition::frame(clock.elapsedMs()).brightness,1);
	}
	void testLargeElapsedSkipAndCancellationCannotLoseCommit() {
		using namespace Reevengi::HD;
		DoorTransition clock; clock.start(); clock.advance(0xffffffff,false);
		TS_ASSERT(clock.active()); TS_ASSERT(clock.needsCommit()); TS_ASSERT_EQUALS(clock.elapsedMs(),uint(DoorTransition::kDuration));
		clock.commit(); TS_ASSERT(!clock.active());
		clock.start(); clock.skip(); TS_ASSERT_EQUALS(clock.elapsedMs(),uint(DoorTransition::kCommitTime)); TS_ASSERT(clock.needsCommit());
		clock.cancel(); TS_ASSERT(!clock.active()); TS_ASSERT(!clock.needsCommit());
	}
	void testLatchSwingAndCameraApproachAreSeparate() {
		using namespace Reevengi::HD;
		TS_ASSERT_EQUALS(DoorTransition::frame(500).rightAngle,0);
		const DoorTransitionFrame middle = DoorTransition::frame(1380), open = DoorTransition::frame(2080);
		TS_ASSERT_DELTA(middle.rightAngle,50*M_PI/180.0,0.001f); TS_ASSERT_EQUALS(middle.approach,0);
		TS_ASSERT_DELTA(open.rightAngle,100*M_PI/180.0,0.001f); TS_ASSERT_EQUALS(open.approach,0);
		TS_ASSERT_EQUALS(DoorTransition::frame(DoorTransition::kApproachStart).approach,0);
		TS_ASSERT_EQUALS(DoorTransition::frame(DoorTransition::kApproachEnd).approach,1);
		TS_ASSERT(!DoorTransition::frame(100).doorView); TS_ASSERT(DoorTransition::frame(500).doorView);
		TS_ASSERT(!DoorTransition::frame(DoorTransition::kCommitTime).doorView);
	}
	void testThresholdCrossingEndsGentlyWithoutChangingDoorSwing() {
		using namespace Reevengi::HD;
		TS_ASSERT(DoorTransition::kApproachEnd-DoorTransition::kApproachStart >= 1400);
		TS_ASSERT(DoorTransition::kFadeStart < DoorTransition::kApproachEnd);
		TS_ASSERT_DELTA(DoorTransition::frame(DoorTransition::kApproachStart).rightAngle,100*M_PI/180.0,0.001f);
		float previous = 0;
		for (uint t = DoorTransition::kApproachStart; t <= DoorTransition::kApproachEnd; t += 20) {
			const float a = DoorTransition::frame(t).approach;
			TS_ASSERT(a >= previous && a <= 1); previous = a;
		}
		const float final = DoorTransition::frame(DoorTransition::kApproachEnd).approach;
		const float before = DoorTransition::frame(DoorTransition::kApproachEnd-200).approach;
		// Projected door size scales as 1/cameraZ. Its last 200 ms must not
		// reproduce the old sudden zoom, even though the camera is very close.
		const float finalZoom = 520/(520-485*final), beforeZoom = 520/(520-485*before);
		TS_ASSERT((finalZoom-beforeZoom)/finalZoom < 0.06f);
		TS_ASSERT_EQUALS(DoorTransition::frame(DoorTransition::kCommitTime).brightness,0);
	}
	void testActualRasterLeavesLeftFixedAndOpensOnlyRight() {
		using namespace Reevengi::HD;
		Graphics::Surface hall,closed,opened; const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		hall.create(800,600,format); closed.create(800,600,format); opened.create(800,600,format);
		hall.fillRect(hall.getRect(),format.RGBToColor(70,45,25));
		hall.fillRect(Common::Rect(365,136,474,470),format.RGBToColor(160,40,25));
		hall.fillRect(Common::Rect(474,136,574,470),format.RGBToColor(200,170,60));
		DoorTransitionArt art; TS_ASSERT(art.initialize(hall));
		TS_ASSERT(art.draw(closed,DoorTransition::frame(680))); TS_ASSERT(art.draw(opened,DoorTransition::frame(1980)));
		uint leftChanged = 0, leftLit = 0, rightChanged = 0;
		for (uint y = 200; y < 500; ++y) for (uint x = 300; x < 385; ++x) {
			const uint32 a = READ_UINT32(closed.getBasePtr(x,y)), b = READ_UINT32(opened.getBasePtr(x,y));
			if (a != b) ++leftChanged; if (a != format.RGBToColor(0,0,0)) ++leftLit;
		}
		for (uint y = 200; y < 500; ++y) for (uint x = 410; x < 505; ++x)
			if (READ_UINT32(closed.getBasePtr(x,y)) != READ_UINT32(opened.getBasePtr(x,y))) ++rightChanged;
		TS_ASSERT_EQUALS(leftChanged,0U); TS_ASSERT(leftLit > 20000); TS_ASSERT(rightChanged > 20000);
		// No decorative top or architectural surround may remain on black.
		uint surroundLit = 0;
		for (uint y = 0; y < 600; ++y) for (uint x = 0; x < 800; ++x) {
			if (y >= 100 && y < 500 && x >= 279 && x <= 521) continue;
			if (READ_UINT32(closed.getBasePtr(x,y)) != format.RGBToColor(0,0,0)) ++surroundLit;
		}
		TS_ASSERT_EQUALS(surroundLit,0U);
		hall.free(); closed.free(); opened.free();
	}
};
