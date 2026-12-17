/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/shader.h"
#include "common/endian.h"
namespace Reevengi {
namespace HD {
static bool shaderString(const byte *table,uint size,uint offset,Common::String &text) {
	if (offset>=size) return false;
	const char *start=(const char *)table+offset,*end=(const char *)memchr(start,0,MIN<uint>(size-offset,512));
	if (!end) return false;
	text=Common::String(start,end); return true;
}
static bool constants(const byte *table,uint size,uint32 version,Common::Array<ShaderConstant> &result) {
	if (size<28 || READ_LE_UINT32(table)!=28 || READ_LE_UINT32(table+8)!=version) return false;
	const uint count=READ_LE_UINT32(table+12),info=READ_LE_UINT32(table+16);
	Common::String creator,target;
	if (count>4096 || uint64(info)+uint64(count)*20>size || !shaderString(table,size,READ_LE_UINT32(table+4),creator) ||
		!shaderString(table,size,READ_LE_UINT32(table+24),target) || target!=(version==0xffff0300 ? "ps_3_0" : "vs_3_0")) return false;
	for (uint i=0;i<count;++i) {
		const byte *entry=table+info+i*20; ShaderConstant constant;
		if (!shaderString(table,size,READ_LE_UINT32(entry),constant.name) || constant.name.empty()) return false;
		constant.registerSet=READ_LE_UINT16(entry+4); constant.registerIndex=READ_LE_UINT16(entry+6); constant.registerCount=READ_LE_UINT16(entry+8);
		constant.typeOffset=READ_LE_UINT32(entry+12); constant.defaultOffset=READ_LE_UINT32(entry+16);
		if (constant.registerSet>3 || !constant.registerCount || uint(constant.registerIndex)+constant.registerCount>65536 ||
			uint64(constant.typeOffset)+16>size) return false;
		const byte *type=table+constant.typeOffset;
		constant.valueClass=READ_LE_UINT16(type); constant.valueType=READ_LE_UINT16(type+2); constant.rows=READ_LE_UINT16(type+4);
		constant.columns=READ_LE_UINT16(type+6); constant.elements=READ_LE_UINT16(type+8); constant.members=READ_LE_UINT16(type+10);
		if (constant.members && uint64(READ_LE_UINT32(type+12))+uint64(constant.members)*8>size) return false;
		const uint stride=constant.registerSet==0 ? 4 : 16;
		if (constant.defaultOffset && uint64(constant.defaultOffset)+uint64(constant.registerCount)*stride>size) return false;
		result.push_back(constant);
	}
	return true;
}
bool decodeShaderPackage(const Common::Array<byte> &data,ShaderPackage &package,Common::String &error) {
	error="Unsupported or malformed SPK v36 DX9 shader package";
	if (data.size()<36 || data.size()>32*1024*1024 || READ_BE_UINT32(data.data())!=MKTAG('S','P','K',0) || READ_LE_UINT16(data.data()+8)!=36) return false;
	ShaderPackage parsed; parsed.checksum=READ_LE_UINT32(data.data()+4);
	parsed.vertexPrograms=READ_LE_UINT16(data.data()+12); parsed.pixelPrograms=READ_LE_UINT16(data.data()+14);
	const uint count=parsed.vertexPrograms+parsed.pixelPrograms;
	uint cursor=READ_LE_UINT32(data.data()+32);
	if (!count || count>8192 || cursor<36 || cursor%4 || uint64(cursor)+4>data.size() ||
		uint64(cursor)+READ_LE_UINT32(data.data()+28)!=data.size()) return false;
	parsed.indexData.resize(cursor); memcpy(parsed.indexData.data(),data.data(),cursor);
	for (uint i=0;i<count;++i) {
		ShaderProgram program; program.offset=cursor; program.pixel=i>=parsed.vertexPrograms;
		const uint32 version=program.pixel ? 0xffff0300 : 0xfffe0300;
		if (uint64(cursor)+4>data.size() || READ_LE_UINT32(data.data()+cursor)!=version) return false;
		cursor+=4; bool ended=false,ctab=false; uint tokens=0;
		while (uint64(cursor)+4<=data.size() && tokens++<65536) {
			const uint32 instruction=READ_LE_UINT32(data.data()+cursor); const uint opcode=instruction&0xffff;
			cursor+=4;
			if (opcode==0xffff) { if (instruction!=0x0000ffff) return false; ended=true; break; }
			if (opcode==0xfffe) {
				const uint bytes=((instruction>>16)&0x7fff)*4;
				if (uint64(cursor)+bytes>data.size()) return false;
				if (bytes>=4 && READ_BE_UINT32(data.data()+cursor)==MKTAG('C','T','A','B')) {
					if (ctab || !constants(data.data()+cursor+4,bytes-4,version,program.constants)) return false;
					ctab=true; program.constantTableOffset=cursor+4-program.offset; program.constantTableBytes=bytes-4;
				}
				cursor+=bytes;
			} else {
				// D3D9 SM2+ instruction length excludes its instruction token.
				// Zero-operand flow instructions are valid; bytecode is retained.
				const uint bytes=((instruction>>24)&15)*4;
				if (opcode>96 || (instruction&0x80000000) || uint64(cursor)+bytes>data.size()) return false;
				cursor+=bytes; ++program.instructions;
			}
		}
		if (!ended || !ctab) return false;
		program.bytecode.resize(cursor-program.offset); memcpy(program.bytecode.data(),data.data()+program.offset,program.bytecode.size());
		parsed.programs.push_back(program);
	}
	if (cursor!=data.size()) return false;
	package=parsed; error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi
