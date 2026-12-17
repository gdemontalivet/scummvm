/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_PIPELINE_H
#define REEVENGI_HD_PIPELINE_H
#include "engines/reevengi/hd/shader.h"
#include "engines/reevengi/hd/mfx.h"
namespace Reevengi {
namespace HD {
enum ShaderBindingKind { kShaderBindSampler, kShaderBindFloat, kShaderBindInteger, kShaderBindBoolean, kShaderBindTextureInfo };
struct ShaderBindingCommand {
	uint32 packed=0;
	ShaderBindingKind kind=kShaderBindFloat;
	uint16 resource=0,textureResource=0,wordOffset=0,registerIndex=0,registerCount=0;
	byte textureProperty=0; // 3: reciprocal dimensions, 7: dimensions.
	bool integerToFloat=false;
};
struct ShaderStageBindings {
	uint32 flags=0;
	Common::Array<ShaderBindingCommand> commands;
};
struct ShaderPipeline {
	uint32 flags=0,commandOffset=0,symbolOffset=0;
	uint vertex=0,pixel=0,inputState=0;
	Common::Array<uint32> symbols; // MFX ordinals, in this pipeline's binding order.
	ShaderStageBindings vertexBindings,pixelBindings;
};
struct ShaderInputState { uint32 layouts[4]={0,0,0,0},hash=0,reserved=0; };
struct ShaderCodeDescriptor { uint32 packed=0,reserved=0,offset=0; };
struct ShaderPipelineNode { uint32 key=0,secondary=0,next=0,pipeline=0; };
struct ShaderPipelineTable {
	uint32 checksum=0;
	uint32 buckets[4096]={};
	Common::Array<ShaderPipeline> pipelines;
	Common::Array<ShaderInputState> inputStates;
	Common::Array<ShaderCodeDescriptor> vertices,pixels;
	Common::Array<ShaderPipelineNode> nodes;
};
struct ShaderPipelineKey {
	uint32 primary=0,secondary=0;
	Common::Array<uint32> words; // Original dependency traversal order, for diagnostics.
};
// Context entries are the original binding IDs, not object pointers. Function
// bindings carry (slotHash XOR implementationHash) | implementationOrdinal;
// resources carry their complete runtime IDs. No defaults are invented here.
// Cycles, invalid dependencies or the original 256-word capacity fail without
// replacing a previously published key.
bool buildShaderPipelineKey(const ShaderMetadata &metadata,const ShaderTechniquePass &pass,const Common::Array<uint32> &context,const uint32 layouts[4],uint32 extra,ShaderPipelineKey &key,Common::String &error);
// Values supplied by the material/global binding context, not inferred defaults.
// The original pointer's low nibble limits dynamic float arrays to tag*16
// vectors (zero means no additional limit). Keep the tag separate from memory.
struct ShaderBindingValue {
	uint kind=kShaderConstantBuffer;
	Common::Array<byte> constantData;
	byte vectorLimitTag=0;
	uint16 width=0,packedHeight=0,packedDepth=0;
};
struct ShaderSamplerUpload { uint16 registerIndex=0,samplerResource=0,textureResource=0; };
struct ShaderConstantUpload {
	ShaderBindingKind kind=kShaderBindFloat;
	uint16 registerIndex=0,registerCount=0;
	Common::Array<uint32> words; // Exact float/int/bool register bits.
};
struct ShaderBindingUploads {
	Common::Array<ShaderSamplerUpload> samplers;
	Common::Array<ShaderConstantUpload> constants;
};
// Serialized SPK v36 permutation/hash/input/register tables. Cross-checks each
// descriptor against the already decoded program, without GPU pointers.
// Failure preserves the previously published table.
bool decodeShaderPipelineTable(const ShaderPackage &package,ShaderPipelineTable &table,Common::String &error);
bool validateShaderPipelineSymbols(const ShaderMetadata &metadata,const ShaderPipelineTable &table,Common::String &error);
// Original register-upload arithmetic, including signed-int conversion and
// dynamic-array limits. Does not construct global values or call a GPU API.
// Output is ordered like the source sampler/float/int/bool/texture-info groups.
bool prepareShaderBindingUploads(const ShaderStageBindings &stage,const Common::Array<ShaderBindingValue> &values,ShaderBindingUploads &uploads,Common::String &error);
// Original one-key lookup returns the first primary match. Two-key lookup
// distinguishes variants sharing the same primary key. Zero/unknown keys and
// disabled or malformed candidates return null; no fallback shader is chosen.
const ShaderPipeline *findShaderPipeline(const ShaderPipelineTable &table,uint32 key);
const ShaderPipeline *findShaderPipeline(const ShaderPipelineTable &table,uint32 key,uint32 secondary);
} // namespace HD
} // namespace Reevengi
#endif
