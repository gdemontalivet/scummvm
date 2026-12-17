/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINLEGGRAPH_H
#define REEVENGI_HD_CABINLEGGRAPH_H
#include "engines/reevengi/hd/cabinboneworld.h"
#include "engines/reevengi/hd/cabinlegsolver.h"
namespace Reevengi { namespace HD {
struct CabinLegGraphBone {
 byte flags90=0;uint32 flags94=0,depthC=0xffffffffu;
};
struct CabinLegGraphNode {
 uint leg=0,joint=0,physical=0;uint32 priority50=1000;
 bool enabled61=true;
};
struct CabinLegGraph {
 // Physical model is a stable owner, not a render/cache/skin snapshot.
 const CabinLegPhysicalModel *model=nullptr;
 // Native ownership guard for the actual1570 adapter; not a source actor
 // handle/serial or serialized game field. Prevents duplicate controllers.
 const void *controller1570=nullptr;
 std::vector<int> parents;
 std::vector<CabinLegGraphBone> bones;
 std::vector<CabinLegGraphNode> nodes;
 std::vector<std::vector<uint> > registered;
 std::vector<CabinLegDefinition> definitions;
 std::vector<CabinLegSolver> solvers;
 std::vector<byte> order48C;
 byte animationMap[256]={};
 uint32 model498=0,model108=0;
 bool dirtyF39=true;
 uint64 completedEpoch=0,passes=0,publishedPass=0;
 uint32 lastFlags=0;
};
// Fresh model binding of actual decoded C/J/Lisa leg resources, in source
// attachment order. Their external-target count is zero (8FF840), so7C4F80
// contributes zero depth. Other registered node/target types are not admitted.
// Native actor lifecycle must already be state1/2; this creates no actor,
// native handle, clock or substitute scene/ground owner.
bool bindCabinLegGraph(const std::vector<CabinLegDefinition> &,CabinLegPhysicalModel &,
 uint32 lifeFlags,uint32 model498,uint32 model108,CabinLegGraph &,Common::String &);
// Actual900210/7C3670 removal of this leg's root/middle/end registrations.
// Other nodes, depth/order/F39 and solved records remain. Live model head
// replacement retains7C9010's model flag/ancestor-mark side effects.
//Actual7C3670 on the solver header only; mid/end registrations and D55 survive.
bool detachCabinLegRoot7C3670(CabinLegGraph &,uint leg,uint32 modelLifeFlags,Common::String &);
bool detachCabinLegGraph900210(CabinLegGraph &,uint leg,uint32 modelLifeFlags,Common::String &);
//7C4E90/7C9150 then7C92E0/7C28B0: ordinary WORLD followed by each registered
// callback at that physical bone, never whole ordinary pose then global IK.
// flags1 selects marked ancestors; flags2 suppresses callbacks. Actor scale
// is actual local60/64/68, not inferred from a cached WORLD. Owners are one
// per bound leg, in attachment order. Same-epoch model/local ownership is
// mandatory; failures preserve graph/model and advance no model/MSL clock.
bool evaluateCabinLegGraph(CabinLegGraph &,CabinLegPhysicalModel &,
 const CabinLegPoint &actorLocalScale,uint32 flags,uint64 epoch,
 const std::vector<CabinLegGroundOwner *> &,CabinLegPackedXYOwner *,Common::String &);
} }
#endif
