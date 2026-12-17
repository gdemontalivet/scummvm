#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/subtitle.h"
class HDSubtitleTestSuite : public CxxTest::TestSuite {
public:
	void testChoiceRequiresAnOwnerAndKeepsTheFinalTimedPageVisible() {
		using namespace Reevengi::HD; SubtitleProgram program; SubtitleCaption caption; Common::String error;
		const char *offer="I can help.<TIME 2><PAGE>Want treatment?<TIME 3>\n<YN>";
		TS_ASSERT(!compileSubtitle(offer,program,error));
		TS_ASSERT(compileSubtitle(offer,program,error,true)); TS_ASSERT(program.choice); TS_ASSERT(beginSubtitleCaption(program,caption));
		for (uint i=0;i<40;++i) TS_ASSERT(advanceSubtitleCaption(program,1,caption));
		TS_ASSERT_EQUALS(caption.text.phase,0U); TS_ASSERT(caption.visible);
		TS_ASSERT_EQUALS(subtitleText(program,caption.text).encode(),"Want treatment?\n");
		const uint size=program.tokens.size();
		for (const char *bad:{"Question?<YN><YN>","Question?<YN>More","<SPD 1>Question?<YN></SPD>","<SPD 0>Question?<YN>","Question?<YN><TIME 2>"}) {
			TS_ASSERT(!compileSubtitle(bad,program,error,true)); TS_ASSERT_EQUALS(program.tokens.size(),size); TS_ASSERT(program.choice);
		}
		TS_ASSERT(compileSubtitle("<SPD 0>Let Rebecca treat your wounds?\r\n<YN></SPD>",program,error,true));
		TS_ASSERT(beginSubtitleCaption(program,caption)); for(uint i=0;i<8;++i) TS_ASSERT(advanceSubtitleCaption(program,1,caption));
		TS_ASSERT(caption.visible);TS_ASSERT_EQUALS(caption.text.phase,0U);
		TS_ASSERT(compileSubtitle("<SPD 0>Rebecca has treated your wounds.<TIME 180></SPD>",program,error,true));
		TS_ASSERT(!program.choice); TS_ASSERT(beginSubtitleCaption(program,caption));
		for(uint i=0;i<190;++i) TS_ASSERT(advanceSubtitleCaption(program,1,caption));
		TS_ASSERT(!caption.visible);
	}
	void testTimedWaitKeepsPageAndResumesOnAFollowingUpdate() {
		using namespace Reevengi::HD; SubtitleProgram program; SubtitleState state; Common::String error;
		TS_ASSERT(compileSubtitle("Alpha<TIME 2>Beta<TIME 1>",program,error)); TS_ASSERT(beginSubtitle(program,state));
		TS_ASSERT(advanceSubtitle(program,0,state)); TS_ASSERT_EQUALS(state.phase,2U); TS_ASSERT_EQUALS(state.timer,0);
		TS_ASSERT_EQUALS(subtitleText(program,state).encode(),"Alpha");
		TS_ASSERT(advanceSubtitle(program,1.75f,state)); TS_ASSERT_EQUALS(state.phase,2U);
		TS_ASSERT(advanceSubtitle(program,0.5f,state)); TS_ASSERT_EQUALS(state.phase,1U); TS_ASSERT_EQUALS(state.timer,0.25f);
		TS_ASSERT_EQUALS(subtitleText(program,state).encode(),"Alpha");
		TS_ASSERT(advanceSubtitle(program,0,state)); TS_ASSERT_EQUALS(subtitleText(program,state).encode(),"AlphaBeta"); TS_ASSERT_EQUALS(state.timer,0);
	}
	void testAutomaticPageAcknowledgementClearsThenTypesOnNextUpdate() {
		using namespace Reevengi::HD; SubtitleProgram program; SubtitleCaption caption; Common::String error;
		TS_ASSERT(compileSubtitle("Good...<TIME 1><PAGE><TIME 2>Richard needs you now.<TIME 1>",program,error)); TS_ASSERT(beginSubtitleCaption(program,caption));
		for (uint i=0;i<3;++i) TS_ASSERT(advanceSubtitleCaption(program,1,caption));
		TS_ASSERT_EQUALS(caption.text.phase,4U); TS_ASSERT_EQUALS(subtitleText(program,caption.text).encode(),"Good...");
		TS_ASSERT(advanceSubtitleCaption(program,1,caption)); TS_ASSERT_EQUALS(caption.text.phase,1U); TS_ASSERT(subtitleText(program,caption.text).empty());
		TS_ASSERT(advanceSubtitleCaption(program,1,caption)); TS_ASSERT_EQUALS(caption.text.phase,2U); TS_ASSERT_EQUALS(caption.text.timer,0);
		for (uint i=0;i<2;++i) TS_ASSERT(advanceSubtitleCaption(program,1,caption));
		TS_ASSERT(subtitleText(program,caption.text).empty());
		TS_ASSERT(advanceSubtitleCaption(program,1,caption)); TS_ASSERT_EQUALS(subtitleText(program,caption.text).encode(),"Richard needs you now.");
		for (uint i=0;i<5;++i) TS_ASSERT(advanceSubtitleCaption(program,1,caption));
		TS_ASSERT_EQUALS(caption.phase,7U); TS_ASSERT(!caption.visible); TS_ASSERT(subtitleText(program,caption.text).empty());
	}
	void testUnicodeAndMalformedCommandsPreservePublishedProgram() {
		using namespace Reevengi::HD; SubtitleProgram program; SubtitleState state; Common::String error;
		TS_ASSERT(compileSubtitle("Caf\xc3\xa9\r\nReady?<TIME 0>",program,error)); const uint before=program.tokens.size();
		for (const char *bad:{"<TIME -1>","<TIME 1000001>","<TIME 1x>","<TIME>","<PAGE", "<SE 3>","<CUT 4>","Bad\xff"}) {
			TS_ASSERT(!compileSubtitle(bad,program,error)); TS_ASSERT_EQUALS(program.tokens.size(),before);
		}
		TS_ASSERT(beginSubtitle(program,state)); TS_ASSERT(advanceSubtitle(program,0,state));
		TS_ASSERT_EQUALS(subtitleText(program,state).encode(),"Caf\xc3\xa9\nReady?");
		const uint cursor=state.cursor; TS_ASSERT(!advanceSubtitle(program,HUGE_VALF,state)); TS_ASSERT_EQUALS(state.cursor,cursor);
		state.timer=-1; TS_ASSERT(!advanceSubtitle(program,0,state)); TS_ASSERT_EQUALS(state.timer,-1); TS_ASSERT_EQUALS(state.cursor,cursor);
	}
	void testTypingAndForcedRevealRetainOriginalCounterArithmetic() {
		using namespace Reevengi::HD; SubtitleProgram program; SubtitleState state; Common::String error;
		TS_ASSERT(compileSubtitle("abc<TIME 0>",program,error)); TS_ASSERT(beginSubtitle(program,state)); state.typing=2;
		TS_ASSERT(advanceSubtitle(program,-3,state)); TS_ASSERT_EQUALS(state.shown,1U); TS_ASSERT_EQUALS(state.timer,1);
		state.flags|=0x800;
		TS_ASSERT(advanceSubtitle(program,0,state)); TS_ASSERT_EQUALS(state.shown,3U); TS_ASSERT_EQUALS(state.phase,2U); TS_ASSERT_EQUALS(state.timer,0);
		TS_ASSERT_EQUALS(state.flags&0x800,0U);
	}
};
