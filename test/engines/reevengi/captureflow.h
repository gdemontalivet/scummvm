#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/capture.h"
class HDCaptureFlowTestSuite : public CxxTest::TestSuite {
	Common::Array<Reevengi::HD::MotionClip> player() {
		Common::Array<Reevengi::HD::MotionClip> clips; clips.resize(335); const uint frames[]={53,37,48,55,63};
		for (uint i=0;i<5;++i) clips[330+i].frames=frames[i]; return clips;
	}
	Common::Array<Reevengi::HD::MotionClip> enemy() {
		Common::Array<Reevengi::HD::MotionClip> clips; clips.resize(61); const uint frames[]={53,37,134,52,61};
		for (uint i=0;i<5;++i) clips[56+i].frames=frames[i]; return clips;
	}
public:
	void testPainVariationUsesFullRandomWordAndExactlyOneDraw() {
		using namespace Reevengi::HD;
		for(uint value:{0U,1U,2U,256U,65536U,0xffffffffU}) {
			CampaignRandom rng;memset(rng.words,0,sizeof(rng.words));rng.words[3]=value;
			auto expected=rng;const uint word=expected.next();
			TS_ASSERT_EQUALS(playerPainCue(rng),1+word%3);
			TS_ASSERT_SAME_DATA(rng.words,expected.words,sizeof(rng.words));
		}
	}
	void testEntryPainUsesPlayerClockWithoutRepeatingOrConsumingRandomness() {
		using namespace Reevengi::HD;auto p=player(),e=enemy();ProgressState progress;FrontCaptureState state;
		state.actor=0;state.entered=true;state.playerFrame=3;state.enemyFrame=10;
		CampaignRandom rng,before=rng;FrontCaptureStep step;
		TS_ASSERT(advanceFrontCapture(state,p,e,progress,100,rng,step));
		TS_ASSERT_EQUALS(step.playerSounds.size(),1U);TS_ASSERT_EQUALS(step.playerSounds[0],1U);TS_ASSERT(step.zombieSounds.empty());
		TS_ASSERT_SAME_DATA(rng.words,before.words,sizeof(rng.words));
		TS_ASSERT(advanceFrontCapture(state,p,e,progress,100,rng,step));TS_ASSERT(step.playerSounds.empty());
	}
	void testBitePublishesSimultaneousVoiceImpactAndSourcePainRandomDraw() {
		using namespace Reevengi::HD;auto p=player(),e=enemy();ProgressState progress;FrontCaptureState state;
		state.actor=0;state.entered=true;state.playerFrame=12;state.enemyFrame=35;
		CampaignRandom rng,expected=rng;const uint bite=0x23+expected.nextByte()%3,pain=1+expected.next()%3;FrontCaptureStep step;
		TS_ASSERT(advanceFrontCapture(state,p,e,progress,100,rng,step));
		TS_ASSERT_EQUALS(step.zombieSounds.size(),2U);TS_ASSERT_EQUALS(step.zombieSounds[0],bite);TS_ASSERT_EQUALS(step.zombieSounds[1],0x29U);
		TS_ASSERT_EQUALS(step.playerSounds.size(),1U);TS_ASSERT_EQUALS(step.playerSounds[0],pain);
		TS_ASSERT_SAME_DATA(rng.words,expected.words,sizeof(rng.words));
	}
	void testRepeatedBiteVoiceAndZeroTimeHaveNoDuplicateEvents() {
		using namespace Reevengi::HD;auto p=player(),e=enemy();ProgressState progress;FrontCaptureState state;
		state.actor=0;state.phase=2;state.entered=true;state.playerMotion=331;state.enemyMotion=57;state.enemyFrame=27;
		CampaignRandom rng;FrontCaptureStep step;
		TS_ASSERT(advanceFrontCapture(state,p,e,progress,100,rng,step));TS_ASSERT_EQUALS(step.zombieSounds.size(),1U);TS_ASSERT(step.playerSounds.empty());
		const auto before=rng;FrontCaptureStep withheld;withheld.playerSounds.push_back(99);
		TS_ASSERT(!advanceFrontCapture(state,p,e,progress,0,rng,withheld));TS_ASSERT_EQUALS(withheld.playerSounds[0],99U);TS_ASSERT_SAME_DATA(rng.words,before.words,sizeof(rng.words));
		TS_ASSERT(advanceFrontCapture(state,p,e,progress,100,rng,step));TS_ASSERT(step.zombieSounds.empty());
	}
	void testPairedDeathPublishesOriginalScreamAndBiteOnce() {
		using namespace Reevengi::HD;auto p=player(),e=enemy();ProgressState progress;progress.health=0;FrontCaptureState state;
		state.actor=0;state.phase=9;CampaignRandom rng,expected=rng;const uint bite=0x23+expected.nextByte()%3;FrontCaptureStep step;
		TS_ASSERT(advanceFrontCapture(state,p,e,progress,100,rng,step));TS_ASSERT_EQUALS(step.playerSounds.size(),1U);TS_ASSERT_EQUALS(step.playerSounds[0],0U);
		TS_ASSERT_EQUALS(step.zombieSounds.size(),1U);TS_ASSERT_EQUALS(step.zombieSounds[0],bite);TS_ASSERT_SAME_DATA(rng.words,expected.words,sizeof(rng.words));
		TS_ASSERT(advanceFrontCapture(state,p,e,progress,100,rng,step));TS_ASSERT(step.playerSounds.empty());TS_ASSERT(step.zombieSounds.empty());
	}
	void testSourcePercentageRequestIsQueuedAndEachBoundaryRetainsItsRngWord() {
		using namespace Reevengi::HD;
		for (uint sample:{0U,3U,10U,13U,15U}) {
			ProgressState progress; progress.startChris(); FrontCaptureState capture;
			CampaignRandom random; memset(random.words,0,sizeof(random.words)); random.words[3]=sample; auto expected=random;
			const uint amount=sample==0 ? 140 : sample==3 ? 175 : sample==10 ? 210 : sample==13 ? 245 : 280;
			TS_ASSERT(requestCaptureDamage(capture,progress,true,random)); TS_ASSERT_EQUALS(progress.health,1400U); TS_ASSERT_EQUALS(capture.pendingDamage,amount);
			expected.next(); expected.next(); TS_ASSERT_SAME_DATA(random.words,expected.words,sizeof(expected.words));
			TS_ASSERT(applyCaptureDamage(capture,progress,random)); expected.next();
			TS_ASSERT_EQUALS(progress.health,1400-amount); TS_ASSERT_EQUALS(capture.pendingDamage,0U); TS_ASSERT_SAME_DATA(random.words,expected.words,sizeof(expected.words));
		}
	}
	void testCriticalHealthChangesModulusAndFixedBiteHasItsOwnRequest() {
		using namespace Reevengi::HD; ProgressState progress; progress.health=699; FrontCaptureState capture; CampaignRandom random;
		memset(random.words,0,sizeof(random.words)); random.words[3]=15;
		TS_ASSERT(requestCaptureDamage(capture,progress,true,random)); TS_ASSERT_EQUALS(capture.pendingDamage,140U);
		TS_ASSERT(applyCaptureDamage(capture,progress,random)); TS_ASSERT(requestCaptureDamage(capture,progress,false,random)); TS_ASSERT_EQUALS(capture.pendingDamage,200U);
	}
	void testEntryDamageIsNotAppliedByTheEnemyController() {
		using namespace Reevengi::HD; auto p=player(),e=enemy(); ProgressState progress; progress.startChris(); FrontCaptureState capture; capture.actor=0;
		CampaignRandom random; FrontCaptureStep step;
		TS_ASSERT(advanceFrontCapture(capture,p,e,progress,100,random,step)); TS_ASSERT_EQUALS(capture.enemyFrame,0); TS_ASSERT_EQUALS(capture.playerFrame,0);
		for (uint i=0;i<100 && !capture.pendingDamage;++i) TS_ASSERT(advanceFrontCapture(capture,p,e,progress,100,random,step));
		TS_ASSERT(capture.pendingDamage);
		TS_ASSERT_EQUALS(progress.health,1400U); const auto words=random; const float frame=capture.enemyFrame;
		TS_ASSERT(!advanceFrontCapture(capture,p,e,progress,100,random,step)); TS_ASSERT_EQUALS(capture.enemyFrame,frame); TS_ASSERT_SAME_DATA(random.words,words.words,sizeof(words.words));
		TS_ASSERT(applyCaptureDamage(capture,progress,random)); TS_ASSERT(advanceFrontCapture(capture,p,e,progress,100,random,step));
	}
	void testStruggleEscapeRestoresPlayerBeforeLongEnemyRecoilCompletes() {
		using namespace Reevengi::HD; auto p=player(),e=enemy(); ProgressState progress; progress.startChris(); FrontCaptureState capture; capture.actor=0; CampaignRandom random; FrontCaptureStep step;
		for (uint i=0;i<100 && capture.phase!=4;++i) {
			applyCaptureDamage(capture,progress,random); capture.input=capture.mash<16;
			TS_ASSERT(advanceFrontCapture(capture,p,e,progress,100,random,step));
		}
		TS_ASSERT_EQUALS(capture.phase,4U); TS_ASSERT_EQUALS(capture.mash,16U);
		for (uint i=0;i<100 && capture.playerHeld;++i) { applyCaptureDamage(capture,progress,random); TS_ASSERT(advanceFrontCapture(capture,p,e,progress,100,random,step)); }
		TS_ASSERT(!capture.playerHeld); TS_ASSERT(!capture.linked); TS_ASSERT(capture.enemyActive); TS_ASSERT(capture.enemyFrame<60); TS_ASSERT(capture.active());
		for (uint i=0;i<100 && capture.active();++i) TS_ASSERT(advanceFrontCapture(capture,p,e,progress,100,random,step));
		TS_ASSERT(!capture.active());
		TS_ASSERT(step.enemyEnded); TS_ASSERT_EQUALS(capture.enemyFrame,133);
	}
	void testNoStruggleQueuesSecondBiteThenReleasesBothActors() {
		using namespace Reevengi::HD; auto p=player(),e=enemy(); ProgressState progress; progress.startChris(); FrontCaptureState capture; capture.actor=0; CampaignRandom random; FrontCaptureStep step;
		uint total=0,requests=0; bool fallen=false;
		for (uint i=0;i<200 && capture.active();++i) {
			if (capture.pendingDamage) { total+=capture.pendingDamage; ++requests; }
			applyCaptureDamage(capture,progress,random); TS_ASSERT(advanceFrontCapture(capture,p,e,progress,100,random,step));
			if (step.enemyFell) { fallen=true; TS_ASSERT(step.downTime>=60 && step.downTime<=179); }
		}
		TS_ASSERT_EQUALS(requests,2U); TS_ASSERT_EQUALS(progress.health,1400-total); TS_ASSERT(fallen); TS_ASSERT(!capture.active()); TS_ASSERT(!capture.playerHeld);
	}
	void testLethalRequestUsesPairedDeathAndCannotReleaseMovement() {
		using namespace Reevengi::HD; auto p=player(),e=enemy(); ProgressState progress; progress.health=100; FrontCaptureState capture; capture.actor=0; CampaignRandom random; FrontCaptureStep step;
		for (uint i=0;i<100;++i) { applyCaptureDamage(capture,progress,random); if (!advanceFrontCapture(capture,p,e,progress,100,random,step)) break; }
		TS_ASSERT_EQUALS(progress.health,0U); TS_ASSERT_EQUALS(capture.phase,9U); TS_ASSERT_EQUALS(capture.playerMotion,334U); TS_ASSERT_EQUALS(capture.playerFrame,62);
		TS_ASSERT(capture.playerHeld); TS_ASSERT(!capture.enemyActive); TS_ASSERT(!advanceFrontCapture(capture,p,e,progress,100,random,step));
	}
	void testInvalidTimelineOrQueueDoesNotPublishStateOrRandomness() {
		using namespace Reevengi::HD; auto p=player(),e=enemy(); ProgressState progress; FrontCaptureState capture; capture.actor=0; capture.playerMotion=999;
		CampaignRandom random,before=random; FrontCaptureStep step; step.downTime=777;
		TS_ASSERT(!advanceFrontCapture(capture,p,e,progress,100,random,step)); TS_ASSERT_EQUALS(step.downTime,777); TS_ASSERT_EQUALS(capture.playerMotion,999U);
		capture.pendingDamage=1401; TS_ASSERT(!applyCaptureDamage(capture,progress,random)); TS_ASSERT_EQUALS(capture.pendingDamage,1401U); TS_ASSERT_SAME_DATA(random.words,before.words,sizeof(before.words));
	}
};
