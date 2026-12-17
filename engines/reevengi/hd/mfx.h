/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_MFX_H
#define REEVENGI_HD_MFX_H
#include "common/array.h"
#include "common/str.h"
namespace Reevengi {
namespace HD {
enum ShaderSymbolKind {
	kShaderConstantBuffer=0, kShaderTexture=1, kShaderFunction=2, kShaderSampler=3,
	kShaderBlendState=4, kShaderDepthStencilState=5, kShaderRasterizerState=6,
	kShaderTechnique=7, kShaderInterface=8, kShaderInputLayout=9, kShaderComparisonSampler=10
};
struct ShaderTechniquePass {
	uint32 functions[6]={};
	uint32 state=0,flags=0;
	Common::String name;
};
struct ShaderVertexField {
	Common::String name;
	uint32 packed=0;
};
struct ShaderSymbol {
	Common::String name,semantic;
	uint32 id=0,flags=0,indexFlags=0,semanticHash=0,offset=0,bytes=0;
	uint16 constantWords=0;
	Common::Array<byte> defaultConstants;
	// Runtime registry groups function dependencies before resource dependencies,
	// preserving the serialized order within each group.
	Common::Array<uint16> functionDependencies,resourceDependencies;
	Common::Array<ShaderTechniquePass> passes;
	uint16 vertexStride=0;
	Common::Array<ShaderVertexField> vertexFields;
	uint kind() const { return flags&63; }
};
struct ShaderMetadata {
	uint32 checksum=0;
	// Serialized offsets and kind-specific records remain bytes, never host pointers.
	Common::Array<byte> data;
	Common::Array<ShaderSymbol> symbols; // Slot zero is the original null symbol.
};
// MFX 0x4035/0x21 common symbol records and constant-buffer word counts.
// Function dependencies and technique passes are decoded; GPU states remain
// serialized and are not executed by this reader.
bool decodeShaderMetadata(const Common::Array<byte> &data,ShaderMetadata &metadata,Common::String &error);
// Original lookup uses the upper 20 hash bits; a serialized low-12 ordinal can
// be stale. Returns null for zero/unknown hashes.
const ShaderSymbol *findShaderSymbol(const ShaderMetadata &metadata,uint32 id);
} // namespace HD
} // namespace Reevengi
#endif
