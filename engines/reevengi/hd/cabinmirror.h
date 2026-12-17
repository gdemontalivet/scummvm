/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINMIRROR_H
#define REEVENGI_HD_CABINMIRROR_H
#include "common/array.h"
#include "common/str.h"
#include "math/vector3d.h"
#include "math/vector4d.h"
namespace Reevengi { namespace HD {
struct CabinMirrorMatrix {float rows[4][4]={{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}};};
struct CabinMirrorInput {
 CabinMirrorMatrix targetInverse,sourceInverse,targetParentInverse,sourceParentInverse;
 bool targetParentPresent=false,sourceParentPresent=false;
};
// Actual7FACE0 for its reached nonnull position+quaternion path. Normalizes
// original inverse-bind ROWS, moves into both parent bind spaces, reflects
// the full matrix, then extracts the source quaternion without normalization.
bool mirrorCabinLocalPose(const CabinMirrorInput &,Math::Vector3d &,Math::Vector4d &,Common::String &);
struct CabinMirrorBone {byte animationId=255,parent=255,mirror=255;CabinMirrorMatrix inverse;};
struct CabinMirrorModel {Common::Array<CabinMirrorBone> bones;};
// Retains the raw MOD inverse-bind namespace; the generic skeleton's bbox
// adjusted inverse binds cannot stand in for this source matrix owner.
bool decodeCabinMirrorModel(const Common::Array<byte> &,CabinMirrorModel &,Common::String &);
bool mirrorCabinBonePose(const CabinMirrorModel &,uint physical,Math::Vector3d &,Math::Vector4d &,Common::String &);
} }
#endif
