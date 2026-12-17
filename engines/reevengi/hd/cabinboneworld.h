/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINBONEWORLD_H
#define REEVENGI_HD_CABINBONEWORLD_H
#include "engines/reevengi/hd/cabinleggather.h"
namespace Reevengi { namespace HD {
enum CabinBoneWorldMode {kBoneWorld7C5100,kBoneWorld7C5650,kBoneWorld7C5AA0,kBoneWorld7C6840,kBoneWorldNone};
CabinBoneWorldMode selectCabinBoneWorld7C92E0(std::uint32_t model498,std::uint32_t &model108);
// Actual ordinary WORLD helpers. Local QST and rootB0 are separate source
// owners and remain unchanged. Special helpers normalize parent basis and
// retain distinct actor-scale vs parent-scale rules; root uses direct B0.
bool updateCabinBoneWorld(CabinLegPhysicalModel &,unsigned physical,CabinBoneWorldMode,
 const CabinLegPoint &actorLocalScale,std::uint64_t epoch);
} }
#endif
