/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_GAMEPAD_H
#define REEVENGI_HD_GAMEPAD_H

#include "common/events.h"

namespace Reevengi { namespace HD {

// Separate stick/button sources keep releasing the D-pad from cancelling a
// held stick (or a physical keyboard key). Axis events retain their magnitude.
enum GamepadAction {
	kPadUp, kPadDown, kPadLeft, kPadRight,
	kPadConfirm, kPadCancelRun, kPadReload, kPadInventory,
	kPadMenu, kPadOptions, kPadLeftShoulder, kPadRightShoulder,
	kPadStickUp, kPadStickDown, kPadStickLeft, kPadStickRight,
	kPadAimUp, kPadAimDown, kPadAim, kPadAttack, kPadActionCount
};
const uint32 kGamepadActionBase = 0x52450000;
enum GamepadContext { kPadPlay, kPadMenuContext, kPadCinematic };

class GamepadInput {
public:
	GamepadInput();
	void context(GamepadContext context);
	void feed(const Common::Event &event, bool ready, bool canReload, uint32 now);
	void repeat(uint32 now);
	bool poll(Common::Event &event);
	bool used() const { return _used; }
private:
	bool held(Common::KeyCode key) const;
	void release(uint action);
	void press(uint action, bool ready, bool canReload, uint32 now);
	void reset();
	void key(Common::KeyCode key, bool down);
	Common::KeyCode binding(uint action, bool ready, bool canReload) const;
	Common::Queue<Common::Event> _events;
	Common::KeyCode _keys[kPadActionCount];
	bool _pressed[kPadActionCount];
	bool _keyboard[Common::KEYCODE_LAST];
	uint32 _repeatAt[kPadActionCount];
	GamepadContext _context;
	bool _focused, _used;
};

} }
#endif
