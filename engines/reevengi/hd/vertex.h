/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_VERTEX_H
#define REEVENGI_HD_VERTEX_H
#include "engines/reevengi/hd/mfx.h"
#include "engines/reevengi/hd/modelstream.h"
namespace Reevengi {
namespace HD {
// Original D3D9 declaration fields, kept API-independent until GPU binding.
struct ShaderVertexElement {
	uint16 stream=0,offset=0;
	byte type=0,method=0,usage=0,index=0;
};
struct ShaderVertexDeclaration {
	uint16 stride=0;
	byte flag=0;
	Common::Array<ShaderVertexElement> elements;
};
struct ShaderInputDeclaration {
	uint16 strides[4]={};
	byte flags[4]={};
	Common::Array<ShaderVertexElement> elements;
};
struct ShaderModelInput {
	uint32 layoutID=0,vertexCount=0,primitive=0;
	ShaderInputDeclaration declaration;
	Common::Array<uint16> indices; // Original indices rebased to the retained batch.
};
// Original layout construction coalesces adjacent storage into register
// chunks. Field names are not D3D usage labels and cannot select attributes.
bool buildShaderVertexDeclaration(const ShaderSymbol &layout,ShaderVertexDeclaration &declaration,Common::String &error);
// Original pipeline construction assigns stream numbers and renumbers usages
// across the complete four-stream declaration. Zero slots remain absent.
bool buildShaderInputDeclaration(const ShaderMetadata &metadata,const uint32 layouts[4],ShaderInputDeclaration &declaration,Common::String &error);
// Validate the original packed MOD bytes against MFX, without reconstructing
// normals, tangents, colors or weights from the diagnostic CPU mesh.
bool prepareModelShaderInput(const ShaderMetadata &metadata,const ModelStreamBatch &batch,ShaderModelInput &input,Common::String &error);
} // namespace HD
} // namespace Reevengi
#endif
