/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINLEGAPPLY_H
#define REEVENGI_HD_CABINLEGAPPLY_H
#include "cabinlegcommit.h"
namespace Reevengi { namespace HD {
struct CabinLegRegisteredProfile {
 float weight=1;
 bool definitionBound=false;
 bool solverEnabled=true,nodeEnabled=true,useScale=true;
 bool fit=false,forceOrientation=false;
 std::uint32_t direction=4,limitCoordinate=0,jointCount=3;
 std::uint32_t solverFlagsC4=0,fitDirection=1,fitUp=2;
 CabinLegPoint groundNormalB60;
 float rootScale340=1,heelHeightB44=0,groundDistanceB70=0;
};
// Concrete actual8F3E50 profile:3joints,useScale1,current weight0..1,fit0/1,
// no explicit orientation override/limit coordinate. Applies CURRENT physical
// WORLD only; no localQST/rootB0/last-render/previous point write or clock.
// Disabled source admissions are successful NOOP(applied=false). Missing
// native bindings and other weight/fit profiles REFUSE without publication.
// Partial first/middle weights use original parent-relative spherical blend,
// with native float libm supplying original imported UCRT acos/sin operations.
bool applyCabinLegRegistered8F3E50(CabinLegPhysicalModel &,
 const CabinLegGatheredJoint (&gathered)[3],const CabinLegCommittedJoint (&records)[3],
 CabinLegRegisteredProfile &,unsigned node,std::uint64_t expectedEpoch,
 bool &applied);
} }
#endif
