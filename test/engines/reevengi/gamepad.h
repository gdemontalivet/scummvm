/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/gamepad.h"

class HDGamepadTestSuite : public CxxTest::TestSuite {
	using Input=Reevengi::HD::GamepadInput;
	Common::Event button(uint action,bool down=true) {
		Common::Event e;e.type=down ? Common::EVENT_CUSTOM_ENGINE_ACTION_START : Common::EVENT_CUSTOM_ENGINE_ACTION_END;e.customType=Reevengi::HD::kGamepadActionBase+action;return e;
	}
	Common::Event axis(uint action,int value) {
		Common::Event e=button(action);e.type=Common::EVENT_CUSTOM_BACKEND_ACTION_AXIS;e.joystick.position=value;return e;
	}
	void expect(Input &input,Common::EventType type,Common::KeyCode code) {
		Common::Event e;TS_ASSERT(input.poll(e));TS_ASSERT_EQUALS(e.type,type);TS_ASSERT_EQUALS(e.kbd.keycode,code);
	}
	void empty(Input &input) {Common::Event e;TS_ASSERT(!input.poll(e));}
public:
	void testSyntheticKeyboardPressesAndModifierOwnershipRemainCompatible() {
		using namespace Reevengi::HD;Input input;Common::Event keyboard;keyboard.type=Common::EVENT_KEYDOWN;keyboard.kbd.keycode=Common::KEYCODE_RETURN;
		input.feed(keyboard,false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_RETURN);input.feed(keyboard,false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_RETURN);
		keyboard.kbd.keycode=Common::KEYCODE_RCTRL;input.feed(keyboard,false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_RCTRL);
		input.feed(button(kPadRightShoulder),false,false,0);empty(input);keyboard.type=Common::EVENT_KEYUP;input.feed(keyboard,false,false,0);empty(input);
		input.feed(button(kPadRightShoulder,false),false,false,0);expect(input,Common::EVENT_KEYUP,Common::KEYCODE_LCTRL);
	}
	void testTankDirectionAndMenuContextRequireNewPress() {
		using namespace Reevengi::HD;Input input;input.feed(button(kPadUp),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_w);
		input.context(kPadMenuContext);expect(input,Common::EVENT_KEYUP,Common::KEYCODE_w);
		input.feed(button(kPadUp),false,false,5);empty(input);input.feed(button(kPadUp,false),false,false,10);empty(input);
		input.feed(button(kPadUp),false,false,20);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_UP);
	}
	void testStickDriftHysteresisAndDirectReversal() {
		using namespace Reevengi::HD;Input input;input.feed(axis(kPadStickUp,15999),false,false,0);empty(input);
		input.feed(axis(kPadStickUp,16000),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_w);
		input.feed(axis(kPadStickUp,12000),false,false,0);empty(input);
		input.feed(axis(kPadStickDown,20000),false,false,0);expect(input,Common::EVENT_KEYUP,Common::KEYCODE_w);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_s);
		input.feed(axis(kPadStickDown,10000),false,false,0);expect(input,Common::EVENT_KEYUP,Common::KEYCODE_s);
		input.feed(axis(kPadStickUp,-32768),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_w);
		input.feed(axis(kPadStickUp,0),false,false,0);expect(input,Common::EVENT_KEYUP,Common::KEYCODE_w);
	}
	void testKeyboardStickAndDpadOwnership() {
		using namespace Reevengi::HD;Input input;Common::Event keyboard;keyboard.type=Common::EVENT_KEYDOWN;keyboard.kbd.keycode=Common::KEYCODE_w;
		input.feed(keyboard,false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_w);
		input.feed(button(kPadUp),false,false,0);input.feed(axis(kPadStickUp,30000),false,false,0);empty(input);
		keyboard.type=Common::EVENT_KEYUP;input.feed(keyboard,false,false,0);empty(input);
		input.feed(button(kPadUp,false),false,false,0);empty(input);
		input.feed(axis(kPadStickUp,0),false,false,0);expect(input,Common::EVENT_KEYUP,Common::KEYCODE_w);
	}
	void testUnreadyAttackAndNonHandgunReloadDoNotTriggerDebugShortcuts() {
		using namespace Reevengi::HD;Input input;input.feed(axis(kPadAttack,30000),false,false,0);input.feed(button(kPadReload),false,false,0);empty(input);
		input.feed(axis(kPadAttack,0),false,false,0);input.feed(button(kPadReload,false),false,false,0);empty(input);
		input.feed(button(kPadReload),false,true,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_r);
	}
	void testReadyAttackHeightAndTwoAimSources() {
		using namespace Reevengi::HD;Input input;input.feed(axis(kPadAim,30000),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_LCTRL);
		input.feed(button(kPadRightShoulder),false,false,0);empty(input);
		input.feed(axis(kPadAttack,30000),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_SPACE);
		input.feed(axis(kPadAimUp,30000),true,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_UP);
		input.feed(axis(kPadAimDown,30000),true,false,0);expect(input,Common::EVENT_KEYUP,Common::KEYCODE_UP);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_DOWN);
		input.feed(axis(kPadAim,0),false,false,0);empty(input);input.feed(button(kPadRightShoulder,false),false,false,0);expect(input,Common::EVENT_KEYUP,Common::KEYCODE_LCTRL);
	}
	void testMenuRepeatNeverRepeatsConfirmation() {
		using namespace Reevengi::HD;Input input;input.context(kPadMenuContext);
		input.feed(button(kPadDown),false,false,100);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_DOWN);
		input.feed(button(kPadConfirm),false,false,100);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_RETURN);
		input.repeat(499);empty(input);input.repeat(500);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_DOWN);empty(input);
		input.repeat(620);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_DOWN);input.feed(button(kPadDown,false),false,false,621);expect(input,Common::EVENT_KEYUP,Common::KEYCODE_DOWN);input.repeat(1000);empty(input);
	}
	void testRunBecomesCancelAndShouldersPageStorage() {
		using namespace Reevengi::HD;Input input;input.feed(button(kPadCancelRun),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_LSHIFT);
		input.feed(button(kPadCancelRun,false),false,false,0);expect(input,Common::EVENT_KEYUP,Common::KEYCODE_LSHIFT);
		input.context(kPadMenuContext);input.feed(button(kPadCancelRun),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_ESCAPE);
		input.feed(button(kPadLeftShoulder),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_PAGEUP);
		input.feed(button(kPadRightShoulder),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_PAGEDOWN);
	}
	void testFocusAndControllerDisconnectClearHeldActions() {
		using namespace Reevengi::HD;Input input;input.feed(button(kPadLeft),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_a);
		Common::Event e;e.type=Common::EVENT_FOCUS_LOST;input.feed(e,false,false,0);expect(input,Common::EVENT_KEYUP,Common::KEYCODE_a);TS_ASSERT(input.poll(e));TS_ASSERT_EQUALS(e.type,Common::EVENT_FOCUS_LOST);
		input.feed(button(kPadConfirm),false,false,0);empty(input);e.type=Common::EVENT_FOCUS_GAINED;input.feed(e,false,false,0);TS_ASSERT(input.poll(e));
		input.feed(button(kPadUp),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_w);e.type=Common::EVENT_INPUT_CHANGED;input.feed(e,false,false,0);expect(input,Common::EVENT_KEYUP,Common::KEYCODE_w);TS_ASSERT(input.poll(e));
		input.feed(button(kPadUp),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_w);
	}
	void testCinematicSkipAndChoiceCancellation() {
		using namespace Reevengi::HD;Input input;input.context(kPadCinematic);
		input.feed(button(kPadConfirm),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_RETURN);
		input.feed(button(kPadCancelRun),false,false,0);expect(input,Common::EVENT_KEYDOWN,Common::KEYCODE_ESCAPE);
		input.feed(button(kPadMenu),false,false,0);empty(input);input.feed(button(kPadCancelRun,false),false,false,0);empty(input);input.feed(button(kPadMenu,false),false,false,0);expect(input,Common::EVENT_KEYUP,Common::KEYCODE_ESCAPE);
	}
};
