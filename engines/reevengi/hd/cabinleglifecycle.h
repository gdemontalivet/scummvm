/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINLEGLIFECYCLE_H
#define REEVENGI_HD_CABINLEGLIFECYCLE_H
#include "cabinleggraph.h"
namespace Reevengi { namespace HD {
//Actual67FA10/7C4570 controller life fields. This owns no second actor
//identity, model, graph, animation clock or serialized player state.
struct CabinLegControllerLife {
 uint32 flags0C=0xf4ff9; //All lifecycle-tested bits fixed by7C4570.
 const void*parent1CD0=nullptr;
 uint32 loaded1CD4=0;
};
//Actual67FFF0: detach each solver HEADER/root only, clear parent, then
//state1/2->3 unless protected2000. Does not destroy900210's mid/end nodes.
bool removeCabinLegController67FFF0(CabinLegControllerLife&,CabinLegGraph&,uint32 modelLifeFlags,Common::String&);
//Actual6802A0 on the concrete C58D78 solvers: virtual28 is462C70 RET.
//Parent may already be cleared; no weights/solver/model/time advancement.
bool postCabinLegController6802A0(const CabinLegControllerLife&,const CabinLegGraph&,Common::String&);
} }
#endif
