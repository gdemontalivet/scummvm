/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/modeluniform.h"
#include "common/endian.h"
namespace Reevengi {
namespace HD {
static bool boundedMatrixFloat(float value) { return value>=-1000000.0f && value<=1000000.0f; }
static uint32 matrixFloatBits(float value) { uint32 bits; memcpy(&bits,&value,4); return bits; }
static bool matrixMapHandle(uint32 handle,uint &row,uint &first,uint &blocks) {
	if (handle==0xffffffffU) return false;
	row=handle&4095; first=(handle>>12)&4095; blocks=handle>>24;
	return row<64 && first<=28 && blocks<=28-first;
}
bool allocateModelMatrixMap(ModelMatrixMapAllocator &allocator,uint jointCount,uint32 &handle,Common::String &error) {
	error="Original matrix-map allocation is full or exceeds 336 joints";
	if (jointCount>336) return false;
	const uint blocks=(jointCount+11)/12; const uint32 mask=(1U<<blocks)-1;
	for (uint row=0;row<64;++row) {
		if (allocator.occupied[row]==0x0fffffffU) continue;
		for (uint first=0;first+blocks<=28;++first) {
			const uint32 selected=mask<<first;
			if (!(allocator.occupied[row]&selected)) {
				allocator.occupied[row]|=selected; handle=(blocks<<24)|(first<<12)|row;
				error.clear(); return true;
			}
		}
	}
	return false;
}
bool releaseModelMatrixMap(ModelMatrixMapAllocator &allocator,uint32 handle,Common::String &error) {
	error="Invalid original matrix-map release handle";
	uint row,first,blocks; if (!matrixMapHandle(handle,row,first,blocks)) return false;
	allocator.occupied[row]&=~(((1U<<blocks)-1)<<first);
	error.clear(); return true;
}
bool planModelMatrixMap(uint32 handle,uint32 rowPitch,ModelMatrixMapPlan &plan,Common::String &error) {
	error="Invalid original matrix-map handle or row pitch";
	ModelMatrixMapPlan parsed;
	if (!matrixMapHandle(handle,parsed.row,parsed.firstBlock,parsed.blocks) || rowPitch<16384 || (rowPitch&15)) return false;
	parsed.handle=handle; parsed.rowPitch=rowPitch; parsed.capacityBytes=parsed.blocks*576;
	parsed.byteOffset=uint64(parsed.row)*rowPitch+parsed.firstBlock*576;
	parsed.vectorLimitTag=(parsed.blocks*36+15)>>4;
	parsed.constantWords[0]=0x3b400000U;
	parsed.constantWords[1]=matrixFloatBits(float(parsed.firstBlock*12)*0.0029296875f);
	parsed.constantWords[2]=matrixFloatBits(float(parsed.row)*0.015625f);
	plan=parsed; error.clear(); return true;
}
bool writeModelMatrixMap(ModelMatrixMapAllocator &allocator,uint32 handle,uint32 rowPitch,const ModelJointRows &rows,
		Common::Array<byte> &data,Common::String &error) {
	ModelMatrixMapPlan plan; if (!planModelMatrixMap(handle,rowPitch,plan,error)) return false;
	error="Original matrix-map rows are invalid, unallocated or already written";
	const uint32 mask=((1U<<plan.blocks)-1)<<plan.firstBlock,claim=1U<<plan.firstBlock;
	if (rows.count>plan.blocks*12 || rows.data.size()!=rows.count*48 ||
		plan.byteOffset+plan.capacityBytes>data.size() || (allocator.occupied[plan.row]&mask)!=mask || (allocator.written[plan.row]&claim)) return false;
	if (!rows.data.empty()) memmove(data.data()+plan.byteOffset,rows.data.data(),rows.data.size());
	allocator.written[plan.row]|=claim; error.clear(); return true;
}
bool prepareModelJointRows(const ModelStreams &streams,const Common::Array<Math::Matrix4> &jointPose,ModelJointRows &rows,Common::String &error) {
	error="Invalid original model joint-matrix input";
	const Common::Array<byte> &data=streams.metadata;
	if (data.size()<132 || READ_BE_UINT32(data.data())!=MKTAG('M','O','D',0) || data[4]!=210) return false;
	const uint count=READ_LE_UINT16(data.data()+6),offset=READ_LE_UINT32(data.data()+36);
	if (count>256 || jointPose.size()!=count) return false;
	ModelJointRows parsed; parsed.count=count;
	if (count) {
		const uint64 start=uint64(offset)+count*88;
		if (offset<132 || start+count*64>data.size()) return false;
		parsed.data.resize(count*48);
		for (uint joint=0;joint<count;++joint) {
			float inverse[16];
			for (uint i=0;i<16;++i) {
				inverse[i]=READ_LE_FLOAT32(data.data()+start+joint*64+i*4);
				if (!boundedMatrixFloat(inverse[i]) || !boundedMatrixFloat(jointPose[joint](i/4,i%4))) return false;
			}
			for (uint row=0;row<3;++row) for (uint col=0;col<4;++col) {
				// Explicit intermediate stores prevent host FMA contraction or a
				// generic matrix routine from changing the original SSE add tree.
				volatile float products[4];
				for (uint k=0;k<4;++k) products[k]=inverse[col*4+k]*jointPose[joint](row,k);
				const float low=products[0]+products[1],high=products[2]+products[3];
				const float value=low+high;
				WRITE_LE_FLOAT32(parsed.data.data()+joint*48+(row*4+col)*4,value);
			}
		}
	}
	rows=parsed; error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi
