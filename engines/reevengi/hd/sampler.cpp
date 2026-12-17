/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/sampler.h"
#include "common/endian.h"
namespace Reevengi { namespace HD {
static uint32 samplerTruncate32(float value) {
	// x86 CVTTSS2SI's masked invalid result. Outside this range, finite
	// float32 integers also have zero low four bits for the min-LOD field.
	if(!(double(value)>=-2147483648.0 && double(value)<2147483648.0))return 0x80000000U;
	return uint32(int32(value));
}
bool prepareShaderSamplerState(const Common::Array<byte> &descriptor,ShaderSamplerState &state,Common::String &error) {
	error="Invalid original sampler descriptor";if(descriptor.size()!=32)return false;
	const uint32 flags=READ_LE_UINT32(descriptor.data());const uint filter=flags&255;
	if(filter>17 || ((flags>>8)&7)>4 || ((flags>>11)&7)>4 || ((flags>>14)&7)>4)return false;
	ShaderSamplerState parsed;
	for(uint axis=0;axis<3;++axis)parsed.words[0]|=(((flags>>(8+axis*3))&7)+1)<<(axis*3);
	parsed.words[0]|=(flags&0x3e0000U)<<4;
	parsed.words[0]|=(samplerTruncate32(READ_LE_FLOAT32(descriptor.data()+8))&15U)<<26;
	const uint32 filters[]={0x22200,0x42200,0x22400,0x42400,0x24200,0x44200,0x24400,0x44400,0x46400};parsed.words[0]|=filters[filter%9];
	for(uint channel=0;channel<4;++channel){volatile float scaled=READ_LE_FLOAT32(descriptor.data()+16+channel*4)*255.0f;const uint shift=channel==3?24:(2-channel)*8;parsed.words[1]|=(samplerTruncate32(scaled)&255U)<<shift;}
	parsed.words[2]=READ_LE_UINT32(descriptor.data()+4);state=parsed;error.clear();return true;
}
bool shaderSamplerState(const ShaderMetadata &metadata,uint32 symbolID,ShaderSamplerState &state,Common::String &error) {
	error="Missing or truncated original sampler state";const auto *symbol=findShaderSymbol(metadata,symbolID);
	if(!symbol || (symbol->kind()!=kShaderSampler && symbol->kind()!=kShaderComparisonSampler) || symbol->bytes<56 || uint64(symbol->offset)+56>metadata.data.size())return false;
	Common::Array<byte> descriptor;descriptor.resize(32);memcpy(descriptor.data(),metadata.data.data()+symbol->offset+24,32);
	return prepareShaderSamplerState(descriptor,state,error);
}
} }
