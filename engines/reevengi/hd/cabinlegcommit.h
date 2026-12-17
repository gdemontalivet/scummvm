/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINLEGCOMMIT_H
#define REEVENGI_HD_CABINLEGCOMMIT_H
#include "cabinleggather.h"
namespace Reevengi { namespace HD {
struct CabinLegCommittedJoint {
 CabinLegMatrix world,local;
};
// Actual8FC500 count3/useScale1. Produces normalized solved record90 and
// scale-aware relative recordD0; does NOT write physical WORLD or localQST.
// Parent for root is real gathered physical parent/root. Following parents
// are the PRECEDING newly committed record, exactly as source, not stale bone.
bool commitCabinLegScale8FC500(const CabinLegPhysicalModel &,
 const CabinLegGatheredJoint (&gathered)[3],const CabinLegMatrix (&solved)[3],
 CabinLegCommittedJoint (&out)[3],std::uint64_t expectedEpoch);
} }
#endif
