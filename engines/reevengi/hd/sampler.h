/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_SAMPLER_H
#define REEVENGI_HD_SAMPLER_H
#include "engines/reevengi/hd/mfx.h"
namespace Reevengi { namespace HD {
struct ShaderSamplerState {
	uint32 words[3]={}; // Original D3D9 packed state, ARGB border, LOD-bias bits.
	bool operator==(const ShaderSamplerState &other)const{return words[0]==other.words[0]&&words[1]==other.words[1]&&words[2]==other.words[2];}
};
// Reproduce the original constructor from the first 32 MFX descriptor bytes.
// The D3D9 path ignores descriptor max-LOD/comparison fields, keeps bias bits,
// quantizes border floats and packs the truncated min-LOD into four bits.
// Unknown filters/address encodings refuse transactionally.
bool prepareShaderSamplerState(const Common::Array<byte> &descriptor,ShaderSamplerState &state,Common::String &error);
bool shaderSamplerState(const ShaderMetadata &metadata,uint32 symbolID,ShaderSamplerState &state,Common::String &error);
} }
#endif
