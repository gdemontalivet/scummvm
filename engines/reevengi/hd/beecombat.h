/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_BEECOMBAT_H
#define REEVENGI_HD_BEECOMBAT_H
#include "engines/reevengi/hd/bee.h"
namespace Reevengi { namespace HD {
// Actual5e25b0 over the17-word bee tableC40920. Out-of-rangeclasses use
// table[0]; sourceflags1580bit4 overrides any tableentry with99999.
uint32 beeWeaponDamage(uint32 weaponClass,uint32 hitFlags);
// The random owner supplies the quantized571c30(0,255,1.8) byte. Generic
// family12 range200..600; settings1/2 use5e12b0 range400..800.
bool beeHealthFromSample(uint hpSetting,uint difficulty,bool settingOverride,uint sample,uint &health);
//571c30 uses one full shared RNG word (low16), not its low byte. The
// owner supplies that single draw; source SSE float/double stages and
// exponent1.8 precede the existing integer HP quantization/scaling.
bool beeHealthFromRandom(uint hpSetting,uint difficulty,bool settingOverride,uint32 randomWord,uint &health);
// 588ad0,588d60,588fb0. Owner operations are ordered and may mutate state.
// kBeeDamageSubtract owns the source RNG consumption even at jitter0.
// kBeeRandomSigned is the source manager counter, not an RNG request.
bool consumeBeeHit(BeeState &state,BeeOwner &owner);
bool advanceBeeDamage(BeeState &state,BeeOwner &owner);
bool advanceBeeDeath(BeeState &state,BeeOwner &owner);
} }
#endif
