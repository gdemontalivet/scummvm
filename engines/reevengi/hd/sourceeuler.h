/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENRE_STAGED_SOURCEEULER_H
#define OPENRE_STAGED_SOURCEEULER_H
#include "common/scummsys.h"
#include "common/str.h"
#include "math/vector3d.h"
#include "math/vector4d.h"
namespace Reevengi { namespace HD {
// Original C00900 selects legacy when signedD61B0C<2, modern otherwise.
// Caller binds the actual source math policy; no host CPU/libc trig selection.
enum SourcePackedTrigBackend {kSourceLegacyPacked=0,kSourceModernPacked=1};
struct SourceEulerMatrix {float words[16]={};};
static const uint32 kSourceActorConstructorOrder38=0x30004; //78CE50->78CEC3.
// Complete six78D510 branch arithmetic, source temporary matrix->quaternion and
// strict negativeW canonicalization. Only low16 oforderAndFlags selects thecase.
// Invalid backend/order, nonfinite angles or any derived packed lane requiring
// originalC02F90 slowreduction (abs>10000) refuse atomically. This intentional
// native admission boundary is NOT a claim the original rejects larger angles.
// Returns only the quaternion. Actual source writes50..5C and NOTHING else:
// no Euler cache, dirtybit, position/scale, actorB0 or parent-world78E180 update.
// Optional matrix is the source LOCAL TEMPORARY, never a published actor cache.
// Failure preserves both outputs. Build with FP contraction disabled.
bool sourceEuler78D510(uint32 orderAndFlags,const Math::Vector3d &angles,
 SourcePackedTrigBackend backend,Math::Vector4d &quaternion,Common::String &error,
 SourceEulerMatrix *localTemporary=nullptr);
// Actual constructor order4 only:78D2B0 quaternion temporary ->6C41F0.
// No quaternion normalization or world/pose/cache writes. Invalid input is
//atomic.78DF50 reads those angles, replaces yaw and runs the real setter.
bool sourceMatrixEuler6C41F0(const SourceEulerMatrix &,Math::Vector3d &angles,Common::String &error);
bool sourceEuler78D2B0(uint32 orderAndFlags,const Math::Vector4d &quaternion,
 Math::Vector3d &angles,Common::String &error);
bool sourceYaw78DF50(uint32 orderAndFlags,const Math::Vector4d &quaternion,float yaw,
 SourcePackedTrigBackend backend,Math::Vector4d &out,Common::String &error);
} }
#endif
