/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_LIGHTUNIFORM_H
#define REEVENGI_HD_LIGHTUNIFORM_H
#include "common/array.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
struct ShaderSHCoefficients { float channel[3][9]={}; };
// Original RGB light-to-SH conversions. Direction is supplied in the source
// unit's coordinate convention; neither helper normalizes or gamma-converts it.
bool prepareHemisphereSH(const float direction[3],const float color[3],const float reverse[3],ShaderSHCoefficients &coefficients,Common::String &error);
bool prepareDirectionalSH(const float direction[3],const float color[3],ShaderSHCoefficients &coefficients,Common::String &error);
// Original point-light SH wrapper897f30, sampled at a supplied sphere center
// and radius. A point outside the authored end distance contributes zero SH.
bool preparePointSH(const float position[3],const float color[3],float start,float end,
	const float sample[4],ShaderSHCoefficients &coefficients,Common::String &error);
// Original spot-light SH wrapper8980b0: center direction, linear distance and
// cosine-space cone/spread taper. Angles are the authored full degrees.
bool prepareSpotSH(const float position[3],const float direction[3],const float color[3],float start,float end,
	float cone,float spread,const float sample[4],ShaderSHCoefficients &coefficients,Common::String &error);
// Evaluate the original CBAmbient quadratic irradiance polynomial at a normal.
void evaluateDiffuseSH(const ShaderSHCoefficients &sh,const float normal[3],float color[3]);
struct AmbientShaderInputs {
	bool hasSH=false;
	ShaderSHCoefficients sh;
	float color[3]={},lightMapMask=0,environmentMask=0,lightMask[2]={};
	float threshold=0,lightingLogRange=0,halfLambert=0;
};
// Original CBAmbient layout/convolution after light selection and accumulation.
// Caller supplies those live decisions and global values. Unwritten words38/39
// retain their caller-provided scratch bytes; no white ambient is fabricated.
bool prepareAmbientShaderConstants(const AmbientShaderInputs &input,const Common::Array<byte> &scratch,
	Common::Array<byte> &constants,Common::String &error);
} }
#endif
