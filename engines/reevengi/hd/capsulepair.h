/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CAPSULEPAIR_H
#define REEVENGI_HD_CAPSULEPAIR_H
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
struct SourceContactCapsule {
 Math::Vector3d start,end;
 float radius=0;
};
// Original46D7D0 endpoint-pair contact, including the source's independent
// parameter clamps and SSE unordered/parallel behavior. This is not a generic
// closest-segment replacement. Lisa passes the player's vertical capsule and
// each current-to-previous bone capsule. Invalid inputs conserve `hit`.
bool sourceCapsulePairContact(const SourceContactCapsule &,const SourceContactCapsule &,bool &hit);
} }
#endif
