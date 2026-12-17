/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "common/debug.h"
#include "common/system.h"
#include "common/config-manager.h"
#include "engines/metaengine.h"
#include "backends/keymapper/action.h"
#include "backends/keymapper/keymap.h"
#include "backends/keymapper/hardware-input.h"
#include "engines/util.h"

namespace Reevengi { namespace HD {
bool ProbeEngine::verifyGamepad() {
	using namespace Common;
	const auto fail=[&](const char *message)->bool {_status=message;return false;};
	// Exercise the actual registered HD keymap against a standard controller
	// input set, even on hosts with no physical controller attached.
	JoystickHardwareInputSet hardware(defaultJoystickButtons,defaultJoystickAxes);
	KeymapArray maps=getMetaEngine()->initKeymaps(ConfMan.getActiveDomainName().c_str());
	if(maps.size()!=1 || maps[0]->getId()!="rehd-pad") {for(auto *map:maps)delete map;return fail("HD controller keymap was not registered");}
	Common::ScopedPtr<Keymap> map(maps[0]);ConfigManager::Domain defaults;map->setConfigDomain(&defaults);map->setHardwareInputs(&hardware);map->loadMappings();
	if(map->getActions().size()!=kPadActionCount)return fail("Incomplete controller keymap");
	for(auto *action:map->getActions()) {
		const auto &bindings=action->getDefaultInputMapping();if(bindings.size()!=1)return fail("Ambiguous default controller binding");
		const HardwareInput input=hardware.findHardwareInput(bindings[0]);Event raw;
		if(input.type==kHardwareInputTypeJoystickButton) {raw.type=EVENT_JOYBUTTON_DOWN;raw.joystick.button=input.inputCode;}
		else if(input.type==kHardwareInputTypeJoystickHalfAxis) {raw.type=EVENT_JOYAXIS_MOTION;raw.joystick.axis=input.inputCode/2;raw.joystick.position=(input.inputCode&1) ? 30000 : -30000;}
		else return fail("Unknown standard controller binding");
		Keymap::ActionArray matched;if(map->getMappedActions(raw,matched)!=Keymap::kKeymapMatchExact || matched.size()!=1 || matched[0]!=action)return fail("Physical controller binding did not resolve to its HD action");
	}
	defaults.setVal("keymap_rehd-pad_CONFIRM","JOY_LEFT_STICK");map->loadMappings();
	Event rebound;rebound.type=EVENT_JOYBUTTON_DOWN;rebound.joystick.button=JOYSTICK_BUTTON_LEFT_STICK;Keymap::ActionArray matched;
	if(map->getMappedActions(rebound,matched)!=Keymap::kKeymapMatchExact || matched.size()!=1 || matched[0]->event.customType!=kGamepadActionBase+kPadConfirm)return fail("Saved controller remapping did not take effect");
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
	uint32 last=_system->getMillis();
	const auto send=[&](uint action,bool down=true,int magnitude=-1) {
		Event raw;raw.type=magnitude>=0 ? EVENT_CUSTOM_BACKEND_ACTION_AXIS : down ? EVENT_CUSTOM_ENGINE_ACTION_START : EVENT_CUSTOM_ENGINE_ACTION_END;
		raw.customType=kGamepadActionBase+action;raw.joystick.position=MAX(magnitude,0);_eventMan->pushEvent(raw);
		Event translated;uint count=0;while(pollInputEvent(translated) && ++count<100)handleInputEvent(translated,last);
	};
	const auto tap=[&](uint action){send(action);send(action,false);};
	if(!openGameMenu())return false;
	tap(kPadDown);if(_gameMenuSelection!=1)return fail("Controller cannot select New Game");
	tap(kPadConfirm);if(!_gameMenuConfirm)return fail("Controller did not open New Game confirmation");
	tap(kPadCancelRun);if(_gameMenuConfirm || !_gameMenuOpen)return fail("Controller did not safely cancel New Game");
	tap(kPadMenu);if(_gameMenuOpen || _paused)return fail("Start did not resume gameplay");
	tap(kPadMenu);tap(kPadDown);tap(kPadDown);tap(kPadConfirm);if(_saveMenuMode!=kSaveMenuLoad)return fail("Controller cannot reach Load Game slots");
	tap(kPadCancelRun);tap(kPadMenu);if(_gameMenuOpen || _saveMenuMode!=kSaveMenuNone)return fail("Controller cannot return from Load Game slots");
	const Math::Vector3d start=_playerPosition;send(kPadStickUp,true,30000);if(!_keys[0])return fail("Left stick did not hold forward");
	updatePlayer(100);send(kPadStickUp,true,0);if(_keys[0] || _playerPosition==start)return fail("Left stick did not move/release Chris");
	send(kPadLeft);const float yaw=_playerYaw;updatePlayer(100);send(kPadLeft,false);if(_keys[2] || _playerYaw==yaw)return fail("D-pad did not turn/release Chris");
	send(kPadCancelRun);if(!_running)return fail("Run button not held");send(kPadCancelRun,false);if(_running)return fail("Run button remained held");
	send(kPadAttack,true,30000);send(kPadAttack,true,0);if(_paused)return fail("Unready trigger reached debug pause");
	send(kPadAim,true,30000);if(!_knifeInput.ready)return fail("Left trigger did not ready weapon");
	send(kPadAttack,true,30000);if(!_knifeInput.attack)return fail("Right trigger did not hold attack");
	updatePlayer(100);send(kPadAttack,true,0);send(kPadAim,true,0);if(_knifeInput.attack || _knifeInput.ready)return fail("Weapon buttons remained held");
	_progress.health=1400;_playerDamage=PlayerDamageState();_capture=FrontCaptureState();
	tap(kPadInventory);if(!_inventoryOpen)return fail("Controller cannot open inventory");
	tap(kPadConfirm);if(_inventoryMenu<0)return fail("Controller cannot open item actions");
	tap(kPadConfirm);if(_progress.equippedWeapon!=2)return fail("Controller cannot equip the starting knife");
	tap(kPadCancelRun);if(_inventoryOpen)return fail("Controller cannot close inventory");
	if(!showMessage("Controller confirmation"))return false;tap(kPadConfirm);
	if(_dialogPages.empty() || dialogRevealing())return fail("Controller did not reveal the current dialogue before confirming");
	tap(kPadConfirm);if(!_dialogPages.empty())return fail("Controller cannot advance completed dialogue");
	// Detaching while moving must release native held state, independent of
	// whether the hardware sends individual button-up/axis-zero events.
	send(kPadUp);Event changed;changed.type=EVENT_INPUT_CHANGED;_eventMan->pushEvent(changed);Event translated;
	while(pollInputEvent(translated))handleInputEvent(translated,last);
	if(_keys[0] || _running || _knifeInput.ready || _knifeInput.attack)return fail("Controller input change left actions held");
	_gamepad.context(kPadCinematic);_gamepad.feed(Event(),false,false,0);while(_gamepad.poll(translated)){}
	Event skip;skip.type=EVENT_CUSTOM_ENGINE_ACTION_START;skip.customType=kGamepadActionBase+kPadConfirm;_gamepad.feed(skip,false,false,0);
	if(!_gamepad.poll(translated) || translated.type!=EVENT_KEYDOWN || translated.kbd.keycode!=KEYCODE_RETURN)return fail("Controller cinematic skip not routed to Enter");
	_gamepad=GamepadInput();if(!playOpeningMovie(true,true))return false;
	_gamepad=GamepadInput();if(!playCinematicScene("e100_00",true,true))return false;
	debug("HD gamepad: PASS: all 20 physical default bindings and saved remap resolve; mapped events use live movement, turn, run, aim/attack, inventory/equip, dialogue, main-menu/load/cancel and input-change release paths; original movie and rendered cinematic controller skip/focus pause verified");
	return true;
}
} }
