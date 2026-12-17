/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_BINDING_H
#define REEVENGI_HD_BINDING_H
#include "engines/reevengi/hd/material.h"
#include "engines/reevengi/hd/pipeline.h"
#include "engines/reevengi/hd/modelstream.h"
namespace Reevengi {
namespace HD {
struct ShadowReceiverFunctions;
struct ShaderTextureValue {
	bool present=false;
	uint32 identity=0;
	uint16 width=0,packedHeight=0,packedDepth=0;
	int source=-1; // Caller-owned texture index, never a serialized/GPU pointer.
};
struct ShaderContextSlot {
	uint32 id=0,objectSymbol=0;
	int bufferSource=-1; // Caller-owned storage identity, separate from an address.
	uint64 bufferOffset=0;
	ShaderBindingValue value;
	ShaderTextureValue texture;
};
struct ShaderBufferValue {
	int source=-1; // -1: unavailable; otherwise identifies the same backing storage.
	Common::Array<byte> data;
};
struct ShaderBindingContext {
	uint32 checksum=0;
	Common::Array<ShaderContextSlot> slots;
};
struct ModelShaderFunctions {
	uint32 morph=0,skinning=0,skinningPF=0;
	byte selector=0;
};
struct ModelLightMaskState {
	// Original model +0x10/+0x104 and renderer +0x154 fields.
	uint32 modelFlags=0,modelRenderFlags=0,renderPass=0;
	// Renderer +0x1d0 object presence and its +0x10 flags.
	bool hasLightContext=false;
	uint32 lightContextFlags=0;
};
struct ModelLightMaskBinding {
	uint32 function=0;
	bool writeConstants=false;
	uint32 constantWords[3]={}; // First three CBLightMask words; fourth is unwritten.
};
struct ModelJointFunctions { uint32 matrix=0,matrixPF=0; };
struct ShaderFrontFaceState {
	uint16 renderMode=0; // Renderer +0x15a, not the technique pass index.
	uint32 rasterizerFlags=0,rendererFlags=0; // Live raster +0x10 / renderer +0x104.
};
// Original descriptor identity, including implicit format/color-space flags.
// resourceKind is the original texture allocation class, not its dimension.
uint32 shaderTextureIdentity(uint format,uint32 flags,uint resourceKind);
// MFX initialization: function ordinals, authored constant defaults, null
// textures and sampler symbols. Live global setters must still update this.
bool createShaderBindingContext(const ShaderMetadata &metadata,ShaderBindingContext &context,Common::String &error);
// Overlay original material commands on an existing draw context. Explicit
// null texture indices restore the registry default; missing texture objects
// clear their slot. No texture is fabricated or implicitly loaded here.
bool applyMaterialShaderBindings(const ShaderMetadata &metadata,const MaterialDefinition &material,
	const Common::Array<ShaderTextureValue> &textures,const ShaderBindingContext &defaults,
	ShaderBindingContext &context,Common::String &error);
// Original model draw tail: selector zero retains existing skinning bindings;
// morph and nonzero skinning selectors choose original implementations.
bool selectModelShaderFunctions(const ModelStreamBatch &batch,ModelShaderFunctions &functions,Common::String &error);
// Apply only the recovered model function overrides. Global/light/palette
// preparation, renderer rollback journals and actual GPU drawing are separate.
bool applyModelShaderFunctions(const ShaderMetadata &metadata,const ModelStreamBatch &batch,
	const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error);
// Original model draw prefix. Constants are returned separately: the original
// allocates a fresh CBLightMask and leaves its fourth word unspecified.
bool selectModelLightMask(const ModelStreamBatch &batch,const ModelLightMaskState &state,
	ModelLightMaskBinding &binding,Common::String &error);
bool applyModelLightMaskFunction(const ShaderMetadata &metadata,const ModelLightMaskBinding &binding,
	const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error);
// Generic joint setup after model-world preparation. The separate transformed
// texture path is not covered. Zero joints leaves both existing bindings alone.
bool selectModelJointFunctions(uint jointCount,uint constantBufferLimit,ModelJointFunctions &functions,Common::String &error);
bool applyModelJointFunctions(const ShaderMetadata &metadata,const ModelJointFunctions &functions,
	const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error);
// Recovered renderer color-function selection. The caller supplies the live
// global color flag; this does not create exposure/color-space defaults.
bool applyShaderLinearColorFunction(const ShaderMetadata &metadata,bool srgb,
	const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error);
// The same original global flag also chooses square-law light attenuation.
// Apply both recovered function slots as one transactional context update.
bool applyShaderColorFunctions(const ShaderMetadata &metadata,bool srgb,
	const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error);
// Original draw-pass normal setup, including the intermediate two-sided
// reverse binding in mode 2. That write affects subsequent cache-hit IDs.
// The state contains supplied live fields, not inferred serialized MRL flags.
bool applyShaderFrontFaceFunction(const ShaderMetadata &metadata,const ShaderFrontFaceState &state,
	const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error);
// Shared draw setup7d4d60: positive depth bias selects FShadowDepthBias;
// zero/negative selects Disable. Caster selection is independently owned.
bool applyShadowCastBiasFunction(const ShaderMetadata &metadata,float depthBias,
	const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error);
// Source7defc0/7df190: point always casts distance, spot casts depth only
// for mapType0. This setter preserves the independently owned bias slot.
bool applyLocalShadowCasterFunction(const ShaderMetadata &metadata,bool point,uint mapType,
	const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error);
// Shared source7dfb20 function/sampler publication. Zero plan entries do
// nothing, rather than reset an earlier binding. Plan word2 is not consumed
// by this single-shadow path. Constants and resource/frame state are separate.
bool applyShadowReceiverFunctions(const ShaderMetadata &metadata,const ShadowReceiverFunctions &functions,bool outOfRange,
	const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error);
// Separate original shadow depth-pass setup. disableBias corresponds to the
// shadow object's nonzero +0x68 field in this path. Constants, pass masks,
// render targets and scheduling are separate; this is not a complete draw.
bool applyShadowDepthShaderFunctions(const ShaderMetadata &metadata,bool disableBias,
	const ShaderBindingContext &defaults,ShaderBindingContext &context,Common::String &error);
// Original matrix resource binding. Scratch contains caller-supplied bytes for
// CBSkinning, including its unwritten fourth word. Texture IDs and buffer tags
// obey original object/address cache rules; provided backing data is refreshed
// even on cache hits. Unavailable sources leave existing buffer views alone.
// No GPU pointers, allocation, frame rotation or renderer journals are supplied.
bool applyModelMatrixMapBindings(const ShaderMetadata &metadata,uint32 handle,uint32 rowPitch,
	const ShaderTextureValue &currentTexture,const ShaderTextureValue &previousTexture,
	const ShaderBufferValue &currentBuffer,const ShaderBufferValue &previousBuffer,
	const Common::Array<byte> &scratch,ShaderBindingContext &context,Common::String &error);
bool shaderContextIDs(const ShaderMetadata &metadata,const ShaderBindingContext &context,Common::Array<uint32> &ids,Common::String &error);
// Map a pipeline's symbol list to the existing exact register-upload preparer.
bool shaderPipelineValues(const ShaderMetadata &metadata,const ShaderPipeline &pipeline,
	const ShaderBindingContext &context,Common::Array<ShaderBindingValue> &values,Common::String &error);
} // namespace HD
} // namespace Reevengi
#endif
