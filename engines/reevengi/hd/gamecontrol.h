/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_GAMECONTROL_H
#define REEVENGI_HD_GAMECONTROL_H
#include "common/scummsys.h"
namespace Reevengi { namespace HD {
// CF2F28 control-word fragment of the actual Engine runtime.4ECAE0 and
//4EE570 explicitly zero these fields. Room adapters borrow this owner;
// destroying a room adapter does not construct another game/global state.
// Other room ports still need migration before whole-game global ownership
// is complete. This is not the unrelated route-manager2C/30 word pair.
struct GameControlWords {
 uint32 word28=0,word2C=0,word30=0,word34=0;
 bool suppressesActorPost()const{return ((word30|word34)&2)!=0;}
};
} }
#endif
