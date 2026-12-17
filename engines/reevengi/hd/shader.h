/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_SHADER_H
#define REEVENGI_HD_SHADER_H
#include "common/array.h"
#include "common/str.h"
namespace Reevengi {
namespace HD {
struct ShaderConstant {
	Common::String name;
	uint16 registerSet=0,registerIndex=0,registerCount=0;
	uint16 valueClass=0,valueType=0,rows=0,columns=0,elements=0,members=0;
	uint32 typeOffset=0,defaultOffset=0;
};
struct ShaderProgram {
	bool pixel=false;
	uint32 offset=0,instructions=0,constantTableOffset=0,constantTableBytes=0;
	Common::Array<byte> bytecode;
	Common::Array<ShaderConstant> constants;
};
struct ShaderPackage {
	uint32 checksum=0;
	uint vertexPrograms=0,pixelPrograms=0;
	Common::Array<byte> indexData; // Exact pre-bytecode SPK tables; not interpreted as runtime pointers.
	Common::Array<ShaderProgram> programs;
};
// Original SPK v36 DX9 code section, including every contiguous SM3 program
// and top-level CTAB binding. Preserves bytecode/embedded type metadata; does
// not translate, execute, select a material technique or create GPU objects.
bool decodeShaderPackage(const Common::Array<byte> &data,ShaderPackage &package,Common::String &error);
} // namespace HD
} // namespace Reevengi
#endif
