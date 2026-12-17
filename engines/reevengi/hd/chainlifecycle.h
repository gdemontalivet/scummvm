/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CHAINLIFECYCLE_H
#define REEVENGI_HD_CHAINLIFECYCLE_H
#include "common/array.h"
namespace Reevengi { namespace HD {
// Registration fields of the existing physical model and its modifiers.
// These own no model matrices, physics points, actor identities or clocks.
struct ChainCallback {
 int physical=-1,previous=-1,next=-1;
 uint32 rank4C=0xffffffffU,priority50=1000,flags48=0;
};
struct ChainCallbackGraph {
 const void *modelOwner=nullptr;
 byte animationMap[256]={};
 Common::Array<int> parents,heads;
 Common::Array<uint32> flags94;
 Common::Array<ChainCallback> nodes;
 uint32 model498=0;
};
struct ChainGroupLife {
 const void *owner4=nullptr;
 uint first=0,count=0;
 bool active18=false;
};
struct ChainUnitLife {
 uint32 flags0C=0xf4ff9;
 const void *parent54=nullptr;
 uint root=0;
 Common::Array<ChainGroupLife> groups;
};
// Actual7C37A0/7C38D0/7C3670. Invalid selectors first detach the old
// binding. Rank4C is NOT compacted on removal. Only head replacement marks
// a state1/2 model and ancestors; use the actual model's current life flags.
// The admitted list limit is the original sorter's32 entries.
bool registerChainCallback7C37A0(ChainCallbackGraph &,uint node,uint selector,uint32 modelLifeFlags);
void setChainCallbackPriority7C38D0(ChainCallbackGraph &,uint node,uint32 priority,uint32 modelLifeFlags);
// Unit virtual54=A0A6A0 propagates root priority+1 to all group nodes
// after an append. This can move the unit BEFORE the group physics callback.
bool registerChainUnitRoot7C37A0(ChainUnitLife &,ChainCallbackGraph &,uint selector,uint32 modelLifeFlags);
bool detachChainCallback7C3670(ChainCallbackGraph &,uint node,uint32 modelLifeFlags);
// A0A250 -> each group A0A210(0), then root7C3670. Storage, parent54,
// group owner4 and physical data survive. No owner80 rebuild for argument0.
void unbindChainUnitA0A250(ChainUnitLife &,ChainCallbackGraph &,uint32 modelLifeFlags);
// 694170 ->7C35A0: protected2000 skips state AND unbind. Otherwise low1/2
// becomes3 and virtual60 runs even for other existing low states.
void removeChainUnit7C35A0(ChainUnitLife &,ChainCallbackGraph &,uint32 modelLifeFlags);
} }
#endif
