/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENRE_STAGED_CABINPLAYERASSETS_H
#define OPENRE_STAGED_CABINPLAYERASSETS_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/enemy.h"
#include "cabinmirror.h"
#include "common/path.h"
namespace Reevengi { namespace HD {
struct CabinPlayerMotionBank {
 Common::String resource;Common::Array<byte> sourceLmt,sourceMsl;
 Common::Array<MotionClip> clips;Common::Array<MotionChannelResource> channels;
 Common::Array<Common::Array<EnemyModel::Signal> > signals;
};
struct CabinPlayerAssets {
 bool loaded=false;uint character=0,weaponResource=0;
 SceneActorModel body;Common::Array<byte> sourceMod;CabinMirrorModel rawBind;
 // Exact original bank0 common,bank1 offset,bank2 CURRENT selected weapon.
 CabinPlayerMotionBank common,offset,weapon;
};
// Normal pl00/pl01 model; exact wep01..04 or11..14 LMT/MSL bank selected by
// caller's real equipped-weapon resource owner, not guessed from item ID.
// Asset reads only; no actor/controller/HP/equipment changes. Atomic on refusal.
bool loadCabinPlayerAssets(const Common::Path &game,uint character,uint weaponResource,CabinPlayerAssets &,Common::String &error);
const CabinPlayerMotionBank *cabinPlayerBank(const CabinPlayerAssets &,uint bank);
} }
#endif
