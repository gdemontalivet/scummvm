/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_SHADERGPU_H
#define REEVENGI_HD_SHADERGPU_H
#include "engines/reevengi/hd/binding.h"
#include "engines/reevengi/hd/vertex.h"
#include "engines/reevengi/hd/texturedata.h"
class OSystem;
namespace Reevengi {
namespace HD {
struct ShaderGpuState {
	// Original D3D comparison numbering: 1 NEVER .. 8 ALWAYS.
	uint depthFunction=2;
	bool depthTest=true,depthWrite=true;
	// 0 none, 1 reject clockwise, 2 reject counterclockwise.
	uint cull=0;
	// Top-left pixel viewport; all zeros selects the complete active target.
	uint viewportX=0,viewportY=0,viewportWidth=0,viewportHeight=0;
};
struct ShaderGpuFrame {
	uint width=0,height=0;
	Common::Array<float> rgba,depth; // Top-down RGBA32F and D3D [0,1] depth.
};
// Original texture format indices, plus the diagnostic float4 format.
enum ShaderTargetFormat { kShaderTargetFloat4=1, kShaderTargetG16R16=12, kShaderTargetR32F=14 };
struct ShaderGpuStats { uint programs=0,shaders=0,textureUploads=0,draws=0,targetAllocations=0,targetCopies=0; };
// Owns GPU resources within a caller-owned ScummVM OpenGL context. Destroy
// before that context is replaced. No SDL window or independent context.
// Accepts packed stream zero, original BC1/BC3/BGRA8 2D/cube TEX storage
// and MFX sampler state. Floating matrix textures use a separate upload.
// Unsupported inputs fail explicitly; material/pass/scene selection is external.
class ShaderGpu {
public:
	ShaderGpu();
	~ShaderGpu();
	bool initialize(OSystem *system,const ShaderPackage &package,Common::String &error);
	void shutdown();
	bool uploadFloat4Texture(int source,uint width,uint height,uint rowPitch,const Common::Array<byte> &data,Common::String &error);
	bool uploadTexture(int source,const Common::Array<byte> &tex,Common::String &error);
	// Diagnostic readback of the actual GPU storage, without decompression.
	bool readTextureMip(int source,uint face,uint level,Common::Array<byte> &data,Common::String &error);
	bool beginFrame(uint width,uint height,const float clear[4],float depth,Common::String &error);
	// Retained, sampleable render targets in the same source namespace as TEX.
	// beginTarget clears; resumeTarget retains color/depth. Sampling the active
	// target is rejected. Target sampler views refresh on GPU after writes and
	// use D3D top-left texture coordinates, independently of framebuffer origin.
	bool createRenderTarget(int source,uint width,uint height,ShaderTargetFormat format,Common::String &error);
	bool beginTarget(int source,const float clear[4],float depth,Common::String &error);
	bool resumeTarget(int source,Common::String &error);
	bool releaseRenderTarget(int source,Common::String &error);
	bool draw(const ShaderMetadata &metadata,const ShaderPipeline &pipeline,const ShaderBindingContext &context,
		const ModelStreamBatch &batch,const ShaderGpuState &state,Common::String &error);
	bool readFrame(ShaderGpuFrame &frame,Common::String &error);
	ShaderGpuStats stats() const;
	uint maximumTargetDimension() const;
private:
	ShaderGpu(const ShaderGpu &)=delete;
	ShaderGpu &operator=(const ShaderGpu &)=delete;
	struct Impl;
	Impl *_impl;
};
} // namespace HD
} // namespace Reevengi
#endif
