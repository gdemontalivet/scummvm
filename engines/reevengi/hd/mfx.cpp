/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/mfx.h"
#include "common/crc.h"
#include "common/endian.h"
namespace Reevengi {
namespace HD {
static bool metadataString(const Common::Array<byte> &data,uint pool,uint offset,Common::String &result) {
	if (!offset) { result.clear(); return true; }
	if (uint64(pool)+offset>=data.size()) return false;
	const char *start=(const char *)data.data()+pool+offset;
	const char *end=(const char *)memchr(start,0,MIN<uint>(512,data.size()-pool-offset));
	if (!end) return false;
	result=Common::String(start,end); return true;
}
bool decodeShaderMetadata(const Common::Array<byte> &data,ShaderMetadata &metadata,Common::String &error) {
	error="Unsupported or malformed MFX shader metadata";
	if (data.size()<24 || data.size()>16*1024*1024 || READ_BE_UINT32(data.data())!=MKTAG('M','F','X',0) ||
		READ_LE_UINT16(data.data()+4)!=0x4035 || READ_LE_UINT16(data.data()+6)!=0x21) return false;
	const uint count=READ_LE_UINT32(data.data()+12),pool=READ_LE_UINT32(data.data()+16);
	if (count<2 || count>4096 || uint64(20)+count*4>pool || pool>=data.size() || READ_LE_UINT32(data.data()+20)) return false;
	ShaderMetadata parsed; parsed.checksum=READ_LE_UINT32(data.data()+8); parsed.symbols.resize(count);
	const Common::CRC32 crc;
	for (uint i=1;i<count;++i) {
		const uint offset=READ_LE_UINT32(data.data()+20+i*4);
		const uint end=i+1<count ? READ_LE_UINT32(data.data()+24+i*4) : pool;
		if (offset<20+count*4 || offset%4 || end<offset || uint64(offset)+24>end || end>pool) return false;
		const byte *record=data.data()+offset; ShaderSymbol &symbol=parsed.symbols[i];
		if (!metadataString(data,pool,READ_LE_UINT32(record),symbol.name) || symbol.name.empty() ||
			!metadataString(data,pool,READ_LE_UINT32(record+4),symbol.semantic)) return false;
		symbol.flags=READ_LE_UINT32(record+8); symbol.semanticHash=READ_LE_UINT32(record+16);
		symbol.indexFlags=READ_LE_UINT32(record+12);
		symbol.offset=offset; symbol.bytes=end-offset;
		if (symbol.kind()>kShaderComparisonSampler || (symbol.indexFlags>>16)!=i) return false;
		const uint32 hash=crc.crcFast((const byte *)symbol.name.c_str(),symbol.name.size())^0xffffffffU;
		symbol.id=(hash<<12)|i;
		// The original global registry is keyed by the truncated name hash.
		// Ambiguous metadata must not silently choose an unrelated shader object.
		for (uint j=1;j<i;++j) if ((parsed.symbols[j].id>>12)==(symbol.id>>12)) return false;
		if (symbol.kind()==kShaderConstantBuffer) {
			if (symbol.bytes<40) return false;
			symbol.constantWords=READ_LE_UINT16(record+24);
			const uint parameters=READ_LE_UINT16(record+26),table=READ_LE_UINT32(record+32);
			if (!symbol.constantWords || (parameters && (table<offset+40 || uint64(table)+parameters*28>end))) return false;
			const uint defaults=READ_LE_UINT32(record+36),size=symbol.constantWords*4;
			if (defaults) {
				if (defaults<offset+40 || uint64(defaults)+size>end) return false;
				symbol.defaultConstants.resize(size); memcpy(symbol.defaultConstants.data(),data.data()+defaults,size);
			}
		}
	}
	for (uint i=1;i<count;++i) {
		ShaderSymbol &symbol=parsed.symbols[i]; const uint offset=symbol.offset,end=offset+symbol.bytes;
		const byte *record=data.data()+offset;
		if (symbol.kind()==kShaderFunction) {
			if (symbol.bytes<56) return false;
			const uint dependencies=(READ_LE_UINT32(record+28)>>10)&511,table=READ_LE_UINT32(record+52);
			if (dependencies && (table<offset+56 || table%2 || uint64(table)+dependencies*2>end)) return false;
			for (uint d=0;d<dependencies;++d) {
				const uint index=READ_LE_UINT16(data.data()+table+d*2);
				if (!index || index>=count) return false;
				if (parsed.symbols[index].kind()==kShaderFunction) symbol.functionDependencies.push_back(index);
				else symbol.resourceDependencies.push_back(index);
			}
			if (symbol.functionDependencies.size()>63 || symbol.resourceDependencies.size()>63) return false;
		} else if (symbol.kind()==kShaderInputLayout) {
			if (symbol.bytes<32) return false;
			const uint fields=READ_LE_UINT16(record+24); symbol.vertexStride=READ_LE_UINT16(record+26);
			if (fields>256 || uint64(32)+fields*8>symbol.bytes || symbol.vertexStride>256) return false;
			for (uint f=0;f<fields;++f) {
				const byte *source=record+32+f*8; ShaderVertexField field; field.packed=READ_LE_UINT32(source+4);
				if (!metadataString(data,pool,READ_LE_UINT32(source),field.name)) return false;
				symbol.vertexFields.push_back(field);
			}
		} else if (symbol.kind()==kShaderTechnique) {
			if (symbol.bytes<28) return false;
			const uint passes=READ_LE_UINT16(record+24);
			if (uint64(28)+passes*40>symbol.bytes) return false;
			for (uint p=0;p<passes;++p) {
				const byte *source=record+28+p*40; ShaderTechniquePass pass;
				for (uint f=0;f<6;++f) {
					pass.functions[f]=READ_LE_UINT32(source+f*4);
					if (!pass.functions[f]) continue;
					const uint index=pass.functions[f]&4095;
					if (!index || index>=count || parsed.symbols[index].kind()!=kShaderFunction) return false;
				}
				pass.state=READ_LE_UINT32(source+24); pass.flags=READ_LE_UINT32(source+28);
				if (!metadataString(data,pool,READ_LE_UINT32(source+32),pass.name)) return false;
				symbol.passes.push_back(pass);
			}
		}
	}
	parsed.data=data; metadata=parsed; error.clear(); return true;
}
const ShaderSymbol *findShaderSymbol(const ShaderMetadata &metadata,uint32 id) {
	if (!id) return nullptr;
	const uint32 hash=id&0xfffff000U;
	const uint index=id&4095;
	if (index && index<metadata.symbols.size() && (metadata.symbols[index].id&0xfffff000U)==hash) return &metadata.symbols[index];
	for (uint i=1;i<metadata.symbols.size();++i) if ((metadata.symbols[i].id&0xfffff000U)==hash) return &metadata.symbols[i];
	return nullptr;
}
} // namespace HD
} // namespace Reevengi
