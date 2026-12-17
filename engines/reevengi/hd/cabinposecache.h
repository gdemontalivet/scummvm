/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINPOSECACHE_H
#define REEVENGI_HD_CABINPOSECACHE_H
#include "cabinchildpresentation.h"
namespace Reevengi { namespace HD {
struct CabinPreviousPartPoint {uint32 selector=0;Math::Vector3d position;};
// Actual5E2E60 BEFORE its tail681C20→7FDEF0: registered selectors obtain
// CURRENT cached physical WORLD positions through actual7F6020 semantics.
// Actor position/Euler and unposed local skeleton are deliberately absent.
bool snapshotCabinPartPoints5E2E60(const CabinParentPoseFrame &,Common::Array<CabinPreviousPartPoint> &,Common::String &error);
// Actual5E2550: first matching registered part record, otherwise globalZERO.
Math::Vector3d cabinPreviousPartPoint5E2550(const Common::Array<CabinPreviousPartPoint> &,uint32 selector);
// Only the admitted681070 CURRENT physical-node writes through7C9120.
// Caller owns681070 threshold, actor40/10C0/1440 writes and body movement.
// Cached actorB0/root, old part points and pose/local/clock states are untouched.
bool translateCabinCachedWorldJoints(CabinParentPoseFrame &,const Math::Vector3d &delta,Common::String &error);
} }
#endif
