/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINORDINARYPOSE_H
#define REEVENGI_HD_CABINORDINARYPOSE_H
#include "engines/reevengi/hd/motionrefresh.h"
namespace Reevengi { namespace HD {
// Actual801160 bind-default quaternion extraction. In the nonpositive-trace
// branch the source subtracts diagonals sequentially, preserving its float32
// rounding; generic Math::Quaternion's grouped subtraction is different.
bool cabinBindQuaternion(const Math::Matrix4 &,Math::Vector4d &,Common::String &error);
class CabinOrdinaryPoseSampler {
public:
 virtual ~CabinOrdinaryPoseSampler(){}
 virtual bool sampleBone(const MotionRefreshReader &,float frame,Math::Vector4d &)=0;
 // Concrete7FACE0 consumes the actual raw MOD inverse-bind namespace.
 virtual bool mirrorBone(uint,Math::Vector3d &,Math::Vector4d &,Common::String &error){error="Cabin raw mirror bind-space owner is absent";return false;}
};
//Bounded two-channel ordinary mode0 local-pose writer. Readers/weights/maps
//come from actual7FED20. Scale and original7FACE0 bind-space reflection are retained;
//additive/absolute/procedural modes refuse explicitly. No hierarchy or clock.
bool sampleCabinOrdinaryLocals(MotionRefreshState &,const MotionControllerModel &,
 const Common::Array<PlayerBone> &,const Common::Array<byte> &jointFlags90,
 CabinOrdinaryPoseSampler &,Common::String &error);
} }
#endif
