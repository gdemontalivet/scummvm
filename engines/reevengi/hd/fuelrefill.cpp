/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/fuelrefill.h"
namespace Reevengi { namespace HD {
int fuelSupplyIndex(uint stage,uint room){
 if(stage==1){if(room==2)return 0;if(room==0x14)return 1;if(room==0x18)return 2;}
 if(stage==4 && room==3)return 3;
 if(stage==5 && room==3)return 4;
 return -1;
}
bool initialFuelSupply(uint difficulty,uint &charges){
 if(difficulty>3)return false;charges=difficulty==0 || difficulty==3 ? 5:4;return true;
}
bool fuelSupplyMessage(bool carried,uint canteenCharges,uint supplyCharges,uint &message){
 if(canteenCharges>2 || supplyCharges>5)return false;
 const uint group=supplyCharges==0 ? 3:supplyCharges==1 ? 2:supplyCharges<=3 ? 1:0;
 message=(carried ? canteenCharges==2 ? 104:96:100)+group;return true;
}
bool refillFuelCanteen(bool carried,bool accepted,uint &canteenCharges,uint &supplyCharges,uint &amount){
 if(canteenCharges>2 || supplyCharges>5)return false;
 uint transferred=0;
 if(carried && accepted && canteenCharges<2 && supplyCharges){
  transferred=canteenCharges==0 && supplyCharges>=2 ? 2:1;
  canteenCharges+=transferred;supplyCharges-=transferred;
 }
 amount=transferred;return true;
}
} }
