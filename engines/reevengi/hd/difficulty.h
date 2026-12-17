/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_DIFFICULTY_H
#define REEVENGI_HD_DIFFICULTY_H
#include "common/scummsys.h"
namespace Reevengi { namespace HD {
// Original aGame+0x24 values. The title's ordered selection maps 0,1,2,3
// to 3,0,1,2 (0x534d97); legacy native games used selector0 throughout.
enum SupplyDifficulty { kSupplyEasy=0, kSupplyNormal=1, kSupplyHard=2, kSupplyVeryEasy=3 };
const char *supplyDifficultyName(uint difficulty);
// Complete 0x481d40 gate. Character0=Chris, 1=Jill; selector3 shares
// selector0's bit. Invalid selectors refuse instead of inventing a profile.
bool originalPickupAllowed(uint mask,uint difficulty,uint character=0);
// Ordinary New Game has three choices; the four-choice Once Again menu
// belongs to cleared-game progression and is not yet connected.
uint nextSupplyDifficulty(uint difficulty,int direction,bool onceAgain=false);
} }
#endif
