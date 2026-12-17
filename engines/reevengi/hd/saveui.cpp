/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/saveio.h"
#include "common/system.h"
#include "common/debug.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
namespace Reevengi {
namespace HD {
static Common::String slotPrefix(const Common::String &family, uint index) {
	return Common::String::format("%s-%u",family.c_str(),index+1);
}
static Common::String saveText(const Common::Array<GameMessage> &messages, uint id) {
	const GameMessage *message = findMessageById(messages,id);
	return message ? message->text : Common::String();
}
int ProbeEngine::currentTypewriter() const {
	for (uint i = 0; i < _events.size(); ++i)
		if (_events[i].type == 6 && canReachEvent(_events[i],_playerPosition,_playerYaw)) return i;
	return -1;
}
void ProbeEngine::useTypewriter() {
	if (currentTypewriter() < 0) return;
	const bool ribbon = _progress.inventory.count(68) != 0;
	const GameMessage *message = findMessageById(_commonMessages,ribbon ? 57 : 58);
	_pendingPickup = false; _pendingUseItem = 0; _pendingWorldPickup = -1; _pendingSlotAction = false;
	_pendingTypewriter = message && showMessage(message->text,ribbon) && ribbon;
	_inventoryOpen = false; _combineSource = -1;
}
void ProbeEngine::openSaveMenu(SaveMenuMode mode) {
	if (_customRoom) return;
	if (mode == kSaveMenuNone) return;
	if (mode == kSaveMenuWrite && (!_progress.health || _playerDamage.reaction>=0 || currentTypewriter()<0 || !_progress.inventory.count(68))) {
		_status="Save at a typewriter with an Ink Ribbon."; return;
	}
	_saveMenuMode = mode; _saveSelection = 0; _saveMenuNotice.clear();
	for (uint i = 0; i < 8; ++i)
		_saveValid[i] = loadProgressPair(*_system->getSavefileManager(),slotPrefix(_saveFamily,i).c_str(),_saveSlots[i]);
	_saveValid[8] = mode==kSaveMenuLoad && loadProgressPair(*_system->getSavefileManager(),_legacySavePrefix.c_str(),_saveSlots[8]);
	memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _handgunReload=false; _running = false;
}
void ProbeEngine::saveMenuKey(Common::KeyCode key) {
	if (_saveMenuMode == kSaveMenuNone || !_dialogPages.empty()) return;
	if (key == Common::KEYCODE_ESCAPE) { _saveMenuMode = kSaveMenuNone; _saveMenuNotice.clear(); return; }
	if (key == Common::KEYCODE_UP || key == Common::KEYCODE_LEFT || key == Common::KEYCODE_DOWN || key == Common::KEYCODE_RIGHT) {
		const uint count=_saveMenuMode==kSaveMenuLoad && _saveValid[8] ? 9 : 8;
		_saveSelection = (_saveSelection+((key == Common::KEYCODE_UP || key == Common::KEYCODE_LEFT) ? count-1 : 1))%count;
		_saveMenuNotice.clear();
	} else if (key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER) chooseSaveSlot();
}
void ProbeEngine::chooseSaveSlot() {
	if (_saveMenuMode == kSaveMenuNone || _saveSelection >= (_saveMenuMode==kSaveMenuLoad && _saveValid[8] ? 9U : 8U)) return;
	if (!_saveValid[_saveSelection]) {
		if (_saveMenuMode != kSaveMenuLoad) completeSaveSlot();
		else _saveMenuNotice = saveText(_saveMessages,10);
		return;
	}
	_pendingSlotAction = showMessage(saveText(_saveMessages,_saveMenuMode != kSaveMenuLoad ? 27 : 33));
	// Slot confirmation is a menu choice, not an animated inspection page.
	// Otherwise the first confirm only reveals text (and the pause menu
	// freezes that reveal), forcing a second press to perform the action.
	if (_pendingSlotAction) _dialogRevealAll = true;
}
void ProbeEngine::completeSaveSlot() {
	if (_saveMenuMode == kSaveMenuNone || _saveSelection >= (_saveMenuMode==kSaveMenuLoad && _saveValid[8] ? 9U : 8U)) return;
	const Common::String prefix = _saveSelection==8 ? _legacySavePrefix : slotPrefix(_saveFamily,_saveSelection);
	const bool saving = _saveMenuMode != kSaveMenuLoad;
	if (saving) {
		ProgressState candidate = _progress, saved;
		if (!_progress.health || _playerDamage.reaction>=0 || currentTypewriter() < 0 || !candidate.useInkRibbon()) { _saveMenuNotice = "An Ink Ribbon is needed to save here."; return; }
		if (!writeProgress(candidate,prefix.c_str(),saved)) { _saveMenuNotice = _status; return; }
		_progress = saved;
		debug("HD typewriter: slot %u saved; ribbons %u, save count %u",_saveSelection+1,_progress.inventory.count(68),_progress.saveCount);
	} else if (!loadProgress(prefix.c_str())) { _saveMenuNotice = _status; return; }
	_saveMenuMode = kSaveMenuNone; _pendingSlotAction = false;
	if(_gameMenuOpen)closeGameMenu();
	_notice = saveText(_saveMessages,saving ? 29 : 34); _noticeUntil = _system->getMillis()+5000;
}
void ProbeEngine::drawSaveMenu(Graphics::Surface &screen) {
	if (_saveMenuMode == kSaveMenuNone) return;
	const float uiScale = screen.w / 800.0f;
	const auto sc = [&](int v) { return int(roundf(v * uiScale)); };
	const Graphics::Font *font = &_dialogFont;
	const uint32 black = screen.format.RGBToColor(15,18,22), white = screen.format.RGBToColor(210,216,220), green = screen.format.RGBToColor(115,218,170);
	const int panelH = sc(386), top = (screen.h - panelH) / 2;
	screen.fillRect(Common::Rect(sc(50),top,screen.w-sc(50),top+panelH),black);
	font->drawString(&screen,saveText(_saveMessages,_saveMenuMode != kSaveMenuLoad ? 23 : 30),sc(80),top+sc(14),sc(640),green);
	for (uint i = 0; i < (_saveMenuMode==kSaveMenuLoad && _saveValid[8] ? 9U : 8U); ++i) {
		const int y = top+sc(48)+int(i)*sc(28);
		if (i == _saveSelection) screen.frameRect(Common::Rect(sc(72),y-sc(4),screen.w-sc(72),y+sc(24)),green);
		Common::String label = i==8 ? "Previous quicksave:  " : Common::String::format("%u.  ",i+1);
		if (!_saveValid[i]) label += saveText(_saveMessages,10);
		else {
			const ProgressState &state = _saveSlots[i];
			Common::String location = "Mansion";
			if (state.stage == 1 && state.room == 5) location = "Mansion Dining Room";
			else if (state.stage == 1 && state.room == 6) location = "Mansion Entrance Hall";
			else if (state.stage == 1 && state.room == 7) location = "Art Room";
			else if (state.stage == 2 && state.room == 2) location = "Dining Room - Upper Floor";
			label += Common::String::format("Chris / %s / %s / Saves: %02u",location.c_str(),supplyDifficultyName(state.supplyDifficulty),state.saveCount);
		}
		font->drawString(&screen,label,sc(84),y,sc(630),white);
	}
	if (_dialogPages.empty()) {
		font->drawString(&screen,_saveMenuMode==kSaveMenuWrite ? Common::String::format("Ink Ribbons: %u",_progress.inventory.count(68)) : "Select saved data to load.",sc(80),top+sc(312),sc(640),green);
		font->drawString(&screen,_saveMenuNotice,sc(80),top+sc(336),sc(640),white);
		font->drawString(&screen,_gamepad.used() ? "Stick / D-pad: select   A: confirm   B: back" : "Up / Down: select   Enter: confirm   Esc: back",sc(80),top+sc(360),sc(640),green);
	}
}
} // namespace HD
} // namespace Reevengi
