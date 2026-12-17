/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/gamepad.h"

namespace Reevengi { namespace HD {
using namespace Common;

GamepadInput::GamepadInput() : _context(kPadPlay), _focused(true), _used(false) {
	for (uint i=0;i<kPadActionCount;++i) { _keys[i]=KEYCODE_INVALID; _pressed[i]=false; _repeatAt[i]=0; }
	memset(_keyboard,0,sizeof(_keyboard));
}
bool GamepadInput::held(KeyCode key) const {
	if (key==KEYCODE_INVALID) return false;
	if (uint(key)<KEYCODE_LAST && _keyboard[key]) return true;
	if (key==KEYCODE_LCTRL || key==KEYCODE_RCTRL) {
		if (_keyboard[KEYCODE_LCTRL] || _keyboard[KEYCODE_RCTRL]) return true;
		key=KEYCODE_LCTRL;
	}
	if (key==KEYCODE_LSHIFT || key==KEYCODE_RSHIFT) {
		if (_keyboard[KEYCODE_LSHIFT] || _keyboard[KEYCODE_RSHIFT]) return true;
		key=KEYCODE_LSHIFT;
	}
	for (uint i=0;i<kPadActionCount;++i) if (_keys[i]==key) return true;
	return false;
}
void GamepadInput::key(KeyCode code,bool down) {
	Event event; event.type=down ? EVENT_KEYDOWN : EVENT_KEYUP; event.kbd=KeyState(code); _events.push(event);
}
KeyCode GamepadInput::binding(uint action,bool ready,bool canReload) const {
	const bool menu=_context==kPadMenuContext;
	if (action<=kPadRight || (action>=kPadStickUp && action<=kPadStickRight)) {
		const uint direction=action<=kPadRight ? action : action-kPadStickUp;
		const KeyCode walk[]={KEYCODE_w,KEYCODE_s,KEYCODE_a,KEYCODE_d};
		const KeyCode arrows[]={KEYCODE_UP,KEYCODE_DOWN,KEYCODE_LEFT,KEYCODE_RIGHT};
		return _context==kPadCinematic ? KEYCODE_INVALID : menu ? arrows[direction] : walk[direction];
	}
	if (action==kPadConfirm) return KEYCODE_RETURN;
	if (action==kPadCancelRun) return _context==kPadPlay ? KEYCODE_LSHIFT : KEYCODE_ESCAPE;
	if (action==kPadMenu) return KEYCODE_ESCAPE;
	if (action==kPadOptions) return _context==kPadPlay ? KEYCODE_F10 : KEYCODE_INVALID;
	if (action==kPadInventory) return _context==kPadCinematic ? KEYCODE_INVALID : KEYCODE_i;
	if (action==kPadReload) return _context==kPadPlay && canReload ? KEYCODE_r : KEYCODE_INVALID;
	if (action==kPadLeftShoulder) return menu ? KEYCODE_PAGEUP : KEYCODE_INVALID;
	if (action==kPadRightShoulder) return menu ? KEYCODE_PAGEDOWN : _context==kPadPlay ? KEYCODE_LCTRL : KEYCODE_INVALID;
	if (_context!=kPadPlay) return KEYCODE_INVALID;
	if (action==kPadAim) return KEYCODE_LCTRL;
	if (action==kPadAimUp || action==kPadAimDown) return ready ? (action==kPadAimUp ? KEYCODE_UP : KEYCODE_DOWN) : KEYCODE_INVALID;
	// An unready trigger must never reach the probe's Space=pause shortcut.
	if (action==kPadAttack) return ready ? KEYCODE_SPACE : KEYCODE_INVALID;
	return KEYCODE_INVALID;
}
void GamepadInput::release(uint action) {
	const KeyCode code=_keys[action]; _keys[action]=KEYCODE_INVALID; _pressed[action]=false; _repeatAt[action]=0;
	if (code!=KEYCODE_INVALID && !held(code)) key(code,false);
}
void GamepadInput::press(uint action,bool ready,bool canReload,uint32 now) {
	if (_pressed[action]) return;
	_pressed[action]=true;
	const KeyCode code=binding(action,ready || held(KEYCODE_LCTRL),canReload);
	const bool previous=held(code); _keys[action]=code;
	if (code!=KEYCODE_INVALID && !previous) key(code,true);
	if (_context==kPadMenuContext && code>=KEYCODE_UP && code<=KEYCODE_LEFT) _repeatAt[action]=now+400;
}
void GamepadInput::context(GamepadContext next) {
	if (next==_context) return;
	// Release gameplay ownership without converting an already-held button into
	// a menu confirmation. It must be released before it can act again.
	for (uint i=0;i<kPadActionCount;++i) {
		const bool pressed=_pressed[i]; release(i); _pressed[i]=pressed;
	}
	_context=next;
}
void GamepadInput::reset() {
	for (uint i=0;i<kPadActionCount;++i) release(i);
	for (uint i=0;i<KEYCODE_LAST;++i) if (_keyboard[i]) { _keyboard[i]=false; key(KeyCode(i),false); }
}
void GamepadInput::feed(const Event &event,bool ready,bool canReload,uint32 now) {
	if (event.type==EVENT_FOCUS_LOST || event.type==EVENT_INPUT_CHANGED || event.type==EVENT_MAINMENU) {
		reset(); if (event.type==EVENT_FOCUS_LOST) _focused=false; _events.push(event); return;
	}
	if (event.type==EVENT_FOCUS_GAINED) { _focused=true; _events.push(event); return; }
	const bool axis=event.type==EVENT_CUSTOM_BACKEND_ACTION_AXIS;
	const bool button=event.type==EVENT_CUSTOM_ENGINE_ACTION_START || event.type==EVENT_CUSTOM_ENGINE_ACTION_END;
	if ((axis || button) && event.customType>=kGamepadActionBase && event.customType<kGamepadActionBase+kPadActionCount) {
		const uint action=event.customType-kGamepadActionBase; _used=true;
		if (!_focused) return;
		if (axis) {
			const int magnitude=ABS<int32>(event.joystick.position);
			// Hysteresis rejects drift. A direct sign change releases the other
			// half even when the backend never sends an exact zero sample.
			if (magnitude>0 && action>=kPadStickUp && action<=kPadAimDown) release(action^1);
			if (magnitude>=16000) press(action,ready,canReload,now);
			else if (magnitude<=10000) release(action);
		} else if (event.type==EVENT_CUSTOM_ENGINE_ACTION_START) press(action,ready,canReload,now);
		else release(action);
		return;
	}
	if (event.type==EVENT_KEYDOWN || event.type==EVENT_KEYUP) {
		const KeyCode code=event.kbd.keycode;
		if (uint(code)<KEYCODE_LAST) {
			if (!_focused) return;
			_keyboard[code]=event.type==EVENT_KEYDOWN;
			if (event.type==EVENT_KEYUP && held(code)) return;
			if (event.type==EVENT_KEYDOWN) _used=false;
		}
	}
	_events.push(event);
}
void GamepadInput::repeat(uint32 now) {
	if (!_focused || _context!=kPadMenuContext) return;
	for (uint i=0;i<kPadActionCount;++i) if (_repeatAt[i] && int32(now-_repeatAt[i])>=0) {
		key(_keys[i],true); _repeatAt[i]=now+120;
	}
}
bool GamepadInput::poll(Event &event) {
	if (_events.empty()) return false;
	event=_events.pop(); return true;
}
} }
