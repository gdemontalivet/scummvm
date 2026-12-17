/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINPLAYERHIERARCHY_H
#define REEVENGI_HD_CABINPLAYERHIERARCHY_H
#include "engines/reevengi/hd/cabinleggraph.h"
#include "engines/reevengi/hd/cabinplayermotion.h"
namespace Reevengi { namespace HD {
// Borrow actual sampled/transited physical locals and the previous/current
// physical WORLD cache into the stable registered-model owner. RootB0 is the
// actual78DFE0/7F41D0 output from this producer epoch. No hierarchy/IK/clock
// runs here. Host retains native actor/registration/ground lifetimes and must
// copy actual jointFlags90/model flags into the registered graph before use.
bool importCabinPlayerRegisteredLocals(const CabinPlayerAssets &,const CabinPlayerMotionRuntime &,
 const SourceActorWorldState &,uint64 producerEpoch,CabinLegPhysicalModel &,Common::String &);
// Publishes the completed full registered WORLD verbatim, then skins the
// original selected MOD geometry/normals from those joints. Does not rebuild
// an ordinary hierarchy, sample a motion, advance8000E0, or publish487D50.
// Model-space render rows use inverse(actorB0); authoritative physical WORLD
// and current cache are copied without that conversion. Repeated publication,
// partial/suppressed callback passes and stale/mismatched inputs refuse.
bool publishCabinPlayerRegisteredHierarchy(const CabinPlayerAssets &,CabinPlayerMotionRuntime &,
 SourceActorWorldState &,CabinLegGraph &,const CabinLegPhysicalModel &,bool noClock,Common::String &);
} }
#endif
