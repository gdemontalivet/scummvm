/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "common/array.h"
#include "common/str.h"
#include "engines/reevengi/hd/atticentry.h"

// Controlled callback boundary: verifies source event order/arguments and
// refusal/timing, not playable actor, camera, audio or asset ownership.
class HDAtticEntryTestSuite : public CxxTest::TestSuite {
public:
	struct Actor { uint32 query = 0xa5a5ffffU, common = 0x80000000U; };
	struct Call {
		const char *name;
		Reevengi::HD::AtticEntryActor actor;
		uint32 a, b, c, d;
		Math::Vector3d position;
		float yaw;
		Call(const char *n, Reevengi::HD::AtticEntryActor p, uint32 w, uint32 x, uint32 y, uint32 z) :
			name(n), actor(p), a(w), b(x), c(y), d(z), position(), yaw(0) {}
	};
	struct Host : Reevengi::HD::AtticEntry101Host {
		Actor playerOwner, bossOwner, previousOwner;
		Reevengi::HD::AtticEntryActor playerValue = &playerOwner, boundValue = nullptr, spawnValue = &bossOwner;
		Common::Array<Call> calls;
		Common::String fail;
		uint32 word2c = 0x80000000U, word30 = 0x40000000U, word34 = 0, camera = 2;
		bool settled = false, actorPose = false, campaign = false;
		bool record(const char *name, Reevengi::HD::AtticEntryActor actor = nullptr,
			uint32 a = 0, uint32 b = 0, uint32 c = 0, uint32 d = 0) {
			calls.push_back(Call(name, actor, a, b, c, d));
			return fail != name;
		}
		bool globalPauseWords(uint32 &a, uint32 &b) override { a = word30; b = word34; return record("pause"); }
		bool currentCamera(uint32 &out) override { out = camera; return record("camera"); }
		bool cameraSettled(bool &out) override { out = settled; return record("settled"); }
		bool cameraWaitNotification(bool waiting) override { return record("cameraWait", nullptr, waiting); }
		bool selectCamera(uint32 a, uint32 b, uint32 c) override { if (!record("select", nullptr, a, b, c)) return false; camera = a; return true; }
		bool globalBit(Reevengi::HD::AtticEntryGlobalWord word, uint32 bit, bool set) override {
			if (!record("global", nullptr, word, bit, set)) return false;
			uint32 &value = word == Reevengi::HD::kAtticEntryGlobal2c ? word2c : word30;
			if (set) value |= 1U << bit; else value &= ~(1U << bit);
			return true;
		}
		bool campaignBit(uint32 bank, uint32 bit) override { if (!record("campaign", nullptr, bank, bit)) return false; campaign = true; return true; }
		bool music(Reevengi::HD::AtticEntryMusicOperation op) override { return record("music", nullptr, op); }
		bool player(Reevengi::HD::AtticEntryActor &out) override { out = playerValue; return record("player"); }
		bool boundEnemy(uint32 slot, Reevengi::HD::AtticEntryActor &out) override { out = boundValue; return record("bound", nullptr, slot); }
		bool spawnEnemy(uint32 pattern, uint32 local, Reevengi::HD::AtticEntryActor &out) override { out = spawnValue; return record("spawn", nullptr, pattern, local); }
		bool bindEnemy(uint32 slot, Reevengi::HD::AtticEntryActor actor) override { if (!record("bind", actor, slot)) return false; boundValue = actor; return true; }
		bool suspendPlayer(Reevengi::HD::AtticEntryActor actor) override { return record("suspendPlayer", actor); }
		bool resumePlayer(Reevengi::HD::AtticEntryActor actor, uint32 mode) override { return record("resumePlayer", actor, mode); }
		bool playerUsesActorPose(bool &out) override { out = actorPose; return record("poseMode"); }
		bool pose(Reevengi::HD::AtticEntryActor actor, Reevengi::HD::AtticEntryPoseMethod method, const Math::Vector3d &p, float yaw) override {
			const bool ok = record("pose", actor, method);
			calls.back().position = p; calls.back().yaw = yaw;
			return ok;
		}
		bool query(Reevengi::HD::AtticEntryActor actor, Reevengi::HD::AtticEntryQueryOperation op, uint32 mask) override {
			if (!record("query", actor, op, mask)) return false;
			if (op == Reevengi::HD::kAtticEntryQueryAnd) static_cast<Actor *>(actor)->query &= mask;
			else static_cast<Actor *>(actor)->query |= mask;
			return true;
		}
		bool motion(Reevengi::HD::AtticEntryActor actor, uint32 a, uint32 b, uint32 c, uint32 d) override { return record("motion", actor, a, b, c, d); }
		bool suspendBoss(Reevengi::HD::AtticEntryActor actor) override { return record("suspendBoss", actor); }
		bool resumeBoss(Reevengi::HD::AtticEntryActor actor) override { return record("resumeBoss", actor); }
		bool bindActorScene(uint32 a, uint32 b, Reevengi::HD::AtticEntryActor actor) override { return record("scene", actor, a, b); }
		bool controller(Reevengi::HD::AtticEntryActor actor, uint32 a, uint32 b, uint32 c, uint32 d) override { return record("controller", actor, a, b, c, d); }
		bool commonFlagsOr(Reevengi::HD::AtticEntryActor actor, uint32 bits) override {
			if (!record("common", actor, bits)) return false;
			static_cast<Actor *>(actor)->common |= bits; return true;
		}
		bool roomSound(uint32 a, uint32 b) override { return record("sound", nullptr, a, b); }
		bool queueTask(uint32 a, uint32 b, uint32 c, uint32 d) override { return record("task", nullptr, a, b, c, d); }
		bool removeEvent() override { return record("remove"); }
		const Call *find(const char *name, uint32 occurrence = 0) const {
			for (uint32 i = 0; i < calls.size(); ++i)
				if (Common::String(calls[i].name) == name && occurrence-- == 0) return &calls[i];
			return nullptr;
		}
	};
	Reevengi::HD::AtticEntry101State initial() {
		Reevengi::HD::AtticEntry101State state;
		TS_ASSERT(Reevengi::HD::initializeAtticEntry101(0x210, 0, state));
		return state;
	}
	void names(const Host &host, const char *const *expected, uint count) {
		TS_ASSERT_EQUALS(host.calls.size(), count);
		for (uint i = 0; i < count && i < host.calls.size(); ++i)
			TS_ASSERT_EQUALS(Common::String(host.calls[i].name), Common::String(expected[i]));
	}
public:
	void testEntryStartsOnlyAtCameraTwoAndWritesCampaignBeforeCinematic() {
		using namespace Reevengi::HD;
		Host host; auto state = initial(); host.camera = 1;
		TS_ASSERT(advanceAtticEntry101(state, 1000, &host));
		TS_ASSERT_EQUALS(state.phase, 0U); TS_ASSERT(!host.campaign);
		host.calls.clear(); host.camera = 2;
		TS_ASSERT(advanceAtticEntry101(state, 1000, &host));
		const char *expected[] = {"pause","player","bound","camera","global","global","global","campaign","music","music","music","global","select","global","cameraWait"};
		names(host, expected, ARRAYSIZE(expected));
		TS_ASSERT(host.campaign); TS_ASSERT_EQUALS(state.phase, 1U);
		TS_ASSERT_EQUALS(state.wait, kAtticEntryCameraWait); TS_ASSERT_EQUALS(state.remaining, 0.f);
		TS_ASSERT_EQUALS(host.calls[7].a, 1U); TS_ASSERT_EQUALS(host.calls[7].b, 9U);
		TS_ASSERT_EQUALS(host.calls[8].a, kAtticEntryMusic4e3e80Zero);
		TS_ASSERT_EQUALS(host.calls[9].a, kAtticEntryMusic4e3ea0Zero);
		TS_ASSERT_EQUALS(host.calls[10].a, kAtticEntryMusic4e3960TwoSixteenOne);
		TS_ASSERT_EQUALS(host.calls[12].a, 5U); TS_ASSERT_EQUALS(host.calls[12].b, 0U); TS_ASSERT_EQUALS(host.calls[12].c, 0U);
		TS_ASSERT_EQUALS(host.word2c, 0x80060000U); TS_ASSERT_EQUALS(host.word30, 0x40000108U);
	}
	void testCameraReadyRunsPhaseOneInSameUpdateAndBindsRealReturnedActor() {
		using namespace Reevengi::HD;
		Host host; auto state = initial(); TS_ASSERT(advanceAtticEntry101(state, 1, &host));
		host.calls.clear(); TS_ASSERT(advanceAtticEntry101(state, 999999, &host));
		const char *waiting[] = {"pause","settled"}; names(host, waiting, ARRAYSIZE(waiting));
		TS_ASSERT_EQUALS(state.phase, 1U); host.calls.clear(); host.settled = true;
		TS_ASSERT(advanceAtticEntry101(state, 999999, &host));
		const char *ready[] = {"pause","settled","cameraWait","player","bound","suspendPlayer","query","query","motion","player","poseMode","pose","spawn","bind","suspendBoss","query","scene","motion","bound","pose","sound"};
		names(host, ready, ARRAYSIZE(ready));
		TS_ASSERT_EQUALS(host.calls[2].a, 0U); TS_ASSERT_EQUALS(host.boundValue, &host.bossOwner);
		TS_ASSERT_EQUALS(host.calls[6].b, 0xfffffff7U); TS_ASSERT_EQUALS(host.calls[7].b, 0xfffffffbU);
		TS_ASSERT_EQUALS(host.calls[8].a, 69U); TS_ASSERT_EQUALS(host.calls[17].a, 24U);
		TS_ASSERT_EQUALS(host.calls[12].a, 15U); TS_ASSERT_EQUALS(host.calls[12].b, 0U);
		TS_ASSERT_EQUALS(host.calls[16].a, 1U); TS_ASSERT_EQUALS(host.calls[16].b, 0U);
		TS_ASSERT_EQUALS(host.calls[19].actor, &host.bossOwner);
		TS_ASSERT_EQUALS(host.calls[19].position, Math::Vector3d(0, 0, 0));
		TS_ASSERT_EQUALS(host.calls[20].a, 1U); TS_ASSERT_EQUALS(host.calls[20].b, 23U);
		TS_ASSERT_EQUALS(state.phase, 2U); TS_ASSERT_EQUALS(state.remaining, 207.f);
	}
	void testSourceTimersDoNotConsumeNewWaitOrCarryOvershootAcrossPhases() {
		using namespace Reevengi::HD;
		Host host; auto state = initial(); state.phase = 2; state.wait = kAtticEntryTimerWait; state.remaining = 207; host.boundValue = &host.bossOwner;
		TS_ASSERT(advanceAtticEntry101(state, 206.5f, &host));
		TS_ASSERT_EQUALS(state.remaining, .5f); TS_ASSERT_EQUALS(state.phase, 2U); TS_ASSERT(!host.find("resumeBoss"));
		host.calls.clear(); TS_ASSERT(advanceAtticEntry101(state, .75f, &host));
		const char *resumed[] = {"pause","player","bound","resumeBoss","query","query","controller","common"};
		names(host, resumed, ARRAYSIZE(resumed));
		TS_ASSERT_EQUALS(state.phase, 3U); TS_ASSERT_EQUALS(state.remaining, 2.f);
		TS_ASSERT_EQUALS(host.calls[6].a, 1U); TS_ASSERT_EQUALS(host.calls[6].b, 0U); TS_ASSERT_EQUALS(host.calls[6].c, 10U); TS_ASSERT_EQUALS(host.calls[6].d, 1U);
		TS_ASSERT_EQUALS(host.bossOwner.common, 0x80000008U);
		host.calls.clear(); TS_ASSERT(advanceAtticEntry101(state, 2, &host));
		TS_ASSERT_EQUALS(state.phase, 4U); TS_ASSERT_EQUALS(state.wait, kAtticEntryCameraWait); TS_ASSERT_EQUALS(state.remaining, 0.f);
		TS_ASSERT(!host.find("resumePlayer"));
		host.calls.clear(); host.settled = true; host.actorPose = true;
		TS_ASSERT(advanceAtticEntry101(state, 1000, &host));
		TS_ASSERT_EQUALS(state.phase, 5U); TS_ASSERT_EQUALS(state.remaining, 10.f);
		const Call *pose = host.find("pose"); TS_ASSERT(pose);
		if (pose) { TS_ASSERT_EQUALS(pose->a, kAtticEntryActorPose6818c0); TS_ASSERT_EQUALS(pose->position, Math::Vector3d(12.100000381469727f, 0, -33)); }
		TS_ASSERT_EQUALS(host.word30, 0x40000000U);
		host.calls.clear(); TS_ASSERT(advanceAtticEntry101(state, 10.25f, &host));
		TS_ASSERT(state.removed); TS_ASSERT_EQUALS(state.remaining, -.25f);
		const char *end[] = {"pause","player","bound","global","global","global","task","task","remove"}; names(host, end, ARRAYSIZE(end));
		TS_ASSERT_EQUALS(host.calls[6].a, 15U); TS_ASSERT_EQUALS(host.calls[6].b, 52U);
		TS_ASSERT_EQUALS(host.calls[7].a, 3U); TS_ASSERT_EQUALS(host.calls[7].b, 104U);
		TS_ASSERT_EQUALS(host.word2c, 0x80000000U); TS_ASSERT_EQUALS(host.word30, 0x40000000U);
		host.calls.clear(); TS_ASSERT(advanceAtticEntry101(state, 1, &host)); TS_ASSERT(host.calls.empty());
	}
	void testPauseBitsFreezeTimerAndCameraWaitButPreserveUnrelatedBits() {
		using namespace Reevengi::HD;
		for (uint word = 0; word < 2; ++word) for (uint wait = 1; wait <= 2; ++wait) {
			Host host; auto state = initial(); state.phase = 2; state.wait = static_cast<AtticEntryWait>(wait); state.remaining = 7;
			(word ? host.word34 : host.word30) |= 32; host.settled = true;
			TS_ASSERT(advanceAtticEntry101(state, 100, &host));
			TS_ASSERT_EQUALS(state.phase, 2U); TS_ASSERT_EQUALS(state.remaining, 7.f);
			const char *paused[] = {"pause"}; names(host, paused, ARRAYSIZE(paused));
		}
	}
	void testSourceNullSpawnSkipsBossCallsButRequeriesExistingSlotForPose() {
		using namespace Reevengi::HD;
		Host host; auto state = initial(); state.phase = 1; host.spawnValue = nullptr; host.boundValue = &host.previousOwner;
		TS_ASSERT(advanceAtticEntry101(state, 1, &host));
		TS_ASSERT(!host.find("bind")); TS_ASSERT(!host.find("suspendBoss")); TS_ASSERT(!host.find("scene"));
		const Call *pose = host.find("pose", 1); TS_ASSERT(pose);
		if (pose) TS_ASSERT_EQUALS(pose->actor, &host.previousOwner);
		TS_ASSERT_EQUALS(state.remaining, 207.f);
		host.calls.clear(); host.boundValue = nullptr; state.phase = 2; state.wait = kAtticEntryNoWait;
		TS_ASSERT(advanceAtticEntry101(state, 1, &host)); TS_ASSERT(!host.find("resumeBoss")); TS_ASSERT_EQUALS(state.remaining, 2.f);
	}
	void testRefusedCallbackCannotReplayPartiallyAppliedEffects() {
		using namespace Reevengi::HD;
		Host host; auto state = initial(); host.fail = "music";
		TS_ASSERT(!advanceAtticEntry101(state, 1, &host)); TS_ASSERT(state.refused); TS_ASSERT(host.campaign);
		TS_ASSERT_EQUALS(state.phase, 0U); TS_ASSERT(!host.find("select")); const uint count = host.calls.size(); host.fail.clear();
		TS_ASSERT(!advanceAtticEntry101(state, 1, &host)); TS_ASSERT_EQUALS(host.calls.size(), count);
	}
	void testAllSideEffectBoundariesCanRefuseWithoutLaterCallbacks() {
		using namespace Reevengi::HD;
		const char *failures[] = {"pause","player","bound","camera","global","campaign","music","select","cameraWait","settled","suspendPlayer","query","motion","poseMode","pose","spawn","bind","suspendBoss","scene","sound","resumeBoss","controller","common","resumePlayer","task","remove"};
		for (uint i = 0; i < ARRAYSIZE(failures); ++i) {
			Host host; auto state = initial(); host.fail = failures[i]; host.boundValue = &host.bossOwner; host.settled = true;
			if (i == 9) { state.phase = 1; state.wait = kAtticEntryCameraWait; }
			else if (i >= 10 && i <= 19) state.phase = 1;
			else if (i >= 20 && i <= 22) state.phase = 2;
			else if (i == 23) state.phase = 4;
			else if (i >= 24) state.phase = 5;
			TS_ASSERT(!advanceAtticEntry101(state, 1, &host)); TS_ASSERT(state.refused);
			TS_ASSERT(!host.calls.empty()); if (!host.calls.empty()) TS_ASSERT_EQUALS(Common::String(host.calls.back().name), Common::String(failures[i]));
		}
	}
	void testInvalidScopeMissingHostAndUnsafeFinalPlayerAreRefused() {
		using namespace Reevengi::HD;
		auto state = initial(); state.phase = 3;
		TS_ASSERT(!initializeAtticEntry101(0x210, 1, state)); TS_ASSERT_EQUALS(state.phase, 3U);
		TS_ASSERT(!initializeAtticEntry101(0x211, 0, state)); TS_ASSERT_EQUALS(state.phase, 3U);
		TS_ASSERT(!advanceAtticEntry101(state, 1, nullptr)); TS_ASSERT(state.refused);
		Host host; state = initial(); state.phase = 4; host.playerValue = nullptr;
		TS_ASSERT(!advanceAtticEntry101(state, 1, &host)); TS_ASSERT(state.refused); TS_ASSERT(!host.find("resumePlayer"));
	}
};
