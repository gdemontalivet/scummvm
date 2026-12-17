/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINLEGSOLVER_H
#define REEVENGI_HD_CABINLEGSOLVER_H
#include "engines/reevengi/hd/cabinlegresource.h"
namespace Reevengi { namespace HD {
struct CabinLegSolver {
 bool initialized=false;CabinLegRegisteredProfile profile;CabinLegGroundState ground;
 CabinLegGatheredJoint gathered[3];CabinLegCommittedJoint records[3];
 CabinLegPoint targetD20,upTargetD30;CabinLegMatrix orientation70;
 CabinLegGroundHit hitE0;uint64 solveEpoch=0;
};
bool initializeCabinLegSolver(const CabinLegDefinition &,CabinLegSolver &,Common::String &);
// Actual resource profile of8F17D0: no target/control/limit-coordinate models,
// count3/useScale1/dir4/up2, jointLimitMode1/behavior0. Runs real gather,
// frame/target, typed ground boundary, analytic solve, record commit and first
// registered joint application in the CURRENT partial physical hierarchy.
// Later ordered bone callbacks must call applyCabinLegSolverJoint separately.
// Never publishes a complete mesh/cache or advances model/MSL clocks.
bool evaluateCabinLegSolver8F17D0(const CabinLegDefinition &,CabinLegSolver &,
 CabinLegPhysicalModel &,uint64 epoch,CabinLegGroundOwner *,CabinLegPackedXYOwner *,bool &applied,Common::String &);
bool applyCabinLegSolverJoint(CabinLegSolver &,CabinLegPhysicalModel &,uint node,uint64 epoch,bool &applied,Common::String &);
} }
#endif
