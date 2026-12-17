/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_INVENTORYPULSE_H
#define REEVENGI_HD_INVENTORYPULSE_H
#include "common/array.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
struct InventoryPulseData {
 Common::Array<float> samples; // Six original fifty-sample profiles, loaded from the owned executable.
 uint32 colors[6]={};
 bool loaded() const {return samples.size()==300;}
};
struct InventoryPulse {
 float trace[50]={};
 uint32 colors[50]={};
 uint sample=0,clock=0;
 bool initialized=false;
};
bool decodeInventoryPulse(const Common::Array<byte> &image,InventoryPulseData &data,Common::String &error);
uint inventoryPulsePeriod(uint row);
bool resetInventoryPulse(InventoryPulse &state,const InventoryPulseData &data,uint row);
bool advanceInventoryPulse(InventoryPulse &state,const InventoryPulseData &data,uint row,uint32 elapsed,bool paused=false);
} }
#endif
