/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "engines/advancedDetector.h"
#include "common/config-manager.h"
#include "backends/keymapper/action.h"
#include "backends/keymapper/keymap.h"
#include "engines/reevengi/hd/gamepad.h"

#include "engines/reevengi/reevengi.h"
#include "engines/reevengi/detection.h"
#include "engines/reevengi/re1/re1.h"
#include "engines/reevengi/re2/re2.h"
#include "engines/reevengi/re3/re3.h"
#include "engines/reevengi/hd/engine.h"

namespace Reevengi {

class ReevengiMetaEngine : public AdvancedMetaEngine<ReevengiGameDescription> {
public:
	const char *getName() const override {
		return "reevengi";
	}

	Common::Error createInstance(OSystem *syst, Engine **engine, const ReevengiGameDescription *desc) const override;
	Common::KeymapArray initKeymaps(const char *target) const override;
};

Common::KeymapArray ReevengiMetaEngine::initKeymaps(const char *target) const {
	if (ConfMan.get("gameid",target)!="rehd") return MetaEngine::initKeymaps(target);
	using namespace Common;
	using namespace HD;
	Keymap *map=new Keymap(Keymap::kKeymapTypeGame,"rehd-pad","Resident Evil HD controller");
	const struct { GamepadAction action; const char *id,*label,*input; bool axis; } bindings[]={
		{kPadUp,"UP","Forward / Menu up","JOY_UP",false},
		{kPadDown,"DOWN","Backward / Menu down","JOY_DOWN",false},
		{kPadLeft,"LEFT","Turn left / Menu left","JOY_LEFT",false},
		{kPadRight,"RIGHT","Turn right / Menu right","JOY_RIGHT",false},
		{kPadConfirm,"CONFIRM","Interact / Confirm / Skip","JOY_A",false},
		{kPadCancelRun,"CANCELRUN","Run / Cancel","JOY_B",false},
		{kPadReload,"RELOAD","Reload handgun","JOY_X",false},
		{kPadInventory,"INVENTORY","Inventory","JOY_Y",false},
		{kPadMenu,"MENU","Game menu / Skip","JOY_START",false},
		{kPadOptions,"OPTIONS","ScummVM options / Remap controls","JOY_BACK",false},
		{kPadLeftShoulder,"PAGEUP","Previous item-box page","JOY_LEFT_SHOULDER",false},
		{kPadRightShoulder,"PAGEDOWNREADY","Ready weapon / Next item-box page","JOY_RIGHT_SHOULDER",false},
		{kPadStickUp,"STICKUP","Stick forward / Menu up","JOY_LEFT_STICK_Y-",true},
		{kPadStickDown,"STICKDOWN","Stick backward / Menu down","JOY_LEFT_STICK_Y+",true},
		{kPadStickLeft,"STICKLEFT","Stick turn left / Menu left","JOY_LEFT_STICK_X-",true},
		{kPadStickRight,"STICKRIGHT","Stick turn right / Menu right","JOY_LEFT_STICK_X+",true},
		{kPadAimUp,"AIMUP","Aim high","JOY_RIGHT_STICK_Y-",true},
		{kPadAimDown,"AIMDOWN","Aim low","JOY_RIGHT_STICK_Y+",true},
		{kPadAim,"READY","Ready weapon","JOY_LEFT_TRIGGER",true},
		{kPadAttack,"ATTACK","Attack with readied weapon","JOY_RIGHT_TRIGGER",true}
	};
	for (const auto &binding:bindings) {
		Action *action=new Action(binding.id,U32String(binding.label));
		if (binding.axis) action->setCustomBackendActionAxisEvent(kGamepadActionBase+binding.action);
		else action->setCustomEngineActionEvent(kGamepadActionBase+binding.action);
		action->addDefaultInputMapping(binding.input); map->addAction(action);
	}
	KeymapArray maps; maps.push_back(map); return maps;
}

Common::Error ReevengiMetaEngine::createInstance(OSystem *syst, Engine **engine, const ReevengiGameDescription *desc) const {
	switch(desc->gameType) {
		case RType_None:
			break;
		case RType_RE1:
			*engine = new RE1Engine(syst, desc);
			break;
		case RType_RE2_LEON:
		case RType_RE2_CLAIRE:
			*engine = new RE2Engine(syst, desc);
			break;
		case RType_RE3:
			*engine = new RE3Engine(syst, desc);
			break;
		case RType_REHD:
			*engine = new HD::ProbeEngine(syst);
			break;
	}

	return (engine != nullptr
		? Common::kNoError
		: Common::Error(Common::kUnsupportedGameidError, "REEVENGI: Unknown game data to initialize engine")
	);
}

} // End of namespace Reevengi

#if PLUGIN_ENABLED_DYNAMIC(REEVENGI)
	REGISTER_PLUGIN_DYNAMIC(REEVENGI, PLUGIN_TYPE_ENGINE, Reevengi::ReevengiMetaEngine);
#else
	REGISTER_PLUGIN_STATIC(REEVENGI, PLUGIN_TYPE_ENGINE, Reevengi::ReevengiMetaEngine);
#endif
