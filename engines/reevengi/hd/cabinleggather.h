/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINLEGGATHER_H
#define REEVENGI_HD_CABINLEGGATHER_H
#include "cabinlegmath.h"
#include <vector>
namespace Reevengi { namespace HD {
struct CabinLegPhysicalBone {
 CabinLegMatrix world;
 CabinLegPoint rotation=CabinLegPoint(0,0,0,1),scale=CabinLegPoint(1,1,1,0),position;
 int parent=-1;
};
struct CabinLegPhysicalModel {
 std::vector<CabinLegPhysicalBone> bones;
 bool currentWorldBound=false;
 std::uint64_t epoch=0;
 CabinLegMatrix root;
 std::uint8_t animationMap[256];
 CabinLegPhysicalModel(){for(unsigned i=0;i<256;++i)animationMap[i]=0xff;}
};
struct CabinLegGatheredJoint {
 std::uint32_t selector=0,physical=0xffffffffu;
 bool gathered=false;
 std::uint64_t epoch=0;
 float lengthOffset=0,lengthScale=1;
 CabinLegMatrix frame,offset;
 CabinLegPoint scale;
 float directionScale=0,length=0;
 bool last=false;
};
enum CabinLegGatherFailure {
 kCabinLegGatherOk=0,kCabinLegGatherUnboundWorld,kCabinLegGatherStaleEpoch,
 kCabinLegGatherSelector,kCabinLegGatherPhysical,kCabinLegGatherParent,
 kCabinLegGatherUnsupportedScale,kCabinLegGatherSegment
};
// Actual900A10 count3/useScale1/direction4/up2 profile. Owns source descendant
// world recomputation, axial projection, gathered offsets/scales and lengths.
// Host must supply CURRENT partial source hierarchy and CURRENT physical
// locals, not last-render/skin/inverse-bind matrices. Refusal is transactional.
// Missing/stale native model ownership and zero/nonfinite WORLD row lengths
// refuse explicitly; those admissions are not claims about original NaN math.
// Physical local quaternion/scale/position, root matrix and animation map stay
// unchanged; only descendant current WORLD matrices are recalculated.
bool gatherCabinLegScale900A10(CabinLegPhysicalModel &,
 CabinLegGatheredJoint (&joints)[3],std::uint64_t expectedEpoch,
 CabinLegGatherFailure *failure=nullptr);
} }
#endif
