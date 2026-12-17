/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINLEGMATH_H
#define REEVENGI_HD_CABINLEGMATH_H
#include "cabinlegik.h"
namespace Reevengi { namespace HD {
struct CabinLegMatrix { float words[16] = {}; };
struct CabinLegTriangle {
 CabinLegMatrix first, second;
 std::uint32_t flags = 0;
};
// Complete original analytic first/middle relative-rotation prefix
// 8F9820..8F9AA3. Not the subsequent frame composition, actual joint-limit
// owner8FFA30 or commit. Matrices are raw SOURCE ROWS, not Math::Matrix4.
void cabinLegTriangle8F9820(float firstLength,float secondLength,
 const CabinLegPoint &targetDelta,bool reverseSecond,CabinLegTriangle &);
// Whole original frame builders. Near-parallel/degenerate vectors preserve
// the old 12-word basis while ALWAYS copying all four origin words.
void cabinLegAxisFrame7C3B60(CabinLegMatrix &,const CabinLegPoint &forward,
 const CabinLegPoint &up,const CabinLegPoint &origin);
void cabinLegUpFrame7C3D10(CabinLegMatrix &,const CabinLegPoint &forward,
 const CabinLegPoint &up,const CabinLegPoint &origin);
void cabinLegJointFrame7C4210(CabinLegMatrix &,const CabinLegPoint &axis,
 const CabinLegPoint &target,const CabinLegPoint &origin);
class CabinLegPackedXYOwner {
public:
 virtual ~CabinLegPackedXYOwner() {}
 virtual bool packedXY(float xRadians,float yRadians,float (&lanes)[4]) = 0;
};
// Entire reached8FFA30 path with arg5NULL: actual em0a jointLimitMode1.
// Stateful optional constraint-history mode has a separate source owner and is
// NOT silently treated as nullptr. Owner supplies exact C00970 packed lanes.
// false means unbound/unsupported trig, preserving matrix and changed flag.
bool cabinLegLimitNoHistory8FFA30(CabinLegMatrix &,const CabinLegMatrix &reference,
 float minimumDegrees,float maximumDegrees,CabinLegPackedXYOwner *,bool &changed);
struct CabinLegThreeJoint {
 float firstLength=0,secondLength=0;
 float firstMinimum=-120,firstMaximum=160,secondMinimum=-175,secondMaximum=0;
 bool reverseSecond=false,limitsEnabled=true,effectorLimitChanged=false;
 std::uint32_t behaviorMode=0,jointLimitMode=1,flags=0;
 CabinLegMatrix firstOriginal,firstRelative,secondRelative,firstWorld,secondWorld;
 bool firstLimitChanged=false,secondLimitChanged=false;
};
// Complete8F9820 for the actual em0a behavior0/jointLimitMode1 profile.
// Limits, root-clamp aiming, near-parallel early return and mutation order are
// concrete owners. The not-used end-joint argument is intentionally absent.
// No gather, geometry query or native physical-bone commit is hidden here.
bool cabinLegThreeJoint8F9820(CabinLegThreeJoint &,const CabinLegPoint &targetDelta,
 const CabinLegMatrix &targetFrame,CabinLegPackedXYOwner *);
} }
#endif
