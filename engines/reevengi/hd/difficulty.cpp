/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/difficulty.h"
namespace Reevengi { namespace HD {
const char *supplyDifficultyName(uint difficulty) {
	const char *names[]={"Easy","Normal","Hard","Very Easy"};return difficulty<4 ? names[difficulty] : "Unknown";
}
bool originalPickupAllowed(uint mask,uint difficulty,uint character) {
	if(difficulty>3 || character>1)return false;
	const uint required=(character==1 ? 0x20 : 0x10)|(1U<<(difficulty==3 ? 0 : difficulty));
	return (mask&required)==required;
}
uint nextSupplyDifficulty(uint difficulty,int direction,bool onceAgain) {
	const uint order[]={3,0,1,2};const uint count=onceAgain ? 4 : 3;
	for(uint i=0;i<count;++i)if(order[i]==difficulty)return order[(i+count+(direction<0 ? -1 : 1))%count];
	return kSupplyEasy;
}
} }
