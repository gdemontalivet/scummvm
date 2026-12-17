/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/modelstream.h"
#include "common/endian.h"
namespace Reevengi {
namespace HD {
bool decodeModelStreams(const Common::Array<byte> &data,ModelStreams &streams,Common::String &error,const Common::Array<uint> *groups) {
	error="Unsupported or malformed MOD v210 draw streams";
	if (data.size()<132 || data.size()>128*1024*1024 || READ_BE_UINT32(data.data())!=MKTAG('M','O','D',0) || data[4]!=210) return false;
	const uint count=READ_LE_UINT16(data.data()+8),materials=READ_LE_UINT16(data.data()+10);
	const uint vertexBytes=READ_LE_UINT32(data.data()+24),materialOffset=READ_LE_UINT32(data.data()+44),meshOffset=READ_LE_UINT32(data.data()+48);
	const uint vertexOffset=READ_LE_UINT32(data.data()+52),indexOffset=READ_LE_UINT32(data.data()+56),indices=READ_LE_UINT32(data.data()+16);
	if (!count || count>1024 || !materials || materials>1024 || uint64(materialOffset)+materials*128>data.size() ||
		uint64(meshOffset)+count*48>data.size() || uint64(vertexOffset)+vertexBytes>data.size() || uint64(indexOffset)+uint64(indices)*2>data.size()) return false;
	ModelStreams parsed; uint totalVertices=0,totalIndices=0;
	parsed.metadata.resize(vertexOffset); if (vertexOffset) memcpy(parsed.metadata.data(),data.data(),vertexOffset);
	for (uint i=0;i<count;++i) {
		const byte *record=data.data()+meshOffset+i*48; const uint parts=READ_LE_UINT32(record+4),group=parts&4095;
		bool selected=group==0;
		if (groups) { selected=false; for (uint g:*groups) if (g==group) selected=true; }
		if (!selected) continue;
		ModelStreamBatch batch; memcpy(batch.record,record,48);
		batch.group=group; batch.material=(parts>>12)&4095; batch.vertexCount=READ_LE_UINT16(record+2); batch.stride=record[10];
		batch.format=READ_LE_UINT32(record+20); batch.primitive=record[11]&63; batch.minimumIndex=READ_LE_UINT16(record+40);
		const uint position=READ_LE_UINT32(record+12),offset=READ_LE_UINT32(record+16),base=READ_LE_UINT32(record+32);
		const uint first=READ_LE_UINT32(record+24),number=READ_LE_UINT32(record+28);
		const uint64 start=uint64(offset)+(uint64(base)+position)*batch.stride,bytes=uint64(batch.vertexCount)*batch.stride;
		if (!batch.vertexCount || !batch.stride || !batch.format || batch.material>=materials || batch.primitive!=3 || number%3 ||
			start+bytes>vertexBytes || uint64(first)+number>indices || uint64(totalVertices)+batch.vertexCount>100000 || uint64(totalIndices)+number>300000) return false;
		batch.firstVertex=totalVertices; batch.firstIndex=totalIndices;
		batch.sourceVertexOffset=vertexOffset+start; batch.sourceIndexOffset=indexOffset+first*2;
		batch.vertices.resize(bytes); memcpy(batch.vertices.data(),data.data()+batch.sourceVertexOffset,bytes);
		batch.indices.resize(number*2); if (number) memcpy(batch.indices.data(),data.data()+batch.sourceIndexOffset,number*2);
		for (uint j=0;j<number;++j) {
			const uint index=READ_LE_UINT16(batch.indices.data()+j*2);
			if (index<batch.minimumIndex || index-batch.minimumIndex>=batch.vertexCount) return false;
		}
		totalVertices+=batch.vertexCount; totalIndices+=number; parsed.batches.push_back(batch);
	}
	if (parsed.batches.empty() || !totalIndices) return false;
	streams=parsed; error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi
