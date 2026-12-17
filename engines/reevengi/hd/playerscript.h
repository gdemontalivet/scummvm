/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_PLAYERSCRIPT_H
#define REEVENGI_HD_PLAYERSCRIPT_H
#include "engines/reevengi/hd/cabinplayermotion.h"
#include "engines/reevengi/hd/sourcebounds.h"
namespace Reevengi { namespace HD {
// A control handoff for the CURRENT player. Only this model clock advances
// while owned. HP, inventory, room placement and rendering remain Engine's.
// Creation is deferred to an explicit new source motion assignment (blend0),
// so a second idle actor/clock is never substituted for the running player.
struct ScriptedPlayerState {
 Common::SharedPtr<CabinPlayerAssets> assets;
 CabinPlayerMotionRuntime motion;
 CabinPlayerScriptFields fields;
 SourceModelBounds bounds;
 bool equipmentVisible=false;
 bool directControl=false;
};
} }
#endif
