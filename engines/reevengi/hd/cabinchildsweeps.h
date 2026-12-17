/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINCHILDSWEEPS_H
#define REEVENGI_HD_CABINCHILDSWEEPS_H
#include "engines/reevengi/hd/capsulepair.h"
namespace Reevengi { namespace HD {
// Geometry-only tail of5E0FB0 after its real target-class/animation-map/next
// record guards. These are CURRENT/PREVIOUS world positions, never bind pose
// or GPU skinning rows. The caller must own both actual model publications.
struct CabinChildBoneSweeps {
 bool currentAndPreviousPosesBound=false;
 Math::Vector3d previousA,currentA,previousB,currentB;
 Math::Vector3d targetPosition;
 float targetHeight1118=0,targetRadius1114=0,sourceRadius=0;
};
// Exact six46DA40 calls, preserving their source order and early contact.
//46DA40 constructs targetEndY=targetY+height and sends radiusSum as the first
// capsule radius with a zero-radius bone segment to46D7D0. Native validation
// refuses missing/malformed inputs without changing output values.
// Target admission, ID mapping and next-record resolution remain caller-owned.
bool testCabinChildBoneSweeps(const CabinChildBoneSweeps &,bool &hit,uint &testedSegments);
} }
#endif
