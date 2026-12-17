/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/vertex.h"
#include "common/endian.h"
namespace Reevengi {
namespace HD {
static const byte kVertexTypeBytes[]={0,4,2,2,2,2,2,1,1,1,1,4,4,1,4};
static bool appendVertexRun(uint type,uint components,uint offset,ShaderVertexDeclaration &result) {
	while (components) {
		if (result.elements.size()>=16) return false;
		ShaderVertexElement element; element.offset=offset;
		const uint reg=result.elements.size();
		element.usage=reg==0 ? 0 : reg==1 ? 3 : reg==2 ? 6 : reg==3 ? 7 : 5;
		element.index=reg<4 ? 0 : reg-4;
		uint count=0,bytes=0;
		if (type==1) { count=MIN<uint>(components,4); bytes=count*4; element.type=count-1; }
		else if (type>=2 && type<=6) {
			count=components>=3 ? 4 : 2; bytes=count*2;
			element.type=type==2 ? (count==4 ? 16 : 15) : type<=4 ? (count==4 ? 7 : 6) : (count==4 ? 10 : 9);
		} else if (type==7 || type==8 || type==9 || type==10 || type==13) {
			count=4; bytes=4; element.type=type<=8 ? 5 : 8;
		} else if (type==11 || type==12 || type==14) { count=1; bytes=4; element.type=8; }
		else return false;
		result.elements.push_back(element); components=components>count ? components-count : 0; offset+=bytes;
	}
	return true;
}
bool buildShaderVertexDeclaration(const ShaderSymbol &layout,ShaderVertexDeclaration &declaration,Common::String &error) {
	error="Invalid or excessive original vertex layout";
	if (layout.kind()!=kShaderInputLayout || layout.vertexFields.size()>256) return false;
	byte types[256]={},flags[256]={}; uint extent=0;
	for (const ShaderVertexField &field:layout.vertexFields) {
		const uint type=(field.packed>>6)&31,components=(field.packed>>11)&127,offset=(field.packed>>22)&511;
		if (!type || type>=ARRAYSIZE(kVertexTypeBytes)) return false;
		const uint bytes=(type==11 || type==12 || type==14) ? 4 : kVertexTypeBytes[type]*components;
		if (!bytes || offset+bytes>sizeof(types)) return false;
		// Original later fields replace overlapping storage classifications.
		memset(types+offset,type,bytes); memset(flags+offset,field.packed>>31,bytes); extent=MAX(extent,offset+bytes);
	}
	ShaderVertexDeclaration parsed; uint current=0,components=0,start=0;
	for (uint offset=0;offset<extent;offset+=4) {
		uint type=0; for (uint b=0;b<4 && !type;++b) type=types[offset+b];
		parsed.flag=flags[offset];
		const bool same=current && (kVertexTypeBytes[current]*components>=4 ? current==type : kVertexTypeBytes[current]==kVertexTypeBytes[type]);
		if (type && same) components+=4/kVertexTypeBytes[type];
		else {
			if (current && components) { if (!appendVertexRun(current,components,start,parsed)) return false; start=offset; }
			if (type) { current=type; components=4/kVertexTypeBytes[type]; }
			else { start=offset+4; current=0; components=0; }
		}
	}
	if (current && components && !appendVertexRun(current,components,start,parsed)) return false;
	parsed.stride=(extent+3)&~3U;
	if (layout.vertexStride && parsed.stride!=layout.vertexStride) return false;
	declaration=parsed; error.clear(); return true;
}
bool buildShaderInputDeclaration(const ShaderMetadata &metadata,const uint32 layouts[4],ShaderInputDeclaration &declaration,Common::String &error) {
	error="Invalid original shader input streams";
	ShaderInputDeclaration parsed;
	for (uint stream=0;stream<4;++stream) {
		if (!layouts[stream]) continue;
		const ShaderSymbol *layout=findShaderSymbol(metadata,layouts[stream]); ShaderVertexDeclaration local;
		if (!layout) { error="Unknown original shader input layout"; return false; }
		if (!buildShaderVertexDeclaration(*layout,local,error)) return false;
		parsed.strides[stream]=local.stride; parsed.flags[stream]=local.flag;
		for (ShaderVertexElement element:local.elements) {
			const uint reg=parsed.elements.size(); if (reg>=16) { error="Excessive original shader input registers"; return false; }
			element.stream=stream; element.usage=reg==0 ? 0 : reg==1 ? 3 : reg==2 ? 6 : reg==3 ? 7 : 5; element.index=reg<4 ? 0 : reg-4;
			parsed.elements.push_back(element);
		}
	}
	declaration=parsed; error.clear(); return true;
}
bool prepareModelShaderInput(const ShaderMetadata &metadata,const ModelStreamBatch &batch,ShaderModelInput &input,Common::String &error) {
	error="Original model bytes do not match shader input layout";
	if (!batch.vertexCount || !batch.stride || batch.primitive!=3 || uint64(batch.vertexCount)*batch.stride!=batch.vertices.size() || batch.indices.size()%6) return false;
	const ShaderSymbol *layout=findShaderSymbol(metadata,batch.format);
	if (!layout || layout->kind()!=kShaderInputLayout || layout->vertexStride!=batch.stride) return false;
	ShaderModelInput parsed; parsed.layoutID=layout->id; parsed.vertexCount=batch.vertexCount; parsed.primitive=batch.primitive;
	const uint32 layouts[]={layout->id,0,0,0};
	if (!buildShaderInputDeclaration(metadata,layouts,parsed.declaration,error)) return false;
	for (uint i=0;i<batch.indices.size();i+=2) {
		const uint index=READ_LE_UINT16(batch.indices.data()+i);
		if (index<batch.minimumIndex || index-batch.minimumIndex>=batch.vertexCount) { error="Original model index exceeds retained vertex batch"; return false; }
		parsed.indices.push_back(index-batch.minimumIndex);
	}
	input=parsed; error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi
